// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tv_module.h
//      Purpose :   The CADR's display board, interface.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define TV_WORDS        (32768)                                                     // Its memory
#define TV_WIDTH        (768)                                                       // Pixels
#define TV_HEIGHT       (963)
#define TV_LINE         (TV_WIDTH / 32)                                             // Words
#define TV_REGISTERS    (8)
#define TV_CHUNK        (32)                                                        // Words. What has changed is known for each of these

bool TVInitialise(void);                                                            // false if there isn't the memory
void TVReset(void);
uint32_t TVReadRegister(int reg);
void TVWriteRegister(int reg,uint32_t data);
void TVRetrace(void);                                                               // Its picture has been drawn : 60 times a second
bool TVInterrupt(void);
bool TVIsBlackOnWhite(void);                                                        // Is a 1 black ?

extern uint32_t *tvMemory;                                                          // Bit 0 of a word is its leftmost pixel
extern uint8_t tvChanged[TV_WORDS / TV_CHUNK];                                      // Was it written ? Who draws it clears this

static inline uint32_t TVRead(uint32_t address) { return tvMemory[address % TV_WORDS]; }
static inline void TVWrite(uint32_t address,uint32_t data) {
    address %= TV_WORDS;
    tvMemory[address] = data;
    __atomic_store_n(&tvChanged[address / TV_CHUNK],1,__ATOMIC_RELEASE);
}
