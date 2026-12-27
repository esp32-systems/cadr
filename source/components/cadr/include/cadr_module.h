// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_module.h
//      Purpose :   The CADR : its memory and bus round the processor, and all else that is in it, interface.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "ucpu_module.h"

//
//      The physical bus : 22 bit addresses, of 32 bit words. See documents/development/memory.md.
//
#define MCH_ADDRESS_MASK    (0x3FFFFF)
#define MCH_XBUS_IO         (017000000)                                             // Above here : the Xbus's devices
#define MCH_TV              (017000000)                                             // The display's memory
#define MCH_TV_END          (017100000)
#define MCH_TV_REGISTERS    (017377760)                                             // and its 8 registers
#define MCH_DISK            (017377774)                                             // The disk controller's 4 registers
#define MCH_UNIBUS          (017400000)                                             // The Unibus, a word for each 2 bytes
#define MCH_UNIBUS_WORD(a)  (MCH_UNIBUS + ((a) >> 1))                               // From a Unibus (byte) address

#define MCH_MEMORY_UNIT     (16384)                                                 // Memory is a multiple of this
#define MCH_MOST_MEMORY     (MCH_XBUS_IO)                                           // Words
#define MCH_USUAL_MEMORY    (2048 * 1024)

//
//      Time. A real one does about 5 million microinstructions a second (180ns each, and longer for some), and
//      its display is drawn 60 times a second. A frame here is what it does in a 60th. It is run in slices, and
//      interrupts and clocks are looked at between them.
//
#define MCH_CLOCK           (5000000)
#define MCH_FRAME_RATE      (60)
#define MCH_FRAME_CYCLES    (MCH_CLOCK / MCH_FRAME_RATE)
#define MCH_FRAME_US        (1000000 / MCH_FRAME_RATE)
#define MCH_SLICES          (64)                                                    // In a frame
#define MCH_MAX_SPEED       (16)

typedef struct {
    uint64_t cycles;                                                                // Microinstructions
    uint64_t busy;                                                                  // Microseconds running them
    uint32_t frames;
    uint32_t drawn;                                                                 // Of them
    int outOfStep;                                                                  // With the display, in microseconds. -1 : it isn't trying to be
} MCHSTATISTICS;

//
//      cadr_machine.c
//
bool MCHInitialise(uint32_t words);                                                 // false if there isn't so much memory
void MCHReset(bool isCold);                                                         // From the PROM. Cold : the memory is cleared too
void MCHRun(int count);                                                             // So many microinstructions, about. Time goes on
void MCHRunFrame(void);                                                             // To the end of this frame
uint32_t *MCHGetMemory(void);
uint32_t MCHGetMemorySize(void);                                                    // Words
uint32_t *MCHGetPage(uint32_t address);                                             // The 256 words that it is in, or NULL
uint32_t MCHRead(uint32_t address);                                                 // As the processor sees it
void MCHWrite(uint32_t address,uint32_t data);
uint32_t MCHPeek(uint32_t address);                                                 // Without changing anything : 0 for a device
bool MCHPeekVirtual(uint32_t address,uint32_t *data);                               // The same, by the map. false : it isn't in it
uint32_t MCHGetLastDevice(void);                                                    // The last address used that nothing is at, or 0
int64_t MCHGetTime(void);                                                           // Microseconds since it started, of its own time
void MCHSetTurbo(int on);
int MCHGetTurbo(void);
void MCHAdjustTurbo(int taken,int allowed);                                         // Microseconds : after each frame
uint32_t MCHGetCyclesInFrame(void);                                                 // Done since it began
int MCHGetFrameCycles(void);                                                        // Microinstructions in one, with turbo
//
//      cadr_run.c
//
bool MCHUpdate(void);                                                               // Run a frame, if it is time for one
void MCHSetSpeed(int times);                                                        // 0 is flat out
int MCHGetSpeed(void);
void MCHPause(bool on);
bool MCHIsPaused(void);
void MCHRunFrames(uint32_t frames);                                                 // Then pause
uint32_t MCHFramesLeft(void);
void MCHDrawNextFrame(void);
MCHSTATISTICS *MCHGetStatistics(void);
//
//      cadr_disk.c : the disk, which is a file on the storage
//
bool DSKInitialise(void);
bool DSKInsert(const char *name);                                                   // "" for none. false : it can't be used
bool DSKFind(char *name,int size);                                                  // The first there is, if there is one
const char *DSKWhere(void);                                                         // The name of the one that is in, or ""
bool DSKMove(uint32_t block,uint32_t *page,bool isWrite);                           // For the controller
void DSKUpdate(void);                                                               // Each frame
void DSKWork(void);                                                                 // The other core's
bool DSKIsBusy(void);                                                               // Something is still to be written
bool DSKHasFailed(void);                                                            // to a file that couldn't be
bool DSKFlush(void);                                                                // Write it all, now
//
//      cadr_date.c : the date and time, for Lisp
//
bool DATSet(const char *text);                                                      // now, none, or 1986-12-27T14:00 when it starts. false : it isn't one
int64_t DATGet(void);                                                               // Seconds since 1900 began, by local clocks. -1 : it isn't known
//
//      cadr_video.c : the picture, on the display
//
enum { COLOURS_REAL,COLOURS_PAPER,COLOURS_AMBER,COLOURS_GREEN,COLOURS };

bool VIDInitialise(void);
bool VIDHasWorker(void);                                                            // The other core draws, and writes the disk
void VIDWake(void);
void VIDFrame(void);                                                                // Draw what has changed
bool VIDReady(void);                                                                // The last has been drawn
void VIDFlush(void);                                                                // Wait until it has
void VIDRedraw(void);                                                               // All of it, next time
int VIDGetColours(void);
void VIDSetColours(int which);
void VIDToMachine(int *x,int *y);                                                   // From the display's place to the CADR's screen
bool VIDPixel(int x,int y);                                                         // Is it a 1 ?
//
//      cadr_keyboard.c : the keyboard and mouse
//
void KEYReset(void);
void KEYUSBKey(uint8_t code,bool isDown);                                           // A key of a USB keyboard's
void KEYType(const char *text);                                                     // Type this by itself
int KEYTypingLeft(void);
void KEYUpdate(void);                                                               // Each frame
void KEYMoveMouse(int dx,int dy);                                                   // By so much, as if by hand
void KEYPlaceMouse(int x,int y);                                                    // Put the pointer there, by moving the mouse until it is
bool KEYGetPointer(int *x,int *y);                                                  // Where Lisp has it. false : this microcode isn't known
void KEYSetButtons(int buttons);                                                    // IOB_LEFT and so on
