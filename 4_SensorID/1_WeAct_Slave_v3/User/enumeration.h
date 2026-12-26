/*
 * enumeration.h  -  Automatic I2C address assignment (slave side).
 *
 * Uses only SDA/SCL: boards are told apart by the unique ID that WCH
 * programs into every chip, so all boards run the SAME firmware image.
 *
 *   power-up          no private address, only the shared GROUP address
 *   ENUM_SEARCH       matching boards start to ACK the PROBE address
 *   ENUM_ASSIGN       the one board with this UID takes a private address
 *   ENUM_RESET        every board forgets its address
 *
 * The address is kept in RAM only. The master remembers UID -> address.
 */
#ifndef ENUMERATION_H
#define ENUMERATION_H

#include <stdint.h>
#include "i2c_slave.h"

void    enum_init(void);
uint8_t enum_on_write(const i2c_write_txn_t *t);  /* INTERRUPT context, 1 = consumed */
uint8_t enum_is_assigned(void);
void    enum_release(void);                       /* forget the address */
void    enum_task(void);                          /* main loop: log address changes */

#endif /* ENUMERATION_H */
