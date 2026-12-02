/*+===================================================================
  File:      stack040.h

  Summary:   Shared 68040 stack frame and subroutine return execution.
  Classes:   None.
  Functions: stack_address.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
static uint32 stack_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    if ((opcode & 0xfff8) == 0x4e50 || (opcode & 0xfff8) == 0x4808) {
        unsigned reg = 8 + (opcode & 7);
        unsigned size = (opcode & 0xfff8) == 0x4e50 ? 2 : 4;
        context->pc = pc + 2;
        uint32 displacement = syn68k_ea_fetch_memory(context, context->pc, size);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        if (size == 2)
            displacement = (int16)displacement;
        context->pc += size;
        /* Resolve the register source before the implicit stack EA update,
           including LINK A7. The displacement was already fetched once. */
        uint32 saved = cpu_state.regs[reg].ul.n;
        EM_A7 -= 4;
        write_stack_long(context, saved);
        if (context->error) {
            uint32 next = final_store_exception(step, context, 2, pc);
            if (step && step->store_state == 1)
                step->store_link_displacement = displacement;
            return next;
        }
        cpu_state.regs[reg].ul.n = EM_A7;
        EM_A7 += displacement;
        return context->pc;
    }
    if ((opcode & 0xfff8) == 0x4e58) {
        unsigned reg = 8 + (opcode & 7);
        context->pc = pc + 2;
        EM_A7 = cpu_state.regs[reg].ul.n;
        uint32 saved = syn68k_ea_read_memory(context, EM_A7, 4);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        cpu_state.regs[reg].ul.n = saved;
        EM_A7 += 4;
        return pc + 2;
    }
    if (opcode == 0x4e75) {
        context->pc = pc + 2;
        uint32 target = syn68k_ea_read_memory(context, EM_A7, 4);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        EM_A7 += 4;
        return target;
    }
    if (opcode == 0x4e77) {
        context->pc = pc + 2;
        uint16 ccr = syn68k_ea_read_memory(context, EM_A7, 2);
        uint32 target = syn68k_ea_read_memory(context, EM_A7 + 2, 4);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        EM_A7 += 6;
        cpu_state.ccc = ccr & 1;
        cpu_state.ccv = ccr & 2;
        cpu_state.ccnz = (~ccr) & 4;
        cpu_state.ccn = ccr & 8;
        cpu_state.ccx = ccr & 16;
        return target;
    }
    context->pc = pc + 2;
    int16 displacement = syn68k_ea_fetch_memory(context, context->pc, 2);
    uint32 target = syn68k_ea_read_memory(context, EM_A7, 4);
    if (context->error)
        return integer_exception(step, context, 2, pc, context->fault_address, 7);
    EM_A7 += 4 + displacement;
    return target;
}
