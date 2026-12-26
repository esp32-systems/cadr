// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      disassemble.c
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

#define F(top,bottom)   ((uint32_t)((ir >> (bottom)) & ((1ull << ((top) - (bottom) + 1)) - 1)))

static const char *boolean[16] = { "SETZ","AND","ANDCA","SETM","ANDCM","SETA","XOR","IOR",
                                   "ANDCB","EQV","SETCA","ORCA","SETCM","ORCM","ORCB","SETO" };
static const char *conditions[8] = { "BIT?","LESS","LESS-OR-EQUAL","EQUAL","PAGE-FAULT",
                                     "PF-OR-INT","PF-OR-INT-OR-SB","ALWAYS" };

static void _MSource(uint64_t ir,char *s) {
    uint32_t m = F(31,26);
    if (m & 0x20) sprintf(s,"F%o",m & 0x1F); else sprintf(s,"M%o",m);
}

static void _Destination(uint64_t ir,char *s) {
    if (F(25,25)) sprintf(s,"A%o",F(23,14));
    else if (F(23,19)) sprintf(s,"F%o M%o",F(23,19),F(18,14));
    else sprintf(s,"M%o",F(18,14));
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
    uint32_t a = F(41,32);
    switch(F(44,43)) {
        case 0: {
            uint32_t op = F(8,3);
            char name[16];
            if (op < 020) strcpy(name,boolean[op]);
            else if (op < 040) sprintf(name,"ARITH%o%s",op,F(2,2) ? "+C" : "");
            else sprintf(name,"COND%o",op);
            sprintf(buffer,"((%s) %s %s A%o) OB%d Q%d",d,name,m,a,F(13,12),F(1,0));
            break;
        }
        case 3:
            sprintf(buffer,"((%s) BYTE%s%s L%d R%d %s A%o)",d,F(13,13) ? " MR" : "",F(12,12) ? " SR" : "",
                                                            F(9,5) + 1,F(4,0),m,a);
            break;
        case 1:
            sprintf(buffer,"(%s%s%s %s %s A%o -> %o)%s",
                    F(9,9) ? (F(8,8) ? "I-MEM-WRITE" : "POPJ") : (F(8,8) ? "CALL" : "JUMP"),
                    F(6,6) ? " NOT" : "",
                    F(5,5) ? "" : " BIT",
                    F(5,5) ? conditions[F(2,0)] : "",m,a,F(25,12),F(7,7) ? "" : " XCT-NEXT");
            if (!F(5,5)) sprintf(buffer + strlen(buffer)," R%d",F(4,0));
            break;
        default:
            sprintf(buffer,"(DISPATCH L%d R%d %s D%o)%s%s",F(7,5),F(4,0),m,F(22,12),
                    F(24,24) ? " ADVANCE" : "",F(25,25) ? " PUSH-OWN" : "");
            break;
    }
    if (F(42,42)) strcat(buffer," POPJ");
    if (F(11,10)) sprintf(buffer + strlen(buffer)," MISC%d",F(11,10));
    return buffer;
}
