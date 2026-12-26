/*
 * IMPBus.cpp  -  Plug-and-play manager for a chain of IMP boards.
 *
 * How boards are told apart with only SDA and SCL:
 *   1. ENUM_SEARCH asks "who has a UID starting with these bits?"
 *   2. Matching boards ACK the PROBE address. An ACK is a line pulled low,
 *      so any number of boards can ACK together without a conflict.
 *   3. Adding one bit at a time leaves exactly one board after 32 steps.
 *   4. ENUM_ASSIGN gives that UID a private address. Repeat for the rest.
 */
#include <EEPROM.h>
#include "IMPBus.h"

#define NO_UID        0xFFFFFFFFUL
#define NO_SLOT       0xFF
#define EE_MAGIC_ADDR 0
#define EE_TABLE_ADDR 2
#define EE_MAGIC      0x4942u           /* "BI" */

/* ---------------- low level ---------------- */
bool IMPBus::ping(uint8_t addr)
{
    _wire.beginTransmission(addr);
    return _wire.endTransmission() == 0;
}

bool IMPBus::readRegs(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t len)
{
    _wire.beginTransmission(addr);
    _wire.write(reg);
    if (_wire.endTransmission(false) != 0) return false;
    if (_wire.requestFrom(addr, len) != len) return false;
    for (uint8_t i = 0; i < len; i++) data[i] = (uint8_t)_wire.read();
    return true;
}

bool IMPBus::readIdentity(uint8_t addr, uint32_t &uid, uint8_t &type, uint8_t &fw)
{
    uint8_t h[4], u[4];
    if (!readRegs(addr, IMP_REG_WHO_AM_I, h, 4)) return false;
    if (h[0] != IMP_WHO_AM_I_VALUE) return false;
    if (!readRegs(addr, IMP_REG_UID0, u, 4)) return false;
    type = h[2];
    fw   = h[3];
    uid  = (uint32_t)u[0] | ((uint32_t)u[1] << 8) |
           ((uint32_t)u[2] << 16) | ((uint32_t)u[3] << 24);
    return true;
}

bool IMPBus::broadcast(uint8_t reg, uint8_t value)
{
    _wire.beginTransmission((uint8_t)IMP_ADDR_GROUP);
    _wire.write(reg);
    _wire.write(value);
    return _wire.endTransmission() == 0;         /* at least one board ACKed */
}

bool IMPBus::enumCommand(uint8_t cmd, uint8_t arg, uint32_t uid)
{
    _wire.beginTransmission((uint8_t)IMP_ADDR_GROUP);
    _wire.write((uint8_t)IMP_REG_ENUM_CMD);
    _wire.write(cmd);
    _wire.write(arg);
    for (uint8_t i = 0; i < 4; i++) _wire.write((uint8_t)(uid >> (8 * i)));
    bool ok = _wire.endTransmission() == 0;
    delayMicroseconds(200);                      /* boards react in their STOP interrupt */
    return ok;
}

/* true = at least one board without an address has these low UID bits */
bool IMPBus::search(uint8_t bits, uint32_t uid)
{
    return enumCommand(IMP_ENUM_SEARCH, bits, uid) && ping(IMP_ADDR_PROBE);
}

/* ---------------- discovery ---------------- */
bool IMPBus::findOne(uint32_t &uid)
{
    uid = 0;
    if (!search(0, 0)) return false;             /* nobody is waiting */
    for (uint8_t bit = 0; bit < 32; bit++) {
        /* somebody matches so far: if nobody has a 0 here, they have a 1 */
        if (!search(bit + 1, uid)) uid |= 1UL << bit;
    }
    return search(32, uid);                      /* a glitch on the way ends here */
}

/* Same UID -> same number. Otherwise a never-used number, otherwise the
 * number of an absent board. Addresses used by other chips are skipped. */
uint8_t IMPBus::chooseSlot(uint32_t uid)
{
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
        if (_b[i].uid != uid) continue;
        if (!ping(address(i + 1))) return i;
        _b[i].uid = NO_UID;                      /* a foreign chip sits there now */
        _b[i].online = false;
        saveSlot(i);
    }
    for (uint8_t pass = 0; pass < 2; pass++) {
        for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
            if (_b[i].online) continue;
            if (pass == 0 && _b[i].uid != NO_UID) continue;
            if (!ping(address(i + 1))) return i;
        }
    }
    return NO_SLOT;
}

bool IMPBus::addBoard(uint32_t uid)
{
    uint8_t slot = chooseSlot(uid);
    if (slot == NO_SLOT) {
        if (!_full) event(IMP_EVT_FULL, 0);
        _full = true;
        return false;
    }
    _full = false;

    if (!enumCommand(IMP_ENUM_ASSIGN, address(slot + 1), uid)) return false;

    uint32_t check;
    uint8_t  type, fw;
    if (!readIdentity(address(slot + 1), check, type, fw) || check != uid) return false;

    IMPBoard   &b = _b[slot];
    IMPBusEvent e = (b.uid != uid) ? IMP_EVT_NEW : b.online ? IMP_EVT_RESTARTED : IMP_EVT_BACK;
    b.type     = type;
    b.firmware = fw;
    b.misses   = 0;
    b.online   = true;
    if (b.uid != uid) { b.uid = uid; saveSlot(slot); }
    event(e, slot);
    return true;
}

uint8_t IMPBus::discover()
{
    uint8_t  added = 0;
    uint32_t uid;
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
        if (!findOne(uid) || !addBoard(uid)) break;   /* the next poll tries again */
        added++;
    }
    return added;
}

void IMPBus::restart()
{
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) _b[i].online = false;
    enumCommand(IMP_ENUM_RESET, 0, 0);
    discover();
    _last = millis();
}

void IMPBus::checkPresence()
{
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
        if (!_b[i].online) continue;
        if (ping(address(i + 1))) {
            _b[i].misses = 0;
        } else if (++_b[i].misses >= IMP_BUS_MAX_MISSES) {
            _b[i].online = false;
            event(IMP_EVT_REMOVED, i);
        }
    }

    /* A board that was only unreachable for a while (loose cable) still has
     * its address, so ENUM_SEARCH does not see it. Look at one per poll. */
    for (uint8_t n = 0; n < IMP_BUS_MAX_BOARDS; n++) {
        uint8_t i = _next;
        _next = (_next + 1) % IMP_BUS_MAX_BOARDS;
        if (_b[i].online || _b[i].uid == NO_UID) continue;
        uint32_t uid;
        uint8_t  type, fw;
        if (readIdentity(address(i + 1), uid, type, fw) && uid == _b[i].uid) {
            _b[i].type     = type;
            _b[i].firmware = fw;
            _b[i].misses   = 0;
            _b[i].online   = true;
            event(IMP_EVT_BACK, i);
        }
        break;
    }
}

void IMPBus::task()
{
    if (millis() - _last < IMP_BUS_POLL_MS) return;
    _last = millis();
    discover();
    checkPresence();
}

/* ---------------- table ---------------- */
bool IMPBus::online(uint8_t number) const
{
    return number >= 1 && number <= IMP_BUS_MAX_BOARDS && _b[number - 1].online;
}

uint8_t IMPBus::count() const
{
    uint8_t n = 0;
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) if (_b[i].online) n++;
    return n;
}

void IMPBus::saveSlot(uint8_t slot)
{
    EEPROM.put(EE_TABLE_ADDR + slot * 4, _b[slot].uid);   /* writes only changed bytes */
}

void IMPBus::loadTable()
{
    uint16_t magic;
    EEPROM.get(EE_MAGIC_ADDR, magic);
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
        _b[i].uid = NO_UID;
        _b[i].type = _b[i].firmware = _b[i].misses = 0;
        _b[i].online = false;
        if (magic == EE_MAGIC) EEPROM.get(EE_TABLE_ADDR + i * 4, _b[i].uid);
        else                   saveSlot(i);
    }
    if (magic != EE_MAGIC) { magic = EE_MAGIC; EEPROM.put(EE_MAGIC_ADDR, magic); }
}

void IMPBus::forgetAll()
{
    for (uint8_t i = 0; i < IMP_BUS_MAX_BOARDS; i++) {
        _b[i].uid = NO_UID;
        saveSlot(i);
    }
    restart();
}

void IMPBus::begin(EventCallback cb)
{
    _cb = cb;
    loadTable();
    restart();
}
