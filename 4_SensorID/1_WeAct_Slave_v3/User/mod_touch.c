/*
 * mod_touch.c  -  Digital input on the port SIG pin (C3).
 *
 * TTP223B in its default mode drives SIG HIGH while touched. The same
 * driver works for any sensor with a 0/1 output (button, PIR, IR obstacle).
 *
 * Registers (see imp_protocol.h):
 *   0x10 STATE  R  1 = touched / active
 *   0x11 EDGES  R  number of touches since the sensor was found (wraps)
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "mod_touch.h"

#define TOUCH_SAMPLE_MS   5        /* two equal samples in a row = debounced */

static volatile uint8_t s_state;
static volatile uint8_t s_edges;
static uint8_t          s_raw_last;
static uint32_t         s_next_ms;

static uint8_t pin_level(void)
{
    return GPIO_ReadInputDataBit(DOUT_GPIO_PORT, DOUT_GPIO_PIN) ? 1u : 0u;
}

static void touch_init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(DOUT_GPIO_RCC, ENABLE);
    g.GPIO_Pin   = DOUT_GPIO_PIN;
    g.GPIO_Mode  = GPIO_Mode_IPD;          /* LOW if the sensor is missing */
    g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(DOUT_GPIO_PORT, &g);
    s_raw_last = pin_level();
    s_state    = s_raw_last;
    s_edges    = 0;
}

static void touch_task(uint32_t now_ms)
{
    uint8_t raw;
    if ((int32_t)(now_ms - s_next_ms) < 0) return;
    s_next_ms = now_ms + TOUCH_SAMPLE_MS;

    raw = pin_level();
    if (raw == s_raw_last && raw != s_state) {
        s_state = raw;
        if (raw) s_edges++;
    }
    s_raw_last = raw;
}

static uint8_t touch_read(uint8_t reg)
{
    switch (reg) {
    case DIN_REG_STATE: return s_state;
    case DIN_REG_EDGES: return s_edges;
    default:            return 0;
    }
}

static uint8_t touch_write(uint8_t reg, uint8_t value, uint32_t now_ms)
{
    (void)value; (void)now_ms;
    if (reg == DIN_REG_STATE || reg == DIN_REG_EDGES) return IMP_RES_READ_ONLY;
    return IMP_RES_BAD_REG;
}

static uint8_t touch_is_active(void) { return s_state; }

static void touch_deinit(void)
{
    GPIO_InitTypeDef g = {0};
    g.GPIO_Pin  = DOUT_GPIO_PIN;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(DOUT_GPIO_PORT, &g);
}

const imp_module_t g_mod_touch = {
    IMP_TYPE_DIGITAL_IN,
    "TOUCH",
    touch_init,
    touch_task,
    touch_read,
    touch_write,
    touch_is_active,
    touch_deinit,
};
