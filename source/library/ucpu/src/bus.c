// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      bus.c
//      Purpose :   The physical bus : main memory (Xbus memory), and for now the only device
//                  the PROM needs before the disk, the Spy mode register. Stage 5 and 6 add
//                  the rest (documents/memory.md, devices.md).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdlib.h>
#include "common_module.h"
#include "ucpu_module.h"

static uint32_t *memory = NULL;                                                     // Main memory (PSRAM on the board)
static uint32_t memorySize = 0;                                                     // In words
static bool ioLogged = false;
static uint32_t lastIO = 0;                                                         // The last I/O address (0 : none)

#define UNIBUS(byteAddress)     (BUS_UNIBUS + ((byteAddress) >> 1))                  // Word address of a Unibus byte address
#define SPY_MODE                UNIBUS(0766012)

/**
 * @brief      Allocate main memory.
 *
 * @param[in]  memoryWords  The size (words) : up to the Xbus I/O space
 *
 * @return     false if there was not that much memory.
 */
bool BUSInitialise(uint32_t memoryWords) {
    if (memoryWords > BUS_XBUS_IO) memoryWords = BUS_XBUS_IO;
    free(memory);
    memory = calloc(memoryWords,sizeof(uint32_t));
    memorySize = (memory != NULL) ? memoryWords : 0;
    ioLogged = false;
    return memory != NULL;
}

uint32_t BUSMemorySize(void) {
    return memorySize;
}

uint32_t *BUSMemory(void) {
    return memory;
}

/**
 * @brief      Read a word. Memory that does not exist reads 0 (the cold boot sizes memory
 *             by writing and reading back).
 */
uint32_t KEEPINRAM(BUSRead)(uint32_t address) {
    address &= 0x3FFFFF;
    if (address < memorySize) return memory[address];
    if (address >= BUS_XBUS_IO) lastIO = address;
    if (address >= BUS_XBUS_IO && !ioLogged) {
        ioLogged = true;
        COMPrint("I/O read %08o (stage 5-6)",address);
    }
    return 0;
}

/**
 * @brief      Write a word.
 */
void KEEPINRAM(BUSWrite)(uint32_t address,uint32_t data) {
    address &= 0x3FFFFF;
    if (address < memorySize) { memory[address] = data;return; }
    if (address == SPY_MODE) {                                                      // Spy mode register (devices.md)
        cadr.promEnabled = (data & 0x20) == 0;
        return;
    }
    if (address >= BUS_XBUS_IO) lastIO = address;
    if (address >= BUS_XBUS_IO && !ioLogged) {
        ioLogged = true;
        COMPrint("I/O write %08o %011o (stage 5-6)",address,data);
    }
}

/**
 * @brief      The processor's interrupt line : no devices yet.
 */
bool KEEPINRAM(BUSInterruptPending)(void) {
    return false;
}

uint32_t BUSLastIO(void) {
    return lastIO;
}
