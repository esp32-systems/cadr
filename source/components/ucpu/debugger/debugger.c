// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      debugger.c
//      Purpose :   The debugger : keys, running, stopping, stepping and breakpoints.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Running, the CPU runs at full speed, unless there is a breakpoint or a step over : then it is an
//      instruction at a time, and stops before either. Scroll Lock is checked between calls of DBGExecute() (a few
//      milliseconds, at most). Stopped, it waits here (keeping the display, USB and keys going) until it is told to step or
//      run.
//
//          Scroll Lock Stop (running), and show the debugger ; stopped, run
//          F5, ESC     Run
//          F7          Step one instruction
//          F8          Step over a call
//          F9          Breakpoint at the top of the disassembly (again : none)
//          F2          The disassembly back to the PC
//          F1          Reset the machine
//          0-7         The disassembly's address, in octal ; with SHIFT or CTRL, the memory's
//          Up, down    The memory, a screen back or on
//          F3          Main memory, and then the processor's own. Again : back to what Lisp sees
//          F4, F6      The one before, or after
//          TAB         Held, shows the machine's display
//

#include "common_module.h"
#include "keyboard_module.h"
#include "usb_keycodes.h"
#include "ucpu_module.h"
#include "cpu_debugger.h"
#include "debugger_local.h"

#define REDRAW          (100)                                                       // Milliseconds, while stopped
#define KEY_CALLS       (4)                                                         // Running, the keys are checked every so many calls
static int callsLeft = 0;

DEBUGGERSTATE dbg = {
    .running = true,
    .breakpoint = -1,
    .stepBreakpoint = -1
};

DBGMACHINE dbgMachine;
const uint32_t dbgViewSize[VIEWS] = { 1 << 24,1 << 22,UC_AMEM_SIZE,UC_PDL_SIZE,UC_SPC_SIZE,UC_DMEM_SIZE,UC_L1MAP_SIZE,UC_L2MAP_SIZE };
static void (*idle)(void) = NULL;

static bool startStopped = false,started = false;
static bool stepRequest = false,overRequest = false,resetRequest = false,runRequest = false;
static bool runOnRelease = false;                                                   // Run when the key that asked is up.
static uint32_t lastKeyCheck,lastDraw;
static volatile bool pressed[256];                                                  // Since they were last looked at : DBGKeyPressed()
static bool hit[256];                                                               // Those that were, at this look

static int32_t _PC(void) { return (int32_t)UCPUAddress(ucpu.ir); }
static void _Step(void) { if (!ucpu.isHalted) UCPURun(1); }

void DBGSetMachine(const DBGMACHINE *m) { dbgMachine = *m; }
void DBGSetIdle(void (*function)(void)) { idle = function; }

void DBGStartStopped(void) {
    startStopped = true;
}

bool DBGIsShowing(void) {
    return dbg.showing;
}

bool DBGIsStopped(void) {
    return !dbg.running;
}

// *******************************************************************************************
//
//                                  Running and stopping
//
// *******************************************************************************************

static void _Redraw(void) {
    DBGDrawScreen();
    DBGPlatformShow();
    lastDraw = COMClock();
}

/**
 * @brief      Stop, with the screen showing the PC.
 */
static void _Stop(void) {
    dbg.running = false;
    dbg.stepBreakpoint = -1;
    dbg.codeAddress = _PC();
    dbg.showing = true;
    for (int i = 0;i < 256;i++) pressed[i] = false;                                 // (Those were for the machine.)
    _Redraw();
    lastDraw = COMClock() - REDRAW;                                                 // (The machine's time isn't known until
                                                                                    // this returns, so it is drawn again then.)
}

/**
 * @brief      Run (F5, or stepping over). If the PC is on a breakpoint, that instruction is run first.
 */
static void _Run(void) {
    if (_PC() == dbg.breakpoint || _PC() == dbg.stepBreakpoint) _Step();
    dbg.running = true;
    dbg.showing = false;
    DBGPlatformShow();
}

// *******************************************************************************************
//
//                                          Keys
//
// *******************************************************************************************

/**
 * @brief      Step, and if that was a call, say where it comes back to : it is on the SPC stack. A JUMP or a DISPATCH can call,
 *             and whether it does is known only when it is done.
 *
 * @return     -1 if it wasn't a call
 */
static int32_t _StepOver(void) {
    const uint32_t kind = (UCPUGetWord(ucpu.ir) >> 43) & 3,depth = ucpu.spcPointer;
    _Step();
    if ((kind != 1 && kind != 2) || ucpu.spcPointer != (depth + 1) % UC_SPC_SIZE) return -1;
    return ucpu.spc[ucpu.spcPointer] % UC_IMEM_SIZE;
}

static const uint8_t octalKeys[8] = { KEY_0,KEY_1,KEY_2,KEY_3,KEY_4,KEY_5,KEY_6,KEY_7 };

/**
 * @brief      A key has been pressed. (This is in the keyboard's task.) It is kept until the debugger looks, so one that is
 *             let go again before that isn't missed.
 *
 * @param[in]  code  Its USB code
 */
void DBGKeyPressed(uint8_t code) { pressed[code] = true; }

/**
 * @brief      Take the keys pressed since last time, into hit[].
 */
static void _TakeKeys(void) {
    for (int i = 0;i < 256;i++) {
        hit[i] = pressed[i];
        if (hit[i]) pressed[i] = false;
    }
}

/**
 * @brief      Check the keys (at most once a millisecond), acting on those that have gone
 *             down.
 */
static void _Keys(void) {
    uint32_t now = COMClock();
    if (now == lastKeyCheck) return;
    lastKeyCheck = now;
    bool keys[256];
    for (int i = 0;i < 256;i++) keys[i] = KBDIsUSBKeyDown(i);
    _TakeKeys();
    #define PRESSED(k)  (hit[k])
    bool changed = false;
    if (dbg.running) {
        if (PRESSED(KEY_SCROLLLOCK)) _Stop();
    } else {
        if (PRESSED(KEY_F1)) resetRequest = true;
        for (int i = 0;i < 8;i++) {                                                 // Octal digits into the code address,
            if (PRESSED(octalKeys[i])) {                                            // with SHIFT or CTRL the data address.
                bool data = KBDIsKeyDown(KBD_MODIFIER);
                uint32_t *a = data ? &dbg.dataAddress : &dbg.codeAddress;
                *a = ((*a << 3) | i) & ((data ? dbgViewSize[dbg.view] : UC_IMEM_SIZE) - 1);
                changed = true;
            }
        }
        if (PRESSED(KEY_F2)) { dbg.codeAddress = _PC();changed = true; }
        if (PRESSED(KEY_F5) || PRESSED(KEY_ESC) || PRESSED(KEY_SCROLLLOCK)) runOnRelease = true;
        if (runOnRelease && !keys[KEY_F5] && !keys[KEY_ESC] && !keys[KEY_SCROLLLOCK]) {
            runOnRelease = false;runRequest = true;                                 // Run once the key is up, so the
        }                                                                           // program doesn't see it.
        if (PRESSED(KEY_F7)) stepRequest = true;
        if (PRESSED(KEY_F8)) stepRequest = overRequest = true;
        if (PRESSED(KEY_F9)) {
            dbg.breakpoint = (dbg.breakpoint == (int32_t)dbg.codeAddress) ? -1 : (int32_t)dbg.codeAddress;
            changed = true;
        }
        if (PRESSED(KEY_UP) || PRESSED(KEY_DOWN)) {                                 // The memory, a screen up or down.
            dbg.dataAddress = (dbg.dataAddress + (PRESSED(KEY_UP) ? -32 : 32)) & (dbgViewSize[dbg.view] - 1);
            changed = true;
        }
        int view = dbg.view;
        if (PRESSED(KEY_F3)) view = (view == VIEW_LISP) ? VIEW_MAIN : VIEW_LISP;
        if (view != VIEW_LISP && PRESSED(KEY_F4)) view = (view == VIEW_MAIN) ? VIEWS - 1 : view - 1;
        if (view != VIEW_LISP && PRESSED(KEY_F6)) view = (view == VIEWS - 1) ? VIEW_MAIN : view + 1;
        if (view != dbg.view) { dbg.view = view;dbg.dataAddress = 0;changed = true; }
        bool showing = !keys[KEY_TAB];                                              // TAB held : the display.
        if (showing != dbg.showing) { dbg.showing = showing;changed = true; }
    }
    if (changed) _Redraw();
}

// *******************************************************************************************
//
//                                      DBGExecute()
//
// *******************************************************************************************

/**
 * @brief      Run one at a time, for so many, or until the PC is somewhere to stop.
 *
 * @return     How many are left.
 */
static int _RunToBreak(int count) {
    while (count > 0) {
        _Step();count--;
        if (_PC() == dbg.breakpoint || _PC() == dbg.stepBreakpoint) { _Stop();break; }
    }
    return count;
}

/**
 * @brief      Run the microprocessor, under the debugger. Stopped, it waits here, until something is run or the application is
 *             being closed.
 *
 * @param[in]  count   How many
 *
 * @return     How many weren't done, and should be next
 */
int DBGExecute(int count) {
    if (!started) {
        started = true;
        DBGPlatformStart();
        if (startStopped) _Stop();
    }
    if (--callsLeft < 0 || pressed[KEY_SCROLLLOCK] || !dbg.running) { callsLeft = KEY_CALLS;_Keys(); }
    while (true) {
        if (resetRequest) {                                                         // F1
            resetRequest = false;
            dbgMachine.reset();
            dbg.codeAddress = _PC();
            _Redraw();
            return 0;                                                               // (The time is a new one.)
        }
        if (dbg.running) break;
        if (runRequest) {
            runRequest = false;
            _Run();
            break;
        }
        if (stepRequest) {
            stepRequest = false;count--;
            const int32_t back = overRequest ? _StepOver() : -1;
            if (!overRequest) _Step();
            overRequest = false;
            if (back >= 0 && back != _PC()) {
                dbg.stepBreakpoint = back;
                dbg.running = true;dbg.showing = false;
                DBGPlatformShow();
                break;
            }
            dbg.codeAddress = _PC();
            lastDraw = COMClock() - REDRAW;                                         // Drawn next time, as in _Stop().
            return count;
        }
        if (!COMAppRunning()) return 0;                                             // Closed : let the application end.
        COMUpdate();
        if (idle != NULL) idle();
        _Keys();
        if (COMClock() - lastDraw >= REDRAW) _Redraw();
    }
    if (dbg.breakpoint >= 0 || dbg.stepBreakpoint >= 0) return _RunToBreak(count);
    if (!ucpu.isHalted) UCPURun(count);
    return 0;
}
