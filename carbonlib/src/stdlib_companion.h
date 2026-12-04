/*+===================================================================
  File:      stdlib_companion.h

  Summary:   Native System 9 StdCLib character, byte and string routines.

  Classes:   None.

  Functions: Private StdCLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 StdCLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_STDLIB_COMPANION_H
#define ROMAW_CARBON_STDLIB_COMPANION_H

#include "math_native.h"
#include "synppc/src/romaw/decimal.h"

static int stdlib_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                      ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("StdCLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x15398 && reference->toc &&
        reference->toc_offset == 0x4c0 && reference->toc_size == 0x1f34)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int stdlib_companion_ctype(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, Byte mask)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 value = call->words[0];
    call->words[0] = 0;
    if (value == UINT32_MAX)
        return 1;
    const uint32 table = cfp_toc(&reference, 0xa94);
    Byte flags;
    if (!table || !toolbox_utils_read_byte(table + (Byte)value, &flags))
        return 0;
    call->words[0] = flags & mask;
    return 1;
}

static int carbon_std_isalnum(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isalnum", 0x6ec, 7);
}

static int carbon_std_isalpha(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isalpha", 0x714, 3);
}

static int carbon_std_iscntrl(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "iscntrl", 0x73c, 32);
}

static int carbon_std_isdigit(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isdigit", 0x764, 4);
}

static int carbon_std_isgraph(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isgraph", 0x78c, 23);
}

static int carbon_std_islower(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "islower", 0x7b4, 2);
}

static int carbon_std_isprint(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isprint", 0x7dc, 87);
}

static int carbon_std_ispunct(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "ispunct", 0x804, 16);
}

static int carbon_std_isspace(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isspace", 0x82c, 8);
}

static int carbon_std_isupper(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isupper", 0x854, 1);
}

static int carbon_std_isxdigit(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_ctype(call, "isxdigit", 0x87c, 128);
}

static int stdlib_companion_bytes(uint32 address, uint32 limit, const Byte** bytes, uint32* length)
{
    uint32 count = 0;
    for (; count < limit; ++count) {
        Byte current;
        if (count > UINT32_MAX - address || !toolbox_utils_read_byte(address + count, &current))
            return 0;
        if (!current)
            break;
    }
    const uint32 extent = count + (count < limit);
    *bytes = extent ? ROMlib_carbon_guest_memory(address, extent, 0) : NULL;
    *length = count;
    return !extent || *bytes;
}

static int stdlib_companion_compare(ROMlib_carbon_ppc_frame* call, uint32 limit)
{
    const Byte* left;
    const Byte* right;
    uint32 left_length, right_length;
    if (!stdlib_companion_bytes(call->words[0], limit, &left, &left_length) ||
        !stdlib_companion_bytes(call->words[1], limit, &right, &right_length))
        return 0;
    const uint32 common = MIN(left_length, right_length);
    const int difference = common ? memcmp(left, right, common) : 0;
    call->words[0] = difference ? (uint32)((difference > 0) - (difference < 0))
                                : (uint32)((left_length > right_length) - (left_length < right_length));
    return 1;
}

static int stdlib_companion_decimal(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference)
{
    const Byte* text;
    uint32 length;
    const uint32 table = cfp_toc(reference, 0xa94);
    const Byte* classes = table ? ROMlib_carbon_guest_memory(table, 256, 0) : NULL;
    if (!classes || !stdlib_companion_bytes(call->words[0], UINT32_MAX, &text, &length))
        return 0;
    uint32 i = 0;
    while (i < length && (classes[text[i]] & 8))
        ++i;
    const bool negative = i < length && text[i] == '-';
    if (i < length && (negative || text[i] == '+'))
        ++i;
    uint32 result = 0;
    for (; i < length && text[i] >= '0' && text[i] <= '9'; ++i)
        result = result * 10 + (text[i] - '0');
    call->words[0] = negative ? 0u - result : result;
    return 1;
}

static int stdlib_companion_copy(ROMlib_carbon_ppc_frame* call, uint32 limit, bool append, bool pad)
{
    const Byte* source;
    uint32 length;
    if (!stdlib_companion_bytes(call->words[1], limit, &source, &length))
        return 0;
    uint32 prefix = 0;
    if (append) {
        const Byte* destination;
        if (!stdlib_companion_bytes(call->words[0], UINT32_MAX, &destination, &prefix))
            return 0;
    }
    if (!limit && pad)
        return 1;
    const uint32 extent = pad ? limit : length + 1;
    if (prefix > UINT32_MAX - call->words[0])
        return 0;
    Byte* output = ROMlib_carbon_guest_memory(call->words[0] + prefix, extent, 1);
    if (!output)
        return 0;
    if (length)
        memmove(output, source, length);
    if (extent > length)
        memset(output + length, 0, extent - length);
    return 1;
}

static int stdlib_companion_find_char(ROMlib_carbon_ppc_frame* call, bool last)
{
    const Byte* text;
    uint32 length;
    const uint32 address = call->words[0];
    const Byte needle = (Byte)call->words[1];
    if (!stdlib_companion_bytes(address, UINT32_MAX, &text, &length))
        return 0;
    const Byte* found = NULL;
    if (last) {
        for (uint32 i = length + 1; i; --i) {
            if (text[i - 1] == needle) {
                found = text + i - 1;
                break;
            }
        }
    }
    else
        found = memchr(text, needle, length + 1);
    call->words[0] = found ? address + (uint32)(found - text) : 0;
    return 1;
}

static int stdlib_companion_span(ROMlib_carbon_ppc_frame* call, bool members, bool pointer_result)
{
    const Byte* text;
    const Byte* set;
    uint32 length, set_length;
    if (!stdlib_companion_bytes(call->words[0], UINT32_MAX, &text, &length) ||
        !stdlib_companion_bytes(call->words[1], UINT32_MAX, &set, &set_length))
        return 0;
    bool contains[256] = {false};
    for (uint32 i = 0; i < set_length; ++i)
        contains[set[i]] = true;
    uint32 i = 0;
    while (i < length && contains[text[i]] == members)
        ++i;
    call->words[0] = pointer_result ? (i < length ? call->words[0] + i : 0) : i;
    return 1;
}

static int stdlib_companion_divide(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference)
{
    const int32 dividend = (int32)call->words[1], divisor = (int32)call->words[2];
    if (!divisor || (dividend == INT32_MIN && divisor == -1))
        return ROMlib_carbon_invoke_frame(reference->function, call);
    const uint32 output = call->words[0];
    void* result = ROMlib_carbon_guest_memory(output, 8, 1);
    if (!result)
        return 0;
    const uint32 words[] = {CL((uint32)(dividend / divisor)), CL((uint32)(dividend % divisor))};
    memcpy(result, words, sizeof words);
    return 1;
}

static int carbon_std_tolower(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("tolower", 0x8a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if (call->words[0] >= 'A' && call->words[0] <= 'Z')
        call->words[0] += 'a' - 'A';
    return 1;
}

static int carbon_std_toupper(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("toupper", 0x8bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if (call->words[0] >= 'a' && call->words[0] <= 'z')
        call->words[0] -= 'a' - 'A';
    return 1;
}

static int carbon_std_isascii(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("isascii", 0x8d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    call->words[0] = call->words[0] < 128;
    return 1;
}

static int carbon_std_toascii(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("toascii", 0x8f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    call->words[0] &= 127;
    return 1;
}

static int carbon_std_abs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("abs", 0x2f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if ((int32)call->words[0] < 0)
        call->words[0] = 0u - call->words[0];
    return 1;
}

static int carbon_std_labs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("labs", 0x9a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if ((int32)call->words[0] < 0)
        call->words[0] = 0u - call->words[0];
    return 1;
}

static int carbon_std_llabs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("llabs", 0xbd9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if ((int32)call->words[0] < 0) {
        const uint64_t value = ((uint64_t)call->words[0] << 32) | call->words[1];
        const uint64_t magnitude = 0 - value;
        call->words[0] = (uint32)(magnitude >> 32);
        call->words[1] = (uint32)magnitude;
    }
    return 1;
}

static int carbon_std_rand(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("rand", 0x1c0c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 state = US_TO_SYN68K(reference.toc) + 0x1154;
    uint32 seed;
    if (!cfp_get(state, &seed))
        return 0;
    seed = seed * UINT32_C(1103515245) + 12345;
    if (!cfp_write(state, seed))
        return 0;
    call->words[0] = (seed >> 16) & 0x7fff;
    return 1;
}

static int carbon_std_srand(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("srand", 0x1c00, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return cfp_write(US_TO_SYN68K(reference.toc) + 0x1154, call->words[0]);
}

static int carbon_std_atoi(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("atoi", 0x37c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_decimal(call, &reference);
}

static int carbon_std_atol(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("atol", 0x444, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_decimal(call, &reference);
}

static int carbon_std_memccpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memccpy", 0x2cec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 destination = call->words[0], count = call->words[3];
    call->words[0] = 0;
    if (!count)
        return 1;
    const Byte* input = ROMlib_carbon_guest_memory(call->words[1], count, 0);
    if (!input)
        return 0;
    const Byte* match = memchr(input, (Byte)call->words[2], count);
    const uint32 copied = match ? (uint32)(match - input) + 1 : count;
    Byte* output = ROMlib_carbon_guest_memory(destination, copied, 1);
    if (!output)
        return 0;
    memmove(output, input, copied);
    if (match)
        call->words[0] = destination + copied;
    return 1;
}

static int carbon_std_memchr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memchr", 0x2d30, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 address = call->words[0], count = call->words[2];
    call->words[0] = 0;
    if (!count)
        return 1;
    const Byte* input = ROMlib_carbon_guest_memory(address, count, 0);
    if (!input)
        return 0;
    const Byte* match = memchr(input, (Byte)call->words[1], count);
    if (match)
        call->words[0] = address + (uint32)(match - input);
    return 1;
}

static int carbon_std_memcmp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memcmp", 0x2d6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 count = call->words[2];
    if (!count) {
        call->words[0] = 0;
        return 1;
    }
    const Byte* left = ROMlib_carbon_guest_memory(call->words[0], count, 0);
    const Byte* right = ROMlib_carbon_guest_memory(call->words[1], count, 0);
    if (!left || !right)
        return 0;
    const int difference = memcmp(left, right, count);
    call->words[0] = (uint32)((difference > 0) - (difference < 0));
    return 1;
}

static int carbon_std_memcpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memcpy", 0x2ed8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return cfp_move(call->words[0], call->words[1], call->words[2]);
}

static int carbon_std_memmove(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memmove", 0x30ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return cfp_move(call->words[0], call->words[1], call->words[2]);
}

static int carbon_std_memset(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("memset", 0x3018, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 count = call->words[2];
    if (!count)
        return 1;
    Byte* output = ROMlib_carbon_guest_memory(call->words[0], count, 1);
    if (!output)
        return 0;
    memset(output, (Byte)call->words[1], count);
    return 1;
}

static int carbon_std_strcat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strcat", 0x4134, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_copy(call, UINT32_MAX, true, false);
}

static int carbon_std_strchr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strchr", 0x4274, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_find_char(call, false);
}

static int carbon_std_strcmp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strcmp", 0x4398, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_compare(call, UINT32_MAX);
}

static int carbon_std_strcoll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strcoll", 0x31b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_compare(call, UINT32_MAX);
}

static int carbon_std_strcpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strcpy", 0x44b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_copy(call, UINT32_MAX, false, false);
}

static int carbon_std_strcspn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strcspn", 0x4574, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_span(call, false, false);
}

static int carbon_std_strlen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strlen", 0x45d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    if (!call->words[0])
        return 1;
    const Byte* text;
    return stdlib_companion_bytes(call->words[0], UINT32_MAX, &text, &call->words[0]);
}

static int carbon_std_strncat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strncat", 0x467c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return !call->words[2] || stdlib_companion_copy(call, call->words[2], true, false);
}

static int carbon_std_strncmp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strncmp", 0x484c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_compare(call, call->words[2]);
}

static int carbon_std_strncpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strncpy", 0x49c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_copy(call, call->words[2], false, true);
}

static int carbon_std_strpbrk(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strpbrk", 0x4b20, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_span(call, false, true);
}

static int carbon_std_strrchr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strrchr", 0x4b6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_find_char(call, true);
}

static int carbon_std_strspn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strspn", 0x4bc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_span(call, true, false);
}

static int carbon_std_strstr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strstr", 0x4c28, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const Byte* text;
    const Byte* needle;
    uint32 length, needles;
    if (!stdlib_companion_bytes(call->words[1], UINT32_MAX, &needle, &needles))
        return 0;
    if (!needles)
        return 1;
    if (!stdlib_companion_bytes(call->words[0], UINT32_MAX, &text, &length))
        return 0;
    if (needles <= length) {
        for (uint32 i = 0; i <= length - needles; ++i) {
            if (text[i] == needle[0] && !memcmp(text + i, needle, needles)) {
                call->words[0] += i;
                return 1;
            }
        }
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_std_strtok(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtok", 0x4c98, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 saved = US_TO_SYN68K(reference.toc) + 0x121c;
    uint32 address = call->words[0];
    if (!address && !cfp_get(saved, &address))
        return 0;
    call->words[0] = 0;
    if (!address)
        return 1;
    const Byte* text;
    const Byte* delimiters;
    uint32 length, delimiter_count;
    if (!stdlib_companion_bytes(address, UINT32_MAX, &text, &length) ||
        !stdlib_companion_bytes(call->words[1], UINT32_MAX, &delimiters, &delimiter_count))
        return 0;
    bool contains[256] = {false};
    for (uint32 i = 0; i < delimiter_count; ++i)
        contains[delimiters[i]] = true;
    uint32 start = 0;
    while (start < length && contains[text[start]])
        ++start;
    if (start == length)
        return 1;
    uint32 end = start;
    while (end < length && !contains[text[end]])
        ++end;
    if (end == length) {
        if (!cfp_write(saved, 0))
            return 0;
    }
    else {
        Byte* delimiter = ROMlib_carbon_guest_memory(address + end, 1, 1);
        if (!delimiter || !cfp_write(saved, address + end + 1))
            return 0;
        *delimiter = 0;
    }
    call->words[0] = address + start;
    return 1;
}

static int carbon_std_strxfrm(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strxfrm", 0x5b0c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const Byte* text;
    uint32 length;
    if (!stdlib_companion_bytes(call->words[1], UINT32_MAX, &text, &length))
        return 0;
    const uint32 extent = MIN(length + 1, call->words[2]);
    if (extent) {
        Byte* output = ROMlib_carbon_guest_memory(call->words[0], extent, 1);
        if (!output)
            return 0;
        memmove(output, text, extent);
    }
    call->words[0] = length;
    return 1;
}

static int carbon_std_div(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("div", 0x13554, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_divide(call, &reference);
}

static int carbon_std_ldiv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ldiv", 0x13554, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return stdlib_companion_divide(call, &reference);
}

static int carbon_std_localeconv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("localeconv", 0x9b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return cfp_get(US_TO_SYN68K(reference.toc) - 0x1c4, &call->words[0]);
}

static int stdlib_companion_convert_wide(ROMlib_carbon_ppc_frame* call, bool from_wide)
{
    uint32 output = call->words[0], input = call->words[1];
    const uint32 limit = call->words[2];
    uint32 converted = 0;
    for (; converted < limit; ++converted) {
        uint16 character;
        if (from_wide) {
            if (!toolbox_utils_read_half(input, &character))
                return 0;
            if (character > 0x7f) {
                call->words[0] = UINT32_MAX;
                return 1;
            }
            Byte* byte = ROMlib_carbon_guest_memory(output, 1, 1);
            if (!byte)
                return 0;
            *byte = (Byte)character;
        }
        else {
            Byte byte;
            if (!toolbox_utils_read_byte(input, &byte))
                return 0;
            character = (uint16)(int16)(int8_t)byte;
            if (!toolbox_utils_write_half(output, character))
                return 0;
        }
        if (!character)
            break;
        if (input > UINT32_MAX - (from_wide ? 2 : 1) || output > UINT32_MAX - (from_wide ? 1 : 2))
            return 0;
        input += from_wide ? 2 : 1;
        output += from_wide ? 1 : 2;
    }
    call->words[0] = converted;
    return 1;
}

static int stdlib_companion_stream_byte(const ROMlib_carbon_reference* reference, uint32 stream, bool write,
                                        uint32* value)
{
    uint32 count;
    if (!cfp_get(stream, &count))
        return 0;
    --count;
    if ((int32)count < 0) {
        if (!cfp_write(stream, count))
            return 0;
        const uint32 arguments[] = {(Byte)*value, stream};
        return write ? cfp_private(reference, 0x14574, arguments, NELEM(arguments), value)
                     : cfp_private(reference, 0x14544, &stream, 1, value);
    }
    uint32 cursor;
    if (!cfp_get(stream + 4, &cursor) || cursor == UINT32_MAX)
        return 0;
    Byte* byte = ROMlib_carbon_guest_memory(cursor, 1, write);
    if (!byte || !cfp_write(stream, count) || !cfp_write(stream + 4, cursor + 1))
        return 0;
    if (write) {
        *value = (Byte)*value;
        *byte = (Byte)*value;
    }
    else
        *value = *byte;
    return 1;
}

static int stdlib_companion_asctime(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 toc = US_TO_SYN68K(reference->toc), address = call->words[0];
    uint32 time_words[7], months, output;
    const void* input = ROMlib_carbon_guest_memory(address, sizeof time_words, 0);
    if (!input || !cfp_get(toc - 0x1d4, &months) || !cfp_get(toc - 0x1d0, &output))
        return 0;
    memcpy(time_words, input, sizeof time_words);
    for (unsigned i = 0; i < NELEM(time_words); ++i)
        time_words[i] = CL(time_words[i]);
    if (time_words[4] >= 12 || time_words[6] >= 7)
        return ROMlib_carbon_invoke_frame(reference->function, call);

    const char* month = ROMlib_carbon_guest_memory(months + time_words[4] * 4, 3, 0);
    const char* weekday = ROMlib_carbon_guest_memory(toc + 0x920 + time_words[6] * 4, 3, 0);
    if (!month || !weekday)
        return 0;
    char rendered[96];
    const int count =
        snprintf(rendered, sizeof rendered, "%.3s %.3s%3d %.2d:%.2d:%.2d %d\r", weekday, month, (int32)time_words[3],
                 (int32)time_words[2], (int32)time_words[1], (int32)time_words[0], (int32)(time_words[5] + 1900u));
    if (count < 0 || count >= 26)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    void* destination = ROMlib_carbon_guest_memory(output, (size_t)count + 1, 1);
    if (!destination)
        return 0;
    memcpy(destination, rendered, (size_t)count + 1);
    call->words[0] = output;
    return 1;
}

static int carbon_std_mblen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("mblen", 0x1798, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0];
    Byte character = 0;
    if (source && !toolbox_utils_read_byte(source, &character))
        return 0;
    call->words[0] = !character ? 0 : call->words[1] ? 1 : UINT32_MAX;
    return 1;
}

static int carbon_std_mbtowc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("mbtowc", 0x17cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], input = call->words[1];
    call->words[0] = 0;
    if (!input)
        return 1;
    if (!call->words[2]) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    Byte character;
    if (!toolbox_utils_read_byte(input, &character) ||
        (output && !toolbox_utils_write_half(output, (uint16)(int16)(int8_t)character)))
        return 0;
    call->words[0] = character != 0;
    return 1;
}

static int carbon_std_wctomb(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("wctomb", 0x1818, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    const uint16 character = (uint16)call->words[1];
    call->words[0] = 0;
    if (!output)
        return 1;
    if (character > 0x7f) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    Byte* byte = ROMlib_carbon_guest_memory(output, 1, 1);
    if (!byte)
        return 0;
    *byte = (Byte)character;
    call->words[0] = 1;
    return 1;
}

static int carbon_std_mbstowcs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("mbstowcs", 0x1848, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_convert_wide(call, false);
}

static int carbon_std_wcstombs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("wcstombs", 0x18a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_convert_wide(call, true);
}

static int carbon_std_strerror(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strerror", 0x18f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 number = call->words[0], toc = US_TO_SYN68K(reference.toc);
    if (number <= 34)
        return cfp_get(toc + 0xd88 + number * 4, &call->words[0]);
    uint32 unknown;
    return cfp_get(toc - 0x180, &unknown) && cfp_get(unknown, &call->words[0]);
}

static int carbon_std_getpid(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getpid", 0x29c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = US_TO_SYN68K(reference.toc) + 0x1198;
    uint32 process;
    if (!cfp_get(address, &process))
        return 0;
    if (!process && (!cfp_private(&reference, 0x1509c, NULL, 0, &process) || !cfp_write(address, process)))
        return 0;
    call->words[0] = process;
    return 1;
}

static int carbon_std_time(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("time", 0x2a70, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    _Alignas(4) uint32 seconds = 0;
    const uint32 address = US_TO_SYN68K(&seconds);
    if (!cfp_private(&reference, 0x15114, &address, 1, NULL))
        return 0;
    call->words[0] = CL(seconds);
    return !output || cfp_write(output, call->words[0]);
}

static int carbon_std_difftime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("difftime", 0x8fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const double elapsed = (double)call->words[0] - (double)call->words[1];
    memcpy(&call->floating[0], &elapsed, sizeof elapsed);
    return 1;
}

static int carbon_std_gmtime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("gmtime", 0x92c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) uint32 location[3] = {0}, adjusted;
    const uint32 output = US_TO_SYN68K(location);
    uint32 seconds;
    if (!cfp_private(&reference, 0x150cc, &output, 1, NULL) || !cfp_get(call->words[0], &seconds))
        return 0;
    const uint32 zone = CL(location[2]) & UINT32_C(0xffffff);
    const uint32 offset = (zone & UINT32_C(0x800000)) ? zone | UINT32_C(0xff000000) : zone;
    adjusted = CL(seconds - offset);
    const uint32 argument = US_TO_SYN68K(&adjusted);
    if (!cfp_private(&reference, 0x147b4, &argument, 1, &call->words[0]))
        return 0;
    return !call->words[0] || cfp_write(call->words[0] + 0x20, 0);
}

static int carbon_std_asctime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("asctime", 0x300, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_asctime(&reference, call);
}

static int carbon_std_ctime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ctime", 0x6c0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!cfp_private(&reference, 0x147b4, call->words, 1, &call->words[0]))
        return 0;
    return carbon_std_asctime(call);
}

static int carbon_std_clearerr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("clearerr", 0x5b8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 flags = call->words[0] + 0x12;
    uint16 state;
    return toolbox_utils_read_half(flags, &state) && toolbox_utils_write_half(flags, state & ~0x30);
}

static int carbon_std_ferror(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ferror", 0x5b9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint16 flags;
    if (!toolbox_utils_read_half(call->words[0] + 0x12, &flags))
        return 0;
    call->words[0] = flags & 0x20;
    return 1;
}

static int carbon_std_feof(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("feof", 0x5ba8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint16 flags;
    if (!toolbox_utils_read_half(call->words[0] + 0x12, &flags))
        return 0;
    call->words[0] = flags & 0x10;
    return 1;
}

static int carbon_std_fgetc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fgetc", 0x5bb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    uint32 byte = 0;
    if (!stdlib_companion_stream_byte(&reference, stream, false, &byte))
        return 0;
    call->words[0] = byte;
    return 1;
}

static int carbon_std_getc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getc", 0x6970, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    uint32 byte = 0;
    if (!stdlib_companion_stream_byte(&reference, stream, false, &byte))
        return 0;
    call->words[0] = byte;
    return 1;
}

static int carbon_std_getchar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getchar", 0x69c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 stream, byte = 0;
    if (!cfp_get(US_TO_SYN68K(reference.toc) - 0x1e0, &stream) ||
        !stdlib_companion_stream_byte(&reference, stream, false, &byte))
        return 0;
    call->words[0] = byte;
    return 1;
}

static int carbon_std_fputc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fputc", 0x63c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_stream_byte(&reference, call->words[1], true, &call->words[0]);
}

static int carbon_std_putc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("putc", 0x6d8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_stream_byte(&reference, call->words[1], true, &call->words[0]);
}

static int carbon_std_putchar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("putchar", 0x6de8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 table;
    return cfp_get(US_TO_SYN68K(reference.toc) - 0x1e0, &table) &&
           stdlib_companion_stream_byte(&reference, table + 0x18, true, &call->words[0]);
}

static int carbon_std_getw(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getw", 0x6a28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    uint32 result = 0;
    for (unsigned i = 0; i < 4; ++i) {
        uint32 byte = 0;
        if (!stdlib_companion_stream_byte(&reference, stream, false, &byte))
            return 0;
        result = (result << 8) | (Byte)byte;
    }
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    call->words[0] = (flags & 0x30) ? UINT32_MAX : result;
    return 1;
}

static int carbon_std_putw(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("putw", 0x6e4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[1], word = call->words[0];
    for (unsigned i = 0; i < 4; ++i) {
        uint32 byte = (word >> (24 - 8 * i)) & 0xff;
        if (!stdlib_companion_stream_byte(&reference, stream, true, &byte))
            return 0;
    }
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    call->words[0] = flags & 0x20;
    return 1;
}

static int carbon_std_fgetpos(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fgetpos", 0x5c0c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    uint32 position;
    if (!cfp_private(&reference, 0x14754, call->words, 1, &position) || !cfp_write(output, position))
        return 0;
    call->words[0] = (int32)position < 0 ? UINT32_MAX : 0;
    return 1;
}

static int carbon_std_fsetpos(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fsetpos", 0x6944, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 position;
    if (!cfp_get(call->words[1], &position))
        return 0;
    const uint32 seek[] = {call->words[0], position, 0};
    return cfp_private(&reference, 0x1473c, seek, NELEM(seek), &call->words[0]);
}

static int carbon_std_rewind(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("rewind", 0x7024, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    uint16 descriptor, flags;
    uint32 buffer;
    if (!cfp_private(&reference, 0x1470c, &stream, 1, NULL) || !toolbox_utils_read_half(stream + 0x14, &descriptor))
        return 0;
    const uint32 seek[] = {descriptor, 0, 0};
    if (!cfp_private(&reference, 0x147e4, seek, NELEM(seek), NULL) || !toolbox_utils_read_half(stream + 0x12, &flags) ||
        !cfp_get(stream + 8, &buffer))
        return 0;
    const uint16 remaining = flags & ((flags & 0x80) ? 0xffcc : 0xffcf);
    return cfp_write(stream, 0) && cfp_write(stream + 4, buffer) && toolbox_utils_write_half(stream + 0x12, remaining);
}

static int carbon_std_lldiv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("lldiv", 0xbdb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int64_t dividend = (int64_t)(((uint64_t)call->words[1] << 32) | call->words[2]);
    const int64_t divisor = (int64_t)(((uint64_t)call->words[3] << 32) | call->words[4]);
    if (!divisor || (dividend == INT64_MIN && divisor == -1))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint64_t quotient = (uint64_t)(dividend / divisor), remainder = (uint64_t)(dividend % divisor);
    const uint32 output = call->words[0], high = (uint32)(remainder >> 32), low = (uint32)remainder;
    const uint32 result[] = {CL((uint32)(quotient >> 32)), CL((uint32)quotient), CL(high), CL(low)};
    void* destination = ROMlib_carbon_guest_memory(output, sizeof result, 1);
    if (!destination)
        return 0;
    memcpy(destination, result, sizeof result);
    call->words[0] = high;
    call->words[1] = low;
    return 1;
}

static int carbon_std__c2pstrcpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_c2pstrcpy", 0x13504, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* text;
    uint32 length;
    if (!stdlib_companion_bytes(call->words[1], 255, &text, &length))
        return 0;
    Byte* output = ROMlib_carbon_guest_memory(call->words[0], 256, 1);
    if (!output)
        return 0;
    if (length)
        memmove(output + 1, text, length);
    output[0] = (Byte)length;
    if (length < 255)
        memset(output + 1 + length, 0, 255 - length);
    return 1;
}

static int stdlib_companion_integer(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                    bool narrow, bool unsigned_result, bool decimal_only)
{
    const uint32 input = call->words[0], end_pointer = decimal_only ? 0 : call->words[1];
    uint32 base = decimal_only ? 10 : call->words[2];
    if (base && (base < 2 || base > 36)) {
        call->words[0] = 0;
        if (!narrow)
            call->words[1] = 0;
        return !end_pointer || cfp_write(end_pointer, input);
    }
    const uint32 toc = US_TO_SYN68K(reference->toc), table = cfp_toc(reference, 0xa94);
    const Byte* classes = table ? ROMlib_carbon_guest_memory(table, 256, 0) : NULL;
    const Byte* text;
    uint32 length;
    if (!classes || !stdlib_companion_bytes(input, UINT32_MAX, &text, &length))
        return 0;
    uint32 index = 0;
    while (index < length && (classes[text[index]] & 8))
        ++index;
    const bool negative = index < length && text[index] == '-';
    if (index < length && (negative || text[index] == '+'))
        ++index;
    const bool leading_zero = index < length && text[index] == '0';
    bool consumed_zero = false;
    if ((!base || base == 16) && leading_zero && length - index > 1 &&
        (text[index + 1] == 'x' || text[index + 1] == 'X')) {
        base = 16;
        index += 2;
    }
    else if (!base) {
        base = leading_zero ? 8 : 10;
        if (leading_zero) {
            consumed_zero = true;
            ++index;
        }
    }
    /* The saved unsigned wide parser uses a separate cutoff path for these bases. */
    if (!narrow && unsigned_result && base != 8 && base != 10 && base != 16)
        return ROMlib_carbon_invoke_frame(reference->function, call);

    const uint32 digits = index;
    const uint64_t unsigned_max = narrow ? UINT32_MAX : UINT64_MAX;
    const uint64_t signed_max = narrow ? INT32_MAX : INT64_MAX;
    const uint64_t limit = unsigned_result ? unsigned_max : signed_max + negative;
    uint64_t value = 0;
    bool overflow = false;
    for (; index < length; ++index) {
        const Byte character = text[index], classification = classes[character];
        if (!(classification & 7))
            break;
        const uint32 digit = classification & 4 ? character - '0' : (character | 0x20) - 'a' + 10;
        if (digit >= base)
            break;
        if (value > (limit - digit) / base)
            overflow = true;
        if (!overflow)
            value = value * base + digit;
    }
    if (end_pointer && !cfp_write(end_pointer, input + ((consumed_zero || index != digits) ? index : 0)))
        return 0;

    if (overflow) {
        uint32 errno_address = toc + 0x1334;
        if (!narrow && !cfp_get(toc - 0xe0, &errno_address))
            return 0;
        if (!cfp_write(errno_address, 34))
            return 0;
        value = limit;
    }
    if (negative && (!overflow || !unsigned_result))
        value = 0 - value;
    call->words[0] = narrow ? (uint32)value : (uint32)(value >> 32);
    if (!narrow)
        call->words[1] = (uint32)value;
    return 1;
}

static int stdlib_companion_set_buffer(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       uint32 mode, uint32 size)
{
    const uint32 stream = call->words[0], replacement = call->words[1];
    if (mode != 0 && mode != 4 && mode != 0x40) {
        call->words[0] = UINT32_MAX;
        return cfp_write(US_TO_SYN68K(reference->toc) + 0x1334, 22);
    }
    uint32 buffer;
    uint16 flags;
    if (!cfp_get(stream + 8, &buffer) || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (buffer && (flags & 8)) {
        if (!cfp_private(reference, 0x1470c, &stream, 1, NULL) || !cfp_get(stream + 8, &buffer) ||
            !cfp_private(reference, 0x14e44, &buffer, 1, NULL) || !toolbox_utils_read_half(stream + 0x12, &flags))
            return 0;
    }
    if (!toolbox_utils_write_half(stream + 0x12, (flags & 0xfeb3) | mode) ||
        !toolbox_utils_write_half(stream + 0x10, (uint16)MIN(size, UINT16_MAX)) ||
        !cfp_write(stream + 8, replacement) || !cfp_private(reference, 0x14bd4, &stream, 1, NULL))
        return 0;
    call->words[0] = size > UINT16_MAX ? UINT16_MAX : 0;
    return 1;
}

static int carbon_std_strtol(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtol", 0x4d68, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_integer(&reference, call, true, false, false);
}

static int carbon_std_strtoll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtoll", 0x5070, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_integer(&reference, call, false, false, false);
}

static int carbon_std_atoll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("atoll", 0x5428, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_integer(&reference, call, false, false, true);
}

static int carbon_std_strtoul(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtoul", 0x5454, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_integer(&reference, call, true, true, false);
}

static int carbon_std_strtoull(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtoull", 0x5718, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_integer(&reference, call, false, true, false);
}

static int carbon_std_setvbuf(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("setvbuf", 0x126bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_set_buffer(&reference, call, call->words[2], call->words[3]);
}

static int carbon_std_setbuf(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("setbuf", 0x127bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_set_buffer(&reference, call, call->words[1] ? 0 : 4, 1024);
}

static int carbon_std_ungetc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ungetc", 0x127ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 character = call->words[0], stream = call->words[1];
    call->words[0] = UINT32_MAX;
    if (character == UINT32_MAX)
        return 1;
    uint16 flags;
    uint32 cursor, buffer, count;
    if (!toolbox_utils_read_half(stream + 0x12, &flags) || !cfp_get(stream + 4, &cursor) ||
        !cfp_get(stream + 8, &buffer) || !cfp_get(stream, &count))
        return 0;
    if (!(flags & 1) || cursor < buffer || (cursor == buffer && count))
        return 1;
    const uint32 destination = cursor == buffer ? buffer : cursor - 1;
    Byte* byte = ROMlib_carbon_guest_memory(destination, 1, 1);
    if (!byte || !cfp_write(stream + 4, destination) || !cfp_write(stream, count + 1))
        return 0;
    *byte = (Byte)character;
    call->words[0] = character;
    return 1;
}

static int carbon_std_atexit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("atexit", 0x13b5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 table;
    if (!cfp_get(US_TO_SYN68K(reference.toc) + 0x1ade, &table))
        return 0;
    const uint32 arguments[] = {call->words[0], 1, 1};
    call->words[0] = 1;
    for (unsigned index = 0; index < 40; ++index) {
        const uint32 slot = table + 0x14 + index * 4;
        uint32 descriptor;
        if (!cfp_get(slot, &descriptor))
            return 0;
        if (!descriptor) {
            call->words[0] = 0;
            return cfp_private(&reference, 0x14f1c, arguments, NELEM(arguments), &descriptor) &&
                   cfp_write(slot, descriptor);
        }
    }
    return 1;
}

static int carbon_std__DoExitProcs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_DoExitProcs", 0x13bdc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 first = call->words[0], last = call->words[1], owner = call->words[2];
    uint32 table;
    const uint32 state = cfp_read(US_TO_SYN68K(reference.toc) - 0x50);
    if (!cfp_get(state + 0x16, &table))
        return 0;
    if (!table || first < last)
        return 1;
    uint32 slot = table + (first << 2), lower = table + (last << 2);
    while (slot >= lower) {
        uint32 descriptor;
        if (!cfp_get(slot, &descriptor))
            return 0;
        if (descriptor) {
            const uint32 invoke[] = {descriptor, 1};
            if (!cfp_private(&reference, 0x14dcc, invoke, NELEM(invoke), NULL) || !cfp_get(slot, &descriptor) ||
                !cfp_private(&reference, 0x14de4, &descriptor, 1, NULL) || !cfp_write(slot, 0) ||
                !cfp_get(owner + 0x16, &table))
                return 0;
            lower = table + (last << 2);
        }
        if (slot < 4)
            break;
        slot -= 4;
    }
    return 1;
}

static int stdlib_companion_errno(const ROMlib_carbon_reference* reference, uint32 status, uint16 os_error,
                                  uint32* result)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (!toolbox_utils_write_half(toc + 0x1338, os_error))
        return 0;
    if (os_error) {
        const uint32 error = (uint32)(int32)(int16)os_error;
        if (!cfp_private(reference, 0xca14, &error, 1, &status))
            return 0;
    }
    if (!cfp_write(toc + 0x1334, status))
        return 0;
    if (result)
        *result = status;
    return 1;
}

static int stdlib_companion_fd_record(const ROMlib_carbon_reference* reference, uint32 descriptor, uint32* record)
{
    *record = 0;
    if ((int32)descriptor < 0)
        return stdlib_companion_errno(reference, 9, 0, NULL);
    _Alignas(4) uint32 encoded = CL(descriptor);
    const uint32 address = US_TO_SYN68K(&encoded);
    return cfp_private(reference, 0x1458c, &address, 1, record);
}

static int stdlib_companion_fd_callback(const ROMlib_carbon_reference* reference, uint32 record, uint32 offset,
                                        uint32 info, uint32 command, uint32 data, uint32* status)
{
    uint32 device, procedure;
    if (!cfp_get(record + 4, &device) || !cfp_get(device + offset, &procedure))
        return 0;
    const uint32 invoke[] = {procedure, info, record, command, data};
    return cfp_private(reference, 0x14dcc, invoke, info == 0xf1 ? 3 : NELEM(invoke), status);
}

static int stdlib_companion_fd_error(const ROMlib_carbon_reference* reference, uint32 record, uint32 status)
{
    uint16 os_error;
    return toolbox_utils_read_half(record + 2, &os_error) && stdlib_companion_errno(reference, status, os_error, NULL);
}

static int stdlib_companion_fd_transfer(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                        bool write)
{
    const uint32 descriptor = call->words[0], buffer = call->words[1], count = call->words[2];
    call->words[0] = UINT32_MAX;
    uint32 record;
    if (!stdlib_companion_fd_record(reference, descriptor, &record))
        return 0;
    if (!record)
        return 1;
    uint16 flags;
    if (!toolbox_utils_read_half(record, &flags))
        return 0;
    if (!(flags & (write ? 2 : 1)))
        return stdlib_companion_errno(reference, 9, 0, NULL);
    uint32 status;
    if (!cfp_write(record + 0xc, count) || !cfp_write(record + 0x10, buffer) ||
        !stdlib_companion_fd_callback(reference, record, write ? 0x10 : 0xc, 0xf1, 0, 0, &status))
        return 0;
    if (status)
        return stdlib_companion_fd_error(reference, record, status);
    uint32 remaining;
    if (!cfp_get(record + 0xc, &remaining))
        return 0;
    call->words[0] = count - remaining;
    return 1;
}

static int stdlib_companion_fd_command(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       uint32 command)
{
    const uint32 descriptor = call->words[0], data = call->words[2];
    uint32 record;
    call->words[0] = UINT32_MAX;
    if (!stdlib_companion_fd_record(reference, descriptor, &record))
        return 0;
    if (!record)
        return 1;
    uint32 status;
    if (command == 0x6601) {
        if ((int32)data < 0)
            return stdlib_companion_errno(reference, 22, 0, NULL);
        _Alignas(4) uint32 new_descriptor = CL(UINT32_MAX - data);
        const uint32 request = US_TO_SYN68K(&new_descriptor);
        uint32 destination;
        if (!cfp_private(reference, 0x1458c, &request, 1, &destination))
            return 0;
        if (!destination)
            return 1;
        if (!stdlib_companion_fd_record(reference, descriptor, &record) || !record ||
            !cfp_move(destination, record, 0x14) ||
            !stdlib_companion_fd_callback(reference, record, 0x14, 0xff1, command, 0, &status))
            return 0;
        if (status)
            return toolbox_utils_write_half(destination, 0) && stdlib_companion_fd_error(reference, record, status);
        call->words[0] = CL(new_descriptor);
        return 1;
    }
    if (!stdlib_companion_fd_callback(reference, record, 0x14, 0xff1, command, data, &status))
        return 0;
    if (status)
        return stdlib_companion_fd_error(reference, record, status);
    call->words[0] = 0;
    return 1;
}

static int stdlib_companion_toolbox_count(const ROMlib_carbon_reference* reference, uint32* count)
{
    const uint32 lower[] = {0xa86e, 1}, upper[] = {0xaa6e, 1};
    uint32 a, b;
    if (!cfp_private(reference, 0x14d84, lower, NELEM(lower), &a) ||
        !cfp_private(reference, 0x14d84, upper, NELEM(upper), &b))
        return 0;
    *count = a == b ? 0x200 : 0x400;
    return 1;
}

static int carbon_std_binhex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("binhex", 0x50c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 value = call->words[0];
    const uint32 output = call->words[1], count = call->words[2];
    call->words[0] = output;
    if (!count)
        return 1;
    Byte* bytes = ROMlib_carbon_guest_memory(output, count, 1);
    if (!bytes)
        return 0;
    memset(bytes, '0', count);
    if ((int32)count <= 0)
        return 1;
    for (uint32 i = count; i && value; value >>= 4) {
        const unsigned digit = value & 15;
        call->words[0] = digit < 10 ? 0 : 7;
        bytes[--i] = '0' + digit + call->words[0];
    }
    return 1;
}

static int carbon_std_getenv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getenv", 0x2b20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 name = call->words[0], toc = US_TO_SYN68K(reference.toc);
    if (!name)
        return 1;
    uint32 callback;
    if (!cfp_get(toc + 0x1794, &callback))
        return 0;
    if (callback) {
        const uint32 invoke[] = {callback, 0xf1, name};
        return cfp_private(&reference, 0x14dcc, invoke, NELEM(invoke), &call->words[0]);
    }
    uint32 state, table, version;
    if (!cfp_get(toc - 0x50, &state) || !cfp_get(state + 0xa, &table))
        return 0;
    call->words[0] = 0;
    if (!table)
        return 1;
    if (!cfp_get(toc + 0x179c, &version))
        return 0;
    if ((int32)version >= 5) {
        _Alignas(4) uint32 key = CL(name);
        const uint32 lookup[] = {US_TO_SYN68K(&key), table};
        uint32 handle, entry;
        if (!cfp_private(&reference, 0x14c4c, lookup, NELEM(lookup), &handle))
            return 0;
        if (!handle)
            return 1;
        if (!cfp_get(handle, &entry))
            return 0;
        if (!entry)
            return 1;
        const Byte* text;
        uint32 length;
        if (!stdlib_companion_bytes(entry, UINT32_MAX, &text, &length))
            return 0;
        call->words[0] = entry + length + 1;
        return 1;
    }
    for (uint32 slot = table; slot <= UINT32_MAX - 4; slot += 4) {
        uint32 entry;
        if (!cfp_get(slot, &entry))
            return 0;
        if (!entry)
            return 1;
        const uint32 compare[] = {name, entry};
        uint32 difference;
        if (!cfp_private(&reference, 0x14c04, compare, NELEM(compare), &difference))
            return 0;
        if (!difference) {
            const Byte* text;
            uint32 length;
            if (!stdlib_companion_bytes(entry, UINT32_MAX, &text, &length))
                return 0;
            if (length)
                call->words[0] = entry + length + 1;
        }
    }
    return 0;
}

static int carbon_std_setenv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("setenv", 0x2c88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 name = call->words[0], value = call->words[1];
    uint32 callback;
    if (!cfp_get(US_TO_SYN68K(reference.toc) + 0x1798, &callback))
        return 0;
    call->words[0] = 1;
    const uint32 invoke[] = {callback, 0x3f1, name, value};
    return !callback || !name || !value || cfp_private(&reference, 0x14dcc, invoke, NELEM(invoke), &call->words[0]);
}

static int carbon_std__uerror(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_uerror", 0xcc74, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_errno(&reference, call->words[0], (uint16)call->words[1], &call->words[0]);
}

static int carbon_std_read(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("read", 0xc174, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_fd_transfer(&reference, call, false);
}

static int carbon_std_write(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("write", 0xc2c0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_fd_transfer(&reference, call, true);
}

static int carbon_std_close(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("close", 0xc084, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 descriptor = call->words[0];
    call->words[0] = UINT32_MAX;
    uint32 record;
    if (!stdlib_companion_fd_record(&reference, descriptor, &record))
        return 0;
    if (!record)
        return 1;
    uint32 status;
    if (!stdlib_companion_fd_callback(&reference, record, 8, 0xf1, 0, 0, &status) ||
        !toolbox_utils_write_half(record, 0))
        return 0;
    if (status)
        return stdlib_companion_fd_error(&reference, record, status);
    call->words[0] = 0;
    return 1;
}

static int carbon_std_ioctl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ioctl", 0xc40c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_fd_command(&reference, call, call->words[1]);
}

static int carbon_std_lseek(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("lseek", 0xcd40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) uint32 position[] = {CL(call->words[2]), CL(call->words[1])};
    call->words[2] = US_TO_SYN68K(position);
    if (!stdlib_companion_fd_command(&reference, call, 0x6600))
        return 0;
    if (!call->words[0])
        call->words[0] = CL(position[1]);
    return 1;
}

static int carbon_std_fcntl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fcntl", 0xcd88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (call->words[1]) {
        call->words[0] = UINT32_MAX;
        return stdlib_companion_errno(&reference, 22, 0, NULL);
    }
    return stdlib_companion_fd_command(&reference, call, 0x6601);
}

static int carbon_std_dup(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("dup", 0xcddc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[2] = 0;
    return stdlib_companion_fd_command(&reference, call, 0x6601);
}

static int carbon_std_ftell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ftell", 0x125dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    uint32 count, adjustment = 0;
    uint16 flags, descriptor;
    if (!cfp_get(stream, &count) || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if ((int32)count < 0) {
        count = 0;
        if (!cfp_write(stream, 0))
            return 0;
    }
    if (flags & 1)
        adjustment = 0 - count;
    else if (flags & 0x82) {
        if ((flags & 6) == 2) {
            uint32 buffer, cursor;
            if (!cfp_get(stream + 8, &buffer))
                return 0;
            if (buffer) {
                if (!cfp_get(stream + 4, &cursor))
                    return 0;
                adjustment = cursor - buffer;
            }
        }
    }
    else {
        call->words[0] = UINT32_MAX;
        return cfp_write(US_TO_SYN68K(reference.toc) + 0x1334, 22);
    }
    if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
        return 0;
    ROMlib_carbon_ppc_frame seek = {.words = {descriptor, 0, 0}};
    _Alignas(4) uint32 position[] = {CL(UINT32_C(1)), 0};
    seek.words[2] = US_TO_SYN68K(position);
    if (!stdlib_companion_fd_command(&reference, &seek, 0x6600))
        return 0;
    const uint32 result = seek.words[0] ? UINT32_MAX : CL(position[1]);
    call->words[0] = result;
    if ((int32)result < 0)
        return cfp_write(US_TO_SYN68K(reference.toc) + 0x1334, 22);
    call->words[0] += adjustment;
    return 1;
}

static int carbon_std_fseek(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fseek", 0x12450, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0], origin = call->words[2];
    uint32 offset = call->words[1], status = 0;
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    flags &= ~0x10;
    if (!toolbox_utils_write_half(stream + 0x12, flags))
        return 0;
    if (flags & 1) {
        uint32 buffer, count, cursor;
        if (!cfp_get(stream + 8, &buffer))
            return 0;
        if ((int32)origin <= 1 && buffer && !(flags & 4)) {
            if (!cfp_get(stream, &count))
                return 0;
            uint32 relative = offset;
            if (!origin) {
                uint16 descriptor;
                if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
                    return 0;
                const uint32 tell[] = {descriptor, 0, 1};
                uint32 position;
                if (!cfp_private(&reference, 0x147e4, tell, NELEM(tell), &position))
                    return 0;
                relative += count - position;
            }
            else
                offset -= count;
            if (!(flags & 0x80) && (int32)count > 0 && (int32)relative <= (int32)count) {
                if (!cfp_get(stream + 4, &cursor))
                    return 0;
                if ((int32)relative >= (int32)(buffer - cursor)) {
                    call->words[0] = 0;
                    return cfp_write(stream + 4, cursor + relative) && cfp_write(stream, count - relative);
                }
            }
        }
        if ((flags & 0x80) && (!cfp_write(stream + 4, buffer) || !toolbox_utils_write_half(stream + 0x12, flags & ~1)))
            return 0;
        uint16 descriptor;
        if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
            return 0;
        const uint32 seek[] = {descriptor, offset, origin};
        if (!cfp_private(&reference, 0x147e4, seek, NELEM(seek), &status) || !cfp_write(stream, 0))
            return 0;
    }
    else if (flags & 0x82) {
        if (!cfp_private(&reference, 0x1470c, &stream, 1, NULL) || !toolbox_utils_read_half(stream + 0x12, &flags))
            return 0;
        if (flags & 0x80) {
            uint32 buffer;
            if (!cfp_get(stream + 8, &buffer) || !toolbox_utils_write_half(stream + 0x12, flags & ~2) ||
                !cfp_write(stream, 0) || !cfp_write(stream + 4, buffer))
                return 0;
        }
        uint16 descriptor;
        if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
            return 0;
        const uint32 seek[] = {descriptor, offset, origin};
        if (!cfp_private(&reference, 0x147e4, seek, NELEM(seek), &status))
            return 0;
    }
    call->words[0] = status == UINT32_MAX ? UINT32_MAX : 0;
    return 1;
}

static int carbon_std___NumToolboxTraps(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__NumToolboxTraps", 0x12fd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_toolbox_count(&reference, &call->words[0]);
}

static int carbon_std___GetTrapType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__GetTrapType", 0x1303c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    call->words[0] = (call->words[0] & 0x800) != 0;
    return 1;
}

static int carbon_std_TrapAvailable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("TrapAvailable", 0x13054, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 trap_word = (uint16)call->words[0];
    const bool toolbox = (trap_word & 0x800) != 0;
    if (toolbox) {
        uint32 count;
        if (!stdlib_companion_toolbox_count(&reference, &count))
            return 0;
        trap_word &= 0x7ff;
        if (trap_word >= count)
            trap_word = 0xa89f;
    }
    uint32 address, absent_address;
    const uint32 query[] = {trap_word, toolbox}, missing[] = {0xa89f, 1};
    if (!cfp_private(&reference, 0x14d84, query, NELEM(query), &address) ||
        !cfp_private(&reference, 0x14d84, missing, NELEM(missing), &absent_address))
        return 0;
    call->words[0] = address != absent_address;
    return 1;
}

enum stdlib_allocator_operation {
    stdlib_allocate,
    stdlib_allocate_clear,
    stdlib_deallocate,
    stdlib_reallocate,
};

static int stdlib_companion_allocate(const ROMlib_carbon_reference* reference, uint32 size, uint32* output)
{
    *output = 0;
    if (size >= cfp_toc(reference, 0xd70))
        return 1;
    if (size <= 0x4000) {
        uint32 pool;
        if (!cfp_private(reference, 0xe4c, &size, 1, &pool))
            return 0;
        if (pool)
            return cfp_private(reference, 0xf70, &pool, 1, output);
    }
    return cfp_private(reference, 0x10ac, &size, 1, output);
}

static int stdlib_companion_release(const ROMlib_carbon_reference* reference, uint32 pointer, uint32 mask)
{
    if (!pointer || (pointer & mask) || pointer == 0xdfdfdfdf || pointer < 8)
        return 1;
    uint32 prefix;
    uint16 tag;
    if (!cfp_get(pointer - 8, &prefix) || !toolbox_utils_read_half(pointer - 4, &tag))
        return 0;
    if (tag == 0xdbac)
        return 1;
    const uint32 header = pointer - 8;
    if (prefix == UINT32_C(0xfabcdeff))
        return cfp_private(reference, 0x1138, &header, 1, NULL);
    if (tag != 0xcabd || !prefix || prefix == 0xdfdfdfdf || (prefix & mask))
        return 1;
    const uint32 release[] = {prefix, header};
    return cfp_private(reference, 0x1000, release, NELEM(release), NULL);
}

static int stdlib_companion_reallocate(const ROMlib_carbon_reference* reference, uint32 pointer, uint32 size,
                                       uint32 alignment, uint32* output)
{
    if (!pointer)
        return stdlib_companion_allocate(reference, size, output);
    *output = 0;
    const uint32 mask = alignment - 1;
    if (!size)
        return stdlib_companion_release(reference, pointer, mask);
    if (pointer < 8)
        return 1;

    uint32 header;
    if (!cfp_get(pointer - 8, &header))
        return 0;
    uint32 extent;
    if (header == UINT32_C(0xfabcdeff)) {
        uint32 storage;
        if (!cfp_get(pointer - 4, &storage))
            return 0;
        if (!storage || storage == 0xdfdfdfdf)
            return 1;
        if (!cfp_private(reference, 0x14ed4, &storage, 1, &extent))
            return 0;
        if (extent < alignment + 8)
            return 1;
        extent -= alignment + 8;
        uint32 resized = storage;
        if (size != extent) {
            if (size >= cfp_toc(reference, 0xd70) || size > UINT32_MAX - alignment - 8)
                return 1;
            const uint32 resize[] = {storage, size + alignment + 8};
            if (!cfp_private(reference, 0x143f4, resize, NELEM(resize), &resized))
                return 0;
        }
        if (resized) {
            *output = pointer;
            return 1;
        }
    }
    else {
        uint16 tag;
        if (!toolbox_utils_read_half(pointer - 4, &tag))
            return 0;
        if (tag != 0xcabd || !header || header == 0xdfdfdfdf || (header & mask))
            return 1;
        Byte bucket;
        if (!toolbox_utils_read_byte(header + 4, &bucket) || bucket >= 28)
            return 0;
        extent = 1u << (bucket + 4);
        if (size <= extent) {
            *output = pointer;
            return 1;
        }
    }

    if (!stdlib_companion_allocate(reference, size, output))
        return 0;
    if (!*output)
        return 1;
    if (!cfp_move(*output, pointer, MIN(size, extent)))
        return 0;
    if (header == UINT32_C(0xfabcdeff)) {
        const uint32 release = pointer - 8;
        return cfp_private(reference, 0x1138, &release, 1, NULL);
    }
    const uint32 release[] = {header, pointer - 8};
    return cfp_private(reference, 0x1000, release, NELEM(release), NULL);
}

static int stdlib_companion_allocator(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32 alignment,
                                      enum stdlib_allocator_operation operation)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(reference.toc);
    const bool two_arguments = operation == stdlib_allocate_clear || operation == stdlib_reallocate;
    const uint32 allocator = toc + (alignment == 16 ? 0x1bd8 : 0x1ba8);
    const uint32 vector = two_arguments ? cfp_toc(&reference, (uint32)-0x18c) : toc + 0x1c04;
    const uint32 target = two_arguments ? allocator : cfp_toc(&reference, (uint32)(alignment == 16 ? -0x198 : -0x194));
    if (!cfp_write(toc + 0xd6c, alignment) || !cfp_write(vector, target) || !cfp_write(toc + 0x1c08, alignment - 1))
        return 0;

    const uint32 pointer = call->words[0], argument = call->words[1];
    if (operation == stdlib_deallocate)
        return stdlib_companion_release(&reference, pointer, alignment - 1);
    if (operation == stdlib_reallocate)
        return stdlib_companion_reallocate(&reference, pointer, argument, alignment, &call->words[0]);

    const uint32 size = operation == stdlib_allocate_clear ? pointer * argument : pointer;
    if (!stdlib_companion_allocate(&reference, size, &call->words[0]))
        return 0;
    return operation != stdlib_allocate_clear || !call->words[0] || cfp_clear(call->words[0], size);
}

static int carbon_std_malloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "malloc", 0x14bc, 8, stdlib_allocate);
}

static int carbon_std_calloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "calloc", 0x14dc, 8, stdlib_allocate_clear);
}

static int carbon_std_free(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "free", 0x14fc, 8, stdlib_deallocate);
}

static int carbon_std_realloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "realloc", 0x151c, 8, stdlib_reallocate);
}

static int carbon_std_vec_malloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "vec_malloc", 0x153c, 16, stdlib_allocate);
}

static int carbon_std_vec_calloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "vec_calloc", 0x155c, 16, stdlib_allocate_clear);
}

static int carbon_std_vec_free(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "vec_free", 0x157c, 16, stdlib_deallocate);
}

static int carbon_std_vec_realloc(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_allocator(call, "vec_realloc", 0x159c, 16, stdlib_reallocate);
}

static int carbon_std__SA_DeletePtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_SA_DeletePtr", 0x2904, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 pointer = call->words[0];
    return cfp_private(&reference, 0x14e44, &pointer, 1, NULL) &&
           cfp_private(&reference, 0x14e5c, NULL, 0, &call->words[0]);
}

static int carbon_std__SA_SetPtrSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_SA_SetPtrSize", 0x2930, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 pointer = call->words[0];
    uint32 status;
    if (!cfp_private(&reference, 0x14e8c, call->words, 2, NULL) || !cfp_private(&reference, 0x14e5c, NULL, 0, &status))
        return 0;
    call->words[0] = status ? 0 : pointer;
    return 1;
}

static int carbon_std__SA_GetPID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_SA_GetPID", 0x2978, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) uint16 address[2] = {0};
    const uint32 output[] = {US_TO_SYN68K(address), US_TO_SYN68K(address + 1)};
    uint32 status;
    if (!cfp_private(&reference, 0x14e74, output, NELEM(output), &status))
        return 0;
    call->words[0] = status == (uint32)-0xc1e
                         ? 0
                         : ((uint32)(int32)(int16)CW(address[1]) << 8) | (uint32)(int32)(int16)CW(address[0]);
    return 1;
}

static int stdlib_companion_search_order(uint32 callback, uint32 key, uint32 element, int32* order)
{
    const uint32 args[] = {key, element};
    uint32 result;
    if (!cfp_callback(callback, args, NELEM(args), &result))
        return 0;
    *order = (int32)result;
    return 1;
}

static int carbon_std_bsearch(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("bsearch", 0x5a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 key = call->words[0], base = call->words[1], count = call->words[2];
    const uint32 width = call->words[3], compare = call->words[4];
    call->words[0] = 0;
    if (!width || !count || (uint64_t)count * width > (uint64_t)UINT32_MAX - base + 1)
        return 1;

    uint32 low = 0, high = count;
    while (low < high) {
        const uint32 middle = low + (high - low - 1) / 2;
        const uint32 element = base + middle * width;
        int32 order;
        if (!stdlib_companion_search_order(compare, key, element, &order))
            return 0;
        if (!order) {
            call->words[0] = element;
            return 1;
        }
        if (order < 0)
            high = middle;
        else
            low = middle + 1;
    }
    return 1;
}

static void stdlib_companion_swap_records(Byte* a, Byte* b, uint32 width)
{
    for (uint32 i = 0; i < width; ++i) {
        const Byte saved = a[i];
        a[i] = b[i];
        b[i] = saved;
    }
}

/* Sift a displaced element to restore the max heap, retaining guest callback arguments. */
static int stdlib_companion_sort_sift(Byte* data, uint32 base, uint32 width, uint32 compare, uint32 root, uint32 count)
{
    while (root < count / 2) {
        uint32 child = root * 2 + 1;
        int32 order;
        if (child + 1 < count) {
            if (!stdlib_companion_search_order(compare, base + child * width, base + (child + 1) * width, &order))
                return 0;
            if (order < 0)
                ++child;
        }
        if (!stdlib_companion_search_order(compare, base + root * width, base + child * width, &order))
            return 0;
        if (order >= 0)
            break;
        stdlib_companion_swap_records(data + root * width, data + child * width, width);
        root = child;
    }
    return 1;
}

static int carbon_std_qsort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("qsort", 0x1bf0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 base = call->words[0], count = call->words[1], width = call->words[2], compare = call->words[3];
    if (count < 2 || !width)
        return 1;
    const uint64_t extent = (uint64_t)count * width;
    if (extent > UINT32_MAX || extent > (uint64_t)UINT32_MAX - base + 1)
        return 0;
    Byte* data = ROMlib_carbon_guest_memory(base, (uint32)extent, 1);
    if (!data)
        return 0;

    for (uint32 parent = count / 2; parent; --parent) {
        if (!stdlib_companion_sort_sift(data, base, width, compare, parent - 1, count))
            return 0;
    }
    for (uint32 last = count - 1; last; --last) {
        stdlib_companion_swap_records(data, data + last * width, width);
        if (!stdlib_companion_sort_sift(data, base, width, compare, 0, last))
            return 0;
    }
    return 1;
}

static int stdlib_companion_strtod(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference, uint32 end)
{
    const uint32 text = call->words[0];
    _Alignas(4) uint16 index = 0, valid = 0;
    _Alignas(4) Byte decimal[ROMLIB_PPC_DECIMAL_SIZE] = {0};
    const uint32 parse[] = {text, US_TO_SYN68K(&index), US_TO_SYN68K(decimal), US_TO_SYN68K(&valid)};
    double value;
    if (!cfp_import(reference, 0x14f7c, "MathLib", "str2dec", parse, NELEM(parse), NULL) ||
        !ROMlib_ppc_dec2num(decimal, &value))
        return 0;
    if (end && !cfp_write(end, text + (int16)CW(index)))
        return 0;
    memcpy(&call->floating[0], &value, sizeof value);
    return 1;
}

static int carbon_std_atof(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("atof", 0xb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_strtod(call, &reference, 0);
}

static int carbon_std_strtod(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strtod", 0x280, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_strtod(call, &reference, call->words[1]);
}

static int stdlib_companion_cvt(ROMlib_carbon_ppc_frame* call, uint32 output, int16 count, Byte style, uint32 point,
                                uint32 sign)
{
    Byte* decimal = ROMlib_carbon_guest_memory(output, ROMLIB_PPC_DECIMAL_SIZE, 1);
    if (!decimal)
        return 0;
    if (!ROMlib_carbon_math_binary_to_decl(call, style, count, decimal))
        return 0;
    if (decimal[5] == '?' && !ROMlib_carbon_math_binary_to_decl(call, 0, 32, decimal))
        return 0;

    int32 exponent = (int16)((decimal[2] << 8) | decimal[3]);
    if (decimal[5] == '0') {
        decimal[2] = 0;
        decimal[3] = 0;
        exponent = 0;
    }

    const Byte length = decimal[4];
    const bool nonfinite = decimal[5] == 'I' || decimal[5] == 'N';
    if (length >= ROMLIB_PPC_DECIMAL_SIZE - 5 || (!nonfinite && !cfp_write(point, (uint32)(exponent + length))) ||
        !cfp_write(sign, (uint32)(int32)(int8)decimal[0]))
        return 0;
    decimal[5 + length] = 0;
    call->words[0] = output + 5;
    return 1;
}

static int carbon_std__cvt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_cvt", 0xf8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 style;
    if (!ROMlib_carbon_frame_word(call, 8, &style))
        return 0;
    return stdlib_companion_cvt(call, call->words[0], (int16)call->words[5], (Byte)style, call->words[6],
                                call->words[7]);
}

static int carbon_std_ecvt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ecvt", 0x208, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 buffer = cfp_toc(&reference, (uint32)-0x1ec);
    return stdlib_companion_cvt(call, buffer, (int16)call->words[4], 0, call->words[5], call->words[6]);
}

static int carbon_std_fcvt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fcvt", 0x244, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 buffer = cfp_toc(&reference, (uint32)-0x1e8);
    return stdlib_companion_cvt(call, buffer, (int16)call->words[4], 1, call->words[5], call->words[6]);
}

/* StdCLib marks an FSSpec with this prefix so device callbacks can distinguish it from a C path. */
typedef struct stdlib_spec_path {
    uint32 signature;
    Byte spec[70];
} stdlib_spec_path;

static int stdlib_companion_spec_path(uint32 input, stdlib_spec_path* storage, uint32* output)
{
    const void* bytes = ROMlib_carbon_guest_memory(input, sizeof storage->spec, 0);
    if (!bytes)
        return 0;
    storage->signature = CL(0x00187f1b);
    memcpy(storage->spec, bytes, sizeof storage->spec);
    *output = US_TO_SYN68K(storage);
    return 1;
}

static int stdlib_companion_file_access(const ROMlib_carbon_reference* reference, uint32 used_device, uint32 path,
                                        uint32 operation, uint32 parameter, uint32* response)
{
    *response = UINT32_MAX;
    Byte first = 0;
    uint32 signature;
    if (path && !toolbox_utils_read_byte(path, &first))
        return 0;
    if (!path || (!first && (!cfp_get(path, &signature) || signature != 0x00187f1b)))
        return stdlib_companion_errno(reference, 22, 0, NULL);

    const uint32 state = cfp_toc(reference, (uint32)-0x50);
    uint32 handlers;
    if (!cfp_get(state + 0x20, &handlers))
        return 0;
    if (!handlers) {
        const uint32 code = cfp_toc(reference, (uint32)-0xa0);
        if (!cfp_private(reference, 0x14ae4, &code, 1, &handlers))
            return 0;
        if (!handlers)
            return stdlib_companion_errno(reference, 12, 0, NULL);
        if (!cfp_write(state + 0x20, handlers))
            return 0;
    }

    unsigned count = 0;
    for (; count < 5; ++count) {
        uint32 entry;
        if (!cfp_get(handlers + 4 + count * 24, &entry))
            return 0;
        if (!entry)
            break;
    }

    uint32 result = 0x40000006;
    while (count) {
        const uint32 device = handlers + (--count * 24);
        uint32 procedure;
        if (!cfp_get(device + 4, &procedure))
            return 0;
        const uint32 args[] = {procedure, 0xff1, path, operation, parameter};
        if (!cfp_private(reference, 0x14dcc, args, NELEM(args), &result))
            return 0;
        if ((int32)result >= 0) {
            if (used_device && !cfp_write(used_device, device))
                return 0;
            break;
        }
    }

    if (!(result & 0x40000000)) {
        *response = result;
        return 1;
    }
    const uint16 error = (int16)result < 0 ? (uint16)result : 0;
    return stdlib_companion_errno(reference, error ? 0 : result & ~0x40000000, error, NULL);
}

static int stdlib_companion_grow_file_table(const ROMlib_carbon_reference* reference, uint32 table, uint32 size,
                                            uint32* resized)
{
    uint32 previous = 0;
    *resized = 0;
    if (table && !cfp_private(reference, 0x14ed4, &table, 1, &previous))
        return 0;
    if (table && (int32)size < (int32)previous) {
        const uint32 shrink[] = {table, size};
        *resized = table;
        return cfp_private(reference, 0x14e8c, shrink, NELEM(shrink), NULL);
    }

    uint32 error;
    if (!cfp_private(reference, 0x14eec, &size, 1, resized) || !cfp_private(reference, 0x14e5c, NULL, 0, &error))
        return 0;
    if (error || !*resized) {
        *resized = 0;
        return 1;
    }
    if (!cfp_move(*resized, table, previous) || !cfp_clear(*resized + previous, size - previous))
        return 0;
    return !table || cfp_private(reference, 0x14e44, &table, 1, NULL);
}

static int stdlib_companion_get_io_port(const ROMlib_carbon_reference* reference, uint32 number, uint32* port)
{
    const uint32 state = cfp_toc(reference, (uint32)-0x50);
    uint32 encoded;
    uint16 size;
    *port = 0;
    if (!cfp_get(number, &encoded) || !toolbox_utils_read_half(state + 0x1a, &size))
        return 0;
    if (!size && (!cfp_private(reference, 0xc604, NULL, 0, NULL) || !toolbox_utils_read_half(state + 0x1a, &size)))
        return 0;

    const bool allocate = (int32)encoded < 0;
    uint32 index = allocate ? ~encoded : encoded;
    const uint32 count = size / 20;
    if (index >= count)
        return stdlib_companion_errno(reference, allocate ? 22 : 9, 0, NULL);

    uint32 table;
    if (!cfp_get(state + 0x1c, &table))
        return 0;
    uint16 flags;
    if (!allocate) {
        if (!toolbox_utils_read_half(table + index * 20, &flags))
            return 0;
        if (!flags)
            return stdlib_companion_errno(reference, 9, 0, NULL);
        *port = table + index * 20;
        return 1;
    }

    for (; index < count; ++index) {
        if (!toolbox_utils_read_half(table + index * 20, &flags))
            return 0;
        if (!flags)
            break;
    }
    if (index == count) {
        const uint32 requested = size + 400;
        uint32 new_table = 0;
        if (requested <= INT16_MAX && !stdlib_companion_grow_file_table(reference, table, requested, &new_table))
            return 0;
        if (!new_table)
            return stdlib_companion_errno(reference, 24, 0, NULL);
        table = new_table;
        if (!cfp_write(state + 0x1c, table) || !toolbox_utils_write_half(state + 0x1a, requested))
            return 0;
    }
    *port = table + index * 20;
    return cfp_write(number, index);
}

static int stdlib_companion_open_file(const ROMlib_carbon_reference* reference, uint32 path, uint16 flags,
                                      uint32* descriptor)
{
    _Alignas(4) uint32 number = CL(UINT32_MAX), device = 0;
    uint32 port;
    *descriptor = UINT32_MAX;
    if (!stdlib_companion_get_io_port(reference, US_TO_SYN68K(&number), &port))
        return 0;
    if (!port)
        return 1;
    if (!toolbox_utils_write_half(port, flags + 1) || !toolbox_utils_write_half(port + 2, 0) || !cfp_write(port + 4, 0))
        return 0;

    uint32 status;
    const bool opened = stdlib_companion_file_access(reference, US_TO_SYN68K(&device), path, 0x6400, port, &status);
    if (!opened || status)
        return toolbox_utils_write_half(port, 0) && opened;

    uint32 handler;
    if (!cfp_get(port + 4, &handler) || (!handler && !cfp_write(port + 4, CL(device))))
        return 0;
    *descriptor = CL(number);
    return 1;
}

static int carbon_std_remove(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("remove", 0x6ef4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_file_access(&reference, 0, path, 0x6401, 0, &call->words[0]);
}

static int carbon_std_FSp_remove(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_remove", 0x6f20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_file_access(&reference, 0, path, 0x6401, 0, &call->words[0]);
}

static int carbon_std_rename(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("rename", 0x6f8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_file_access(&reference, 0, path, 0x6402, call->words[1], &call->words[0]);
}

static int carbon_std_FSp_rename(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_rename", 0x6fb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_file_access(&reference, 0, path, 0x6402, call->words[1], &call->words[0]);
}

static int carbon_std_unlink(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("unlink", 0xce08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_file_access(&reference, 0, path, 0x6401, 0, &call->words[0]);
}

static int carbon_std_FSp_unlink(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_unlink", 0xce34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_file_access(&reference, 0, path, 0x6401, 0, &call->words[0]);
}

static int carbon_std__faccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_faccess", 0xd230, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 used_device = call->words[0];
    return stdlib_companion_file_access(&reference, used_device, call->words[1], call->words[2], call->words[3],
                                        &call->words[0]);
}

static int carbon_std_faccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("faccess", 0xbe8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_file_access(&reference, 0, path, call->words[1], call->words[2], &call->words[0]);
}

static int carbon_std_FSp_faccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_faccess", 0xbec0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_file_access(&reference, 0, path, call->words[1], call->words[2], &call->words[0]);
}

static int carbon_std___growFileTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__growFileTable", 0xcea0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[0];
    return stdlib_companion_grow_file_table(&reference, table, call->words[1], &call->words[0]);
}

static int carbon_std__getIOPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_getIOPort", 0xc790, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 number = call->words[0];
    return stdlib_companion_get_io_port(&reference, number, &call->words[0]);
}

static int carbon_std_open(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("open", 0xbf30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_open_file(&reference, path, (uint16)call->words[1], &call->words[0]);
}

static int carbon_std_FSp_open(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_open", 0xc020, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_open_file(&reference, path, (uint16)call->words[1], &call->words[0]);
}

static int carbon_std_creat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("creat", 0xccb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    return stdlib_companion_open_file(&reference, path, 0x301, &call->words[0]);
}

static int carbon_std_FSp_creat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_creat", 0xccd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    return stdlib_companion_open_file(&reference, path, 0x301, &call->words[0]);
}

static int carbon_std_access(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("access", 0xbdf4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    if (!cfp_private(&reference, 0x14d9c, &path, 1, NULL))
        return 0;
    const uint32 create[] = {path, 0, 0x3f3f3f3f, 0x3f3f3f3f};
    const uint32 remove[] = {path, 0};
    uint32 error;
    bool created = cfp_private(&reference, 0x1506c, create, NELEM(create), &error);
    if (created && !error)
        created = cfp_private(&reference, 0x15084, remove, NELEM(remove), NULL);
    if (!cfp_private(&reference, 0x14e2c, &path, 1, NULL) || !created)
        return 0;
    call->words[0] = error ? 0 : UINT32_MAX;
    return 1;
}

static int stdlib_companion_flush_one(const ROMlib_carbon_reference* reference, uint32 stream, uint32* result)
{
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (!(flags & 2)) {
        *result = 0;
        return cfp_write(stream, 0);
    }

    while ((flags & 6) == 2) {
        uint32 base, cursor;
        if (!cfp_get(stream + 8, &base) || !cfp_get(stream + 4, &cursor))
            return 0;
        if (!base || cursor <= base)
            break;
        uint32 status;
        if (!cfp_private(reference, 0x145ec, &stream, 1, &status) || !toolbox_utils_read_half(stream + 0x12, &flags))
            return 0;
        uint32 current;
        if (!cfp_get(stream + 4, &current))
            return 0;
        if (status == UINT32_MAX && current == cursor)
            break;
    }
    *result = (flags & 0x20) ? UINT32_MAX : 0;
    return 1;
}

static int carbon_std_fflush(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fflush", 0x1189c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    if (stream)
        return stdlib_companion_flush_one(&reference, stream, &call->words[0]);

    const uint32 limit = cfp_toc(&reference, (uint32)-0x70);
    uint32 end;
    if (!cfp_get(limit, &end))
        return 0;
    uint32 result = 0;
    for (uint32 current = US_TO_SYN68K(reference.toc) + 0x13c8; current < end; current += 24) {
        uint16 flags;
        uint32 status;
        if (!toolbox_utils_read_half(current + 0x12, &flags))
            return 0;
        if (flags & 2) {
            if (!stdlib_companion_flush_one(&reference, current, &status) || !cfp_get(limit, &end))
                return 0;
            result |= status;
        }
    }
    call->words[0] = result ? UINT32_MAX : 0;
    return 1;
}

static int stdlib_companion_close_stream(const ROMlib_carbon_reference* reference, uint32 stream, uint32* result)
{
    *result = UINT32_MAX;
    if (!stream)
        return 1;

    const uint32 errno_address = US_TO_SYN68K(reference->toc) + 0x1334;
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (flags & 0x83) {
        *result = 0;
        if (!(flags & 4) && !stdlib_companion_flush_one(reference, stream, result))
            return 0;
        uint16 descriptor;
        uint32 closed;
        if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
            return 0;
        const uint32 fd = descriptor;
        if (!cfp_import(reference, 0x14664, "StdCLib", "close", &fd, 1, &closed))
            return 0;
        if ((int32)closed < 0) {
            *result = UINT32_MAX;
            if (!cfp_write(errno_address, 2))
                return 0;
        }
    }
    else if (!flags && !cfp_write(errno_address, 2))
        return 0;

    uint32 buffer;
    if (!toolbox_utils_read_half(stream + 0x12, &flags) || !cfp_get(stream + 8, &buffer))
        return 0;
    if (flags & 8) {
        if (!cfp_private(reference, 0x14e44, &buffer, 1, NULL) || !cfp_write(stream + 8, 0))
            return 0;
        buffer = 0;
    }
    return cfp_write(stream + 4, buffer) && toolbox_utils_write_half(stream + 0x12, 0) && cfp_write(stream, 0);
}

static int carbon_std_fclose(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fclose", 0x11a20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    return stdlib_companion_close_stream(&reference, stream, &call->words[0]);
}

static int stdlib_companion_find_stream(const ROMlib_carbon_reference* reference, uint32* stream)
{
    uint32 end;
    *stream = 0;
    if (!cfp_get(cfp_toc(reference, (uint32)-0x70), &end))
        return 0;
    for (uint32 current = US_TO_SYN68K(reference->toc) + 0x13c8; current < end; current += 24) {
        uint16 flags;
        if (!toolbox_utils_read_half(current + 0x12, &flags))
            return 0;
        if (!(flags & 0x83)) {
            *stream = current;
            break;
        }
    }
    return 1;
}

static int carbon_std__findiop(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_findiop", 0x11dbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_find_stream(&reference, &call->words[0]);
}

static int stdlib_companion_mode(uint32 address, Byte mode[4])
{
    for (uint32 i = 0; i < 4; ++i) {
        if (!toolbox_utils_read_byte(address + i, mode + i))
            return 0;
        if (!mode[i])
            break;
    }
    return 1;
}

static int stdlib_companion_init_stream(uint32 stream, uint16 flags, uint16 descriptor)
{
    return cfp_clear(stream, 0x16) && toolbox_utils_write_half(stream + 0x12, flags) &&
           toolbox_utils_write_half(stream + 0x14, descriptor);
}

static int stdlib_companion_open_stream(const ROMlib_carbon_reference* reference, uint32 path, uint32 mode_address,
                                        uint32 stream, uint32* result)
{
    *result = 0;
    const uint32 errno_address = cfp_toc(reference, (uint32)-0xe0);
    if (!stream)
        return cfp_write(errno_address, 23);
    Byte marker;
    uint32 signature;
    if (!path)
        return cfp_write(errno_address, 22);
    if (!toolbox_utils_read_byte(path, &marker))
        return 0;
    if (!marker) {
        if (!cfp_get(path, &signature))
            return 0;
        if (signature != 0x00187f1b)
            return cfp_write(errno_address, 22);
    }
    Byte mode[4] = {0};
    if (!stdlib_companion_mode(mode_address, mode))
        return 0;
    const bool update = mode[1] == '+' || mode[2] == '+';
    const bool binary = mode[1] == 'b' || mode[2] == 'b';
    const bool resource = mode[1] == 'p' || mode[2] == 'p' || mode[3] == 'p';
    uint16 flags;
    switch (mode[0]) {
    case 'r':
        flags = update ? 2 : 0;
        break;
    case 'w':
        flags = 0x301 + update;
        break;
    case 'a':
        flags = 0x109 + update;
        break;
    default:
        return cfp_write(errno_address, 22);
    }

    uint32 descriptor;
    flags |= (binary ? 0x800 : 0) | (resource ? 0x1000 : 0);
    if (!stdlib_companion_open_file(reference, path, flags, &descriptor))
        return 0;
    if ((int32)descriptor < 0)
        return 1;
    if (!stdlib_companion_init_stream(stream, update ? 0x80 : mode[0] == 'r' ? 1 : 2, (uint16)descriptor))
        return 0;
    *result = stream;
    return 1;
}

static int stdlib_companion_reopen_stream(const ROMlib_carbon_reference* reference, uint32 path, uint32 mode,
                                          uint32 stream, uint32* result)
{
    const uint32 errno_address = US_TO_SYN68K(reference->toc) + 0x1334;
    uint32 previous, closed;
    if (!cfp_get(errno_address, &previous))
        return 0;
    const bool closed_stream = stdlib_companion_close_stream(reference, stream, &closed);
    return cfp_write(errno_address, previous) && closed_stream &&
           stdlib_companion_open_stream(reference, path, mode, stream, result);
}

static int carbon_std_fopen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fopen", 0x12050, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    uint32 stream;
    if (!stdlib_companion_find_stream(&reference, &stream))
        return 0;
    return stdlib_companion_open_stream(&reference, path, call->words[1], stream, &call->words[0]);
}

static int carbon_std_FSp_fopen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_fopen", 0x1209c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    uint32 stream;
    if (!stdlib_companion_find_stream(&reference, &stream))
        return 0;
    return stdlib_companion_open_stream(&reference, path, call->words[1], stream, &call->words[0]);
}

static int carbon_std_freopen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("freopen", 0x12254, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    const uint32 stream = call->words[2];
    return stdlib_companion_reopen_stream(&reference, path, call->words[1], stream, &call->words[0]);
}

static int carbon_std_FSp_freopen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_freopen", 0x122ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    stdlib_spec_path storage;
    uint32 path;
    if (!stdlib_companion_spec_path(call->words[0], &storage, &path))
        return 0;
    const uint32 stream = call->words[2];
    return stdlib_companion_reopen_stream(&reference, path, call->words[1], stream, &call->words[0]);
}

static int carbon_std_fdopen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fdopen", 0x12118, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 descriptor = call->words[0], mode_address = call->words[1];
    call->words[0] = 0;
    uint32 stream;
    if (!stdlib_companion_find_stream(&reference, &stream))
        return 0;
    if (!stream)
        return 1;
    if (!stdlib_companion_init_stream(stream, 0, (uint16)descriptor))
        return 0;
    Byte mode[4] = {0};
    if (!stdlib_companion_mode(mode_address, mode))
        return 0;
    if (mode[0] != 'r' && mode[0] != 'w' && mode[0] != 'a')
        return 1;
    if (mode[0] == 'a') {
        const uint32 seek[] = {descriptor, 0, 2};
        if (!cfp_import(&reference, 0x147e4, "StdCLib", "lseek", seek, NELEM(seek), NULL))
            return 0;
    }
    const uint16 flags = mode[1] == '+' || mode[2] == '+' ? 0x80 : mode[0] == 'r' ? 1 : 2;
    if (!toolbox_utils_write_half(stream + 0x12, flags))
        return 0;
    call->words[0] = stream;
    return 1;
}

static int stdlib_companion_set_file_info(const ROMlib_carbon_reference* reference, uint32 file, uint32 creator,
                                          uint32 type, uint32* result)
{
    _Alignas(4) uint32 info[4];
    const uint32 access[] = {file, US_TO_SYN68K(info)};
    uint32 status;
    if (!cfp_private(reference, 0x1512c, access, NELEM(access), &status))
        return 0;
    if (status) {
        *result = 5;
        return cfp_write(US_TO_SYN68K(reference->toc) + 0x1334, 5);
    }
    info[0] = CL(type);
    info[1] = CL(creator);
    return cfp_private(reference, 0x15144, access, NELEM(access), result);
}

static int carbon_std_FSp_fsetfileinfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("FSp_fsetfileinfo", 0x12330, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 file = call->words[0];
    return stdlib_companion_set_file_info(&reference, file, call->words[1], call->words[2], &call->words[0]);
}

static int carbon_std_fsetfileinfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fsetfileinfo", 0x123c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0];
    _Alignas(4) Byte name[256], spec[70];
    const uint32 file = US_TO_SYN68K(spec);
    const uint32 resolve[] = {path, US_TO_SYN68K(name), 0, 0, file};
    uint32 status;
    if (!cfp_private(&reference, 0x14a54, resolve, NELEM(resolve), &status))
        return 0;
    if (status) {
        call->words[0] = 5;
        return cfp_write(US_TO_SYN68K(reference.toc) + 0x1334, 5);
    }
    return stdlib_companion_set_file_info(&reference, file, call->words[1], call->words[2], &call->words[0]);
}

static int carbon_std__coreIOExit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_coreIOExit", 0xc990, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 state = cfp_toc(&reference, (uint32)-0x50);
    uint16 size;
    if (!toolbox_utils_read_half(state + 0x1a, &size))
        return 0;
    const uint32 count = size / 20;
    for (uint32 fd = 0; fd < count; ++fd) {
        if (!cfp_import(&reference, 0x14664, "StdCLib", "close", &fd, 1, NULL))
            return 0;
    }
    const uint32 cleanup = cfp_toc(&reference, 0x1afc);
    return !cleanup || cfp_private(&reference, 0x144b4, &cleanup, 1, NULL);
}

static int stdlib_companion_buffer_sync(uint32 stream)
{
    uint32 end, cursor, count;
    if (!cfp_get(stream + 0xc, &end) || !cfp_get(stream + 4, &cursor))
        return 0;
    const int32 available = (int32)(end - cursor);
    if (available < 0)
        return cfp_write(stream + 4, end);
    if (!cfp_get(stream, &count))
        return 0;
    return available >= (int32)count || cfp_write(stream, available);
}

static int carbon_std__bufsync(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_bufsync", 0x1176c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_buffer_sync(call->words[0]);
}

static int stdlib_companion_flush_buffer(const ROMlib_carbon_reference* reference, uint32 stream, uint32* result)
{
    uint32 cursor, buffer, end, count;
    uint16 flags, capacity;
    if (!cfp_get(stream + 4, &cursor) || !cfp_get(stream + 8, &buffer) || !cfp_get(stream + 0xc, &end) ||
        !cfp_get(stream, &count) || !toolbox_utils_read_half(stream + 0x12, &flags) ||
        !toolbox_utils_read_half(stream + 0x10, &capacity))
        return 0;
    const int32 length = (int32)(cursor - buffer);
    const uint32 available = flags & 0x44 ? 0 : capacity;
    if (!cfp_write(stream + 4, buffer) || !cfp_write(stream, available))
        return 0;
    if ((int32)(end - buffer) < (int32)available && !stdlib_companion_buffer_sync(stream))
        return 0;

    *result = 0;
    if (length <= 0)
        return 1;
    uint16 descriptor;
    if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
        return 0;
    const uint32 write[] = {descriptor, buffer, (uint32)length};
    uint32 actual;
    if (!cfp_private(reference, 0x14a0c, write, NELEM(write), &actual))
        return 0;
    if (actual == (uint32)length)
        return 1;
    if (!toolbox_utils_write_half(stream + 0x12, flags | 0x20))
        return 0;
    *result = UINT32_MAX;
    if ((int32)actual <= 0)
        return cfp_write(stream + 4, cursor) && cfp_write(stream, count);
    if (actual > (uint32)length || !cfp_get(stream + 8, &buffer))
        return 0;
    const uint32 remaining = (uint32)length - actual;
    return cfp_move(buffer, buffer + actual, remaining) && cfp_write(stream, remaining) &&
           cfp_write(stream + 4, buffer + remaining);
}

static int carbon_std__xflsbuf(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_xflsbuf", 0x11798, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    return stdlib_companion_flush_buffer(&reference, stream, &call->words[0]);
}

static int stdlib_companion_stream_write_ready(const ROMlib_carbon_reference* reference, uint32 stream, uint32* status)
{
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if ((flags & 0x12) != 2) {
        if (!(flags & 0x82)) {
            *status = UINT32_MAX;
            return toolbox_utils_write_half(stream + 0x12, flags | 0x20);
        }
        if (!toolbox_utils_write_half(stream + 0x12, (flags & ~0x10) | 2))
            return 0;
    }

    uint32 cursor, base;
    if (!cfp_get(stream + 4, &cursor))
        return 0;
    if (!cursor && (!cfp_private(reference, 0x14bd4, &stream, 1, NULL) || !cfp_get(stream + 4, &cursor)))
        return 0;
    if (!cfp_get(stream + 8, &base) || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (cursor == base && !(flags & 0x44)) {
        uint16 capacity;
        if (!toolbox_utils_read_half(stream + 0x10, &capacity) || !cfp_write(stream, capacity) ||
            !stdlib_companion_buffer_sync(stream))
            return 0;
    }
    *status = 0;
    return 1;
}

static int carbon_std__wrtchk(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_wrtchk", 0x11af4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 stream = call->words[0];
    return stdlib_companion_stream_write_ready(&reference, stream, &call->words[0]);
}

static int stdlib_companion_refill(const ROMlib_carbon_reference* ref, uint32 stream, uint32* result)
{
    uint16 flags;
    if (!stream || stream > UINT32_MAX - 0x17 || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    *result = UINT32_MAX;
    if (!(flags & 0x81))
        return 1;
    if (!toolbox_utils_write_half(stream + 0x12, flags | 1))
        return 0;
    if (flags & 0x10)
        return 1;

    uint32 base;
    if (!cfp_get(stream + 8, &base))
        return 0;
    if (!base && !cfp_private(ref, 0x14bd4, &stream, 1, NULL))
        return 0;
    if (!cfp_get(stream + 8, &base) || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (flags & 0x100) {
        const uint32 streams = cfp_toc(ref, (uint32)-0x1e0), end_slot = cfp_toc(ref, (uint32)-0x70);
        uint32 limit;
        if (!streams || !end_slot || !cfp_get(end_slot, &limit))
            return 0;
        for (uint32 file = streams; file < limit; file += 0x18) {
            uint16 other_flags;
            if (file > UINT32_MAX - 0x18 || !toolbox_utils_read_half(file + 0x12, &other_flags))
                return 0;
            if ((other_flags & 0x102) == 0x102) {
                uint32 status;
                if (!cfp_private(ref, 0x1470c, &file, 1, &status))
                    return 0;
                if (status == UINT32_MAX)
                    return 1;
                if (!cfp_get(end_slot, &limit))
                    return 0;
            }
        }
    }
    uint16 size = 1, descriptor;
    if (!(flags & 4) && !toolbox_utils_read_half(stream + 0x10, &size))
        return 0;
    if (!base || !toolbox_utils_read_half(stream + 0x14, &descriptor) || !cfp_write(stream + 4, base))
        return 0;
    const uint32 read[] = {descriptor, base, size};
    uint32 actual;
    if (!cfp_private(ref, 0x148d4, read, NELEM(read), &actual))
        return 0;
    if ((int32)actual > 0) {
        Byte value;
        if (!toolbox_utils_read_byte(base, &value) || !cfp_write(stream, actual - 1) ||
            !cfp_write(stream + 4, base + 1))
            return 0;
        *result = value;
        return 1;
    }
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (!actual) {
        flags |= 0x10;
        if (flags & 0x80)
            flags &= ~1;
    }
    else
        flags |= 0x20;
    return toolbox_utils_write_half(stream + 0x12, flags) && cfp_write(stream, 0);
}

static int carbon_std__filbuf(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_filbuf", 0x11334, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_refill(&ref, call->words[0], &call->words[0]);
}

static int stdlib_companion_insert_byte(uint32 stream, uint32 cursor, Byte value)
{
    Byte* byte = cursor ? ROMlib_carbon_try_guest_memory(cursor, 1, 1) : NULL;
    if (!byte || cursor == UINT32_MAX || !cfp_write(stream + 4, cursor + 1))
        return 0;
    *byte = value;
    return 1;
}

static int stdlib_companion_overflow(const ROMlib_carbon_reference* ref, uint32 stream, Byte value, uint32* result)
{
    *result = UINT32_MAX;
    /* After one normal flush, a line-buffered or unbuffered stream can take the direct path. */
    for (unsigned pass = 0; pass < 2; ++pass) {
        uint16 flags;
        uint32 base, cursor, limit, count, status;
        if (!stream || stream > UINT32_MAX - 0x17 || !toolbox_utils_read_half(stream + 0x12, &flags) ||
            !cfp_get(stream + 4, &cursor))
            return 0;
        if ((flags & 0x52) == 0x42) {
            if (!cfp_get(stream + 0xc, &limit))
                return 0;
            if (cursor < limit) {
                if (!stdlib_companion_insert_byte(stream, cursor, value) ||
                    (value == '\r' && !stdlib_companion_flush_buffer(ref, stream, &status)))
                    return 0;
                if (value != '\r' || status != UINT32_MAX)
                    *result = value;
                return 1;
            }
        }
        if ((flags & 0x16) == 6) {
            uint16 descriptor;
            if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
                return 0;
            const uint32 write[] = {descriptor, US_TO_SYN68K(&value), 1};
            if (!cfp_private(ref, 0x14a0c, write, NELEM(write), &status))
                return 0;
            if (status == 1) {
                *result = value;
                return 1;
            }
            return toolbox_utils_read_half(stream + 0x12, &flags) &&
                   toolbox_utils_write_half(stream + 0x12, flags | 0x20);
        }
        if (!cfp_get(stream + 8, &base) || !cfp_get(stream, &count))
            return 0;
        if ((flags & 0x12) != 2 || !base || (cursor == base && !count && !(flags & 0x44))) {
            if (!stdlib_companion_stream_write_ready(ref, stream, &status))
                return 0;
            if (status)
                return 1;
        }
        if (!stdlib_companion_flush_buffer(ref, stream, &status))
            return 0;
        if (status == UINT32_MAX)
            break;
        if (!cfp_get(stream, &count) || !cfp_write(stream, count - 1))
            return 0;
        if ((int32)(count - 1) >= 0) {
            if (!cfp_get(stream + 4, &cursor) || !stdlib_companion_insert_byte(stream, cursor, value))
                return 0;
            break;
        }
    }
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (!(flags & 0x20))
        *result = value;
    return 1;
}

static int carbon_std__flsbuf(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_flsbuf", 0x11bbc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_overflow(&ref, call->words[1], call->words[0], &call->words[0]);
}

static int stdlib_companion_stream_read_byte(const ROMlib_carbon_reference* reference, uint32 stream, uint32* byte)
{
    uint32 count, cursor;
    if (!cfp_get(stream, &count))
        return 0;
    if ((int32)count <= 0)
        return stdlib_companion_refill(reference, stream, byte);

    Byte value;
    if (!cfp_get(stream + 4, &cursor) || !toolbox_utils_read_byte(cursor, &value) || !cfp_write(stream, count - 1) ||
        !cfp_write(stream + 4, cursor + 1))
        return 0;
    *byte = value;
    return 1;
}

static int stdlib_companion_read_line(const ROMlib_carbon_reference* reference, uint32 stream, uint32 output,
                                      uint32 capacity, bool keep_ending, uint32* result)
{
    uint32 bytes = 0;
    while (bytes < capacity) {
        uint32 byte;
        if (!stdlib_companion_stream_read_byte(reference, stream, &byte))
            return 0;
        if (byte == UINT32_MAX) {
            if (!bytes) {
                *result = 0;
                return 1;
            }
            break;
        }

        const bool line_end = byte == '\r' || (keep_ending && byte == '\n');
        if (line_end && !keep_ending)
            break;
        Byte* target = ROMlib_carbon_guest_memory(output + bytes, 1, 1);
        if (!target)
            return 0;
        *target = line_end ? '\r' : (Byte)byte;
        ++bytes;
        if (line_end) {
            uint32 count, cursor;
            if (!cfp_get(stream, &count) || !cfp_get(stream + 4, &cursor))
                return 0;
            if ((int32)count > 0) {
                Byte following;
                if (!toolbox_utils_read_byte(cursor, &following))
                    return 0;
                if (following == '\n' && (!cfp_write(stream + 4, cursor + 1) || !cfp_write(stream, count - 1)))
                    return 0;
            }
            break;
        }
    }
    *result = output;
    return cfp_clear(output + bytes, 1);
}

static int carbon_std_fgets(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fgets", 0x5c48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], stream = call->words[2];
    const int32 limit = (int32)call->words[1];
    return stdlib_companion_read_line(&reference, stream, output, limit > 1 ? limit - 1 : 0, true, &call->words[0]);
}

static int carbon_std_gets(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("gets", 0x60bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], stream = cfp_toc(&reference, (uint32)-0x1e0);
    return stdlib_companion_read_line(&reference, stream, output, UINT32_MAX - output, false, &call->words[0]);
}

static int stdlib_companion_write_text(const ROMlib_carbon_reference* reference, uint32 stream, uint32 input, bool line,
                                       uint32* result)
{
    const Byte* bytes;
    uint32 length, status;
    if (!stdlib_companion_bytes(input, UINT32_MAX, &bytes, &length) ||
        !stdlib_companion_stream_write_ready(reference, stream, &status))
        return 0;
    if (status) {
        *result = line ? 0 : UINT32_MAX;
        return 1;
    }

    for (uint32 i = 0; i < length + line; ++i) {
        uint32 byte = i < length ? bytes[i] : '\r';
        if (!stdlib_companion_stream_byte(reference, stream, true, &byte))
            return 0;
        if (byte == UINT32_MAX) {
            *result = UINT32_MAX;
            return 1;
        }
    }
    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if ((flags & 0x44) && !stdlib_companion_flush_buffer(reference, stream, &status))
        return 0;
    *result = status ? status : length + line;
    return 1;
}

static int carbon_std_fputs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fputs", 0x5edc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0];
    return stdlib_companion_write_text(&reference, call->words[1], text, false, &call->words[0]);
}

static int carbon_std_puts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("puts", 0x61dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0], stdout_stream = US_TO_SYN68K(reference.toc) + 0x13e0;
    return stdlib_companion_write_text(&reference, stdout_stream, text, true, &call->words[0]);
}

static int stdlib_companion_transfer_stream(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                            bool write)
{
    const uint32 start = call->words[0], item_size = call->words[1], items = call->words[2], stream = call->words[3];
    call->words[0] = 0;
    if (!item_size || !items)
        return 1;
    const uint32 length = item_size * items;
    if (length > UINT32_MAX - start)
        return 0;

    uint16 flags;
    if (!toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    if (write) {
        uint32 status;
        if (!stdlib_companion_stream_write_ready(reference, stream, &status))
            return 0;
        if (status)
            return 1;
        if (!toolbox_utils_read_half(stream + 0x12, &flags))
            return 0;
    }

    uint32 transferred = 0;
    if (flags & 4) {
        uint16 descriptor;
        if (!toolbox_utils_read_half(stream + 0x14, &descriptor))
            return 0;
        uint32 actual;
        do {
            const uint32 transfer[] = {descriptor, start + transferred, length - transferred};
            if (!cfp_private(reference, write ? 0x14a0c : 0x148d4, transfer, NELEM(transfer), &actual))
                return 0;
            if ((int32)actual <= 0) {
                if (!actual && !write && !toolbox_utils_write_half(stream + 0x12, flags | 0x10))
                    return 0;
                break;
            }
            if (actual > length - transferred)
                return 0;
            transferred += actual;
        } while (!write && transferred < length);
        if (write && transferred != length) {
            const uint32 toc = US_TO_SYN68K(reference->toc);
            uint32 error;
            uint16 os_error;
            if (!cfp_get(toc + 0x1334, &error) || !toolbox_utils_read_half(toc + 0x1338, &os_error) ||
                ((error || os_error) && !toolbox_utils_write_half(stream + 0x12, flags | 0x20)))
                return 0;
        }
    }
    else {
        Byte* bytes = ROMlib_carbon_guest_memory(start, length, !write);
        if (!bytes && length)
            return 0;
        for (; transferred < length; ++transferred) {
            uint32 value = write ? bytes[transferred] : 0;
            const bool moved = write ? stdlib_companion_stream_byte(reference, stream, true, &value)
                                     : stdlib_companion_stream_read_byte(reference, stream, &value);
            if (!moved)
                return 0;
            if (value == UINT32_MAX)
                break;
            if (!write)
                bytes[transferred] = (Byte)value;
        }
    }
    call->words[0] = transferred == length ? items : transferred / item_size;
    return 1;
}

static int carbon_std_fread(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fread", 0x6420, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_transfer_stream(&reference, call, false);
}

static int carbon_std_fwrite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("fwrite", 0x66b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_transfer_stream(&reference, call, true);
}

static int stdlib_companion_render_stream(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                          uint32 stream, unsigned format_word, bool uses_va_list, bool return_formatted)
{
    if (!stream || stream > UINT32_MAX - 0x14)
        return -1;
    char* text;
    size_t length;
    if (!ROMlib_carbon_format_stdclib_stream(call, format_word, uses_va_list, &text, &length))
        return -1;
    Ptr bytes = length ? NewPtr(length) : NULL;
    if (length && !bytes) {
        free(text);
        return -1;
    }
    if (bytes)
        memcpy(bytes, text, length);
    free(text);
    ROMlib_carbon_ppc_frame write = {.words = {US_TO_SYN68K_CHECK0(bytes), 1, length, stream}};
    const bool handled = stdlib_companion_transfer_stream(reference, &write, true);
    if (bytes)
        DisposPtr(bytes);
    uint16 flags;
    if (!handled || !toolbox_utils_read_half(stream + 0x12, &flags))
        return 0;
    call->words[0] = (flags & 0x20) || (!return_formatted && write.words[0] != length) ? UINT32_MAX : length;
    return 1;
}

static int stdlib_companion_format_stream(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                          bool standard_output, bool uses_va_list)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 stream = call->words[0];
    if (standard_output) {
        uint32 streams;
        if (!cfp_get(US_TO_SYN68K(reference.toc) - 0x1e0, &streams) || streams > UINT32_MAX - 0x18)
            return 0;
        stream = streams + 0x18;
    }
    const int rendered =
        stdlib_companion_render_stream(&reference, call, stream, standard_output ? 0 : 1, uses_va_list, false);
    return rendered < 0 ? ROMlib_carbon_invoke_frame(reference.function, call) : rendered;
}

static int carbon_std_doprnt(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_doprnt", 0x7520, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 stream = call->words[2];
    uint16 descriptor;
    if (!stream || stream > UINT32_MAX - 0x14 || !toolbox_utils_read_half(stream + 0x14, &descriptor) ||
        descriptor == 0x28)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const int rendered = stdlib_companion_render_stream(&reference, call, stream, 0, true, true);
    return rendered < 0 ? ROMlib_carbon_invoke_frame(reference.function, call) : rendered;
}

static int carbon_std_fprintf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_stream(call, "fprintf", 0x7334, false, false);
}

static int carbon_std_vfprintf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_stream(call, "vfprintf", 0x73a8, false, true);
}

static int carbon_std_vprintf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_stream(call, "vprintf", 0x72e4, true, true);
}

static int stdlib_companion_format_buffer(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                          bool uses_va_list)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 1, 1))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    char* formatted;
    size_t length;
    if (!ROMlib_carbon_format_stdclib_stream(call, 1, uses_va_list, &formatted, &length))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    char* target = length <= INT_MAX && length < UINT32_MAX - output
                       ? ROMlib_carbon_try_guest_memory(output, length + 1, 1)
                       : NULL;
    if (!target) {
        free(formatted);
        return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    memcpy(target, formatted, length);
    target[length] = 0;
    free(formatted);
    call->words[0] = length;
    return 1;
}

static int carbon_std_sprintf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_buffer(call, "sprintf", 0x7400, false);
}

static int carbon_std_vsprintf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_buffer(call, "vsprintf", 0x7484, true);
}

static int carbon_std_printf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_companion_format_stream(call, "printf", 0x726c, true, false);
}

static int carbon_std_perror(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("perror", 0x1914, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 prefix = call->words[0], toc = US_TO_SYN68K(reference.toc), stderr_stream = toc + 0x13f8;
    uint32 number, message;
    if (!cfp_get(toc + 0x1334, &number) ||
        !cfp_import(&reference, 0x14964, "StdCLib", "strerror", &number, 1, &message))
        return 0;
    Byte initial = 0;
    if (prefix && !toolbox_utils_read_byte(prefix, &initial))
        return 0;
    if (initial) {
        const uint32 args[] = {stderr_stream, toc + 0x1148, prefix};
        if (!cfp_private(&reference, 0x14724, args, NELEM(args), NULL))
            return 0;
    }
    const uint32 args[] = {stderr_stream, toc + 0x114d, message};
    return cfp_private(&reference, 0x14724, args, NELEM(args), NULL);
}

static int stdlib_companion_file_record(uint32 port, uint32* handle, uint32* record)
{
    return cfp_get(port + 8, handle) && cfp_get(*handle, record);
}

static int stdlib_companion_file_error(uint32 port, uint32 error, uint32 number, uint32* result)
{
    *result = number;
    return toolbox_utils_write_half(port + 2, (uint16)error);
}

static int carbon_std__fsClose(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_fsClose", 0xfe2c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 handle, record;
    uint16 owners, refnum;
    call->words[0] = 0;
    if (!stdlib_companion_file_record(port, &handle, &record) || !toolbox_utils_read_half(record, &owners) ||
        !toolbox_utils_write_half(record, --owners))
        return 0;
    if ((int16)owners > 0)
        return 1;

    uint32 status;
    if (!toolbox_utils_read_half(record + 2, &refnum))
        return 0;
    const uint32 close = (uint32)(int32)(int16)refnum;
    if (!cfp_private(&reference, 0x14fc4, &close, 1, &status))
        return 0;
    bool closed = true;
    if (status)
        closed = stdlib_companion_file_error(port, status, 9, &call->words[0]);
    else {
        uint16 flags;
        closed = toolbox_utils_read_half(port, &flags);
        if (closed && (flags & 0x2000)) {
            uint16 volume;
            uint32 directory, name;
            closed = cfp_get(handle, &record) && toolbox_utils_read_half(record + 4, &volume) &&
                     cfp_get(record + 6, &directory) && cfp_get(record + 0xa, &name);
            if (closed) {
                const uint32 remove[] = {(uint32)(int32)(int16)volume, directory, name};
                closed = cfp_private(&reference, 0x14fdc, remove, NELEM(remove), NULL) &&
                         cfp_private(&reference, 0x14e44, &name, 1, NULL);
            }
        }
    }
    return cfp_private(&reference, 0x14f4c, &handle, 1, NULL) && closed;
}

static int stdlib_companion_file_action(const ROMlib_carbon_reference* reference, uint32 port, bool write,
                                        uint32* result)
{
    uint32 handle, record, count, data;
    uint16 refnum;
    if (!stdlib_companion_file_record(port, &handle, &record) || !toolbox_utils_read_half(record + 2, &refnum) ||
        !cfp_get(port + 0xc, &count) || !cfp_get(port + 0x10, &data))
        return 0;

    const uint32 fd = (uint32)(int32)(int16)refnum;
    uint32 status;
    if (write) {
        uint16 flags;
        if (!toolbox_utils_read_half(port, &flags))
            return 0;
        if (flags & 8) {
            const uint32 seek[] = {fd, 2, 0};
            if (!cfp_private(reference, 0x14ff4, seek, NELEM(seek), &status))
                return 0;
            if (status)
                return stdlib_companion_file_error(port, status, 29, result);
        }
    }

    _Alignas(4) uint32 transferred = CL(count);
    const uint32 action[] = {fd, US_TO_SYN68K(&transferred), data};
    if (!cfp_private(reference, write ? 0x15054 : 0x1503c, action, NELEM(action), &status))
        return 0;
    if (status && (write || (int16)status != -39))
        return stdlib_companion_file_error(port, status, 5, result);
    *result = 0;
    return cfp_write(port + 0xc, count - CL(transferred)) && cfp_write(port + 0x10, data + CL(transferred));
}

static int carbon_std__fsRead(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_fsRead", 0xff14, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    return stdlib_companion_file_action(&reference, port, false, &call->words[0]);
}

static int carbon_std__fsWrite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_fsWrite", 0xffb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    return stdlib_companion_file_action(&reference, port, true, &call->words[0]);
}

static int stdlib_companion_seek_device(const ROMlib_carbon_reference* reference, uint32 port, uint32 fd,
                                        uint32 parameter, uint32* result)
{
    uint32 origin, offset;
    if (!cfp_get(parameter, &origin) || !cfp_get(parameter + 4, &offset))
        return 0;
    if (origin > 2)
        return stdlib_companion_file_error(port, 0, 22, result);

    *result = 0;
    const uint32 modes[] = {1, 3, 2};
    uint32 status = 0;
    if (origin != 1 || offset) {
        const uint32 seek[] = {fd, modes[origin], offset};
        if (!cfp_private(reference, 0x14ff4, seek, NELEM(seek), &status))
            return 0;
        if (status)
            return stdlib_companion_file_error(port, status, 29, result);
    }
    if (!origin)
        return 1;
    const uint32 position[] = {fd, parameter + 4};
    if (!cfp_write(parameter, 0) || !cfp_private(reference, 0x1500c, position, NELEM(position), &status))
        return 0;
    return !status || stdlib_companion_file_error(port, status, 22, result);
}

static int carbon_std__fsIoctl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_fsIoctl", 0x10088, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0], command = call->words[1], parameter = call->words[2];
    if (command != 0x6600 && command != 0x6601 && command != 0x6605 && command != 0x6606)
        return stdlib_companion_file_error(port, 0, 22, &call->words[0]);

    uint32 handle, record;
    if (!stdlib_companion_file_record(port, &handle, &record))
        return 0;
    call->words[0] = 0;
    if (command == 0x6601) {
        uint16 owners;
        return toolbox_utils_read_half(record, &owners) && toolbox_utils_write_half(record, owners + 1);
    }

    uint16 refnum;
    if (!toolbox_utils_read_half(record + 2, &refnum))
        return 0;
    const uint32 fd = (uint32)(int32)(int16)refnum;
    if (command == 0x6600)
        return stdlib_companion_seek_device(&reference, port, fd, parameter, &call->words[0]);
    if (command == 0x6605)
        return toolbox_utils_write_half(parameter, refnum);

    const uint32 resize[] = {fd, parameter};
    uint32 status;
    if (!cfp_private(&reference, 0x15024, resize, NELEM(resize), &status))
        return 0;
    return !status || stdlib_companion_file_error(port, status, 22, &call->words[0]);
}

static int carbon_std__syWrite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_syWrite", 0x10dc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 count, pointer;
    if (!cfp_get(port + 0xc, &count) || !cfp_get(port + 0x10, &pointer))
        return 0;
    call->words[0] = 0;
    return cfp_write(port + 0xc, 0) && cfp_write(port + 0x10, pointer + count);
}

static int carbon_std__syIoctl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_syIoctl", 0x10de0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 command = call->words[1], output = call->words[2];
    if (command == 0x6600) {
        call->words[0] = 0;
        return cfp_clear(output, 8);
    }
    call->words[0] = command == 0x6601 ? 0 : 22;
    return 1;
}

static int carbon_std__syFAccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_syFAccess", 0x10b94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[0], command = call->words[1], port = call->words[2];
    const uint32 strings = US_TO_SYN68K(reference.toc) + 0x1398;
    static const uint32 offsets[] = {0, 9, 19, 30};
    unsigned index = 0;
    for (; index < NELEM(offsets); ++index) {
        const uint32 compare[] = {path, strings + offsets[index]};
        uint32 same;
        if (!cfp_private(&reference, 0x14c1c, compare, NELEM(compare), &same))
            return 0;
        if (same)
            break;
    }
    if (index < 1 || index == NELEM(offsets)) {
        call->words[0] = index ? UINT32_MAX : 0;
        return 1;
    }

    uint16 flags;
    if (command != 0x6400) {
        call->words[0] = 0x40000016;
        return 1;
    }
    if (!toolbox_utils_read_half(port, &flags))
        return 0;
    if ((flags & 0x500) == 0x500) {
        call->words[0] = 0x40000011;
        return 1;
    }

    uint32 source;
    _Alignas(4) uint32 descriptor = CL(index - 1);
    if (!stdlib_companion_get_io_port(&reference, US_TO_SYN68K(&descriptor), &source))
        return 0;
    if (!source) {
        call->words[0] = 0x40000009;
        return 1;
    }
    uint16 permissions;
    if (!toolbox_utils_read_half(source, &permissions))
        return 0;
    if ((flags & permissions & 3) != (flags & 3)) {
        call->words[0] = 0x4000000d;
        return 1;
    }
    call->words[0] = 0;
    return stdlib_companion_fd_callback(&reference, source, 0x14, 0xff1, 0x6601, 0, NULL) &&
           cfp_move(port + 4, source + 4, 8);
}

static int carbon_std__getDevHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_getDevHandler", 0xd56c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) uint32 callbacks[6] = {0};
    uint32 lookup[7] = {call->words[0]};
    for (unsigned i = 0; i < NELEM(callbacks); ++i)
        lookup[i + 1] = US_TO_SYN68K(callbacks + i);
    uint32 status;
    if (!cfp_private(&reference, 0x14afc, lookup, NELEM(lookup), &status))
        return 0;
    for (unsigned i = 0; i < NELEM(callbacks); ++i) {
        const uint32 output = call->words[i + 1];
        if (!output)
            continue;
        uint32 callback = CL(callbacks[i]);
        if ((i && !cfp_private(&reference, 0x14b14, &callback, 1, &callback)) || !cfp_write(output, callback))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

static int carbon_std__addDevHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_addDevHandler", 0xd8e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 valid;
    if (!cfp_private(&reference, 0x14b44, call->words, 2, &valid))
        return 0;
    if (!valid) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    uint32 add[7] = {call->words[0], call->words[1]};
    static const uint32 signatures[] = {0xff1, 0xf1, 0xf1, 0xf1, 0xff1};
    for (unsigned i = 0; i < NELEM(signatures); ++i) {
        if (!call->words[i + 2])
            continue;
        const uint32 create[] = {call->words[i + 2], signatures[i], 1};
        if (!cfp_private(&reference, 0x14f1c, create, NELEM(create), &add[i + 2]))
            return 0;
    }
    return cfp_private(&reference, 0x14b5c, add, NELEM(add), &call->words[0]);
}

static int stdlib_companion_unpack_time(const ROMlib_carbon_reference* reference, uint32 seconds, uint32 output,
                                        bool normalize)
{
    _Alignas(4) uint16 date[7];
    _Alignas(4) uint32 location[3] = {0};
    const uint32 unpack[] = {seconds, US_TO_SYN68K(date)}, get_location = US_TO_SYN68K(location);
    if (!cfp_private(reference, 0x150e4, unpack, NELEM(unpack), NULL) ||
        !cfp_private(reference, 0x150cc, &get_location, 1, NULL))
        return 0;

    const int16 year = (int16)CW(date[0]), month = (int16)CW(date[1]), day = (int16)CW(date[2]);
    if (month < 1 || month > 12)
        return 0;
    uint32 month_days;
    if (!cfp_get(US_TO_SYN68K(reference->toc) + 0xd38 + (month - 1) * 4, &month_days))
        return 0;
    const bool leap = year % 4 == 0 && (normalize || year % 100 != 0 || year % 400 == 0);
    const uint32 fields[] = {CL((int32)(int16)CW(date[5])),
                             CL((int32)(int16)CW(date[4])),
                             CL((int32)(int16)CW(date[3])),
                             CL((int32)day),
                             CL((int32)month - 1),
                             CL((int32)year - 1900),
                             CL((int32)(int16)CW(date[6]) - 1),
                             CL(month_days + day - 1 + (leap && month > 2)),
                             CL((CL(location[2]) >> 24) != 0)};
    void* destination = ROMlib_carbon_guest_memory(output, sizeof fields, 1);
    if (!destination)
        return 0;
    memcpy(destination, fields, sizeof fields);
    return 1;
}

static int carbon_std_localtime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("localtime", 0x9bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 seconds;
    if (!cfp_get(call->words[0], &seconds))
        return 0;
    const uint32 output = cfp_toc(&reference, (uint32)-0x1a8);
    call->words[0] = output;
    return stdlib_companion_unpack_time(&reference, seconds, output, false);
}

static int carbon_std_mktime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("mktime", 0x15c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0];
    uint32 fields[6];
    const void* record = ROMlib_carbon_guest_memory(input, sizeof fields, 0);
    if (!record)
        return 0;
    memcpy(fields, record, sizeof fields);
    int32 year = (int16)(CL(fields[5]) + 1900);
    int32 month = (int16)(CL(fields[4]) + 1);
    if (month <= 0 || month > 12) {
        const int32 adjustment = month / 12 - (month <= 0);
        year = (int16)(year + adjustment);
        month = (int16)(CL(fields[4]) - adjustment * 12 + 1);
    }
    if (year < 1904 || year >= 2041) {
        call->words[0] = UINT32_MAX;
        return 1;
    }

    _Alignas(4) uint16 date[7] = {CW((uint16)year),
                                  CW((uint16)month),
                                  CW((uint16)CL(fields[3])),
                                  CW((uint16)CL(fields[2])),
                                  CW((uint16)CL(fields[1])),
                                  CW((uint16)CL(fields[0])),
                                  0};
    _Alignas(4) uint32 output = 0;
    const uint32 convert[] = {US_TO_SYN68K(date), US_TO_SYN68K(&output)};
    if (!cfp_private(&reference, 0x150fc, convert, NELEM(convert), NULL))
        return 0;
    const uint32 seconds = CL(output);
    call->words[0] = seconds;
    return stdlib_companion_unpack_time(&reference, seconds, input, true);
}

static int carbon_std_clock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("clock", 0x69c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return cfp_private(&reference, 0x1509c, NULL, 0, &call->words[0]);
}

static int stdlib_companion_locale_name(const ROMlib_carbon_reference* reference, uint32* result)
{
    const uint32 settings = cfp_toc(reference, (uint32)-0x1c0);
    const uint32 buffer = US_TO_SYN68K(reference->toc) + 0x1c38;
    const Byte* source = ROMlib_carbon_guest_memory(settings, 5, 0);
    Byte* output = ROMlib_carbon_guest_memory(buffer, 11, 1);
    if (!source || !output)
        return 0;
    for (unsigned i = 0; i < 5; ++i) {
        output[2 * i] = '#';
        output[2 * i + 1] = source[i];
    }
    output[10] = 0;
    *result = buffer;
    return 1;
}

static int carbon_std_MakeTheLocaleString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("MakeTheLocaleString", 0x1c30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_locale_name(&reference, &call->words[0]);
}

static int carbon_std_ParseTheLocaleString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ParseTheLocaleString", 0x1c88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0], category = call->words[1];
    const Byte* source;
    uint32 length;
    if (!stdlib_companion_bytes(text, 11, &source, &length))
        return 0;
    Byte selected = source[0];
    if (length == 10 && source[0] == '#' && source[2] == '#' && source[4] == '#' && source[6] == '#' &&
        source[8] == '#') {
        const uint32 slot = US_TO_SYN68K(reference.toc) + 0x1c44;
        static const unsigned offsets[] = {3, 1, 9, 7, 5};
        if (category >= 2 && category <= 6) {
            selected = source[offsets[category - 2]];
            Byte* output = ROMlib_carbon_guest_memory(slot, 1, 1);
            if (!output)
                return 0;
            *output = selected;
        }
        else if (!toolbox_utils_read_byte(slot, &selected))
            return 0;
    }
    call->words[0] = (uint32)(int32)(int8)selected;
    return 1;
}

static int carbon_std_ConvertTheString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("ConvertTheString", 0x1dc8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte initial;
    if (!toolbox_utils_read_byte(call->words[0], &initial))
        return 0;
    call->words[0] = initial == 'C' ? '1' : initial ? '#' : '2';
    return 1;
}

static int carbon_std_setlocale(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("setlocale", 0x26a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 category = call->words[0], name = call->words[1];
    call->words[0] = 0;
    if (!name)
        return stdlib_companion_locale_name(&reference, &call->words[0]);
    if (category < 1 || category > 6)
        return 1;

    static const uint32 workers[] = {0, 0x268c, 0x2678, 0x1ed0, 0x20e4, 0x2260};
    if (category == 1) {
        static const unsigned order[] = {3, 4, 5, 1, 2};
        for (unsigned i = 0; i < NELEM(order); ++i) {
            uint32 status;
            if (!cfp_private(&reference, workers[order[i]], &name, 1, &status))
                return 0;
            if (status)
                return 1;
        }
    }
    else {
        uint32 status;
        if (!cfp_private(&reference, workers[category - 1], &name, 1, &status))
            return 0;
        if (status)
            return 1;
    }
    return stdlib_companion_locale_name(&reference, &call->words[0]);
}

static int carbon_std__memcpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_memcpy", 0x12f6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return cfp_move(call->words[0], call->words[1], call->words[2]);
}

static int carbon_std__rmemcpy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_rmemcpy", 0x12fb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return cfp_move(call->words[0], call->words[1], call->words[2]);
}

static int carbon_std__memchr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_memchr", 0x12f90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], count = call->words[2];
    call->words[0] = 0;
    if (!count)
        return 1;
    const Byte* data = ROMlib_carbon_guest_memory(source, count, 0);
    if (!data)
        return 0;
    const Byte* found = memchr(data, (Byte)call->words[1], count);
    if (found)
        call->words[0] = source + (uint32)(found - data);
    return 1;
}

static int stdlib_companion_make_temp_name(const ROMlib_carbon_reference* reference, uint32 pattern)
{
    const Byte* name;
    uint32 length;
    if (!stdlib_companion_bytes(pattern, UINT32_MAX, &name, &length))
        return 0;
    uint32 first = length;
    while (first && name[first - 1] == 'X')
        --first;
    const uint32 suffix = pattern + first;
    if (!cfp_private(reference, 0x14784, &suffix, 1, NULL))
        return 0;
    Byte* marker = ROMlib_carbon_guest_memory(suffix, 1, 1);
    if (!marker)
        return 0;
    const uint32 access[] = {pattern, 0};
    for (Byte candidate = *marker ? 'a' : 0; candidate <= 'z'; ++candidate) {
        *marker = candidate;
        uint32 present;
        if (!cfp_import(reference, 0x1461c, "StdCLib", "access", access, NELEM(access), &present))
            return 0;
        if (present)
            return 1;
        if (!candidate)
            break;
    }
    return cfp_clear(pattern, 1);
}

static int carbon_std_mktemp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("mktemp", 0x6c84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_make_temp_name(&reference, call->words[0]);
}

static int carbon_std_tmpnam(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("tmpnam", 0x709c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 output = call->words[0] ? call->words[0] : toc + 0x1c88;
    const uint32 counter_address = cfp_toc(&reference, (uint32)-0x108);
    uint32 prefix;
    if (!cfp_get(cfp_toc(&reference, (uint32)-0x104), &prefix))
        return 0;
    Byte* counter = ROMlib_carbon_guest_memory(counter_address, 4, 1);
    if (!counter)
        return 0;

    for (unsigned attempt = 0; attempt <= 676; ++attempt) {
        const Byte* base;
        uint32 base_length;
        if (!stdlib_companion_bytes(prefix, UINT32_MAX, &base, &base_length))
            return 0;
        Byte* name = ROMlib_carbon_guest_memory(output, base_length + 10, 1);
        if (!name)
            return 0;
        memcpy(name, base, base_length);
        memcpy(name + base_length, counter, 3);
        memcpy(name + base_length + 3, "XXXXXX", 7);

        unsigned digit = 0;
        while (digit < 3 && counter[digit] == 'z')
            counter[digit++] = 'a';
        if (digit < 3)
            ++counter[digit];
        else
            memcpy(counter, "aaa", 4);
        if (!stdlib_companion_make_temp_name(&reference, output))
            return 0;
        if (name[0])
            break;
    }
    call->words[0] = output;
    return 1;
}

static int carbon_std_tmpfile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("tmpfile", 0x71ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) char pattern[] = "tmpfileXXXXXX";
    const uint32 path = US_TO_SYN68K(pattern);
    call->words[0] = 0;
    if (!stdlib_companion_make_temp_name(&reference, path))
        return 0;
    if (!pattern[0])
        return 1;

    uint32 descriptor;
    if (!stdlib_companion_open_file(&reference, path, 0x2b02, &descriptor))
        return 0;
    if ((int32)descriptor < 0)
        return 1;
    const uint32 args[] = {descriptor, US_TO_SYN68K(reference.toc) + 0x12ae};
    uint32 stream;
    if (!cfp_import(&reference, 0x146f4, "StdCLib", "fdopen", args, NELEM(args), &stream))
        return 0;
    call->words[0] = stream;
    return stream || cfp_import(&reference, 0x14664, "StdCLib", "close", &descriptor, 1, NULL);
}

static int stdlib_companion_signal_state(const ROMlib_carbon_reference* reference, uint32* state)
{
    const uint32 owner = cfp_toc(reference, (uint32)-0x50);
    if (!cfp_get(owner + 0x12, state))
        return 0;
    return *state || (cfp_private(reference, 0x14b74, NULL, 0, NULL) && cfp_get(owner + 0x12, state) && *state);
}

static uint32 stdlib_companion_signal_index(uint32 signal)
{
    if (signal & 1)
        return 0;
    for (uint32 bit = 1; bit < 16; ++bit) {
        if (signal & (1u << bit))
            return bit + 1;
    }
    return UINT32_MAX;
}

static int carbon_std_raise(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("raise", 0xdb78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 signal = call->words[0];
    uint32 state;
    if (!stdlib_companion_signal_state(&reference, &state))
        return 0;
    const uint32 toc = US_TO_SYN68K(reference.toc), index = stdlib_companion_signal_index(signal);
    call->words[0] = UINT32_MAX;
    if (index == UINT32_MAX)
        return 1;

    const uint32 slot = toc + 0x1d60 + index * 4;
    uint32 handler;
    if (!cfp_get(slot, &handler))
        return 0;
    if (!handler) {
        call->words[0] = 0;
        return 1;
    }
    uint16 mask;
    if (!toolbox_utils_read_half(state + 2, &mask))
        return 0;
    if (!(mask & signal)) {
        uint16 pending;
        return toolbox_utils_read_half(state, &pending) && toolbox_utils_write_half(state, pending | signal);
    }

    const uint32 default_handler = cfp_toc(&reference, (uint32)-0x90);
    if (!cfp_write(slot, default_handler))
        return 0;
    const uint32 invoke[] = {handler, 0xc1, signal};
    const bool called = cfp_private(&reference, 0x14dcc, invoke, NELEM(invoke), NULL);
    if (handler != cfp_toc(&reference, (uint32)-0x90) && !cfp_private(&reference, 0x14de4, &handler, 1, NULL))
        return 0;
    call->words[0] = 0;
    return called;
}

static int carbon_std_signal(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("signal", 0xdcb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 signal = call->words[0], replacement = call->words[1];
    uint32 state;
    if (!stdlib_companion_signal_state(&reference, &state))
        return 0;
    const uint32 toc = US_TO_SYN68K(reference.toc), index = stdlib_companion_signal_index(signal);
    if (index == UINT32_MAX) {
        call->words[0] = UINT32_MAX;
        return cfp_write(toc + 0x1334, 22);
    }

    const uint32 slot = toc + 0x1d60 + index * 4, ignored = cfp_toc(&reference, 0x1d54);
    uint16 mask;
    uint32 handler;
    if (!toolbox_utils_read_half(state + 2, &mask) || !cfp_get(slot, &handler))
        return 0;
    uint32 previous = 3;
    if (mask & signal) {
        if (handler == ignored)
            previous = 1;
        else if (!cfp_get(handler + 0x14, &previous))
            return 0;
    }

    if (replacement == 3) {
        if (!toolbox_utils_write_half(state + 2, mask & ~signal))
            return 0;
    }
    else if (replacement == 5) {
        if (!toolbox_utils_write_half(state + 2, mask | signal))
            return 0;
        uint16 pending;
        if (!toolbox_utils_read_half(state, &pending))
            return 0;
        if (pending && (!toolbox_utils_write_half(state, pending & ~signal) ||
                        !cfp_import(&reference, 0x148bc, "StdCLib", "raise", &signal, 1, NULL)))
            return 0;
    }
    else {
        uint32 routine = ignored;
        if (replacement != 1) {
            const uint32 args[] = {replacement, 0xc1, 1};
            if (!cfp_private(&reference, 0x14f1c, args, NELEM(args), &routine))
                return 0;
            if (!routine) {
                call->words[0] = UINT32_MAX;
                return cfp_write(toc + 0x1334, 12);
            }
        }
        if (!cfp_write(slot, routine))
            return 0;
        if (handler != ignored && !cfp_private(&reference, 0x14de4, &handler, 1, NULL))
            return 0;
    }
    call->words[0] = previous;
    return 1;
}

static int carbon_std__exit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_exit", 0x10e38, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 status = call->words[0];
    const uint32 owner = cfp_toc(&reference, (uint32)-0x50);
    uint32 cleanup;
    if (!cfp_get(owner + 0x16, &cleanup))
        return 0;
    if (cleanup) {
        for (uint32 slot = cleanup + 0x14; slot < cleanup + 0xb4; slot += 4) {
            uint32 procedure;
            if (!cfp_get(slot, &procedure) || !cfp_private(&reference, 0x14de4, &procedure, 1, NULL) ||
                !cfp_write(slot, 0) || !cfp_get(owner + 0x16, &cleanup))
                return 0;
        }
    }
    return cfp_private(&reference, 0x14394, &status, 1, NULL);
}

static int stdlib_companion_lock_console(const ROMlib_carbon_reference* reference, uint32 port, uint32* handle,
                                         uint32* record, Byte* console)
{
    return cfp_get(port + 8, handle) && cfp_private(reference, 0x14f34, handle, 1, NULL) &&
           stdlib_companion_file_record(port, handle, record) && toolbox_utils_read_byte(*record + 0xc, console);
}

static int carbon_std__coClose(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_coClose", 0x106d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 handle, record;
    Byte console;
    if (!stdlib_companion_lock_console(&reference, port, &handle, &record, &console))
        return 0;
    call->words[0] = 0;
    if (console)
        return toolbox_utils_write_half(port, 0) && cfp_private(&reference, 0x14f4c, &handle, 1, NULL);

    for (unsigned i = 0; i < 2; ++i) {
        uint32 fd, status;
        if (!cfp_get(handle, &record) || !cfp_get(record + 4 * i, &fd))
            return 0;
        if (fd != (uint32)-0x7ff8) {
            if (!cfp_import(&reference, 0x14664, "StdCLib", "close", &fd, 1, &status))
                return 0;
            if (!call->words[0])
                call->words[0] = status;
        }
    }
    return 1;
}

static int carbon_std__coRead(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_coRead", 0x10798, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 handle, record;
    Byte console;
    if (!stdlib_companion_lock_console(&reference, port, &handle, &record, &console))
        return 0;
    if (console) {
        if (!cfp_private(&reference, 0x14b8c, &port, 1, &call->words[0]))
            return 0;
        return call->words[0] || stdlib_companion_fd_callback(&reference, port, 0xc, 0xf1, 0, 0, &call->words[0]);
    }
    uint32 fd, source;
    if (!cfp_get(record, &fd))
        return 0;
    call->words[0] = 9;
    if (fd == (uint32)-0x7ff8)
        return 1;
    if (!stdlib_companion_get_io_port(&reference, record, &source))
        return 0;
    if (!source)
        return 1;
    return cfp_move(source + 0xc, port + 0xc, 8) &&
           stdlib_companion_fd_callback(&reference, source, 0xc, 0xf1, 0, 0, &call->words[0]);
}


static int carbon_std__coFAccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_coFAccess", 0x10608, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(ref.toc), command = call->words[1], output = call->words[2];
    const uint32 match[] = {call->words[0], toc + 0x1388};
    uint32 compatible;
    if (!cfp_private(&ref, 0x14c1c, match, NELEM(match), &compatible))
        return 0;
    if (!compatible) {
        call->words[0] = UINT32_MAX;
        return 1;
    }
    if (command != 0x6400) {
        call->words[0] = 0x40000016;
        return 1;
    }
    uint16 mode;
    return toolbox_utils_read_half(toc + 0x135c, &mode) &&
           cfp_private(&ref, mode > 2 ? 0x14bbc : 0x14ba4, &output, 1, &call->words[0]);
}

static int carbon_std__coWrite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_coWrite", 0x10884, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 handle, record;
    Byte console;
    if (!stdlib_companion_lock_console(&ref, port, &handle, &record, &console))
        return 0;
    if (console) {
        if (!cfp_private(&ref, 0x14b8c, &port, 1, &call->words[0]))
            return 0;
        return call->words[0] || stdlib_companion_fd_callback(&ref, port, 0x10, 0xf1, 0, 0, &call->words[0]);
    }
    uint32 fd, target;
    if (!cfp_get(record + 4, &fd))
        return 0;
    call->words[0] = 9;
    if (fd == (uint32)-0x7ff8)
        return 1;
    uint32 buffer, count;
    if (!stdlib_companion_get_io_port(&ref, record + 4, &target) || !cfp_get(port + 0xc, &buffer) ||
        !cfp_get(port + 0x10, &count))
        return 0;
    if (!target)
        return cfp_write(port + 0xc, 0) && cfp_write(port + 0x10, buffer + count);
    return cfp_move(target + 0xc, port + 0xc, 8) &&
           stdlib_companion_fd_callback(&ref, target, 0x10, 0xf1, 0, 0, &call->words[0]) &&
           cfp_move(port + 0xc, target + 0xc, 8);
}

static int carbon_std__coIoctl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_coIoctl", 0x109bc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0], command = call->words[1], argument = call->words[2];
    uint32 handle, record;
    Byte console;
    if (!stdlib_companion_lock_console(&ref, port, &handle, &record, &console))
        return 0;
    if (console) {
        if (!cfp_private(&ref, 0x14b8c, &port, 1, &call->words[0]))
            return 0;
        return call->words[0] ||
               stdlib_companion_fd_callback(&ref, port, 0x14, 0xff1, command, argument, &call->words[0]);
    }
    call->words[0] = command == 0x6602 ? 0 : 22;
    if (command != 0x6601)
        return 1;
    call->words[0] = 9;
    for (unsigned i = 0; i < 2; ++i) {
        uint32 fd, target;
        if (!cfp_get(handle, &record) || !cfp_get(record + 4 * i, &fd))
            return 0;
        if (fd == (uint32)-0x7ff8)
            continue;
        if (!stdlib_companion_get_io_port(&ref, record + 4 * i, &target))
            return 0;
        if (!target) {
            call->words[0] = 9;
            return 1;
        }
        if (!stdlib_companion_fd_callback(&ref, target, 0x14, 0xff1, command, argument, &call->words[0]))
            return 0;
        if (call->words[0])
            return 1;
    }
    return 1;
}

static int carbon_std__GetAliasInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_GetAliasInfo", 0xde74, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const FSSpec* spec = desktop_items_spec(call->words[0]);
    Byte* is_folder = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 1, 1) : NULL;
    Byte* is_alias = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], 1, 1) : NULL;
    if (!spec || !is_folder || !is_alias)
        return 0;
    CInfoPBRec info;
    OSErr status = desktop_items_lookup(spec, &info);
    const bool directory = info.hFileInfo.ioFlAttrib & desktop_item_directory;
    const bool alias = !directory && (CW(info.hFileInfo.ioFlFndrInfo.fdFlags) & desktop_item_alias);
    *is_folder = directory;
    *is_alias = alias;
    if ((Byte)call->words[1] && alias) {
        static const uint32 folder_alias_types[] = {
            TICK("drop"), TICK("faam"), TICK("fact"), TICK("fadr"), TICK("faet"),
            TICK("faex"), TICK("famn"), TICK("fapf"), TICK("fapn"), TICK("fash"),
            TICK("fast"), TICK("fasy"), TICK("fdrp"), TICK("fldr"), TICK("flpy"),
            TICK("hdsk"), TICK("srvr"), TICK("trsh"),
        };
        const uint32 type = CL(info.hFileInfo.ioFlFndrInfo.fdType);
        for (unsigned i = 0; i < NELEM(folder_alias_types); ++i)
            if (type == folder_alias_types[i]) {
                *is_folder = 1;
                break;
            }
    }
    call->words[0] = (int32)status;
    return 1;
}

static int stdlib_resolve_alias_spec(const ROMlib_carbon_reference* ref, uint32 spec_address, uint32 folder,
                                    uint32 alias, bool allow_mount, uint32* result)
{
    const FSSpec* spec = desktop_items_spec(spec_address);
    if (!spec)
        return 0;
    const FSSpec initial = *spec;
    const uint32 args[] = {spec_address, 1, folder, alias};
    if (!cfp_private(ref, allow_mount ? 0x14d3c : 0x1437c, args, NELEM(args), result))
        return 0;
    Byte was_alias;
    if (!allow_mount || (int16)*result != fnfErr)
        return 1;
    if (!toolbox_utils_read_byte(alias, &was_alias))
        return 0;
    const FSSpec* updated = desktop_items_spec(spec_address);
    if (!was_alias || !updated || initial.vRefNum != updated->vRefNum || initial.parID != updated->parID)
        return 1;

    const uint32 compare[] = {US_TO_SYN68K(initial.name), spec_address + offsetof(FSSpec, name)};
    uint32 order;
    if (!cfp_private(ref, 0x142d4, compare, NELEM(compare), &order))
        return 0;
    if (!order)
        *result = (uint32)(int32)-9;
    return 1;
}

static int stdlib_resolve_file_alias(const ROMlib_carbon_reference* ref, uint32 volume, uint32 directory,
                                      uint32 path, Byte follow_mount, Byte follow, uint32 spec, uint32 folder,
                                      uint32 traversed, uint32 alias_address, uint32* result)
{
    Byte* resolved = folder ? ROMlib_carbon_try_guest_memory(folder, 1, 1) : NULL;
    Byte* any_alias = traversed ? ROMlib_carbon_try_guest_memory(traversed, 1, 1) : NULL;
    if (!spec || !ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 1) || !resolved || !any_alias || !alias_address)
        return 0;
    const uint32 make[] = {volume, directory, path, spec};
    uint32 status;
    if (!cfp_private(ref, 0x14d24, make, NELEM(make), &status))
        return 0;
    if (!(int16)status || (int16)status == fnfErr) {
        const bool without_mount = !follow_mount && follow;
        if (!stdlib_resolve_alias_spec(ref, spec, folder, alias_address, !without_mount, &status))
            return 0;
        if ((int16)status == fnfErr && !follow)
            status = (uint32)(int32)dirNFErr;
        if (!(int16)status || (int16)status == fnfErr) {
            Byte alias;
            if (!toolbox_utils_read_byte(alias_address, &alias))
                return 0;
            if (without_mount && alias)
                *resolved = 0;
            *any_alias = *any_alias || alias;
        }
    }
    *result = status;
    return 1;
}

static int carbon_std__ResolveFileAlias(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("_ResolveFileAlias", 0xe068, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 alias;
    if (!ROMlib_carbon_frame_word(call, 8, &alias))
        return 0;
    return stdlib_resolve_file_alias(&ref, (int32)(int16)call->words[0], call->words[1], call->words[2], call->words[3],
                                     call->words[4], call->words[5], call->words[6], call->words[7], alias,
                                     &call->words[0]);
}

static int stdlib_resolve_short_folders(const ROMlib_carbon_reference* ref, uint32 volume, uint32 directory,
                                        uint32 path, Byte mount, uint32 spec, uint32 folder, uint32 traversed,
                                        uint32 alias, uint32* result)
{
    FSSpec* destination = spec ? ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 1) : NULL;
    Byte* is_folder = folder ? ROMlib_carbon_try_guest_memory(folder, 1, 1) : NULL;
    Byte* used_alias = traversed ? ROMlib_carbon_try_guest_memory(traversed, 1, 1) : NULL;
    Byte* is_alias = alias ? ROMlib_carbon_try_guest_memory(alias, 1, 1) : NULL;
    Byte length = 0;
    if (!destination || !is_folder || !used_alias || !is_alias || (path && !toolbox_utils_read_byte(path, &length)))
        return 0;
    if (!length) {
        *is_folder = *used_alias = *is_alias = 0;
        const uint32 make[] = {volume, directory, path, spec};
        if (!cfp_private(ref, 0x14d24, make, NELEM(make), result))
            return 0;
        const uint32 classify[] = {spec, 0, folder, alias};
        return (int16)*result || cfp_private(ref, 0x1437c, classify, NELEM(classify), result);
    }

    const Byte* input = ROMlib_carbon_try_guest_memory(path, (uint32)length + 1, 0);
    if (!input)
        return 0;
    Str255 saved, component;
    memcpy(saved, input, (uint32)length + 1);
    *used_alias = 0;
    unsigned cursor = 1;
    bool first = true;
    do {
        unsigned end = cursor;
        const unsigned size_before_skip = end;
        while (end < length && saved[end] == ':')
            ++end;
        if (end == length && end != size_before_skip && saved[end] == ':')
            ++end;
        while (end <= length && saved[end] != ':')
            ++end;
        const bool separated = end <= length && end > cursor;
        if (first && separated && end == length) {
            const uint32 make[] = {volume, directory, path, spec};
            if (!cfp_private(ref, 0x14d24, make, NELEM(make), result))
                return 0;
            *is_folder = (int16)*result == noErr;
            *is_alias = 0;
            return 1;
        }

        unsigned count = 0;
        if (!first) {
            const unsigned name_size = destination->name[0];
            if (name_size > 63 || name_size + 2 + end - cursor > 255)
                return 0;
            component[++count] = ':';
            memcpy(component + count + 1, destination->name + 1, name_size);
            count += name_size;
            component[++count] = ':';
            volume = (int32)(int16)CW(destination->vRefNum);
            directory = CL(destination->parID);
        }
        const unsigned body_end = first && saved[cursor] != ':' && separated ? end + 1 : end;
        memcpy(component + count + 1, saved + cursor, body_end - cursor);
        component[0] = count + body_end - cursor;
        if (!stdlib_resolve_file_alias(ref, volume, directory, US_TO_SYN68K(component), mount, !separated, spec, folder,
                                       traversed, alias, result))
            return 0;
        if (!separated || ((int16)*result && (int16)*result != fnfErr))
            return 1;
        cursor = end + 1;
        first = false;
    } while (cursor <= length);
    return 1;
}

static int carbon_std_ResolveFolderAliases(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("ResolveFolderAliases", 0xe254, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_resolve_short_folders(&ref, (int32)(int16)call->words[0], call->words[1], call->words[2], call->words[3],
                                        call->words[4], call->words[5], call->words[6], call->words[7], &call->words[0]);
}

static int carbon_std_MakeResolvedFSSpec(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("MakeResolvedFSSpec", 0xe588, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 spec = call->words[3], folder = call->words[4], traversed = call->words[5], alias = call->words[6];
    Byte* is_folder = folder ? ROMlib_carbon_try_guest_memory(folder, 1, 1) : NULL;
    Byte* used_alias = traversed ? ROMlib_carbon_try_guest_memory(traversed, 1, 1) : NULL;
    Byte* is_alias = alias ? ROMlib_carbon_try_guest_memory(alias, 1, 1) : NULL;
    if (!spec || !ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 1) || !is_folder || !used_alias || !is_alias)
        return 0;
    uint32 status;
    const uint32 make[] = {(uint32)(int32)(int16)call->words[0], call->words[1], call->words[2], spec};
    if (!cfp_private(&ref, 0x14d24, make, NELEM(make), &status))
        return 0;
    if (!(int16)status) {
        if (!stdlib_resolve_alias_spec(&ref, spec, folder, alias, true, &status))
            return 0;
        *used_alias = *is_alias;
    }
    else if ((int16)status == fnfErr) {
        *used_alias = 0;
        *is_alias = 0;
        *is_folder = 0;
    }
    else {
        if (!stdlib_resolve_short_folders(&ref, make[0], make[1], make[2], 1, spec, folder, traversed, alias, &status))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

/* A long path is resumed at the colon before the last resolved directory name. */
static unsigned stdlib_long_path_split(const Byte* tail, unsigned start)
{
    while (start > 0 && tail[start] != ':')
        --start;
    return start;
}

/* Make successive Pascal path prefixes fit in StdCLib's shared 256-byte scratch record. */
static int stdlib_make_long_spec(uint32 input, uint32 scratch, int16 volume, uint32 directory, uint32 spec,
                                 uint32* result)
{
    const Byte* path;
    uint32 length;
    if (!input || !scratch || !spec || !stdlib_companion_bytes(input, 32768, &path, &length) || length == 32768 ||
        !ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 1))
        return 0;
    Byte* output = ROMlib_carbon_try_guest_memory(scratch, 256, 1);
    if (!output)
        return 0;
    /* The caller may use the input buffer as Pascal scratch space. */
    Byte* copy = malloc(length + 1);
    if (!copy)
        return 0;
    memcpy(copy, path, length + 1);
    const Byte* tail = copy;
    OSErr status = noErr;
    while (length > 255) {
        const unsigned split = stdlib_long_path_split(tail, 254);
        if (!split) {
            status = bdNamErr;
            break;
        }
        output[0] = split + 1;
        memcpy(output + 1, tail, split + 1);
        FSSpec prefix;
        status = C_FSMakeFSSpec(volume, directory, output, &prefix);
        if (status)
            break;
        const unsigned previous = stdlib_long_path_split(tail, split - 1);
        if (!previous) {
            status = bdNamErr;
            break;
        }
        volume = CW(prefix.vRefNum);
        directory = CL(prefix.parID);
        tail += previous;
        length -= previous;
    }
    if (!status) {
        output[0] = length;
        memcpy(output + 1, tail, length);
        FSSpec* destination = ROMlib_carbon_try_guest_memory(spec, sizeof(FSSpec), 1);
        if (!destination) {
            free(copy);
            return 0;
        }
        status = C_FSMakeFSSpec(volume, directory, output, destination);
    }
    free(copy);
    *result = (int32)status;
    return 1;
}

static int carbon_std_FSMakeFSSpec_Long(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("FSMakeFSSpec_Long", 0xec78, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_make_long_spec(call->words[0], call->words[1], (int16)call->words[2], call->words[3], call->words[4],
                                 &call->words[0]);
}

static int stdlib_resolve_long_folders(const ROMlib_carbon_reference* ref, uint32 volume, uint32 directory,
                                       uint32 input, uint32 scratch, Byte mount, uint32 spec, uint32 folder,
                                       uint32 traversed, uint32 alias, uint32* result)
{
    const Byte* path;
    uint32 length;
    if (!input || !scratch || !spec || !folder || !traversed || !alias ||
        !stdlib_companion_bytes(input, 32768, &path, &length) || length == 32768)
        return 0;
    Byte* output = ROMlib_carbon_try_guest_memory(scratch, 256, 1);
    if (!output || !ROMlib_carbon_try_guest_memory(traversed, 1, 1))
        return 0;
    Byte* copy = malloc(length + 1);
    if (!copy)
        return 0;
    memcpy(copy, path, length + 1);
    const Byte* tail = copy;
    uint32 status = 0;
    bool ok = true;
    Byte any_alias = 0;
    while (length > 255) {
        const unsigned split = stdlib_long_path_split(tail, 254);
        const unsigned previous = split ? stdlib_long_path_split(tail, split - 1) : 0;
        if (!previous) {
            status = (int32)bdNamErr;
            break;
        }
        output[0] = split + 1;
        memcpy(output + 1, tail, split + 1);
        FSSpec prefix = {0};
        Byte is_folder = 0, used_alias = 0, is_alias = 0;
        ok = stdlib_resolve_short_folders(ref, volume, directory, scratch, mount, US_TO_SYN68K(&prefix),
                                          US_TO_SYN68K(&is_folder), US_TO_SYN68K(&used_alias), US_TO_SYN68K(&is_alias),
                                          &status);
        if (!ok || (int16)status)
            break;
        any_alias |= used_alias;
        volume = (int32)(int16)CW(prefix.vRefNum);
        directory = CL(prefix.parID);
        tail += previous;
        length -= previous;
    }
    if (ok && !(int16)status) {
        output[0] = length;
        memcpy(output + 1, tail, length);
        ok = stdlib_resolve_short_folders(ref, volume, directory, scratch, mount, spec, folder, traversed, alias,
                                          &status);
        if (ok && any_alias) {
            Byte* used = ROMlib_carbon_try_guest_memory(traversed, 1, 1);
            ok = used != NULL;
            if (used)
                *used |= any_alias;
        }
    }
    free(copy);
    *result = (int32)(int16)status;
    return ok;
}

static int carbon_std_ResolveFolderAliases_Long(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("ResolveFolderAliases_Long", 0xef20, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 alias;
    if (!ROMlib_carbon_frame_word(call, 8, &alias))
        return 0;
    return stdlib_resolve_long_folders(&ref, (int32)(int16)call->words[0], call->words[1], call->words[2], call->words[3],
                                       call->words[4], call->words[5], call->words[6], call->words[7], alias,
                                       &call->words[0]);
}

static int carbon_std_MakeResolvedFSSpec_Long(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference("MakeResolvedFSSpec_Long", 0xf0dc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 spec = call->words[4], folder = call->words[5], traversed = call->words[6], alias = call->words[7];
    Byte* is_folder = folder ? ROMlib_carbon_try_guest_memory(folder, 1, 1) : NULL;
    Byte* used_alias = traversed ? ROMlib_carbon_try_guest_memory(traversed, 1, 1) : NULL;
    Byte* is_alias = alias ? ROMlib_carbon_try_guest_memory(alias, 1, 1) : NULL;
    if (!is_folder || !used_alias || !is_alias)
        return 0;
    const int16 volume = (int16)call->words[0];
    uint32 status;
    if (!stdlib_make_long_spec(call->words[2], call->words[3], volume, call->words[1], spec, &status))
        return 0;
    if (!(int16)status) {
        if (!stdlib_resolve_alias_spec(&ref, spec, folder, alias, true, &status))
            return 0;
        *used_alias = *is_alias;
    }
    else if ((int16)status == fnfErr) {
        *is_folder = *used_alias = *is_alias = 0;
    }
    else {
        if (!stdlib_resolve_long_folders(&ref, (int32)volume, call->words[1], call->words[2], call->words[3], 1,
                                         spec, folder, traversed, alias, &status))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

/* These two exports receive FSSpec by value in eighteen argument words. */
static bool stdlib_path_spec_words(const ROMlib_carbon_ppc_frame* call, FSSpec* spec)
{
    uint32 words[(sizeof(FSSpec) + 3) / 4];
    for (unsigned i = 0; i < NELEM(words); ++i) {
        uint32 word;
        if (!ROMlib_carbon_frame_word(call, i, &word))
            return false;
        words[i] = CL(word);
    }
    memcpy(spec, words, sizeof *spec);
    return spec->name[0] <= 63;
}

static int stdlib_write_spec_path(FSSpec spec, uint32 address, uint32 capacity, bool c_string, uint32* result)
{
    uint32 used = spec.name[0];
    if (!address || used > 63)
        return 0;
    if (capacity <= used) {
        *result = (int32)bdNamErr;
        return 1;
    }
    Byte* output = ROMlib_carbon_try_guest_memory(address, used + 1, 1);
    if (!output)
        return 0;
    if (c_string) {
        memcpy(output, spec.name + 1, used);
        output[used] = 0;
    }
    else
        memcpy(output, spec.name, used + 1);

    OSErr status = dirNFErr;
    uint32 directory = CL(spec.parID);
    for (unsigned depth = 0; depth < 255; ++depth) {
        Str255 folder = {0};
        CInfoPBRec info = {0};
        PP_ASSIGN(info.dirInfo.ioNamePtr, (Ptr)folder);
        info.dirInfo.ioVRefNum = spec.vRefNum;
        info.dirInfo.ioFDirIndex = CW(-1);
        info.dirInfo.ioDrDirID = CL(directory);
        status = PBGetCatInfo(&info, FALSE);
        if (status)
            break;
        const unsigned length = folder[0], total = length + used + 1;
        if (total >= capacity) {
            status = bdNamErr;
            break;
        }
        output = ROMlib_carbon_try_guest_memory(address, total + 1, 1);
        if (!output)
            return 0;
        if (c_string) {
            memmove(output + length + 1, output, used + 1);
            memcpy(output, folder + 1, length);
            output[length] = ':';
        }
        else {
            memmove(output + length + 2, output + 1, used);
            memcpy(output + 1, folder + 1, length);
            output[length + 1] = ':';
            output[0] = total;
        }
        used = total;
        const uint32 parent = CL(info.dirInfo.ioDrParID);
        if (parent == 1)
            break;
        if (parent == directory || depth == 254) {
            status = dirNFErr;
            break;
        }
        directory = parent;
    }
    *result = (int32)status;
    return 1;
}

static int stdlib_fsspec_to_path(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool c_string)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    FSSpec spec;
    uint32 address, capacity = 256;
    const unsigned path_word = (sizeof spec + 3) / 4;
    if (!stdlib_path_spec_words(call, &spec) || !ROMlib_carbon_frame_word(call, path_word, &address) ||
        (c_string && !ROMlib_carbon_frame_word(call, path_word + 1, &capacity)))
        return 0;
    if (!address || capacity <= spec.name[0])
        return ROMlib_carbon_invoke_frame(ref.function, call);
    return stdlib_write_spec_path(spec, address, capacity, c_string, &call->words[0]);
}

static int carbon_std_FSSpec2Path(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_fsspec_to_path(call, "_FSSpec2Path", 0xe6c4, false);
}

static int carbon_std_FSSpec2Path_Long(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_fsspec_to_path(call, "FSSpec2Path_Long", 0xede4, true);
}

static int stdlib_resolve_path_spec(const ROMlib_carbon_reference* ref, uint32 volume, uint32 directory, uint32 path,
                                     bool long_path, Byte mount, FSSpec* spec, Byte* folder, Byte* used_alias,
                                     Byte* alias, uint32* result)
{
    Str255 scratch;
    const uint32 out = US_TO_SYN68K(spec);
    const uint32 scratch_address = US_TO_SYN68K(scratch);
    uint32 status;
    if (long_path) {
        if (!stdlib_make_long_spec(path, scratch_address, (int16)volume, directory, out, &status))
            return 0;
    }
    else {
        const uint32 make[] = {volume, directory, path, out};
        if (!cfp_private(ref, 0x14d24, make, NELEM(make), &status))
            return 0;
    }
    if (!(int16)status) {
        if (!stdlib_resolve_alias_spec(ref, out, US_TO_SYN68K(folder), US_TO_SYN68K(alias), mount != 0, &status))
            return 0;
        *used_alias = *alias;
    }
    else if ((int16)status == fnfErr)
        *folder = *used_alias = *alias = 0;
    else {
        const uint32 folder_addr = US_TO_SYN68K(folder), alias_addr = US_TO_SYN68K(alias);
        const uint32 used_addr = US_TO_SYN68K(used_alias);
        const int handled = long_path
            ? stdlib_resolve_long_folders(ref, volume, directory, path, scratch_address, mount, out, folder_addr,
                                          used_addr, alias_addr, &status)
            : stdlib_resolve_short_folders(ref, volume, directory, path, mount, out, folder_addr, used_addr,
                                           alias_addr, &status);
        if (!handled)
            return 0;
    }
    *result = (int32)(int16)status;
    return 1;
}

static int stdlib_make_resolved_path(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool long_path)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 path = call->words[2], output = call->words[4];
    const uint32 folder = call->words[5], traversed = call->words[6], alias = call->words[7];
    uint32 capacity = 256;
    if (long_path && !ROMlib_carbon_frame_word(call, 8, &capacity))
        return 0;
    Byte* is_folder = folder ? ROMlib_carbon_try_guest_memory(folder, 1, 1) : NULL;
    Byte* used_alias = traversed ? ROMlib_carbon_try_guest_memory(traversed, 1, 1) : NULL;
    Byte* is_alias = alias ? ROMlib_carbon_try_guest_memory(alias, 1, 1) : NULL;
    if (!path || !output || !is_folder || !used_alias || !is_alias)
        return 0;
    const uint32 volume = (int32)(int16)call->words[0], directory = call->words[1];
    const Byte mount = call->words[3];
    FSSpec spec;
    uint32 status;
    if (!stdlib_resolve_path_spec(&ref, volume, directory, path, long_path, mount, &spec, is_folder, used_alias,
                                  is_alias, &status))
        return 0;
    if (*used_alias && (!(int16)status || (int16)status == fnfErr)) {
        uint32 path_status;
        if (!stdlib_write_spec_path(spec, output, capacity, long_path, &path_status))
            return 0;
        if ((int16)path_status)
            status = path_status;
    }
    else if (long_path) {
        const Byte* text;
        uint32 length;
        if (!stdlib_companion_bytes(path, 32768, &text, &length) || length == 32768)
            return 0;
        if (length > capacity)
            status = (int32)bdNamErr;
        else if (!cfp_move(output, path, length + 1))
            return 0;
    }
    else {
        Byte length;
        if (!toolbox_utils_read_byte(path, &length) || !cfp_move(output, path, (uint32)length + 1))
            return 0;
    }
    call->words[0] = (int32)(int16)status;
    return 1;
}

static int carbon_std_MakeResolvedPath(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_make_resolved_path(call, "MakeResolvedPath", 0xe80c, false);
}

static int carbon_std_MakeResolvedPath_Long(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_make_resolved_path(call, "MakeResolvedPath_Long", 0xf22c, true);
}

static int stdlib_resolve_path(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool long_path,
                               bool length_prefixed)
{
    ROMlib_carbon_reference ref;
    const int disposition = stdlib_companion_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0], output = call->words[1];
    const uint32 capacity = long_path ? call->words[4] : 256;
    Byte* folder = ROMlib_carbon_try_guest_memory(call->words[2], 1, 1);
    Byte* traversed = ROMlib_carbon_try_guest_memory(call->words[3], 1, 1);
    const Byte* text;
    uint32 length;
    if (!input || !output || !call->words[2] || !call->words[3] || !folder || !traversed)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (length_prefixed) {
        Byte size;
        if (!toolbox_utils_read_byte(input, &size) || !ROMlib_carbon_try_guest_memory(input, size + 1, 0))
            return ROMlib_carbon_invoke_frame(ref.function, call);
        length = size;
    }
    else {
        const uint32 limit = long_path ? 32768 : 256;
        if (!stdlib_companion_bytes(input, limit, &text, &length) || length == limit)
            return ROMlib_carbon_invoke_frame(ref.function, call);
    }
    Str255 short_path;
    uint32 path = input;
    if (!long_path && !length_prefixed) {
        short_path[0] = length;
        memcpy(short_path + 1, text, length);
        path = US_TO_SYN68K(short_path);
    }

    uint16 volume = 0;
    uint32 directory = 0, status;
    const uint32 current[] = {0, US_TO_SYN68K(&volume), US_TO_SYN68K(&directory)};
    if (!cfp_import(&ref, 0x14d0c, "InterfaceLib", "HGetVol", current, NELEM(current), NULL))
        return 0;
    FSSpec spec = {0};
    Byte used = 0, alias = 0;
    if (!stdlib_resolve_path_spec(&ref, (int32)(int16)CW(volume), CL(directory), path, long_path, 1, &spec, folder,
                                  &used, &alias, &status))
        return 0;
    *traversed = used;
    if (!(int16)status || (int16)status == fnfErr) {
        if (used) {
            uint32 path_status;
            if (!stdlib_write_spec_path(spec, output, capacity, !length_prefixed, &path_status))
                return 0;
            if ((int16)path_status)
                status = path_status;
        }
        else if (length > capacity)
            status = (int32)bdNamErr;
        else if (!cfp_move(output, input, length + 1))
            return 0;
    }
    call->words[0] = (int32)(int16)status;
    return 1;
}

static int carbon_std_IEResolvePath(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_resolve_path(call, "IEResolvePath", 0xea14, false, true);
}

static int carbon_std_ResolvePath(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_resolve_path(call, "ResolvePath", 0xeb2c, false, false);
}

static int carbon_std_ResolvePath_Long(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_resolve_path(call, "ResolvePath_Long", 0xf470, true, false);
}

static uint32 stdlib_companion_posix_file_error(uint32 status)
{
    return status ? 0x40000000u | (uint16)status : 0;
}

static int carbon_std__fsFAccess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_fsFAccess", 0xfd9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 encoded_file = call->words[0], action = call->words[1], details = call->words[2];
    uint32 tag = 0;
    Byte first;
    if (encoded_file && (!toolbox_utils_read_byte(encoded_file, &first) || (!first && !cfp_get(encoded_file, &tag))))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!encoded_file || (!first && tag != 0x00187f1bu) || action < 0x6400 || action > 0x6402) {
        call->words[0] = 0x40000016u;
        return 1;
    }
    if (action == 0x6400) {
        const uint32 open_file[] = {details, encoded_file};
        return cfp_private(&reference, 0xf734, open_file, NELEM(open_file), &call->words[0]);
    }

    _Alignas(16) FSSpec file = {0};
    const uint32 spec = US_TO_SYN68K(&file);
    uint32 status;
    if (tag == 0x00187f1bu) {
        const FSSpec* input = ROMlib_carbon_try_guest_memory(encoded_file + 4, sizeof(file), 0);
        if (!input)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        memcpy(&file, input, sizeof(file));
    }
    else {
        _Alignas(16) Byte path[256] = {0};
        const uint32 resolve[] = {encoded_file, US_TO_SYN68K(path), 0, 0, spec};
        if (!cfp_private(&reference, 0x14a54, resolve, NELEM(resolve), &status))
            return 0;
        if (status) {
            call->words[0] = stdlib_companion_posix_file_error(status);
            return 1;
        }
    }

    if (action == 0x6401) {
        if (!cfp_import(&reference, 0x15294, "InterfaceLib", "FSpDelete", &spec, 1, &status))
            return 0;
    }
    else {
        _Alignas(16) Byte name[256] = {0};
        const uint32 new_name = US_TO_SYN68K(name);
        const uint32 encode[] = {new_name, details};
        const uint32 rename_file[] = {spec, new_name};
        if (!cfp_private(&reference, 0x14acc, encode, NELEM(encode), NULL) ||
            !cfp_import(&reference, 0x152ac, "InterfaceLib", "FSpRename", rename_file, NELEM(rename_file), &status))
            return 0;
    }
    call->words[0] = stdlib_companion_posix_file_error(status);
    return 1;
}

static int stdlib_companion_time_text(const ROMlib_carbon_reference* reference, uint32 date, int conversion,
                                      uint32 locale, const int32 fields[9], char bytes[96], size_t* length)
{
    uint32 source = 0;
    size_t maximum = 0;
    unsigned digits = 2;
    int32 value = 0;
    switch (conversion) {
    case 'a':
    case 'A':
    case 'b':
    case 'B': {
        const bool day = conversion == 'a' || conversion == 'A';
        const bool shortened = conversion == 'a' || conversion == 'b';
        if (!locale || (day ? fields[6] < 0 || fields[6] >= 7 : fields[4] < 0 || fields[4] >= 12))
            return 0;
        source = locale + (day ? 0 : 0x70) + 16 * (day ? fields[6] : fields[4]);
        maximum = 16;
        if (shortened) {
            Byte width;
            if (!toolbox_utils_read_byte(locale + 0x13c, &width) || width > maximum)
                return 0;
            maximum = width;
        }
        break;
    }
    case 'c':
    case 'x':
    case 'X': {
        const uint32 toc = US_TO_SYN68K(reference->toc);
        uint32 global, output, cursor;
        if (!cfp_get(toc - 0x134, &global) || !global || !cfp_get(global, &cursor) || !cursor ||
            !cfp_get(toc - 0x128, &output) || !output || !cfp_write(toc + 0x11d8, cursor))
            return 0;
        if (conversion != 'x' && !cfp_private(reference, 0x3234, &date, 1, NULL))
            return 0;
        if (conversion == 'c') {
            if (!cfp_get(toc + 0x11d8, &cursor) || !cursor)
                return 0;
            Byte* space = ROMlib_carbon_try_guest_memory(cursor, 1, 1);
            if (!space)
                return 0;
            *space = ' ';
            if (!cfp_write(toc + 0x11d8, cursor + 1))
                return 0;
        }
        if (conversion != 'X' && !cfp_private(reference, 0x3454, &date, 1, NULL))
            return 0;
        source = output;
        maximum = sizeof(char[96]) - 1;
        break;
    }
    case 'p': {
        Byte mode;
        if (!locale || !toolbox_utils_read_byte(locale + 0x131, &mode))
            return 0;
        if (mode == 1 || mode == UINT8_MAX) {
            source = locale + (fields[2] <= 11 ? 0x132 : 0x136);
            maximum = 5;
        }
        else if (!mode) {
            source = locale + 0x152;
            maximum = 9;
        }
        else {
            return 0;
        }
        break;
    }
    case 'd':
        value = fields[3];
        break;
    case 'H':
        value = fields[2];
        break;
    case 'I':
        value = fields[2] == 0 ? 12 : fields[2] > 12 ? fields[2] - 12 : fields[2];
        break;
    case 'j':
        value = fields[7] + 1;
        digits = 3;
        break;
    case 'm':
        value = fields[4] + 1;
        break;
    case 'M':
        value = fields[1];
        break;
    case 'S':
        value = fields[0];
        break;
    case 'U':
    case 'W': {
        const uint32 toc = US_TO_SYN68K(reference->toc);
        uint32 calendar_template;
        if (!cfp_get(toc - 0x130, &calendar_template) || !calendar_template)
            return 0;
        _Alignas(16) uint32 january[9];
        const void* initial = ROMlib_carbon_try_guest_memory(calendar_template, sizeof(january), 0);
        if (!initial)
            return 0;
        memcpy(january, initial, sizeof(january));
        january[3] = CL(conversion == 'U' ? 7 : 6);
        january[4] = 0;
        january[5] = CL(fields[5]);
        const uint32 working = US_TO_SYN68K(january);
        if (!cfp_private(reference, 0x1488c, &working, 1, NULL))
            return 0;
        value = (fields[7] + (int32)CL(january[6]) + 1) / 7;
        break;
    }
    case 'w':
        value = fields[6];
        digits = 1;
        break;
    case 'y':
        value = fields[5] < 100 ? fields[5] : fields[5] - 100;
        break;
    case 'Y':
        value = fields[5] + 1900;
        digits = 4;
        break;
    case 'Z':
        *length = 0;
        return 1;
    case '%':
        bytes[0] = '%';
        *length = 1;
        return 1;
    default:
        bytes[0] = '%';
        bytes[1] = conversion;
        *length = 2;
        return 2;
    }
    if (source) {
        const size_t wanted = maximum;
        *length = 0;
        while (*length < wanted) {
            Byte next;
            if (!toolbox_utils_read_byte(source + *length, &next))
                return 0;
            if (!next)
                break;
            bytes[(*length)++] = next;
        }
        if (conversion == 'a' || conversion == 'b')
            *length = wanted;
        return 1;
    }
    const int written = snprintf(bytes, 96, "%.*d", (int)digits, (int)value);
    if (written != (int)digits)
        return 0;
    *length = digits;
    return 1;
}

static int carbon_std_strftime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("strftime", 0x36f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], capacity = call->words[1], format = call->words[2], date = call->words[3];
    const uint32 toc = US_TO_SYN68K(reference.toc);
    if (!capacity) {
        call->words[0] = 0;
        return 1;
    }
    char* destination = output ? ROMlib_carbon_try_guest_memory(output, capacity, 1) : NULL;
    if (!destination || !format || !date || !ROMlib_carbon_try_guest_memory(date, 36, 0))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 locale;
    int32 fields[9];
    if (!cfp_get(toc + 0xc9c, &locale))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        uint32 field;
        if (!cfp_get(date + 4 * i, &field))
            return 0;
        fields[i] = field;
    }

    uint32 used = 0;
    for (uint32 cursor = format;; ++cursor) {
        Byte literal;
        if (!toolbox_utils_read_byte(cursor, &literal))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!literal)
            break;
        if (literal != '%') {
            if (used == capacity) {
                call->words[0] = 0;
                return 1;
            }
            destination[used++] = literal;
            continue;
        }
        Byte conversion;
        if (!toolbox_utils_read_byte(++cursor, &conversion) || !conversion)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        char piece[96] = {0};
        size_t bytes;
        const int handled = stdlib_companion_time_text(&reference, date, conversion, locale, fields, piece, &bytes);
        if (!handled)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (bytes >= capacity - used) {
            if (handled == 2)
                continue;
            call->words[0] = 0;
            return 1;
        }
        memcpy(destination + used, piece, bytes);
        used += bytes;
    }
    if (used < capacity)
        destination[used] = 0;
    call->words[0] = used < capacity ? used : 0;
    return 1;
}

static int carbon_std__RestoreInitialCFragWorld(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__RestoreInitialCFragWorld", 0x13318, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], toc = US_TO_SYN68K(reference.toc);
    uint32 initial, initial_zone, old_zone, old_a5;
    if (!output || !ROMlib_carbon_try_guest_memory(output, 12, 1) || !cfp_get(toc - 0x10, &initial) || !initial ||
        !cfp_get(initial, &initial_zone))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 a5_slot = 13;
    if (!cfp_import(&reference, 0x14cdc, "InterfaceLib", "GetZone", NULL, 0, &old_zone) ||
        !cfp_import(&reference, 0x14cf4, "PrivateInterfaceLib", "GetEmulatorRegister", &a5_slot, 1, &old_a5))
        return 0;

    if (!initial_zone) {
        uint32 initial_a5;
        if (!cfp_import(&reference, 0x14cdc, "InterfaceLib", "GetZone", NULL, 0, &initial_zone) ||
            !cfp_write(initial, initial_zone) ||
            !cfp_import(&reference, 0x14cf4, "PrivateInterfaceLib", "GetEmulatorRegister", &a5_slot, 1, &initial_a5) ||
            !cfp_write(initial + 4, initial_a5) || !cfp_write(initial + 8, 0))
            return 0;
    }
    if (initial_zone != old_zone) {
        uint32 initial_a5;
        if (!cfp_import(&reference, 0x14ea4, "InterfaceLib", "SetZone", &initial_zone, 1, NULL) ||
            !cfp_get(initial + 4, &initial_a5))
            return 0;
        const uint32 restore_a5[] = {a5_slot, initial_a5};
        if (!cfp_import(&reference, 0x14ebc, "PrivateInterfaceLib", "SetEmulatorRegister", restore_a5,
                        NELEM(restore_a5), NULL))
            return 0;
    }
    return cfp_write(output, old_zone) && cfp_write(output + 4, old_a5) && cfp_write(output + 8, 0);
}

static int carbon_std__RevertCFragWorld(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__RevertCFragWorld", 0x133c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 world = call->words[0], a5_slot = 13;
    uint32 saved_zone, saved_a5, current_zone;
    if (!world || !cfp_get(world, &saved_zone) || !cfp_get(world + 4, &saved_a5))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_import(&reference, 0x14cdc, "InterfaceLib", "GetZone", NULL, 0, &current_zone) ||
        !cfp_import(&reference, 0x14cf4, "PrivateInterfaceLib", "GetEmulatorRegister", &a5_slot, 1, NULL))
        return 0;
    if (saved_zone == current_zone)
        return 1;
    const uint32 restore_a5[] = {a5_slot, saved_a5};
    return cfp_import(&reference, 0x14ebc, "PrivateInterfaceLib", "SetEmulatorRegister", restore_a5, NELEM(restore_a5),
                      NULL) &&
           cfp_import(&reference, 0x14ea4, "InterfaceLib", "SetZone", &saved_zone, 1, NULL);
}

static int carbon_std_getIDstring(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("getIDstring", 0x6acc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], toc = US_TO_SYN68K(reference.toc);
    uint32 timer_slot, node_slot, tick_digits, node_digits;
    if (!output || !cfp_get(toc - 0x110, &timer_slot) || !timer_slot || !cfp_get(toc - 0x114, &node_slot) ||
        !node_slot || !cfp_get(toc - 0x11c, &tick_digits) || !cfp_get(toc - 0x120, &node_digits) || !tick_digits ||
        !node_digits)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 network_slot = toc + 0x1c7c;
    const Byte* tick_table = ROMlib_carbon_try_guest_memory(tick_digits, 41, 0);
    const Byte* node_table = ROMlib_carbon_try_guest_memory(node_digits, 41, 0);
    if (!tick_table || !node_table)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 length = 0;
    for (;; ++length) {
        Byte byte;
        if (length > UINT32_MAX - output || !toolbox_utils_read_byte(output + length, &byte))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!byte)
            break;
    }
    Byte* bytes = ROMlib_carbon_try_guest_memory(output, (size_t)length + 1, 1);
    uint32 ticks;
    if (!bytes || !cfp_get(timer_slot, &ticks))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!ticks) {
        uint32 status;
        if (!cfp_import(&reference, 0x1509c, "InterfaceLib", "TickCount", NULL, 0, &ticks))
            return 0;
        if (!ticks)
            ticks = 1;
        const uint32 address[] = {node_slot, network_slot};
        if (!cfp_write(timer_slot, ticks) ||
            !cfp_import(&reference, 0x14e74, "InterfaceLib", "GetNodeAddress", address, NELEM(address), &status))
            return 0;
        if ((int32)status == -0xc1e &&
            (!toolbox_utils_write_half(network_slot, 0) || !toolbox_utils_write_half(node_slot, 0)))
            return 0;
        if (!cfp_get(timer_slot, &ticks))
            return 0;
    }

    uint32 remaining = length;
    const unsigned tick_length = length >= 8 ? 3 : 2;
    uint32 division = 0;
    for (unsigned i = 0; remaining && i < tick_length; ++i) {
        division = (ticks / 41) * 41;
        bytes[--remaining] = tick_table[ticks - division];
        ticks /= 41;
    }
    if (remaining) {
        uint16 node, network;
        if (!toolbox_utils_read_half(node_slot, &node) || !toolbox_utils_read_half(network_slot, &network))
            return 0;
        const uint32 high = length < 7 ? (uint32)(int32)(int16)network % 257 : network;
        uint32 identity = (high << 8) | (uint32)(int32)(int16)node;
        while (remaining) {
            division = (identity / 41) * 41;
            bytes[--remaining] = node_table[identity - division];
            identity /= 41;
        }
    }
    call->words[0] = division;
    return 1;
}

static int carbon_std_system(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("system", 0x2a08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 procedure;
    if (!cfp_get(US_TO_SYN68K(reference.toc) + 0x1790, &procedure))
        return 0;
    const uint32 command = call->words[0];
    if (!command || !procedure) {
        call->words[0] = command != 0 || procedure != 0;
        return 1;
    }
    const uint32 args[] = {procedure, 0xf1, command};
    return cfp_import(&reference, 0x14dcc, "InterfaceLib", "CallUniversalProc", args, NELEM(args), &call->words[0]);
}

static int stdlib_companion_runtime_exit(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 direct, owner;
    if (!cfp_get(toc + 0x1de8, &direct) || !direct || !cfp_get(toc - 0x50, &owner) || !owner)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    const uint32 cleanup[] = {44, 5, owner};
    uint32 result;
    if (!cfp_private(reference, 0x1434c, cleanup, NELEM(cleanup), &result))
        return 0;
    return cfp_import(reference, 0x14e14, "InterfaceLib", "ExitToShell", &result, 1, NULL);
}

static int carbon_std__RTExit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("_RTExit", 0x12e6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_runtime_exit(&reference, call);
}

static int carbon_std_exit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("exit", 0x10e14, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_runtime_exit(&reference, call);
}

static int stdlib_companion_abort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_ppc_frame state = *call;
    state.words[0] = 1;
    if (!carbon_std_raise(&state))
        return 0;
    state.words[0] = 2;
    return carbon_std__exit(&state);
}

static int carbon_std_abort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("abort", 0xde40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return stdlib_companion_abort(call);
}

static int carbon_std__assertprint(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference("__assertprint", 0x2ab8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 streams;
    if (!cfp_get(toc - 0x1e0, &streams) || !streams)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    ROMlib_carbon_ppc_frame print = *call;
    print.words[0] = streams + 0x30;
    print.words[1] = toc + 0x11a0;
    memcpy(print.words + 2, call->words, 3 * sizeof(print.words[0]));
    return carbon_std_fprintf(&print) && stdlib_companion_abort(call);
}

#endif
