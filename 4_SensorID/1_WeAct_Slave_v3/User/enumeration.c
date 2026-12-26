/*
 * enumeration.c  -  Automatic I2C address assignment (slave side).
 *
 * The commands are executed inside the I2C interrupt, right after the STOP,
 * so every board has reacted a few microseconds later, no matter what its
 * main loop is doing (for example printing to the debug log).
 */
#include "app_config.h"
#include "imp_protocol.h"
#include "enumeration.h"
#include "hal_board.h"

static uint32_t         s_uid;
static volatile uint8_t s_assigned;
static volatile uint8_t s_changed;

void enum_init(void)
{
    s_uid = hal_uid32();
    s_assigned = 0;
    s_changed  = 0;
}

uint8_t enum_is_assigned(void) { return s_assigned; }

void enum_release(void)
{
    s_assigned = 0;
    s_changed  = 1;
    i2c_slave_set_address(IMP_ADDR_PARK);
}

static uint32_t get_uid(const uint8_t *p)     /* same byte order as UID0..UID3 */
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

uint8_t enum_on_write(const i2c_write_txn_t *t)
{
    uint8_t  arg;
    uint32_t uid, mask;

    if (t->reg != IMP_REG_ENUM_CMD) return 0;
    if (t->len != IMP_ENUM_LEN || t->truncated) return 1;    /* malformed: ignore */

    arg = t->data[1];
    uid = get_uid(&t->data[2]);

    switch (t->data[0]) {
    case IMP_ENUM_RESET:
        enum_release();
        break;

    case IMP_ENUM_SEARCH:                     /* arg = number of UID bits to compare */
        if (s_assigned || arg > 32) break;
        mask = (arg == 32) ? 0xFFFFFFFFu : ((1u << arg) - 1u);
        i2c_slave_set_address(((s_uid ^ uid) & mask) == 0 ? IMP_ADDR_PROBE
                                                          : IMP_ADDR_PARK);
        break;

    case IMP_ENUM_ASSIGN:                     /* arg = new private address */
        if (uid != s_uid) break;
        if (arg < IMP_POOL_FIRST || arg > IMP_POOL_LAST) break;
        s_assigned = 1;
        s_changed  = 1;
        i2c_slave_set_address(arg);
        break;

    default:
        break;
    }
    return 1;
}

void enum_task(void)
{
    if (!s_changed) return;
    s_changed = 0;
    if (s_assigned) {
        log_str("ENUM: address "); log_hex8(i2c_slave_get_address()); log_line("");
    } else {
        log_line("ENUM: waiting for an address");
    }
}
