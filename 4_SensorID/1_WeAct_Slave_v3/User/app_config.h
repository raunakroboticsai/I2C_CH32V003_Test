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
 *   C3      PC3      Sensor port SIG (buzzer, touch, DHT11)
 *   D3      PD3      Sensor port ID  (ADC channel 4, ID resistor to GND)
 *   C4      PC4      On-board blue LED (status/heartbeat)
 *   D5      PD5      USART1 TX debug log, 115200 8N1 (optional)
 *   D1/DIO  PD1      SWIO programming pin - DO NOT USE FOR I/O
 *   D7/NR   PD7      NRST reset pin       - DO NOT USE FOR I/O
 */
#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "imp_protocol.h"

/* ---------- Firmware identity ---------- */
#define APP_FW_VERSION          0x30        /* v3.0: sensor found by ID resistor */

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

/* ---------- Sensor port ----------
 * 4 wires: 3V3, GND, SIG (C3), ID (D3). Power sensors from 3.3V: C3 is
 * NOT 5V tolerant. Each sensor has an ID resistor from ID to GND:
 *     open = no sensor, 1k = buzzer, 4.7k = touch, 100k = DHT11
 * The firmware reads the ID pin every APP_ID_CHECK_MS and switches driver.
 */
#define ID_GPIO_PORT            GPIOD
#define ID_GPIO_PIN             GPIO_Pin_3
#define ID_GPIO_RCC             RCC_APB2Periph_GPIOD
#define ID_ADC_CHANNEL          ADC_Channel_4      /* PD3 = A4 */
#define APP_ID_CHECK_MS         500

/* 0 = use the chip's internal pull-up on D3 (nothing else to fit).
 * 1 = external 10k from D3 to 3V3 (more precise, room for more types). */
#ifndef APP_ID_EXT_PULLUP
#define APP_ID_EXT_PULLUP       0
#endif

/* ID ranges, 10-bit ADC (0..1023). The log and the master's "list" show
 * the measured level (ADC/4) so the ranges can be checked on real boards. */
#if APP_ID_EXT_PULLUP          /* 10k:  1k ~93, 4.7k ~327, 100k ~930, open 1023 */
#define ID_BUZZER_MAX           140
#define ID_TOUCH_MIN            250
#define ID_TOUCH_MAX            420
#define ID_DHT11_MIN            860
#define ID_DHT11_MAX            985
#define ID_NONE_MIN             995
#else                          /* internal ~20-80k: 1k ~15-50, 4.7k ~60-200, 100k ~560-850 */
#define ID_BUZZER_MAX           55
#define ID_TOUCH_MIN            56
#define ID_TOUCH_MAX            320
#define ID_DHT11_MIN            450
#define ID_DHT11_MAX            905
#define ID_NONE_MIN             930
#endif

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
