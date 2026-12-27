// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      iob.c
//      Purpose :   The CADR's I/O board : keyboard, mouse and clocks.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      sys/doc/iob.text, in System 100, describes it. The Chaosnet is on the same board, but has its own part here.
//
//      The keyboard sends 24 bits for each key that goes down, or up. The board only has room for one, so those that
//      come before it is read wait in a queue here. A key can't be lost.
//

#include "iob_module.h"

#define KEY_LOW         (000)                                                       // Registers
#define KEY_HIGH        (002)
#define MOUSE_Y         (004)
#define MOUSE_X         (006)
#define SPEAKER         (010)
#define STATUS          (012)
#define CLOCK_LOW       (020)
#define CLOCK_HIGH      (022)
#define TIMER           (024)

#define MOUSE_ENABLE    (1u << 1)                                                   // In STATUS : these can interrupt
#define KEY_ENABLE      (1u << 2)
#define TIMER_ENABLE    (1u << 3)
#define MOUSE_READY     (1u << 4)
#define KEY_READY       (1u << 5)
#define TIMER_READY     (1u << 6)
#define CAN_WRITE       (017)

#define VECTOR_KEY      (0260)
#define VECTOR_MOUSE    (0264)
#define VECTOR_TIMER    (0274)

#define QUEUE           (64)                                                        // A power of 2
#define TIMER_US        (16)                                                        // The timer counts these

static const IOBHOST *host;
static uint32_t status = 0,clockHeld = 0,slowClock = 0,lastKey = 0;
static uint32_t queue[QUEUE],queueIn = 0,queueOut = 0;
static int64_t timerEnd = -1;                                                       // or -1
static int mouseX = 0,mouseY = 0,buttons = 0;

void IOBInitialise(const IOBHOST *h) { host = h; }

void IOBReset(void) {
    status = slowClock = clockHeld = 0;timerEnd = -1;
    mouseX = mouseY = buttons = 0;
    queueIn = queueOut = 0;
}

bool IOBKey(uint32_t code) {
    if (queueIn - queueOut >= QUEUE) return false;
    queue[queueIn++ % QUEUE] = code;
    return true;
}
bool IOBKeysWanted(void) { return (status & KEY_ENABLE) != 0; }
int IOBKeysWaiting(void) { return queueIn - queueOut + ((status & KEY_READY) ? 1 : 0); }

void IOBMoveMouse(int dx,int dy) {
    if (dx == 0 && dy == 0) return;
    mouseX = (mouseX + dx) & 07777;mouseY = (mouseY + dy) & 07777;
    status |= MOUSE_READY;
}

void IOBSetButtons(int b) {
    if (b != buttons) status |= MOUSE_READY;
    buttons = b;
}

void IOBRetrace(void) { slowClock = (slowClock + 1) & 0xFFFF; }

/**
 * @brief      Does anything want an interrupt ? The next key is given to the board here as well, so there is some time
 *             between them, as there really is.
 */
int IOBInterrupt(int64_t now) {
    if ((status & KEY_READY) == 0 && queueIn != queueOut) { lastKey = queue[queueOut++ % QUEUE];status |= KEY_READY; }
    if (timerEnd >= 0 && now >= timerEnd) { timerEnd = -1;status |= TIMER_READY; }
    if ((status & KEY_READY) && (status & KEY_ENABLE)) return VECTOR_KEY;
    if ((status & MOUSE_READY) && (status & MOUSE_ENABLE)) return VECTOR_MOUSE;
    if ((status & TIMER_READY) && (status & TIMER_ENABLE)) return VECTOR_TIMER;
    return 0;
}

uint32_t IOBRead(uint32_t offset) {
    switch (offset) {
        case KEY_LOW:    status &= ~KEY_READY;return lastKey & 0xFFFF;
        case KEY_HIGH:   return (lastKey >> 16) & 0xFF;
        case MOUSE_Y:    status &= ~MOUSE_READY;return mouseY | (buttons << 12);
        case MOUSE_X:    return mouseX | ((mouseX & 3) << 12) | ((mouseY & 3) << 14);
        case SPEAKER:    host->speaker();return 0;
        case STATUS:     return status;
        case CLOCK_LOW:  clockHeld = (uint32_t)host->now();return clockHeld & 0xFFFF;
        case CLOCK_HIGH: return clockHeld >> 16;
        case TIMER:      return slowClock;
    }
    return 0;
}

void IOBWrite(uint32_t offset,uint32_t data) {
    switch (offset) {
        case SPEAKER:    host->speaker();break;
        case STATUS:     status = (status & ~CAN_WRITE) | (data & CAN_WRITE);break;
        case TIMER:      status &= ~TIMER_READY;timerEnd = host->now() + (int64_t)(data & 0xFFFF) * TIMER_US;break;
    }
}
