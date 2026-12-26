// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      ucpu_handlers.h
//      Purpose :   The names of the pieces of code that do microinstructions, as a list.
//      Date :      26th December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************
//
//      H(name) is one, and D(name) is two : D(ADD) is ADD, whose result goes to A or M memory, and ADD_F, for
//      a functional destination, which has something else to do as well. To add one : put it here, write it in
//      ucpu_execute.h, and choose it in ucpu_decode.c.
//

#define UC_HANDLERS(H,D) \
    H(SLOW) H(NOTHING) H(AROUND) H(POPJ) H(POPJ_IF_PLAIN) \
    H(FROM_POP) H(FROM_TOP) H(FROM_INDEX) H(FROM_SPC) H(FROM_SPC_POP) H(FROM_MAP) H(FROM_LC) \
    D(SETM) D(SETA) D(SETZ) D(ADD) D(SUB) D(ADD_1) D(SUB_1) D(AND) D(ANDCA) D(IOR) D(XOR) D(INC) D(LOADQM) D(LOADQA) D(MULTIPLY) D(DIVIDE) \
    D(LDB) D(DPB) D(DEPOSIT) D(LDB_LC) \
    H(TO_LC) H(TO_CONTROL) H(TO_TOP) H(TO_PUSH) H(TO_INDEX) H(TO_PDLINDEX) H(TO_PDLPOINTER) H(TO_SPC) \
    H(TO_OALOW) H(TO_OAHIGH) H(TO_VMA) H(TO_VMA_READ) H(TO_VMA_WRITE) H(TO_VMA_MAP) \
    H(TO_MD) H(TO_MD_READ) H(TO_MD_WRITE) H(TO_MD_MAP) \
    H(JUMP) H(JUMP_N) H(CALL) H(CALL_N) H(RETURN) H(RETURN_N) \
    H(IF_BIT) H(IF_LESS) H(IF_LESSEQUAL) H(IF_EQUAL) H(IF_FAULT) H(IF_INTERRUPT) H(IF_BREAK) \
    H(UNLESS_BIT) H(UNLESS_LESS) H(UNLESS_LESSEQUAL) H(UNLESS_EQUAL) H(UNLESS_FAULT) H(UNLESS_INTERRUPT) H(UNLESS_BREAK) \
    H(DISPATCH) H(DISPATCH_LC) H(DISPATCH_MAP)

#define UC_NAME_ONE(n)  UCH_##n,
#define UC_NAME_TWO(n)  UCH_##n,UCH_##n##_F,
enum { UC_HANDLERS(UC_NAME_ONE,UC_NAME_TWO) UCH_COUNT };
