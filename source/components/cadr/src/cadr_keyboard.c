// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_keyboard.c
//      Purpose :   The CADR's keyboard and mouse, from USB ones, or from a script.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The keyboard is the second one, called the Space Cadet's. It sends a code when a key goes down, and again when it
//      goes up. Lisp works out what that means, with a table (KBD-NEW-TABLE, in sys/window/cold.lisp : the codes here are
//      from it). The shifts are keys like the others.
//
//      Its keys aren't marked as a PC's are. [ and ] are the shifts of ( and ), and { and } have keys of their own. For
//      those the shift that Lisp sees is changed while the key goes down, and then put back.
//
//      It didn't repeat a key that is held. This does, as everybody expects it to.
//
//      The mouse only says how far it has moved. Lisp makes it go further if it is moved quickly. So to put the pointer
//      somewhere it is moved a little, and that is done again until Lisp has it there. The microcode keeps where it is
//      in A memory, at the same place in each version that there is.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "cadr_module.h"
#include "iob_module.h"
#include "tv_module.h"
#include "usb_keycodes.h"

#define SOURCE              (0xF90000)                                              // A new keyboard's codes have this too
#define KEY_IS_UP           (1u << 8)
#define ALL_UP              (1u << 15)                                              // Sent when no key is down. (kbds.text says bit 9 ; it isn't.)
#define LK_SHIFT            (0024)                                                  // Its keys
#define LK_CTRL             (0020)
#define LK_META             (0045)
#define LK_CAPS             (0125)
#define NEEDS_SHIFT         (0x200)                                                 // In the tables : with shift, whatever the PC's is
#define NEEDS_NONE          (0x400)                                                 // and without it

#define REPEAT_AFTER        (30)                                                    // Frames
#define REPEAT_EACH         (3)
#define MOST_TYPED          (8 * 1024)
#define TYPE_EACH           (2)                                                     // Frames for each character, so Lisp keeps up
#define MOST_AT_ONCE        (6)                                                     // Codes that a character can need
#define CLOSE_FRAMES        (120)                                                   // Moving the pointer, before giving up

#define A_VERSION           (0040)                                                  // In A memory : the microcode's
#define A_CURSOR_STATE      (0115)                                                  // 0 when Lisp has no pointer
#define A_MOUSE_X           (0116)
#define A_MOUSE_Y           (0117)

//
//      USB's keys from KEY_A on, as the CADR's
//
static const uint16_t codes[] = {
    0123,0114,0164,0163,0162,0013,0113,0053,0032,0153,0033,0073,0154,0054,0072,0172,0122,0012,0063,0112,0152,0014,0062,0064,0052,0124, // A-Z
    0121,0061,0161,0011,0111,0051,0151,0031,0071,0171,                              // 1-9, 0
    0136,0143,0023,0022,0134,0131,0126,                                             // Return, Escape (Alt Mode), Rubout, Tab, Space, -, =
    0132 | NEEDS_SHIFT,0137 | NEEDS_SHIFT,0037,0037,0173,0133,0077,0034,0074,0174,0125, // [ ] \ # ; ' ` , . / Caps Lock
    0040,0141,0042,0067,0110,0116,0100,0107,0167,0047,0046,0156,                    // F1-F12 : Terminal, System, Network, Abort, Clear Input,
                                                                                    // Help, Macro, Call, Break, Resume, Status, End
    0,0,0030,                                                                       // (The emulator's), (the same), Pause : Hold Output
    0036,0117,0106,0050,0017,0176,                                                  // Insert : Line, Home : Hand left, Page Up : Hand up, Delete :
                                                                                    // Clear Screen, End : Hand right, Page Down : Hand down
    0067,0110,0047,0141,                                                            // Right, left, down, up. (There are no arrows : Abort, Clear Input, Resume, System)
    0003,0174,0160,0021,0170,0136,                                                  // Num Lock : Mode Lock, then the keypad : /, * Overstrike,
    0101,0001,0102,0002,0111,0051,0151,0031,0071,0171,0074,                         // - plus or minus, + Stop Output, Enter, 1-4 Roman I-IV, 5-9 0 .
    0037,0035                                                                       // The extra \ of a British keyboard, and Menu : Greek
};
static const uint8_t shifts[] = { LK_CTRL,LK_SHIFT,LK_META,0145,0026,0025,0065,0155 }; // From KEY_LEFTCTRL : left Win is Hyper, right Alt Super, right Win Top

static uint8_t held[128 / 8 * 2];                                                   // Which of the CADR's keys are down, a bit each
static uint8_t repeating = 0;                                                       // USB's
static int repeatIn = 0;
static bool isCaps = false;
static char typing[MOST_TYPED + 1];
static int typingAt = 0,typingSize = 0,typeIn = 0;
static bool isPlacing = false;
static int placeX,placeY,placeLeft = 0;

static bool _IsHeld(int k) { return (held[k >> 3] >> (k & 7)) & 1; }
static bool _IsShifted(void) { return _IsHeld(LK_SHIFT) || _IsHeld(0025); }

/**
 * @brief      The microcode looks for a key as it starts, and if there is one it is a warm boot. So none are sent until it has said
 *             that it wants them.
 */
static void _Send(uint32_t code) { if (IOBKeysWanted()) IOBKey(SOURCE | code); }

static void _Hold(int k,bool isDown) {
    if (isDown) held[k >> 3] |= 1 << (k & 7); else held[k >> 3] &= ~(1 << (k & 7));
    _Send(k | (isDown ? 0 : KEY_IS_UP));
}

/**
 * @brief      Send a key going down, with the shift that it needs.
 */
static void _Down(uint16_t entry) {
    const int k = entry & 0177;
    const bool isLeft = _IsHeld(LK_SHIFT),isRight = _IsHeld(0025);
    const bool add = (entry & NEEDS_SHIFT) && !isLeft && !isRight,remove = (entry & NEEDS_NONE) && (isLeft || isRight);
    if (add) _Send(LK_SHIFT);
    if (remove) { if (isLeft) _Send(LK_SHIFT | KEY_IS_UP);if (isRight) _Send(0025 | KEY_IS_UP); }
    held[k >> 3] |= 1 << (k & 7);_Send(k);
    if (add) _Send(LK_SHIFT | KEY_IS_UP);
    if (remove) { if (isLeft) _Send(LK_SHIFT);if (isRight) _Send(0025); }
}

static uint16_t _Entry(uint8_t code) {
    const unsigned n = (unsigned)code - KEY_A;
    uint16_t entry = (n < sizeof(codes) / sizeof(codes[0])) ? codes[n] : 0;
    if (_IsShifted() && code == KEY_LEFTBRACE) entry = 0166 | NEEDS_NONE;           // { and } aren't the shifts of anything
    if (_IsShifted() && code == KEY_RIGHTBRACE) entry = 0146 | NEEDS_NONE;
    return entry;
}

void KEYUSBKey(uint8_t code,bool isDown) {
    if (code >= KEY_LEFTCTRL && code <= KEY_RIGHTMETA) { _Hold(shifts[code - KEY_LEFTCTRL],isDown);repeating = 0; }
    else if (code == KEY_CAPSLOCK) { if (isDown) { isCaps = !isCaps;_Hold(LK_CAPS,isCaps); } } // The real one stays down until it is pressed again
    else {
        const uint16_t entry = _Entry(code);
        if ((entry & 0177) == 0) return;
        if (isDown) { _Down(entry);repeating = code;repeatIn = REPEAT_AFTER; }
        else { _Hold(entry & 0177,false);if (repeating == code) repeating = 0; }
        if (!isDown && (code == KEY_LEFTBRACE || code == KEY_RIGHTBRACE)) {         // (Shift may have changed since)
            _Hold(code == KEY_LEFTBRACE ? 0166 : 0146,false);_Hold(code == KEY_LEFTBRACE ? 0132 : 0137,false);
        }
    }
    if (isDown) return;
    for (int i = 0;i < (int)sizeof(held);i++) if ((held[i] & ~((i == LK_CAPS >> 3) ? 1 << (LK_CAPS & 7) : 0)) != 0) return;
    _Send(ALL_UP | (isCaps ? 010 : 0));                                             // It puts right anything that Lisp has missed
}

void KEYReset(void) {
    memset(held,0,sizeof(held));
    repeating = 0;isPlacing = isCaps = false;typingAt = typingSize = 0;
    IOBSetButtons(0);
}

// *******************************************************************************************
//
//                                      Typing by itself
//
// *******************************************************************************************

//
//      The characters of USB's keys from KEY_A on. Escape is Alt Mode, 8 and 127 are Rubout, and 1 is none.
//
static const char plain[]   = "abcdefghijklmnopqrstuvwxyz1234567890\n\x1b\x08\t -=[]\\\1;'`,./";
static const char shifted[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\1\1\1\1\1_+{}|\1:\"~<>?";

void KEYType(const char *text) {
    typingAt = typingSize = 0;
    strncpy(typing,text,MOST_TYPED);
    typingSize = (int)strlen(typing);
}
int KEYTypingLeft(void) { return typingSize - typingAt; }

static void _TypeCharacter(char c) {
    if (c == '\r') c = '\n';
    if (c == 0x7F) c = 8;
    const char *p = strchr(plain,c),*s = strchr(shifted,c);
    uint8_t with = 0;
    if (c == 1 || (p == NULL && s == NULL)) {                                       // Ctrl and a letter
        if (c < 1 || c > 26) return;
        p = strchr(plain,c - 1 + 'a');with = LK_CTRL;
    } else if (p == NULL) { p = plain + (s - shifted);with = LK_SHIFT; }
    if (with != 0) _Hold(with,true);
    const uint16_t entry = _Entry(KEY_A + (p - plain));
    _Down(entry);_Hold(entry & 0177,false);
    if (with != 0) _Hold(with,false);
}

// *******************************************************************************************
//
//                                          The mouse
//
// *******************************************************************************************

static int _Pointer(int a) { return (int)((ucpu.a[a] & 0xFFFFFF) ^ 0x800000) - 0x800000; } // A fixnum. Its low 24 bits are plenty

bool KEYGetPointer(int *x,int *y) {
    *x = _Pointer(A_MOUSE_X);*y = _Pointer(A_MOUSE_Y);
    return ucpu.a[A_VERSION] != 0 && !ucpu.isPromOn && _Pointer(A_CURSOR_STATE) != 0 &&
           *x >= -TV_WIDTH && *x < TV_WIDTH * 2 && *y >= -TV_HEIGHT && *y < TV_HEIGHT * 2;
}

void KEYMoveMouse(int dx,int dy) { isPlacing = false;IOBMoveMouse(dx,dy); }
void KEYSetButtons(int b) { IOBSetButtons(b); }

void KEYPlaceMouse(int x,int y) {
    placeX = (x < 0) ? 0 : (x >= TV_WIDTH) ? TV_WIDTH - 1 : x;
    placeY = (y < 0) ? 0 : (y >= TV_HEIGHT) ? TV_HEIGHT - 1 : y;
    isPlacing = true;placeLeft = CLOSE_FRAMES;
}

static int _Towards(int from,int to) {                                              // Lisp may make it up to about twice as far
    const int d = to - from;
    return (abs(d) <= 1) ? d : d / 2;
}

static void _Place(void) {
    int x,y;
    if (!isPlacing) return;
    if (!KEYGetPointer(&x,&y)) return;
    if ((abs(x - placeX) <= 1 && abs(y - placeY) <= 1) || --placeLeft < 0) { isPlacing = false;return; } // (The microcode doesn't show a move of 1.)
    IOBMoveMouse(_Towards(x,placeX),_Towards(y,placeY));
}

void KEYUpdate(void) {
    _Place();
    if (repeating != 0 && --repeatIn <= 0) {
        repeatIn = REPEAT_EACH;
        if (IOBKeysWaiting() == 0) _Down(_Entry(repeating));
    }
    if (typingAt < typingSize && IOBKeysWanted() && --typeIn <= 0 && IOBKeysWaiting() <= MOST_AT_ONCE) { typeIn = TYPE_EACH;_TypeCharacter(typing[typingAt++]); }
}
