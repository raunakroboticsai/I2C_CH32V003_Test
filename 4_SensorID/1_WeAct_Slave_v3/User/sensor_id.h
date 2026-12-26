/*
 * sensor_id.h  -  Finds which sensor is on the port from its ID resistor.
 *
 * The ID pin (D3) is pulled up (internal or external 10k); the sensor
 * carries a resistor from ID to GND. The voltage divider gives a level
 * that the ADC reads and sensor_id_classify() turns into an IMP_TYPE_xxx.
 */
#ifndef SENSOR_ID_H
#define SENSOR_ID_H

#include <stdint.h>

void     sensor_id_init(void);
uint16_t sensor_id_sample(void);              /* 8-sample average, 0..1023 */
uint8_t  sensor_id_classify(uint16_t raw);    /* IMP_TYPE_xxx */
uint8_t  sensor_id_level(void);               /* last level >> 2, for the master (ISR safe) */

/* Main loop. Returns 1 every APP_ID_CHECK_MS with the measured type in *type. */
uint8_t  sensor_id_poll(uint32_t now_ms, uint8_t *type);

#endif /* SENSOR_ID_H */
