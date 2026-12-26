/*
 * SensorChainMaster.ino  -  Arduino UNO + a chain of IMP sensor boards (v3).
 *
 * Every WeAct CH32V003 board runs the same firmware. Boards get their I2C
 * address automatically and can be plugged in or removed while running.
 * Each board finds out which sensor is on its port from the sensor's ID
 * resistor (D3 -> GND): open = none, 1k = buzzer, 4.7k = touch, 100k = DHT11.
 * Swapping a sensor is reported here as "[~]", touches as "[*]".
 *
 * Wiring: UNO A4 -> C1 -> C1 of the next board ...   (SDA)
 *         UNO A5 -> C2 -> C2 of the next board ...   (SCL)
 *         5V and GND from board to board as well
 *         ONE pair of 4.7k pull-ups for the whole chain (A4->5V, A5->5V)
 *
 * Serial Monitor: 115200 baud, line ending "Newline".
 *   1 on       board 1 ON                all on     all boards at once
 *   1 off      board 1 OFF               all off
 *   2 beep     board 2 beeps 0.5 s       all beep
 *   2 status   details of board 2        list       connected boards
 *   1 read     sensor value of board 1   all read   every sensor
 *   test       automatic test            scan       raw address scan
 *   forget     clear the saved numbers   help
 */
#include <Wire.h>
#include "IMPModule.h"
#include "IMPBus.h"

#define I2C_CLOCK_HZ   100000UL
#define BEEP_MS        500
#define OLD_FW_ADDR    0x20            /* v1 firmware always starts here */
#define SENSOR_POLL_MS 200             /* type change + touch check */

IMPBus bus;

/* ---------------- printing ---------------- */
static void printHex(uint8_t v)
{
    Serial.print(F("0x"));
    if (v < 0x10) Serial.print('0');
    Serial.print(v, HEX);
}

static void printUid(uint32_t uid)
{
    for (int8_t s = 28; s >= 0; s -= 4) Serial.print((uint8_t)((uid >> s) & 0x0F), HEX);
}

static void printBoard(uint8_t n)
{
    Serial.print(F("Board ")); Serial.print(n);
    Serial.print(F("  "));     printHex(IMPBus::address(n));
    Serial.print(F("  "));     Serial.print(IMPModule::typeName(bus.board(n).type));
    Serial.print(F("  UID ")); printUid(bus.board(n).uid);
    Serial.print(F("  fw v")); Serial.print(bus.board(n).firmware >> 4);
    Serial.print('.');         Serial.print(bus.board(n).firmware & 0x0F);
    if (bus.board(n).firmware < 0x30) Serial.print(F("  (old firmware: flash v3 for sensor ID)"));
    Serial.println();
}

static void onBusEvent(IMPBusEvent e, uint8_t n)
{
    switch (e) {
    case IMP_EVT_NEW:       Serial.print(F("[+] NEW        ")); printBoard(n); break;
    case IMP_EVT_BACK:      Serial.print(F("[+] CONNECTED  ")); printBoard(n); break;
    case IMP_EVT_RESTARTED: Serial.print(F("[!] RESTARTED  ")); printBoard(n); break;
    case IMP_EVT_REMOVED:   Serial.print(F("[-] REMOVED    ")); printBoard(n); break;
    case IMP_EVT_FULL:      Serial.println(F("[!] A board is waiting but no address is free")); break;
    }
}

static void listBoards()
{
    Serial.print(bus.count()); Serial.println(F(" board(s) connected:"));
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (!bus.online(n)) continue;
        uint8_t level;
        printBoard(n);
        if (IMPModule(IMPBus::address(n)).readReg(IMP_REG_ID_LEVEL, level)) {
            Serial.print(F("         ID level ")); Serial.print(level);
            Serial.println(F("  (0..255, 255 = no ID resistor)"));
        }
    }
}

/* ---------------- sensors ---------------- */
static uint8_t s_touch[IMP_BUS_MAX_BOARDS];
static uint8_t s_newType[IMP_BUS_MAX_BOARDS];       /* type change seen once, not yet confirmed */

/* WHO_AM_I + type in one read: a disturbed transfer (0xFF bytes) is rejected. */
static bool readType(IMPModule &m, uint8_t &type)
{
    uint8_t h[3];
    if (!m.readRegs(IMP_REG_WHO_AM_I, h, 3) || h[0] != IMP_WHO_AM_I_VALUE) return false;
    if (h[2] > IMP_TYPE_UNKNOWN) return false;
    type = h[2];
    return true;
}

static void printReading(uint8_t n)
{
    IMPModule m(IMPBus::address(n));
    uint8_t   r[6];
    Serial.print(F("Board ")); Serial.print(n); Serial.print(F(" ("));
    Serial.print(IMPModule::typeName(bus.board(n).type)); Serial.print(F("): "));
    switch (bus.board(n).type) {
    case IMP_TYPE_DIGITAL_OUT:
        Serial.println(F("buzzer, use on / off / beep"));
        return;
    case IMP_TYPE_DIGITAL_IN:
        if (!m.readRegs(DIN_REG_STATE, r, 2)) break;
        Serial.print(r[0] ? F("TOUCHED") : F("not touched"));
        Serial.print(F(", ")); Serial.print(r[1]); Serial.println(F(" touches so far"));
        return;
    case IMP_TYPE_DHT11:
        if (!m.readRegs(DHT_REG_STATUS, r, 6)) break;
        if (r[0] == DHT_ST_WAIT)      { Serial.println(F("first reading in a moment")); return; }
        if (r[0] == DHT_ST_NO_ANSWER) { Serial.println(F("sensor does not answer, check SIG and 3V3")); return; }
        if (r[0] == DHT_ST_BAD_DATA)  { Serial.println(F("bad data, check the wiring")); return; }
        Serial.print(F("temperature ")); Serial.print((int8_t)r[3]); Serial.print('.'); Serial.print(r[4]);
        Serial.print(F(" C, humidity ")); Serial.print(r[1]); Serial.println(F(" %"));
        return;
    case IMP_TYPE_NONE:
        Serial.println(F("no sensor on the port"));
        return;
    case IMP_TYPE_UNKNOWN:
        if (!m.readReg(IMP_REG_ID_LEVEL, r[0])) break;
        Serial.print(F("ID resistor not in the table, ID level ")); Serial.println(r[0]);
        return;
    default:
        Serial.println(F("no reading for this type"));
        return;
    }
    Serial.println(F("no reply"));
}

/* Called every SENSOR_POLL_MS: report sensor swaps and touches. */
static void sensorTask()
{
    static unsigned long last;
    if (millis() - last < SENSOR_POLL_MS) return;
    last = millis();

    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (!bus.online(n) || bus.board(n).firmware < 0x30) continue;
        IMPModule m(IMPBus::address(n));
        uint8_t   type, state;
        if (!readType(m, type)) continue;
        if (type == bus.board(n).type) {
            s_newType[n - 1] = 0xFF;
        } else if (type != s_newType[n - 1]) {
            s_newType[n - 1] = type;                 /* confirm on the next poll */
            continue;
        } else {
            s_newType[n - 1] = 0xFF;
            bus.setType(n, type);
            s_touch[n - 1] = 0;
            Serial.print(F("[~] SENSOR     Board ")); Serial.print(n);
            Serial.print(F(" now ")); Serial.println(IMPModule::typeName(type));
        }
        if (type == IMP_TYPE_DIGITAL_IN && m.readReg(DIN_REG_STATE, state) && state <= 1 && state != s_touch[n - 1]) {
            s_touch[n - 1] = state;
            Serial.print(F("[*] Board ")); Serial.print(n);
            Serial.println(state ? F(" touched") : F(" released"));
        }
    }
}

static void warnOldFirmware()
{
    IMPModule m(OLD_FW_ADDR);
    IMPInfo   info;
    if (m.identify(info) && info.firmware < 0x20)
        Serial.println(F("WARNING: board(s) with the OLD v1 firmware at 0x20. Flash v2 to EVERY board."));
}

/* ---------------- control ---------------- */
static bool isOutput(uint8_t n)
{
    return bus.online(n) && bus.board(n).type == IMP_TYPE_DIGITAL_OUT;
}

static void printResult(uint8_t n, const IMPResult &r)
{
    Serial.print(F("Board ")); Serial.print(n); Serial.print(F(": "));
    if (r.wire != 0)       { Serial.println(IMPModule::wireErrorName(r.wire)); return; }
    if (!r.confirmed)      { Serial.println(F("no confirmation (timeout)"));   return; }
    Serial.print(IMPModule::resultName(r.result));
    Serial.print(F(", output "));
    Serial.println((r.status & IMP_STATUS_ACTIVE) ? F("ON") : F("OFF"));
}

/* One broadcast for all boards, then read each one back. */
static bool commandAll(uint8_t reg, uint8_t value, bool expectOn, bool verbose)
{
    bool    allOk = true, onlyOutputs = true;
    uint8_t outputs = 0;
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (isOutput(n))        outputs++;
        else if (bus.online(n)) onlyOutputs = false;
    }
    if (outputs == 0) { Serial.println(F("No output board connected.")); return false; }

    /* Register 0x10 means something else on other module types, so the
     * broadcast is used only when every board is an output board. */
    if (onlyOutputs) { bus.broadcast(reg, value); delay(10); }

    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (!isOutput(n)) continue;
        IMPDigitalOut d(IMPBus::address(n));
        bool on = false;
        bool ok = onlyOutputs && d.isOn(on) && on == expectOn;
        if (!ok) ok = d.command(reg, value).ok();        /* missed it: send directly */
        if (verbose) {
            Serial.print(F("Board ")); Serial.print(n);
            Serial.println(!ok ? F(": FAILED") : expectOn ? F(": OK, output ON") : F(": OK, output OFF"));
        }
        allOk = allOk && ok;
    }
    return allOk;
}

static void showStatus(uint8_t n)
{
    IMPDigitalOut d(IMPBus::address(n));
    IMPStatus st;
    uint8_t   errs = 0;
    bool      pin  = false;
    printBoard(n);
    if (!d.readStatus(st) || !d.readReg(IMP_REG_ERR_COUNT, errs)) {
        Serial.println(F("  no reply"));
        return;
    }
    Serial.print(F("  output "));       Serial.print((st.flags & IMP_STATUS_ACTIVE) ? F("ON") : F("OFF"));
    if (isOutput(n) && d.pinIsOn(pin)) { Serial.print(F(", pin really ")); Serial.print(pin ? F("ON") : F("OFF")); }
    Serial.print(F(", last result "));  Serial.print(IMPModule::resultName(st.lastResult));
    Serial.print(F(", commands "));     Serial.print(st.cmdCount);
    Serial.print(F(", bus errors "));   Serial.println(errs);
    if (d.readReg(IMP_REG_ID_LEVEL, errs)) { Serial.print(F("  ID level ")); Serial.println(errs); }
}

static void rawScan()
{
    Serial.println(F("Addresses that answer:"));
    for (uint8_t a = IMP_ADDR_MIN; a <= IMP_ADDR_MAX; a++) {
        Wire.beginTransmission(a);
        if (Wire.endTransmission() != 0) continue;
        Serial.print(F("  ")); printHex(a);
        if (a == IMP_ADDR_GROUP)
            Serial.println(F("  group address (all boards together)"));
        else if (a >= IMP_POOL_FIRST && a <= IMP_POOL_LAST && bus.online(a - IMP_POOL_FIRST + 1)) {
            Serial.print(F("  board ")); Serial.println(a - IMP_POOL_FIRST + 1);
        } else
            Serial.println(F("  other device"));
    }
    warnOldFirmware();
}

/* ---------------- automatic test ---------------- */
static uint8_t s_failed;

static void verdict(const __FlashStringHelper *name, bool ok)
{
    Serial.print(ok ? F("  PASS  ") : F("  FAIL  "));
    Serial.println(name);
    if (!ok) s_failed++;
}

static bool sameTable(const uint32_t *before)
{
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++)
        if ((bus.online(n) ? bus.board(n).uid : 0) != before[n - 1]) return false;
    return true;
}

static void selfTest()
{
    uint32_t before[IMP_BUS_MAX_BOARDS];
    uint8_t  total = bus.count();
    bool     ok;

    s_failed = 0;
    Serial.print(F("--- Test with ")); Serial.print(total); Serial.println(F(" board(s) ---"));
    if (total < 2) { Serial.println(F("Connect at least 2 boards first.")); return; }

    /* 1. 100 identity reads per board, each must return that board's own UID */
    uint16_t bad = 0;
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (!bus.online(n)) continue;
        IMPModule m(IMPBus::address(n));
        for (uint8_t i = 0; i < 100; i++) {
            uint8_t  u[4];
            uint32_t uid = bus.board(n).uid;
            if (!m.readRegs(IMP_REG_UID0, u, 4) || u[0] != (uint8_t)uid || u[1] != (uint8_t)(uid >> 8) ||
                u[2] != (uint8_t)(uid >> 16) || u[3] != (uint8_t)(uid >> 24)) bad++;
        }
    }
    verdict(F("communication, 100 reads per board, no address conflict"), bad == 0);

    /* 2. unique IDs, and each board reports the address it was given */
    ok = true;
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        before[n - 1] = bus.online(n) ? bus.board(n).uid : 0;
        if (!bus.online(n)) continue;
        uint8_t a = 0;
        if (!IMPModule(IMPBus::address(n)).readReg(IMP_REG_I2C_ADDR, a) || a != IMPBus::address(n)) ok = false;
        for (uint8_t k = 1; k < n; k++) if (before[k - 1] == before[n - 1]) ok = false;
    }
    verdict(F("every board has its own address"), ok);

    /* 3. drop all addresses and assign them again */
    bus.restart();
    verdict(F("automatic assignment repeated, same numbers"), sameTable(before));

    ok = true;
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        uint8_t t;
        if (!bus.online(n)) continue;
        if (!IMPModule(IMPBus::address(n)).readReg(IMP_REG_MODULE_TYPE, t) || t != bus.board(n).type) ok = false;
        Serial.print(F("        board ")); Serial.print(n); Serial.print(F(": "));
        Serial.println(IMPModule::typeName(bus.board(n).type));
    }
    verdict(F("sensor types identified"), ok);

    uint8_t outputs = 0;
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) if (isOutput(n)) outputs++;
    if (outputs == 0) {
        Serial.println(F("  SKIP  buzzer tests (no buzzer connected)"));
        if (s_failed) { Serial.print(s_failed); Serial.println(F(" test(s) FAILED")); }
        else          Serial.println(F("ALL PASSED"));
        Serial.println(F("Sensors: type  all read  , touch a sensor, swap a sensor and wait for [~]."));
        return;
    }

    /* 4. one board ON, all others must stay OFF */
    ok = commandAll(DOUT_REG_OUTPUT, DOUT_CMD_OFF, false, false);
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) {
        if (!isOutput(n)) continue;
        if (!IMPDigitalOut(IMPBus::address(n)).on().ok()) ok = false;
        for (uint8_t k = 1; k <= IMP_BUS_MAX_BOARDS; k++) {
            bool pin = false;
            if (isOutput(k) && (!IMPDigitalOut(IMPBus::address(k)).pinIsOn(pin) || pin != (k == n))) ok = false;
        }
        delay(300);
        if (!IMPDigitalOut(IMPBus::address(n)).off().ok()) ok = false;
        delay(200);
    }
    verdict(F("independent control (you heard them one by one)"), ok);

    /* 5. all together */
    ok = commandAll(DOUT_REG_OUTPUT, DOUT_CMD_ON, true, false);
    delay(300);
    if (!commandAll(DOUT_REG_OUTPUT, DOUT_CMD_OFF, false, false)) ok = false;
    verdict(F("simultaneous control (you heard them together)"), ok);

    if (s_failed) { Serial.print(s_failed); Serial.println(F(" test(s) FAILED")); }
    else          Serial.println(F("ALL PASSED"));
    Serial.println(F("Hot-plug: now unplug a board, wait for [-], plug it in, wait for [+]."));
}

/* ---------------- command line ---------------- */
static void help()
{
    Serial.println(F("1 on | 1 off | 1 beep | 1 read | 1 status   (any board number)"));
    Serial.println(F("all on | all off | all beep | all read | list | test | scan | forget | help"));
}

static void runCommand(char *line)
{
    char *who  = strtok(line, " ");
    char *what = strtok(NULL, " ");
    if (!who) return;

    if (!strcmp(who, "list"))   { listBoards(); return; }
    if (!strcmp(who, "test"))   { selfTest();   return; }
    if (!strcmp(who, "scan"))   { rawScan();    return; }
    if (!strcmp(who, "forget")) { bus.forgetAll(); listBoards(); return; }

    bool    all = !strcmp(who, "all");
    uint8_t n   = (uint8_t)atoi(who);
    if (!what || (!all && n == 0)) { help(); return; }

    if (!strcmp(what, "read")) {
        if (all) { for (uint8_t k = 1; k <= IMP_BUS_MAX_BOARDS; k++) if (bus.online(k)) printReading(k); }
        else if (bus.online(n)) printReading(n);
        else Serial.println(F("This board is not connected. Type: list"));
        return;
    }

    uint8_t reg, value;
    bool    expectOn = true;
    if      (!strcmp(what, "on"))   { reg = DOUT_REG_OUTPUT;     value = DOUT_CMD_ON; }
    else if (!strcmp(what, "off"))  { reg = DOUT_REG_OUTPUT;     value = DOUT_CMD_OFF; expectOn = false; }
    else if (!strcmp(what, "beep")) { reg = DOUT_REG_PULSE_10MS; value = BEEP_MS / 10; }
    else if (!strcmp(what, "status") && !all) {
        if (bus.online(n)) showStatus(n);
        else Serial.println(F("This board is not connected. Type: list"));
        return;
    }
    else { help(); return; }

    if (all)              commandAll(reg, value, expectOn, true);
    else if (isOutput(n)) printResult(n, IMPDigitalOut(IMPBus::address(n)).command(reg, value));
    else                  Serial.println(F("This board has no buzzer. Type: list  or  read"));
}

/* ---------------------------------------------------------------- */
void setup()
{
    Serial.begin(115200);
    Wire.begin();
    Wire.setClock(I2C_CLOCK_HZ);
    Wire.setWireTimeout(25000, true);
    delay(200);                                  /* let the boards boot */

    Serial.println();
    memset(s_newType, 0xFF, sizeof(s_newType));
    Serial.println(F("=== IMP sensor chain master (v3) ==="));
    bus.begin(onBusEvent);
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++)
        if (isOutput(n)) { commandAll(DOUT_REG_OUTPUT, DOUT_CMD_OFF, false, false); break; }
    listBoards();
    warnOldFirmware();
    help();
}

void loop()
{
    static char    line[24];
    static uint8_t len = 0;

    bus.task();                                  /* hot-plug detection */
    sensorTask();                                /* sensor swapped / touched */

    if (Wire.getWireTimeoutFlag()) {
        Wire.clearWireTimeoutFlag();
        Serial.println(F("[!] I2C timeout - normal while plugging, otherwise check wiring and pull-ups"));
    }

    while (Serial.available()) {
        char c = Serial.read();
        if (c == '\n' || c == '\r') {
            line[len] = 0;
            len = 0;
            runCommand(line);
        } else if (len < sizeof(line) - 1) {
            line[len++] = (char)tolower(c);
        }
    }
}
