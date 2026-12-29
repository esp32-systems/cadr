// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      input.c
//      Purpose :   Keys for the emulator itself, and the keyboard and mouse for the machine
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Ctrl-Escape     Turn it off and on : a cold boot
//      Pause           A warm boot : what is in the memory stays
//      Ctrl-F12        Turbo
//      Either Shift    With the mouse's left button, the middle one
//      The wheel       Turned either way, a click of the middle one
//
//      Lisp uses all three of a mouse's buttons. A wheel that can be pushed is the middle one. (From Oberon's input.c.)
//

#include <stdlib.h>
#include <string.h>
#include "cadr.h"
#include "cadr_module.h"
#include "iob_module.h"
#include "usb_keycodes.h"
#include "input.h"
#include "menu.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif

#define CTRL            (0x11)                                                      // Either
#define EVENTS          (64)                                                        // A power of 2
#define EVENT_DOWN      (0x100)
#define WHEEL_DOWN      (5)                                                         // Frames that the wheel's click is down for
#define WHEEL_STILL     (20)                                                        // and that it has to be still for, before another
#define WARM_BOOT       (0xF90062)                                                  // What the keyboard sent for one
#define AWAY_MS         (250)                                                       // Not asked for this long : the menu, or the debugger, was open

static uint16_t events[EVENTS];                                                     // From the keyboard's task, for the one that runs the machine
static uint32_t eventsIn = 0,eventsOut = 0;
static volatile bool resetWanted = false,warmWanted = false,turboWanted = false,isShift[2] = { false,false };
static int held = 0,turned = 0;

static void _KeyChanged(uint8_t code,uint8_t modifiers,bool isDown) {               // (This is in the keyboard's task.)
    if (code == KEY_LEFTSHIFT) isShift[0] = isDown;
    if (code == KEY_RIGHTSHIFT) isShift[1] = isDown;
    #ifdef CPU_DEBUGGER
    if (isDown && DBGIsStopped()) { DBGKeyPressed(code);return; }
    #endif
    if (isDown && MENKey(code)) return;
    #ifdef CPU_DEBUGGER
    if (isDown) DBGKeyPressed(code);
    #endif
    if (isDown && code == KEY_ESC && (modifiers & CTRL)) { resetWanted = true;return; }
    if (isDown && code == KEY_F12 && (modifiers & CTRL)) { turboWanted = true;return; }
    if (code == KEY_PAUSE) { if (isDown) warmWanted = true;return; }
    if (eventsIn - __atomic_load_n(&eventsOut,__ATOMIC_ACQUIRE) >= EVENTS) return;
    events[eventsIn % EVENTS] = code | (isDown ? EVENT_DOWN : 0);
    __atomic_store_n(&eventsIn,eventsIn + 1,__ATOMIC_RELEASE);
}

void INPInitialise(void) { KBDSetKeyHandler(_KeyChanged); }

/**
 * @brief      Turn it off and on.
 */
void INPRestart(void) {
    KEYType("");DSKFlush();
    MCHReset(true);
}

/**
 * @brief      Start again with what is in the memory. The keyboard could do it, and the microcode looks at which key it was.
 */
void INPWarmBoot(void) {
    KEYType("");
    MCHReset(false);
    IOBKey(WARM_BOOT);
}

bool INPStart(const char *name) {
    if (!DSKInsert(name)) return false;
    INPRestart();
    return true;
}

void INPHoldButtons(int buttons) { held = buttons; }
void INPTurnWheel(int clicks) { turned += clicks; }

/**
 * @brief      Shift and the left button are the middle one. It is what Shift was when the button went down that matters, so letting
 *             go of Shift first doesn't make it the left one.
 */
static int _ShiftedLeft(int buttons) {
    static bool wasLeft = false,isMiddle = false;
    const bool isLeft = (buttons & IOB_LEFT) != 0;
    if (isLeft && !wasLeft) isMiddle = isShift[0] || isShift[1];
    wasLeft = isLeft;
    return (isLeft && isMiddle) ? ((buttons & ~IOB_LEFT) | IOB_MIDDLE) : buttons;
}

/**
 * @brief      Turning the wheel clicks the middle button. However far it is turned at once, it is one click, or a command would be
 *             done several times.
 *
 * @return     IOB_MIDDLE while it is down, or 0
 */
static int _WheelClick(void) {
    static int32_t last = 0;
    static uint32_t moved = 0,pressed = 0,asked = 0;
    static bool isTurning = false;
    const int32_t wheel = HIDGetMouseWheel() + turned;
    const uint32_t frame = MCHGetStatistics()->frames,now = COMClock();
    if (now - asked > AWAY_MS) last = wheel;                                        // What was turned then isn't for the machine
    asked = now;
    if (wheel != last) {
        last = wheel;moved = frame;
        if (!isTurning) { isTurning = true;pressed = frame; }
    } else if (isTurning && frame - moved >= WHEEL_STILL) isTurning = false;
    return (isTurning && frame - pressed < WHEEL_DOWN) ? IOB_MIDDLE : 0;
}

/**
 * @brief      The PC's pointer is where the machine's is. The board's mouse only says how far it has moved.
 */
static void _Mouse(void) {
    static int lastX = -1,lastY = -1;
    static int32_t movedX = 0,movedY = 0;
    int32_t x = 0,y = 0,down = 0;
    int px,py;
    HIDGetMouseStatus(NULL,NULL,&down);
    if (HIDGetPointer(&px,&py)) {
        if (px != lastX || py != lastY) { lastX = px;lastY = py;VIDToMachine(&px,&py);KEYPlaceMouse(px,py); }
    } else if (HIDGetMouseMovement(&x,&y)) {
        if (x != movedX || y != movedY) KEYMoveMouse(x - movedX,y - movedY);
        movedX = x;movedY = y;
    }
    KEYSetButtons(_ShiftedLeft(((down & 1) ? IOB_LEFT : 0) | ((down & 2) ? IOB_MIDDLE : 0) | ((down & 4) ? IOB_RIGHT : 0) | held) | _WheelClick());
}

void INPUpdate(void) {
    while (eventsOut != __atomic_load_n(&eventsIn,__ATOMIC_ACQUIRE)) {
        const uint16_t e = events[eventsOut % EVENTS];
        __atomic_store_n(&eventsOut,eventsOut + 1,__ATOMIC_RELEASE);
        KEYUSBKey((uint8_t)e,(e & EVENT_DOWN) != 0);
    }
    _Mouse();
    if (turboWanted) { turboWanted = false;MCHSetTurbo(!MCHGetTurbo()); }
    if (resetWanted) { resetWanted = false;INPRestart(); }
    if (warmWanted) { warmWanted = false;INPWarmBoot(); }
}
