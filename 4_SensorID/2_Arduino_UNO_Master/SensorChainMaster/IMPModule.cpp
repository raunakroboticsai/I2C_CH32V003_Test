/*
 * IMPModule.cpp  -  Arduino master-side driver for IMP slaves.
 */
#include "IMPModule.h"

IMPModule::IMPModule(uint8_t address, TwoWire &wire) : _wire(wire), _addr(address) {}

bool IMPModule::ping()
{
    _wire.beginTransmission(_addr);
    return _wire.endTransmission() == 0;
}

uint8_t IMPModule::writeRegs(uint8_t reg, const uint8_t *data, uint8_t len)
{
    _wire.beginTransmission(_addr);
    _wire.write(reg);
    _wire.write(data, len);
    return _wire.endTransmission();          /* 0 = every byte was ACKed */
}

uint8_t IMPModule::writeReg(uint8_t reg, uint8_t value)
{
    return writeRegs(reg, &value, 1);
}

bool IMPModule::readRegs(uint8_t reg, uint8_t *data, uint8_t len)
{
    _wire.beginTransmission(_addr);
    _wire.write(reg);
    if (_wire.endTransmission(false) != 0) return false;   /* repeated START */
    if (_wire.requestFrom(_addr, len) != len) return false;
    for (uint8_t i = 0; i < len; i++) data[i] = (uint8_t)_wire.read();
    return true;
}

bool IMPModule::readReg(uint8_t reg, uint8_t &value)
{
    return readRegs(reg, &value, 1);
}

bool IMPModule::identify(IMPInfo &info)
{
    uint8_t b[4];
    if (!readRegs(IMP_REG_WHO_AM_I, b, 4)) return false;
    info.whoAmI   = b[0];
    info.protocol = b[1];
    info.type     = b[2];
    info.firmware = b[3];
    if (!readReg(IMP_REG_I2C_ADDR, info.address)) return false;
    if (!readRegs(IMP_REG_UID0, info.uid, 4)) return false;
    return info.whoAmI == IMP_WHO_AM_I_VALUE;
}

bool IMPModule::readStatus(IMPStatus &st)
{
    uint8_t b[3];
    if (!readRegs(IMP_REG_STATUS, b, 3)) return false;   /* STATUS, LAST_RESULT, CMD_COUNT */
    st.flags      = b[0];
    st.lastResult = b[1];
    st.cmdCount   = b[2];
    return true;
}

/*
 * Three levels of acknowledgment:
 *   1. I2C ACK of address + bytes         -> res.wire == 0
 *   2. module processed the write         -> CMD_COUNT changed (res.confirmed)
 *   3. module accepted the value          -> LAST_RESULT == IMP_RES_OK
 */
IMPResult IMPModule::command(uint8_t reg, uint8_t value, uint16_t timeoutMs)
{
    IMPResult res = { 0, IMP_RES_NONE, 0, false };
    IMPStatus before, now;

    if (!readStatus(before)) { res.wire = 2; return res; }   /* no reply */

    res.wire = writeReg(reg, value);
    if (res.wire != 0) return res;

    unsigned long start = millis();
    do {
        if (readStatus(now) && !(now.flags & IMP_STATUS_BUSY) &&
            now.cmdCount != before.cmdCount) {
            res.confirmed = true;
            res.result    = now.lastResult;
            res.status    = now.flags;
            return res;
        }
        delay(1);
    } while (millis() - start < timeoutMs);

    return res;                                   /* confirmed = false: timeout */
}

bool IMPModule::changeAddress(uint8_t newAddress)
{
    if (newAddress < IMP_ADDR_MIN || newAddress > IMP_ADDR_MAX) return false;

    /* One transaction: NEW_ADDR = newAddress, SYS_CMD = SAVE (auto-increment) */
    uint8_t data[2] = { newAddress, IMP_SYS_SAVE_ADDR };
    if (writeRegs(IMP_REG_NEW_ADDR, data, 2) != 0) return false;

    delay(20);                                    /* flash erase + write */
    uint8_t oldAddr = _addr;
    _addr = newAddress;
    uint8_t reported;
    if (readReg(IMP_REG_I2C_ADDR, reported) && reported == newAddress) return true;
    _addr = oldAddr;                              /* still on the old address */
    return false;
}

bool IMPModule::factoryReset()
{
    if (writeReg(IMP_REG_SYS_CMD, IMP_SYS_FACTORY_RESET) != 0) return false;
    delay(20);
    return true;
}

const char *IMPModule::resultName(uint8_t code)
{
    switch (code) {
    case IMP_RES_OK:         return "OK";
    case IMP_RES_BAD_REG:    return "BAD_REGISTER";
    case IMP_RES_BAD_VALUE:  return "BAD_VALUE";
    case IMP_RES_READ_ONLY:  return "READ_ONLY";
    case IMP_RES_QUEUE_FULL: return "QUEUE_FULL";
    case IMP_RES_FLASH_ERR:  return "FLASH_ERROR";
    case IMP_RES_NONE:       return "NONE";
    default:                 return "UNKNOWN";
    }
}

const char *IMPModule::wireErrorName(uint8_t code)
{
    switch (code) {
    case 0:  return "ACK";
    case 1:  return "data too long for buffer";
    case 2:  return "NACK on address (module not found)";
    case 3:  return "NACK on data";
    case 4:  return "other bus error";
    case 5:  return "timeout (bus stuck?)";
    default: return "unknown";
    }
}

const char *IMPModule::typeName(uint8_t type)
{
    switch (type) {
    case IMP_TYPE_NONE:        return "NONE";
    case IMP_TYPE_DIGITAL_OUT: return "BUZZER";
    case IMP_TYPE_DIGITAL_IN:  return "TOUCH";
    case IMP_TYPE_ANALOG_IN:   return "ANALOG_IN";
    case IMP_TYPE_PWM_OUT:     return "PWM_OUT";
    case IMP_TYPE_DHT11:       return "DHT11";
    case IMP_TYPE_UNKNOWN:     return "UNKNOWN_ID";
    default:                   return "UNKNOWN";
    }
}

/* ---------------- IMPDigitalOut ---------------- */
IMPResult IMPDigitalOut::pulse(uint16_t ms)
{
    uint16_t ticks = (ms + 5) / 10;
    if (ticks < 1)   ticks = 1;
    if (ticks > 255) ticks = 255;
    return command(DOUT_REG_PULSE_10MS, (uint8_t)ticks);
}

bool IMPDigitalOut::isOn(bool &state)
{
    uint8_t v;
    if (!readReg(DOUT_REG_OUTPUT, v)) return false;
    state = (v != 0);
    return true;
}

bool IMPDigitalOut::pinIsOn(bool &state)
{
    uint8_t v;
    if (!readReg(DOUT_REG_PIN_STATE, v)) return false;
    state = (v != 0);
    return true;
}
