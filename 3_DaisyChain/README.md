# Plug-and-play I2C daisy chain (firmware v2)

Several WeAct CH32V003 boards on one I2C bus, all with **identical firmware**. The Arduino UNO finds
each board, gives it a unique address and notices boards added or removed while running.
No extra GPIO wire is needed: only 5V, GND, SDA and SCL.

**Complete guide as PDF:** [Daisy_Chain_Master_Guide.pdf](Daisy_Chain_Master_Guide.pdf) (connections, flashing, testing, full code).

The tested v1 folders (`1_WeAct_CH32V003_Slave`, `2_Arduino_UNO_Master`) are unchanged.

| Folder | Upload to |
|---|---|
| `1_WeAct_Slave_v2/User/` | **every** WeAct board (MounRiver Studio + WCH-LinkE) |
| `2_Arduino_UNO_Master/DaisyChainMaster/` | Arduino UNO (Arduino IDE, keep all 6 files together) |
| `tests/` | optional PC simulation, `./run.sh show` |

## 1. Check the chip first

Read the marking on both chips. This firmware is for **CH32V003F4U6**. CH32X035F8U6 is a different chip:
it cannot run this firmware, and its pins are different.

## 2. Wiring

Switch power off while wiring.

![Circuit diagram](Circuit_Diagram.png)

| Arduino UNO | WeAct board 1 | WeAct board 2 | Signal |
|---|---|---|---|
| A4 | C1 (PC1) | C1 (PC1) | SDA |
| A5 | C2 (PC2) | C2 (PC2) | SCL |
| 5V | 5V | 5V | power |
| GND | GND | GND | ground |

It is C1 to C1 and C2 to C2, never crossed. A third board continues the same way from board 2.

| Part | Connection |
|---|---|
| Pull-up 1 | 4.7 kOhm between UNO A4 and UNO 5V |
| Pull-up 2 | 4.7 kOhm between UNO A5 and UNO 5V |
| Buzzer on board 1 | S to C3 of board 1, + to 5V, - to GND |
| Buzzer on board 2 | S to C3 of board 2, + to 5V, - to GND |

- One pair of pull-ups for the whole chain, not one pair per board.
- Do not use D1 (programming pin) and C4 (blue LED).
- A bare buzzer without a transistor can draw more than a pin should supply: use a buzzer module.
- Remove the WCH-LinkE 3V3 wire from a board that is powered from the UNO.

## 3. Flash both WeAct boards (same file, no per-board setting)

1. MounRiver Studio: File > New > MounRiver Project > **CH32V003F4U6**, no OS. Use a new project so the v1 project stays intact.
2. Copy all files from `1_WeAct_Slave_v2/User/` into the project's `User` folder and replace `main.c`.
   Keep the template's `ch32v00x_it.*`, `ch32v00x_conf.h` and `system_ch32v00x.*`.
3. Buzzer type, in `app_config.h`: `DOUT_TONE_HZ 0` for an **active** buzzer, `2700` for a **passive** one (KY-006).
   Shortcut for steps 2 and 3: if your MounRiver project is `mounriver-studio-projects\CH32V003F4U`, double-click
   `1_WeAct_Slave_v2/INSTALL.bat`. It backs up the old `User` folder, copies the files and asks for the buzzer type.
4. Right-click the project > Refresh, then **Clean**, then Build. Clean is needed after every buzzer type change.
5. Disconnect the board from the chain. Connect WCH-LinkE: SWDIO to DIO, GND to GND, 3V3 to VCC. Download, press reset.
6. Check: the blue LED blinks **fast** (5 times per second) = running, waiting for an address.
7. Repeat steps 5 and 6 with the second board. Do not change anything in the code.

A board that still has v1 firmware does not take part. The master prints a warning if it sees one.

## 4. Upload the UNO sketch

Open `DaisyChainMaster.ino`, select Arduino Uno, Upload. Serial Monitor: **115200 baud**, line ending **Newline**.

## 5. Test step by step

| # | Do this | Expected |
|---|---|---|
| 1 | Only board 1 connected, reset UNO | `[+] NEW  Board 1  0x30  DIGITAL_OUT  UID ...`, LED changes to one blink per second |
| 2 | Connect board 2 as well | within about 1 s: `[+] NEW  Board 2  0x31 ...` with a different UID |
| 3 | `list` | 2 boards with address, type, UID, firmware |
| 4 | `1 on`, `1 off`, `2 on`, `2 off` | only that buzzer reacts |
| 5 | `all on`, `all off`, `all beep` | both react together |
| 6 | `test` | 6 lines PASS, then `ALL PASSED` |
| 7 | Unplug board 2 | after about 2 s: `[-] REMOVED  Board 2` |
| 8 | Plug it in again | `[+] CONNECTED  Board 2` with the same number and address |
| 9 | Power everything off and on | same numbers as before |
| 10 | `1 status` | output, real pin state, last result, bus errors (should stay 0) |

For steps 2, 7 and 8 connect GND first and disconnect it last. An `I2C timeout` line while plugging is normal.

Other commands: `scan` (all answering addresses), `forget` (clear the saved numbers and count from 1 again), `help`.

## 6. If something does not work

| Symptom | Cause |
|---|---|
| No board found, LED blinks fast | SDA/SCL swapped or open, pull-ups or common GND missing, UNO not running this sketch |
| LED does not blink | not flashed, not powered, or not a CH32V003 |
| `OLD v1 firmware at 0x20` | that board still needs the v2 firmware |
| Only one board found | the other one: check its LED, then connect it alone |
| Active buzzer sounds rough | set `DOUT_TONE_HZ` to 0, Clean, flash again |
| Passive buzzer (KY-006) is very quiet or only clicks | set `DOUT_TONE_HZ` to 2700, Clean, flash again |
| `I2C timeout` repeats all the time | SDA or SCL is held low: check wiring, pull-ups to 5V, board power |
| Boards restart randomly (`[!] RESTARTED`) | weak 5V supply or a loose power wire |

## How it works

| Address | Use |
|---|---|
| 0x2E | group: every board listens (hardware second address), used for `all ...` and enumeration |
| 0x2F | probe: answered only by boards that wait for an address |
| 0x30 to 0x3F | private addresses, board 1 = 0x30, up to 16 boards |

1. After power-up a board has no private address, so equal boards cannot collide.
2. The UNO asks on 0x2E: "whose unique ID starts with these bits?" Matching boards acknowledge 0x2F.
   An acknowledge is a line pulled low, so several boards can do it at the same time safely.
3. One more bit per step leaves exactly one board after 32 steps (about 35 ms). It gets a free address.
4. This repeats until nobody answers on 0x2F. Every 500 ms the UNO checks for new and missing boards.
5. The UNO keeps ID and number in its EEPROM. Boards store nothing.

Before giving out an address the UNO checks that no other I2C chip (OLED, ADC ...) already uses it.
Do not use another chip at 0x2E or 0x2F.

The 32-bit ID is mixed from the chip's 96-bit unique ID. The chance of any two among 16 boards being
equal is about 1 in 36 million.

### Why there is no ENUM wire

The ID search needs no extra wire. It cannot tell the **physical order** of the boards, though: board 1 is the first one
the UNO found, not necessarily the nearest one. Use `1 beep` to see which is which. If a product must know
the order, add an ENUM_IN and an ENUM_OUT pin per board.

### Adding a new sensor type

Copy `mod_digital_out.c/.h`, implement the functions in `module_if.h`, give it an `IMP_TYPE_xxx`, select it in
`app_config.h` and `main.c`. Discovery, addressing and hot-plug stay the same. Its type appears in `list` automatically.

## Before making a product

- Bus length: I2C allows 400 pF in total. Keep 100 kHz and short cables; add a bus buffer for long chains.
- Hot-plug: use a keyed connector where GND mates first, ESD protection on SDA/SCL and a fuse or current limit on 5V.
- Power: add up the current of all boards. The UNO's 5V pin is not enough for many boards with loads.
- Firmware update over I2C is not included. Changing the firmware needs the programmer.

## Verification status

- Slave compiled with GCC against the WCH CH32V003 SDK: 6.1 KB flash. UNO sketch compiled with avr-gcc: 12.8 KB flash, 0.9 KB RAM.
- The real slave code and the real sketch run together on a simulated bus with up to 15 boards: assignment, control,
  hot-plug, resets, foreign chips, full chain, 300 random plug/unplug rounds with lost transfers.
- **Real hardware (22 Dec 2026):** Arduino UNO + 2 WeAct CH32V003F4U6 boards with identical firmware. Both were found
  automatically and got `0x30` and `0x31`, each with its own UID and `fw v2.0`.
- Not yet recorded on hardware: result of the `test` command, the hot-plug steps, more than 2 boards.
