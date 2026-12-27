// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos_module.h
//      Purpose :   The Chaosnet : the CADR's interface, and the one other machine that is on it.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define CHA_LISP        (03050)                                                     // The CADR's address : MIT-LISPM-1, in System 100's table of hosts
#define CHA_SERVER      (03060)                                                     // The other machine's : MIT-OZ, or OZ
#define CHA_ROOT        "/cadr/files"                                               // Its files, on the storage

typedef struct {
    int64_t (*date)(void);                                                          // Seconds since 1900 began, as local clocks say. -1 : it isn't known
} CHAHOST;

void CHAInitialise(const CHAHOST *host);
void CHAReset(void);                                                                // Its files are closed too
uint32_t CHARead(uint32_t offset);                                                  // From Unibus 764140, in bytes : 0 to 016
void CHAWrite(uint32_t offset,uint32_t data);
int CHAInterrupt(void);                                                             // Its vector if it wants one, or 0
int CHAFilesOpen(void);
