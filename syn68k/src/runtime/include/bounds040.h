/*+===================================================================
  File:      bounds040.h

  Summary:   Shared 68040 CHK, CHK2 and CMP2 effective-address operations.
  Classes:   None.
  Functions: bounds_address.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

static uint32 bounds_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    if ((opcode & 0xF140) == 0x4100) {
        unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
        if (mode == 1 || (mode == 7 && ea_reg > 4))
            return integer_exception(step, context, 4, pc, 0, 0);
        unsigned size = opcode & 0x80 ? 2 : 4;
        context->pc = pc + 2;
        Syn68kEA ea = syn68k_effective_address(context, opcode & 63, size, 0, 1);
        uint32 bound = syn68k_ea_read_operand(context, ea, size);
        if (context->error)
            return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc,
                                     context->fault_address, context->error == 2 ? 7 : 0);
        uint32 raw = cpu_state.regs[(opcode >> 9) & 7].ul.n;
        int32 value = size == 2 ? (int16)raw : (int32)raw;
        int32 upper = size == 2 ? (int16)bound : (int32)bound;
        // Fetch the bound even for a negative Dn; access errors precede CHK.
        // X is preserved; the undefined Z/V/C retain their incoming values.
        if ((value < 0 || value > upper) && step) {
            uint32 next = integer_exception(step, context, 6, context->pc, pc, 2);
            if (step->vector == 6)
                cpu_state.ccn = value < 0;
            return next;
        }
        cpu_state.ccn = value < 0;
        if (value < 0 || value > upper)
            return integer_exception(step, context, 6, context->pc, pc, 2);
        return context->pc;
    }
    if ((opcode & 0xF9C0) == 0x00C0 && (opcode & 0x0600) != 0x0600) {
        unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
        if (mode != 2 && mode != 5 && mode != 6 && (mode != 7 || ea_reg > 3))
            return integer_exception(step, context, 4, pc, 0, 0);
        context->pc = pc + 2;
        unsigned extension = syn68k_ea_fetch_memory(context, context->pc, 2);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        if (extension & 0x07ff)
            return integer_exception(step, context, 4, pc, 0, 0);
        context->pc += 2;
        unsigned size = 1u << ((opcode >> 9) & 3), reg = extension >> 12;
        Syn68kEA ea = syn68k_effective_address(context, opcode & 63, size, 0, 0);
        uint32 lower = syn68k_ea_read_memory(context, ea.address, size);
        uint32 upper = syn68k_ea_read_memory(context, ea.address + size, size);
        if (context->error)
            return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc,
                                     context->fault_address, context->error == 2 ? 7 : 0);
        uint32 value = cpu_state.regs[reg].ul.n;
        if (reg & 8) {
            if (size == 1) {
                lower = (int8)lower;
                upper = (int8)upper;
            }
            else if (size == 2) {
                lower = (int16)lower;
                upper = (int16)upper;
            }
        }
        else if (size < 4)
            value &= size == 1 ? 0xff : 0xffff;
        uint32 mask = reg & 8 || size == 4 ? ~(uint32)0 : size == 1 ? 0xff : 0xffff;
        unsigned nonzero = value != lower && value != upper;
        unsigned outside = ((value - lower) & mask) > ((upper - lower) & mask);
        if ((extension & 0x0800) && outside && step) {
            uint32 next = integer_exception(step, context, 6, context->pc, pc, 2);
            if (step->vector == 6) {
                cpu_state.ccnz = nonzero;
                cpu_state.ccc = outside;
            }
            return next;
        }
        cpu_state.ccnz = nonzero;
        cpu_state.ccc = outside;
        if ((extension & 0x0800) && outside)
            return integer_exception(step, context, 6, context->pc, pc, 2);
        return context->pc;
    }
    return integer_exception(step, context, 4, pc, 0, 0);
}
