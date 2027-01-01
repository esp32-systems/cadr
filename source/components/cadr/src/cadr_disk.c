// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_disk.c
//      Purpose :   The CADR's disk, which is a file on the storage.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The file has the disk's blocks in order, 1K each. Its first block is the label, which says how big the disk is.
//      (documents/development/disk-format.md.) Lisp writes to it all the time that it runs, as it is its virtual
//      memory too.
//
//      On the board, what is written goes in a queue, and is written to the real card by the other core, in the same order.
//      Blocks that follow one another are written together, as the card takes about as long for 64 as it does for 1. When Lisp
//      starts it copies 20MB of itself from one part of the disk to another. What is read is kept, 16K at a time. Reading
//      something that isn't kept waits until the queue is empty, so it can't be older than what was written. (From Oberon's
//      oberon_card.c.)
//

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include "common_module.h"
#include "storage_module.h"
#include "cadr_module.h"
#include "trident_module.h"

#define BLOCK               (1024)
#define PIECE               (16384)                                                 // Read this much at once
#define PIECES              (256)                                                   // and keep this many. A power of 2
#define QUEUE               (512)                                                   // Blocks. A power of 2
#define MOST_TOGETHER       (64)                                                    // Blocks written at once
#define ALIGN               (128)                                                   // Else the card's driver copies it, a little at a time
#define IDLE_FRAMES         (20)                                                    // Not written to for this long : make sure of it
#define LABEL               (0x4C42414C)                                            // "LABL", the first word of the disk
#define VERSION             (1)                                                     // and the second
#define MOST_CYLINDERS      (4096)                                                  // That the controller can say
#define MOST_HEADS          (256)
#define DIRECTORY           "/software/cadr"

static char where[FS_MAXFILENAMESIZE+1] = "";
static int32_t file = -1;
static uint32_t fileSize = 0;
static bool canWrite = false,hasFailed = false;
static uint32_t *pieceAt = NULL;                                                    // Which each is
static uint8_t *pieces = NULL;
static uint8_t *queue = NULL;                                                       // The blocks that are waiting to be written,
static uint32_t *queueAt = NULL;                                                    // and where each goes
static volatile uint32_t queueIn = 0,queueOut = 0;
static volatile bool isUnsure = false;                                              // Written, but maybe not to the card itself
static int idle = 0;

const char *DSKWhere(void) { return where; }
bool DSKHasFailed(void) { return hasFailed; }

static uint8_t *_Allocate(int size) {
    uint8_t *p = malloc(size + ALIGN);
    return (p == NULL) ? NULL : (uint8_t *)(((uintptr_t)p + ALIGN - 1) & ~(uintptr_t)(ALIGN - 1));  // (It is never freed.)
}

bool DSKInitialise(void) {
    if (pieces != NULL) return true;
    pieces = _Allocate(PIECES * PIECE);pieceAt = malloc(PIECES * sizeof(uint32_t));
    queue = _Allocate(QUEUE * BLOCK);queueAt = malloc(QUEUE * sizeof(uint32_t));
    if (pieces == NULL || pieceAt == NULL || queue == NULL || queueAt == NULL) return false;
    memset(pieceAt,0xFF,PIECES * sizeof(uint32_t));
    return true;
}

// *******************************************************************************************
//
//                                          The file
//
// *******************************************************************************************

/**
 * @brief      Write some blocks in the file. (On the board this is the other core.) An image can stop short of the end of
 *             its disk, so it may have to get longer.
 */
static bool _Put(uint32_t offset,const uint8_t *data,int size) {
    static uint8_t zeros[BLOCK];
    bool ok = true;
    if (offset > fileSize) {                                                        // Not whatever was on the card before
        ok = FSSeek(file,fileSize) >= 0;
        while (ok && fileSize < offset) { ok = FSWrite(file,zeros,BLOCK) == BLOCK;fileSize += BLOCK; }
    }
    ok = ok && FSSeek(file,offset) >= 0 && FSWrite(file,(void *)data,size) == size;
    if (ok && offset + size > fileSize) fileSize = offset + size;
    if (!ok && !hasFailed) { hasFailed = true;LOG("Can't write %s",where); }
    isUnsure = true;
    return ok;
}

void DSKWork(void) {
    while (queueOut != __atomic_load_n(&queueIn,__ATOMIC_ACQUIRE)) {
        const uint32_t waiting = __atomic_load_n(&queueIn,__ATOMIC_ACQUIRE) - queueOut,first = queueOut % QUEUE;
        uint32_t n = 1;                                                             // How many follow one another, on the disk and in the queue
        while (n < waiting && n < MOST_TOGETHER && first + n < QUEUE && queueAt[first + n] == queueAt[first] + n * BLOCK) n++;
        _Put(queueAt[first],queue + first * BLOCK,n * BLOCK);
        __atomic_store_n(&queueOut,queueOut + n,__ATOMIC_RELEASE);
    }
}

static void _Wait(void) {                                                           // Until all of it has been
    while (__atomic_load_n(&queueOut,__ATOMIC_ACQUIRE) != queueIn) { VIDWake();COMWait(1); }
}

bool DSKIsBusy(void) { return isUnsure || queueIn != queueOut; }

bool DSKFlush(void) {
    if (file < 0) return true;
    _Wait();
    if (isUnsure) { isUnsure = false;if (FSSync(file) < 0) hasFailed = true; }
    return !hasFailed;
}

void DSKUpdate(void) {
    if (TRIUsed()) { idle = 0;STGLoading(); }
    if (!DSKIsBusy()) return;
    if (queueIn != queueOut) { VIDWake();idle = 0; }
    else if (++idle >= IDLE_FRAMES) DSKFlush();
}

static bool _ReadBlock(uint32_t n,uint8_t *to) {
    const uint32_t offset = n * BLOCK,piece = offset / PIECE,p = piece % PIECES;
    uint8_t *data = pieces + p * PIECE;
    if (pieceAt[p] != piece) {
        _Wait();
        pieceAt[p] = 0xFFFFFFFF;
        memset(data,0,PIECE);
        if (piece * PIECE < fileSize && (FSSeek(file,piece * PIECE) < 0 || FSRead(file,data,PIECE) < 0)) { LOG("Can't read %s",where);return false; }
        pieceAt[p] = piece;
    }
    memcpy(to,data + offset % PIECE,BLOCK);
    return true;
}

static bool _WriteBlock(uint32_t n,const uint8_t *from) {
    const uint32_t offset = n * BLOCK,piece = offset / PIECE,p = piece % PIECES;
    if (!canWrite) return false;
    if (pieceAt[p] == piece) memcpy(pieces + p * PIECE + offset % PIECE,from,BLOCK);
    if (!VIDHasWorker()) return _Put(offset,from,BLOCK);
    while (queueIn - __atomic_load_n(&queueOut,__ATOMIC_ACQUIRE) >= QUEUE) { VIDWake();COMWait(1); }
    queueAt[queueIn % QUEUE] = offset;memcpy(queue + queueIn % QUEUE * BLOCK,from,BLOCK);
    __atomic_store_n(&queueIn,queueIn + 1,__ATOMIC_RELEASE);
    VIDWake();
    return true;
}

bool DSKMove(uint32_t block,uint32_t *page,bool isWrite) {
    if (file < 0) return false;
    return isWrite ? _WriteBlock(block,(const uint8_t *)page) : _ReadBlock(block,(uint8_t *)page);
}

// *******************************************************************************************
//
//                                     Putting one in
//
// *******************************************************************************************

static bool _GetSize(int32_t h,TRISIZE *size) {
    uint32_t label[5];
    if (FSSeek(h,0) < 0 || FSRead(h,label,sizeof(label)) != sizeof(label)) return false;
    if (label[0] != LABEL || label[1] != VERSION) return false;
    size->cylinders = label[2];size->heads = label[3];size->blocks = label[4];
    return label[2] != 0 && label[2] <= MOST_CYLINDERS && label[3] != 0 && label[3] <= MOST_HEADS && label[4] != 0 && label[4] <= 256 &&
           (uint64_t)label[2] * label[3] * label[4] * BLOCK < 0xFFFFFFFFull;
}

bool DSKInsert(const char *name) {
    char copy[FS_MAXFILENAMESIZE+1];
    snprintf(copy,sizeof(copy),"%s",name);
    int32_t h = -1,length = 0;
    TRISIZE size = { 0,0,0 };
    bool write = true;
    DSKFlush();
    if (copy[0] != '\0') {
        if (!STGIsAvailable()) return false;
        if (file >= 0 && strcmp(copy,where) == 0) return true;                      // (It isn't open twice.)
        h = FSOpenMode(copy,FSMODE_READ | FSMODE_WRITE);
        if (h < 0) { h = FSOpenMode(copy,FSMODE_READ);write = false; }
        if (h < 0) return false;
        length = FSSize(h);
        if (!_GetSize(h,&size)) { FSClose(h);LOG("%s isn't a CADR's disk",copy);return false; }
        if ((uint32_t)length >= size.cylinders * size.heads * size.blocks * BLOCK) FSFastSeek(h);
    }
    if (file >= 0) FSClose(file);
    file = h;fileSize = length;canWrite = write;hasFailed = false;isUnsure = false;
    strcpy(where,copy);
    memset(pieceAt,0xFF,PIECES * sizeof(uint32_t));
    TRISetSize(&size);
    if (h >= 0 && !write) LOG("%s can only be read, and Lisp needs to write to it",where);
    return true;
}

static bool _FindIn(const char *directory,char *name,int size) {
    FSOBJECTINFO info;
    char path[FS_MAXFILENAMESIZE * 2];
    snprintf(path,sizeof(path),"%s",directory);
    const int32_t h = FSOpenDirectory(path);
    bool isFound = false;
    if (h < 0) return false;
    while (FSReadDirectory(h,&info) >= 0) {
        const int length = strlen(info.name);
        if (info.isDirectory || info.isHidden || length < 5 || strcasecmp(info.name + length - 4,".img") != 0) continue;
        snprintf(path,sizeof(path),"%s/%s",strcmp(directory,"/") == 0 ? "" : directory,info.name);
        if (!isFound || strcasecmp(path,name) < 0) snprintf(name,size,"%s",path);   // The first by name, whatever order they are in
        isFound = true;
    }
    FSCloseDirectory(h);
    return isFound;
}

#ifdef RUNTIME
/**
 * @brief      On the PC, a new storage directory gets a copy of the disk that getroms.py fetched. That one is never
 *             written to.
 */
static bool _CopyUsual(char *name,int size) {
    static const char *usual = "disk-sys-100-0.img";
    char path[1024];
    snprintf(path,sizeof(path),"%sroms/cadr/%s",SYSProgramDirectory(),usual);
    FILE *f = fopen(path,"rb");
    if (f == NULL) return false;
    FSCreateDirectory("/software"),FSCreateDirectory(DIRECTORY);
    snprintf(name,size,DIRECTORY "/%s",usual);
    LOG("Copying the disk to %s",name);
    const int32_t h = FSOpenMode(name,FSMODE_READ | FSMODE_WRITE | FSMODE_NEW);
    const int pieceSize = 1024 * 1024;
    uint8_t *data = malloc(pieceSize);
    bool ok = h >= 0 && data != NULL;
    int n = 0;
    while (ok && (n = fread(data,1,pieceSize,f)) > 0) ok = FSWrite(h,data,n) == n;
    free(data);fclose(f);
    if (h >= 0 && FSClose(h) < 0) ok = false;
    if (!ok && h >= 0) FSDelete(name);
    return ok;
}
#endif

bool DSKFind(char *name,int size) {
    if (!STGIsAvailable()) return false;
    if (_FindIn(DIRECTORY,name,size) || _FindIn("/",name,size) || _FindIn(STG_ROMS "cadr",name,size)) return true;
    #ifdef RUNTIME
    return _CopyUsual(name,size);
    #else
    return false;
    #endif
}
