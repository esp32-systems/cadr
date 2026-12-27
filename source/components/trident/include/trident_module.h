// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      trident_module.h
//      Purpose :   The CADR's disk controller, for Trident disks, interface.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define TRI_PAGE        (256)                                                       // Words in a block, and in a page
#define TRI_REGISTERS   (4)

//
//      How the controller gets at everything else.
//
typedef struct {
    bool (*move)(uint32_t block,uint32_t *page,bool isWrite);                       // Read or write a block of the disk. false : it can't
    uint32_t *(*page)(uint32_t address);                                            // Where a page of the machine's memory is, or NULL
} TRIHOST;

typedef struct {                                                                    // The size of the disk that is in
    uint32_t cylinders,heads,blocks;                                                // (Blocks in a track.) cylinders is 0 if there is none
} TRISIZE;

void TRIInitialise(const TRIHOST *host);
void TRIReset(void);
void TRISetSize(const TRISIZE *size);
uint32_t TRIRead(int reg);                                                          // 0-3
void TRIWrite(int reg,uint32_t data);
bool TRIInterrupt(void);                                                            // Does it want one ?
bool TRIUsed(void);                                                                 // Was it, since this was last asked ?
uint32_t TRICount(void);                                                            // Blocks moved so far
