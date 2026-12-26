// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_machine.c
//      Purpose :   The CADR : its memory and bus, with the processor compiled in.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Main memory is by far the most used, so it is tested for first and is done inside the processor. The
//      devices are in functions. There are none yet, but the mode register, that takes the PROM away : any
//      other reads as 0, and the first is logged.
//

#include <stdlib.h>
#include "common_module.h"
#include "cadr_module.h"
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

static uint32_t *memory = NULL;                                                     // PSRAM, on the board
static uint32_t memorySize = 0;                                                     // In words
static uint32_t lastDevice = 0;

static __attribute__((noinline)) uint32_t _ReadDevice(uint32_t address) {
    if (address < MCH_XBUS_IO) return 0;                                            // No memory. (The microcode looks for the end.)
    if (lastDevice == 0) LOG("There is no device at %o yet",(unsigned)address);
    lastDevice = address;
    return 0;
}

static __attribute__((noinline)) void _WriteDevice(uint32_t address,uint32_t data) {
    if (address < MCH_XBUS_IO) return;
    if (address == MCH_MODE) { ucpu.isPromWanted = (data & 0x20) == 0;return; }
    if (lastDevice == 0) LOG("There is no device at %o yet",(unsigned)address);
    lastDevice = address;
}

static inline __attribute__((always_inline)) uint32_t _Read(uint32_t address) {
    return (address < memorySize) ? memory[address] : _ReadDevice(address);
}

static inline __attribute__((always_inline)) void _Write(uint32_t address,uint32_t data) {
    if (address < memorySize) memory[address] = data; else _WriteDevice(address,data);
}

#define UC_RUN          _RunProcessor
#define UC_START        _StartProcessor
#define UC_READ(a)      _Read(a)
#define UC_WRITE(a,d)   _Write(a,d)
#define UC_INTERRUPT()  (false)                                                     // Nothing interrupts yet
#include "ucpu_execute.h"

bool MCHInitialise(uint32_t words) {
    words -= words % MCH_MEMORY_UNIT;
    if (words > MCH_MOST_MEMORY) words = MCH_MOST_MEMORY;
    free(memory);
    #ifndef RUNTIME
    memory = heap_caps_aligned_calloc(64,words,sizeof(uint32_t),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #else
    memory = calloc(words,sizeof(uint32_t));
    #endif
    memorySize = (memory == NULL) ? 0 : words;
    return memorySize != 0 && _StartProcessor();
}

void MCHReset(void) {
    lastDevice = 0;
    UCPUReset();
}

void MCHRun(int count) { UCPURun(count); }
uint32_t *MCHGetMemory(void) { return memory; }
uint32_t MCHGetMemorySize(void) { return memorySize; }
uint32_t MCHRead(uint32_t address) { return _Read(address & MCH_ADDRESS_MASK); }
void MCHWrite(uint32_t address,uint32_t data) { _Write(address & MCH_ADDRESS_MASK,data); }
uint32_t MCHGetLastDevice(void) { return lastDevice; }
