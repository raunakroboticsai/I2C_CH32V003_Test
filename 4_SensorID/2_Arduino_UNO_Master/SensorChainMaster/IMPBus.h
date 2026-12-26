/*
 * IMPBus.h  -  Plug-and-play manager for a chain of IMP boards.
 *
 * Finds boards by their chip unique ID, gives each one a private address
 * (board 1 = 0x30, board 2 = 0x31, ...), and notices boards that are
 * plugged in, removed or restarted while the system runs.
 *
 * The UNO's EEPROM remembers UID -> board number, so a board keeps its
 * number after power-off and when it is moved along the chain.
 */
#ifndef IMP_BUS_H
#define IMP_BUS_H

#include <Arduino.h>
#include <Wire.h>
#include "imp_protocol.h"

#define IMP_BUS_MAX_BOARDS   (IMP_POOL_LAST - IMP_POOL_FIRST + 1)   /* 16 */
#define IMP_BUS_POLL_MS      500
#define IMP_BUS_MAX_MISSES   3       /* missed polls before "removed" */

enum IMPBusEvent {
    IMP_EVT_NEW,          /* never seen before, got a free number          */
    IMP_EVT_BACK,         /* known board connected (again)                 */
    IMP_EVT_RESTARTED,    /* lost its address (reset/power dip), restored  */
    IMP_EVT_REMOVED,      /* stopped answering                             */
    IMP_EVT_FULL          /* a board is waiting but no address is free     */
};

struct IMPBoard {
    uint32_t uid;         /* 0xFFFFFFFF = number not used */
    uint8_t  type;        /* IMP_TYPE_xxx */
    uint8_t  firmware;
    uint8_t  misses;
    bool     online;
};

class IMPBus {
public:
    typedef void (*EventCallback)(IMPBusEvent event, uint8_t number);

    explicit IMPBus(TwoWire &wire = Wire) : _wire(wire), _cb(0), _last(0), _next(0), _full(false) {}

    void    begin(EventCallback cb);      /* load table, reset addresses, find boards */
    void    task();                       /* call often from loop(): hot-plug check   */
    uint8_t discover();                   /* address all waiting boards, returns count */
    void    restart();                    /* all boards drop their address, find again */
    void    forgetAll();                  /* clear the EEPROM table, number from 1     */

    /* Boards are numbered 1..IMP_BUS_MAX_BOARDS */
    bool            online(uint8_t number) const;
    uint8_t         count() const;                         /* boards online */
    const IMPBoard &board(uint8_t number) const { return _b[number - 1]; }
    void            setType(uint8_t number, uint8_t type) { _b[number - 1].type = type; }  /* sensor swapped */
    static uint8_t  address(uint8_t number) { return IMP_POOL_FIRST + number - 1; }

    /* One register write executed by every board at the same moment. */
    bool    broadcast(uint8_t reg, uint8_t value);

private:
    TwoWire      &_wire;
    EventCallback _cb;
    IMPBoard      _b[IMP_BUS_MAX_BOARDS];
    unsigned long _last;
    uint8_t       _next;
    bool          _full;

    bool    ping(uint8_t addr);
    bool    readRegs(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t len);
    bool    readIdentity(uint8_t addr, uint32_t &uid, uint8_t &type, uint8_t &fw);
    bool    enumCommand(uint8_t cmd, uint8_t arg, uint32_t uid);
    bool    search(uint8_t bits, uint32_t uid);
    bool    findOne(uint32_t &uid);
    uint8_t chooseSlot(uint32_t uid);
    bool    addBoard(uint32_t uid);
    void    checkPresence();
    void    event(IMPBusEvent e, uint8_t slot) { if (_cb) _cb(e, slot + 1); }
    void    loadTable();
    void    saveSlot(uint8_t slot);
};

#endif /* IMP_BUS_H */
