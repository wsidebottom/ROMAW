/*+===================================================================
  File:      branch040.h

  Summary:   Shared 68040 conditional and counter branch execution.
  Classes:   None.
  Functions: integer_pc and branch_address.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
static uint32 integer_pc(const Syn68kEAContext* context, uint32 value)
{
#ifdef SYN68K_NATIVE040_TEMPLATE
    (void)context;
    return value;
#else
    return context->memory ? value : CLEAN(value);
#endif
}


static uint32 branch_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    if ((opcode & 0xf0f8) == 0x50c8) {
        context->pc = pc + 2;
        int32 displacement = (int16)syn68k_ea_fetch_memory(context, context->pc, 2);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        /* The conditional-branch prefetch rule also applies on fallthrough. */
        if (step)
            step->prefetch_address = integer_pc(context, pc + 2 + displacement);
        if (!condition_true((opcode >> 8) & 15)) {
            unsigned reg = opcode & 7;
            uint32 original = cpu_state.regs[reg].ul.n;
            uint16 counter = original - 1;
            cpu_state.regs[reg].ul.n = (original & 0xffff0000u) | counter;
            if (counter != 0xffff) {
                if (step)
                    step->flow_changed = 1;
                return integer_pc(context, pc + 2 + displacement);
            }
        }
        return integer_pc(context, pc + 4);
    }
    context->pc = pc + 2;
    unsigned size = (opcode & 255) == 0 ? 2 : (opcode & 255) == 255 ? 4 : 0;
    uint32 displacement = (int8)opcode;
    if (size) {
        displacement = syn68k_ea_fetch_memory(context, context->pc, size);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        if (size == 2)
            displacement = (int16)displacement;
        context->pc += size;
    }
    uint32 target = integer_pc(context, pc + 2 + displacement);
    unsigned taken = condition_true((opcode >> 8) & 15);
    if (step) {
        step->flow_changed = taken;
        step->prefetch_address = target;
    }
    return taken ? target : integer_pc(context, context->pc);
}

static uint32 trapcc_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned bytes = (opcode & 255) == 0xfc ? 0 : (opcode & 255) == 0xfa ? 2 : 4;
    context->pc = pc + 2 + bytes;
    if (bytes)
        syn68k_ea_fetch_memory(context, pc + 2, bytes);
    if (context->error)
        return integer_exception(step, context, 2, pc, context->fault_address, 7);
    return condition_true((opcode >> 8) & 15) ? integer_exception(step, context, 7, context->pc, pc, 2)
                                              : context->pc;
}
