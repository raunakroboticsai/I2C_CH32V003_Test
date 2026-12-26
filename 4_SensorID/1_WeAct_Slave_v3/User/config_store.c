/*
 * config_store.c  -  Persistent config using the CH32V003 fast-page
 *                    flash API (FLASH_ROM_ERASE / FLASH_ROM_WRITE, 64-byte
 *                    pages) from the WCH Standard Peripheral Library.
 *
 * Layout of the page (16 x 32-bit words):
 *   word 0 : magic 'IMP1'
 *   word 1 : I2C address (low byte)
 *   word 2 : ~word1  (integrity check)
 *   rest   : 0xFFFFFFFF (reserved for future settings)
 */
#include "ch32v00x.h"
#include "config_store.h"

#define CFG_PAGE_ADDR   0x08003FC0u          /* last 64 bytes of 16 KB flash */
#define CFG_PAGE_SIZE   64u
#define CFG_MAGIC       0x31504D49u          /* "IMP1" little-endian */

/* Symbols from the WCH Link.ld: end of the firmware image in flash */
extern uint32_t _data_lma;
extern uint32_t _data_vma;
extern uint32_t _edata;

uint8_t config_area_free(void)
{
    uint32_t image_end = (uint32_t)&_data_lma +
                         ((uint32_t)&_edata - (uint32_t)&_data_vma);
    /* Link.ld places flash at 0x00000000 (alias of 0x08000000) */
    return (image_end & 0x00FFFFFFu) <= (CFG_PAGE_ADDR & 0x00FFFFFFu);
}

uint8_t config_load(app_cfg_t *cfg)
{
    const volatile uint32_t *p = (const volatile uint32_t *)CFG_PAGE_ADDR;
    if (p[0] != CFG_MAGIC)               return 0;
    if ((p[1] ^ p[2]) != 0xFFFFFFFFu)    return 0;
    cfg->i2c_addr = (uint8_t)(p[1] & 0x7Fu);
    return 1;
}

uint8_t config_erase(void)
{
    if (!config_area_free()) return 0;
    return FLASH_ROM_ERASE(CFG_PAGE_ADDR, CFG_PAGE_SIZE) == FLASH_COMPLETE;
}

uint8_t config_save(const app_cfg_t *cfg)
{
    uint32_t buf[CFG_PAGE_SIZE / 4];
    uint32_t i;
    app_cfg_t check;

    if (!config_area_free()) return 0;

    for (i = 0; i < CFG_PAGE_SIZE / 4; i++) buf[i] = 0xFFFFFFFFu;
    buf[0] = CFG_MAGIC;
    buf[1] = cfg->i2c_addr;
    buf[2] = ~buf[1];

    if (FLASH_ROM_ERASE(CFG_PAGE_ADDR, CFG_PAGE_SIZE) != FLASH_COMPLETE) return 0;
    if (FLASH_ROM_WRITE(CFG_PAGE_ADDR, buf, CFG_PAGE_SIZE) != FLASH_COMPLETE) return 0;

    return config_load(&check) && check.i2c_addr == cfg->i2c_addr;
}
