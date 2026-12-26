// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_module.h
//      Purpose :   The CADR : its memory and bus round the processor, interface.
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
#define MCH_UNIBUS          (017400000)                                             // and the Unibus, a word for each 2 bytes
#define MCH_DISK            (017377774)                                             // The disk controller's 4 registers
#define MCH_UNIBUS_WORD(a)  (MCH_UNIBUS + ((a) >> 1))                               // From a Unibus (byte) address
#define MCH_MODE            MCH_UNIBUS_WORD(0766012)                                // The mode register : bit 5, no PROM

#define MCH_MEMORY_UNIT     (16384)                                                 // Memory is a multiple of this
#define MCH_MOST_MEMORY     (MCH_XBUS_IO)                                           // Words

//
//      Time. A real one does about 5 million microinstructions a second (180ns each, and longer for some), and
//      its display is drawn 60 times a second. A frame here is what it does in a 60th.
//
#define MCH_CLOCK           (5000000)
#define MCH_FRAME_RATE      (60)
#define MCH_FRAME_CYCLES    (MCH_CLOCK / MCH_FRAME_RATE)
#define MCH_FRAME_US        (1000000 / MCH_FRAME_RATE)
#define MCH_MAX_SPEED       (16)

typedef struct {
    uint64_t cycles;                                                                // Microinstructions
    uint64_t busy;                                                                  // Microseconds running them
    uint32_t frames;
} MCHSTATISTICS;

//
//      cadr_machine.c
//
bool MCHInitialise(uint32_t words);                                                 // false if there isn't so much memory
void MCHReset(void);
void MCHRun(int count);                                                             // So many microinstructions, about
uint32_t *MCHGetMemory(void);
uint32_t MCHGetMemorySize(void);                                                    // Words
uint32_t MCHRead(uint32_t address);                                                 // As the processor sees it
void MCHWrite(uint32_t address,uint32_t data);
uint32_t MCHGetLastDevice(void);                                                    // The device address used last, or 0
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
const MCHSTATISTICS *MCHGetStatistics(void);
