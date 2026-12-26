# Sensor ID: each board finds out which sensor is plugged in (firmware v3)

Same daisy chain as `3_DaisyChain` (automatic addresses, hot-plug, one firmware for every board),
but the buzzer is replaced by a **sensor port**. Each sensor carries an **ID resistor**, the
WeAct board measures it and runs the matching driver, and the UNO shows which board has which sensor.
Swapping a sensor is detected within about 1 second.

| Folder | Upload to |
|---|---|
| `1_WeAct_Slave_v3/User/` | **every** WeAct board (MounRiver Studio + WCH-LinkE), or run `1_WeAct_Slave_v3/INSTALL.bat` |
| `2_Arduino_UNO_Master/SensorChainMaster/` | Arduino UNO (keep all 6 files together) |
| `tests/` | optional PC simulation, `./run.sh show` |

The v1/v2 folders are unchanged.

## 1. Sensor port (4 wires per board)

| Port wire | WeAct pin | Note |
|---|---|---|
| VCC | **3V3** | power sensors from 3.3 V, not the 5V rail: C3 is not 5V tolerant |
| GND | GND | |
| SIG | **C3** | buzzer, touch and DHT11 all use this pin |
| ID | **D3** | ID resistor from D3 to GND, fitted next to the sensor |

| Sensor | ID resistor (D3 to GND) | Shown as |
|---|---|---|
| nothing | none | `NONE` |
| Buzzer (KY-006, passive) | 1 kOhm | `BUZZER` |
| Touch (TTP223B) | 4.7 kOhm | `TOUCH` |
| DHT11 (KY-015) | 100 kOhm | `DHT11` |
| any other value | | `UNKNOWN_ID` |

No pull-up resistor is needed on D3: the firmware uses the chip's internal pull-up.
The I2C bus (5V, A4 to C1, A5 to C2, GND, one pair of 4.7 kOhm pull-ups) stays exactly as in `3_DaisyChain`.

![Circuit diagram](Circuit_Diagram_v3.png)

## 2. Flash every WeAct board

1. Copy all files from `1_WeAct_Slave_v3/User/` into the MounRiver project's `User` folder
   (or double-click `1_WeAct_Slave_v3/INSTALL.bat`, it backs up the old `User` folder first).
2. MounRiver: Refresh, **Clean**, Build, Download. Same file on every board, nothing to change per board.
3. While flashing, remove the UNO 5V wire from that board.

## 3. Upload the UNO sketch

Open `SensorChainMaster.ino`, board Arduino Uno, Upload. Serial Monitor **115200 baud**, line ending **Newline**.

## 4. Test step by step

| # | Do this | Expected |
|---|---|---|
| 1 | Touch + 4.7k on board 1, DHT11 + 100k on board 2, reset UNO | `[+] NEW Board 1 0x30 TOUCH ...` and `[+] NEW Board 2 0x31 DHT11 ...` |
| 2 | `list` | both boards with their sensor and `ID level` |
| 3 | `2 read` (wait 2 s after power-up) | `temperature 27.0 C, humidity 58 %` |
| 4 | Touch the pad | `[*] Board 1 touched` / `released`; `1 read` counts touches |
| 5 | `all read` | every sensor |
| 6 | Swap the two sensors, with their ID resistors | within about 1 s: `[~] SENSOR Board 1 now DHT11`, `Board 2 now TOUCH` |
| 7 | Remove a sensor and its resistor | `[~] SENSOR Board x now NONE` |
| 8 | `test` | `sensor types identified` PASS, buzzer tests SKIP without a buzzer, `ALL PASSED` |

Switch the power off for steps 6 and 7 if you can. The firmware releases the pin within 0.5 s of an ID change,
so a short overlap does no harm, but power-off swapping is the safe habit.

## 5. If something does not work

| Symptom | Check |
|---|---|
| Type is wrong or `UNKNOWN_ID` | `list` shows the `ID level`. Expected roughly: buzzer 4-13, touch 15-50, DHT11 140-210, nothing 255. Check the resistor value and that it goes from D3 to GND |
| `ID level` is always 0 or always 255 with a resistor fitted | the internal pull-up is not reaching the ADC on this chip: fit a 10 kOhm from D3 to 3V3, set `APP_ID_EXT_PULLUP 1` in `app_config.h`, Clean, Build, flash |
| DHT11 `does not answer` | SIG to C3, + to 3V3, - to GND; wait 2 s after power-up |
| DHT11 `bad data` | loose wire or a long cable on SIG |
| Touch never changes | TTP223B VCC on 3V3, SIG to C3 |
| Touch shows `TOUCHED` all the time right after power-up | the TTP223B calibrates at power-up: switch off, keep fingers away from the pad, switch on again |
| `old firmware: flash v3` next to a board | that board still has v2 |

## How it works

- `sensor_id.c`: D3 is an input with pull-up; the ADC reads the divider formed by the pull-up and the ID
  resistor (8 samples averaged). `app_config.h` holds the ranges for the internal and the external pull-up.
- `sensor_port.c`: checks the ID every 0.5 s. The first different reading stops the old driver and
  makes C3 an input; the second equal reading starts the new driver. `MODULE_TYPE` (register 0x02)
  always shows the running driver, register 0x0F the ID level.
- Drivers: `mod_digital_out.c` (buzzer, PWM tone), `mod_touch.c` (registers 0x10 state, 0x11 touch count),
  `mod_dht11.c` (reads the sensor itself every 2 s; 0x10 status, 0x11 humidity, 0x13 temperature, 0x14 decimal).
  The DHT11 bit timing runs with interrupts off for about 4.5 ms; an I2C transfer in that moment waits
  (clock stretching), well inside the UNO's 25 ms timeout.
- The UNO polls every board's type every 200 ms and prints `[~]` when it changes, `[*]` for touches.

### Adding a sensor type

Copy `mod_touch.c/.h`, give it an `IMP_TYPE_xxx` and registers in `imp_protocol.h` (both copies),
add an ID range in `app_config.h` and `sensor_id_classify()`, add it to `module_for()` in `sensor_port.c`
and to `typeName()` / `printReading()` on the UNO. With the internal pull-up there is room for about
2 more types; with the external 10k (`APP_ID_EXT_PULLUP 1`) about 6 (for example 2.2k, 10k, 22k, 47k).

## Verification status

- Slave builds with RISC-V GCC 14 against the WCH CH32V003 SDK, no warnings: 8.7 KB flash (of 16 KB).
  UNO sketch builds for Arduino Uno: 14.3 KB flash.
- The real slave code and the real sketch run together on a simulated bus with a model of each sensor
  port (`tests/`): type detection, DHT11 decoding on a simulated waveform (good data, checksum error,
  no answer), touch events, swapping sensors while running, removing a sensor, unknown ID,
  buzzer replaced while ON, `test` command, hot-plug, UNO reset.
- **Real hardware (26 Dec 2026):** Arduino UNO + 2 WeAct CH32V003F4U6 boards with identical v3 firmware,
  internal pull-up on D3 (no 10k fitted).
  - Board 1: TTP223B touch + 4.7k, `ID level 21` -> `TOUCH`. Touch and release reported as `[*]`, 22 touches counted.
  - Board 2: DHT11 + 100k, `ID level 175` -> `DHT11`, reading `temperature 29.4 C, humidity 78 %`.
  - First run: touch stuck at `TOUCHED` and DHT11 `does not answer`; both fixed on the hardware side
    (power-up with no finger on the pad, DHT11 wiring re-seated).
  - The UNO briefly showed `now UNKNOWN` about once a minute on the breadboard bus: single disturbed reads.
    The sketch now checks WHO_AM_I and needs the same new type on two polls in a row before it reports `[~]`.
- Not yet recorded on hardware: swapping the two sensors while running (step 6), the buzzer ID, more than 2 boards.
