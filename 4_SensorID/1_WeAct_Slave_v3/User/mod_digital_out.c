/*
 * mod_digital_out.c  -  Generic on/off output module.
 *
 * Registers (see imp_protocol.h):
 *   0x10 OUTPUT     RW  0x00 = OFF, 0x01 = ON (other values -> BAD_VALUE)
 *   0x11 PULSE_10MS W   ON for N x 10 ms, then OFF automatically (beep)
 *   0x12 PIN_STATE  R   1 if the pin is physically at its ON level
 *
 * DOUT_TONE_HZ (app_config.h) > 0 turns ON into a tone for a passive buzzer.
 *
 * The pin is always driven to OFF at power-up and after a watchdog reset,
 * so a crashed or rebooting module never leaves a buzzer/relay stuck on.
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "mod_digital_out.h"

static volatile uint8_t s_on;            /* logical state 0/1        */
static uint8_t          s_pulse_active;
static uint32_t         s_pulse_end_ms;

#ifndef DOUT_TONE_HZ
#define DOUT_TONE_HZ 0
#endif

#if DOUT_TONE_HZ
/* Passive buzzer: ON = square wave on PC3 from TIM1 CH3 (default
 * mapping), OFF = output held LOW. Only CH3 is enabled, so PC4 (LED),
 * PD1 (SWIO, CH3N) and PC2 (SCL, BKIN) are not touched. */
#define TONE_TIMER_HZ   1000000u                    /* 48 MHz / 48 */
#define TONE_ARR        ((TONE_TIMER_HZ / DOUT_TONE_HZ) - 1u)

static void pin_write(uint8_t on)
{
    TIM_SetCompare3(TIM1, on ? (uint16_t)((TONE_ARR + 1u) / 2u) : 0u);
    s_on = on;
}

static uint8_t pin_is_on(void)
{
    return (TIM1->CH3CVR != 0) ? 1u : 0u;  /* tone generator running */
}

static void dout_init(void)
{
    GPIO_InitTypeDef         g  = {0};
    TIM_TimeBaseInitTypeDef  tb;
    TIM_OCInitTypeDef        oc;

    RCC_APB2PeriphClockCmd(DOUT_GPIO_RCC | RCC_APB2Periph_TIM1, ENABLE);

    TIM_TimeBaseStructInit(&tb);
    tb.TIM_Prescaler     = (uint16_t)((SystemCoreClock / TONE_TIMER_HZ) - 1u);
    tb.TIM_Period        = (uint16_t)TONE_ARR;
    tb.TIM_CounterMode   = TIM_CounterMode_Up;
    tb.TIM_ClockDivision = TIM_CKD_DIV1;
    TIM_TimeBaseInit(TIM1, &tb);

    TIM_OCStructInit(&oc);
    oc.TIM_OCMode      = TIM_OCMode_PWM1;
    oc.TIM_OutputState = TIM_OutputState_Enable;
    oc.TIM_Pulse       = 0;                 /* start silent */
    oc.TIM_OCPolarity  = TIM_OCPolarity_High;
    oc.TIM_OCIdleState = TIM_OCIdleState_Reset;
    TIM_OC3Init(TIM1, &oc);
    TIM_OC3PreloadConfig(TIM1, TIM_OCPreload_Enable);
    TIM_ARRPreloadConfig(TIM1, ENABLE);
    TIM_CtrlPWMOutputs(TIM1, ENABLE);
    TIM_Cmd(TIM1, ENABLE);

    g.GPIO_Pin   = DOUT_GPIO_PIN;
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(DOUT_GPIO_PORT, &g);
    pin_write(0);
}

#else  /* plain on/off output (active buzzer, relay, LED) */

static void pin_write(uint8_t on)
{
    uint8_t level = DOUT_ACTIVE_HIGH ? on : (uint8_t)!on;
    GPIO_WriteBit(DOUT_GPIO_PORT, DOUT_GPIO_PIN, level ? Bit_SET : Bit_RESET);
    s_on = on;
}

static uint8_t pin_is_on(void)
{
    /* Input data register reflects the real pin level in output mode too */
    uint8_t level = GPIO_ReadInputDataBit(DOUT_GPIO_PORT, DOUT_GPIO_PIN);
    return DOUT_ACTIVE_HIGH ? level : (uint8_t)!level;
}

static void dout_init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(DOUT_GPIO_RCC, ENABLE);
    pin_write(0);                          /* set OFF level before enabling output */
    g.GPIO_Pin   = DOUT_GPIO_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(DOUT_GPIO_PORT, &g);
    pin_write(0);
}

#endif

static void dout_task(uint32_t now_ms)
{
    if (s_pulse_active && (int32_t)(now_ms - s_pulse_end_ms) >= 0) {
        s_pulse_active = 0;
        pin_write(0);
    }
}

static uint8_t dout_read(uint8_t reg)
{
    switch (reg) {
    case DOUT_REG_OUTPUT:    return s_on;
    case DOUT_REG_PIN_STATE: return pin_is_on();
    default:                 return 0;
    }
}

static uint8_t dout_write(uint8_t reg, uint8_t value, uint32_t now_ms)
{
    switch (reg) {
    case DOUT_REG_OUTPUT:
        if (value != DOUT_CMD_OFF && value != DOUT_CMD_ON) return IMP_RES_BAD_VALUE;
        s_pulse_active = 0;                /* a direct command cancels a pulse */
        pin_write(value);
        return IMP_RES_OK;

    case DOUT_REG_PULSE_10MS:
        if (value == 0) return IMP_RES_BAD_VALUE;
        s_pulse_end_ms = now_ms + (uint32_t)value * 10u;
        s_pulse_active = 1;
        pin_write(1);
        return IMP_RES_OK;

    case DOUT_REG_PIN_STATE:
        return IMP_RES_READ_ONLY;

    default:
        return IMP_RES_BAD_REG;
    }
}

static uint8_t dout_is_active(void) { return s_on; }

/* Sensor swapped: stop driving the port pin. */
static void dout_deinit(void)
{
    GPIO_InitTypeDef g = {0};
    pin_write(0);
    s_pulse_active = 0;
#if DOUT_TONE_HZ
    TIM_CtrlPWMOutputs(TIM1, DISABLE);
    TIM_Cmd(TIM1, DISABLE);
#endif
    g.GPIO_Pin  = DOUT_GPIO_PIN;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(DOUT_GPIO_PORT, &g);
}

const imp_module_t g_mod_digital_out = {
    IMP_TYPE_DIGITAL_OUT,
    "BUZZER",
    dout_init,
    dout_task,
    dout_read,
    dout_write,
    dout_is_active,
    dout_deinit,
};
