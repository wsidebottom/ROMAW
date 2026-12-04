/*+===================================================================
  File:      text_companion.h

  Summary:   Native Text utility entries for the System 9 TextUtils fragment.

  Classes:   None.

  Functions: Private TextUtils PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 TextUtils PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TEXT_COMPANION_H
#define ROMAW_CARBON_TEXT_COMPANION_H

static int text_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                    ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("TextUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3c20 && reference->toc &&
        reference->toc_offset == 0x88 && reference->toc_size == 0x264)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int text_companion_convert_byte(const ROMlib_carbon_reference* reference, Byte* value, bool strip, bool upper)
{
    if (strip && *value >= 0x80 && *value <= 0xd8 &&
        !toolbox_utils_read_byte((US_TO_SYN68K(reference->toc) + 0x150) + *value - 0x80, value))
        return 0;
    if (upper && *value >= 0x60 && *value <= 0xcf)
        return toolbox_utils_read_byte((US_TO_SYN68K(reference->toc) + 0xe0) + *value - 0x60, value);
    return 1;
}

static int text_companion_upper(const ROMlib_carbon_reference* reference, uint32 address, uint16 length, bool strip)
{
    if (!length)
        return 1;
    Byte* bytes = ROMlib_carbon_guest_memory(address, length, 1);
    if (!bytes)
        return 0;
    for (uint32 index = 0; index < length; ++index)
        if (!text_companion_convert_byte(reference, &bytes[index], strip, true))
            return 0;
    return 1;
}

static int text_companion_weight(const ROMlib_carbon_reference* reference, Byte byte, uint16* weight)
{
    if (byte >= 0x80 && byte <= 0xd8) {
        uint32 table;
        return cfp_get(US_TO_SYN68K(reference->toc) - 4, &table) &&
               toolbox_utils_read_half(table + 2 * (byte - 0x80), weight);
    }
    if (byte == 0x60)
        *weight = 0x6100;
    else if (byte >= 0x61 && byte <= 0x7a)
        *weight = ((byte - 0x20) << 8) | 0x80;
    else
        *weight = byte << 8;
    return 1;
}

static int text_companion_compare(const ROMlib_carbon_reference* reference, uint32 first, uint32 second,
                                  uint32 first_size, uint32 second_size, bool case_sensitive, bool accent_sensitive,
                                  uint32* result)
{
    const uint32 common_size = first_size < second_size ? first_size : second_size;
    *result = first_size == second_size ? 0 : first_size < second_size ? UINT32_MAX : 1;
    if (!common_size)
        return 1;
    const Byte* left = ROMlib_carbon_guest_memory(first, common_size, 0);
    const Byte* right = ROMlib_carbon_guest_memory(second, common_size, 0);
    if (!left || !right)
        return 0;
    for (uint32 index = 0; index < common_size; ++index) {
        Byte a = left[index], b = right[index];
        if (a == b)
            continue;
        uint16 x, y;
        if (!text_companion_convert_byte(reference, &a, !accent_sensitive, !case_sensitive) ||
            !text_companion_convert_byte(reference, &b, !accent_sensitive, !case_sensitive) ||
            !text_companion_weight(reference, a, &x) || !text_companion_weight(reference, b, &y))
            return 0;
        if (x != y) {
            *result = x < y ? UINT32_MAX : 1;
            break;
        }
    }
    return 1;
}

static int text_companion_compare_pascal(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                         bool equality)
{
    const uint32 first = call->words[0], second = call->words[1];
    Byte a, b;
    if (!toolbox_utils_read_byte(first, &a) || !toolbox_utils_read_byte(second, &b))
        return 0;
    if (equality && a != b) {
        call->words[0] = 0;
        return 1;
    }
    uint32 ordering;
    if (!text_companion_compare(reference, first + 1, second + 1, a, b, (Byte)call->words[2], (Byte)call->words[3],
                                &ordering))
        return 0;
    call->words[0] = equality ? ordering == 0 : ordering;
    return 1;
}

static int text_companion_compare_glue(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       bool equality)
{
    const uint32 options = call->words[0];
    const uint32 first_size = (int32_t)(int16_t)(call->words[3] >> 16);
    const uint32 second_size = (int32_t)(int16_t)call->words[3];
    if (equality && first_size != second_size) {
        call->words[0] = 1;
        return 1;
    }
    uint32 ordering;
    if (!text_companion_compare(reference, call->words[1], call->words[2], first_size, second_size,
                                (options & 0x400) != 0, (options & 0x200) == 0, &ordering))
        return 0;
    call->words[0] = equality ? ordering != 0 : ordering;
    return 1;
}

static int text_companion_transform(const ROMlib_carbon_reference* reference, uint32 text, int16_t length,
                                    int16_t script, uint16 operation, uint32* result)
{
    *result = 0;
    if (length <= 0)
        return 1;
    uint32 value;
    if (script >= 0) {
        const uint32 enabled[] = {(uint32)script, 4};
        if (!cfp_private(reference, 0x3b78, enabled, NELEM(enabled), &value))
            return 0;
        if (!value) {
            *result = UINT32_MAX;
            return 1;
        }
    }
    else if (script == -1 || script == -2) {
        const uint32 variable = 0x12;
        if (!cfp_private(reference, script == -1 ? 0x3b90 : 0x3a40, &variable, script == -1, &value))
            return 0;
        script = (int16_t)value;
    }
    else {
        *result = UINT32_MAX;
        return 1;
    }
    const uint32 flags[] = {(int32_t)script, 0x16};
    if (!cfp_private(reference, 0x3b78, flags, NELEM(flags), &value))
        return 0;
    const uint32 args[] = {text, (uint32)length, (int32_t)script, operation};
    return cfp_private(reference, (value & 2) ? 0xb10 : 0xba4, args, NELEM(args), result);
}

static int carbon_text___NewString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__NewString", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[0], &length))
        return 0;
    _Alignas(8) uint32 handle = 0;
    const uint32 args[] = {call->words[0], US_TO_SYN68K(&handle), length + 1u};
    uint32 error;
    if (!cfp_private(&reference, 0x39c8, args, NELEM(args), &error))
        return 0;
    call->words[0] = error ? 0 : CL(handle);
    return 1;
}

static int carbon_text___SetString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__SetString", 0x50, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[1], &length))
        return 0;
    const uint32 args[] = {call->words[1], call->words[0], length + 1u};
    return cfp_private(&reference, 0x39f8, args, NELEM(args), NULL);
}

static int carbon_text___GetString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__GetString", 0x88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {UINT32_C(0x53545220), (int32_t)(int16_t)call->words[0]};
    return cfp_private(&reference, 0x39e0, args, NELEM(args), &call->words[0]);
}

static int carbon_text___EqualString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__EqualString", 0x530, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_pascal(&reference, call, true);
}

static int carbon_text___RelString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__RelString", 0x604, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_pascal(&reference, call, false);
}

static int carbon_text___CmpStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__CmpStringGlue", 0x58c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_glue(&reference, call, true);
}

static int carbon_text___RelStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__RelStringGlue", 0x648, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_glue(&reference, call, false);
}

static int carbon_text___UprText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UprText", 0x920, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_upper(&reference, call->words[0], call->words[1], false);
}

static int carbon_text___UpperString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UpperString", 0x9ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    return toolbox_utils_read_byte(call->words[0], &length) &&
           text_companion_upper(&reference, call->words[0] + 1, length, !(Byte)call->words[1]);
}

static int carbon_text___UprStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UprStringGlue", 0x1048, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_upper(&reference, call->words[1], call->words[2], (call->words[0] & 0x200) != 0);
}

static int carbon_text___LowerTextGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerTextGlue", 0xe20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[1], call->words[2], -2, call->words[0] & 0x600,
                                    &call->words[0]);
}

static int carbon_text___LowerUpperStripDiacText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerUpperStripDiacText", 0xfb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t operation = call->words[3];
    if (operation < 0 || operation > 0x600 || (operation & 0x1ff))
        return 1;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], operation,
                                    &call->words[0]);
}

static int carbon_text___ReplaceText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__ReplaceText", 0x14bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[2], &length))
        return 0;
    if (!length) {
        call->words[0] = 0;
        return 1;
    }
    const uint32 source = call->words[0], replacement = call->words[1];
    uint32 source_size, replacement_size, script;
    if (!cfp_private(&reference, 0x3a10, &source, 1, &source_size) ||
        !cfp_private(&reference, 0x3a28, NULL, 0, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    if (!cfp_private(&reference, 0x3a10, &replacement, 1, &replacement_size) ||
        !cfp_private(&reference, 0x3a28, NULL, 0, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    if (!cfp_private(&reference, 0x3a40, NULL, 0, &script))
        return 0;
    const uint32 args[] = {source, source_size, call->words[2] + 1, length, replacement, replacement_size, script};
    return cfp_private(&reference, replacement_size > length ? 0x1338 : 0x11e8, args, NELEM(args), &call->words[0]);
}

static int carbon_text___LowerText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerText", 0xe54, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0, &call->words[0]);
}

static int carbon_text___StripText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripText", 0xe80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x200, &call->words[0]);
}

static int carbon_text___UpperText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UpperText", 0xeac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x400, &call->words[0]);
}

static int carbon_text___StripUpperText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripUpperText", 0xed8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x600, &call->words[0]);
}

static int carbon_text___LowercaseText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowercaseText", 0xf04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0, &call->words[0]);
}

static int carbon_text___UppercaseText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UppercaseText", 0xf30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x400, &call->words[0]);
}

static int carbon_text___StripDiacritics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripDiacritics", 0xf5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x200, &call->words[0]);
}

static int carbon_text___UppercaseStripDiacritics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UppercaseStripDiacritics", 0xf88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x600, &call->words[0]);
}

#endif
