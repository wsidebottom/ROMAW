/*+===================================================================
  File:      native040-ea.c

  Summary:   Instantiate a closed mapped effective-address root with invocation-local CPU state.

  Classes:   None.

  Functions: Build-time native040_ea and native040_ea_body roots.

  Origin:    Original ARDI Executor direct 68040 lowering using the maintained EA decoder.

  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: GPL-2.0-or-later */
struct Syn68kNative040EA;
register struct Syn68kNative040EA* native_ea __asm__("r12");
#include "native040-ea.h"
#include "native040-memory.h"
#include "syn68k_private.h"
#include "blockinfo.h"
#include "trap.h"

/* Headers must retain their ordinary global declarations. The maintained
   decoder below instead reads the current invocation and never a flat bus. */
#define cpu_state (*native_ea->cpu)
#define SYN68K_EA_MAPPED(context) 1
#include "ea.c"

__attribute__((used, noinline)) void native040_ea_body(void)
{
    Syn68kEAContext* context = &native_ea->context;
    native_ea->result = (Syn68kEA){.reg = -1};
    if (!native_ea->cpu || !context->memory) {
        context->error = 11;
        return;
    }
    Syn68kMMU040Memory* original = context->memory;
    Syn68kNative040MMU frame = {.memory = original, .ram = native_ea->ram};
    NativeMemory bound;
    context->memory = native040_bind_memory(&frame, &bound);
    native_ea->result =
        syn68k_effective_address(context, native_ea->code, native_ea->size, native_ea->writing, native_ea->registers);
    context->memory = original;
}

#include "exception040.h"

#define write_checked_memory syn68k_ea_write_memory
#include "movem040.h"
#undef write_checked_memory
#include "integer-store040.h"
#include "moves040.h"
#include "move16040.h"
#include "condition040.h"
#include "branch040.h"
#include "locked040.h"
#include "bounds040.h"
#include "muldiv040.h"
#include "native040-status.h"
#define load_status_register(value) rte_frame_load_status(&cpu_state, value)
#define write_checked_memory syn68k_ea_write_memory
#include "status040.h"
#undef write_checked_memory
#undef load_status_register
#define write_stack_long(context, value) syn68k_ea_write_memory(context, EM_A7, 4, value)
#include "control-address040.h"
#include "stack040.h"
#undef write_stack_long

__attribute__((used, noinline)) void native040_integer_ea_body(void)
{
    Syn68kNative040IntegerEA* packet = (Syn68kNative040IntegerEA*)native_ea;
    Syn68kEAContext* context = &native_ea->context;
    Syn68kMMU040Memory* original = context->memory;
    Syn68kNative040MMU frame = {.memory = original, .ram = native_ea->ram};
    NativeMemory bound;
    context->memory = native040_bind_memory(&frame, &bound);
    context->pc = packet->pc + 2;
    if (packet->resuming)
        context->resume_ea = &packet->resume_address;
    if (moves040_opcode(packet->opcode))
        packet->step.next = move_alternate(packet->pc, packet->opcode, context, &packet->step);
    else if (movem040_opcode(packet->opcode))
        packet->step.next = move_multiple(packet->pc, packet->opcode, context, &packet->step);
    else if ((packet->opcode & 0xffc0) == 0xf600)
        packet->step.next = move16(packet->pc, packet->opcode, context, &packet->step);
    else if ((packet->opcode & 0xff00) == 0x6100)
        packet->step.next = branch_subroutine(packet->pc, packet->opcode, context, &packet->step);
    else if (locked040_opcode(packet->opcode))
        packet->step.next = native_locked_address(packet->pc, packet->opcode, context, &packet->step);
    else if (status040_opcode(packet->opcode))
        packet->step.next = status_address(packet->pc, packet->opcode, context, &packet->step);
    else if (muldiv040_opcode(packet->opcode))
        packet->step.next = muldiv_address(packet->pc, packet->opcode, context, &packet->step);
    else if (bounds040_opcode(packet->opcode))
        packet->step.next = bounds_address(packet->pc, packet->opcode, context, &packet->step);
    else if (trapcc040_opcode(packet->opcode))
        packet->step.next = trapcc_address(packet->pc, packet->opcode, context, &packet->step);
    else if (branch040_opcode(packet->opcode))
        packet->step.next = branch_address(packet->pc, packet->opcode, context, &packet->step);
    else if (stack040_opcode(packet->opcode))
        packet->step.next = stack_address(packet->pc, packet->opcode, context, &packet->step);
    else
        packet->step.next = control_address(packet->pc, packet->opcode, context, &packet->step);
    if (packet->resuming && packet->step.vector == 2) {
        packet->step.movem_state = 1;
        packet->step.movem_ea = packet->resume_address;
    }
    context->resume_ea = 0;
    context->memory = original;
}

#if defined(_WIN32)
#define ROOT_ENTER "push %r12\nmov %rcx,%r12\nsub $32,%rsp\n"
#define ROOT_LEAVE "add $32,%rsp\npop %r12\nret\n"
#else
#define ROOT_ENTER "push %r12\nmov %rdi,%r12\n"
#define ROOT_LEAVE "pop %r12\nret\n"
#endif
__asm__(".text\n.p2align 4\n.globl native040_ea\nnative040_ea:\n"
        "endbr64\n" ROOT_ENTER "call native040_ea_body\n" ROOT_LEAVE);
__asm__(".text\n.p2align 4\n.globl native040_integer_ea\nnative040_integer_ea:\n"
        "endbr64\n" ROOT_ENTER "call native040_integer_ea_body\n" ROOT_LEAVE);
