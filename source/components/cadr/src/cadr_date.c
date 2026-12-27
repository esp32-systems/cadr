// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      cadr_date.c
//      Purpose :   The date and time that Lisp is told.
//      Date :      27th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      The board's clock is set from the network, so without one it isn't known, and Lisp asks. A date that was given goes on
//      with the machine's own time, so it is the same each time that it is run.
//

#include <stdio.h>
#include <string.h>
#include <time.h>
#include "cadr_module.h"

#define KNOWN_FROM      (2020)                                                      // Before this, nobody has set the clock

enum { DATE_NOW,DATE_NONE,DATE_FROM };

static int which = DATE_NOW;
static int64_t from = 0;

static int64_t _Seconds(int year,int month,int day,int hour,int minute,int second) { // Since 1900. Month is 1-12
    static const int before[12] = { 0,31,59,90,120,151,181,212,243,273,304,334 };
    const int y = year - 1,leaps = (y / 4 - y / 100 + y / 400) - (1899 / 4 - 1899 / 100 + 1899 / 400);
    const bool isLeap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    const int64_t days = (int64_t)(year - 1900) * 365 + leaps + before[month - 1] + (month > 2 && isLeap ? 1 : 0) + day - 1;
    return ((days * 24 + hour) * 60 + minute) * 60 + second;
}

bool DATSet(const char *text) {
    int year,month,day,hour = 0,minute = 0;
    if (strcmp(text,"now") == 0) { which = DATE_NOW;return true; }
    if (strcmp(text,"none") == 0) { which = DATE_NONE;return true; }
    if (sscanf(text,"%d-%d-%dT%d:%d",&year,&month,&day,&hour,&minute) < 3) return false;
    if (year < 1901 || year > 2035 || month < 1 || month > 12 || day < 1 || day > 31 || hour < 0 || hour > 23 || minute < 0 || minute > 59) return false;
    from = _Seconds(year,month,day,hour,minute,0);which = DATE_FROM;
    return true;
}

int64_t DATGet(void) {
    if (which == DATE_NONE) return -1;
    if (which == DATE_FROM) return from + MCHGetTime() / 1000000;
    const time_t now = time(NULL);
    const struct tm *t = localtime(&now);
    if (t == NULL || t->tm_year + 1900 < KNOWN_FROM) return -1;
    return _Seconds(t->tm_year + 1900,t->tm_mon + 1,t->tm_mday,t->tm_hour,t->tm_min,t->tm_sec);
}
