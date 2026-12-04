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

#endif
