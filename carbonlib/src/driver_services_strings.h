/*+===================================================================
  File:      driver_services_strings.h

  Summary:   Implements the Driver Services C and Pascal string operations.

  Classes:   None.

  Functions: Private PowerPC frame adapters for DriverServicesLib.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and the Universal
             Interfaces 3.4.2 DriverServices.h declarations.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_STRINGS_H
#define ROMAW_CARBON_DRIVER_SERVICES_STRINGS_H

static Byte* driver_string_span(uint32 address, uint32 size, bool write)
{
    if (!address || (size && size - 1 > UINT32_MAX - address))
        return NULL;
    return ROMlib_carbon_try_guest_memory(address, size, write);
}

static bool driver_string_byte(uint32 address, uint32 offset, Byte* byte)
{
    if (!address || offset > UINT32_MAX - address)
        return false;
    const Byte* source = driver_string_span(address + offset, 1, false);
    if (!source)
        return false;
    *byte = *source;
    return true;
}

static bool driver_cstring_length(uint32 address, uint32 limit, uint32* length)
{
    for (*length = 0; *length < limit; ++*length) {
        Byte byte;
        if (!driver_string_byte(address, *length, &byte))
            return false;
        if (!byte)
            break;
    }
    return true;
}

static int driver_cstring_copy(ROMlib_carbon_ppc_frame* call, uint32 limit, bool append, bool pad)
{
    const uint32 destination = call->words[0], source = call->words[1];
    uint32 start = 0, length;
    if (append && (!driver_cstring_length(destination, UINT32_MAX, &start) || start == UINT32_MAX))
        return 0;
    if (!driver_cstring_length(source, limit, &length))
        return 0;

    /* Fixed-width copy pads after the first zero but does not add a
       terminator to a full field. Concatenation always adds one. */
    const uint32 extra = pad ? limit - length : 1;
    if (length > UINT32_MAX - extra || start > UINT32_MAX - destination)
        return 0;
    const uint32 size = length + extra;
    if (!size)
        return 1;
    Byte* output = driver_string_span(destination + start, size, true);
    const Byte* input = length ? driver_string_span(source, length, false) : NULL;
    if (!output || (length && !input))
        return 0;
    if (length)
        memmove(output, input, length);
    memset(output + length, 0, extra);
    return 1;
}

static int driver_pstring_copy(ROMlib_carbon_ppc_frame* call, uint32 limit, bool append, bool preserve_empty)
{
    const uint32 destination = call->words[0], source = call->words[1];
    Byte source_length, start = 0;
    if (!driver_string_byte(source, 0, &source_length) || (append && !driver_string_byte(destination, 0, &start)))
        return 0;
    uint32 count = source_length;
    if (count > limit)
        count = limit;
    if (count > 255U - start)
        count = 255U - start;
    if (!count && (append || preserve_empty))
        return 1;
    Byte* output = driver_string_span(destination, start + count + 1, true);
    const Byte* input = driver_string_span(source, count + 1, false);
    if (!output || !input)
        return 0;
    memmove(output + start + 1, input + 1, count);
    output[0] = (Byte)(start + count);
    return 1;
}

static int driver_cstring_compare(ROMlib_carbon_ppc_frame* call, uint32 limit, bool bounded)
{
    const uint32 left = call->words[0], right = call->words[1];
    int32 result = 0;
    for (uint32 index = 0; index < limit; ++index) {
        Byte first, second;
        if (!driver_string_byte(left, index, &first) || !driver_string_byte(right, index, &second))
            return 0;
        if (first != second) {
            /* The unbounded classic entry checks the left terminator before
               comparing a signed pair, unlike CStrNCmp. */
            result = (!bounded && !first) || (int8_t)first < (int8_t)second ? -1 : 1;
            break;
        }
        if (!first)
            break;
    }
    call->words[0] = result;
    return 1;
}

static int driver_pstring_compare(ROMlib_carbon_ppc_frame* call, uint32 limit)
{
    Byte left, right;
    if (!driver_string_byte(call->words[0], 0, &left) || !driver_string_byte(call->words[1], 0, &right))
        return 0;
    const uint32 common = left < right ? left : right;
    const uint32 count = common < limit ? common : limit;
    int32 result = count == limit ? 0 : (left > right) - (left < right);
    for (uint32 index = 1; index <= count; ++index) {
        Byte first, second;
        if (!driver_string_byte(call->words[0], index, &first) || !driver_string_byte(call->words[1], index, &second))
            return 0;
        if (first != second) {
            result = (int8_t)first < (int8_t)second ? -1 : 1;
            break;
        }
    }
    call->words[0] = result;
    return 1;
}

static int carbon_driver_CStrCopy(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_copy(call, UINT32_MAX, false, false);
}

static int carbon_driver_PStrCopy(ROMlib_carbon_ppc_frame* call)
{
    return driver_pstring_copy(call, 255, false, false);
}

static int carbon_driver_CStrNCopy(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_copy(call, call->words[2], false, true);
}

static int carbon_driver_PStrNCopy(ROMlib_carbon_ppc_frame* call)
{
    /* Stock leaves the old length byte when zero characters are copied. */
    return driver_pstring_copy(call, call->words[2], false, true);
}

static int carbon_driver_CStrCat(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_copy(call, UINT32_MAX, true, false);
}

static int carbon_driver_PStrCat(ROMlib_carbon_ppc_frame* call)
{
    return driver_pstring_copy(call, 255, true, false);
}

static int carbon_driver_CStrNCat(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_copy(call, call->words[2], true, false);
}

static int carbon_driver_PStrNCat(ROMlib_carbon_ppc_frame* call)
{
    return driver_pstring_copy(call, call->words[2], true, false);
}

static int carbon_driver_PStrToCStr(ROMlib_carbon_ppc_frame* call)
{
    const uint32 source = call->words[1];
    Byte count;
    if (!driver_string_byte(source, 0, &count))
        return 0;
    const Byte* input = driver_string_span(source, count + 1U, false);
    Byte* output = driver_string_span(call->words[0], count + 1U, true);
    if (!input || !output)
        return 0;
    memmove(output, input + 1, count);
    output[count] = 0;
    return 1;
}

static int carbon_driver_CStrToPStr(ROMlib_carbon_ppc_frame* call)
{
    const uint32 source = call->words[1];
    uint32 count;
    if (!driver_cstring_length(source, UINT32_MAX, &count) || count == UINT32_MAX)
        return 0;
    if (count > 255)
        count = 255;
    const Byte* input = driver_string_span(source, count ? count : 1, false);
    Byte* output = driver_string_span(call->words[0], count + 1, true);
    if (!input || !output)
        return 0;
    memmove(output + 1, input, count);
    output[0] = (Byte)count;
    return 1;
}

static int carbon_driver_CStrCmp(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_compare(call, UINT32_MAX, false);
}

static int carbon_driver_PStrCmp(ROMlib_carbon_ppc_frame* call)
{
    return driver_pstring_compare(call, 256);
}

static int carbon_driver_CStrNCmp(ROMlib_carbon_ppc_frame* call)
{
    return driver_cstring_compare(call, call->words[2], true);
}

static int carbon_driver_PStrNCmp(ROMlib_carbon_ppc_frame* call)
{
    return driver_pstring_compare(call, call->words[2]);
}

static int carbon_driver_CStrLen(ROMlib_carbon_ppc_frame* call)
{
    uint32 count;
    if (!driver_cstring_length(call->words[0], UINT32_MAX, &count) || count == UINT32_MAX)
        return 0;
    call->words[0] = count;
    return 1;
}

static int carbon_driver_PStrLen(ROMlib_carbon_ppc_frame* call)
{
    Byte count;
    if (!driver_string_byte(call->words[0], 0, &count))
        return 0;
    call->words[0] = count;
    return 1;
}

#endif
