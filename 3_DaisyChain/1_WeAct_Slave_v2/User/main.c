/*
 * main.c  -  IMP slave firmware v2 (I2C buzzer, automatic address)
 *
 * Board : WeAct Studio CH32V003F4U6 Core Board V1.0
 * IDE   : MounRiver Studio, WCH CH32V00x Standard Peripheral Library
 *
 * Layers (bottom to top):
 *   hal_board     tick, LED, watchdog, log         (board specific)
 *   i2c_slave     I2C1 slave, register pointer     (never changes)
 *   enumeration   automatic address assignment (never changes)
 *   config_store  address saved in flash           (never changes)
 *   regmap        IMP protocol, common registers   (never changes)
 *   mod_xxx       the actual module behaviour      (one per product)
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "hal_board.h"
#include "i2c_slave.h"
#include "config_store.h"
#include "regmap.h"
#include "enumeration.h"

#if APP_MODULE_DIGITAL_OUT
#include "mod_digital_out.h"
static const imp_module_t *const g_module = &g_mod_digital_out;
#else
#error "Select a module in app_config.h"
#endif

int main(void)
{
#if APP_AUTO_ADDRESS
    uint8_t   addr      = IMP_ADDR_PARK;     /* no private address yet */
    uint8_t   cfg_saved = 0;
#else
    app_cfg_t cfg;
    uint8_t   addr      = APP_I2C_DEFAULT_ADDR;
    uint8_t   cfg_saved = 0;
#endif

    hal_init();
    g_module->init();                        /* outputs to a safe OFF state first */

#if APP_AUTO_ADDRESS
    enum_init();
    i2c_slave_set_group(IMP_ADDR_GROUP, enum_on_write);
#else
    if (config_load(&cfg) &&
        cfg.i2c_addr >= IMP_ADDR_MIN && cfg.i2c_addr <= IMP_ADDR_MAX) {
        addr      = cfg.i2c_addr;
        cfg_saved = 1;
    }
#endif

    regmap_init(g_module, addr, cfg_saved);
    i2c_slave_init(addr, regmap_read);

    log_line("");
    log_line("IMP slave v2.0 - WeAct CH32V003F4U6");
    log_str("Module : "); log_line(g_module->name);
#if APP_AUTO_ADDRESS
    log_line("Address: automatic, waiting for the master");
#else
    log_str("Address: "); log_hex8(addr);
    log_line(cfg_saved ? " (from flash)" : " (default)");
    if (!config_area_free())
        log_line("WARNING: firmware overlaps config page, address saving disabled");
#endif

    while (1) {
        uint32_t now = hal_millis();
        regmap_process(now);
        g_module->task(now);
        i2c_slave_poll(now, APP_I2C_BUS_TIMEOUT_MS);
#if APP_AUTO_ADDRESS
        enum_task();
        hal_led_task(!enum_is_assigned());
#else
        hal_led_task(0);
#endif
        hal_watchdog_feed();
    }
}
