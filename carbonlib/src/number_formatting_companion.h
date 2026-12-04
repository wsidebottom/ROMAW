/*+===================================================================
  File:      number_formatting_companion.h

  Summary:   Native Pascal string and integer conversions.

  Origin:    System 9 NumberFormatting fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_NUMBER_FORMATTING_COMPANION_H
#define ROMAW_CARBON_NUMBER_FORMATTING_COMPANION_H

static int number_formatting_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("NumberFormatting", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3970 && reference->toc &&
        reference->toc_offset == 0x58 && reference->toc_size == 0x190)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_number_formatting__StringToNum(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = number_formatting_reference("__StringToNum", 0x1820, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 input = call->words[0];
    const Byte* text = input ? ROMlib_carbon_try_guest_memory(input, 1, 0) : NULL;
    if (!text)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const unsigned length = text[0];
    text = ROMlib_carbon_try_guest_memory(input, length + 1, 0);
    if (!text)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 value = 0;
    if (length) {
        const bool negative = text[1] == '-';
        const bool signed_text = negative || text[1] == '+';
        for (unsigned i = signed_text ? 2 : 1; i <= length; ++i)
            value = 10 * value + (text[i] & 15);
        if (negative)
            value = 0u - value;
    }
    return cfp_write(call->words[1], value);
}

static int carbon_number_formatting__NumToString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = number_formatting_reference("__NumToString", 0x18b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 raw = call->words[0];
    const bool negative = (int32)raw < 0;
    uint32 magnitude = negative ? 0u - raw : raw;
    Byte digits[10];
    unsigned count = 0;
    do {
        digits[count++] = '0' + magnitude % 10;
        magnitude /= 10;
    } while (magnitude);
    const unsigned length = count + negative;
    Byte* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], length + 1, 1) : NULL;
    if (!output)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    output[0] = length;
    if (negative)
        output[1] = '-';
    for (unsigned i = 0; i < count; ++i)
        output[1 + negative + i] = digits[count - i - 1];
    return 1;
}

#endif
