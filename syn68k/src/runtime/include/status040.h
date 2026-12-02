/*+===================================================================
  File:      status040.h

  Summary:   Shared 68040 status-register and stack-bank operations.
  Classes:   None.
  Functions: status_address.
  Origin:    Extracted from the syn68k checked and generated integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

static void status_load_ccr(unsigned value)
{
    cpu_state.ccc = value & 1;
    cpu_state.ccv = value & 2;
    cpu_state.ccnz = !(value & 4);
    cpu_state.ccn = value & 8;
    cpu_state.ccx = value & 16;
}

static uint32 status_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    if ((opcode & 0xfff0) == 0x4e60) {
        if (!(cpu_state.sr & SR_SUPERVISOR_BIT))
            return integer_exception(step, context, 8, pc, 0, 0);
        unsigned reg = opcode & 7;
        if (opcode & 8)
            EM_AREG(reg) = FETCH_USP();
        else
            SET_USP(EM_AREG(reg));
        return pc + 2;
    }
    if ((opcode & 0xffc0) == 0x42c0 || (opcode & 0xffc0) == 0x44c0) {
        int from_ccr = (opcode & 0xffc0) == 0x42c0;
        unsigned mode = (opcode >> 3) & 7, reg = opcode & 7;
        if (mode == 1 || (mode == 7 && reg >= (from_ccr ? 2u : 5u)))
            return integer_exception(step, context, 4, pc, 0, 0);
        context->pc = pc + 2;
        Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 2, from_ccr, 1);
        if (!context->error) {
            if (from_ccr) {
                uint32 value = COMPUTE_SR_FROM_CPU_STATE() & 31;
                if (ea.reg >= 0)
                    cpu_state.regs[ea.reg].ul.n = (cpu_state.regs[ea.reg].ul.n & 0xFFFF0000U) | value;
                else
                    write_checked_memory(context, ea.address, 2, value);
            }
            else {
                uint32 value = syn68k_ea_read_operand(context, ea, 2);
                if (!context->error)
                    status_load_ccr(value);
            }
        }
        if (context->error)
            return final_store_exception(step, context, context->error == 11 ? 4 : context->error, pc);
        return context->pc;
    }
    if ((opcode & 0xffc0) == 0x40c0 || (opcode & 0xffc0) == 0x46c0) {
        int from_sr = (opcode & 0xffc0) == 0x40c0;
        unsigned mode = (opcode >> 3) & 7, reg = opcode & 7;
        /* Reject non-instructions before the privilege test. */
        if (mode == 1 || (mode == 7 && reg >= (from_sr ? 2u : 5u)))
            return integer_exception(step, context, 4, pc, 0, 0);
        if (!(cpu_state.sr & SR_SUPERVISOR_BIT))
            return integer_exception(step, context, 8, pc, 0, 0);
        context->pc = pc + 2;
        Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 2, from_sr, 1);
        if (!context->error) {
            if (from_sr) {
                uint16 value = COMPUTE_SR_FROM_CPU_STATE() & 0xf71f;
                if (ea.reg >= 0)
                    cpu_state.regs[ea.reg].ul.n = (cpu_state.regs[ea.reg].ul.n & 0xffff0000u) | value;
                else
                    write_checked_memory(context, ea.address, 2, value);
            }
            else {
                uint16 value = syn68k_ea_read_operand(context, ea, 2);
                if (!context->error)
                    load_status_register(value);
            }
        }
        if (context->error) {
            unsigned vector = context->error == 11 ? 4 : context->error;
            return final_store_exception(step, context, vector, pc);
        }
        return context->pc;
    }
    if ((opcode & 0xfdbf) == 0x003c || (opcode & 0xffbf) == 0x0a3c) {
        int full_status = (opcode & 0x40) != 0;
        if (full_status && !(cpu_state.sr & SR_SUPERVISOR_BIT))
            return integer_exception(step, context, 8, pc, 0, 0);
        uint16 old_sr = COMPUTE_SR_FROM_CPU_STATE();
        uint16 immediate = syn68k_ea_fetch_memory(context, pc + 2, 2);
        if (context->error)
            return integer_exception(step, context, 2, pc, context->fault_address, 7);
        unsigned operation = opcode & 0x0e00;
        uint16 value = operation == 0x0200 ? old_sr & immediate
                       : operation == 0    ? old_sr | immediate
                                           : old_sr ^ immediate;
        if (full_status)
            load_status_register(value);
        else
            status_load_ccr(value);
        return pc + 4;
    }
    return integer_exception(step, context, 4, pc, 0, 0);
}
