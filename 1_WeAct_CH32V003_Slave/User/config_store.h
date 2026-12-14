/*
 * config_store.h  -  Persistent module configuration in the last
 *                    64-byte flash page (0x08003FC0 - 0x08003FFF).
 */
#ifndef CONFIG_STORE_H
#define CONFIG_STORE_H

#include <stdint.h>

typedef struct {
    uint8_t i2c_addr;       /* saved 7-bit address */
} app_cfg_t;

uint8_t config_load(app_cfg_t *cfg);        /* 1 = valid config found  */
uint8_t config_save(const app_cfg_t *cfg);  /* 1 = saved and verified  */
uint8_t config_erase(void);                 /* 1 = erased              */
uint8_t config_area_free(void);             /* 1 = firmware does not overlap the page */

#endif /* CONFIG_STORE_H */
