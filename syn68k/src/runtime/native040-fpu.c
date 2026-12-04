/*+===================================================================
  File:      native040-fpu.c

  Summary:   Instantiate closed floating arithmetic and conversion roots with invocation-local SoftFloat state.

  Classes:   None.

  Functions: Build-time native040_fadd/fsub/fmul/fdiv/fsqrt/fmove/fabs/fneg/fsgldiv/fsglmul/fcmp/ftst roots;
             native040_from_i32/from_f32/from_f64 and native040_to_i32/to_i16/to_i8/to_f32/to_f64 roots.

  Origin:    Original ARDI Executor direct 68040 lowering; uses maintained MMU and floating arithmetic.

  Copyright and Legal notices: Applicable license: syn68k/COPYING.
===================================================================+*/

/* SPDX-License-Identifier: GPL-2.0-or-later */

#include "native040-control.h"
#include "fpu-captured.h"

/* Reserve an invocation base throughout the closed image. Entry trampolines
   save the caller's R12 and establish it before any arithmetic executes. No
   compiled runtime/SoftFloat globals are referenced by these templates. */
register Syn68kNative040FPU* native_fpu __asm__("r12");
#define SYN68K_SOFTFLOAT_CONTEXT 1
#define float_exception_flags (native_fpu->flags)
#define float_rounding_mode (native_fpu->rounding)
#define floatx80_rounding_precision (native_fpu->precision)
#define float_detect_tininess (native_fpu->tininess)
#include "../../third_party/softfloat/softfloat.c"
#include "fpu_arithmetic.h"
#include "fpu_convert.h"

static uint32 restore_long(const uint8* bytes)
{
    return (uint32)bytes[0] << 24 | (uint32)bytes[1] << 16 | (uint32)bytes[2] << 8 | bytes[3];
}

static floatx80 restore_operand(const uint8* bytes)
{
    return (floatx80){restore_long(bytes) >> 16, (uint64)restore_long(bytes + 4) << 32 | restore_long(bytes + 8)};
}

static int restore_supported_operand(floatx80 operand, int exponent)
{
    if (!exponent && !operand.low)
        return 1;
    if (exponent == 0x7fff)
        return 1;
    return operand.low >> 63;
}

static int restore_arithmetic(const uint8* frame, unsigned size, unsigned operation, FPUdivision* result,
                              unsigned* status, unsigned* accrued)
{
    unsigned precision = native_fpu->precision, base = operation;
    if (operation & 0x40) {
        precision = operation & 4 ? 64 : 32;
        switch (operation & ~4u) {
        case 0x40:
            base = 0;
            break;
        case 0x41:
            base = 4;
            break;
        case 0x58:
            base = 0x18;
            break;
        case 0x5a:
            base = 0x1a;
            break;
        case 0x60:
            base = 0x20;
            break;
        case 0x62:
            base = 0x22;
            break;
        case 0x63:
            base = 0x23;
            break;
        case 0x68:
            base = 0x28;
            break;
        default:
            return 0;
        }
    }
    else if (!operation)
        precision = 80;
    else if (operation == 5)
        base = 4;
    floatx80 source = restore_operand(frame + size - 12), target = restore_operand(frame + size - 24);
    int uses_target =
        base == 0x20 || base == 0x22 || base == 0x23 || base == 0x28 || base == 0x24 || base == 0x27 || base == 0x38;
    int se = operand_frame_exponent(source, frame[size - 40]);
    int te = operand_frame_exponent(target, frame[size - 32]);
    if (!restore_supported_operand(source, se) || (uses_target && !restore_supported_operand(target, te)))
        return 0;
    int source_nan = se == 0x7fff && (source.low << 1);
    int target_nan = uses_target && te == 0x7fff && (target.low << 1);
    int signaling =
        (source_nan && floatx80_is_signaling_nan(source)) || (target_nan && floatx80_is_signaling_nan(target));
    if (signaling)
        native_fpu->flags |= float_flag_invalid;
    if (base == 0x38 && (source_nan || target_nan))
        *result = (FPUdivision){.result = {0x7fff, UINT64_MAX}};
    else if (base == 0x38)
        *result = (FPUdivision){.result = fpu_compare_ordered(target, source, te, se)};
    else if (base != 0x3a && (source_nan || target_nan)) {
        *result = (FPUdivision){.result = target_nan ? target : source};
        result->result.low |= UINT64_C(0x4000000000000000);
    }
    else if (base == 0x3a) {
        if (se < 0)
            source.high = (source.high & 0x8000) | 0x3fff;
        *result = (FPUdivision){.result = source};
    }
    else
        *result = fpu_calculate_ex(target, source, base, precision, te, se);
    unsigned flags = native_fpu->flags;
    if (flags &
        ~(float_flag_inexact | float_flag_invalid | float_flag_divbyzero | float_flag_overflow | float_flag_underflow))
        return 0;
    *status = fpu_arithmetic_status(flags, result->status | *status, signaling, accrued);
    return 1;
}

/* The E3 writeback is older than E1. An E1 move-out can retain an
   exception, but its arithmetic and destination writes have completed. */
static void restore_writeback(Syn68kNative040Restore* packet)
{
    packet->applied = 0;
    unsigned size = packet->size;
    if (!packet->cpu || (size != 52 && size != 100))
        return;
    const uint8* image = packet->image;
    unsigned command = image[size - 36] * 256u + image[size - 35];
    unsigned stages = image[size - 28] & 6;
    int moveout = command >> 13 == 3;
    int arithmetic = fpu_restore_arithmetic(command);
    int software = syn68k_fpu_fpsp_command(command);
    int unsupported = syn68k_fpu_restore_unsupported(image, size, stages, command);
    int software_frame = (image[size - 28] & 1) && (image[size - 27] & 0x80);
    int software_completed = software && software_frame;
    int conversion = size == 100 && image[8] == 0xfe;
    /* A stale conversion marker without an arithmetic command leaves a
       stage-free frame quiescent, just like the checked restore. */
    if ((!stages && !conversion) || ((stages & 4) && !moveout && !arithmetic && !software && !unsupported) ||
        ((stages & 2) && size != 100))
        return;
    unsigned format = command >> 10 & 7;
    unsigned nonmaskable = 0x1800; // Overflow and underflow.
    if (moveout && (format == 0 || format == 4 || format == 6))
        nonmaskable |= 0x6000; // Integer move-outs also retain SNAN and OPERR.
    Syn68kFPUState* fpu = &packet->cpu->fpu;
    unsigned pending = stages ? fpu_exception_vector(fpu->fpsr & (fpu->fpcr | nonmaskable)) : 0;

    if (unsupported)
        pending = 55;
    else if (software && !software_completed && stages == 4)
        pending = 11;
    unsigned precision = packet->entry_fpcr >> 6 & 3;
    native_fpu->precision = precision == 1 ? 32 : precision == 2 ? 64 : 80;
    native_fpu->rounding = packet->entry_fpcr >> 4 & 3;
    floatx80 writeback = {0};
    unsigned writeback_reg = 8;
    int decimal_notification = 0;
    if (stages & 2) {
        unsigned command3 = image[0x34] * 256u + image[0x35];
        int operation = fpu_restore_writeback_operation(command, command3, software_completed);
        unsigned older_pending = fpu_e3_pending_vector(fpu->fpsr, fpu->fpcr, software_frame);
        decimal_notification = fpu_fpsp_decimal_notification(image, command, command3);
        // Deferred E3 delivery does not consume WBTEMP.
        if (operation < 0 && !decimal_notification && !(software_completed && older_pending))
            return;
        if (older_pending)
            pending = older_pending;
        else {
            if (!decimal_notification) {
                writeback = fpu_frame_writeback(image, operation, native_fpu->precision);
                writeback_reg = command3 >> 7 & 7;
            }
            stages &= ~2u;
            if (!stages)
                pending = 0;
            else if (software && !unsupported && !software_completed)
                pending = 11;
        }
    }
    else if ((moveout && pending == 50) || ((stages & 4) && arithmetic && pending && (pending < 49 || pending > 55)))
        return; // Invalid stages use the checked format exception.
    int replay = arithmetic && !pending && ((stages & 4) || conversion);
    FPUdivision result;
    unsigned replay_status = replay && conversion ? fpu->fpsr & fpu_fpsp_input_inexact(image) : 0;
    unsigned replay_accrued = 0;
    if (replay && !restore_arithmetic(image, size, command & 127, &result, &replay_status, &replay_accrued))
        return;
    unsigned replay_vector = fpu_exception_vector(replay_status & (fpu->fpcr | FP_OVFL | FP_UNFL));
    for (unsigned i = 0; i < size; ++i)
        fpu->frame[i] = image[i];
    if (writeback_reg < 8) {
        fpu->regs[writeback_reg].exponent = writeback.high;
        fpu->regs[writeback_reg].significand = writeback.low;
    }
    if (writeback_reg < 8 || (decimal_notification && !pending))
        fpu->frame[0x48] &= ~2u;
    if (replay) {
        unsigned reg = command >> 7 & 7;
        unsigned operation = command & 127;
        if (replay_vector == 49 || (!replay_vector && operation != 0x38 && operation != 0x3a)) {
            fpu->regs[reg].exponent = result.result.high;
            fpu->regs[reg].significand = result.result.low;
        }
        if (size == 100)
            fpu->fpiar = restore_long(image + 0x28);
        floatx80 condition = result.finite ? result.condition : result.result;
        unsigned flags = condition.high & 0x8000 ? 0x08000000 : 0;
        if ((condition.high & 0x7fff) == 0x7fff)
            flags |= (condition.low << 1) ? 0x01000000 : 0x02000000;
        else if (!(condition.high & 0x7fff) && !condition.low)
            flags |= 0x04000000;
        fpu->fpsr = (fpu->fpsr & 0x00ff00ff) | flags | replay_status | replay_accrued;
    }
    if (replay_vector) {
        floatx80 source = restore_operand(image + size - 12);
        floatx80 target = restore_operand(image + size - 24);
        if ((command & 127) == 4)
            command |= 1; // The E1 frame records the internal square-root command.
        unsigned source_tag = image[size - 40] & 0xf0;
        int target_wrapped = operand_frame_exponent(target, image[size - 32]) < 0;
        int rounding_exception = fpu_rounding_exception(replay_vector);
        if (rounding_exception && fpu_writeback_supported(command & 127)) {
            fpu->frame_size = 100;
            fpu_e3_frame(fpu->frame, sizeof fpu->frame, fpu->fpiar, command, source, source_tag, target, target_wrapped,
                         result);
            if (replay_status & FP_INEX1)
                fpu_frame_preserve_input_inexact(fpu->frame, fpu->fpsr);
        }
        else {
            fpu->frame_size = 52;
            fpu_e1_frame(fpu->frame, sizeof fpu->frame, command, source, source_tag, target, target_wrapped);
            if (rounding_exception && result.finite)
                fpu_frame_extended(fpu->frame, 28, result.writeback);
        }
        fpu->pending_vector = replay_vector;
        fpu->null_state = 0;
        packet->applied = 1;
        return;
    }
    fpu->frame_size = stages && pending ? size : 0;
    fpu->pending_vector = stages ? pending : 0;
    fpu->null_state = 0;
    packet->applied = 1;
}

static void calculate(unsigned operation)
{
    floatx80 source = {native_fpu->source.high, native_fpu->source.low};
    floatx80 target = {native_fpu->target.high, native_fpu->target.low};
    FPUdivision result = {0};
    /* Flat native instructions reuse the invocation packet. */
    native_fpu->signaling = 0;
    if (operation == 0x38 || operation == 0x3a) {
        int source_nan = (source.high & 0x7fff) == 0x7fff && (source.low << 1);
        int target_nan = (target.high & 0x7fff) == 0x7fff && (target.low << 1);
        result.result = source;
        if ((source_nan && floatx80_is_signaling_nan(source)) ||
            (operation == 0x38 && target_nan && floatx80_is_signaling_nan(target))) {
            native_fpu->signaling = 1;
            float_exception_flags |= float_flag_invalid;
        }
        if (operation == 0x38) {
            if (source_nan || target_nan)
                result.result = (floatx80){0x7fff, UINT64_MAX};
            else
                result.result = fpu_compare_ordered(target, source, target.high & 0x7fff, source.high & 0x7fff);
        }
    }
    else {
        int dyadic = operation == 0x20 || operation == 0x22 || operation == 0x23 || operation == 0x28 ||
                     operation == 0x24 || operation == 0x27;
        int source_special = (source.high & 0x7fff) == 0x7fff;
        int source_nan = source_special && (source.low << 1);
        int target_nan = dyadic && (target.high & 0x7fff) == 0x7fff && (target.low << 1);
        if (source_nan || target_nan) {
            /* The 68040 prefers the destination NaN, keeping its sign and J bit. */
            result.result = target_nan ? target : source;
            result.result.low |= UINT64_C(0x4000000000000000);
            if ((source_nan && floatx80_is_signaling_nan(source)) ||
                (target_nan && floatx80_is_signaling_nan(target))) {
                native_fpu->signaling = 1;
                float_exception_flags |= float_flag_invalid;
            }
        }
        else if (!operation && native_fpu->precision == 80)
            result.result = source; // Plain FMOVE transfers the extended encoding without rounding.
        else
            result = fpu_calculate(target, source, operation, native_fpu->precision);
    }
    native_fpu->result = (Syn68kNative040Float){result.result.high, result.result.low};
    native_fpu->condition = (Syn68kNative040Float){result.condition.high, result.condition.low};
    native_fpu->writeback = (Syn68kNative040Float){result.writeback.high, result.writeback.low};
    native_fpu->status = result.status;
    native_fpu->grs = result.grs;
    native_fpu->sticky = result.sticky;
    native_fpu->exponent15 = result.exponent15;
    native_fpu->finite = result.finite;
}

#if defined(_WIN32)
#define ROOT_ENTER "push %r12\nmov %rcx,%r12\nsub $32,%rsp\n"
#define ROOT_LEAVE "add $32,%rsp\npop %r12\nret\n"
#else
#define ROOT_ENTER "push %r12\nmov %rdi,%r12\n"
#define ROOT_LEAVE "pop %r12\nret\n"
#endif
#define ENTRY(name, expression)                                                     \
    __attribute__((used, noinline)) void native040_##name##_body(void)              \
    {                                                                               \
        expression;                                                                 \
    }                                                                               \
    __asm__(".text\n.p2align 4\n.globl native040_" #name "\nnative040_" #name ":\n" \
            "endbr64\n" ROOT_ENTER "call native040_" #name "_body\n" ROOT_LEAVE);

ENTRY(restore_writeback, restore_writeback((Syn68kNative040Restore*)native_fpu))
#define ROOT(name, operation) ENTRY(name, calculate(operation))

ROOT(fadd, 0x22)
ROOT(fsub, 0x28)
ROOT(fmul, 0x23)
ROOT(fdiv, 0x20)
ROOT(fsqrt, 4)
ROOT(fmove, 0)
ROOT(fabs, 0x18)
ROOT(fneg, 0x1a)
ROOT(fsgldiv, 0x24)
ROOT(fsglmul, 0x27)

ROOT(fcmp, 0x38)
ROOT(ftst, 0x3a)

static void source_result(FPUSource source)
{
    native_fpu->status = 0;
    native_fpu->result = (Syn68kNative040Float){source.value.high, source.value.low};
    native_fpu->unsupported = source.unsupported;
    native_fpu->signaling = source.signaling;
    native_fpu->source_tag = source.source_tag;
}

static void integer_destination(unsigned width)
{
    floatx80 rounded, source = {native_fpu->source.high, native_fpu->source.low};
    native_fpu->status = 0;
    native_fpu->signaling = floatx80_is_signaling_nan(source);
    native_fpu->bits = (int64)fpu_integer_destination(source, width, &rounded);
    native_fpu->result = (Syn68kNative040Float){rounded.high, rounded.low};
}

static void floating_destination(unsigned precision)
{
    floatx80 source = {native_fpu->source.high, native_fpu->source.low};
    native_fpu->signaling = floatx80_is_signaling_nan(source);
    FPUdivision range = fpu_calculate(source, source, 0, precision);
    floatx80 intermediate = range.status == 0x1000 ? range.result : source;
    native_fpu->status = range.status;
    native_fpu->result = (Syn68kNative040Float){intermediate.high, intermediate.low};
    native_fpu->bits = precision == 32 ? floatx80_to_float32(source) : floatx80_to_float64(source);
}

ENTRY(from_i32, source_result(((FPUSource){.value = int32_to_floatx80((int32)native_fpu->bits)})))
ENTRY(from_f32, source_result(fpu_single_source(native_fpu->bits)))
ENTRY(from_f64, source_result(fpu_double_source(native_fpu->bits)))
ENTRY(to_i32, integer_destination(32))
ENTRY(to_i16, integer_destination(16))
ENTRY(to_i8, integer_destination(8))
ENTRY(to_f32, floating_destination(32))
ENTRY(to_f64, floating_destination(64))
