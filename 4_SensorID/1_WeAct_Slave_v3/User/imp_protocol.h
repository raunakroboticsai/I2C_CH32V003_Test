/*
 * imp_protocol.h  -  I2C Module Protocol (IMP) v1
 *
 * Shared definition of the register map used by every IMP slave module
 * and by the master library. Keep ONE copy of this file in sync between
 * the slave firmware (CH32V003) and the master (Arduino UNO).
 *
 * Bus model (same as most I2C sensors):
 *   Write : [START][ADDR+W][REG][DATA0][DATA1]...[STOP]
 *           -> DATA0 is written to REG, DATA1 to REG+1, ... (auto-increment)
 *   Read  : [START][ADDR+W][REG][RESTART][ADDR+R][D0][D1]...[NACK][STOP]
 *           -> D0 = value of REG, D1 = REG+1, ... (auto-increment)
 *
 * v3: the module type is found at run time from an ID resistor on the
 * sensor (ID pin -> GND). MODULE_TYPE changes when the sensor is swapped.
 *
 * Register space:
 *   0x00 - 0x0F  Common registers (identical on every module)
 *   0x10 - 0x3F  Module-specific registers (defined per module type)
 *   0x40         Enumeration command (automatic address assignment)
 */
#ifndef IMP_PROTOCOL_H
#define IMP_PROTOCOL_H

#define IMP_PROTOCOL_VERSION   0x01
#define IMP_WHO_AM_I_VALUE     0x5A   /* fixed signature: "this is an IMP module" */

/* ---------------- Common registers (0x00 - 0x0F) ---------------- */
#define IMP_REG_WHO_AM_I       0x00   /* R  : always IMP_WHO_AM_I_VALUE          */
#define IMP_REG_PROTO_VER      0x01   /* R  : IMP_PROTOCOL_VERSION               */
#define IMP_REG_MODULE_TYPE    0x02   /* R  : IMP_TYPE_xxx                       */
#define IMP_REG_FW_VERSION     0x03   /* R  : firmware version, 0x10 = v1.0      */
#define IMP_REG_STATUS         0x04   /* R  : IMP_STATUS_xxx bit flags           */
#define IMP_REG_LAST_RESULT    0x05   /* R  : IMP_RES_xxx of the last write      */
#define IMP_REG_CMD_COUNT      0x06   /* R  : +1 for every processed write       */
#define IMP_REG_ERR_COUNT      0x07   /* R  : I2C bus errors seen (saturates)    */
#define IMP_REG_I2C_ADDR       0x08   /* R  : address currently in use           */
#define IMP_REG_NEW_ADDR       0x09   /* RW : staging register for a new address */
#define IMP_REG_SYS_CMD        0x0A   /* W  : IMP_SYS_xxx system command         */
#define IMP_REG_UID0           0x0B   /* R  : 4 bytes of the chip unique ID      */
#define IMP_REG_UID1           0x0C   /*      (helps tell identical modules      */
#define IMP_REG_UID2           0x0D   /*       apart on one bus)                 */
#define IMP_REG_UID3           0x0E
#define IMP_REG_ID_LEVEL       0x0F   /* R  : sensor ID pin level 0..255, 255 = open */
#define IMP_REG_RESERVED_0F    IMP_REG_ID_LEVEL

#define IMP_COMMON_LAST        0x0F
#define IMP_MODULE_FIRST       0x10
#define IMP_MODULE_LAST        0x3F
#define IMP_REG_COUNT          0x40

/* STATUS register bits */
#define IMP_STATUS_READY       0x01   /* firmware initialised                    */
#define IMP_STATUS_ACTIVE      0x02   /* module output active / data valid       */
#define IMP_STATUS_BUSY        0x04   /* a write is queued, not yet processed    */
#define IMP_STATUS_CFG_SAVED   0x08   /* config page in flash is valid           */
#define IMP_STATUS_ERROR       0x80   /* last write failed (see LAST_RESULT)     */

/* LAST_RESULT codes */
#define IMP_RES_OK             0x00
#define IMP_RES_BAD_REG        0x01   /* register does not exist                 */
#define IMP_RES_BAD_VALUE      0x02   /* value out of range                      */
#define IMP_RES_READ_ONLY      0x03   /* register is read-only                   */
#define IMP_RES_QUEUE_FULL     0x04   /* writes arrived faster than processed    */
#define IMP_RES_FLASH_ERR      0x05   /* saving configuration failed             */
#define IMP_RES_NONE           0xFF   /* nothing written since reset             */

/* SYS_CMD values (written to IMP_REG_SYS_CMD) */
#define IMP_SYS_SAVE_ADDR      0xA5   /* save NEW_ADDR to flash and switch to it */
#define IMP_SYS_FACTORY_RESET  0xC3   /* erase saved config, back to default addr*/
#define IMP_SYS_SOFT_RESET     0x5E   /* reboot the module                       */

/* Valid 7-bit address range (0x00-0x07 and 0x78-0x7F are reserved by I2C) */
#define IMP_ADDR_MIN           0x08
#define IMP_ADDR_MAX           0x77

/* ---------------- Automatic addressing ----------------
 * GROUP : every board listens here all the time. Write-only broadcast:
 *         a register write to GROUP is executed by all boards at once.
 * PROBE : ACKed only by boards without an address that match the last
 *         ENUM_SEARCH. Several boards may ACK together, which is harmless.
 * POOL  : private addresses handed out by the master. */
#define IMP_ADDR_GROUP         0x2E
#define IMP_ADDR_PROBE         0x2F
#define IMP_POOL_FIRST         0x30
#define IMP_POOL_LAST          0x3F
#define IMP_ADDR_PARK          0x7F   /* reserved by I2C, never used by a master  */

/* Always 6 data bytes: [0x40][CMD][ARG][UID0][UID1][UID2][UID3] */
#define IMP_REG_ENUM_CMD       0x40   /* W  : not counted in CMD_COUNT            */
#define IMP_ENUM_LEN           6
#define IMP_ENUM_RESET         0x01   /* all boards drop their address (ARG 0)    */
#define IMP_ENUM_SEARCH        0x02   /* ARG = how many low UID bits must match   */
#define IMP_ENUM_ASSIGN        0x03   /* ARG = new address for the board with UID */

/* ---------------- Module types ---------------- */
#define IMP_TYPE_NONE          0x00   /* no sensor on the port (ID pin open)     */
#define IMP_TYPE_DIGITAL_OUT   0x01   /* buzzer          ID resistor 1k          */
#define IMP_TYPE_DIGITAL_IN    0x02   /* touch TTP223B   ID resistor 4.7k        */
#define IMP_TYPE_ANALOG_IN     0x03   /* reserved: pot, LDR, soil sensor ...     */
#define IMP_TYPE_PWM_OUT       0x04   /* reserved: motor driver, dimmable LED... */
#define IMP_TYPE_DHT11         0x05   /* DHT11           ID resistor 100k        */
#define IMP_TYPE_UNKNOWN       0x0F   /* ID resistor not in the table            */

/* ---------------- DIGITAL_OUT module registers ---------------- */
#define DOUT_REG_OUTPUT        0x10   /* RW : 0x00 = OFF, 0x01 = ON              */
#define DOUT_REG_PULSE_10MS    0x11   /* W  : turn ON for N x 10 ms, then OFF    */
                                      /*      (1..255 -> 10 ms .. 2.55 s)        */
#define DOUT_REG_PIN_STATE     0x12   /* R  : actual pin level read back (0/1)   */

#define DOUT_CMD_OFF           0x00
#define DOUT_CMD_ON            0x01

/* ---------------- DIGITAL_IN module registers (touch) ---------------- */
#define DIN_REG_STATE          0x10   /* R  : 1 = active (touched)               */
#define DIN_REG_EDGES          0x11   /* R  : number of touches, wraps at 255    */

/* ---------------- DHT11 module registers ---------------- */
#define DHT_REG_STATUS         0x10   /* R  : DHT_ST_xxx                         */
#define DHT_REG_HUM            0x11   /* R  : relative humidity, %               */
#define DHT_REG_HUM_DEC        0x12   /* R  : decimal part (usually 0)           */
#define DHT_REG_TEMP           0x13   /* R  : temperature, deg C (signed)        */
#define DHT_REG_TEMP_DEC       0x14   /* R  : decimal part, 0..9                 */
#define DHT_REG_COUNT          0x15   /* R  : good readings, wraps at 255        */

#define DHT_ST_WAIT            0x00   /* no reading yet (first one after ~1.5 s) */
#define DHT_ST_OK              0x01
#define DHT_ST_NO_ANSWER       0x02   /* sensor did not respond                  */
#define DHT_ST_BAD_DATA        0x03   /* checksum or timing error                */

#endif /* IMP_PROTOCOL_H */
