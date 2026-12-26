/*
 * mod_dht11.c  -  DHT11 on C3 (single wire, open drain).
 *
 * The board reads the sensor by itself every 2 s and keeps the result, so
 * an I2C read from the master is answered at once.
 *
 *   1. pull SIG low for 20 ms           (main loop, non-blocking)
 *   2. release, sensor answers 80 us low + 80 us high
 *   3. 40 bits: 50 us low, then high 26-28 us (0) or 70 us (1)
 * Steps 2-3 take about 4.5 ms with interrupts off, because the bit timing
 * is too tight for interrupts. An I2C transfer arriving then simply waits:
 * the I2C hardware holds SCL low (clock stretching) until it is served.
 *
 * Registers (see imp_protocol.h): 0x10 STATUS, 0x11 HUM, 0x12 HUM_DEC,
 *                                 0x13 TEMP (signed), 0x14 TEMP_DEC, 0x15 COUNT
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "mod_dht11.h"
#include "hal_board.h"

#define DHT_FIRST_MS      1500     /* sensor needs ~1 s after power-up */
#define DHT_PERIOD_MS     2000     /* DHT11: at most one reading per second */
#define DHT_START_MS      20       /* host start signal, >= 18 ms */

enum { ST_IDLE, ST_START };

static volatile uint8_t s_status;
static volatile uint8_t s_data[4];          /* hum, hum_dec, temp, temp_dec */
static volatile uint8_t s_count;
static uint8_t          s_state;
static uint32_t         s_t_ms;

static inline uint8_t sig(void)
{
    return (DOUT_GPIO_PORT->INDR & DOUT_GPIO_PIN) ? 1u : 0u;
}

/* Microseconds from SysTick (HCLK counter, reloads every 1 ms). */
static inline uint32_t ticks(void) { return SysTick->CNT; }

static uint32_t elapsed_us(uint32_t start)
{
    uint32_t now = SysTick->CNT;
    uint32_t period = SysTick->CMP + 1u;
    uint32_t d = (now >= start) ? (now - start) : (now + period - start);
    return d / (SystemCoreClock / 1000000u);
}

/* Wait while SIG == level. Returns how long it stayed, or -1 on timeout. */
static int32_t stay(uint8_t level, uint32_t max_us)
{
    uint32_t t0 = ticks();
    while (sig() == level) {
        if (elapsed_us(t0) > max_us) return -1;
    }
    return (int32_t)elapsed_us(t0);
}

static uint8_t read_frame(uint8_t *b)
{
    uint8_t i;
    int32_t hi;

    /* Release the line: open-drain output with the bit set = high impedance,
     * the module's own pull-up takes SIG high. */
    GPIO_SetBits(DOUT_GPIO_PORT, DOUT_GPIO_PIN);

    if (stay(1, 100) < 0) return DHT_ST_NO_ANSWER;      /* sensor pulls low  */
    if (stay(0, 100) < 0) return DHT_ST_NO_ANSWER;      /* 80 us low         */
    if (stay(1, 100) < 0) return DHT_ST_NO_ANSWER;      /* 80 us high        */

    for (i = 0; i < 40; i++) {
        if (stay(0, 80) < 0) return DHT_ST_BAD_DATA;    /* 50 us low         */
        hi = stay(1, 100);                               /* 26-28 or 70 us    */
        if (hi < 0) return DHT_ST_BAD_DATA;
        b[i / 8] = (uint8_t)((b[i / 8] << 1) | (hi > 45 ? 1u : 0u));
    }
    if ((uint8_t)(b[0] + b[1] + b[2] + b[3]) != b[4]) return DHT_ST_BAD_DATA;
    return DHT_ST_OK;
}

static void dht_init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(DOUT_GPIO_RCC, ENABLE);
    GPIO_SetBits(DOUT_GPIO_PORT, DOUT_GPIO_PIN);         /* released */
    g.GPIO_Pin   = DOUT_GPIO_PIN;
    g.GPIO_Mode  = GPIO_Mode_Out_OD;
    g.GPIO_Speed = GPIO_Speed_10MHz;
    GPIO_Init(DOUT_GPIO_PORT, &g);
    s_status = DHT_ST_WAIT;
    s_count  = 0;
    s_state  = ST_IDLE;
    s_t_ms   = hal_millis() + DHT_FIRST_MS;
}

static void dht_task(uint32_t now_ms)
{
    uint8_t b[5] = {0, 0, 0, 0, 0};
    uint8_t res;

    if (s_state == ST_IDLE) {
        if ((int32_t)(now_ms - s_t_ms) < 0) return;
        GPIO_ResetBits(DOUT_GPIO_PORT, DOUT_GPIO_PIN);   /* start signal */
        s_state = ST_START;
        s_t_ms  = now_ms;
        return;
    }

    if (now_ms - s_t_ms < DHT_START_MS) return;

    __disable_irq();
    res = read_frame(b);
    __enable_irq();
    GPIO_SetBits(DOUT_GPIO_PORT, DOUT_GPIO_PIN);

    if (res == DHT_ST_OK) {
        s_data[0] = b[0];
        s_data[1] = b[1];
        s_data[2] = (uint8_t)(b[3] & 0x80 ? -(int8_t)b[2] : (int8_t)b[2]);  /* bit 7 = below 0 C */
        s_data[3] = (uint8_t)(b[3] & 0x0F);
        s_count++;
    }
    s_status = res;
    s_state  = ST_IDLE;
    s_t_ms   = now_ms + DHT_PERIOD_MS;
}

static uint8_t dht_read(uint8_t reg)
{
    switch (reg) {
    case DHT_REG_STATUS:   return s_status;
    case DHT_REG_HUM:      return s_data[0];
    case DHT_REG_HUM_DEC:  return s_data[1];
    case DHT_REG_TEMP:     return s_data[2];
    case DHT_REG_TEMP_DEC: return s_data[3];
    case DHT_REG_COUNT:    return s_count;
    default:               return 0;
    }
}

static uint8_t dht_write(uint8_t reg, uint8_t value, uint32_t now_ms)
{
    (void)value; (void)now_ms;
    if (reg >= DHT_REG_STATUS && reg <= DHT_REG_COUNT) return IMP_RES_READ_ONLY;
    return IMP_RES_BAD_REG;
}

static uint8_t dht_is_active(void) { return s_status == DHT_ST_OK; }

static void dht_deinit(void)
{
    GPIO_InitTypeDef g = {0};
    g.GPIO_Pin  = DOUT_GPIO_PIN;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(DOUT_GPIO_PORT, &g);
}

const imp_module_t g_mod_dht11 = {
    IMP_TYPE_DHT11,
    "DHT11",
    dht_init,
    dht_task,
    dht_read,
    dht_write,
    dht_is_active,
    dht_deinit,
};
