// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos_ncp.c
//      Purpose :   The other machine on the Chaosnet : connections, the time, and who it is.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      It calls itself MIT-OZ, which is where System 100 expects its files and the time. AI Memo 628 describes the
//      protocol : a packet has a number, and each side says how many it has read, and how many more can be on their way.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "chaos_module_local.h"

#define CONNECTIONS     (24)
#define WINDOW          (12)                                                        // Lisp can send so many before the first is answered
#define ROOM_NEEDED     (16)                                                        // Keep this much of the queue for answers
#define NAME            "MIT-OZ"
#define LISP_ZONE       (5)                                                         // Hours : System 100 thinks that it is in Boston
#define HOUR            (3600)

typedef struct _waiting { struct _waiting *next;int opcode,length;uint8_t data[]; } WAITING;

struct _connection {
    bool isUsed,isOpen;
    uint16_t index,other,address;                                                   // Its number here, and Lisp's
    uint16_t sent,taken,received,told;                                              // Packet numbers : the last sent, that Lisp has read ; the last from Lisp, that Lisp knows we have
    uint16_t window;
    WAITING *first,*last;
    const SERVICE *service;
    void *owner;
};

static CONNECTION connections[CONNECTIONS];
static uint32_t packetsIn = 0,packetsOut = 0;
static uint16_t generation = 0;
static const CHAHOST *host = NULL;

void CHAInitialise(const CHAHOST *h) { host = h; }
void NCPSetOwner(CONNECTION *c,void *owner) { c->owner = owner; }
void *NCPGetOwner(CONNECTION *c) { return c->owner; }

// *******************************************************************************************
//
//                                          Sending
//
// *******************************************************************************************

static void _Put(uint16_t to,uint16_t toIndex,uint16_t from,int number,int ack,int opcode,const void *data,int length) {
    uint16_t words[CHA_HEADER + CHA_MOST_DATA / 2] = { opcode << 8,length,to,toIndex,CHA_SERVER,from,number,ack };
    const uint8_t *p = data;
    for (int i = 0;i < length;i++) words[CHA_HEADER + i / 2] |= p[i] << ((i & 1) * 8);
    if (CHADeliver(words,CHA_HEADER + (length + 1) / 2)) packetsOut++;
}

static void _PutOn(CONNECTION *c,int number,int opcode,const void *data,int length) {
    _Put(c->address,c->other,c->index,number,c->received,opcode,data,length);
    c->told = c->received;
}

static void _Status(CONNECTION *c,int opcode,int number) {                          // STS, or OPN : they say the same
    const uint8_t data[4] = { c->received & 0xFF,c->received >> 8,WINDOW,0 };
    _PutOn(c,number,opcode,data,sizeof(data));
}

void NCPSend(CONNECTION *c,int opcode,const void *data,int length) {
    WAITING *w = malloc(sizeof(WAITING) + length);
    if (w == NULL) return;
    w->next = NULL;w->opcode = opcode;w->length = length;
    memcpy(w->data,data,length);
    if (c->first == NULL) c->first = w; else c->last->next = w;
    c->last = w;
}

void NCPPump(void) {
    static PACKET p;
    for (int i = 0;i < CONNECTIONS;i++) {
        CONNECTION *c = connections + i;
        while (c->isUsed && c->isOpen && (uint16_t)(c->sent - c->taken) < c->window && CHARoom() > ROOM_NEEDED) {
            WAITING *w = c->first;
            if (w != NULL) {
                c->first = w->next;
                _PutOn(c,++c->sent,w->opcode,w->data,w->length);
                free(w);
            } else {
                if (c->service->next == NULL || !c->service->next(c,&p)) break;
                _PutOn(c,++c->sent,p.opcode,p.data,p.length);
            }
        }
    }
}

// *******************************************************************************************
//
//                                    Beginning and ending
//
// *******************************************************************************************

static CONNECTION *_New(const SERVICE *service) {
    for (int i = 0;i < CONNECTIONS;i++) {
        CONNECTION *c = connections + i;
        if (c->isUsed) continue;
        memset(c,0,sizeof(CONNECTION));
        generation = (generation + 1) & 0xFF;
        c->isUsed = true;c->service = service;c->index = (generation << 8) | (i + 1);
        c->address = CHA_LISP;c->window = 1;
        return c;
    }
    return NULL;
}

static void _Free(CONNECTION *c) {
    while (c->first != NULL) { WAITING *w = c->first;c->first = w->next;free(w); }
    c->isUsed = false;
}

CONNECTION *NCPOpen(const char *contact,const SERVICE *service,void *owner) {
    CONNECTION *c = _New(service);
    if (c == NULL) return NULL;
    c->owner = owner;
    _PutOn(c,++c->sent,OP_RFC,contact,strlen(contact));
    return c;
}

void NCPClose(CONNECTION *c,const char *why) {
    if (!c->isUsed) return;
    _PutOn(c,++c->sent,OP_CLS,why,strlen(why));
    _Free(c);
}

void NCPReset(void) {
    for (int i = 0;i < CONNECTIONS;i++) if (connections[i].isUsed) _Free(connections + i);
    FILReset();
    packetsIn = packetsOut = 0;
}

// *******************************************************************************************
//
//                                     The time, and status
//
// *******************************************************************************************

static int _LastSunday(int days,int length) { return length - (days + length) % 7; } // Of a month : days is how many before it since 1900, which began on a Monday

/**
 * @brief      What Lisp has to be told so that it shows the local time. It takes 5 hours away, or 4 in summer, which
 *             is by the American rule that there was in 1984.
 */
static int64_t _LispTime(int64_t local) {
    static const int lengths[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
    int days = local / (24 * HOUR),year = 1900,month = 0,before = 0;
    const int hour = local / HOUR % 24;
    while (true) {
        const bool isLeap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
        const int length = (month == 1 && isLeap) ? 29 : lengths[month];
        if (days < before + length) break;
        before += length;
        if (++month == 12) { month = 0;year++; }
    }
    const int day = days - before + 1;
    bool isSummer = month > 3 && month < 9;
    if (month == 3) { const int s = _LastSunday(before,30);isSummer = day > s || (day == s && hour >= 2); }
    if (month == 9) { const int s = _LastSunday(before,31);isSummer = day < s || (day == s && hour < 1); }
    return local + (LISP_ZONE - (isSummer ? 1 : 0)) * HOUR;
}

static void _Put32(uint8_t *to,uint32_t n) { for (int i = 0;i < 4;i++) to[i] = n >> (i * 8); }

/**
 * @brief      Services that are only a question and an answer.
 */
static bool _Simple(const char *contact,uint16_t from,uint16_t index) {
    uint8_t answer[32 + 4 + 32] = NAME;
    int length = 0;
    if (strcasecmp(contact,"TIME") == 0) {
        const int64_t date = (host != NULL) ? host->date() : -1;
        if (date < 0) return true;                                                  // No answer, and Lisp asks whoever is there
        _Put32(answer,_LispTime(date));
        length = 4;
    }
    if (strcasecmp(contact,"STATUS") == 0) {                                        // Its name, and a net's number, how much more there is, and counts
        answer[32] = CHA_SERVER >> 8;answer[33] = 1;answer[34] = 16;
        _Put32(answer + 36,packetsIn);_Put32(answer + 40,packetsOut);
        length = sizeof(answer);
    }
    if (length != 0) _Put(from,index,0,0,0,OP_ANS,answer,length);
    return length != 0;
}

// *******************************************************************************************
//
//                                          Receiving
//
// *******************************************************************************************

static void _Request(const uint16_t *words,PACKET *p) {                             // RFC
    char contact[CHA_MOST_DATA + 1];
    const uint16_t from = words[4],index = words[5];
    for (int i = 0;i < CONNECTIONS;i++) if (connections[i].isUsed && connections[i].isOpen && connections[i].other == index) return; // Again
    strcpy(contact,(const char *)p->data);
    contact[strcspn(contact," ")] = '\0';
    if (_Simple(contact,from,index)) return;
    const char *why = "There is nothing of that name here";
    if (strcasecmp(contact,"FILE") == 0) {
        CONNECTION *c = _New(&fileService);
        if (c != NULL) {
            c->address = from;c->other = index;c->received = words[6];c->isOpen = true;
            _Status(c,OP_OPN,++c->sent);
            c->service->opened(c);
            return;
        }
        why = "There are too many connections";
    }
    _Put(from,index,0,0,words[6],OP_CLS,why,strlen(why));
}

static void _ForConnection(CONNECTION *c,const uint16_t *words,PACKET *p) {
    const uint16_t number = words[6],taken = words[7] - c->taken;
    if (taken != 0 && taken <= (uint16_t)(c->sent - c->taken)) c->taken = words[7];
    if (p->opcode == OP_STS || p->opcode == OP_OPN) c->window = p->data[2] | (p->data[3] << 8);
    if (p->opcode == OP_CLS || p->opcode == OP_LOS) {
        c->service->closed(c);_Free(c);
    } else if (p->opcode == OP_OPN && !c->isOpen) {
        c->isOpen = true;c->other = words[5];c->received = number;
        _Status(c,OP_STS,c->sent);
        c->service->opened(c);
    } else if (p->opcode == OP_SNS || p->opcode == OP_OPN) {
        _Status(c,OP_STS,c->sent);
    } else if (p->opcode >= OP_DAT || p->opcode == OP_EOF) {
        const bool isNext = number == (uint16_t)(c->received + 1);
        if (isNext) { c->received++;c->service->packet(c,p); }
        NCPPump();                                                                  // (An answer says that it came)
        if (c->isUsed && (!isNext || c->told != c->received)) _Status(c,OP_STS,c->sent);
    }
}

void NCPReceive(const uint16_t *words,int count) {
    static PACKET p;
    const uint16_t index = words[3];
    p.opcode = words[0] >> 8;p.length = words[1] & 07777;
    if (p.length > CHA_MOST_DATA || (p.length + 1) / 2 > count - CHA_HEADER || (words[2] != CHA_SERVER && words[2] != 0)) return;
    for (int i = 0;i < p.length;i++) p.data[i] = words[CHA_HEADER + i / 2] >> ((i & 1) * 8);
    memset(p.data + p.length,0,sizeof(p.data) - p.length);
    packetsIn++;
    CONNECTION *c = NULL;
    for (int i = 0;i < CONNECTIONS;i++) if (connections[i].isUsed && connections[i].index == index) c = connections + i;
    if (p.opcode == OP_RFC) _Request(words,&p);
    else if (c != NULL && (!c->isOpen || c->other == words[5])) _ForConnection(c,words,&p);
    else if (p.opcode >= OP_DAT || p.opcode == OP_EOF || p.opcode == OP_SNS || p.opcode == OP_STS || p.opcode == OP_OPN) {
        static const char *why = "There is no such connection";
        _Put(words[4],words[5],index,0,words[6],OP_LOS,why,strlen(why));
    }
    NCPPump();
}
