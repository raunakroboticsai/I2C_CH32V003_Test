/*
 * hal_board.h  -  Board services: millisecond tick, status LED,
 *                 watchdog, debug log, unique ID.
 */
#ifndef HAL_BOARD_H
#define HAL_BOARD_H

#include <stdint.h>

void     hal_init(void);
uint32_t hal_millis(void);
void     hal_watchdog_feed(void);
void     hal_led_set(uint8_t on);
void     hal_led_activity(void);   /* short flash on I2C traffic   */
void     hal_led_task(uint8_t waiting); /* main loop; 1 = no address yet: fast blink */
uint32_t hal_uid32(void);          /* 32-bit fingerprint of the UID */
void     hal_reset(void);

/* Tiny logger (no printf, keeps flash use low) */
void log_str(const char *s);
void log_hex8(uint8_t v);
void log_line(const char *s);        /* string + CRLF               */

#endif /* HAL_BOARD_H */
