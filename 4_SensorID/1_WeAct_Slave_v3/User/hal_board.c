/*
 * hal_board.c  -  Board services for the WeAct CH32V003F4U6 core board.
 * Uses only the WCH CH32V00x Standard Peripheral Library (EVT SDK).
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "hal_board.h"

static volatile uint32_t s_ms;
static volatile uint32_t s_activity_until;

void SysTick_Handler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

/* 1 ms system tick from SysTick (HCLK = 48 MHz). */
void SysTick_Handler(void)
{
    SysTick->SR = 0;
    s_ms++;
}

uint32_t hal_millis(void)
{
    return s_ms;   /* 32-bit aligned read is atomic on RV32 */
}

static void tick_init(void)
{
    SysTick->CTLR = 0;
    SysTick->SR   = 0;
    SysTick->CNT  = 0;
    SysTick->CMP  = (SystemCoreClock / 1000u) - 1u;
    /* bit0 STE enable, bit1 STIE irq, bit2 STCLK = HCLK, bit3 STRE auto-reload */
    SysTick->CTLR = 0x0F;
    /* Nesting is enabled by the WCH startup file (CSR 0x804 = 3):
     * bit7 = preemption level. 0x80 = low level, so I2C (0x00) preempts it. */
    NVIC_SetPriority(SysTicK_IRQn, 0x80);
    NVIC_EnableIRQ(SysTicK_IRQn);
}

static void led_init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(LED_GPIO_RCC, ENABLE);
    g.GPIO_Pin   = LED_GPIO_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_PP;
    g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(LED_GPIO_PORT, &g);
    GPIO_ResetBits(LED_GPIO_PORT, LED_GPIO_PIN);
}

void hal_led_set(uint8_t on)
{
    GPIO_WriteBit(LED_GPIO_PORT, LED_GPIO_PIN, on ? Bit_SET : Bit_RESET);
}

void hal_led_activity(void)
{
    s_activity_until = s_ms + 30;   /* called from ISR: just store a deadline */
}

/* Heartbeat: short blink every second. I2C traffic: LED on for 30 ms.
 * Waiting for an address: even 5 Hz blinking. */
void hal_led_task(uint8_t waiting)
{
    uint32_t now = s_ms;
    uint8_t on = ((int32_t)(s_activity_until - now) > 0) || ((now % 1000u) < 50u);
    if (waiting) on = (now % 200u) < 100u;
    hal_led_set(on);
}

static void log_init(void)
{
#if APP_LOG_ENABLE
    GPIO_InitTypeDef  g = {0};
    USART_InitTypeDef u = {0};
    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOD | RCC_APB2Periph_USART1, ENABLE);
    g.GPIO_Pin   = GPIO_Pin_5;              /* PD5 = USART1_TX (default map) */
    g.GPIO_Mode  = GPIO_Mode_AF_PP;
    g.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(GPIOD, &g);
    u.USART_BaudRate            = APP_LOG_BAUD;
    u.USART_WordLength          = USART_WordLength_8b;
    u.USART_StopBits            = USART_StopBits_1;
    u.USART_Parity              = USART_Parity_No;
    u.USART_HardwareFlowControl = USART_HardwareFlowControl_None;
    u.USART_Mode                = USART_Mode_Tx;
    USART_Init(USART1, &u);
    USART_Cmd(USART1, ENABLE);
#endif
}

static void log_putc(char c)
{
#if APP_LOG_ENABLE
    while (USART_GetFlagStatus(USART1, USART_FLAG_TXE) == RESET) { }
    USART_SendData(USART1, (uint16_t)c);
#else
    (void)c;
#endif
}

void log_str(const char *s)
{
    while (*s) log_putc(*s++);
}

void log_hex8(uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    log_putc('0'); log_putc('x');
    log_putc(hex[v >> 4]); log_putc(hex[v & 0x0F]);
}

void log_line(const char *s)
{
    log_str(s); log_putc('\r'); log_putc('\n');
}

static void watchdog_init(void)
{
#if APP_WATCHDOG_ENABLE
    /* LSI ~128 kHz / 128 = 1 kHz -> reload 1000 = ~1 s timeout */
    IWDG_WriteAccessCmd(IWDG_WriteAccess_Enable);
    IWDG_SetPrescaler(IWDG_Prescaler_128);
    IWDG_SetReload(1000);
    IWDG_ReloadCounter();
    IWDG_Enable();
#endif
}

void hal_watchdog_feed(void)
{
#if APP_WATCHDOG_ENABLE
    IWDG_ReloadCounter();
#endif
}

uint32_t hal_uid32(void)
{
    /* ESIG_UNIID1..3 (CH32V003 reference manual, chapter 15) */
    const volatile uint32_t *uid = (const volatile uint32_t *)0x1FFFF7E8u;
    uint32_t h = 0x9E3779B9u;
    uint8_t  i;
    /* Mix instead of a plain XOR: chips from one reel have nearly equal IDs,
     * and XOR could give two of them the same 32-bit result. */
    for (i = 0; i < 3; i++) {
        h ^= uid[i];
        h ^= h >> 16; h *= 0x85EBCA6Bu;
        h ^= h >> 13; h *= 0xC2B2AE35u;
        h ^= h >> 16;
    }
    return (h == 0xFFFFFFFFu) ? 1u : h;    /* all-ones = "empty" in the master's table */
}

void hal_reset(void)
{
    NVIC_SystemReset();
}

void hal_init(void)
{
    SystemCoreClockUpdate();
    tick_init();
    led_init();
    log_init();
    watchdog_init();
}
