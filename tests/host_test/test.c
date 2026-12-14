#include <stdio.h>
#include <assert.h>
#include "ch32v00x.h"
#include "imp_protocol.h"
#include "i2c_slave.h"
#include "regmap.h"
#include "config_store.h"
#include "mod_digital_out.h"
I2C_TypeDef fake_i2c; GPIO_TypeDef fake_gpioc; int fake_pin;
static uint32_t now;
/* hal stubs */
uint32_t hal_millis(void){return now;} void hal_led_activity(void){} uint32_t hal_uid32(void){return 0x11223344;}
void hal_reset(void){} void log_str(const char*s){(void)s;} void log_hex8(uint8_t v){(void)v;} void log_line(const char*s){(void)s;}
/* config stub (flash) */
static int saved=0; static uint8_t saved_addr;
uint8_t config_load(app_cfg_t*c){ if(!saved) return 0; c->i2c_addr=saved_addr; return 1;}
uint8_t config_save(const app_cfg_t*c){ saved=1; saved_addr=c->i2c_addr; return 1;}
uint8_t config_erase(void){ saved=0; return 1;} uint8_t config_area_free(void){return 1;}
void I2C1_EV_IRQHandler(void); void I2C1_ER_IRQHandler(void);
static void ev(uint16_t s1, uint16_t s2){ fake_i2c.STAR1=s1; fake_i2c.STAR2=s2; I2C1_EV_IRQHandler(); }
static void master_write(const uint8_t *b, int n){
  ev(I2C_STAR1_ADDR, 0);
  for(int i=0;i<n;i++){ fake_i2c.DATAR=b[i]; ev(I2C_STAR1_RXNE,0); }
  ev(I2C_STAR1_STOPF,0);
}
static void master_read(uint8_t reg, uint8_t *out, int n){
  ev(I2C_STAR1_ADDR,0); fake_i2c.DATAR=reg; ev(I2C_STAR1_RXNE,0);  /* pointer, no STOP */
  ev(I2C_STAR1_ADDR, I2C_STAR2_TRA);                               /* repeated start, read */
  for(int i=0;i<n;i++){ ev(I2C_STAR1_TXE,I2C_STAR2_TRA); out[i]=(uint8_t)fake_i2c.DATAR; }
  ev(I2C_STAR1_TXE,I2C_STAR2_TRA);                                 /* hw preloads one extra byte */
  fake_i2c.STAR1=I2C_STAR1_AF; I2C1_ER_IRQHandler();               /* master NACK */
}
int main(void){
  uint8_t r[8];
  g_mod_digital_out.init();
  regmap_init(&g_mod_digital_out, 0x20, 0); i2c_slave_init(0x20, regmap_read);
  assert((fake_i2c.OADDR1 & 0xFE) == (0x20<<1));
  master_read(IMP_REG_WHO_AM_I, r, 4);
  assert(r[0]==0x5A && r[1]==1 && r[2]==IMP_TYPE_DIGITAL_OUT && r[3]==0x10);
  /* buzzer ON: write [0x10, 0x01] */
  uint8_t on[]={DOUT_REG_OUTPUT, DOUT_CMD_ON};
  master_write(on,2);
  master_read(IMP_REG_STATUS, r, 1); assert(r[0] & IMP_STATUS_BUSY);   /* not yet processed */
  regmap_process(now);
  master_read(IMP_REG_STATUS, r, 3);
  printf("after ON : STATUS=%02X RESULT=%02X COUNT=%u pin=%d\n", r[0], r[1], r[2], fake_pin);
  assert((r[0]&IMP_STATUS_ACTIVE) && !(r[0]&IMP_STATUS_BUSY) && r[1]==IMP_RES_OK && r[2]==1 && fake_pin==1);
  master_read(DOUT_REG_OUTPUT, r, 3); assert(r[0]==1 && r[2]==1);
  /* OFF */
  uint8_t off[]={DOUT_REG_OUTPUT, DOUT_CMD_OFF}; master_write(off,2); regmap_process(now);
  master_read(IMP_REG_STATUS, r, 3); assert(!(r[0]&IMP_STATUS_ACTIVE) && r[1]==0 && r[2]==2 && fake_pin==0);
  /* bad value */
  uint8_t bad[]={DOUT_REG_OUTPUT, 0x07}; master_write(bad,2); regmap_process(now);
  master_read(IMP_REG_STATUS, r, 3); assert((r[0]&IMP_STATUS_ERROR) && r[1]==IMP_RES_BAD_VALUE && fake_pin==0);
  /* read-only reg */
  uint8_t ro[]={IMP_REG_WHO_AM_I, 0}; master_write(ro,2); regmap_process(now);
  master_read(IMP_REG_LAST_RESULT, r, 1); assert(r[0]==IMP_RES_READ_ONLY);
  /* pulse 5 x 10 ms */
  uint8_t pl[]={DOUT_REG_PULSE_10MS, 5}; master_write(pl,2); regmap_process(now); assert(fake_pin==1);
  now=49; g_mod_digital_out.task(now); assert(fake_pin==1);
  now=50; g_mod_digital_out.task(now); assert(fake_pin==0);
  /* change address 0x20 -> 0x21 with one transaction [0x09, 0x21, 0xA5] (auto-increment) */
  uint8_t ad[]={IMP_REG_NEW_ADDR, 0x21, IMP_SYS_SAVE_ADDR}; master_write(ad,3); regmap_process(now);
  assert(saved && saved_addr==0x21 && (fake_i2c.OADDR1 & 0xFE)==(0x21<<1));
  master_read(IMP_REG_I2C_ADDR, r, 1); assert(r[0]==0x21);
  /* invalid address rejected */
  uint8_t ad2[]={IMP_REG_NEW_ADDR, 0x78}; master_write(ad2,2); regmap_process(now);
  master_read(IMP_REG_LAST_RESULT, r, 1); assert(r[0]==IMP_RES_BAD_VALUE);
  /* factory reset */
  uint8_t fr[]={IMP_REG_SYS_CMD, IMP_SYS_FACTORY_RESET}; master_write(fr,2); regmap_process(now);
  assert(!saved && (fake_i2c.OADDR1 & 0xFE)==(0x20<<1));
  /* queue overflow: 5 writes without processing (queue holds 3) */
  for(int i=0;i<5;i++) master_write(on,2);
  regmap_process(now); master_read(IMP_REG_LAST_RESULT, r, 1); printf("after flood: RESULT=%02X\n", r[0]); assert(r[0]==IMP_RES_QUEUE_FULL);
  /* bus error counted */
  fake_i2c.STAR1=I2C_STAR1_BERR; I2C1_ER_IRQHandler(); master_read(IMP_REG_ERR_COUNT, r, 1); assert(r[0]==1);
  /* stuck transaction recovery: addressed, then silence */
  ev(I2C_STAR1_ADDR,0); fake_i2c.STAR2=I2C_STAR2_BUSY; now+=100; i2c_slave_poll(now,35);
  master_read(IMP_REG_ERR_COUNT, r, 1); assert(r[0]==2);
  master_read(IMP_REG_UID0, r, 4); assert(r[0]==0x44 && r[3]==0x11);
  printf("ALL HOST TESTS PASSED\n"); return 0;
}
