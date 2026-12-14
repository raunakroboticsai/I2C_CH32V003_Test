/*
 * IMPModule.h  -  Arduino master-side driver for I2C Module Protocol (IMP)
 *                 slaves. Uses only the built-in Wire library.
 *
 * IMPModule      : generic part, works with ANY IMP module type
 * IMPDigitalOut  : buzzer / LED / relay modules (IMP_TYPE_DIGITAL_OUT)
 *
 * New module types: derive a new class from IMPModule and add
 * convenience functions for its registers - nothing else changes.
 */
#ifndef IMP_MODULE_H
#define IMP_MODULE_H

#include <Arduino.h>
#include <Wire.h>
#include "imp_protocol.h"

struct IMPInfo {
    uint8_t whoAmI;
    uint8_t protocol;
    uint8_t type;
    uint8_t firmware;
    uint8_t address;
    uint8_t uid[4];
};

struct IMPStatus {
    uint8_t flags;        /* IMP_STATUS_xxx  */
    uint8_t lastResult;   /* IMP_RES_xxx     */
    uint8_t cmdCount;
};

/* Outcome of a verified command (write + acknowledgment check). */
struct IMPResult {
    uint8_t wire;         /* 0 = I2C ACK OK, else Wire error code 1..5        */
    uint8_t result;       /* module's LAST_RESULT (IMP_RES_xxx)               */
    uint8_t status;       /* module's STATUS flags after the command          */
    bool    confirmed;    /* CMD_COUNT advanced = module processed the write  */
    bool ok() const { return wire == 0 && confirmed && result == IMP_RES_OK; }
};

class IMPModule {
public:
    explicit IMPModule(uint8_t address, TwoWire &wire = Wire);

    uint8_t address() const { return _addr; }
    void    setAddress(uint8_t a) { _addr = a; }

    bool    ping();                                       /* address ACKed?    */
    bool    identify(IMPInfo &info);                      /* true = IMP module */
    bool    readStatus(IMPStatus &st);

    /* Raw register access. write*() return the Wire status (0 = ACK). */
    uint8_t writeReg(uint8_t reg, uint8_t value);
    uint8_t writeRegs(uint8_t reg, const uint8_t *data, uint8_t len);
    bool    readReg(uint8_t reg, uint8_t &value);
    bool    readRegs(uint8_t reg, uint8_t *data, uint8_t len);

    /* Write + wait until the module confirms it processed the write. */
    IMPResult command(uint8_t reg, uint8_t value, uint16_t timeoutMs = 20);

    /* Address management (saved in the module's flash). */
    bool    changeAddress(uint8_t newAddress);
    bool    factoryReset();                               /* back to default   */

    static const char *resultName(uint8_t code);
    static const char *wireErrorName(uint8_t code);
    static const char *typeName(uint8_t type);

protected:
    TwoWire &_wire;
    uint8_t  _addr;
};

class IMPDigitalOut : public IMPModule {
public:
    explicit IMPDigitalOut(uint8_t address, TwoWire &wire = Wire)
        : IMPModule(address, wire) {}

    IMPResult on()            { return command(DOUT_REG_OUTPUT, DOUT_CMD_ON);  }
    IMPResult off()           { return command(DOUT_REG_OUTPUT, DOUT_CMD_OFF); }
    IMPResult set(bool state) { return state ? on() : off(); }
    IMPResult pulse(uint16_t ms);                         /* 10 .. 2550 ms     */

    bool isOn(bool &state);                               /* commanded state   */
    bool pinIsOn(bool &state);                            /* real pin level    */
};

#endif /* IMP_MODULE_H */
