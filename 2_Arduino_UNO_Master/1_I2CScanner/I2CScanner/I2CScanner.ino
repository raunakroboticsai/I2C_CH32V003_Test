/*
 * I2CScanner.ino  -  I2C bus doctor for Arduino UNO
 *
 * 1. Checks SDA/SCL idle levels BEFORE starting Wire:
 *      - detects missing external pull-up resistors
 *      - detects a line stuck LOW (short, or a slave holding the bus)
 * 2. Tries to free a stuck bus (9 clock pulses + STOP)
 * 3. Scans 0x08..0x77 and identifies IMP modules (WHO_AM_I = 0x5A)
 *
 * Uses only the built-in Wire library. Serial Monitor: 115200 baud.
 * Re-runs the scan every time you send any character.
 */
#include <Wire.h>

#define IMP_REG_WHO_AM_I     0x00
#define IMP_WHO_AM_I_VALUE   0x5A
#define IMP_REG_I2C_ADDR     0x08

static void printHex(uint8_t v)
{
    Serial.print(F("0x"));
    if (v < 0x10) Serial.print('0');
    Serial.print(v, HEX);
}

/* Returns false if the bus is unusable. */
static bool checkBusLines()
{
    Wire.end();                                 /* release A4/A5 to GPIO */

    /* a) no internal pull-up: a HIGH level means an external pull-up exists */
    pinMode(SDA, INPUT);
    pinMode(SCL, INPUT);
    delay(2);
    bool sdaExt = digitalRead(SDA);
    bool sclExt = digitalRead(SCL);

    /* b) with internal pull-up: LOW now means something drives the line low */
    pinMode(SDA, INPUT_PULLUP);
    pinMode(SCL, INPUT_PULLUP);
    delay(2);
    bool sdaUp = digitalRead(SDA);
    bool sclUp = digitalRead(SCL);

    Serial.println(F("--- Bus line check ---"));
    Serial.print(F("SDA (A4): ")); Serial.println(!sdaUp ? F("STUCK LOW") : sdaExt ? F("OK, pull-up present") : F("HIGH only with internal pull-up -> add 4.7k to 5V"));
    Serial.print(F("SCL (A5): ")); Serial.println(!sclUp ? F("STUCK LOW") : sclExt ? F("OK, pull-up present") : F("HIGH only with internal pull-up -> add 4.7k to 5V"));

    if (!sclUp) {
        Serial.println(F("SCL held low: check for a short to GND or an unpowered slave."));
        return false;
    }
    if (!sdaUp) {
        /* A slave was interrupted mid-byte and still drives SDA. Clock it out. */
        Serial.println(F("SDA held low: sending 9 clock pulses to free the bus..."));
        pinMode(SCL, OUTPUT);
        for (uint8_t i = 0; i < 9 && !digitalRead(SDA); i++) {
            digitalWrite(SCL, LOW);  delayMicroseconds(5);
            digitalWrite(SCL, HIGH); delayMicroseconds(5);
        }
        /* STOP condition: SDA low -> high while SCL high */
        pinMode(SDA, OUTPUT); digitalWrite(SDA, LOW); delayMicroseconds(5);
        pinMode(SCL, INPUT_PULLUP);                   delayMicroseconds(5);
        pinMode(SDA, INPUT_PULLUP);                   delayMicroseconds(5);
        if (!digitalRead(SDA)) {
            Serial.println(F("SDA still low - power-cycle the slave board."));
            return false;
        }
        Serial.println(F("Bus freed."));
    }
    return true;
}

static void scan()
{
    uint8_t found = 0;
    Serial.println(F("--- Scanning 0x08..0x77 at 100 kHz ---"));
    for (uint8_t a = 0x08; a <= 0x77; a++) {
        Wire.beginTransmission(a);
        uint8_t e = Wire.endTransmission();
        if (e == 0) {
            found++;
            Serial.print(F("Found ")); printHex(a);

            /* Is it an IMP module? Read WHO_AM_I with a repeated START. */
            Wire.beginTransmission(a);
            Wire.write(IMP_REG_WHO_AM_I);
            if (Wire.endTransmission(false) == 0 && Wire.requestFrom(a, (uint8_t)4) == 4) {
                uint8_t who = Wire.read(), proto = Wire.read(), type = Wire.read(), fw = Wire.read();
                if (who == IMP_WHO_AM_I_VALUE) {
                    Serial.print(F("  IMP module, type ")); Serial.print(type);
                    Serial.print(F(", protocol v")); Serial.print(proto);
                    Serial.print(F(", fw v")); Serial.print(fw >> 4); Serial.print('.'); Serial.print(fw & 0x0F);
                } else {
                    Serial.print(F("  (not an IMP module)"));
                }
            }
            Serial.println();
        } else if (e == 4) {
            Serial.print(F("Bus error at ")); printHex(a); Serial.println();
        } else if (e == 5) {
            Serial.print(F("Timeout at ")); printHex(a);
            Serial.println(F(" - SCL may be stuck or held by clock stretching"));
        }
    }
    if (found == 0) {
        Serial.println(F("No devices found. Check: GND shared, SDA->C1, SCL->C2,"));
        Serial.println(F("pull-ups fitted, slave powered and programmed (blue LED blinks)."));
    } else {
        Serial.print(found); Serial.println(F(" device(s) found."));
    }
}

void setup()
{
    Serial.begin(115200);
    delay(300);
    Serial.println(F("\n=== I2C bus doctor ==="));
}

void loop()
{
    if (checkBusLines()) {
        Wire.begin();
        Wire.setClock(100000);
        Wire.setWireTimeout(25000, true);
        scan();
    }
    Serial.println(F("Send any character to scan again.\n"));
    while (!Serial.available()) { }
    while (Serial.available()) Serial.read();
}
