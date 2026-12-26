/*
 * sensor_port.c  -  ID resistor -> driver, with hot swap.
 *
 * Two equal ID readings in a row (APP_ID_CHECK_MS apart) start the new
 * driver. The first different reading already stops the old one and leaves
 * the pin as an input, so an output never drives into a newly plugged sensor.
 */
#include "app_config.h"
#include "imp_protocol.h"
#include "hal_board.h"
#include "regmap.h"
#include "sensor_id.h"
#include "sensor_port.h"
#include "mod_none.h"
#include "mod_digital_out.h"
#include "mod_touch.h"
#include "mod_dht11.h"

static const imp_module_t *s_mod;
static uint8_t             s_candidate = 0xFF;
static uint8_t             s_hits;

static const imp_module_t *module_for(uint8_t type)
{
    switch (type) {
    case IMP_TYPE_DIGITAL_OUT: return &g_mod_digital_out;
    case IMP_TYPE_DIGITAL_IN:  return &g_mod_touch;
    case IMP_TYPE_DHT11:       return &g_mod_dht11;
    case IMP_TYPE_UNKNOWN:     return &g_mod_unknown;
    default:                   return &g_mod_none;
    }
}

static void log_module(const char *what)
{
    log_str(what); log_str(s_mod->name);
    log_str("  (ID level "); log_hex8(sensor_id_level()); log_line(")");
}

/* Stop the old driver first (pin back to input), then start the new one. */
static void use(const imp_module_t *m)
{
    regmap_set_module(&g_mod_none);
    s_mod->deinit();
    s_mod = m;
    s_mod->init();
    regmap_set_module(s_mod);
}

const imp_module_t *port_init(void)
{
    sensor_id_init();
    s_mod = module_for(sensor_id_classify(sensor_id_sample()));
    s_mod->init();
    log_module("Sensor : ");
    return s_mod;
}

const imp_module_t *port_module(void) { return s_mod; }

void port_task(uint32_t now_ms)
{
    uint8_t seen;

    if (sensor_id_poll(now_ms, &seen)) {
        if (seen == s_mod->type) {
            s_hits = 0;
            s_candidate = 0xFF;
        } else {
            s_hits = (seen == s_candidate) ? (uint8_t)(s_hits + 1) : 1u;
            s_candidate = seen;
            if (s_hits >= 2) {
                use(module_for(seen));
                log_module("Sensor changed: ");
                s_hits = 0;
                s_candidate = 0xFF;
            } else if (s_mod != &g_mod_none) {
                use(&g_mod_none);                    /* release the pin first */
                log_module("Sensor removed: ");
            }
        }
    }
    s_mod->task(now_ms);
}
