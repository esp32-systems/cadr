// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu_module.h
//      Purpose :   The CADR's processor : its state, and what can be done with it.
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The processor runs 48 bit microinstructions. Each is decoded once, when it is written to control
//      memory, into a MICROOP : which pieces of code do it, and where its operands are. ucpu_decode.c does
//      that, and ucpu_execute.h runs them. The machine includes that, after macros that say how to use its
//      bus, so the bus is compiled into the processor.
//
//      documents/development/processor.md says what the processor does, and components/ucpu.md how this works.
//

#pragma once

#include <stdint.h>
#include <stdbool.h>

#define UC_IMEM_SIZE    (16384)                                                     // Control memory
#define UC_PROM_SIZE    (512)                                                       // The boot PROM, which is over
#define UC_PROM_OVER    (1024)                                                      // the first 1K, so there twice
#define UC_SLACK        (4)                                                         // Extra MICROOPs, to go round to 0
#define UC_AMEM_SIZE    (1024)
#define UC_MMEM_SIZE    (32)
#define UC_PDL_SIZE     (1024)
#define UC_SPC_SIZE     (32)
#define UC_DMEM_SIZE    (2048)
#define UC_L1MAP_SIZE   (2048)
#define UC_L2MAP_SIZE   (1024)

//
//      Bits of interruptControl (functional destination 2), where they are in it and in the LC source.
//
#define UC_IC_BREAK     (1u << 26)                                                  // Sequence break
#define UC_IC_ENABLE    (1u << 27)                                                  // Interrupts can be seen
#define UC_IC_RESET     (1u << 28)                                                  // Reset the bus
#define UC_IC_BYTE      (1u << 29)                                                  // The LC counts bytes, not halfwords
#define UC_IC_BITS      (0xFu << 26)

#define UC_MAP_ACCESS   (1u << 23)                                                  // In the level 2 map
#define UC_MAP_WRITE    (1u << 22)
#define UC_NO_ACCESS    (1u << 30)                                                  // In faultBits, and MAP[MD]
#define UC_NO_WRITE     (1u << 31)
#define UC_LC_MASK      (0x3FFFFFF)                                                 // 26 bits
#define UC_SPC_MACRO    (1u << 14)                                                  // Returning to it ends a macroinstruction

//
//      The functional sources (IR<30-26>) that are only a register : f[n] in the state is source n.
//
#define UCF_CONSTANT    (0)                                                         // The last DISPATCH's constant
#define UCF_PDLPOINTER  (2)
#define UCF_PDLINDEX    (3)
#define UCF_Q           (7)
#define UCF_VMA         (010)
#define UCF_MD          (012)

//
//      A decoded microinstruction. The handlers (go, then, last) are distances from a label in
//      ucpu_execute.h. The operands (a, m, d, d2) are distances in bytes from the start of the state, or for
//      a JUMP or DISPATCH what ucpu_decode.c says. 16 bytes, so an address is a shift away.
//
typedef struct {
    int16_t  go;                                                                    // Do this
    int16_t  then;                                                                  // After a POPJ
    int16_t  last;                                                                  // After getting an M source that needs work
    uint16_t a,m;                                                                   // Sources
    uint16_t d,d2;                                                                  // Destinations, or a target
    uint16_t x;                                                                     // Rotation (4-0), mask's shift (9-5), UCX_STREAM
} MICROOP;

#define UCX_STREAM      (0x8000)                                                    // It uses the VMA, MD, LC or map, or may return

//
//      The state. What is used most is first, where it is quickest to reach.
//
typedef struct {
    uint32_t f[32];                                                                 // Functional sources, above
    uint32_t spcPointer;
    uint32_t lc;                                                                    // Location counter : bytes
    uint32_t interruptControl;                                                      // UC_IC_...
    uint32_t faultBits;                                                             // Why the last memory cycle wasn't done, or 0
    uint32_t isLate;                                                                // The stream is to go on after the next one
    uint32_t wrongWord;                                                             // The LC was written since the last fetch
    MICROOP *code;                                                                  // Control memory, decoded, with the PROM over it
    MICROOP *ir;                                                                    // To be done next. It has been fetched
    MICROOP *pc;                                                                    // To be fetched next
    uint32_t garbage;                                                               // Where a second destination goes, if there isn't one
    uint32_t m[UC_MMEM_SIZE];                                                       // M memory
    uint32_t a[UC_AMEM_SIZE];                                                       // A memory. Writing M writes the first 32 too
    uint32_t spc[UC_SPC_SIZE];                                                      // Return stack, 19 bits
    uint32_t pdl[UC_PDL_SIZE];                                                      // The top of Lisp's stack
    uint32_t dmem[UC_DMEM_SIZE];                                                    // Dispatch memory : 17 bits, and parity
    uint32_t l2map[UC_L2MAP_SIZE];                                                  // 24 bits
    uint8_t  l1map[UC_L1MAP_SIZE];                                                  // 5 bits

    MICROOP changed;                                                                // The next instruction, if the OA register altered it
    MICROOP nothing;                                                                // One that is skipped
    uint64_t changedWord;                                                           // What changed was made from
    uint32_t changedAddress;                                                        // and where that is
    uint64_t *words;                                                                // Control memory as it was written, 48 bits
    uint64_t prom[UC_PROM_SIZE];
    bool     isPromOn;                                                              // The PROM is over the first 1K
    bool     isPromWanted;                                                          // The bus sets this : it changes after the write
    bool     isHalted;                                                              // By HALT-CONS
    uint32_t haltAddress;                                                           // Where
    uint64_t cycles;                                                                // Microinstructions since the start
    uint64_t slow;                                                                  // How many of them had no quick way
} UCPU;

extern UCPU ucpu;

typedef void (*UCRUNNER)(int count);

bool UCPUInitialise(UCRUNNER run,const int16_t *handlers);                          // false if there isn't the memory
void UCPUReset(void);                                                               // The PROM is on, and it starts at 0
void UCPUStart(uint32_t address);                                                   // Go on from here
void UCPURun(int count);                                                            // About this many (one more if the last skips)
void UCPUShowProm(bool isOn);                                                       // Put the PROM over the first 1K, or take it away
void UCPUWriteCode(uint32_t address,uint64_t word);                                 // Write control memory
uint64_t UCPUGetWord(const MICROOP *op);                                            // The 48 bits that it came from
uint32_t UCPUAddress(const MICROOP *op);                                            // and their address
void UCPUDecode(MICROOP *op,uint64_t word);
MICROOP *UCPUChangeNext(const MICROOP *next,uint32_t address,uint64_t bits);         // The OA register : one with bits ORed in
bool UCPULoadMCR(const uint8_t *data,uint32_t size,bool toProm);                    // An MCR file. false if it isn't one
char *UCPUDisassemble(uint64_t ir,char *buffer);                                    // One, in lower case
