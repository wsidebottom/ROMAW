/*+===================================================================
  File:      fpu_arithmetic.h

  Summary:   Declares fpu arithmetic support for syn68k 68K translation and runtime support.

  Classes:   None.

  Functions: Interface declarations and inline definitions; see the declarations below.

  Origin:    Existing repository source in syn68k/src/runtime/include; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference:
             syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: GPL-2.0-or-later */
/* Motorola normalized arithmetic, retaining the exponent and 67-bit
   writeback value before the selected precision is applied. */
#ifndef SYN68K_FPU_ARITHMETIC_H
#define SYN68K_FPU_ARITHMETIC_H

#include "fpu_exception.h"

#define FP_SNAN 0x4000u
#define FP_OPERR 0x2000u
#define FP_OVFL 0x1000u
#define FP_UNFL 0x0800u
#define FP_DZ 0x0400u
#define FP_INEX2 0x0200u
#define FP_INEX1 0x0100u

static inline unsigned fpu_arithmetic_status(unsigned flags, unsigned status, int signaling, unsigned* accrued)
{
    if (flags & float_flag_invalid) {
        status |= signaling ? FP_SNAN : FP_OPERR;
        *accrued |= 0x80;
    }
    if (flags & float_flag_divbyzero)
        status |= FP_DZ, *accrued |= 0x10;
    if (flags & float_flag_overflow)
        status |= FP_OVFL, *accrued |= 0x40;
    if (flags & float_flag_underflow) {
        status |= FP_UNFL;
        if (flags & float_flag_inexact)
            *accrued |= 0x20;
    }
    if (flags & float_flag_inexact)
        status |= FP_INEX2;
    if (status & (FP_INEX1 | FP_INEX2))
        *accrued |= 0x08;
    if (status & FP_OVFL)
        *accrued |= 0x48;
    if ((status & (FP_UNFL | FP_INEX2)) == (FP_UNFL | FP_INEX2))
        *accrued |= 0x20;
    return status;
}

static inline int fpu_rounding_exception(unsigned vector)
{
    return vector == 49 || vector == 51 || vector == 53;
}

static inline unsigned fpu_e3_pending_vector(unsigned fpsr, unsigned fpcr, int software_frame)
{
    unsigned status = FP_OVFL | FP_UNFL | FP_INEX2;
    /* FPSP gen_except marks software exceptions with S/X. INEX1 shares
       the inexact vector but is raised only by software decimal conversion. */
    if (software_frame)
        status |= FP_INEX1;
    return fpu_exception_vector(fpsr & (fpcr | FP_OVFL | FP_UNFL) & status);
}

/* FPSP get_op unpacks decimal input and gen_except retains INEX1 in the
   busy frame's shadow FPSR, alongside the S and X software flags. */
static inline unsigned fpu_fpsp_input_inexact(const uint8* frame)
{
    return (frame[0x48] & 1) && (frame[0x49] & 0x80) && (frame[0x26] & 1) ? FP_INEX1 : 0;
}

static FPUdivision fpu_intermediate(unsigned sign, int exponent, uint64 high, uint64 low, unsigned precision)
{
    FPUdivision value = {0};
    if (!(high | low)) {
        value.result.high = value.condition.high = sign;
        return value;
    }
    if (!high) {
        high = low;
        low = 0;
        exponent -= 64;
    }
    unsigned shift = countLeadingZeros64(high);
    if (shift) {
        shortShift128Left(high, low, shift, &high, &low);
        exponent -= shift;
    }
    value.finite = 1;
    value.condition = roundAndPackFloatx80(precision == 96 ? 32 : precision, sign != 0, 0x3fff, high, low);
    int rounded_exponent = exponent + (value.condition.high & 0x7fff) - 0x3fff;
    value.result = value.condition;
    value.result.high = sign | (rounded_exponent & 0x7fff);
    int minimum = precision == 32 ? 0x3f81 : precision == 64 ? 0x3c01 : 0;
    int maximum = precision == 32 ? 0x407e : precision == 64 ? 0x43fe : 0x7ffe;
    if (exponent < minimum)
        value.status = 0x0800;
    else if (rounded_exponent > maximum)
        value.status = 0x1000;
    value.grs = low >> 62;
    value.sticky = (low << 2) != 0;
    if (value.status == 0x1000) {
        exponent = rounded_exponent;
        high = value.result.low;
        value.grs = value.sticky = 0;
    }
    value.writeback.high = sign | (exponent & 0x7fff);
    value.writeback.low = high;
    value.exponent15 = ((unsigned)exponent >> 15) & 1;
    return value;
}

static inline int operand_frame_exponent(floatx80 value, unsigned tag)
{
    int exponent = value.high & 0x7fff;
    /* FPSP sets ETE15/FPTE15 for ordinary exponents <= $3fff as well
     as normalized denormals. Sign-extend only the wrapped negative
     range: res_func extracts those exponents as signed 15-bit fields. */
    if ((tag & 0x10) && (exponent & 0x4000))
        exponent -= 0x8000;
    return exponent;
}

static inline unsigned fpu_operand_tag(floatx80 value)
{
    unsigned exponent = value.high & 0x7fff;
    if (!exponent && !value.low)
        return 0x30;
    if (exponent == 0x7fff)
        return (value.low << 1) ? 0x60 : 0x40;
    if (!(value.low >> 63))
        return 0x80;
    return exponent <= 0x3fff ? 0x10 : 0;
}

static inline void fpu_frame_value(uint8* frame, unsigned offset, unsigned length, uint32 value)
{
    for (unsigned i = 0; i < length; ++i)
        frame[offset + i] = value >> ((length - i - 1) * 8);
}

static inline void fpu_frame_extended(uint8* frame, unsigned offset, floatx80 value)
{
    fpu_frame_value(frame, offset, 2, value.high);
    fpu_frame_value(frame, offset + 4, 4, value.low >> 32);
    fpu_frame_value(frame, offset + 8, 4, value.low);
}

/* MC68040 revision $41 short operand frame, section 9.8, figure 9-10. */
static inline void fpu_e1_frame(uint8* frame, unsigned capacity, unsigned command, floatx80 source, unsigned source_tag,
                                floatx80 target, int target_wrapped)
{
    for (unsigned i = 0; i < capacity; ++i)
        frame[i] = 0;
    fpu_frame_value(frame, 0, 4, 0x41300000);
    frame[12] = source_tag ? source_tag : fpu_operand_tag(source);
    fpu_frame_value(frame, 16, 2, command);
    frame[20] = target_wrapped ? 0x10 : fpu_operand_tag(target);
    frame[24] = 4;
    fpu_frame_extended(frame, 28, target);
    fpu_frame_extended(frame, 40, source);
}

/* FCMP compares non-NaN operands. For equal zeroes or infinities, its
   condition-code table keeps the sign of the destination. */
static inline floatx80 fpu_compare_ordered(floatx80 target, floatx80 source, int te, int se)
{
    int target_zero = !(target.high & 0x7fff) && !target.low;
    int source_zero = !(source.high & 0x7fff) && !source.low;
    int both_zero = target_zero && source_zero;
    int equal = te == se && target.high == source.high && (target.low == source.low || te == 0x7fff);
    if (both_zero || equal)
        return (floatx80){both_zero || te == 0x7fff ? target.high & 0x8000 : 0, 0};

    /* A normalized tiny operand can have a negative internal exponent. */
    int less = target_zero || source_zero ? target_zero : te < se || (te == se && target.low < source.low);
    if ((target.high ^ source.high) & 0x8000)
        less = !!(target.high & 0x8000);
    else if (target.high & 0x8000)
        less = !less;
    return (floatx80){less ? 0xbfff : 0x3fff, UINT64_C(0x8000000000000000)};
}

static inline int fpu_restore_arithmetic(unsigned command)
{
    unsigned operation = command & 127, simple = operation & ~4u;
    return (command >> 13 == 0 || command >> 13 == 2) && (command & 0xfc00) != 0x5c00 &&
           (operation == 0 || operation == 4 || operation == 5 || operation == 0x18 || operation == 0x1a ||
            operation == 0x20 || operation == 0x22 || operation == 0x23 || operation == 0x28 || operation == 0x24 ||
            operation == 0x27 || operation == 0x38 || operation == 0x3a || simple == 0x40 || simple == 0x41 ||
            simple == 0x58 || simple == 0x5a || simple == 0x60 || simple == 0x62 || simple == 0x63 || simple == 0x68);
}

static inline unsigned fpu_encode_writeback_command(unsigned command)
{
    return (command & 0x03c3) | ((command & 0x0038) >> 1) | ((command & 4) << 3);
}

/* MC68040 revision $41 busy frame with a pending writeback-stage exception. */
static inline void fpu_e3_frame(uint8* frame, unsigned capacity, uint32 pc, unsigned command, floatx80 source,
                                unsigned source_tag, floatx80 target, int target_wrapped, FPUdivision division)
{
    for (unsigned i = 0; i < capacity; ++i)
        frame[i] = 0;
    fpu_frame_value(frame, 0, 4, 0x41600000);
    fpu_frame_value(frame, 0x28, 4, pc);
    fpu_frame_value(frame, 0x34, 2, fpu_encode_writeback_command(command));
    frame[0x3c] = (source_tag ? source_tag : fpu_operand_tag(source)) | division.grs;
    frame[0x3d] = division.sticky << 7;
    fpu_frame_value(frame, 0x40, 2, command);
    frame[0x44] = target_wrapped ? 0x10 : fpu_operand_tag(target);
    frame[0x45] = division.exponent15 << 4;
    frame[0x48] = 2;
    fpu_frame_extended(frame, 0x18, division.writeback);
    fpu_frame_extended(frame, 0x4c, target);
    fpu_frame_extended(frame, 0x58, source);
}

/* A conversion-unit operation already completed by FPSP can carry an E3
   notification without WBTEMP. CMDREG1 names the unpacked extended input. */
static inline int fpu_fpsp_decimal_notification(const uint8* frame, unsigned command, unsigned command3)
{
    if ((frame[0x48] & 6) != 2 || !fpu_fpsp_input_inexact(frame) || (command & 0xfc00) != 0x4800 ||
        command3 != fpu_encode_writeback_command(command) || (frame[0x3c] & 7) || (frame[0x3d] & 0x80))
        return 0;
    for (unsigned i = 0x18; i < 0x24; ++i)
        if (frame[i])
            return 0;
    unsigned operation = command & 127, simple = operation & ~4u;
    return operation == 0 || operation == 0x18 || operation == 0x1a || operation == 0x3a || simple == 0x40 ||
           simple == 0x58 || simple == 0x5a;
}

static inline void fpu_frame_preserve_input_inexact(uint8* frame, uint32 fpsr)
{
    fpu_frame_value(frame, 0x24, 4, fpsr);
    frame[0x48] |= 1;
    frame[0x49] |= 0x80;
}

static inline unsigned fpu_writeback_operation(unsigned command)
{
    return (command & 0x43) | ((command & 0x20) >> 3) | ((command & 0x1c) << 1);
}

static inline int fpu_writeback_supported(unsigned operation)
{
    unsigned simple = operation & ~4u;
    return operation == 5 || operation == 0x20 || operation == 0x22 || operation == 0x23 || operation == 0x24 ||
           operation == 0x27 || operation == 0x28 || simple == 0x41 || simple == 0x60 || simple == 0x62 ||
           simple == 0x63 || simple == 0x68;
}

static inline int fpu_restore_writeback_operation(unsigned command, unsigned command3, int software_completed)
{
    unsigned operation = fpu_writeback_operation(command3);
    if (fpu_writeback_supported(operation))
        return operation;
    /* FPSP gen_except constructs CMDREG3 from CMDREG1 and supplies WBTEMP.
       A matching software command uses the entry FPCR for writeback. */
    if (software_completed && command3 == fpu_encode_writeback_command(command))
        return 0;
    return -1;
}

static inline floatx80 fpu_frame_writeback(const uint8* frame, unsigned operation, unsigned entry_precision)
{
    unsigned sign = (frame[0x18] & 0x80u) << 8;
    int exponent = (frame[0x18] & 0x7f) * 256 + frame[0x19];
    uint64 high = 0;
    for (unsigned i = 0x1c; i < 0x24; ++i)
        high = high << 8 | frame[i];
    uint64 low = (uint64)(frame[0x3c] & 3) << 62 | !!(frame[0x3d] & 0x80);
    /* WBTM66 is one bit above the stored mantissa. Shift it into the
       integer bit and retain the shifted guard, round and sticky bits. */
    if (frame[0x3c] & 4) {
        low = (high << 63) | (low >> 1) | (low & 1);
        high = UINT64_C(0x8000000000000000) | (high >> 1);
        ++exponent;
    }
    unsigned precision = operation == 0x24 || operation == 0x27 ? 96
                         : operation & 0x40                     ? operation & 4 ? 64 : 32
                                                                : entry_precision;
    return fpu_intermediate(sign, exponent, high, low, precision).result;
}

static FPUdivision fpu_calculate_ex(floatx80 destination, floatx80 source, unsigned operation, unsigned precision,
                                    int destination_exponent, int source_exponent)
{
    /* FSGL instructions use a 24-bit mantissa and extended exponent range.
     96 is internal shorthand for that combination, not a storage format. */
    if (operation == 0x24 || operation == 0x27) {
        if (source_exponent != 0x7fff)
            source.low &= UINT64_C(0xffffff0000000000);
        if (destination_exponent != 0x7fff)
            destination.low &= UINT64_C(0xffffff0000000000);
        operation = operation == 0x24 ? 0x20 : 0x23;
        precision = 96;
    }
    if (operation == 0x20)
        return fpu_divide_ex(destination, source, precision, destination_exponent, source_exponent);
    FPUdivision value = {0};
    if (source_exponent == 0x7fff ||
        ((operation == 0x22 || operation == 0x23 || operation == 0x28) && destination_exponent == 0x7fff) ||
        (operation == 4 && (source.high & 0x8000) && source.low)) {
        if (source_exponent < 0)
            source.high = (source.high & 0x8000) | 0x3fff;
        if (destination_exponent < 0)
            destination.high = (destination.high & 0x8000) | 0x3fff;
        switch (operation) {
        case 4:
            value.result = floatx80_sqrt(source);
            break;
        case 0x22:
            value.result = floatx80_add(destination, source);
            break;
        case 0x23:
            value.result = floatx80_mul(destination, source);
            break;
        case 0x28:
            value.result = floatx80_sub(destination, source);
            break;
        default:
            if (operation == 0x18)
                source.high &= 0x7fff;
            if (operation == 0x1a)
                source.high ^= 0x8000;
            value.result = floatx80_mul(source, int32_to_floatx80(1));
            break;
        }
        value.condition = value.result;
        return value;
    }
    unsigned sign = source.high & 0x8000;
    int exponent = source_exponent;
    uint64 high = source.low, low = 0;
    if (operation == 0x18)
        sign = 0;
    else if (operation == 0x1a)
        sign ^= 0x8000;
    else if (operation == 0x23) {
        sign ^= destination.high & 0x8000;
        exponent += destination_exponent - 0x3fff + 1;
        mul64To128(destination.low, source.low, &high, &low);
    }
    else if (operation == 0x22 || operation == 0x28) {
        if (operation == 0x28)
            sign ^= 0x8000;
        unsigned a_sign = destination.high & 0x8000;
        int a_exponent = destination_exponent;
        uint64 a_high = destination.low, a_low = 0;
        /* Zero has no exponent. Keep the other operand's actual exponent. */
        if (!a_high)
            a_exponent = exponent;
        if (!high)
            exponent = a_exponent;
        int difference = a_exponent - exponent;
        if (difference > 0) {
            shift128RightJamming(high, low, difference > 128 ? 128 : difference, &high, &low);
            exponent = a_exponent;
        }
        else if (difference < 0)
            shift128RightJamming(a_high, a_low, difference < -128 ? 128 : -difference, &a_high, &a_low);
        if (sign == a_sign) {
            uint64 original = high;
            add128(a_high, a_low, high, low, &high, &low);
            if (high < original || (high == original && low < a_low)) {
                shift128RightJamming(high, low, 1, &high, &low);
                high |= UINT64_C(1) << 63;
                ++exponent;
            }
        }
        else if (lt128(high, low, a_high, a_low)) {
            sub128(a_high, a_low, high, low, &high, &low);
            sign = a_sign;
        }
        else
            sub128(high, low, a_high, a_low, &high, &low);
        if (!(high | low) && sign != a_sign)
            sign = float_rounding_mode == float_round_down ? 0x8000 : 0;
    }
    else if (operation == 4 && high) {
        int unbiased = exponent - 0x3fff;
        unsigned parity = (unsigned)unbiased & 1;
        exponent = (unbiased - (int)parity) / 2 + 0x3fff;
        unsigned shift = 67 + parity;
        uint64 root_high = 0, root_low = 0, rem_high = 0, rem_low = 0;
        /* Restoring integer square root. The radicand is the 64-bit source
         shifted by 67/68, yielding 66 root bits plus an exact remainder. */
        for (int pair = 65; pair >= 0; --pair) {
            unsigned digit = 0;
            for (int bit = pair * 2 + 1; bit >= pair * 2; --bit)
                digit =
                    digit * 2 + (bit >= (int)shift && bit < (int)shift + 64 ? (source.low >> (bit - shift)) & 1 : 0);
            shortShift128Left(rem_high, rem_low, 2, &rem_high, &rem_low);
            rem_low |= digit;
            uint64 trial_high, trial_low;
            shortShift128Left(root_high, root_low, 2, &trial_high, &trial_low);
            trial_low |= 1;
            int take = !lt128(rem_high, rem_low, trial_high, trial_low);
            if (take)
                sub128(rem_high, rem_low, trial_high, trial_low, &rem_high, &rem_low);
            shortShift128Left(root_high, root_low, 1, &root_high, &root_low);
            root_low |= take;
        }
        high = (root_high << 62) | (root_low >> 2);
        low = (root_low << 62) | !!(rem_high | rem_low);
        sign = 0;
    }
    return fpu_intermediate(sign, exponent, high, low, precision);
}

static FPUdivision fpu_calculate(floatx80 destination, floatx80 source, unsigned operation, unsigned precision)
{
    return fpu_calculate_ex(destination, source, operation, precision, destination.high & 0x7fff, source.high & 0x7fff);
}
#endif
