// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      iob_module.h
//      Purpose :   The CADR's I/O board : keyboard, mouse and clocks, interface.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define IOB_LEFT        (1)                                                         // The mouse's buttons
#define IOB_MIDDLE      (2)
#define IOB_RIGHT       (4)

typedef struct {
    int64_t (*now)(void);                                                           // Microseconds. It only goes up
    void (*speaker)(void);                                                          // The keyboard's speaker is moved, in or out
} IOBHOST;

void IOBInitialise(const IOBHOST *host);
void IOBReset(void);
uint32_t IOBRead(uint32_t offset);                                                  // From Unibus 764100, in bytes : 0 to 026
void IOBWrite(uint32_t offset,uint32_t data);
void IOBRetrace(void);                                                              // 60 times a second, for the slow clock
int IOBInterrupt(int64_t now);                                                      // The vector of what wants one, or 0
bool IOBKey(uint32_t code);                                                         // 24 bits from the keyboard. false : it is full
bool IOBKeysWanted(void);                                                           // Software takes them, by interrupts
int IOBKeysWaiting(void);                                                           // Not read yet
void IOBMoveMouse(int dx,int dy);                                                   // Right and down
void IOBSetButtons(int buttons);
