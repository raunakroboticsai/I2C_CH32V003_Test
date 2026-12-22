/*
 * app_config.h  -  Per-module build configuration (the ONLY file you
 *                  normally edit when making a new module).
 *
 * Target board : WeAct Studio CH32V003F4U6 Core Board V1.0
 * MCU          : CH32V003F4U6 (QFN20), 48 MHz HSI, 16 KB flash, 2 KB RAM
 *
 * Pin usage on this board (verified against WeAct schematic V1.0 and
 * the CH32V003 datasheet pin table):
 *
 *   Header  MCU pin  Use in this firmware
 *   ------  -------  ---------------------------------------------------
 *   C1      PC1      I2C1 SDA  (default mapping, 5V-tolerant "FT" pin)
 *   C2      PC2      I2C1 SCL  (default mapping, 5V-tolerant "FT" pin)
 *   C3      PC3      Buzzer output (module output pin)
 *   C4      PC4      On-board blue LED (status/heartbeat)
 *   D5      PD5      USART1 TX debug log, 115200 8N1 (optional)
 *   D1/DIO  PD1      SWIO programming pin - DO NOT USE FOR I/O
 *   D7/NR   PD7      NRST reset pin       - DO NOT USE FOR I/O
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "imp_protocol.h"

/* ---------- Firmware identity ---------- */
#define APP_FW_VERSION          0x20        /* v2.0: automatic addressing */

/* ---------- I2C ---------- */
/* 1 = plug and play: the master assigns the address (DaisyChainMaster).
 *     Flash the same firmware to every board, nothing to set per board.
 * 0 = v1 behaviour: fixed/saved address below (BuzzerMaster, one board). */
#ifndef APP_AUTO_ADDRESS
#define APP_AUTO_ADDRESS        1
#endif

/* Only for APP_AUTO_ADDRESS 0: address used when nothing is saved in flash.
 * Change here, or at run time via NEW_ADDR + SYS_CMD (see protocol). */
#define APP_I2C_DEFAULT_ADDR    0x20
#define APP_I2C_BUS_TIMEOUT_MS  35          /* stuck-bus recovery (SMBus uses 25-35 ms) */

/* ---------- Module selection ----------
 * Exactly one module per board in this prototype. */
#define APP_MODULE_DIGITAL_OUT  1

/* ---------- DIGITAL_OUT module pin ---------- */
#define DOUT_GPIO_PORT          GPIOC
#define DOUT_GPIO_PIN           GPIO_Pin_3
#define DOUT_GPIO_RCC           RCC_APB2Periph_GPIOC
/* 1 = output HIGH turns the device on (bare buzzer + NPN transistor,
 *     most "high-level trigger" modules).
 * 0 = output LOW turns the device on ("low-level trigger" buzzer or
 *     relay modules, common with a PNP transistor on board). */
#define DOUT_ACTIVE_HIGH        1
/* Passive buzzer: ON plays a tone of this frequency on PC3 (TIM1 CH3 PWM).
 * 0 = plain HIGH/LOW output (active buzzer, relay). Passive buzzers are
 * usually loudest around 2000-4000 Hz. */
#ifndef DOUT_TONE_HZ
#define DOUT_TONE_HZ            2700
#endif

/* ---------- Status LED (on-board, PC4 -> 10k -> LED -> GND) ---------- */
#define LED_GPIO_PORT           GPIOC
#define LED_GPIO_PIN            GPIO_Pin_4
#define LED_GPIO_RCC            RCC_APB2Periph_GPIOC

/* ---------- Debug log on USART1 TX = PD5 ----------
 * 1 = enabled (connect WCH-LinkE RX to the D5 pin), 0 = disabled. */
#define APP_LOG_ENABLE          1
#define APP_LOG_BAUD            115200

/* ---------- Watchdog ---------- */
#define APP_WATCHDOG_ENABLE     1           /* ~1 s independent watchdog */

#endif /* APP_CONFIG_H */
