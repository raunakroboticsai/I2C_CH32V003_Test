/*
 * sensor_port.h  -  Runs the right driver for the sensor on the port and
 *                   switches when the sensor is swapped.
 */
#ifndef SENSOR_PORT_H
#define SENSOR_PORT_H

#include <stdint.h>
#include "module_if.h"

const imp_module_t *port_init(void);       /* read the ID once, start its driver */
void                port_task(uint32_t now_ms);
const imp_module_t *port_module(void);

#endif /* SENSOR_PORT_H */
