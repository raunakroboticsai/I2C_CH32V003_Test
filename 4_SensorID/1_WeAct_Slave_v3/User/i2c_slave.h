/*
 * i2c_slave.h  -  Interrupt-driven, register-based I2C1 slave driver
 *                 for CH32V003 (PC1 = SDA, PC2 = SCL, default mapping).
 *
 * This layer knows nothing about buzzers or sensors. It only:
 *   - keeps the register pointer (first byte of every write),
 *   - serves reads from a callback (auto-increment),
 *   - queues complete write transactions for the main loop,
 *   - recovers the peripheral if a transaction gets stuck.
 */
#ifndef I2C_SLAVE_H
#define I2C_SLAVE_H

#include <stdint.h>

#define I2C_TXN_MAX_DATA   8     /* max data bytes per write transaction */
#define I2C_QUEUE_LEN      4     /* queued write transactions            */

typedef struct {
    uint8_t reg;                    /* first register written           */
    uint8_t len;                    /* number of data bytes             */
    uint8_t data[I2C_TXN_MAX_DATA];
    uint8_t truncated;              /* master sent more than MAX_DATA   */
} i2c_write_txn_t;

/* Called in INTERRUPT context for every byte the master reads.
 * Must be fast and must not change any state. */
typedef uint8_t (*i2c_read_cb_t)(uint8_t reg);

/* Called in INTERRUPT context for every complete write, before it is
 * queued. Return 1 = handled here, 0 = put it in the queue. */
typedef uint8_t (*i2c_write_hook_t)(const i2c_write_txn_t *txn);

void    i2c_slave_init(uint8_t addr7, i2c_read_cb_t read_cb);
void    i2c_slave_set_address(uint8_t addr7);
uint8_t i2c_slave_get_address(void);

/* Second address (hardware OADDR2) shared by all boards, plus the write
 * hook. Call before i2c_slave_init(). addr7 = 0 disables it. */
void    i2c_slave_set_group(uint8_t addr7, i2c_write_hook_t hook);

/* Main-loop side */
uint8_t i2c_slave_pop_write(i2c_write_txn_t *out);  /* 1 = got one       */
uint8_t i2c_slave_pending(void);                    /* writes queued      */
uint8_t i2c_slave_error_count(void);
uint8_t i2c_slave_take_overflow(void);              /* queue overflows    */
void    i2c_slave_poll(uint32_t now_ms, uint32_t timeout_ms);

#endif /* I2C_SLAVE_H */
