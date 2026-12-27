// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      tv.c
//      Purpose :   The CADR's display board : its memory, and the interrupt at the end of each picture.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The other registers are the program that makes the video's timing. Lisp writes it, and nothing here needs
//      it, so it is only kept.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "tv_module.h"

#define BLACK_ON_WHITE  (1u << 2)
#define RETRACED        (1u << 4)

uint32_t *tvMemory = NULL;
uint8_t tvChanged[TV_WORDS / TV_CHUNK];
static uint32_t registers[TV_REGISTERS];

bool TVInitialise(void) {
    if (tvMemory == NULL) tvMemory = malloc(TV_WORDS * sizeof(uint32_t));
    if (tvMemory != NULL) memset(tvMemory,0,TV_WORDS * sizeof(uint32_t));
    return tvMemory != NULL;
}

void TVReset(void) {
    memset(registers,0,sizeof(registers));
    memset(tvChanged,1,sizeof(tvChanged));
}

uint32_t TVReadRegister(int reg) { return registers[reg]; }

void TVWriteRegister(int reg,uint32_t data) {
    if (reg == 0 && ((data ^ registers[0]) & BLACK_ON_WHITE) != 0) memset(tvChanged,1,sizeof(tvChanged));
    registers[reg] = data;
}

void TVRetrace(void) { registers[0] |= RETRACED; }
bool TVInterrupt(void) { return (registers[0] & RETRACED) != 0; }
bool TVIsBlackOnWhite(void) { return (registers[0] & BLACK_ON_WHITE) != 0; }
