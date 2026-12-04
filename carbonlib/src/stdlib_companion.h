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

#endif
