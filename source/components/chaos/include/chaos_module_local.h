// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos_module_local.h
//      Purpose :   The parts of the Chaosnet, between themselves.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#pragma once

#include "chaos_module.h"

#define CHA_HEADER      (8)                                                         // Words before a packet's data
#define CHA_MOST_DATA   (488)                                                       // Bytes

enum { OP_RFC = 1,OP_OPN,OP_CLS,OP_FWD,OP_ANS,OP_SNS,OP_STS,OP_RUT,OP_LOS,OP_LSN,OP_MNT,OP_EOF,OP_UNC,OP_BRD,OP_DAT = 0200 };

typedef struct {                                                                    // A packet, without the header
    int opcode,length;
    uint8_t data[CHA_MOST_DATA + 1];                                                // (Ends with a 0 too, so that it can be a string)
} PACKET;

typedef struct _connection CONNECTION;
typedef struct {                                                                    // What a connection is for
    void (*opened)(CONNECTION *c);
    void (*packet)(CONNECTION *c,PACKET *p);                                        // The next has come
    bool (*next)(CONNECTION *c,PACKET *p);                                          // There is room for one more. false : there isn't one
    void (*closed)(CONNECTION *c);                                                  // By Lisp
} SERVICE;
//
//      chaos.c : the interface
//
bool CHADeliver(const uint16_t *words,int count);                                   // To Lisp. (There has to be room)
int CHARoom(void);                                                                  // Packets
//
//      chaos_ncp.c : connections
//
void NCPReset(void);
void NCPReceive(const uint16_t *words,int count);                                   // Lisp sent this
void NCPPump(void);                                                                 // Send what can be sent
CONNECTION *NCPOpen(const char *contact,const SERVICE *service,void *owner);        // To Lisp. NULL if there are no more
void NCPSend(CONNECTION *c,int opcode,const void *data,int length);                 // It waits its turn
void NCPClose(CONNECTION *c,const char *why);
void NCPSetOwner(CONNECTION *c,void *owner);
void *NCPGetOwner(CONNECTION *c);
//
//      chaos_file.c : the FILE service
//
extern const SERVICE fileService;
void FILReset(void);
//
//      chaos_text.c : names and characters
//
int TXTToLisp(const uint8_t *from,int size,bool atEnd,uint8_t *to,int room,int *used,bool isSuper); // Lisp's characters made. used : of from
int TXTFromLisp(const uint8_t *from,int size,uint8_t *to,bool isSuper);             // To can be twice as many
bool TXTMatches(const char *pattern,const char *name);                              // * is any, and capitals don't matter
