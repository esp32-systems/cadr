// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      reference.h
//      Purpose :   The plain core's state, and its bus. See reference.c.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include <stdint.h>
#include <stdbool.h>

#ifndef UC_IMEM_SIZE
#define UC_IMEM_SIZE    (16384)                                                     // Control memory
#define UC_PROM_SIZE    (512)                                                       // The boot PROM (over the low addresses)
#define UC_AMEM_SIZE    (1024)
#define UC_MMEM_SIZE    (32)
#define UC_PDL_SIZE     (1024)
#define UC_SPC_SIZE     (32)
#define UC_DMEM_SIZE    (2048)
#define UC_L1MAP_SIZE   (2048)
#define UC_L2MAP_SIZE   (1024)

#endif

typedef struct {
    uint64_t *imem;                                                                 // Control memory, 48-bit instructions
    uint64_t prom[UC_PROM_SIZE];                                                    // The PROM
    uint32_t amem[UC_AMEM_SIZE];                                                    // A memory
    uint32_t mmem[UC_MMEM_SIZE];                                                    // M memory (a copy of A 0-37)
    uint32_t pdl[UC_PDL_SIZE];                                                      // PDL buffer
    uint32_t spc[UC_SPC_SIZE];                                                      // SPC stack (19 bits)
    uint32_t dmem[UC_DMEM_SIZE];                                                    // Dispatch memory (17 bits and parity)
    uint8_t  l1map[UC_L1MAP_SIZE];                                                  // Level 1 map (5 bits)
    uint32_t l2map[UC_L2MAP_SIZE];                                                  // Level 2 map (24 bits)

    uint64_t ir;                                                                    // The instruction to execute next
    uint32_t irAddress;                                                             // Its address
    uint32_t pc;                                                                    // The address of the next fetch
    bool     irNop;                                                                 // The instruction in ir is not executed
    uint64_t oa;                                                                    // OR'ed into the next instruction (OA register)

    uint32_t q,vma,md,lc;                                                           // Registers
    uint32_t pdlPointer,pdlIndex,spcPointer;
    uint32_t dispatchConstant;
    uint32_t interruptControl;                                                      // Bits 29-26 (in place)
    bool     isLate;                                                                // The stream goes on after the next instruction
    bool     needFetch;                                                             // The LC was written since the last fetch
    bool     pageFault;                                                             // The last memory cycle faulted
    uint32_t faultBits;                                                             // Bits 31 (write) and 30 (access) of MAP[MD]
    uint32_t opc[8];int opcNext;                                                    // The last 8 PCs
    bool     promEnabled;                                                           // The PROM is over the low addresses
    bool     halted;                                                                // HALT-CONS, or stopped
    uint64_t cycles;                                                                // Microinstructions executed
    int      traceCount;                                                            // Trace this many more
} REFERENCE;

extern REFERENCE ref;

bool REFInitialise(void);
void REFReset(void);
void REFStep(void);
void REFAdvance(void);                                                               // If the stream is to go on, now
bool REFLoadMCR(const uint8_t *data,uint32_t size,bool toProm);

uint32_t RBUSRead(uint32_t address);                                                // The test has these
void RBUSWrite(uint32_t address,uint32_t data);
bool RBUSInterruptPending(void);
