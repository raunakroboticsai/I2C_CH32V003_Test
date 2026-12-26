/* One simulated board: the REAL v3 slave sources on stub hardware, plus a
 * model of the sensor port: ID resistor (ADC level), touch output, DHT11. */
#include "ch32v00x.h"
#include "app_config.h"
#include "imp_protocol.h"
#include "i2c_slave.h"
#include "regmap.h"
#include "enumeration.h"
#include "config_store.h"
#include "sensor_port.h"
I2C_TypeDef fake_i2c; GPIO_TypeDef fake_gpioc, fake_gpiod; ADC_TypeDef fake_adc1;
int fake_pin = 0, fake_mode = GPIO_Mode_IN_FLOATING, fake_adc = 1023;
static uint32_t now, uid;
uint32_t hal_millis(void){return now;} void hal_led_activity(void){} uint32_t hal_uid32(void){return uid;}
void hal_reset(void){} void log_str(const char*s){(void)s;} void log_hex8(uint8_t v){(void)v;} void log_line(const char*s){(void)s;}
uint8_t config_load(app_cfg_t*c){(void)c;return 0;} uint8_t config_save(const app_cfg_t*c){(void)c;return 0;}
uint8_t config_erase(void){return 0;} uint8_t config_area_free(void){return 1;}

/* ---- sensor on the port ---- */
static int sensor;                  /* IMP_TYPE_xxx physically plugged in (0 = nothing) */
static int touch_out;               /* TTP223B output level */
static int conflicts;               /* MCU drives the pin while a touch sensor drives it too */
static int dht_alive = 1, dht_hum = 58, dht_temp = 27, dht_tdec = 3, dht_bad;
static uint64_t us = 1;             /* simulated microseconds (SysTick accesses), 0 = never */
static uint64_t dht_t0;             /* start of the DHT answer, 0 = idle */
static uint32_t low_since_ms; static int dht_low;
static SysTick_Type st = {0, 0, 0, 47999};

static int driving(void){ return fake_mode == GPIO_Mode_Out_PP || fake_mode == GPIO_Mode_AF_PP; }

static int dht_wave(void)           /* line level the DHT11 produces now */
{
    static uint8_t b[5];
    int64_t t;
    if (!dht_t0) return 1;
    t = (int64_t)(us - dht_t0);
    if (t < 30)  return 1;
    if (t < 110) return 0;
    if (t < 190) return 1;
    t -= 190;
    b[0] = (uint8_t)dht_hum; b[1] = 0; b[2] = (uint8_t)dht_temp; b[3] = (uint8_t)dht_tdec;
    b[4] = (uint8_t)(b[0] + b[1] + b[2] + b[3] + (dht_bad ? 1 : 0));
    for (int i = 0; i < 40; i++) {
        int one = (b[i / 8] >> (7 - i % 8)) & 1;
        int len = 50 + (one ? 70 : 27);
        if (t < 50)  return 0;
        if (t < len) return 1;
        t -= len;
    }
    if (t < 50) return 0;
    dht_t0 = 0;
    return 1;
}

uint8_t fake_port_line(void)
{
    if (driving()) {
        if (sensor == IMP_TYPE_DIGITAL_IN) conflicts++;
        return (uint8_t)fake_pin;
    }
    if (sensor == IMP_TYPE_DIGITAL_IN) return (uint8_t)touch_out;
    if (sensor == IMP_TYPE_DHT11) {
        if (fake_mode == GPIO_Mode_Out_OD && !fake_pin) return 0;
        return dht_alive ? (uint8_t)dht_wave() : 1;        /* module pull-up */
    }
    if (fake_mode == GPIO_Mode_Out_OD) return (uint8_t)fake_pin;
    return fake_mode == GPIO_Mode_IPU ? 1 : 0;
}

void fake_port_latch(int level)
{
    if (fake_mode == GPIO_Mode_Out_OD && sensor == IMP_TYPE_DHT11) {
        if (!level && fake_pin) { low_since_ms = now; dht_low = 1; }
        if (level && !fake_pin && dht_low) { dht_low = 0; if (now - low_since_ms >= 18) dht_t0 = us; }
    }
    fake_pin = level;
}

SysTick_Type *fake_systick(void)
{
    us++;
    st.CNT = (uint32_t)((us * 48u) % 48000u);
    fake_gpioc.INDR = fake_port_line() ? 8u : 0u;
    return &st;
}

/* ---- I2C ---- */
void I2C1_EV_IRQHandler(void); void I2C1_ER_IRQHandler(void);
static void ev(uint16_t s1,uint16_t s2){fake_i2c.STAR1=s1;fake_i2c.STAR2=s2;I2C1_EV_IRQHandler();}
void s_boot(uint32_t u){ const imp_module_t *m; uid=u; fake_mode=GPIO_Mode_IN_FLOATING; m=port_init(); enum_init();
  i2c_slave_set_group(IMP_ADDR_GROUP,enum_on_write); regmap_init(m,IMP_ADDR_PARK,0); i2c_slave_init(IMP_ADDR_PARK,regmap_read); }
int  s_match(uint8_t a){ return ((fake_i2c.OADDR1>>1)&0x7F)==a || ((fake_i2c.OADDR2&1)&&((fake_i2c.OADDR2>>1)&0x7F)==a); }
void s_addr(int rd){ ev(I2C_STAR1_ADDR, rd?I2C_STAR2_TRA:0); }
void s_rx(uint8_t b){ fake_i2c.DATAR=b; ev(I2C_STAR1_RXNE,0); }
uint8_t s_tx(void){ ev(I2C_STAR1_TXE,I2C_STAR2_TRA); return (uint8_t)fake_i2c.DATAR; }
void s_endread(void){ ev(I2C_STAR1_TXE,I2C_STAR2_TRA); fake_i2c.STAR1=I2C_STAR1_AF; I2C1_ER_IRQHandler(); }
void s_stop(void){ ev(I2C_STAR1_STOPF,0); }
void s_loop(uint32_t t){ now=t; regmap_process(now); port_task(now); i2c_slave_poll(now,35); enum_task(); }
int  s_pin(void){ return driving() ? fake_pin : -1; }
uint8_t s_address(void){ return i2c_slave_get_address(); }
/* plug a sensor: type and the ADC level its ID resistor gives */
void s_sensor(int type, int adc){ sensor = type; fake_adc = adc; }
void s_touch(int level){ touch_out = level; }
void s_dht(int alive, int hum, int temp, int bad){ dht_alive = alive; dht_hum = hum; dht_temp = temp; dht_bad = bad; }
int  s_conflicts(void){ return conflicts; }
uint8_t s_type(void){ return port_module()->type; }
