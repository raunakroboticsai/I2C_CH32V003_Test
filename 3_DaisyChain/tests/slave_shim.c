/* One simulated board: the REAL slave sources on stub hardware registers. */
#include "ch32v00x.h"
#include "app_config.h"
#include "i2c_slave.h"
#include "regmap.h"
#include "enumeration.h"
#include "config_store.h"
#include "mod_digital_out.h"
I2C_TypeDef fake_i2c; GPIO_TypeDef fake_gpioc; int fake_pin;
static uint32_t now, uid;
uint32_t hal_millis(void){return now;} void hal_led_activity(void){} uint32_t hal_uid32(void){return uid;}
void hal_reset(void){} void log_str(const char*s){(void)s;} void log_hex8(uint8_t v){(void)v;} void log_line(const char*s){(void)s;}
uint8_t config_load(app_cfg_t*c){(void)c;return 0;} uint8_t config_save(const app_cfg_t*c){(void)c;return 0;}
uint8_t config_erase(void){return 0;} uint8_t config_area_free(void){return 1;}
void I2C1_EV_IRQHandler(void); void I2C1_ER_IRQHandler(void);
static void ev(uint16_t s1,uint16_t s2){fake_i2c.STAR1=s1;fake_i2c.STAR2=s2;I2C1_EV_IRQHandler();}
void s_boot(uint32_t u){ uid=u; g_mod_digital_out.init(); enum_init(); i2c_slave_set_group(IMP_ADDR_GROUP,enum_on_write);
  regmap_init(&g_mod_digital_out,IMP_ADDR_PARK,0); i2c_slave_init(IMP_ADDR_PARK,regmap_read); }
int  s_match(uint8_t a){ return ((fake_i2c.OADDR1>>1)&0x7F)==a || ((fake_i2c.OADDR2&1)&&((fake_i2c.OADDR2>>1)&0x7F)==a); }
void s_addr(int rd){ ev(I2C_STAR1_ADDR, rd?I2C_STAR2_TRA:0); }
void s_rx(uint8_t b){ fake_i2c.DATAR=b; ev(I2C_STAR1_RXNE,0); }
uint8_t s_tx(void){ ev(I2C_STAR1_TXE,I2C_STAR2_TRA); return (uint8_t)fake_i2c.DATAR; }
void s_endread(void){ ev(I2C_STAR1_TXE,I2C_STAR2_TRA); fake_i2c.STAR1=I2C_STAR1_AF; I2C1_ER_IRQHandler(); }
void s_stop(void){ ev(I2C_STAR1_STOPF,0); }
void s_loop(uint32_t t){ now=t; regmap_process(now); g_mod_digital_out.task(now); i2c_slave_poll(now,35); enum_task(); }
int  s_pin(void){ return fake_pin; }
uint8_t s_address(void){ return i2c_slave_get_address(); }
