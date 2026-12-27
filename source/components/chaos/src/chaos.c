// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos.c
//      Purpose :   The CADR's Chaosnet interface.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      sys/doc/iob.text and ucadr/uc-chaos.lisp, in System 100, describe it. There is no cable : what Lisp sends goes
//      straight to the other machine, which is chaos_ncp.c, and what that sends waits in a queue here until Lisp has read
//      the one before. Nothing is ever lost, so nothing has to be sent again.
//

#include <stdlib.h>
#include <string.h>
#include "chaos_module_local.h"

#define CSR             (000)                                                       // Registers
#define ADDRESS         (002)                                                       // Read : this machine's. Write : the next word to send
#define RECEIVE         (004)
#define BIT_COUNT       (006)
#define SEND            (012)                                                       // Reading it does

#define RECEIVE_CLEAR   (1u << 3)                                                   // In CSR
#define RECEIVE_ENABLE  (1u << 4)
#define SEND_ENABLE     (1u << 5)
#define SEND_DONE       (1u << 7)
#define RESET           (1u << 13)
#define RECEIVE_DONE    (1u << 15)
#define CAN_WRITE       (067)

#define VECTOR          (0270)
#define MOST_WORDS      (CHA_HEADER + CHA_MOST_DATA / 2 + 3)
#define QUEUE           (128)                                                       // A power of 2

typedef struct { uint16_t count,words[MOST_WORDS]; } WAITING;

static uint32_t status = 0;
static uint16_t sending[MOST_WORDS];
static int sendCount = 0,readFrom = 0;
static WAITING *queue = NULL;
static uint32_t queueIn = 0,queueOut = 0;

static inline bool _HasPacket(void) { return queueIn != queueOut; }
int CHARoom(void) { return (queue == NULL) ? 0 : QUEUE - (int)(queueIn - queueOut); }

static void _Empty(void) { queueIn = queueOut = 0;readFrom = 0; }

void CHAReset(void) {
    if (queue == NULL) queue = malloc(QUEUE * sizeof(WAITING));
    status = 0;sendCount = 0;_Empty();
    NCPReset();
}

/**
 * @brief      The hardware puts three words after what was sent : who to, who from, and a check, which has been done.
 */
bool CHADeliver(const uint16_t *words,int count) {
    if (CHARoom() <= 0 || count > MOST_WORDS - 3) return false;
    WAITING *w = &queue[queueIn++ % QUEUE];
    memcpy(w->words,words,count * sizeof(uint16_t));
    w->words[count] = CHA_LISP;w->words[count + 1] = CHA_SERVER;w->words[count + 2] = 0;
    w->count = count + 3;
    return true;
}

static void _Send(void) {                                                           // The last word is who to
    const int count = sendCount - 1;
    sendCount = 0;
    if (count < CHA_HEADER || (sending[count] != CHA_SERVER && sending[count] != 0)) return;
    NCPReceive(sending,count);
}

uint32_t CHARead(uint32_t offset) {
    const WAITING *w = _HasPacket() ? &queue[queueOut % QUEUE] : NULL;
    switch (offset) {
        case CSR:       return status | SEND_DONE | ((w != NULL) ? RECEIVE_DONE : 0);
        case ADDRESS:   return CHA_LISP;
        case RECEIVE:   return (w != NULL && readFrom < w->count) ? w->words[readFrom++] : 0;
        case BIT_COUNT: return (((w != NULL) ? w->count - readFrom : 0) * 16 - 1) & 07777;
        case SEND:      _Send();return CHA_LISP;
    }
    return 0;
}

void CHAWrite(uint32_t offset,uint32_t data) {
    if (offset == ADDRESS && sendCount < MOST_WORDS) sending[sendCount++] = data;
    if (offset != CSR) return;
    status = data & CAN_WRITE;
    if (data & RESET) { status = 0;sendCount = 0;_Empty(); }
    else if ((data & RECEIVE_CLEAR) && _HasPacket()) { queueOut++;readFrom = 0;NCPPump(); }
}

int CHAInterrupt(void) {
    return ((status & SEND_ENABLE) || ((status & RECEIVE_ENABLE) && _HasPacket())) ? VECTOR : 0;
}
