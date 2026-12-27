// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaostest.c
//      Purpose :   Test of the Chaosnet, as Lisp uses it, without Lisp.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <unistd.h>
#include <sys/stat.h>
#include "storage_module.h"
#include "chaos_module.h"

#ifndef ROOT
#error "The Makefile says where ROOT is : it is emptied"
#endif
#define NEWLINE         "\215"

static int checks = 0,failures = 0;
static int64_t date = -1;
static FILE *files[16];
static DIR *directories[16];

// *******************************************************************************************
//
//                              Enough of the storage, for one directory
//
// *******************************************************************************************

static const char *_Real(const char *name) { static char s[4][300];static int n = 0;n = (n + 1) % 4;snprintf(s[n],300,ROOT "%s",name);return s[n]; }
bool STGIsAvailable(void) { return true; }
int32_t FSStatus(char *name,FSOBJECTINFO *info) {
    struct stat s;
    if (stat(_Real(name),&s) != 0) return FSERR_EXIST;
    memset(info,0,sizeof(*info));
    info->isDirectory = S_ISDIR(s.st_mode);info->size = s.st_size;info->date = (6 << 9) | (12 << 5) | 27;info->time = 14 << 11;
    snprintf(info->name,sizeof(info->name),"%s",strrchr(name,'/') + 1);
    return 0;
}
int32_t FSOpenMode(char *name,int mode) {
    for (int i = 0;i < 16;i++) if (files[i] == NULL) {
        files[i] = fopen(_Real(name),(mode & FSMODE_CREATE) ? "w+b" : (mode & FSMODE_WRITE) ? "r+b" : "rb");
        return (files[i] == NULL) ? FSERR_EXIST : i;
    }
    return FSERR_TOOMANY;
}
int32_t FSRead(int32_t h,void *data,uint32_t size) { return fread(data,1,size,files[h]); }
int32_t FSWrite(int32_t h,void *data,uint32_t size) { return fwrite(data,1,size,files[h]); }
int32_t FSSeek(int32_t h,uint32_t at) { return fseek(files[h],at,SEEK_SET); }
int32_t FSTell(int32_t h) { return ftell(files[h]); }
int32_t FSClose(int32_t h) { fclose(files[h]);files[h] = NULL;return 0; }
int32_t FSSize(int32_t h) { struct stat s;fflush(files[h]);fstat(fileno(files[h]),&s);return s.st_size; }
int32_t FSRemove(char *name) { return (remove(_Real(name)) == 0) ? 0 : FSERR_DENIED; }
int32_t FSDelete(char *name) { return FSRemove(name); }
int32_t FSRename(char *from,char *to) { return (rename(_Real(from),_Real(to)) == 0) ? 0 : FSERR_EXIST; }
int32_t FSCreateDirectory(char *name) { mkdir(_Real(name),0755);return 0; }
uint32_t FSFreeSpace(void) { return 1234; }
int32_t FSOpenDirectory(char *name) { directories[0] = opendir(_Real(name));return (directories[0] == NULL) ? FSERR_EXIST : 0; }
static char listed[4000];
int32_t FSReadDirectory(int32_t h,FSOBJECTINFO *info) {
    const struct dirent *d = readdir(directories[0]);
    if (d == NULL) return FSERR_EOF;
    memset(info,0,sizeof(*info));
    info->isDirectory = d->d_type == DT_DIR;snprintf(info->name,sizeof(info->name),"%.*s",FS_MAXFILENAMESIZE,d->d_name);
    return 0;
}
int32_t FSCloseDirectory(int32_t h) { closedir(directories[0]);return 0; }

// *******************************************************************************************
//
//                              Lisp's side : its interface's registers
//
// *******************************************************************************************

typedef struct { int opcode,to,toIndex,from,fromIndex,number,ack,length;char text[500]; } GOT;

static int64_t _Date(void) { return date; }

static void _Check(const char *what,int got,int expected) {
    checks++;
    if (got != expected) { failures++;printf("FAIL %s : got %o expected %o\n",what,got,expected); }
}
static void _CheckText(const char *what,const char *got,const char *expected) {
    checks++;
    if (strstr(got,expected) == NULL) { failures++;printf("FAIL %s : got \"%s\" expected \"%s\"\n",what,got,expected); }
}

static void _Put(int opcode,int toIndex,int fromIndex,int number,int ack,const void *data,int length) {
    const uint8_t *p = data;
    const int header[8] = { opcode << 8,length,CHA_SERVER,toIndex,CHA_LISP,fromIndex,number,ack };
    for (int i = 0;i < 8;i++) CHAWrite(2,header[i]);
    for (int i = 0;i < length;i += 2) CHAWrite(2,p[i] | ((i + 1 < length) ? p[i + 1] << 8 : 0));
    CHAWrite(2,CHA_SERVER);
    CHARead(012);
}
static void _Say(int opcode,int toIndex,int fromIndex,int number,int ack,const char *text) { _Put(opcode,toIndex,fromIndex,number,ack,text,strlen(text)); }

static bool _Get(GOT *g) {                                                          // false : there isn't one
    memset(g,0,sizeof(*g));
    if ((CHARead(0) & 0100000) == 0) return false;
    const int words = (CHARead(6) + 1) / 16;
    int w[300];
    for (int i = 0;i < words;i++) w[i] = CHARead(4);
    *g = (GOT){ w[0] >> 8,w[2],w[3],w[4],w[5],w[6],w[7],w[1] & 07777 };
    for (int i = 0;i < g->length;i++) g->text[i] = w[8 + i / 2] >> ((i & 1) * 8);
    _Check("the words after it",(w[words - 3] == CHA_LISP) + (w[words - 2] == CHA_SERVER) + (w[words - 1] == 0),3);
    _Check("the length",words,8 + (g->length + 1) / 2 + 3);
    CHAWrite(0,010);
    return true;
}

static int control,controlNumber,controlAck,data,dataNumber,dataAck;

static void _Command(const char *text,GOT *g) {                                     // and the answer
    _Say(0200,control,01001,++controlNumber,controlAck,text);
    do if (!_Get(g)) return; while (g->toIndex != 01001 || g->opcode == 7);
    controlAck = g->number;
}

static bool _GetData(GOT *g) {                                                      // Say that each has been read
    do if (!_Get(g)) return false; while (g->toIndex != 01002 || g->opcode == 7);
    dataAck = g->number;
    const uint8_t receipt[4] = { dataAck & 0xFF,dataAck >> 8,5,0 };
    _Put(7,data,01002,dataNumber,dataAck,receipt,4);
    return true;
}

int main(void) {
    static const CHAHOST host = { _Date };
    GOT g;
    if (system("rm -rf " ROOT " && mkdir -p " ROOT) != 0) return 1;
    CHAInitialise(&host);CHAReset();
    _Check("it is ready",CHARead(0),0200);
    _Check("its address",CHARead(2),CHA_LISP);
    _Check("no interrupt",CHAInterrupt(),0);
    CHAWrite(0,040);
    _Check("ready to send",CHAInterrupt(),0270);
    CHAWrite(0,020);
    _Check("nothing has come",CHAInterrupt(),0);
    //
    //      The time, which has no answer if it isn't known. 1986-12-27 14:00, and 1986-07-04, which is summer
    //
    _Say(1,0,0777,1,0,"TIME");
    _Check("no time",_Get(&g),false);
    date = 2745064800ll;
    _Say(1,0,0777,1,0,"TIME");
    _Check("an interrupt",CHAInterrupt(),0270);
    _Check("the time",_Get(&g) && g.opcode == 5 && g.toIndex == 0777 && g.length == 4,true);
    _Check("5 hours more",(int)(*(uint32_t *)g.text - date),5 * 3600);
    date = 2745064800ll - 176 * 86400;
    _Say(1,0,0777,1,0,"TIME");_Get(&g);
    _Check("4 in summer",(int)(*(uint32_t *)g.text - date),4 * 3600);
    _Say(1,0,0777,1,0,"STATUS");_Get(&g);
    _CheckText("who it is",g.text,"MIT-OZ");
    _Say(1,0,0777,1,0,"NAME");_Get(&g);
    _Check("nothing else",g.opcode,3);
    _Say(0200,0505,0777,9,0,"What ?");_Get(&g);
    _Check("no such connection",g.opcode,011);
    //
    //      Commands
    //
    _Say(1,0,01001,0177776,0,"FILE 1");_Get(&g);
    _Check("opened",g.opcode,2);
    control = g.fromIndex;controlAck = g.number;controlNumber = 0177776;
    const uint8_t receipt[4] = { controlAck,0,5,0 };
    _Put(7,control,01001,controlNumber,controlAck,receipt,4);
    _Command("T1  LOGIN LISPM X ",&g);
    _CheckText("login",g.text,"T1  LOGIN LISPM /" NEWLINE "LISPM" NEWLINE);
    _Say(0200,control,01001,controlNumber,controlAck,"T1  LOGIN LISPM X ");_Get(&g);
    _Check("the same again is only acknowledged",g.opcode,7);
    _Check("and once",_Get(&g),false);
    _Put(6,control,01001,controlNumber,controlAck,"",0);_Get(&g);
    _Check("asked how it is",g.opcode,7);
    _Command("T2  FROB",&g);
    _CheckText("unknown",g.text,"T2  ERROR UKC F ");
    _Say(0200,control,01001,++controlNumber,controlAck,"T3  DATA-CONNECTION I1 O1");
    while (_Get(&g) && g.opcode != 1) {}
    _CheckText("it asks for the other",g.text,"O1");
    data = g.fromIndex;dataAck = g.number;dataNumber = 1;
    const uint8_t open[4] = { dataAck,0,5,0 };
    _Put(2,data,01002,dataNumber,dataAck,open,4);
    while (_Get(&g) && g.opcode != 0200) {}
    controlAck = g.number;
    _CheckText("and then answers",g.text,"T3  DATA-CONNECTION");
    //
    //      Writing, and reading
    //
    _Command("T4 O1 OPEN WRITE CHARACTER" NEWLINE "/one.text" NEWLINE,&g);
    _CheckText("open",g.text,"T4 O1 OPEN 12/27/86 14:00:00 0 NIL T \"LISPM\"" NEWLINE "/one.text" NEWLINE);
    _Check("it is open",CHAFilesOpen(),1);
    _Say(0200,data,01002,++dataNumber,dataAck,"Hello" NEWLINE "\211a tab\010");
    _Say(014,data,01002,++dataNumber,dataAck,"");
    while (_Get(&g)) if (g.toIndex == 01002) _Check("acknowledged",g.opcode,7);
    _Command("T5 O1 CLOSE",&g);
    _CheckText("closed",g.text,"T5 O1 CLOSE 12/27/86 14:00:00 14 14" NEWLINE "/one.text");
    _Say(0201,data,01002,++dataNumber,dataAck,"");
    while (_Get(&g)) {}
    char text[64] = "";
    FILE *f = fopen(ROOT CHA_ROOT "/one.text","rb");
    if (f != NULL) { if (fread(text,1,63,f) == 0) text[0] = '\0';fclose(f); }
    _Check("what is in it",strcmp(text,"Hello\n\ta tab\177\010"),0);
    _Command("T6 I1 OPEN READ CHARACTER" NEWLINE "/ONE.TEXT" NEWLINE,&g);
    _CheckText("capitals don't matter",g.text,"T6 I1 OPEN 12/27/86 14:00:00 14 NIL T");
    _GetData(&g);
    _Check("read",strcmp(g.text,"Hello" NEWLINE "\211a tab\010"),0);
    _GetData(&g);
    _Check("its end",g.opcode,014);
    _Command("T7 I1 FILEPOS 2",&g);
    _CheckText("move",g.text,"T7 I1 FILEPOS");
    _GetData(&g);_Check("a mark",g.opcode,0201);
    _GetData(&g);_CheckText("from there",g.text,"llo");
    _GetData(&g);
    _Command("T8 I1 CLOSE",&g);
    _GetData(&g);_Check("a mark when it is closed",g.opcode,0201);
    //
    //      One that is given up, a big one, and binary
    //
    _Command("T9 O1 OPEN WRITE CHARACTER" NEWLINE "/one.text" NEWLINE,&g);
    _Say(0200,data,01002,++dataNumber,dataAck,"Not this");
    _Command("T10 O1 DELETE",&g);_Command("T11 O1 CLOSE",&g);
    _Say(0201,data,01002,++dataNumber,dataAck,"");
    while (_Get(&g)) {}
    _Command("T12  OPEN PROBE CHARACTER" NEWLINE "/one.text" NEWLINE,&g);
    _CheckText("the old one is still there",g.text,"T12  OPEN 12/27/86 14:00:00 14 NIL T");
    f = fopen(ROOT CHA_ROOT "/big.bin","wb");
    for (int i = 0;i < 10000;i++) fputc(i * 7,f);
    fclose(f);
    _Command("T13 I1 OPEN READ BINARY BYTE-SIZE 16" NEWLINE "/big.bin" NEWLINE,&g);
    _CheckText("words",g.text," 5000 NIL NIL");
    int total = 0,wrong = 0;
    while (_GetData(&g) && g.opcode == 0300) for (int i = 0;i < g.length;i++) if ((uint8_t)g.text[i] != (uint8_t)(total++ * 7)) wrong++;
    _Check("all of it",total,10000);_Check("and right",wrong,0);
    _Command("T14 I1 CLOSE",&g);_GetData(&g);
    //
    //      Names
    //
    _Command("T15  RENAME" NEWLINE "/one.text" NEWLINE "/two.text" NEWLINE,&g);
    _CheckText("rename",g.text,"T15  RENAME");
    _Command("T16  COMPLETE" NEWLINE "/x.text" NEWLINE "tw" NEWLINE,&g);
    _CheckText("complete",g.text,"COMPLETE OLD" NEWLINE "/two.text");
    _Command("T17  COMPLETE NEW-OK" NEWLINE "/x.text" NEWLINE "zz" NEWLINE,&g);
    _CheckText("complete a new one",g.text,"COMPLETE NEW" NEWLINE "/zz.text");
    _Command("T18 I1 DIRECTORY" NEWLINE "/*.*" NEWLINE,&g);
    while (_GetData(&g) && g.opcode == 0200) strcat(listed,g.text);
    _CheckText("a list",listed,NEWLINE "DISK-SPACE-DESCRIPTION 1234K free");
    _CheckText("with it",listed,NEWLINE NEWLINE "/big.bin" NEWLINE);
    _Command("T19 I1 CLOSE",&g);_GetData(&g);
    _Command("T20  DELETE" NEWLINE "/two.text" NEWLINE,&g);
    _CheckText("delete",g.text,"T20  DELETE");
    _Command("T21 I1 OPEN READ CHARACTER" NEWLINE "/two.text" NEWLINE,&g);
    _CheckText("gone",g.text,"T21 I1 ERROR FNF F ");
    _Command("T22 I1 OPEN READ CHARACTER" NEWLINE "/../../secret" NEWLINE,&g);
    _CheckText("not outside",g.text,"ERROR IPS F ");
    //
    //      Lisp stops in the middle
    //
    _Command("T23 O1 OPEN WRITE CHARACTER" NEWLINE "/half" NEWLINE,&g);
    _Say(3,control,01001,++controlNumber,controlAck,"Gone");
    _Check("nothing is open",CHAFilesOpen(),0);
    _Check("nothing is left",access(ROOT CHA_ROOT "/half~new",F_OK) == 0 || access(ROOT CHA_ROOT "/half",F_OK) == 0,false);
    for (int i = 0;i < 40;i++) _Say(1,0,02000 + i,1,0,"FILE 1");
    CHAReset();
    _Check("after a reset",_Get(&g),false);
    printf("Chaosnet : %d checks, %d wrong\n",checks,failures);
    return failures != 0;
}
