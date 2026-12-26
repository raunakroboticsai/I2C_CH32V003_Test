/*
 * main.c  -  IMP slave firmware v3 (sensor found by ID resistor,
 *            automatic address, same firmware on every board)
 *
 * Board : WeAct Studio CH32V003F4U6 Core Board V1.0
 * IDE   : MounRiver Studio, WCH CH32V00x Standard Peripheral Library
 *
 * Sensor port: 3V3, GND, SIG = C3, ID = D3. The ID resistor on the sensor
 * (ID -> GND) tells which driver to run:
 *     open = none, 1k = buzzer, 4.7k = touch, 100k = DHT11
 * The ID is checked every 0.5 s, so a sensor can be swapped while running.
 *
 * Layers (bottom to top):
 *   hal_board     tick, LED, watchdog, log
 *   i2c_slave     I2C1 slave, register pointer
 *   enumeration   automatic address assignment
 *   regmap        IMP protocol, common registers
 *   sensor_id     ID resistor -> sensor type
 *   mod_xxx       one driver per sensor type
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "hal_board.h"
#include "i2c_slave.h"
#include "config_store.h"
#include "regmap.h"
#include "enumeration.h"
#include "sensor_port.h"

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
    const imp_module_t *mod;

    hal_init();
    mod = port_init();                       /* ID resistor -> driver, pin safe */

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

    regmap_init(mod, addr, cfg_saved);
    i2c_slave_init(addr, regmap_read);

    log_line("");
    log_line("IMP slave v3.0 - WeAct CH32V003F4U6, sensor ID on D3");
    log_str("Sensor : "); log_line(mod->name);
#if APP_AUTO_ADDRESS
    log_line("Address: automatic, waiting for the master");
#else
    log_str("Address: "); log_hex8(addr);
    log_line(cfg_saved ? " (from flash)" : " (default)");
#endif

    while (1) {
        uint32_t now = hal_millis();

        regmap_process(now);
        port_task(now);                      /* sensor swap + driver work */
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
