# I2C_CH32V003_Test

Prototype of a universal I2C module system: an **Arduino UNO** (I2C master) controls a
**buzzer** (passive or active) through a **WeAct Studio CH32V003F4U6 core board** acting as an
addressable I2C slave. The slave firmware is modular, so future modules (LEDs, relays,
digital/analog sensors, motors) reuse the same I2C driver, protocol and address handling.

> The board is the **CH32V003F4U6** version (pins labelled A1, A2, C0–C7, D0–D7).
> Some shop listings call it CH32X035F8U6; that is a different board with different pins.

## Which code goes on which board

| Folder | Upload to | Tool |
|---|---|---|
| `1_WeAct_CH32V003_Slave/User/` | WeAct CH32V003F4U6 board | MounRiver Studio + WCH-LinkE |
| `2_Arduino_UNO_Master/1_I2CScanner/I2CScanner/` | Arduino UNO (first, to test the bus) | Arduino IDE |
| `2_Arduino_UNO_Master/2_BuzzerMaster/BuzzerMaster/` | Arduino UNO (second, controls the buzzer) | Arduino IDE |

**Several boards on one bus with automatic addresses:** see [`3_DaisyChain/`](3_DaisyChain/README.md).

**Each board detects its sensor (buzzer, touch, DHT11) from an ID resistor:** see [`4_SensorID/`](4_SensorID/README.md).

## Wiring

| From | To | Note |
|---|---|---|
| UNO A4 (SDA) | WeAct C1 (PC1) | 4.7 kΩ pull-up from A4 to UNO 5V |
| UNO A5 (SCL) | WeAct C2 (PC2) | 4.7 kΩ pull-up from A5 to UNO 5V |
| UNO GND | WeAct GND | common ground required |
| WeAct C3 (PC3) | buzzer signal (S) | e.g. KY-006 module: S → C3, − → GND, middle → 5V |
| WCH-LinkE SWDIO / GND / 3V3 | WeAct DIO / GND / VCC | programming only |

Leave **D1 (PD1)** unused: it is the SWIO programming pin.
PC1 and PC2 are 5V-tolerant, so they work on the UNO's 5 V bus.

## 1. Flash the WeAct board

1. MounRiver Studio: File → New → MounRiver Project → **CH32V003F4U6**, no-OS template.
2. Copy all files from `1_WeAct_CH32V003_Slave/User/` into the project's `User` folder (replace `main.c`).
3. Right-click the project → Refresh, then Project → Build Project.
4. Connect WCH-LinkE (RISC-V mode) to the board's debug header, Flash → Download, press reset.

Check: the board's blue LED blinks briefly once per second.

Settings are in `app_config.h`: default address `0x20`, buzzer pin `PC3`,
`DOUT_TONE_HZ` (default 2700: ON plays a tone via TIM1 CH3 PWM for a **passive** buzzer such as KY-006;
set 0 for a plain HIGH/LOW output for an active buzzer or relay),
`DOUT_ACTIVE_HIGH` (plain mode only; set 0 for low-level-trigger modules), debug log on PD5 at 115200.

## 2. Test the bus with the scanner

Upload `I2CScanner.ino` to the UNO, Serial Monitor 115200 baud. Expected:

```
SDA (A4): OK, pull-up present
SCL (A5): OK, pull-up present
Found 0x20  IMP module, type 1, protocol v1, fw v1.0
```

## 3. Control the buzzer

Upload `BuzzerMaster.ino` (keep its 4 files together), Serial Monitor 115200 baud, line ending **Newline**.

| Key | Action | Expected output |
|---|---|---|
| `1` | Buzzer ON | `I2C ACK, module result: OK, output: ON` |
| `0` | Buzzer OFF | `I2C ACK, module result: OK, output: OFF` |
| `s` | Status | `pin really:` matches the last command, `error=0` |
| `p` | 2 s beep | `module result: OK` |
| `d` | Demo: 3 short beeps + 1 long (2.5 s) | 4 lines, all OK |
| `i` | Module info | type, firmware, address, UID |
| `a` | Change address (saved in flash) | `Module now answers at 0x21` |
| `f` | Factory reset to 0x20 | — |
| `c` | Scan bus | list of devices |

## Protocol (IMP v1)

Register-based, like most I2C sensors: the first byte of a write selects a register,
reads use a repeated START, and the register pointer auto-increments.

- Buzzer ON: write `[0x10, 0x01]` · Buzzer OFF: write `[0x10, 0x00]`
- Feedback: read 3 bytes from `0x04` → STATUS, LAST_RESULT, CMD_COUNT

| Reg | Name | Access | Meaning |
|---|---|---|---|
| 0x00 | WHO_AM_I | R | always 0x5A |
| 0x01 | PROTO_VER | R | 0x01 |
| 0x02 | MODULE_TYPE | R | 0x01 digital out |
| 0x03 | FW_VERSION | R | 0x10 = v1.0 |
| 0x04 | STATUS | R | bit0 READY, bit1 ACTIVE, bit2 BUSY, bit3 CFG_SAVED, bit7 ERROR |
| 0x05 | LAST_RESULT | R | 0 OK, 1 bad reg, 2 bad value, 3 read-only, 4 queue full, 5 flash error |
| 0x06 | CMD_COUNT | R | +1 per processed write |
| 0x07 | ERR_COUNT | R | bus errors seen |
| 0x08 | I2C_ADDR | R | current address |
| 0x09 | NEW_ADDR | RW | staging for a new address |
| 0x0A | SYS_CMD | W | 0xA5 save address, 0xC3 factory reset, 0x5E reboot |
| 0x0B–0x0E | UID0–3 | R | chip unique ID fingerprint |
| 0x10 | OUTPUT | RW | 0x00 OFF, 0x01 ON |
| 0x11 | PULSE_10MS | W | ON for N × 10 ms |
| 0x12 | PIN_STATE | R | real pin level (1 = ON) |

The full register definition is in `imp_protocol.h`. The same file must be used on both boards.

## Firmware layout (slave)

| File | Role | Changes per new module? |
|---|---|---|
| `mod_digital_out.c/.h` | module behaviour | yes (new file pair) |
| `app_config.h` | pins, address, module selection | yes |
| `regmap.c/.h`, `imp_protocol.h` | protocol core | no |
| `config_store.c/.h` | address saved in flash | no |
| `i2c_slave.c/.h` | interrupt-driven I2C slave, queue, bus recovery | no |
| `hal_board.c/.h` | tick, LED, watchdog, log | only for a new board |

## Verification status

- Slave builds in MounRiver Studio III for CH32V003F4U6: ~6.8 KB flash with the tone output, 424 B RAM.
- Slave I2C state machine and register logic tested on a PC with simulated registers: `tests/host_test/run.sh`.
- Both UNO sketches compile against ArduinoCore-avr for ATmega328P with no warnings.
- **Tested on real hardware:** WeAct CH32V003F4U6 + Arduino UNO + KY-006 passive buzzer. Scanner finds `0x20`,
  `1`/`0`/`p`/`d`/`s` all return `module result: OK` and the buzzer sounds.
- If the UNO and the module both restart at random (UNO prints its banner again, `commands processed` drops to 0),
  it is a power problem: remove the WCH-LinkE 3V3 wire when the board is powered from the UNO, and check 5V/GND for shorts.
