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
//      devices are in functions. Any that isn't there reads as 0, and the first few are logged.
//
//      The bus interface joins the Xbus (memory, display, disk) and the Unibus (keyboard, mouse, clocks). It also
//      has the interrupts. The Xbus's is only a wire, that any device can pull. For the Unibus's it takes one
//      device's vector, holds it, and stops taking more until the microcode says that it has finished with it.
//
//      A frame starts with the display's retrace. It is run in MCH_SLICES pieces, and between them the devices are
//      asked if they want an interrupt. Turbo puts more microinstructions in each frame, and the machine's own time
//      goes no faster.
//

#include <stdlib.h>
#include <string.h>
#include "common_module.h"
#include "sound_module.h"
#include "cadr_module.h"
#include "trident_module.h"
#include "tv_module.h"
#include "iob_module.h"
#ifdef CPU_DEBUGGER
#include "cpu_debugger.h"
#endif
#ifndef RUNTIME
#include "esp_heap_caps.h"
#endif

#define IOB_FIRST       (0764100)                                                   // Unibus addresses : the I/O board
#define IOB_LAST        (0764126)
#define CHAOS_FIRST     (0764140)
#define CHAOS_LAST      (0764156)
#define SPY_MODE        (0766012)                                                   // The mode register : bit 5, no PROM
#define INTERRUPTS      (0766040)                                                   // The bus interface
#define VECTOR          (0766042)
#define BUS_ERRORS      (0766044)
#define UNIBUS_MAP      (0766140)
#define UNIBUS_MAP_END  (0766200)

#define STOPPED         (1u << 0)                                                   // In INTERRUPTS : none are taken
#define IS_LOCAL        (1u << 1)                                                   // There is no PDP-11
#define IS_ENABLED      (1u << 10)
#define ONLY_ONE        (1u << 11)                                                  // Stop when one has been taken
#define XBUS_WANTS      (1u << 14)
#define HAS_VECTOR      (1u << 15)
#define VECTOR_BITS     (01774)
#define CAN_WRITE       (036001)
#define VECTOR_CAN      (HAS_VECTOR | VECTOR_BITS)

#define NO_XBUS         (1u << 0)                                                   // In BUS_ERRORS : nothing was there
#define NO_UNIBUS       (1u << 3)

#define CHAOS_IDLE      (0200)                                                      // Its transmitter has finished
#define CHAOS_ADDRESS   (03050)                                                     // Its switches. MIT-LISPM-1, in System 100's table of hosts
#define REPORTS         (8)                                                         // Unknown addresses that are logged
#define SPEAKER_QUIET   (100000)                                                    // Microseconds : after this it is a new sound
#define SPEAKER_EACH    (15000)                                                     // How often its pitch is told to the sound
#define LEAST_TURBO     (MCH_FRAME_CYCLES)
#define MOST_TURBO      (MCH_FRAME_CYCLES * 200)

static uint32_t *memory = NULL;                                                     // PSRAM, on the board
static uint32_t memorySize = 0;                                                     // In words
static uint32_t lastDevice = 0,unibusMap[16],busErrors = 0,interrupts = 0;
static int reports = 0;
static bool hasInterrupt = false;                                                   // The wire to the processor
static uint64_t cyclesAtFrame = 0;                                                  // The processor's, when this frame began
static int64_t frameStart = 0,clockLast = 0;                                        // Microseconds
static int64_t frames = 0;
static int frameCycles = MCH_FRAME_CYCLES,cyclesLeft = 0,slice = MCH_SLICES;
static bool isTurbo = false;

// *******************************************************************************************
//
//                                      Time and interrupts
//
// *******************************************************************************************

static int64_t _SliceTime(int n) { return frameStart + (int64_t)MCH_FRAME_US * n / MCH_SLICES; }
int64_t MCHGetTime(void) { return _SliceTime(slice); }

/**
 * @brief      For the microsecond clock. It is only known which slice it is, so each time that it is read in one it goes
 *             on a little, as something may be waiting for it to.
 */
static int64_t _Now(void) {
    const int64_t from = _SliceTime(slice),most = _SliceTime(slice + 1) - 1;
    clockLast = (clockLast < from) ? from : clockLast + 2;
    if (clockLast > most) clockLast = most;
    return clockLast;
}

/**
 * @brief      The speaker is only a wire that software moves. How often it does is the pitch.
 */
static void _Speaker(void) {
    static int64_t last = 0,told = 0;
    static int moves = 0;
    const int64_t now = _Now();
    if (now < last || now - last > SPEAKER_QUIET) { told = now;moves = 0; }
    last = now;moves++;
    if (now - told < SPEAKER_EACH) return;
    const int pitch = (int)(moves * 500000ll / (now - told));
    if (pitch >= 20 && pitch < 10000) SNDBeep(pitch,40);
    told = now;moves = 0;
}

/**
 * @brief      Work out whether the processor is interrupted. Called whenever something that matters may have changed.
 */
static void _Interrupts(void) {
    const int vector = IOBInterrupt(MCHGetTime());
    if (vector != 0 && (interrupts & (IS_ENABLED | STOPPED | HAS_VECTOR)) == IS_ENABLED) {
        interrupts = (interrupts & ~VECTOR_BITS) | HAS_VECTOR | (vector & VECTOR_BITS);
        if (interrupts & ONLY_ONE) interrupts |= STOPPED;
    }
    interrupts &= ~XBUS_WANTS;
    if (TVInterrupt() || TRIInterrupt()) interrupts |= XBUS_WANTS;
    hasInterrupt = (interrupts & (XBUS_WANTS | HAS_VECTOR)) != 0;
}

// *******************************************************************************************
//
//                                          The bus
//
// *******************************************************************************************

static uint32_t _Nothing(uint32_t address,bool isUnibus) {
    busErrors |= isUnibus ? NO_UNIBUS : NO_XBUS;
    if (reports < REPORTS && address != lastDevice) { reports++;LOG("There is nothing at %o",(unsigned)address); }
    lastDevice = address;
    return 0;
}

static uint32_t _ReadUnibus(uint32_t a) {
    if (a >= IOB_FIRST && a <= IOB_LAST) {
        const uint32_t d = IOBRead(a - IOB_FIRST);
        _Interrupts();
        return d;
    }
    if (a >= CHAOS_FIRST && a <= CHAOS_LAST) return (a == CHAOS_FIRST) ? CHAOS_IDLE : (a == CHAOS_FIRST + 2) ? CHAOS_ADDRESS : 0;
    if (a >= UNIBUS_MAP && a < UNIBUS_MAP_END) return unibusMap[(a - UNIBUS_MAP) / 2];
    switch (a) {
        case INTERRUPTS: return interrupts | IS_LOCAL;
        case BUS_ERRORS: return busErrors;
        case SPY_MODE:   return 0;
    }
    return _Nothing(a,true);
}

static void _WriteUnibus(uint32_t a,uint32_t data) {
    data &= 0xFFFF;
    if (a >= IOB_FIRST && a <= IOB_LAST) IOBWrite(a - IOB_FIRST,data);
    else if (a >= CHAOS_FIRST && a <= CHAOS_LAST) return;
    else if (a >= UNIBUS_MAP && a < UNIBUS_MAP_END) unibusMap[(a - UNIBUS_MAP) / 2] = data;
    else switch (a) {
        case INTERRUPTS: interrupts = (interrupts & ~CAN_WRITE) | (data & CAN_WRITE);break;
        case VECTOR:     interrupts = (interrupts & ~VECTOR_CAN) | (data & VECTOR_CAN);break;
        case BUS_ERRORS: busErrors = 0;break;
        case SPY_MODE:   ucpu.isPromWanted = (data & 0x20) == 0;break;
        default:         _Nothing(a,true);break;
    }
    _Interrupts();
}

static __attribute__((noinline)) uint32_t _ReadDevice(uint32_t address) {
    if (address < MCH_XBUS_IO) { busErrors |= NO_XBUS;return 0; }                   // No memory. (The microcode looks for the end.)
    if (address < MCH_TV_END) return TVRead(address - MCH_TV);
    if (address >= MCH_UNIBUS) return _ReadUnibus((address - MCH_UNIBUS) * 2);
    if (address >= MCH_DISK) return TRIRead(address - MCH_DISK);
    if (address >= MCH_TV_REGISTERS && address < MCH_TV_REGISTERS + TV_REGISTERS) return TVReadRegister(address - MCH_TV_REGISTERS);
    return _Nothing(address,false);
}

static __attribute__((noinline)) void _WriteDevice(uint32_t address,uint32_t data) {
    if (address < MCH_XBUS_IO) { busErrors |= NO_XBUS;return; }
    if (address < MCH_TV_END) { TVWrite(address - MCH_TV,data);return; }
    if (address >= MCH_UNIBUS) { _WriteUnibus((address - MCH_UNIBUS) * 2,data);return; }
    if (address >= MCH_DISK) TRIWrite(address - MCH_DISK,data);
    else if (address >= MCH_TV_REGISTERS && address < MCH_TV_REGISTERS + TV_REGISTERS) TVWriteRegister(address - MCH_TV_REGISTERS,data);
    else { _Nothing(address,false);return; }
    _Interrupts();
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
#define UC_INTERRUPT()  (hasInterrupt)
#include "ucpu_execute.h"

// *******************************************************************************************
//
//                                      Starting it, and a frame
//
// *******************************************************************************************

/**
 * @brief      Get the memory. The processor's comes first, as it needs a large piece of the internal RAM.
 */
bool MCHInitialise(uint32_t words) {
    static const IOBHOST ioHost = { .now = _Now,.speaker = _Speaker };
    static const TRIHOST diskHost = { .move = DSKMove,.page = MCHGetPage };
    words -= words % MCH_MEMORY_UNIT;
    if (words > MCH_MOST_MEMORY) words = MCH_MOST_MEMORY;
    if (ucpu.code == NULL && !_StartProcessor()) return false;
    free(memory);
    #ifndef RUNTIME
    memory = heap_caps_aligned_calloc(64,words,sizeof(uint32_t),MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    #else
    memory = calloc(words,sizeof(uint32_t));
    #endif
    memorySize = (memory == NULL) ? 0 : words;
    IOBInitialise(&ioHost);TRIInitialise(&diskHost);
    return memorySize != 0 && TVInitialise() && DSKInitialise();
}

void MCHReset(bool isCold) {
    lastDevice = busErrors = interrupts = 0;reports = 0;
    memset(unibusMap,0,sizeof(unibusMap));
    if (isCold) {                                                                   // Its time starts again too, so it is the same each time
        frames = frameStart = clockLast = 0;
        cyclesLeft = 0;slice = MCH_SLICES - 1;
        memset(memory,0,memorySize * sizeof(uint32_t));memset(tvMemory,0,TV_WORDS * sizeof(uint32_t));
    }
    TVReset();TRIReset();IOBReset();KEYReset();
    hasInterrupt = false;
    UCPUReset();
}

/**
 * @brief      The next slice, and the next frame if there are no more in this one.
 */
static void _NextSlice(void) {
    if (++slice >= MCH_SLICES) {
        slice = 0;
        cyclesAtFrame = ucpu.cycles;
        frames++;frameStart = frames * 1000000 / MCH_FRAME_RATE;
        TVRetrace();IOBRetrace();
    }
    cyclesLeft += frameCycles / MCH_SLICES;
    _Interrupts();
}

void MCHRun(int count) {
    while (count > 0 && !ucpu.isHalted) {
        if (cyclesLeft <= 0) _NextSlice();
        const int n = (count < cyclesLeft) ? count : cyclesLeft;
        UCPURun(n);
        count -= n;cyclesLeft -= n;
    }
}

void MCHRunFrame(void) {
    static bool wasHalted = false;
    do {
        if (cyclesLeft <= 0) _NextSlice();
        #ifdef CPU_DEBUGGER
        const int n = cyclesLeft;
        cyclesLeft = 0;
        cyclesLeft += DBGExecute(n);                                                // (It can stop in the middle)
        #else
        const int n = cyclesLeft;
        cyclesLeft = 0;
        if (!ucpu.isHalted) UCPURun(n);
        #endif
    } while (cyclesLeft > 0 || slice < MCH_SLICES - 1);
    if (ucpu.isHalted && !wasHalted) LOG("The microcode has stopped the processor, at %05o",(unsigned)ucpu.haltAddress);
    wasHalted = ucpu.isHalted;
}

/**
 * @brief      Turbo : after each frame, give the next more if this one had time left, or less.
 */
void MCHAdjustTurbo(int taken,int allowed) {
    if (!isTurbo) { frameCycles = MCH_FRAME_CYCLES;return; }
    if (taken < 1) taken = 1;
    int64_t next = (int64_t)frameCycles * allowed / taken;
    if (next > frameCycles * 5ll / 4) next = frameCycles * 5ll / 4;                 // A little at a time
    if (next < frameCycles / 2) next = frameCycles / 2;
    next = (frameCycles * 3ll + next) / 4;
    frameCycles = (next < LEAST_TURBO) ? LEAST_TURBO : (next > MOST_TURBO) ? MOST_TURBO : (int)next;
}
void MCHSetTurbo(int on) { isTurbo = on != 0;if (!isTurbo) frameCycles = MCH_FRAME_CYCLES; }
int MCHGetTurbo(void) { return isTurbo; }
uint32_t MCHGetCyclesInFrame(void) { return (uint32_t)(ucpu.cycles - cyclesAtFrame); }
int MCHGetFrameCycles(void) { return frameCycles; }

// *******************************************************************************************
//
//                                      For everything else
//
// *******************************************************************************************

uint32_t *MCHGetMemory(void) { return memory; }
uint32_t MCHGetMemorySize(void) { return memorySize; }
uint32_t MCHRead(uint32_t address) { return _Read(address & MCH_ADDRESS_MASK); }
void MCHWrite(uint32_t address,uint32_t data) { _Write(address & MCH_ADDRESS_MASK,data); }
uint32_t MCHGetLastDevice(void) { return lastDevice; }

uint32_t *MCHGetPage(uint32_t address) {
    address &= MCH_ADDRESS_MASK & ~0xFFu;
    if (address < memorySize) return memory + address;
    if (address < MCH_TV || address >= MCH_TV_END) return NULL;
    memset(tvChanged + (address - MCH_TV) / TV_CHUNK,1,256 / TV_CHUNK);             // (It is probably to be written)
    return tvMemory + (address - MCH_TV);
}

uint32_t MCHPeek(uint32_t address) {
    address &= MCH_ADDRESS_MASK;
    if (address < memorySize) return memory[address];
    return (address >= MCH_TV && address < MCH_TV_END) ? TVRead(address - MCH_TV) : 0;
}

bool MCHPeekVirtual(uint32_t address,uint32_t *data) {
    const uint32_t entry = _MapEntry(&ucpu,address & 0xFFFFFF);
    *data = 0;
    if ((entry & UC_MAP_ACCESS) == 0) return false;
    *data = MCHPeek(((entry & 0x3FFF) << 8) | (address & 0xFF));
    return true;
}
