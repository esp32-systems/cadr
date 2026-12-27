// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      iobtest.c
//      Purpose :   Tests of the I/O board.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include "iob_module.h"

static int64_t now = 0;
static int moves = 0,failures = 0,checks = 0;
static int64_t _Now(void) { return now; }
static void _Speaker(void) { moves++; }

static void _Check(const char *what,uint32_t got,uint32_t expected) {
    checks++;
    if (got != expected) { failures++;printf("FAIL %s : got %o expected %o\n",what,got,expected); }
}

int main(void) {
    static const IOBHOST host = { _Now,_Speaker };
    IOBInitialise(&host);IOBReset();
    _Check("nothing",IOBInterrupt(now),0);
    IOBKey(0xF90123);IOBKey(0xF90045);
    _Check("not enabled",IOBInterrupt(now),0);
    _Check("ready",IOBRead(012) & 040,040);
    IOBWrite(012,4);
    _Check("a key",IOBInterrupt(now),0260);
    _Check("high",IOBRead(2),0xF9);
    _Check("low",IOBRead(0),0x0123);
    _Check("taken",IOBRead(012),4);
    _Check("the next",IOBInterrupt(now),0260);
    _Check("it",IOBRead(0),0x0045);
    _Check("no more",IOBInterrupt(now),0);
    IOBMoveMouse(-3,5);IOBSetButtons(IOB_LEFT);
    _Check("mouse ready",IOBRead(012) & 020,020);
    _Check("x",IOBRead(6) & 07777,07775);
    _Check("y and left",IOBRead(4),010005);
    _Check("mouse read",IOBRead(012) & 020,0);
    IOBWrite(012,010);
    now = 0x12345678;
    _Check("clock",IOBRead(020),0x5678);
    now += 0x20000;
    _Check("held",IOBRead(022),0x1234);
    IOBWrite(024,10);
    _Check("not yet",IOBInterrupt(now + 159),0);
    _Check("timer",IOBInterrupt(now + 160),0274);
    IOBWrite(024,10);
    _Check("again",IOBInterrupt(now),0);
    IOBRetrace();IOBRetrace();
    _Check("slow clock",IOBRead(024),2);
    IOBRead(010);
    _Check("speaker",moves,1);
    printf("I/O board : %d checks, %d wrong\n",checks,failures);
    return failures != 0;
}
