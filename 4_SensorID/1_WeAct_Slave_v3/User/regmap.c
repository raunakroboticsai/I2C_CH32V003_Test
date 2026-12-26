/*
 * regmap.c  -  IMP protocol core.
 *
 * Reads  : served directly from interrupt context (regmap_read).
 * Writes : queued by the I2C driver, applied here in the main loop.
 *
 * Feedback for the master after every write:
 *   CMD_COUNT   increments once per processed write transaction
 *   LAST_RESULT IMP_RES_OK or the first error of that transaction
 *   STATUS      READY / ACTIVE / BUSY / CFG_SAVED / ERROR flags
 */
#include "app_config.h"
#include "imp_protocol.h"
#include "regmap.h"
#include "i2c_slave.h"
#include "config_store.h"
#include "enumeration.h"
#include "hal_board.h"
#include "sensor_id.h"

static const imp_module_t *volatile s_mod;   /* changes when the sensor is swapped */
static volatile uint8_t    s_last_result = IMP_RES_NONE;
static volatile uint8_t    s_cmd_count;
static volatile uint8_t    s_new_addr;
static volatile uint8_t    s_cfg_saved;
static uint8_t             s_uid[4];

void regmap_init(const imp_module_t *module, uint8_t addr7, uint8_t cfg_saved)
{
    uint32_t uid = hal_uid32();
    s_mod       = module;
    s_new_addr  = addr7;
    s_cfg_saved = cfg_saved;
    s_uid[0] = (uint8_t)(uid);
    s_uid[1] = (uint8_t)(uid >> 8);
    s_uid[2] = (uint8_t)(uid >> 16);
    s_uid[3] = (uint8_t)(uid >> 24);
}

void regmap_set_module(const imp_module_t *module)
{
    s_mod = module;                  /* one aligned word: atomic for the ISR */
}

static uint8_t status_byte(void)
{
    uint8_t st = IMP_STATUS_READY;
    if (s_mod && s_mod->is_active())   st |= IMP_STATUS_ACTIVE;
    if (i2c_slave_pending())           st |= IMP_STATUS_BUSY;
    if (s_cfg_saved)                   st |= IMP_STATUS_CFG_SAVED;
    if (s_last_result != IMP_RES_OK &&
        s_last_result != IMP_RES_NONE) st |= IMP_STATUS_ERROR;
    return st;
}

/* ISR context: no side effects allowed here. */
uint8_t regmap_read(uint8_t reg)
{
    switch (reg) {
    case IMP_REG_WHO_AM_I:    return IMP_WHO_AM_I_VALUE;
    case IMP_REG_PROTO_VER:   return IMP_PROTOCOL_VERSION;
    case IMP_REG_MODULE_TYPE: return s_mod ? s_mod->type : 0;
    case IMP_REG_FW_VERSION:  return APP_FW_VERSION;
    case IMP_REG_STATUS:      return status_byte();
    case IMP_REG_LAST_RESULT: return s_last_result;
    case IMP_REG_CMD_COUNT:   return s_cmd_count;
    case IMP_REG_ERR_COUNT:   return i2c_slave_error_count();
    case IMP_REG_I2C_ADDR:    return i2c_slave_get_address();
    case IMP_REG_NEW_ADDR:    return s_new_addr;
    case IMP_REG_UID0:        return s_uid[0];
    case IMP_REG_UID1:        return s_uid[1];
    case IMP_REG_UID2:        return s_uid[2];
    case IMP_REG_UID3:        return s_uid[3];
    case IMP_REG_ID_LEVEL:    return sensor_id_level();
    default: break;
    }
    if (reg >= IMP_MODULE_FIRST && reg <= IMP_MODULE_LAST && s_mod)
        return s_mod->read(reg);
    return 0xFF;
}

static uint8_t do_sys_cmd(uint8_t cmd)
{
#if !APP_AUTO_ADDRESS
    app_cfg_t cfg;
#endif

    switch (cmd) {
#if APP_AUTO_ADDRESS
    case IMP_SYS_SAVE_ADDR:
        return IMP_RES_BAD_VALUE;                 /* the master owns the addresses */

    case IMP_SYS_FACTORY_RESET:
        enum_release();                           /* the master finds us again */
        return IMP_RES_OK;
#else
    case IMP_SYS_SAVE_ADDR:
        cfg.i2c_addr = s_new_addr;
        if (!config_save(&cfg)) return IMP_RES_FLASH_ERR;
        s_cfg_saved = 1;
        i2c_slave_set_address(s_new_addr);       /* answer on the new address now */
        log_str("CFG: address saved and applied: "); log_hex8(s_new_addr); log_line("");
        return IMP_RES_OK;

    case IMP_SYS_FACTORY_RESET:
        if (!config_erase()) return IMP_RES_FLASH_ERR;
        s_cfg_saved = 0;
        s_new_addr  = APP_I2C_DEFAULT_ADDR;
        i2c_slave_set_address(APP_I2C_DEFAULT_ADDR);
        log_line("CFG: factory reset, default address restored");
        return IMP_RES_OK;
#endif

    case IMP_SYS_SOFT_RESET:
        log_line("SYS: soft reset");
        hal_reset();
        return IMP_RES_OK;                        /* not reached */

    default:
        return IMP_RES_BAD_VALUE;
    }
}

static uint8_t write_one(uint8_t reg, uint8_t value, uint32_t now_ms)
{
    if (reg <= IMP_COMMON_LAST) {
        switch (reg) {
        case IMP_REG_NEW_ADDR:
            if (value < IMP_ADDR_MIN || value > IMP_ADDR_MAX) return IMP_RES_BAD_VALUE;
            s_new_addr = value;
            return IMP_RES_OK;
        case IMP_REG_SYS_CMD:
            return do_sys_cmd(value);
        case IMP_REG_ID_LEVEL:
            return IMP_RES_READ_ONLY;
        default:
            return IMP_RES_READ_ONLY;
        }
    }
    if (reg <= IMP_MODULE_LAST && s_mod)
        return s_mod->write(reg, value, now_ms);
    return IMP_RES_BAD_REG;
}

void regmap_process(uint32_t now_ms)
{
    i2c_write_txn_t t;
    uint8_t i, res;

    while (i2c_slave_pop_write(&t)) {
        res = IMP_RES_OK;
        for (i = 0; i < t.len && res == IMP_RES_OK; i++) {
            res = write_one((uint8_t)(t.reg + i), t.data[i], now_ms);
        }
        if (res == IMP_RES_OK && t.truncated) res = IMP_RES_BAD_VALUE;

        s_last_result = res;
        s_cmd_count++;

        log_str("WR reg "); log_hex8(t.reg);
        log_str(" val ");   log_hex8(t.data[0]);
        log_str(" -> ");    log_hex8(res);
        log_line("");
    }

    /* Checked after the queue is drained so the master can see it. */
    if (i2c_slave_take_overflow()) {
        s_last_result = IMP_RES_QUEUE_FULL;
        log_line("I2C: write queue overflow, writes were dropped");
    }
}
