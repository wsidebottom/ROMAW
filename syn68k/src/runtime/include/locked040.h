/*+===================================================================
  File:      locked040.h

  Summary:   Shared 68040 TAS, CAS and CAS2 semantics and scalar fault handling.
  Classes:   None.
  Functions: Integer flag, operand access and locked-operation helpers.
  Origin:    Extracted from the syn68k integer memory runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: GPL-2.0-or-later */
typedef struct {
    CCRElement c, v, nz, n, x;
} integer_flags;

static int writable(unsigned code)
{
    return code < 8 || (code >= 16 && code < 56) || code == 56 || code == 57;
}

static integer_flags get_flags(void)
{
    integer_flags flags = {cpu_state.ccc, cpu_state.ccv, cpu_state.ccnz, cpu_state.ccn, cpu_state.ccx};
    return flags;
}

static void put_flags(integer_flags flags)
{
    cpu_state.ccc = flags.c;
    cpu_state.ccv = flags.v;
    cpu_state.ccnz = flags.nz;
    cpu_state.ccn = flags.n;
    cpu_state.ccx = flags.x;
}

static uint32 mask_for(unsigned size)
{
    return size == 1 ? 255 : size == 2 ? 65535 : UINT32_MAX;
}

static void logical(integer_flags* flags, uint32 value, unsigned size)
{
    flags->c = flags->v = 0;
    flags->nz = (value & mask_for(size)) != 0;
    flags->n = !!(value & ((uint32)1 << (size * 8 - 1)));
}

static uint32 arithmetic(integer_flags* flags, uint32 a, uint32 b, unsigned size, int subtract, unsigned carry,
                         int extend, int sticky)
{
    uint32 mask = mask_for(size), sign = (uint32)1 << (size * 8 - 1);
    a &= mask;
    b &= mask;
    uint32 result = (subtract ? a - b - carry : a + b + carry) & mask;
    int64 sa = a & sign ? (int64)a - ((int64)1 << (size * 8)) : a;
    int64 sb = b & sign ? (int64)b - ((int64)1 << (size * 8)) : b;
    int64 signed_result = subtract ? sa - sb - carry : sa + sb + carry;
    flags->c = subtract ? (uint64)a < (uint64)b + carry : ((uint64)a + b + carry) >> (size * 8);
    flags->v = signed_result < -(int64)sign || signed_result >= (int64)sign;
    flags->n = !!(result & sign);
    flags->nz = sticky ? flags->nz || result != 0 : result != 0;
    if (extend)
        flags->x = flags->c;
    return result;
}

static uint32 read_locked_operand(Syn68kEAContext* context, Syn68kEA ea, unsigned size)
{
    if (ea.reg >= 0 || !context->memory)
        return syn68k_ea_read_operand(context, ea, size);
    return syn68k_ea_read_memory_fc(context, ea.address, size, cpu_state.sr & 0x2000 ? 5 : 1, 1);
}

static void write_access(Syn68kEAContext* context, Syn68kEA ea, unsigned size, uint32 value, int locked)
{
    if (context->error)
        return;
    if (ea.reg >= 0) {
        uint32 mask = mask_for(size);
        cpu_state.regs[ea.reg].ul.n = (cpu_state.regs[ea.reg].ul.n & ~mask) | (value & mask);
        return;
    }
    if (locked && context->memory) {
        /* A successful CAS2's first write must not release the locked sequence.
           Keep this invocation's traffic private instead of mutating the board's
           cache binding across callbacks. 1 is final; 2 is a nonfinal operand. */
        Syn68kMMU040Memory* request = context->memory;
        Syn68kMMU040Memory memory;
        Syn68kMMU040Cache cache;
        if (locked == 2 && request->cache) {
            memory = *request;
            cache = *memory.cache;
            cache.traffic = CACHE040_LOCKED_CONTINUE;
            memory.cache = &cache;
            request = &memory;
        }
        context->access = syn68k_mmu040_write_rmw(request, ea.address, cpu_state.sr & 0x2000 ? 5 : 1, size, value);
        if (context->access.translation.fault != MMU040_OK || context->access.bus_error) {
            context->error = 2;
            context->fault_address = context->access.logical;
        }
    }
    else
        syn68k_ea_write_memory(context, ea.address, size, value);
#ifndef SYN68K_NATIVE040_TEMPLATE
    if (!context->error && !context->memory) {
        uint32 address = ea.address & syn68k_address_mask;
        if ((uint64)address + size <= (uint64)syn68k_address_mask + 1)
            destroy_blocks(address, size);
        else
            for (unsigned i = 0; i < size; ++i)
                destroy_blocks((address + i) & syn68k_address_mask, 1);
    }
#endif
}

static void write_operand(Syn68kEAContext* context, Syn68kEA ea, unsigned size, uint32 value)
{
    write_access(context, ea, size, value, 0);
}

static uint32 finish(Syn68kEAContext* context, uint32 pc, integer_flags flags, const uint32 address_registers[8],
                     int* completed, Syn68kIntegerStep* step)
{
    if (context->error == 4 || context->error == 11)
        for (unsigned i = 0; i < 8; ++i)
            EM_AREG(i) = address_registers[i];
    if (context->error) {
        unsigned vector = context->error == 11 ? 4 : context->error;
#ifndef SYN68K_NATIVE040_TEMPLATE
        if (!step)
            return trap_exception(vector, pc, context->fault_address, vector == 2 ? 7 : 0);
#endif
        step->vector = vector;
        step->format = vector == 2 ? 7 : 0;
        step->exception_pc = pc;
        step->fault_address = context->fault_address;
        step->access = context->access;
        return pc;
    }
    put_flags(flags);
    *completed = 1;
    return context->pc;
}

static uint32 finish_scalar(Syn68kEAContext* context, uint32 pc, integer_flags flags, const uint32 address_registers[8],
                            int* completed, Syn68kIntegerStep* step)
{
    uint32 next = finish(context, pc, flags, address_registers, completed, step);
    if (step && context->memory && step->vector == 2 && context->access.writing) {
        /* All extension/operand reads are complete. This is the final store,
         or CAS2 has captured its remaining store. Earlier stores stay committed.
         The component API retains its old fault state. The stream runner
         decides whether this store can be represented by a writeback slot. */
        step->store_state = 1;
        step->store_next = context->pc;
        step->store_ccr = !!flags.c | (!!flags.v << 1) | (!flags.nz << 2) | (!!flags.n << 3) | (!!flags.x << 4);
        step->store_locked = !!context->access.rmw;
    }
    return next;
}

static int compare_swap(unsigned op, Syn68kEAContext* context, integer_flags* flags, Syn68kIntegerStep* step)
{
    unsigned size = (op & 0x600) == 0x200 ? 1 : (op & 0x600) == 0x400 ? 2 : 4;
    unsigned extension = syn68k_ea_fetch_memory(context, context->pc, 2);
    context->pc += 2;
    if (op == 0x0CFC || op == 0x0EFC) {
        unsigned second = syn68k_ea_fetch_memory(context, context->pc, 2);
        context->pc += 2;
        Syn68kEA first_ea = {.reg = -1, .address = EM_DREG(extension >> 12)};
        Syn68kEA second_ea = {.reg = -1, .address = EM_DREG(second >> 12)};
        unsigned c1 = extension & 7, c2 = second & 7;
        uint32 u1 = EM_DREG((extension >> 6) & 7);
        uint32 u2 = EM_DREG((second >> 6) & 7);
        uint32 m1 = read_locked_operand(context, first_ea, size);
        uint32 m2 = read_locked_operand(context, second_ea, size);
        uint32 difference = arithmetic(flags, m1, EM_DREG(c1), size, 1, 0, 0, 0);
        if (!difference)
            difference = arithmetic(flags, m2, EM_DREG(c2), size, 1, 0, 0, 0);
        if (!difference) {
            write_access(context, first_ea, size, u1, 2);
            if (context->error) {
                if (!step || !context->memory || context->error != 2 || !context->access.writing ||
                    !context->access.rmw)
                    return 0;
                step->store_tail = u2 & mask_for(size);
                step->store_tail_address = second_ea.address;
                step->store_tail_fc = ((cpu_state.sr >> 11) & 4) | 1;
                step->store_tail_valid = 2;
                return 1;
            }
            write_access(context, second_ea, size, u2, 1);
            return 1;
        }
        else {
            /* PRM CAS2: Dc1 takes precedence when both compare registers alias. */
            write_operand(context, (Syn68kEA){.reg = c2}, size, m2);
            write_operand(context, (Syn68kEA){.reg = c1}, size, m1);
            /* MC68040UM 7.4.5: a failed CAS2 still terminates its locked
               sequence by writing only the second value read. */
            if (context->memory) {
                write_access(context, second_ea, size, m2, 1);
                return 1;
            }
        }
    }
    else {
        if ((op & 63) < 16 || !writable(op & 63))
            context->error = 4;
        Syn68kEA ea = syn68k_effective_address(context, op & 63, size, 1, 0);
        unsigned cmp = extension & 7;
        uint32 update = EM_DREG((extension >> 6) & 7);
        uint32 value = read_locked_operand(context, ea, size);
        uint32 difference = arithmetic(flags, value, EM_DREG(cmp), size, 1, 0, 0, 0);
        if (difference) {
            write_operand(context, (Syn68kEA){.reg = cmp}, size, value);
            /* The 68040 always ends CAS with a write, including mismatch. */
            if (context->memory)
                write_access(context, ea, size, value, 1);
        }
        else
            write_access(context, ea, size, update, 1);
        return 1;
    }
    return 0;
}

static void test_and_set(Syn68kEAContext* context, Syn68kEA destination, integer_flags* flags)
{
    uint32 value = read_locked_operand(context, destination, 1);
    logical(flags, value, 1);
    write_access(context, destination, 1, value | 128, 1);
}

#ifdef SYN68K_NATIVE040_TEMPLATE
static uint32 native_locked_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    integer_flags flags = get_flags();
    uint32 address_registers[8];
    for (unsigned i = 0; i < 8; ++i)
        address_registers[i] = EM_AREG(i);
    int final_store = 1;
    if ((opcode & 0xffc0) == 0x4ac0) {
        Syn68kEA destination = syn68k_effective_address(context, opcode & 63, 1, 1, 1);
        test_and_set(context, destination, &flags);
    }
    else
        final_store = compare_swap(opcode, context, &flags, step);
    int completed = 0;
    return final_store ? finish_scalar(context, pc, flags, address_registers, &completed, step)
                       : finish(context, pc, flags, address_registers, &completed, step);
}
#endif
