/*
 * mod_none.c  -  Port pin left as an input, every module register reads 0.
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "mod_none.h"

static void none_init(void)
{
    GPIO_InitTypeDef g = {0};
    RCC_APB2PeriphClockCmd(DOUT_GPIO_RCC, ENABLE);
    g.GPIO_Pin  = DOUT_GPIO_PIN;
    g.GPIO_Mode = GPIO_Mode_IN_FLOATING;
    GPIO_Init(DOUT_GPIO_PORT, &g);
}

static void    none_task(uint32_t now_ms)                         { (void)now_ms; }
static uint8_t none_read(uint8_t reg)                             { (void)reg; return 0; }
static uint8_t none_write(uint8_t r, uint8_t v, uint32_t now_ms)  { (void)r; (void)v; (void)now_ms; return IMP_RES_BAD_REG; }
static uint8_t none_is_active(void)                               { return 0; }
static void    none_deinit(void)                                  { }

const imp_module_t g_mod_none = {
    IMP_TYPE_NONE, "NONE",
    none_init, none_task, none_read, none_write, none_is_active, none_deinit,
};

const imp_module_t g_mod_unknown = {
    IMP_TYPE_UNKNOWN, "UNKNOWN_ID",
    none_init, none_task, none_read, none_write, none_is_active, none_deinit,
};
