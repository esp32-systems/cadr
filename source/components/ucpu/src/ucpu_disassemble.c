// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu_disassemble.c
//      Purpose :   One microinstruction as text, for the trace : the layout of
//                  scripts/udis.py, without symbols (addresses in octal).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <stdio.h>
#include <string.h>
#include "common_module.h"
#include "ucpu_module.h"

#define F(top,bottom)   ((unsigned)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))

static const char *boolean[16] = { "setz","and","andca","setm","andcm","seta","xor","ior",
                                   "andcb","eqv","setca","orca","setcm","orcm","orcb","seto" };
static const char *conditions[8] = { "bit?","less","less-or-equal","equal","page-fault",
                                     "pf-or-int","pf-or-int-or-sb","always" };

static void _MSource(uint64_t ir,char *s) {
    const unsigned m = F(31,26);
    if (m & 0x20) sprintf(s,"f%o",m & 0x1F); else sprintf(s,"m%o",m);
}

static void _Destination(uint64_t ir,char *s) {
    if (F(25,25)) sprintf(s,"a%o",F(23,14));
    else if (F(23,19)) sprintf(s,"f%o m%o",F(23,19),F(18,14));
    else sprintf(s,"m%o",F(18,14));
}

/**
 * @brief      Disassemble one instruction.
 *
 * @param[in]  ir      The instruction
 * @param      buffer  At least 128 characters
 *
 * @return     buffer
 */
char *UCPUDisassemble(uint64_t ir,char *buffer) {
    char m[16],d[24];
    _MSource(ir,m);_Destination(ir,d);
    const unsigned a = F(41,32);
    switch(F(44,43)) {
        case 0: {
            const unsigned op = F(8,3);
            char name[16];
            if (op < 020) strcpy(name,boolean[op]);
            else if (op < 040) sprintf(name,"arith%o%s",op,F(2,2) ? "+c" : "");
            else sprintf(name,"cond%o",op);
            sprintf(buffer,"((%s) %s %s a%o) ob%d q%d",d,name,m,a,F(13,12),F(1,0));
            break;
        }
        case 3:
            sprintf(buffer,"((%s) byte%s%s l%d r%d %s a%o)",d,F(13,13) ? " mr" : "",F(12,12) ? " sr" : "",
                                                            F(9,5) + 1,F(4,0),m,a);
            break;
        case 1:
            sprintf(buffer,"(%s%s%s %s %s a%o -> %o)%s",
                    F(9,9) ? (F(8,8) ? "i-mem-write" : "popj") : (F(8,8) ? "call" : "jump"),
                    F(6,6) ? " not" : "",
                    F(5,5) ? "" : " bit",
                    F(5,5) ? conditions[F(2,0)] : "",m,a,F(25,12),F(7,7) ? "" : " xct-next");
            if (!F(5,5)) sprintf(buffer + strlen(buffer)," r%d",F(4,0));
            break;
        default:
            sprintf(buffer,"(dispatch l%d r%d %s d%o)%s%s",F(7,5),F(4,0),m,F(22,12),
                    F(24,24) ? " advance" : "",F(25,25) ? " push-own" : "");
            break;
    }
    if (F(42,42)) strcat(buffer," popj");
    if (F(11,10)) sprintf(buffer + strlen(buffer)," misc%d",F(11,10));
    return buffer;
}
