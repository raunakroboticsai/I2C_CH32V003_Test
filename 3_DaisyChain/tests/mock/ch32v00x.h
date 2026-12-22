/* Host-side stub of the WCH headers, ONLY for logic testing on a PC */
#pragma once
#include <stdint.h>
#define __IO volatile
typedef struct { __IO uint16_t CTLR1, CTLR2, OADDR1, OADDR2, DATAR, STAR1, STAR2, CKCFGR; } I2C_TypeDef;
extern I2C_TypeDef fake_i2c;
#define I2C1 (&fake_i2c)
#define I2C_CTLR1_PE 0x0001
#define I2C_CTLR1_SWRST 0x8000
#define I2C_OADDR2_ENDUAL 0x01
#define I2C_STAR1_ADDR 0x0002
#define I2C_STAR1_BTF 0x0004
#define I2C_STAR1_STOPF 0x0010
#define I2C_STAR1_RXNE 0x0040
#define I2C_STAR1_TXE 0x0080
#define I2C_STAR1_BERR 0x0100
#define I2C_STAR1_ARLO 0x0200
#define I2C_STAR1_AF 0x0400
#define I2C_STAR1_OVR 0x0800
#define I2C_STAR1_PECERR 0x1000
#define I2C_STAR2_BUSY 0x0002
#define I2C_STAR2_TRA 0x0004
#define I2C_AcknowledgedAddress_7bit 0x4000
typedef struct { uint32_t I2C_ClockSpeed; uint16_t I2C_Mode, I2C_DutyCycle, I2C_OwnAddress1, I2C_Ack, I2C_AcknowledgedAddress; } I2C_InitTypeDef;
typedef struct { uint16_t GPIO_Pin; int GPIO_Speed; int GPIO_Mode; } GPIO_InitTypeDef;
typedef struct { int x; } GPIO_TypeDef;
extern GPIO_TypeDef fake_gpioc; extern int fake_pin;
#define GPIOC (&fake_gpioc)
#define GPIO_Pin_1 2
#define GPIO_Pin_2 4
#define GPIO_Pin_3 8
#define GPIO_Mode_AF_OD 0
#define GPIO_Mode_Out_PP 1
#define GPIO_Speed_50MHz 0
#define GPIO_Speed_2MHz 0
#define RCC_APB2Periph_GPIOC 0
#define RCC_APB2Periph_AFIO 0
#define RCC_APB1Periph_I2C1 0
#define I2C_Mode_I2C 0
#define I2C_DutyCycle_2 0
#define I2C_Ack_Enable 1
#define I2C_IT_EVT 1
#define I2C_IT_BUF 2
#define I2C_IT_ERR 4
#define ENABLE 1
typedef enum { Bit_RESET = 0, Bit_SET } BitAction;
static inline void RCC_APB2PeriphClockCmd(int a, int b){(void)a;(void)b;}
static inline void RCC_APB1PeriphClockCmd(int a, int b){(void)a;(void)b;}
static inline void GPIO_Init(GPIO_TypeDef*p, GPIO_InitTypeDef*g){(void)p;(void)g;}
static inline void GPIO_WriteBit(GPIO_TypeDef*p,uint16_t pin,BitAction v){(void)p;(void)pin;fake_pin=v;}
static inline uint8_t GPIO_ReadInputDataBit(GPIO_TypeDef*p,uint16_t pin){(void)p;(void)pin;return fake_pin;}
static inline void I2C_Init(I2C_TypeDef*i, I2C_InitTypeDef*s){ i->OADDR1 = s->I2C_AcknowledgedAddress | s->I2C_OwnAddress1; }
static inline void I2C_Cmd(I2C_TypeDef*i,int e){(void)e; i->CTLR1 |= 1;}
static inline void I2C_AcknowledgeConfig(I2C_TypeDef*i,int e){(void)i;(void)e;}
static inline void I2C_ITConfig(I2C_TypeDef*i,int f,int e){(void)i;(void)f;(void)e;}
#define I2C1_EV_IRQn 30
#define I2C1_ER_IRQn 31
static inline void NVIC_SetPriority(int n,int p){(void)n;(void)p;}
static inline void NVIC_EnableIRQ(int n){(void)n;}
static inline void NVIC_DisableIRQ(int n){(void)n;}
