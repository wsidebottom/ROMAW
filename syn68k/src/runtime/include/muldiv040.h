/*+===================================================================
  File:      muldiv040.h

  Summary:   Shared mapped and checked 68040 integer multiply and divide.
  Classes:   None.
  Functions: divide_word, multiply_word, multiply_long, divide_long and muldiv_address.
  Origin:    Extracted from the syn68k checked integer runtime.
  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

static uint32 divide_word(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
    if (mode == 1 || (mode == 7 && ea_reg > 4))
        return integer_exception(step, context, 4, pc, 0, 0);
    Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 2, 0, 1);
    uint32 source = syn68k_ea_read_operand(context, ea, 2);
    if (context->error)
        return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc, context->fault_address,
                                 context->error == 2 ? 7 : 0);
    unsigned reg = (opcode >> 9) & 7;
    int sign = !!(opcode & 0x0100);
    uint32 original = cpu_state.regs[reg].ul.n;
    cpu_state.ccc = 0;
    if (!(uint16)source)
        return integer_exception(step, context, 5, context->pc, pc, 2);
    /* Widen signed division before INT32_MIN / -1; a 16-bit quotient
     overflow must set V, not raise a host arithmetic exception. */
    int64 dividend = sign ? (int64)(int32)original : (int64)original;
    int64 divisor = sign ? (int16)source : (uint16)source;
    int64 quotient = dividend / divisor, remainder = dividend % divisor;
    cpu_state.ccv = sign ? quotient < -32768 || quotient > 32767 : quotient > 65535;
    /* The old x86 signed-divide fast paths tested quotient + 32768 when
     reporting overflow. Preserve those undefined N/Z values for the forms
     that previously used them; interpreted/generic forms tested quotient. */
    uint32 flag_result = quotient;
    cpu_state.ccn = sign ? (flag_result >> 31) : (flag_result >> 15) & 1;
    cpu_state.ccnz = flag_result != 0;
    if (!cpu_state.ccv)
        cpu_state.regs[reg].ul.n = ((uint32)(uint16)remainder << 16) | (uint16)quotient;
    return context->pc;
}

static uint32 multiply_word(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
    if (mode == 1 || (mode == 7 && ea_reg > 4))
        return integer_exception(step, context, 4, pc, 0, 0);
    Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 2, 0, 1);
    uint32 source = syn68k_ea_read_operand(context, ea, 2);
    if (context->error)
        return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc, context->fault_address,
                                 context->error == 2 ? 7 : 0);
    unsigned reg = (opcode >> 9) & 7;
    uint32 original = cpu_state.regs[reg].ul.n;
    /* The complete product of two signed/unsigned words fits 32 bits. */
    uint32 result = opcode & 0x0100 ? (int32)(int16)original * (int32)(int16)source
                                    : (uint32)(uint16)original * (uint32)(uint16)source;
    cpu_state.regs[reg].ul.n = result;
    cpu_state.ccn = result >> 31;
    cpu_state.ccnz = result != 0;
    cpu_state.ccv = cpu_state.ccc = 0;
    return context->pc;
}

static uint32 multiply_long(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
    if (mode == 1 || (mode == 7 && ea_reg > 4))
        return integer_exception(step, context, 4, pc, 0, 0);
    unsigned extension = syn68k_ea_fetch_memory(context, context->pc, 2);
    if (context->error)
        return integer_exception(step, context, 2, pc, context->fault_address, 7);
    if (extension & 0x83f8)
        return integer_exception(step, context, 4, pc, 0, 0);
    context->pc += 2;
    Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 4, 0, 1);
    uint32 source = syn68k_ea_read_operand(context, ea, 4);
    if (context->error)
        return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc, context->fault_address,
                                 context->error == 2 ? 7 : 0);
    unsigned low = (extension >> 12) & 7, high = extension & 7;
    uint32 multiplicand = cpu_state.regs[low].ul.n;
    int signed_product = !!(extension & 0x0800), wide = !!(extension & 0x0400);
    /* Widen before multiplication; all signed 32-by-32 products fit int64. */
    uint64 product =
        signed_product ? (uint64)((int64)(int32)multiplicand * (int32)source) : (uint64)multiplicand * source;
    uint32 result = product;
    cpu_state.regs[low].ul.n = result;
    if (wide) {
        /* Dh == Dl is architecturally undefined; retain the legacy high word. */
        cpu_state.regs[high].ul.n = product >> 32;
        cpu_state.ccn = product >> 63;
        cpu_state.ccnz = product != 0;
        cpu_state.ccv = 0;
    }
    else {
        cpu_state.ccn = result >> 31;
        cpu_state.ccnz = result != 0;
        cpu_state.ccv = signed_product ? (int64)product != (int64)(int32)result : (product >> 32) != 0;
    }
    cpu_state.ccc = 0;
    return context->pc;
}

/* Long division uses unsigned magnitudes so INT64_MIN / -1 never reaches
   undefined host signed division. Fetch everything before changing Dq/Dr. */
static uint32 divide_long(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    unsigned mode = (opcode >> 3) & 7, ea_reg = opcode & 7;
    if (mode == 1 || (mode == 7 && ea_reg > 4))
        return integer_exception(step, context, 4, pc, 0, 0);
    unsigned extension = syn68k_ea_fetch_memory(context, context->pc, 2);
    if (context->error)
        return integer_exception(step, context, 2, pc, context->fault_address, 7);
    if (extension & 0x83f8)
        return integer_exception(step, context, 4, pc, 0, 0);
    context->pc += 2;
    Syn68kEA ea = syn68k_effective_address(context, opcode & 63, 4, 0, 1);
    uint32 divisor = syn68k_ea_read_operand(context, ea, 4);
    if (context->error)
        return integer_exception(step, context, context->error == 11 ? 4 : context->error, pc, context->fault_address,
                                 context->error == 2 ? 7 : 0);
    unsigned quotient_reg = (extension >> 12) & 7;
    unsigned remainder_reg = extension & 7;
    int signed_divide = !!(extension & 0x0800);
    int wide = !!(extension & 0x0400);
    uint64 dividend = cpu_state.regs[quotient_reg].ul.n;
    if (wide)
        dividend |= (uint64)cpu_state.regs[remainder_reg].ul.n << 32;
    else if (signed_divide && (dividend & 0x80000000u))
        dividend |= (uint64)0xffffffffu << 32;

    /* C is defined even on zero/overflow; retain undefined N/Z/V on zero. */
    cpu_state.ccc = 0;
    if (!divisor)
        return integer_exception(step, context, 5, context->pc, pc, 2);
    int negative_dividend = signed_divide && (dividend >> 63);
    int negative_divisor = signed_divide && (divisor & 0x80000000u);
    if (negative_dividend)
        dividend = (uint64)0 - dividend;
    if (negative_divisor)
        divisor = (uint32)0 - divisor;
    uint64 quotient = dividend / divisor;
    uint32 remainder = dividend % divisor;
    int negative_quotient = negative_dividend != negative_divisor;
    uint64 maximum = signed_divide ? (negative_quotient ? 0x80000000u : 0x7fffffffu) : 0xffffffffu;
    cpu_state.ccv = quotient > maximum;
    if (!cpu_state.ccv) {
        uint32 result = (uint32)quotient;
        if (negative_quotient)
            result = (uint32)0 - result;
        if (negative_dividend)
            remainder = (uint32)0 - remainder;
        /* Dr == Dq retains only the quotient, including 64-bit dividends. */
        if (remainder_reg != quotient_reg)
            cpu_state.regs[remainder_reg].ul.n = remainder;
        cpu_state.regs[quotient_reg].ul.n = result;
        cpu_state.ccn = result >> 31;
        cpu_state.ccnz = result != 0;
    }
    return context->pc;
}

static uint32 muldiv_address(uint32 pc, unsigned opcode, Syn68kEAContext* context, Syn68kIntegerStep* step)
{
    if ((opcode & 0xf0c0) == 0xc0c0)
        return multiply_word(pc, opcode, context, step);
    if ((opcode & 0xf0c0) == 0x80c0)
        return divide_word(pc, opcode, context, step);
    if ((opcode & 0xffc0) == 0x4c00)
        return multiply_long(pc, opcode, context, step);
    return divide_long(pc, opcode, context, step);
}
