/*
 * DaisyChainMaster.ino  -  Arduino UNO controls a chain of IMP boards.
 *
 * Every WeAct CH32V003 board runs the same firmware. Boards get their I2C
 * address automatically and can be plugged in or removed while running.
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
 *   test       automatic test            scan       raw address scan
 *   forget     clear the saved numbers   help
 */
#include <Wire.h>
#include "IMPModule.h"
#include "IMPBus.h"

#define I2C_CLOCK_HZ   100000UL
#define BEEP_MS        500
#define OLD_FW_ADDR    0x20            /* v1 firmware always starts here */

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
    Serial.print('.');         Serial.println(bus.board(n).firmware & 0x0F);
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
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++) if (bus.online(n)) printBoard(n);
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
    for (uint8_t n = 1; n <= IMP_BUS_MAX_BOARDS; n++)
        if (bus.online(n) && bus.board(n).type == 0) ok = false;
    verdict(F("board types identified"), ok);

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
    Serial.println(F("1 on | 1 off | 1 beep | 1 status   (any board number)"));
    Serial.println(F("all on | all off | all beep | list | test | scan | forget | help"));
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
    else                  Serial.println(F("No output board with this number. Type: list"));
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
    Serial.println(F("=== IMP daisy-chain master ==="));
    bus.begin(onBusEvent);
    if (bus.count()) commandAll(DOUT_REG_OUTPUT, DOUT_CMD_OFF, false, false);
    listBoards();
    warnOldFirmware();
    help();
}

void loop()
{
    static char    line[24];
    static uint8_t len = 0;

    bus.task();                                  /* hot-plug detection */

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
