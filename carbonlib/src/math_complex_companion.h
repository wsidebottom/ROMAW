/*+===================================================================
  File:      math_complex_companion.h

  Summary:   Native System 9 MathLib operations.

  Classes:   None.

  Functions: Private MathLib PowerPC frame handlers.

  Origin:    System 9 MathLib fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MATH_COMPLEX_COMPANION_H
#define ROMAW_CARBON_MATH_COMPLEX_COMPANION_H

static int math_complex_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                            ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MathLib", name, reference)) {
        *reference = (ROMlib_carbon_reference){0};
        return 1;
    }
    if (reference->code_offset == offset && reference->code_size == 0x17bc0 && reference->toc &&
        reference->toc_offset == 0x34cc && reference->toc_size == 0x27c)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

#include <complex.h>

typedef _Complex double carbon_complex_value;

static double math_complex_double(uint64 bits)
{
    double number;
    memcpy(&number, &bits, sizeof number);
    return number;
}

static uint64 math_complex_bits(double number)
{
    uint64 bits;
    memcpy(&bits, &number, sizeof bits);
    return bits;
}

static carbon_complex_value math_complex_value(double real, double imaginary)
{
    carbon_complex_value value;
    __real__ value = real;
    __imag__ value = imaginary;
    return value;
}

static int math_complex_read(const ROMlib_carbon_ppc_frame* call, unsigned first, carbon_complex_value* value)
{
    uint32 part[4];
    for (unsigned i = 0; i < NELEM(part); ++i) {
        if (!ROMlib_carbon_frame_word(call, first + i, &part[i]))
            return 0;
    }
    *value = math_complex_value(math_complex_double((uint64)part[0] << 32 | part[1]),
                                math_complex_double((uint64)part[2] << 32 | part[3]));
    return 1;
}

static void math_complex_write(void* output, carbon_complex_value value)
{
    const uint64 real = math_complex_bits(creal(value)), imaginary = math_complex_bits(cimag(value));
    const uint32 parts[] = {CL((uint32)(real >> 32)), CL((uint32)real), CL((uint32)(imaginary >> 32)),
                            CL((uint32)imaginary)};
    memcpy(output, parts, sizeof parts);
}

static bool math_complex_special(carbon_complex_value value)
{
    return !isfinite(creal(value)) || !isfinite(cimag(value));
}

static int math_complex_unary(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                              carbon_complex_value (*function)(carbon_complex_value))
{
    carbon_complex_value value;
    if (!math_complex_read(call, 1, &value))
        return 0;
    if (reference->function && math_complex_special(value))
        return ROMlib_carbon_invoke_frame(reference->function, call);
    void* output = ROMlib_carbon_guest_memory(call->words[0], 16, 1);
    math_host_environment saved;
    if (!output || !ROMlib_carbon_math_begin_host(&saved, call->fpscr))
        return 0;
    math_complex_write(output, function(value));
    ROMlib_carbon_math_finish_host(call, &saved);
    return 1;
}

static int math_complex_evaluate(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                 carbon_complex_value left, carbon_complex_value right,
                                 carbon_complex_value (*function)(carbon_complex_value, carbon_complex_value))
{
    if (reference->function && (math_complex_special(left) || math_complex_special(right)))
        return ROMlib_carbon_invoke_frame(reference->function, call);
    void* output = ROMlib_carbon_guest_memory(call->words[0], 16, 1);
    math_host_environment saved;
    if (!output || !ROMlib_carbon_math_begin_host(&saved, call->fpscr))
        return 0;
    math_complex_write(output, function(left, right));
    ROMlib_carbon_math_finish_host(call, &saved);
    return 1;
}

static int math_complex_binary(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                               carbon_complex_value (*function)(carbon_complex_value, carbon_complex_value))
{
    carbon_complex_value left, right;
    return math_complex_read(call, 1, &left) && math_complex_read(call, 5, &right) &&
           math_complex_evaluate(call, reference, left, right, function);
}

static int math_complex_real_argument(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                      bool real_first, bool integer,
                                      carbon_complex_value (*function)(carbon_complex_value, carbon_complex_value))
{
    carbon_complex_value value;
    if (!math_complex_read(call, real_first ? 3 : 1, &value))
        return 0;
    const double real = integer ? (int32)call->words[5] : math_complex_double(call->floating[0]);
    const carbon_complex_value scalar = math_complex_value(real, 0);
    return real_first ? math_complex_evaluate(call, reference, scalar, value, function)
                      : math_complex_evaluate(call, reference, value, scalar, function);
}

static int math_complex_scalar(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                               double (*function)(double, double))
{
    carbon_complex_value value;
    if (!math_complex_read(call, 0, &value))
        return 0;
    if (reference->function && math_complex_special(value))
        return ROMlib_carbon_invoke_frame(reference->function, call);
    math_host_environment saved;
    if (!ROMlib_carbon_math_begin_host(&saved, call->fpscr))
        return 0;
    call->floating[0] = math_complex_bits(function(creal(value), cimag(value)));
    ROMlib_carbon_math_finish_host(call, &saved);
    return 1;
}

static carbon_complex_value math_complex_add(carbon_complex_value left, carbon_complex_value right)
{
    return math_complex_value(creal(left) + creal(right), cimag(left) + cimag(right));
}

static carbon_complex_value math_complex_subtract(carbon_complex_value left, carbon_complex_value right)
{
    return math_complex_value(creal(left) - creal(right), cimag(left) - cimag(right));
}

static carbon_complex_value math_complex_multiply(carbon_complex_value left, carbon_complex_value right)
{
    const double a = creal(left), b = cimag(left), c = creal(right), d = cimag(right);
    const volatile double ac = a * c, bd = b * d, ad = a * d, bc = b * c;
    return math_complex_value(ac - bd, ad + bc);
}

static carbon_complex_value math_complex_divide(carbon_complex_value left, carbon_complex_value right)
{
    return left / right;
}

static carbon_complex_value math_complex_square(carbon_complex_value value)
{
    const double real = creal(value), imaginary = cimag(value);
    const double cross = real * imaginary;
    return math_complex_value((real - imaginary) * (real + imaginary), cross + cross);
}

static carbon_complex_value math_complex_power(carbon_complex_value base, carbon_complex_value exponent)
{
    return cexp(math_complex_multiply(clog(base), exponent));
}

static carbon_complex_value math_complex_real_power(carbon_complex_value base, carbon_complex_value exponent)
{
    const carbon_complex_value logarithm = clog(base);
    return cexp(math_complex_value(creal(logarithm) * creal(exponent), cimag(logarithm) * creal(exponent)));
}

static carbon_complex_value math_complex_real_base_power(carbon_complex_value base, carbon_complex_value exponent)
{
    const double logarithm = log(creal(base));
    return cexp(math_complex_value(logarithm * creal(exponent), logarithm * cimag(exponent)));
}

static double math_complex_argument(double real, double imaginary)
{
    return atan2(imaginary, real);
}

static int carbon_math_complex_cadd(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cadd", 0x12470, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_binary(call, &reference, math_complex_add);
}

static int carbon_math_complex_csub(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("csub", 0x124c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_binary(call, &reference, math_complex_subtract);
}

static int carbon_math_complex_cmul(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cmul", 0x12518, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_binary(call, &reference, math_complex_multiply);
}

static int carbon_math_complex_cdiv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cdiv", 0x1257c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_binary(call, &reference, math_complex_divide);
}

static int carbon_math_complex_cxpwry(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cxpwry", 0x13e00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_binary(call, &reference, math_complex_power);
}

static int carbon_math_complex_csquare(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("csquare", 0x127a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, math_complex_square);
}

static int carbon_math_complex_csqrt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("csqrt", 0x12e18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, csqrt);
}

static int carbon_math_complex_cLog(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cLog", 0x12f84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, clog);
}

static int carbon_math_complex_csin(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("csin", 0x13100, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, csin);
}

static int carbon_math_complex_ccos(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("ccos", 0x13370, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, ccos);
}

static int carbon_math_complex_csinh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("csinh", 0x135e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, csinh);
}

static int carbon_math_complex_ccosh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("ccosh", 0x13858, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, ccosh);
}

static int carbon_math_complex_cexp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cexp", 0x13ac8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, cexp);
}

static int carbon_math_complex_ctanh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("ctanh", 0x13eb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, ctanh);
}

static int carbon_math_complex_ctan(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("ctan", 0x14034, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, ctan);
}

static int carbon_math_complex_casin(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("casin", 0x141b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, casin);
}

static int carbon_math_complex_casinh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("casinh", 0x14400, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, casinh);
}

static int carbon_math_complex_cacos(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cacos", 0x1465c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, cacos);
}

static int carbon_math_complex_cacosh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cacosh", 0x148a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, cacosh);
}

static int carbon_math_complex_catan(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("catan", 0x14ae4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, catan);
}

static int carbon_math_complex_catanh(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("catanh", 0x14d44, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_unary(call, &reference, catanh);
}

static int carbon_math_complex_cabs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cabs", 0x12994, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_scalar(call, &reference, hypot);
}

static int carbon_math_complex_carg(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("carg", 0x12b20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_scalar(call, &reference, math_complex_argument);
}

static int carbon_math_complex_xdivc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("xdivc", 0x12670, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_real_argument(call, &reference, true, false, math_complex_divide);
}

static int carbon_math_complex_cepwry(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cepwry", 0x13c38, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_real_argument(call, &reference, true, false, math_complex_real_base_power);
}

static int carbon_math_complex_cxpwri(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cxpwri", 0x13cb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_real_argument(call, &reference, false, true, math_complex_real_power);
}

static int carbon_math_complex_cxpwre(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cxpwre", 0x13d64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return math_complex_real_argument(call, &reference, false, false, math_complex_real_power);
}

static int carbon_math_complex_cconj(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = math_complex_companion_reference("cconj", 0x14fa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32* output = ROMlib_carbon_guest_memory(call->words[0], 16, 1);
    if (!output)
        return 0;
    const uint32 result[] = {CL(call->words[1]), CL(call->words[2]), CL(call->words[3] ^ UINT32_C(0x80000000)),
                             CL(call->words[4])};
    memcpy(output, result, sizeof result);
    return 1;
}

#undef complex
#undef I

#endif
