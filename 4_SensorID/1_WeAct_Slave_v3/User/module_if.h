/*
 * module_if.h  -  Interface every IMP module driver implements.
 *
 * To add a new sensor type (v3, chosen at run time by its ID resistor):
 *   1. Copy mod_touch.c/.h to mod_<name>.c/.h
 *   2. Fill in an imp_module_t with your functions
 *   3. Add its IMP_TYPE_xxx and registers (0x10-0x3F) to imp_protocol.h
 *   4. Add its ID range in app_config.h / sensor_id.c and its entry in main.c
 * The I2C driver, register map, address handling and flash config
 * are shared and never need to change.
 */
#ifndef MODULE_IF_H
#define MODULE_IF_H

#include <stdint.h>

typedef struct {
    uint8_t     type;                        /* IMP_TYPE_xxx                    */
    const char *name;                        /* for the debug log               */

    void    (*init)(void);                   /* configure pins/peripherals      */
    void    (*task)(uint32_t now_ms);        /* called every main-loop pass     */

    /* INTERRUPT context: return the value of a module register (0x10-0x3F).
     * Must be fast and side-effect free. Return 0 for unused registers. */
    uint8_t (*read)(uint8_t reg);

    /* MAIN-LOOP context: write one module register.
     * Return IMP_RES_OK / IMP_RES_BAD_REG / IMP_RES_BAD_VALUE / IMP_RES_READ_ONLY */
    uint8_t (*write)(uint8_t reg, uint8_t value, uint32_t now_ms);

    /* Summary for STATUS.ACTIVE (output on / data valid). */
    uint8_t (*is_active)(void);

    /* Release the port pin (input, no pull) before another driver starts. */
    void    (*deinit)(void);
} imp_module_t;

#endif /* MODULE_IF_H */
