/*
 * regmap.h  -  IMP protocol core: common registers + dispatch to the
 *              selected module driver.
 */
#ifndef REGMAP_H
#define REGMAP_H

#include <stdint.h>
#include "module_if.h"

void    regmap_init(const imp_module_t *module, uint8_t addr7, uint8_t cfg_saved);
uint8_t regmap_read(uint8_t reg);            /* ISR context (I2C read callback) */
void    regmap_process(uint32_t now_ms);     /* main loop: handle queued writes */
void    regmap_set_module(const imp_module_t *module);  /* sensor swapped */

#endif /* REGMAP_H */
