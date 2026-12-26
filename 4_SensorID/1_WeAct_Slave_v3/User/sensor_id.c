/*
 * sensor_id.c  -  ID resistor on D3 (PD3, ADC channel 4) -> sensor type.
 *
 * Internal pull-up mode: the pin stays an input with pull-up and the ADC
 * samples it directly (the analog path is connected in input mode too).
 * External 10k mode: the pin is a plain analog input.
 */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "sensor_id.h"

static volatile uint8_t s_level = 0xFF;
static uint32_t         s_next_ms;

void sensor_id_init(void)
{
    GPIO_InitTypeDef g = {0};
    ADC_InitTypeDef  a = {0};

    RCC_APB2PeriphClockCmd(ID_GPIO_RCC | RCC_APB2Periph_ADC1, ENABLE);
    RCC_ADCCLKConfig(RCC_PCLK2_Div8);                 /* 48 MHz / 8 = 6 MHz */

    g.GPIO_Pin   = ID_GPIO_PIN;
#if APP_ID_EXT_PULLUP
    g.GPIO_Mode  = GPIO_Mode_AIN;
#else
    g.GPIO_Mode  = GPIO_Mode_IPU;
#endif
    g.GPIO_Speed = GPIO_Speed_2MHz;
    GPIO_Init(ID_GPIO_PORT, &g);

    ADC_DeInit(ADC1);
    a.ADC_Mode               = ADC_Mode_Independent;
    a.ADC_ScanConvMode       = DISABLE;
    a.ADC_ContinuousConvMode = DISABLE;
    a.ADC_ExternalTrigConv   = ADC_ExternalTrigConv_None;
    a.ADC_DataAlign          = ADC_DataAlign_Right;
    a.ADC_NbrOfChannel       = 1;
    ADC_Init(ADC1, &a);
    /* Longest sample time: the source (pull-up + ID resistor) is up to ~100k. */
    ADC_RegularChannelConfig(ADC1, ID_ADC_CHANNEL, 1, ADC_SampleTime_241Cycles);
    ADC_Cmd(ADC1, ENABLE);

    ADC_ResetCalibration(ADC1);
    while (ADC_GetResetCalibrationStatus(ADC1)) { }
    ADC_StartCalibration(ADC1);
    while (ADC_GetCalibrationStatus(ADC1)) { }
}

uint16_t sensor_id_sample(void)
{
    uint32_t sum = 0;
    uint8_t  i;
    for (i = 0; i < 8; i++) {
        uint16_t guard = 0;
        ADC_SoftwareStartConvCmd(ADC1, ENABLE);
        while (!ADC_GetFlagStatus(ADC1, ADC_FLAG_EOC) && ++guard < 20000u) { }
        sum += ADC_GetConversionValue(ADC1);           /* reading clears EOC */
    }
    sum /= 8u;
    s_level = (uint8_t)(sum >> 2);
    return (uint16_t)sum;
}

uint8_t sensor_id_classify(uint16_t raw)
{
    if (raw <= ID_BUZZER_MAX)                       return IMP_TYPE_DIGITAL_OUT;
    if (raw >= ID_TOUCH_MIN && raw <= ID_TOUCH_MAX) return IMP_TYPE_DIGITAL_IN;
    if (raw >= ID_DHT11_MIN && raw <= ID_DHT11_MAX) return IMP_TYPE_DHT11;
    if (raw >= ID_NONE_MIN)                         return IMP_TYPE_NONE;
    return IMP_TYPE_UNKNOWN;
}

uint8_t sensor_id_level(void) { return s_level; }

uint8_t sensor_id_poll(uint32_t now_ms, uint8_t *type)
{
    if ((int32_t)(now_ms - s_next_ms) < 0) return 0;
    s_next_ms = now_ms + APP_ID_CHECK_MS;
    *type = sensor_id_classify(sensor_id_sample());
    return 1;
}
