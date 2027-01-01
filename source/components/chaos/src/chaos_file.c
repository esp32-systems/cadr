// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos_file.c
//      Purpose :   The FILE service : Lisp's files, on the storage.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      sys/doc/chfile.text and network/chaos/qfile.lisp, in System 100, describe it. Lisp has a connection that it sends
//      commands on, and others for data, each of which can have one file being read and one being written. Lisp gives those
//      two names, which are its handles.
//
//      A new file is written beside the old one, and takes its place when it is closed.
//

#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <ctype.h>
#include "common_module.h"
#include "storage_module.h"
#include "chaos_module_local.h"

#define OP_SYNC         (0201)                                                      // Marks, on a data connection
#define OP_ASYNC        (0202)
#define OP_BINARY       (0300)

#define DATAS           (10)                                                        // Data connections, each with a file each way
#define MOST_FILES      (8)                                                         // Open at once. (The storage has 14)
#define HANDLE_SIZE     (16)
#define USER_SIZE       (32)
#define PATH_SIZE       (FS_MAXFILENAMESIZE * 2)
#define LINES           (8)                                                         // Of a command
#define QFASL_1         (0143150)                                                   // "QFASL", as a file of compiled Lisp begins
#define QFASL_2         (071660)
#define BLOCK           (1024)
#define MOST_DEPTH      (8)                                                         // Directories
#define NEWLINE         "\215"

typedef struct {                                                                    // A file that is open, or what is sent as if it were one
    char handle[HANDLE_SIZE];
    bool isOpen,isWriting,isBinary,isRaw,isSuper;
    bool isDraining;                                                                // Closed, but what is still coming is for it
    bool isEnded,hasFailed,isDeleted;
    bool isNew;                                                                     // Written beside the old one, so far
    int marks;                                                                      // To be sent, before anything else
    int byteSize;
    int32_t file;
    char *text;int textSize,textAt;                                                 // or this, instead of a file
    char path[PATH_SIZE],writtenAs[PATH_SIZE];                                      // Lisp's name for it, and the storage's while it is written
} CHANNEL;

typedef struct {
    bool isUsed;
    CONNECTION *control,*connection;
    char tid[HANDLE_SIZE];                                                          // The command that wants it
    CHANNEL in,out;                                                                 // As Lisp sees them : in is read
} DATA;

typedef struct {                                                                    // A command, in parts
    CONNECTION *control;
    char *tid,*handle,*name,*options;
    char *lines[LINES];                                                             // After the first
    CHANNEL *channel;
    DATA *data;
} COMMAND;

typedef struct { char *text;int length,size; } TEXT;

static DATA datas[DATAS];
static char user[USER_SIZE] = "";

static void _Opened(CONNECTION *c);
static void _Packet(CONNECTION *c,PACKET *p);
static bool _Next(CONNECTION *c,PACKET *p);
static void _Closed(CONNECTION *c);
static void _Ready(CONNECTION *c);
const SERVICE fileService = { _Opened,_Packet,NULL,_Closed };                       // Commands
static const SERVICE dataService = { _Ready,_Packet,_Next,_Closed };

// *******************************************************************************************
//
//                                          Names
//
// *******************************************************************************************

/**
 * @brief      The storage's name for one of Lisp's. Capitals don't matter on a card, so they don't on the PC : if there
 *             is nothing with just this name, look for one that differs only in that.
 *
 * @return     false if it is no good, or too long
 */
static bool _ToStorage(const char *path,char *name) {
    int length = sprintf(name,"%s",CHA_ROOT);
    while (*path != '\0') {
        while (*path == '/') path++;
        const int n = strcspn(path,"/");
        if (n == 0) break;
        if (length + n + 2 > FS_MAXFILENAMESIZE || (n == 2 && strncmp(path,"..",2) == 0)) return false;
        if (n == 1 && *path == '.') { path++;continue; }
        FSOBJECTINFO info;
        const int from = length;
        name[length] = '\0';
        length += sprintf(name + length,"/%.*s",n,path);
        if (FSStatus(name,&info) != 0) {
            char directory[PATH_SIZE];
            sprintf(directory,"%.*s",from,name);
            const int32_t d = FSOpenDirectory(directory);
            int32_t error = d;
            while (d >= 0 && ((error = FSReadDirectory(d,&info)) >= 0 || error == FSERR_BADNAME)) {
                if (error < 0 || (int)strlen(info.name) != n || strncasecmp(info.name,path,n) != 0) continue;
                memcpy(name + from + 1,info.name,n);
                break;
            }
            if (d >= 0) FSCloseDirectory(d);
        }
        path += n;
    }
    return true;
}

static bool _Status(const char *path,FSOBJECTINFO *info) {                          // false : it isn't there
    char name[PATH_SIZE];
    if (!_ToStorage(path,name)) return false;
    if (strcmp(name,CHA_ROOT) == 0) { memset(info,0,sizeof(*info));info->isDirectory = true;return true; }
    return FSStatus(name,info) == 0;
}

static void _Date(const FSOBJECTINFO *info,char *text) {                            // MM/DD/YY HH:MM:SS
    const int year = 1980 + (info->date >> 9),month = (info->date >> 5) & 15,day = info->date & 31;
    sprintf(text,"%02d/%02d/%02d %02d:%02d:%02d",(month == 0) ? 1 : month,(day == 0) ? 1 : day,year % 100,
                                                 info->time >> 11,(info->time >> 5) & 63,(info->time & 31) * 2);
}

static void _Directory(const char *path,char *directory) {                          // Up to the last /, with it
    const char *last = strrchr(path,'/');
    sprintf(directory,"%.*s",(last == NULL) ? 0 : (int)(last - path) + 1,path);
}

/**
 * @brief      The name Lisp gave, from the root.
 */
static bool _GetPath(const COMMAND *c,int line,char *path) {
    const char *given = c->lines[line];
    while (given != NULL && *given == ' ') given++;
    if (given == NULL || *given == '\0' || strlen(given) + 2 > FS_MAXFILENAMESIZE) return false;
    snprintf(path,PATH_SIZE,"%s%s",(*given == '/') ? "" : "/",given);
    return true;
}

// *******************************************************************************************
//
//                                          Answers
//
// *******************************************************************************************

static void _Say(CONNECTION *control,int opcode,const char *tid,const char *handle,const char *text) {
    char packet[CHA_MOST_DATA + 1];
    const int length = snprintf(packet,sizeof(packet),"%s %s %s",tid,handle,text);
    NCPSend(control,opcode,packet,(length > CHA_MOST_DATA) ? CHA_MOST_DATA : length);
}

static void _Answer(const COMMAND *c,const char *text) { _Say(c->control,OP_DAT,c->tid,c->handle,text); }

static void _Error(const COMMAND *c,const char *code,const char *message) {
    char text[CHA_MOST_DATA];
    snprintf(text,sizeof(text),"ERROR %s F %s",code,message);
    _Answer(c,text);
}

static void _StorageError(const COMMAND *c,int32_t error) {
    switch (error) {
        case FSERR_EXIST:     _Error(c,"FNF","File not found");break;
        case FSERR_FOUND:     _Error(c,"FAE","File already exists");break;
        case FSERR_BADNAME:   _Error(c,"IPS","The storage can't have that name");break;
        case FSERR_PROTECTED: _Error(c,"ATF","It is read only");break;
        case FSERR_DENIED:    _Error(c,"ATD","That isn't allowed");break;
        case FSERR_TOOMANY:   _Error(c,"NER","Too many files are open");break;
        case FSERR_STORAGE:   _Error(c,"NFS","There is no storage");break;
        default:              _Error(c,"DAT","The storage has failed");break;
    }
}

// *******************************************************************************************
//
//                                     Files that are open
//
// *******************************************************************************************

static void _LetGo(CHANNEL *ch,bool keep) {                                         // The file itself
    if (ch->file >= 0) {
        if (FSClose(ch->file) < 0) ch->hasFailed = true;
        if (ch->isWriting && !keep && ch->isNew) FSDelete(ch->writtenAs);
    }
    free(ch->text);
    ch->file = -1;ch->text = NULL;ch->isOpen = false;
}

static void _Forget(DATA *d) {                                                      // An unfinished file isn't kept
    if (d->in.isOpen) _LetGo(&d->in,false);
    if (d->out.isOpen) _LetGo(&d->out,false);
    d->isUsed = false;
}

void FILReset(void) {
    for (int i = 0;i < DATAS;i++) if (datas[i].isUsed) _Forget(datas + i);
}

int CHAFilesOpen(void) {
    int count = 0;
    for (int i = 0;i < DATAS;i++) if (datas[i].isUsed) count += (datas[i].in.isOpen && datas[i].in.file >= 0) + datas[i].out.isOpen;
    return count;
}

static inline int _Unit(const CHANNEL *ch) { return (ch->isBinary && ch->byteSize > 8) ? 2 : 1; } // Bytes in the file, for one of Lisp's

/**
 * @brief      Up to a packet of what is being read. Binary is a 16 bit word for each byte, whatever size that is.
 */
static bool _Fill(CHANNEL *ch,PACKET *p) {
    uint8_t raw[CHA_MOST_DATA];
    if (ch->text != NULL) {
        const int n = (ch->textSize - ch->textAt < CHA_MOST_DATA) ? ch->textSize - ch->textAt : CHA_MOST_DATA;
        memcpy(p->data,ch->text + ch->textAt,n);
        ch->textAt += n;p->length = n;p->opcode = OP_DAT;
        return n != 0;
    }
    const int want = (ch->isBinary && _Unit(ch) == 1) ? CHA_MOST_DATA / 2 : CHA_MOST_DATA;
    const int32_t from = FSTell(ch->file);
    const int n = FSRead(ch->file,raw,want);
    if (n <= 0) { ch->hasFailed = n < 0 && n != FSERR_EOF;return false; }
    p->opcode = ch->isBinary ? OP_BINARY : OP_DAT;
    if (!ch->isBinary && !ch->isRaw) {
        int used;
        p->length = TXTToLisp(raw,n,n < want,p->data,CHA_MOST_DATA,&used,ch->isSuper);
        if (used < n) FSSeek(ch->file,from + used);
    } else if (ch->isBinary && _Unit(ch) == 1) {
        for (int i = 0;i < n;i++) { p->data[i * 2] = raw[i];p->data[i * 2 + 1] = 0; }
        p->length = n * 2;
    } else {
        memcpy(p->data,raw,n);p->length = n;
        if (ch->isBinary && (n & 1)) p->data[p->length++] = 0;
    }
    return true;
}

static bool _Next(CONNECTION *c,PACKET *p) {
    DATA *d = NCPGetOwner(c);
    CHANNEL *ch = &d->in;
    p->length = 0;
    if (ch->marks > 0) { ch->marks--;p->opcode = OP_SYNC;return true; }
    if (!ch->isOpen || ch->isEnded) return false;
    if (_Fill(ch,p)) return true;
    ch->isEnded = true;
    p->length = 0;p->opcode = OP_EOF;
    if (ch->hasFailed) {
        p->opcode = OP_ASYNC;
        p->length = sprintf((char *)p->data,"T0000 %s ERROR DAT F The storage can't be read",ch->handle);
    }
    return true;
}

static void _Write(DATA *d,const PACKET *p) {
    CHANNEL *ch = &d->out;
    uint8_t made[CHA_MOST_DATA * 2];
    const uint8_t *from = p->data;
    int n = p->length;
    if (!ch->isOpen || ch->isDraining || ch->hasFailed) return;
    if (!ch->isBinary && !ch->isRaw) {
        n = TXTFromLisp(p->data,n,made,ch->isSuper);from = made;
    } else if (ch->isBinary && _Unit(ch) == 1) {
        n /= 2;from = made;
        for (int i = 0;i < n;i++) made[i] = p->data[i * 2];
    }
    if (n == 0 || FSWrite(ch->file,(void *)from,n) == n) return;
    ch->hasFailed = true;                                                           // Lisp is told on the other connection
    _Say(d->control,OP_ASYNC,"T0000",ch->handle,"ERROR NMR F The storage is full, or can't be written");
}

// *******************************************************************************************
//
//                                       OPEN and CLOSE
//
// *******************************************************************************************

static bool _Has(const COMMAND *c,const char *option) {                             // A word of the first line
    const int n = strlen(option);
    for (const char *p = c->options;p != NULL && *p != '\0';p += strspn(p," ")) {
        const int length = strcspn(p," ");
        if (length == n && strncasecmp(p,option,n) == 0) return true;
        p += length;
    }
    return false;
}

static bool _Value(const COMMAND *c,const char *option,char *value,int size) {      // The word after it
    const int n = strlen(option);
    value[0] = '\0';
    for (const char *p = c->options;p != NULL && *p != '\0';p += strspn(p," ")) {
        const int length = strcspn(p," ");
        const bool isIt = length == n && strncasecmp(p,option,n) == 0;
        p += length;
        if (isIt) { p += strspn(p," ");snprintf(value,size,"%.*s",(int)strcspn(p," "),p);return true; }
    }
    return false;
}

/**
 * @brief      What OPEN and CLOSE say about a file.
 */
static void _Describe(const COMMAND *c,const char *path,const FSOBJECTINFO *info,int unit,bool isQfasl,bool isText) {
    char text[CHA_MOST_DATA],date[32];
    const unsigned length = info->size / unit;
    _Date(info,date);
    if (strcasecmp(c->name,"CLOSE") == 0) snprintf(text,sizeof(text),"CLOSE %s %u %u" NEWLINE "%s" NEWLINE,date,length,length,path);
    else snprintf(text,sizeof(text),"%s %s %u %s %s \"%s\"" NEWLINE "%s" NEWLINE,c->name,date,length,isQfasl ? "T" : "NIL",isText ? "T" : "NIL",user,path);
    _Answer(c,text);
}

static bool _IsQfasl(char *name) {
    uint8_t start[4] = { 0 };
    const int32_t h = FSOpenMode(name,FSMODE_READ);
    if (h < 0) return false;
    const bool isRead = FSRead(h,start,4) == 4;
    FSClose(h);
    return isRead && (start[0] | (start[1] << 8)) == QFASL_1 && (start[2] | (start[3] << 8)) == QFASL_2;
}

static void _Today(FSOBJECTINFO *info) {                                            // Of a new file. (Lisp asks again when it is closed)
    memset(info,0,sizeof(*info));
    info->date = (4 << 9) | (1 << 5) | 1;
}

static void _Open(COMMAND *c) {
    char path[PATH_SIZE],name[PATH_SIZE],directory[PATH_SIZE],value[24];
    FSOBJECTINFO info;
    CHANNEL *ch = c->channel;
    if (!_GetPath(c,0,path) || !_ToStorage(path,name)) { _Error(c,"IPS","That name can't be used");return; }
    const bool isWriting = ch != NULL && ch == &c->data->out,isBinary = _Has(c,"BINARY");
    bool isText = !isBinary;
    int byteSize = isBinary ? 16 : 8;
    if (_Value(c,"BYTE-SIZE",value,sizeof(value))) byteSize = atoi(value);
    if (byteSize < 1 || byteSize > 16) { _Error(c,"IBS","A byte is 1 to 16 bits");return; }
    _Directory(path,directory);
    if (_Has(c,"PROBE-DIRECTORY")) strcpy(path,directory);
    if (!_Status(directory,&info) || !info.isDirectory) { _Error(c,"DNF","Directory not found");return; }
    const bool isThere = _Status(path,&info);
    if (!isThere && !isWriting) { _Error(c,"FNF","File not found");return; }
    if (isThere && info.isDirectory && ch != NULL) { _Error(c,"IOD","That is a directory");return; }
    if (ch == NULL || !isWriting) {
        const bool isQfasl = !info.isDirectory && _IsQfasl(name);
        if (_Has(c,"DEFAULT")) { isText = !isQfasl;byteSize = isText ? 8 : 16; }
        const int unit = (!isText && byteSize > 8) ? 2 : 1;
        if (ch == NULL) { _Describe(c,path,&info,unit,isQfasl && !isText,isText);return; }     // PROBE
        if (CHAFilesOpen() >= MOST_FILES) { _StorageError(c,FSERR_TOOMANY);return; }
        const int32_t h = FSOpenMode(name,FSMODE_READ);
        if (h < 0) { _StorageError(c,h);return; }
        ch->file = h;ch->isWriting = false;ch->isBinary = !isText;
        _Describe(c,path,&info,unit,isQfasl && !isText,isText);
    } else {
        bool isKept = false;                                                        // What it has already
        _Value(c,"IF-EXISTS",value,sizeof(value));
        if (isThere && strcasecmp(value,"ERROR") == 0) { _Error(c,"FAE","File already exists");return; }
        const bool isAppending = strcasecmp(value,"APPEND") == 0;
        isKept = isThere && (isAppending || strcasecmp(value,"OVERWRITE") == 0);
        _Value(c,"IF-DOES-NOT-EXIST",value,sizeof(value));
        if (!isThere && strcasecmp(value,"ERROR") == 0) { _Error(c,"FNF","File not found");return; }
        if (CHAFilesOpen() >= MOST_FILES) { _StorageError(c,FSERR_TOOMANY);return; }
        snprintf(ch->writtenAs,sizeof(ch->writtenAs),"%.*s%s",FS_MAXFILENAMESIZE,name,isKept ? "" : "~new"); // The old one is there until it is closed
        const int32_t h = FSOpenMode(ch->writtenAs,isKept ? (FSMODE_READ | FSMODE_WRITE) : (FSMODE_WRITE | FSMODE_CREATE));
        if (h < 0) { _StorageError(c,h);return; }
        if (isAppending && isKept) FSSeek(h,FSSize(h));
        ch->file = h;ch->isWriting = true;ch->isNew = !isKept;ch->isBinary = isBinary;
        if (FSStatus(ch->writtenAs,&info) != 0) _Today(&info);
        info.size = 0;
        _Describe(c,path,&info,1,false,!isBinary);
    }
    strcpy(ch->path,path);
    ch->byteSize = byteSize;ch->isRaw = _Has(c,"RAW");ch->isSuper = _Has(c,"SUPER") || _Has(c,"SUPER-IMAGE");
    ch->isOpen = true;ch->isEnded = ch->hasFailed = ch->isDeleted = false;
}

/**
 * @brief      Put a file that has been written where it should be.
 */
static int32_t _Finish(CHANNEL *ch) {
    char name[PATH_SIZE];
    if (!_ToStorage(ch->path,name)) return FSERR_BADNAME;
    if (!ch->isNew) return 0;
    FSOBJECTINFO info;
    if (FSStatus(name,&info) == 0) {
        const int32_t error = FSRemove(name);
        if (error < 0) return error;
    }
    return FSRename(ch->writtenAs,name);
}

static void _Close(COMMAND *c) {
    CHANNEL *ch = c->channel;
    char name[PATH_SIZE];
    FSOBJECTINFO info;
    if (!ch->isOpen) { _Error(c,"CNO","It isn't open");return; }
    const bool isFile = ch->file >= 0,isWriting = ch->isWriting;
    _LetGo(ch,!ch->isDeleted && !ch->hasFailed);
    if (!isWriting) {
        ch->marks++;
        if (ch->isDeleted && isFile && _ToStorage(ch->path,name)) FSDelete(name);
        _Answer(c,"CLOSE");
        return;
    }
    ch->isDraining = true;                                                          // Until Lisp's mark
    if (ch->isDeleted) {
        if (!ch->isNew) FSDelete(ch->writtenAs);
        _Today(&info);
    } else {
        const int32_t error = ch->hasFailed ? FSERR_SYSTEM : _Finish(ch);
        if (error < 0) { if (ch->isNew) FSDelete(ch->writtenAs);
            _StorageError(c,error);return; }
        if (!_Status(ch->path,&info)) _Today(&info);
    }
    _Describe(c,ch->path,&info,_Unit(ch),false,!ch->isBinary);
}

// *******************************************************************************************
//
//                                         DIRECTORY
//
// *******************************************************************************************

static void _Add(TEXT *t,const char *line) {
    const int n = strlen(line);
    if (t->length + n > t->size) {
        const int size = (t->length + n) * 2 + BLOCK;
        char *text = realloc(t->text,size);
        if (text == NULL) return;
        t->text = text;t->size = size;
    }
    memcpy(t->text + t->length,line,n);
    t->length += n;
}

static int _ByName(const void *a,const void *b) { return strcasecmp(((const FSOBJECTINFO *)a)->name,((const FSOBJECTINFO *)b)->name); }

/**
 * @brief      What is in a directory, by name. The caller frees it.
 */
static FSOBJECTINFO *_List(const char *path,int *count) {
    char name[PATH_SIZE];
    FSOBJECTINFO *list = NULL;
    int size = 0;
    int32_t error;
    *count = 0;
    if (!_ToStorage(path,name)) return NULL;
    const int32_t h = FSOpenDirectory(name);
    if (h < 0) return NULL;
    while (true) {
        if (*count == size) {
            FSOBJECTINFO *more = realloc(list,(size += 32) * sizeof(FSOBJECTINFO));
            if (more == NULL) break;
            list = more;
        }
        error = FSReadDirectory(h,list + *count);
        if (error == FSERR_BADNAME) continue;
        if (error < 0) break;
        const FSOBJECTINFO *info = list + *count;
        if (strcmp(info->name,".") != 0 && strcmp(info->name,"..") != 0 && !info->isHidden) (*count)++;
    }
    FSCloseDirectory(h);
    if (*count != 0) qsort(list,*count,sizeof(FSOBJECTINFO),_ByName);
    return list;
}

/**
 * @brief      COPY-FILE goes by this. Looking in each would take too long, so it is only by name.
 */
static bool _IsBinary(const char *name) {
    static const char *types[] = { ".qfasl",".mcr",".bin",".img",NULL };
    const char *type = strrchr(name,'.');
    for (int i = 0;type != NULL && types[i] != NULL;i++) if (strcasecmp(type,types[i]) == 0) return true;
    return false;
}

static void _AddFile(TEXT *t,const char *path,const FSOBJECTINFO *info,bool isFast) {
    char text[PATH_SIZE + 160],date[32];
    _Date(info,date);
    _Add(t,path);_Add(t,NEWLINE);
    if (!isFast) {
        sprintf(text,"CREATION-DATE %s" NEWLINE,date);_Add(t,text);
        if (info->isDirectory) _Add(t,"DIRECTORY T" NEWLINE);
        else {
            const bool isBinary = _IsBinary(info->name);
            sprintf(text,"LENGTH-IN-BYTES %u" NEWLINE "BYTE-SIZE %d" NEWLINE "LENGTH-IN-BLOCKS %u" NEWLINE "CHARACTERS %s" NEWLINE,(unsigned)info->size / (isBinary ? 2 : 1),
                         isBinary ? 16 : 8,(unsigned)((info->size + BLOCK - 1) / BLOCK),isBinary ? "NIL" : "T");
            _Add(t,text);
        }
    }
    _Add(t,NEWLINE);
}

/**
 * @brief      Add all that match. Any part of the pattern can have a * in it, and *.* is everything, as Lisp means that.
 */
static void _Search(TEXT *t,const char *directory,const char *pattern,bool isFast,bool isDirectories,int depth) {
    char part[FS_MAXFILENAMESIZE + 2],path[PATH_SIZE];
    pattern += strspn(pattern,"/");
    const int n = strcspn(pattern,"/");
    snprintf(part,sizeof(part),"%.*s",n,pattern);
    const bool isLast = pattern[n] == '\0' || (isDirectories && pattern[n + 1] == '\0');
    if (n == 0 || strcmp(part,"*.*") == 0) strcpy(part,"*");
    int count;
    FSOBJECTINFO *list = _List(directory,&count);
    for (int i = 0;i < count;i++) {
        if (!TXTMatches(part,list[i].name) || strlen(directory) + strlen(list[i].name) + 2 > FS_MAXFILENAMESIZE) continue;
        snprintf(path,sizeof(path),"%s%s%s",directory,list[i].name,(!isLast || isDirectories) ? "/" : "");
        if (!isLast) { if (list[i].isDirectory && depth < MOST_DEPTH) _Search(t,path,pattern + n,isFast,isDirectories,depth + 1); }
        else if (!isDirectories || list[i].isDirectory) _AddFile(t,path,list + i,isFast);
    }
    free(list);
}

static void _DirectoryCommand(COMMAND *c) {
    char path[PATH_SIZE],directory[PATH_SIZE],text[160];
    CHANNEL *ch = c->channel;
    FSOBJECTINFO info;
    TEXT t = { NULL,0,0 };
    if (ch == NULL || ch != &c->data->in) { _Error(c,"UFH","It needs something to read with");return; }
    if (!_GetPath(c,0,path)) { _Error(c,"IPS","That name can't be used");return; }
    _Directory(path,directory);
    if (strchr(directory,'*') == NULL && (!_Status(directory,&info) || !info.isDirectory)) { _Error(c,"DNF","Directory not found");return; }
    const unsigned space = FSFreeSpace();
    sprintf(text,NEWLINE "DISK-SPACE-DESCRIPTION %uK free" NEWLINE "BLOCK-SIZE %d" NEWLINE NEWLINE,space,BLOCK);
    _Add(&t,text);
    _Search(&t,"/",path,_Has(c,"FAST"),_Has(c,"DIRECTORIES-ONLY"),0);
    if (t.text == NULL) { _Error(c,"NER","There isn't enough memory");return; }
    ch->text = t.text;ch->textSize = t.length;ch->textAt = 0;ch->file = -1;
    ch->isOpen = true;ch->isWriting = ch->isEnded = ch->hasFailed = ch->isDeleted = ch->isBinary = false;
    strcpy(ch->path,path);
    _Answer(c,c->name);
}

// *******************************************************************************************
//
//                                      The other commands
//
// *******************************************************************************************

static void _Login(COMMAND *c) {
    char text[CHA_MOST_DATA];
    snprintf(user,sizeof(user),"%.*s",(int)strcspn(c->options," "),c->options);
    for (char *p = user;*p != '\0';p++) if (*p == '"' || *p == '/' || (uint8_t)*p < ' ') *p = '-';
    FSCreateDirectory("/software"),FSCreateDirectory("/software/cadr");FSCreateDirectory(CHA_ROOT);
    snprintf(text,sizeof(text),"LOGIN %s /" NEWLINE "%s" NEWLINE,user,user);
    _Answer(c,text);
}

static void _DataConnection(COMMAND *c) {                                           // LISP is waiting for one that is called what it calls its output
    char *out = c->options + strcspn(c->options," ");
    if (*out != '\0') *out++ = '\0';
    DATA *d = NULL;
    for (int i = 0;i < DATAS && d == NULL;i++) if (!datas[i].isUsed) d = datas + i;
    if (*out == '\0' || strlen(out) >= HANDLE_SIZE || strlen(c->options) >= HANDLE_SIZE) { _Error(c,"IRF","It needs two names");return; }
    if (d == NULL) { _Error(c,"NER","Too many data connections");return; }
    memset(d,0,sizeof(DATA));
    d->control = c->control;d->in.file = d->out.file = -1;
    strcpy(d->in.handle,c->options);strcpy(d->out.handle,out);snprintf(d->tid,sizeof(d->tid),"%s",c->tid);
    d->connection = NCPOpen(out,&dataService,d);
    if (d->connection == NULL) { _Error(c,"NER","Too many connections");return; }
    d->isUsed = true;                                                               // It is answered when Lisp has
}

static void _Ready(CONNECTION *c) {
    DATA *d = NCPGetOwner(c);
    _Say(d->control,OP_DAT,d->tid,"","DATA-CONNECTION");
}

static void _UndataConnection(COMMAND *c) {
    if (c->data != NULL) { NCPClose(c->data->connection,"Done");_Forget(c->data); }
    _Answer(c,c->name);
}

static void _FilePosition(COMMAND *c) {
    CHANNEL *ch = c->channel;
    if (ch == NULL || !ch->isOpen || ch->isWriting) { _Error(c,"IFH","Only a file that is read can do that");return; }
    const char *size = c->options;
    int unit = _Unit(ch);
    if (strcasecmp(c->name,"SET-BYTE-SIZE") == 0) {                                 // New size, position in the old
        const int n = atoi(size);
        if (n < 1 || n > 16) { _Error(c,"IBS","A byte is 1 to 16 bits");return; }
        ch->byteSize = n;size += strcspn(size," ");
    }
    const uint32_t at = strtoul(size,NULL,10) * unit;
    if (ch->file < 0) ch->textAt = (at < (uint32_t)ch->textSize) ? at : ch->textSize;
    else if (at > (uint32_t)FSSize(ch->file) || FSSeek(ch->file,at) < 0) { _Error(c,"FOR","That is after its end");return; }
    ch->marks++;ch->isEnded = false;
    _Answer(c,c->name);
}

static void _SetByteSize(COMMAND *c) {
    CHANNEL *ch = c->channel;
    if (ch == NULL || !ch->isOpen || !ch->isBinary) { _Error(c,"ISC","Only a binary file can do that");return; }
    if (!ch->isWriting) { _FilePosition(c);return; }
    const int n = atoi(c->options);
    if (n < 1 || n > 16) { _Error(c,"IBS","A byte is 1 to 16 bits");return; }
    ch->byteSize = n;
    _Answer(c,c->name);
}

static void _Delete(COMMAND *c) {
    char path[PATH_SIZE],name[PATH_SIZE];
    FSOBJECTINFO info;
    if (c->channel != NULL) {
        if (!c->channel->isOpen) { _Error(c,"CNO","It isn't open");return; }
        c->channel->isDeleted = true;
    } else {
        if (!_GetPath(c,0,path) || !_ToStorage(path,name) || strcmp(name,CHA_ROOT) == 0) { _Error(c,"IPS","That name can't be used");return; }
        if (!_Status(path,&info)) { _Error(c,"FNF","File not found");return; }
        const int32_t error = FSRemove(name);
        if (error == FSERR_DENIED) { _Error(c,"DNE","The directory isn't empty");return; }
        if (error < 0) { _StorageError(c,error);return; }
    }
    _Answer(c,"DELETE");
}

static void _Rename(COMMAND *c) {
    char path[PATH_SIZE],name[PATH_SIZE],newPath[PATH_SIZE],newName[PATH_SIZE],directory[PATH_SIZE],text[CHA_MOST_DATA];
    FSOBJECTINFO info;
    CHANNEL *ch = c->channel;
    if (!_GetPath(c,(ch != NULL) ? 0 : 1,newPath) || !_ToStorage(newPath,newName)) { _Error(c,"IPS","That name can't be used");return; }
    _Directory(newPath,directory);
    if (!_Status(directory,&info) || !info.isDirectory) { _Error(c,"DNF","Directory not found");return; }
    if (_Status(newPath,&info)) { _Error(c,"REF","There is one of that name");return; }
    if (ch != NULL && ch->isWriting && ch->isNew) {      // It will be, when it is closed
        strcpy(ch->path,newPath);
    } else {
        if (ch != NULL) { _Error(c,"NAV","It is open");return; }
        if (!_GetPath(c,0,path) || !_ToStorage(path,name) || !_Status(path,&info)) { _Error(c,"FNF","File not found");return; }
        const int32_t error = FSRename(name,newName);
        if (error < 0) { _StorageError(c,error);return; }
    }
    snprintf(text,sizeof(text),"RENAME" NEWLINE "%s" NEWLINE,newPath);
    _Answer(c,text);
}

static void _CreateDirectory(COMMAND *c) {
    char path[PATH_SIZE],name[PATH_SIZE];
    FSOBJECTINFO info;
    char given[PATH_SIZE];                                                          // Lisp puts a file's name on the end
    if (!_GetPath(c,0,given)) { _Error(c,"IPS","That name can't be used");return; }
    _Directory(given,path);
    if (!_ToStorage(path,name)) { _Error(c,"IPS","That name can't be used");return; }
    if (_Status(path,&info)) { _Error(c,"DAE","It is there already");return; }
    const int32_t error = FSCreateDirectory(name);
    if (error < 0) { _Error(c,"CCD","It can't be made");return; }
    _Answer(c,"CREATE-DIRECTORY 1");
}

/**
 * @brief      Finish a name that has been begun, from what there is, and the type that is expected.
 */
static void _Complete(COMMAND *c) {
    char usual[PATH_SIZE],directory[PATH_SIZE],given[PATH_SIZE],best[PATH_SIZE] = "",text[CHA_MOST_DATA];
    const char *typed = (c->lines[1] != NULL) ? c->lines[1] : "",*status = "NIL";
    if (!_GetPath(c,0,usual)) strcpy(usual,"/");
    while (*typed == ' ') typed++;
    if (strlen(typed) + strlen(usual) + 8 > FS_MAXFILENAMESIZE) { _Error(c,"IPS","That name is too long");return; }
    const char *type = strrchr(usual,'.');
    if (type == NULL || strchr(type,'/') != NULL || strchr(type,'*') != NULL) type = "";
    _Directory(usual,directory);
    snprintf(given,sizeof(given),"%s%s",(*typed == '/') ? "" : directory,typed);
    _Directory(given,directory);
    const char *name = given + strlen(directory);
    const int length = strlen(name);
    int count,matches = 0;
    bool isDirectory = false;
    FSOBJECTINFO *list = _List(directory,&count);
    for (int i = 0;i < count;i++) {
        const FSOBJECTINFO *info = list + i;
        if (strncasecmp(info->name,name,length) != 0) continue;
        const bool isWhole = info->name[length] == '\0' || (length > 0 && *type != '\0' && strcasecmp(info->name + length,type) == 0);
        if (isWhole || matches == 0) snprintf(best,sizeof(best),"%s",info->name);
        isDirectory = info->isDirectory;
        if (isWhole) { matches = 1;break; }
        int same = 0;
        while (best[same] != '\0' && tolower((uint8_t)best[same]) == tolower((uint8_t)info->name[same])) same++;
        best[same] = '\0';matches++;
    }
    free(list);
    if (matches == 0) {
        const bool isTyped = strchr(name,'.') != NULL || length == 0;
        snprintf(best,sizeof(best),"%s%s",name,isTyped ? "" : type);
        if (_Has(c,"NEW-OK") && length != 0) status = "NEW";
    } else if (matches == 1) {
        if (isDirectory) strcat(best,"/"); else status = "OLD";
    }
    snprintf(text,sizeof(text),"COMPLETE %s" NEWLINE "%s%s" NEWLINE,status,directory,best);
    _Answer(c,text);
}

static void _Accept(COMMAND *c) { _Answer(c,c->name); }                             // Nothing to do. (The storage has nowhere for an author)

static void _Expunge(COMMAND *c) { _Answer(c,"EXPUNGE 0"); }

static void _CloseCommand(COMMAND *c) {
    if (c->channel == NULL) _Error(c,"UFH","There is no such file");
    else _Close(c);
}

// *******************************************************************************************
//
//                                     What Lisp sends
//
// *******************************************************************************************

static const struct { const char *name;void (*function)(COMMAND *c); } commands[] = {
    { "LOGIN",_Login },{ "DATA-CONNECTION",_DataConnection },{ "UNDATA-CONNECTION",_UndataConnection },
    { "OPEN",_Open },{ "CLOSE",_CloseCommand },{ "FILEPOS",_FilePosition },{ "SET-BYTE-SIZE",_SetByteSize },
    { "DIRECTORY",_DirectoryCommand },{ "COMPLETE",_Complete },{ "DELETE",_Delete },{ "RENAME",_Rename },
    { "CREATE-DIRECTORY",_CreateDirectory },{ "EXPUNGE",_Expunge },{ "CHANGE-PROPERTIES",_Accept },
    { "CONTINUE",_Accept },{ "CWD",_Accept },{ "ACCESS",_Accept }
};

static char *_Word(char **p) {                                                      // Up to the next space
    char *word = *p;
    *p += strcspn(*p," ");
    if (**p != '\0') *(*p)++ = '\0';
    return word;
}

static void _Command(CONNECTION *control,char *text) {
    COMMAND c = { .control = control };
    char *rest = strchr(text,NEWLINE[0]);
    if (rest != NULL) *rest++ = '\0';
    for (int i = 0;i < LINES && rest != NULL && *rest != '\0';i++) {
        c.lines[i] = rest;
        rest = strchr(rest,NEWLINE[0]);
        if (rest != NULL) *rest++ = '\0';
    }
    c.tid = _Word(&text);c.handle = _Word(&text);c.name = _Word(&text);c.options = text;
    for (int i = 0;i < DATAS && *c.handle != '\0';i++) {
        DATA *d = datas + i;
        if (!d->isUsed || d->control != control) continue;
        if (strcmp(d->in.handle,c.handle) == 0) { c.data = d;c.channel = &d->in; }
        if (strcmp(d->out.handle,c.handle) == 0) { c.data = d;c.channel = &d->out; }
    }
    for (int i = 0;i < (int)(sizeof(commands) / sizeof(commands[0]));i++) {
        if (strcasecmp(commands[i].name,c.name) != 0) continue;
        if (*c.handle != '\0' && c.channel == NULL) _Error(&c,"UFH","There is no such file");
        else if (!STGIsAvailable() && i > 1) _StorageError(&c,FSERR_STORAGE);
        else commands[i].function(&c);
        return;
    }
    _Error(&c,"UKC","That isn't done here");
}

static void _Opened(CONNECTION *c) { NCPSetOwner(c,NULL); }                         // A command connection has no owner

static void _Packet(CONNECTION *c,PACKET *p) {
    DATA *d = NCPGetOwner(c);
    if (d == NULL) { if (p->opcode == OP_DAT) _Command(c,(char *)p->data); }
    else if (p->opcode == OP_DAT || p->opcode == OP_BINARY) _Write(d,p);
    else if (p->opcode == OP_SYNC) d->out.isDraining = false;
}

static void _Closed(CONNECTION *c) {
    DATA *d = NCPGetOwner(c);
    if (d != NULL) { _Forget(d);return; }
    for (int i = 0;i < DATAS;i++) if (datas[i].isUsed && datas[i].control == c) { NCPClose(datas[i].connection,"Done");_Forget(datas + i); }
}
