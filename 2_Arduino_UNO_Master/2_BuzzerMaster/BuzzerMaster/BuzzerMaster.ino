/*
 * BuzzerMaster.ino  -  Arduino UNO as I2C master for an IMP buzzer module
 *                      (WeAct CH32V003F4U6 slave running the IMP firmware).
 *
 * Wiring (UNO -> WeAct board):
 *   A4 (SDA) -> C1 (PC1)      plus 4.7k pull-up from SDA to UNO 5V
 *   A5 (SCL) -> C2 (PC2)      plus 4.7k pull-up from SCL to UNO 5V
 *   GND      -> GND
 *
 * Open Serial Monitor at 115200 baud, line ending "Newline", and type:
 *   1  buzzer ON          0  buzzer OFF        p  beep 2 s
 *   s  status             i  module info       d  demo pattern
 *   a  change address     f  factory reset     c  scan bus
 *   h  help
 */
#include <Wire.h>
#include "IMPModule.h"

#define MODULE_ADDRESS   0x20      /* must match the slave (default 0x20) */
#define I2C_CLOCK_HZ     100000UL  /* 100 kHz: safest for long wires      */
#define FACTORY_ADDRESS  0x20      /* slave APP_I2C_DEFAULT_ADDR          */

IMPDigitalOut buzzer(MODULE_ADDRESS);

/* ------------------------------------------------------------------ */
static void printHex(uint8_t v)
{
    Serial.print(F("0x"));
    if (v < 0x10) Serial.print('0');
    Serial.print(v, HEX);
}

static void printResult(const __FlashStringHelper *what, const IMPResult &r)
{
    Serial.print(what);
    if (r.wire != 0) {
        Serial.print(F(" -> I2C error: "));
        Serial.println(IMPModule::wireErrorName(r.wire));
        return;
    }
    Serial.print(F(" -> I2C ACK, "));
    if (!r.confirmed) {
        Serial.println(F("but module did not confirm (timeout)"));
        return;
    }
    Serial.print(F("module result: "));
    Serial.print(IMPModule::resultName(r.result));
    Serial.print(F(", output: "));
    Serial.println((r.status & IMP_STATUS_ACTIVE) ? F("ON") : F("OFF"));
}

static void printStatus()
{
    IMPStatus st;
    bool on, pin;
    if (!buzzer.readStatus(st)) {
        Serial.println(F("Status: no reply from module"));
        return;
    }
    Serial.print(F("Status flags ")); printHex(st.flags);
    Serial.print(F("  ready="));  Serial.print((st.flags & IMP_STATUS_READY) ? 1 : 0);
    Serial.print(F(" active="));  Serial.print((st.flags & IMP_STATUS_ACTIVE) ? 1 : 0);
    Serial.print(F(" busy="));    Serial.print((st.flags & IMP_STATUS_BUSY) ? 1 : 0);
    Serial.print(F(" saved="));   Serial.print((st.flags & IMP_STATUS_CFG_SAVED) ? 1 : 0);
    Serial.print(F(" error="));   Serial.println((st.flags & IMP_STATUS_ERROR) ? 1 : 0);
    Serial.print(F("Last result: ")); Serial.print(IMPModule::resultName(st.lastResult));
    Serial.print(F("   commands processed: ")); Serial.println(st.cmdCount);
    if (buzzer.isOn(on) && buzzer.pinIsOn(pin)) {
        Serial.print(F("Output commanded: ")); Serial.print(on ? F("ON") : F("OFF"));
        Serial.print(F("   pin really: "));    Serial.println(pin ? F("ON") : F("OFF"));
    }
    uint8_t errs;
    if (buzzer.readReg(IMP_REG_ERR_COUNT, errs)) {
        Serial.print(F("Bus errors seen by module: ")); Serial.println(errs);
    }
}

static bool printInfo()
{
    IMPInfo info;
    if (!buzzer.identify(info)) {
        Serial.print(F("No IMP module answering at "));
        printHex(buzzer.address());
        Serial.println(F(" - type 'c' to scan the bus."));
        return false;
    }
    Serial.print(F("IMP module at ")); printHex(info.address);
    Serial.print(F("  type: "));       Serial.print(IMPModule::typeName(info.type));
    Serial.print(F("  fw: v"));        Serial.print(info.firmware >> 4);
    Serial.print('.');                 Serial.print(info.firmware & 0x0F);
    Serial.print(F("  protocol: v"));  Serial.print(info.protocol);
    Serial.print(F("  UID: "));
    for (int8_t i = 3; i >= 0; i--) { if (info.uid[i] < 0x10) Serial.print('0'); Serial.print(info.uid[i], HEX); }
    Serial.println();
    return true;
}

static void scanBus()
{
    uint8_t found = 0;
    Serial.println(F("Scanning 0x08..0x77 ..."));
    for (uint8_t a = IMP_ADDR_MIN; a <= IMP_ADDR_MAX; a++) {
        Wire.beginTransmission(a);
        uint8_t e = Wire.endTransmission();
        if (e == 0) {
            IMPModule m(a);
            IMPInfo info;
            Serial.print(F("  ")); printHex(a);
            if (m.identify(info)) {
                Serial.print(F("  IMP ")); Serial.println(IMPModule::typeName(info.type));
            } else {
                Serial.println(F("  (other I2C device)"));
            }
            found++;
        } else if (e == 4 || e == 5) {
            Serial.print(F("  ")); printHex(a);
            Serial.print(F("  bus problem: ")); Serial.println(IMPModule::wireErrorName(e));
        }
    }
    Serial.print(found); Serial.println(F(" device(s) found."));
}

static void changeAddress()
{
    Serial.println(F("New address in hex (08..77), e.g. 21 :"));
    Serial.setTimeout(15000);
    String s = Serial.readStringUntil('\n');
    s.trim();
    long a = strtol(s.c_str(), NULL, 16);
    if (a < IMP_ADDR_MIN || a > IMP_ADDR_MAX) {
        Serial.println(F("Invalid address, nothing changed."));
        return;
    }
    if (buzzer.changeAddress((uint8_t)a)) {
        Serial.print(F("Module now answers at ")); printHex((uint8_t)a);
        Serial.println(F(" (saved in its flash). Update MODULE_ADDRESS in this sketch."));
    } else {
        Serial.println(F("Address change FAILED - module kept its old address."));
    }
}

static void demo()
{
    Serial.println(F("Demo: 3 short beeps + 1 long (2.5 s)"));
    for (uint8_t i = 0; i < 3; i++) { printResult(F("pulse 100 ms"), buzzer.pulse(100)); delay(250); }
    printResult(F("pulse 2.5 s"), buzzer.pulse(2500));
}

static void help()
{
    Serial.println(F("Commands: 1=ON 0=OFF p=beep s=status i=info d=demo"));
    Serial.println(F("          a=change address f=factory reset c=scan h=help"));
}

/* ------------------------------------------------------------------ */
void setup()
{
    Serial.begin(115200);
    Wire.begin();
    Wire.setClock(I2C_CLOCK_HZ);
    Wire.setWireTimeout(25000, true);   /* 25 ms, reset TWI if the bus hangs */
    delay(200);                         /* give the slave time to boot */

    Serial.println();
    Serial.println(F("=== IMP buzzer master (Arduino UNO) ==="));
    printInfo();
    help();
}

void loop()
{
    if (Wire.getWireTimeoutFlag()) {
        Serial.println(F("WARNING: I2C timeout happened - check wiring and pull-ups"));
        Wire.clearWireTimeoutFlag();
    }

    if (!Serial.available()) return;
    char c = Serial.read();
    switch (c) {
    case '1': printResult(F("Buzzer ON  (reg 0x10 <- 0x01)"), buzzer.on());  break;
    case '0': printResult(F("Buzzer OFF (reg 0x10 <- 0x00)"), buzzer.off()); break;
    case 'p': printResult(F("Beep 2 s"), buzzer.pulse(2000));              break;
    case 's': printStatus();   break;
    case 'i': printInfo();     break;
    case 'd': demo();          break;
    case 'a': changeAddress(); break;
    case 'f':
        if (buzzer.factoryReset()) {
            buzzer.setAddress(FACTORY_ADDRESS);
            Serial.println(F("Factory reset sent. Module is back at 0x20."));
        } else {
            Serial.println(F("Factory reset FAILED (no ACK)."));
        }
        break;
    case 'c': scanBus();       break;
    case 'h': help();          break;
    default: break;            /* ignore CR/LF and unknown keys */
    }
}
