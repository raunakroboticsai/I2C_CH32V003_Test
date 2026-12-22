/*
 * i2c_slave.c  -  Interrupt-driven I2C1 slave for CH32V003.
 *
 * Based on the event/error flag handling of WCH's official example
 * EVT/EXAM/I2C/I2C_7bit_Interrupt_Mode, restructured as a reusable
 * register-access slave with a write queue and bus-timeout recovery.
 *
 * Pins (default mapping, AFIO I2C1_RM = 00): PC2 = SCL, PC1 = SDA.
 * Both are 5V-tolerant (FT) inputs per the CH32V003 datasheet.
 */
#include "ch32v00x.h"
#include "i2c_slave.h"
#include "hal_board.h"

enum { MODE_IDLE = 0, MODE_RX = 1, MODE_TX = 2 };

static i2c_read_cb_t       s_read_cb;
static i2c_write_hook_t    s_hook;
static uint8_t             s_group7;        /* 0 = no group address */
static volatile uint8_t    s_addr7;
static volatile uint8_t    s_mode;
static volatile uint8_t    s_reg_ptr;
static volatile uint8_t    s_rx_count;      /* bytes received incl. register byte */
static i2c_write_txn_t     s_cur;

static i2c_write_txn_t     s_queue[I2C_QUEUE_LEN];
static volatile uint8_t    s_q_head;        /* written by ISR       */
static volatile uint8_t    s_q_tail;        /* written by main loop */
static volatile uint8_t    s_overflow;
static volatile uint8_t    s_err_count;
static volatile uint32_t   s_last_event_ms;

void I2C1_EV_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));
void I2C1_ER_IRQHandler(void) __attribute__((interrupt("WCH-Interrupt-fast")));

/* ------------------------------------------------------------------ */
static void hw_init(uint8_t addr7)
{
    GPIO_InitTypeDef g = {0};
    I2C_InitTypeDef  i = {0};

    RCC_APB2PeriphClockCmd(RCC_APB2Periph_GPIOC | RCC_APB2Periph_AFIO, ENABLE);
    RCC_APB1PeriphClockCmd(RCC_APB1Periph_I2C1, ENABLE);

    /* PC2 = SCL, PC1 = SDA : alternate function, open-drain */
    g.GPIO_Pin   = GPIO_Pin_1 | GPIO_Pin_2;
    g.GPIO_Mode  = GPIO_Mode_AF_OD;
    g.GPIO_Speed = GPIO_Speed_50MHz;
    GPIO_Init(GPIOC, &g);

    /* Full peripheral reset so a re-init always starts clean */
    I2C1->CTLR1 |= I2C_CTLR1_SWRST;
    I2C1->CTLR1 &= (uint16_t)~I2C_CTLR1_SWRST;

    i.I2C_ClockSpeed          = 100000;           /* sets FREQ/CCR; slave follows master clock */
    i.I2C_Mode                = I2C_Mode_I2C;
    i.I2C_DutyCycle           = I2C_DutyCycle_2;
    i.I2C_OwnAddress1         = (uint16_t)(addr7 << 1); /* SPL expects the 8-bit form */
    i.I2C_Ack                 = I2C_Ack_Enable;
    i.I2C_AcknowledgedAddress = I2C_AcknowledgedAddress_7bit;
    I2C_Init(I2C1, &i);
    I2C1->OADDR2 = s_group7 ? (uint16_t)((s_group7 << 1) | I2C_OADDR2_ENDUAL) : 0u;
    I2C_Cmd(I2C1, ENABLE);
    I2C_AcknowledgeConfig(I2C1, ENABLE);  /* ACK must be set after PE=1 */

    /* I2C has the highest preemption level (0x00) */
    NVIC_SetPriority(I2C1_EV_IRQn, 0x00);
    NVIC_SetPriority(I2C1_ER_IRQn, 0x00);
    NVIC_EnableIRQ(I2C1_EV_IRQn);
    NVIC_EnableIRQ(I2C1_ER_IRQn);
    I2C_ITConfig(I2C1, I2C_IT_EVT | I2C_IT_BUF | I2C_IT_ERR, ENABLE);

    s_mode = MODE_IDLE;
}

void i2c_slave_init(uint8_t addr7, i2c_read_cb_t read_cb)
{
    s_read_cb = read_cb;
    s_addr7   = addr7;
    s_q_head = s_q_tail = 0;
    hw_init(addr7);
}

void i2c_slave_set_address(uint8_t addr7)
{
    s_addr7 = addr7;
    /* bit14 must stay 1 (7-bit mode marker in the SPL), ADD[7:1] = address */
    I2C1->OADDR1 = (uint16_t)(I2C_AcknowledgedAddress_7bit | (addr7 << 1));
}

void i2c_slave_set_group(uint8_t addr7, i2c_write_hook_t hook)
{
    s_group7 = addr7;
    s_hook   = hook;
}

uint8_t i2c_slave_get_address(void) { return s_addr7; }

/* ------------------------------------------------------------------ */
/* Close the current write transaction and queue it (ISR context). */
static void finish_write(void)
{
    if (s_mode == MODE_RX && s_rx_count > 1 && !(s_hook && s_hook(&s_cur))) {
        uint8_t next = (uint8_t)((s_q_head + 1u) % I2C_QUEUE_LEN);
        if (next == s_q_tail) {
            if (s_overflow < 255) s_overflow++;       /* main loop too slow */
        } else {
            s_queue[s_q_head] = s_cur;
            s_q_head = next;
        }
    }
    s_mode = MODE_IDLE;
}

void I2C1_EV_IRQHandler(void)
{
    uint16_t s1 = I2C1->STAR1;          /* reading STAR1 is step 1 of every clear sequence */

    s_last_event_ms = hal_millis();

    if (s1 & I2C_STAR1_ADDR) {
        uint16_t s2 = I2C1->STAR2;      /* STAR1 then STAR2 read clears ADDR */
        finish_write();                 /* repeated START after a write */
        if (s2 & I2C_STAR2_TRA) {
            s_mode = MODE_TX;           /* master reads from us */
        } else {
            s_mode       = MODE_RX;     /* master writes to us  */
            s_rx_count   = 0;
            s_cur.len    = 0;
            s_cur.truncated = 0;
        }
        hal_led_activity();
    }

    if (s1 & I2C_STAR1_RXNE) {
        uint8_t b = (uint8_t)I2C1->DATAR;   /* reading DATAR clears RXNE/BTF */
        if (s_mode == MODE_RX) {
            if (s_rx_count == 0) {
                s_reg_ptr = b;              /* first byte = register pointer */
                s_cur.reg = b;
            } else if (s_cur.len < I2C_TXN_MAX_DATA) {
                s_cur.data[s_cur.len++] = b;
            } else {
                s_cur.truncated = 1;        /* still ACK, but drop the byte */
            }
            if (s_rx_count < 255) s_rx_count++;
        }
    }

    if (s1 & I2C_STAR1_TXE) {
        if (s_mode == MODE_TX) {
            I2C1->DATAR = s_read_cb ? s_read_cb(s_reg_ptr) : 0xFF;
            s_reg_ptr++;                    /* auto-increment */
        } else {
            I2C1->DATAR = 0xFF;             /* never leave TXE pending */
        }
    }

    if (s1 & I2C_STAR1_STOPF) {
        I2C1->CTLR1 |= I2C_CTLR1_PE;        /* STAR1 read + CTLR1 write clears STOPF */
        finish_write();
    }
}

void I2C1_ER_IRQHandler(void)
{
    uint16_t s1 = I2C1->STAR1;

    if (s1 & I2C_STAR1_AF) {
        /* Master NACKed the last byte it wanted: normal end of a read. */
        I2C1->STAR1 = (uint16_t)~I2C_STAR1_AF;   /* rc_w0: write 0 to clear */
        if (s_mode == MODE_TX) s_mode = MODE_IDLE;
    }

    if (s1 & (I2C_STAR1_BERR | I2C_STAR1_ARLO | I2C_STAR1_OVR | I2C_STAR1_PECERR)) {
        I2C1->STAR1 = (uint16_t)~(I2C_STAR1_BERR | I2C_STAR1_ARLO |
                                  I2C_STAR1_OVR  | I2C_STAR1_PECERR);
        if (s_err_count < 255) s_err_count++;
        s_mode = MODE_IDLE;
    }
}

/* ------------------------------------------------------------------ */
uint8_t i2c_slave_pop_write(i2c_write_txn_t *out)
{
    if (s_q_tail == s_q_head) return 0;
    *out = s_queue[s_q_tail];
    s_q_tail = (uint8_t)((s_q_tail + 1u) % I2C_QUEUE_LEN);
    return 1;
}

uint8_t i2c_slave_pending(void)
{
    return (uint8_t)(s_q_head != s_q_tail);
}

uint8_t i2c_slave_error_count(void) { return s_err_count; }

uint8_t i2c_slave_take_overflow(void)
{
    uint8_t n;
    NVIC_DisableIRQ(I2C1_EV_IRQn);
    n = s_overflow;
    s_overflow = 0;
    NVIC_EnableIRQ(I2C1_EV_IRQn);
    return n;
}

/*
 * Stuck-transaction recovery. If we were addressed but no I2C event has
 * happened for timeout_ms while the bus is still busy (master reset in the
 * middle of a transfer, glitch on SCL, ...), reset the peripheral so it
 * releases SDA/SCL. Transactions between OTHER devices on the bus never
 * trigger this, because s_mode stays IDLE for them.
 */
void i2c_slave_poll(uint32_t now_ms, uint32_t timeout_ms)
{
    if (s_mode == MODE_IDLE) return;
    if ((uint32_t)(now_ms - s_last_event_ms) < timeout_ms) return;
    if ((I2C1->STAR2 & I2C_STAR2_BUSY) == 0 && s_mode == MODE_TX) {
        s_mode = MODE_IDLE;             /* read ended without AF/STOP seen */
        return;
    }
    NVIC_DisableIRQ(I2C1_EV_IRQn);
    NVIC_DisableIRQ(I2C1_ER_IRQn);
    if (s_err_count < 255) s_err_count++;
    hw_init(s_addr7);
    log_line("I2C: bus timeout, peripheral re-initialised");
}
