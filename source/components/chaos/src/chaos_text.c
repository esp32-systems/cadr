// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      chaos_text.c
//      Purpose :   The FILE service's characters, and matching names.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      Lisp's characters above 0200 are its keys : Return is 0215 and Tab is 0211. Those below 040 are symbols. In a file
//      an ordinary newline and tab are what the PC has, and the others have 0177 before them. (sys/doc/chfile.text)
//

#include <ctype.h>
#include "chaos_module_local.h"

#define QUOTE           (0177)
#define NEWLINE         (0215)

int TXTToLisp(const uint8_t *from,int size,bool atEnd,uint8_t *to,int room,int *used,bool isSuper) {
    int i = 0,n = 0;
    while (i < size && n < room) {
        const uint8_t c = from[i];
        const bool isPair = c == '\r' || (c == QUOTE && !isSuper);
        if (isPair && i + 1 >= size && !atEnd) break;                               // What comes next matters
        i++;
        if (c == QUOTE && !isSuper && i < size) {
            const uint8_t q = from[i++];
            to[n++] = (q == QUOTE || (q >= 010 && q <= 015 && q != 013)) ? q : q | 0200;
        } else if (c == '\r') {
            if (i < size && from[i] == '\n') i++;
            to[n++] = NEWLINE;
        } else if (c == '\n') to[n++] = NEWLINE;
        else to[n++] = (c == 010 || c == 011 || c == 014) ? c | 0200 : c;
    }
    *used = i;
    return n;
}

int TXTFromLisp(const uint8_t *from,int size,uint8_t *to,bool isSuper) {
    int n = 0;
    for (int i = 0;i < size;i++) {
        const uint8_t c = from[i];
        if (c == NEWLINE) to[n++] = '\n';
        else if (c == 0210 || c == 0211 || c == 0214) to[n++] = c & 0177;
        else if (isSuper || c == 0212 || c == 0377) to[n++] = c;                    // (These have no other way)
        else if (c == QUOTE || (c >= 010 && c <= 015 && c != 013)) { to[n++] = QUOTE;to[n++] = c; }
        else if (c >= 0200) { to[n++] = QUOTE;to[n++] = c & 0177; }
        else to[n++] = c;
    }
    return n;
}

bool TXTMatches(const char *pattern,const char *name) {
    while (*pattern != '\0' && *pattern != '*') {
        if (tolower((uint8_t)*pattern) != tolower((uint8_t)*name)) return false;
        pattern++;name++;
    }
    if (*pattern == '\0') return *name == '\0';
    while (*pattern == '*') pattern++;
    for (;;name++) {
        if (TXTMatches(pattern,name)) return true;
        if (*name == '\0') return false;
    }
}
