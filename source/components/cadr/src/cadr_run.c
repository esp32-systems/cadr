// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_run.c
//      Purpose :   The CADR : running it at the right speed, a frame at a time.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include "common_module.h"
#include "cadr_module.h"

#define LATE_FRAMES     (10)                                                        // Later than this, and it gives up catching up

static int wanted = 1;
static bool isPaused = false;
static uint32_t framesLeft = 0;                                                     // Paused, but run these first
static uint64_t due = 0;                                                            // When the next frame is
static MCHSTATISTICS statistics;

void MCHSetSpeed(int times) {
    wanted = (times < 0) ? 0 : (times > MCH_MAX_SPEED) ? MCH_MAX_SPEED : times;
    due = COMClockMicroseconds();
}
int MCHGetSpeed(void) { return wanted; }

void MCHPause(bool on) { isPaused = on;framesLeft = 0;due = COMClockMicroseconds(); }
bool MCHIsPaused(void) { return isPaused; }
void MCHRunFrames(uint32_t frames) { MCHPause(true);framesLeft = frames; }
uint32_t MCHFramesLeft(void) { return framesLeft; }

const MCHSTATISTICS *MCHGetStatistics(void) {
    statistics.cycles = ucpu.cycles;
    return &statistics;
}

/**
 * @brief      Run a frame if it is time for one. Call it all the time.
 *
 * @return     Was one run ?
 */
bool MCHUpdate(void) {
    if (isPaused && framesLeft == 0) return false;
    const uint64_t now = COMClockMicroseconds();
    if (wanted != 0) {
        if (now < due) return false;
        const uint32_t frameTime = MCH_FRAME_US / wanted;
        due = (now - due > (uint64_t)frameTime * LATE_FRAMES) ? now + frameTime : due + frameTime;
    }
    MCHRun(MCH_FRAME_CYCLES);
    statistics.frames++;
    statistics.busy += COMClockMicroseconds() - now;
    if (framesLeft != 0) framesLeft--;
    return true;
}
