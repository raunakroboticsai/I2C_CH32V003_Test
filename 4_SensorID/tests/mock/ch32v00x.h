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
typedef struct { __IO uint32_t INDR; int x; } GPIO_TypeDef;
extern GPIO_TypeDef fake_gpioc, fake_gpiod; extern int fake_pin, fake_mode, fake_adc;
#define GPIOC (&fake_gpioc)
#define GPIOD (&fake_gpiod)
#define GPIO_Pin_1 2
#define GPIO_Pin_2 4
#define GPIO_Pin_3 8
#define GPIO_Mode_AF_OD 0
#define GPIO_Mode_Out_PP 1
#define GPIO_Mode_AIN 2
#define GPIO_Mode_IPU 3
#define GPIO_Mode_IPD 4
#define GPIO_Mode_IN_FLOATING 5
#define GPIO_Mode_Out_OD 6
#define GPIO_Mode_AF_PP 7
#define GPIO_Speed_10MHz 0
#define RCC_APB2Periph_GPIOD 0
#define RCC_APB2Periph_ADC1 0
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
/* Only the sensor port pin (GPIOC pin 3) is modelled; the shim computes the line. */
void    fake_port_latch(int level);
uint8_t fake_port_line(void);
static inline void GPIO_Init(GPIO_TypeDef*p, GPIO_InitTypeDef*g){ if(p==GPIOC && (g->GPIO_Pin&8)) fake_mode=g->GPIO_Mode; }
static inline void GPIO_WriteBit(GPIO_TypeDef*p,uint16_t pin,BitAction v){ if(p==GPIOC&&(pin&8)) fake_port_latch(v); }
static inline void GPIO_SetBits(GPIO_TypeDef*p,uint16_t pin){ if(p==GPIOC&&(pin&8)) fake_port_latch(1); }
static inline void GPIO_ResetBits(GPIO_TypeDef*p,uint16_t pin){ if(p==GPIOC&&(pin&8)) fake_port_latch(0); }
static inline uint8_t GPIO_ReadInputDataBit(GPIO_TypeDef*p,uint16_t pin){(void)p;(void)pin;return fake_port_line();}
/* ADC: returns the board's simulated ID level */
typedef struct { uint32_t ADC_Mode; int ADC_ScanConvMode, ADC_ContinuousConvMode; uint32_t ADC_ExternalTrigConv, ADC_DataAlign; uint8_t ADC_NbrOfChannel; } ADC_InitTypeDef;
typedef struct { int x; } ADC_TypeDef; extern ADC_TypeDef fake_adc1;
#define ADC1 (&fake_adc1)
#define DISABLE 0
#define ADC_Mode_Independent 0
#define ADC_ExternalTrigConv_None 0
#define ADC_DataAlign_Right 0
#define ADC_Channel_4 4
#define ADC_SampleTime_241Cycles 7
#define ADC_FLAG_EOC 2
#define RCC_PCLK2_Div8 0
static inline void RCC_ADCCLKConfig(int d){(void)d;}
static inline void ADC_DeInit(ADC_TypeDef*a){(void)a;}
static inline void ADC_Init(ADC_TypeDef*a,ADC_InitTypeDef*i){(void)a;(void)i;}
static inline void ADC_RegularChannelConfig(ADC_TypeDef*a,uint8_t c,uint8_t r,uint8_t t){(void)a;(void)c;(void)r;(void)t;}
static inline void ADC_Cmd(ADC_TypeDef*a,int e){(void)a;(void)e;}
static inline void ADC_ResetCalibration(ADC_TypeDef*a){(void)a;}
static inline int  ADC_GetResetCalibrationStatus(ADC_TypeDef*a){(void)a;return 0;}
static inline void ADC_StartCalibration(ADC_TypeDef*a){(void)a;}
static inline int  ADC_GetCalibrationStatus(ADC_TypeDef*a){(void)a;return 0;}
static inline void ADC_SoftwareStartConvCmd(ADC_TypeDef*a,int e){(void)a;(void)e;}
static inline int  ADC_GetFlagStatus(ADC_TypeDef*a,uint8_t f){(void)a;(void)f;return 1;}
static inline uint16_t ADC_GetConversionValue(ADC_TypeDef*a){(void)a;return (uint16_t)fake_adc;}
/* SysTick: every access is 1 us of simulated time (drives the DHT11 waveform) */
typedef struct { uint32_t CTLR, SR, CNT, CMP; } SysTick_Type;
SysTick_Type *fake_systick(void);
#define SysTick (fake_systick())
#define SystemCoreClock 48000000u
static inline void __disable_irq(void){}
static inline void __enable_irq(void){}
static inline void I2C_Init(I2C_TypeDef*i, I2C_InitTypeDef*s){ i->OADDR1 = s->I2C_AcknowledgedAddress | s->I2C_OwnAddress1; }
static inline void I2C_Cmd(I2C_TypeDef*i,int e){(void)e; i->CTLR1 |= 1;}
static inline void I2C_AcknowledgeConfig(I2C_TypeDef*i,int e){(void)i;(void)e;}
static inline void I2C_ITConfig(I2C_TypeDef*i,int f,int e){(void)i;(void)f;(void)e;}
#define I2C1_EV_IRQn 30
#define I2C1_ER_IRQn 31
static inline void NVIC_SetPriority(int n,int p){(void)n;(void)p;}
static inline void NVIC_EnableIRQ(int n){(void)n;}
static inline void NVIC_DisableIRQ(int n){(void)n;}
