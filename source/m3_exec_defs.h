//
//  m3_exec_defs.h
//
//  Created by Steven Massey on 5/1/19.
//  Copyright © 2019 Steven Massey. All rights reserved.
//

#ifndef m3_exec_defs_h
#define m3_exec_defs_h

#include "m3_core.h"

d_m3BeginExternC

#define m3MemData(mem)              (u8*)(((M3MemoryHeader*)(mem))+1)
#define m3MemRuntime(mem)           (((M3MemoryHeader*)(mem))->runtime)
#define m3MemInfo(mem)              (((M3MemoryHeader*)(mem))->memory)

#define d_m3BaseOpSig               pc_t _pc, m3stack_t _sp, M3MemoryHeader * _mem, m3reg_t _r0
#define d_m3BaseOpArgs              _sp, _mem, _r0
#define d_m3BaseOpAllArgs           _pc, _sp, _mem, _r0
#define d_m3BaseOpDefaultArgs       0
#define d_m3BaseClearRegisters      _r0 = 0;
#define d_m3BaseCstr                ""

#define d_m3ExpOpSig(...)           d_m3BaseOpSig, __VA_ARGS__
#define d_m3ExpOpArgs(...)          d_m3BaseOpArgs, __VA_ARGS__
#define d_m3ExpOpAllArgs(...)       d_m3BaseOpAllArgs, __VA_ARGS__
#define d_m3ExpOpDefaultArgs(...)   d_m3BaseOpDefaultArgs, __VA_ARGS__
#define d_m3ExpClearRegisters(...)  d_m3BaseClearRegisters; __VA_ARGS__

#if d_m3HasFloat
#  define d_m3OpSig                 d_m3ExpOpSig            (f64 _fp0)
#  define d_m3OpArgs                d_m3ExpOpArgs           (_fp0)
#  define d_m3OpAllArgs             d_m3ExpOpAllArgs        (_fp0)
#  define d_m3OpDefaultArgs         d_m3ExpOpDefaultArgs    (0.)
#  define d_m3ClearRegisters        d_m3ExpClearRegisters   (_fp0 = 0.;)
#else
#  define d_m3OpSig                 d_m3BaseOpSig
#  define d_m3OpArgs                d_m3BaseOpArgs
#  define d_m3OpAllArgs             d_m3BaseOpAllArgs
#  define d_m3OpDefaultArgs         d_m3BaseOpDefaultArgs
#  define d_m3ClearRegisters        d_m3BaseClearRegisters
#endif


#define d_m3RetSig                  static inline m3ret_t vectorcall

#if d_m3DispatchLoop

#  if (d_m3EnableOpProfiling || d_m3EnableOpTracing || d_m3HasStackSwitching)
#    error "not supported by d_m3DispatchLoop"
#  endif

// The registers of a RunCode. Operations get a pointer to this, since most of them use
// few registers, and they then all fit in the first four arguments.
//
// An operation that ends by continuing with another one fills in the first three, and
// returns the address of this. That is never a valid trap or loop ID.
typedef struct M3DispatchState {
    pc_t            pc;
    m3stack_t       sp;
    M3MemoryHeader* mem;
    m3reg_t         r0;
#  if d_m3HasFloat
    f64 fp0;
#  endif
} M3DispatchState;

#  define d_m3DispatchedOpSig       pc_t _pc, m3stack_t _sp, M3MemoryHeader* _mem, M3DispatchState* _state

typedef m3ret_t(vectorcall* IM3Operation)(d_m3DispatchedOpSig);
#  define d_m3Op(NAME)              M3_NO_UBSAN d_m3RetSig op_##NAME (d_m3DispatchedOpSig)

// The registers that aren't parameters of operations.
#  define _r0                       (_state->r0)
#  define _fp0                      (_state->fp0)

// What RunCode takes: the registers, by value.
#  if d_m3HasFloat
#    define d_m3RunSig              pc_t i_pc, m3stack_t i_sp, M3MemoryHeader* i_mem, m3reg_t i_r0, f64 i_fp0
#    define d_m3RunArgs             i_pc, i_sp, i_mem, i_r0, i_fp0
#  else
#    define d_m3RunSig              pc_t i_pc, m3stack_t i_sp, M3MemoryHeader* i_mem, m3reg_t i_r0
#    define d_m3RunArgs             i_pc, i_sp, i_mem, i_r0
#  endif

// Runs operations until one of them returns something else than its state.
static M3_NOINLINE
m3ret_t RunCode (d_m3RunSig)
{
    M3DispatchState state;
    state.pc = i_pc;
    state.sp = i_sp;
    state.mem = i_mem;
    state.r0 = i_r0;
#  if d_m3HasFloat
    state.fp0 = i_fp0;
#  endif

    m3ret_t r;
    do {
        const pc_t pc = state.pc;
        r = ((IM3Operation)(*pc))(pc + 1, state.sp, state.mem, &state);
    } while (r == &state);

    return r;
}

// These nest, and the nested operations get a copy of the registers.
#  define nextOpImpl()              RunCode(d_m3OpAllArgs)
#  define jumpOpImpl(PC)            RunCode((pc_t)(PC), d_m3OpArgs)

#  define nextOpDirect()            jumpOpDirect(_pc)
#  define jumpOpDirect(PC)                                                     \
       do {                                                                    \
           _state->pc  = (pc_t)(PC);                                           \
           _state->sp  = _sp;                                                  \
           _state->mem = _mem;                                                 \
           return _state;                                                      \
       } while (0)

#else // d_m3DispatchLoop

#  if (d_m3EnableOpProfiling || d_m3EnableOpTracing)
typedef m3ret_t(vectorcall* IM3Operation)(d_m3OpSig, cstr_t i_operationName);
#    define d_m3Op(NAME)              M3_NO_UBSAN d_m3RetSig op_##NAME (d_m3OpSig, cstr_t i_operationName)

#    define nextOpImpl()              ((IM3Operation)(* _pc))(_pc + 1, d_m3OpArgs, __FUNCTION__)
#    define jumpOpImpl(PC)            ((IM3Operation)(*  PC))( PC + 1, d_m3OpArgs, __FUNCTION__)
#  else
typedef m3ret_t(vectorcall* IM3Operation)(d_m3OpSig);
#    define d_m3Op(NAME)              M3_NO_UBSAN d_m3RetSig op_##NAME (d_m3OpSig)

#    define nextOpImpl()              ((IM3Operation)(* _pc))(_pc + 1, d_m3OpArgs)
#    define jumpOpImpl(PC)            ((IM3Operation)(*  PC))( PC + 1, d_m3OpArgs)
#  endif

// What RunCode takes: the registers, by value.
#  define d_m3RunSig                  d_m3OpSig
#  define d_m3RunArgs                 d_m3OpAllArgs

#  define nextOpDirect()              M3_MUSTTAIL return nextOpImpl()
#  define jumpOpDirect(PC)            M3_MUSTTAIL return jumpOpImpl((pc_t)(PC))

#  if (d_m3EnableOpProfiling || d_m3EnableOpTracing)
d_m3RetSig RunCode (d_m3OpSig, cstr_t i_operationName)
#  else
d_m3RetSig RunCode (d_m3OpSig)
#  endif
{
    nextOpDirect();
}

#endif // d_m3DispatchLoop

d_m3EndExternC

#endif // m3_exec_defs_h
