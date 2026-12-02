/*+===================================================================
  File:      control-address040.h

  Summary:   Shared 68040 control effective-address execution.
  Classes:   None.
  Functions: control_address.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
static uint32 control_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned mode = (opcode >> 3) & 7, reg = opcode & 7;
    if (mode < 2 || mode == 3 || mode == 4 || (mode == 7 && reg > 3))
        return integer_exception(step, context, 4, pc, 0, 0);
    Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 4, 0, 0);
    if (context->error)
        return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc, context->fault_address,
                                 context->error == 2 ? 7 : 0);
    if ((opcode & 0xf1c0) == 0x41c0) {
        /* Resolve the complete EA before replacing a source/index register. */
        EM_AREG((opcode >> 9) & 7) = ea.address;
        return context->pc;
    }
    int pea = (opcode & 0xffc0) == 0x4840;
#ifdef SYN68K_NATIVE040_TEMPLATE
    uint32 next = context->pc;
#else
    uint32 next = context->memory ? context->pc : CLEAN(context->pc);
#endif
    if (pea || !(opcode & 0x40)) {
        /* Resolve the complete EA before changing SP, including an A7 base. */
        EM_A7 -= 4;
        write_stack_long(context, pea ? ea.address : next);
        if (context->error) {
            if (pea)
                return final_store_exception(step, context, 2, pc);
            return call_store_exception(step, context, pc, ea.address);
        }
#ifndef SYN68K_NATIVE040_TEMPLATE
        if (!pea && !context->memory)
            cache_return(next);
#endif
    }
#ifdef SYN68K_NATIVE040_TEMPLATE
    return pea ? context->pc : ea.address;
#else
    return pea ? context->pc : context->memory ? ea.address : CLEAN(ea.address);
#endif
}

static uint32 branch_subroutine(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    context->pc = pc + 2;
    uint32 displacement = (int8)opcode;
    unsigned size = (opcode & 255) == 0 ? 2 : (opcode & 255) == 255 ? 4 : 0;
    if (size) {
        displacement = syn68k_ea_fetch_memory(context, context->pc, size);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        if (size == 2)
            displacement = (int16)displacement;
        context->pc += size;
    }
    uint32 next = context->pc, target = pc + 2 + displacement;
#ifndef SYN68K_NATIVE040_TEMPLATE
    if (!context->memory)
        next = CLEAN(next);
#endif
    EM_A7 -= 4;
    write_stack_long(context, next);
#ifndef SYN68K_NATIVE040_TEMPLATE
    if (!context->memory)
        target = CLEAN(target);
#endif
    if (context->error)
        return call_store_exception(step, context, pc, target);
#ifndef SYN68K_NATIVE040_TEMPLATE
    if (!context->memory)
        cache_return(CLEAN(context->pc));
#endif
    return target;
}
