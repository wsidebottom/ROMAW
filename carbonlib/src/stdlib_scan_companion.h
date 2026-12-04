/*+===================================================================
  File:      stdlib_scan_companion.h

  Summary:   Native StdCLib stream and string scanning.

  Origin:    System 9 StdCLib scanner and PowerPC parameter area.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_STDLIB_SCAN_COMPANION_H
#define ROMAW_CARBON_STDLIB_SCAN_COMPANION_H

#include <math.h>

typedef struct {
    uint32 width;
    uint8 conversion;
    uint8 storage;
    bool suppress;
    bool inverted_set;
    Byte members[256];
} stdlib_scan_field;

typedef struct {
    const ROMlib_carbon_reference* reference;
    const Byte* classification;
    uint32 stream;
    uint32 string;
    uint32 consumed;
    bool failed;
} stdlib_scan_input;

static bool stdlib_scan_format_byte(uint32* cursor, Byte* byte)
{
    if (*cursor == UINT32_MAX || !toolbox_utils_read_byte(*cursor, byte))
        return false;
    ++*cursor;
    return true;
}

static bool stdlib_scan_parse_field(uint32* format, stdlib_scan_field* field)
{
    *field = (stdlib_scan_field){.storage = 4};
    Byte code;
    if (!stdlib_scan_format_byte(format, &code))
        return false;
    if (code == '*') {
        field->suppress = true;
        if (!stdlib_scan_format_byte(format, &code))
            return false;
    }

    while (code >= '0' && code <= '9') {
        const uint32 digit = code - '0';
        if (field->width > ((uint32)INT32_MAX - digit) / 10)
            return false;
        field->width = field->width * 10 + digit;
        if (!stdlib_scan_format_byte(format, &code))
            return false;
    }
    Byte modifier = 0;
    if (code == 'h' || code == 'l' || code == 'L') {
        modifier = code;
        field->storage = code == 'h' ? 2 : code == 'l' ? 4 : 16;
        if (!stdlib_scan_format_byte(format, &code))
            return false;
        if (modifier == 'l' && code == 'l') {
            modifier = 0xff;
            field->storage = 8;
            if (!stdlib_scan_format_byte(format, &code))
                return false;
        }
    }
    if (code >= 'A' && code <= 'Z' && code != 'P')
        code += 'a' - 'A';
    field->conversion = code;
    if (!code || !strchr("diouxpncs[efg", code))
        return false;
    if (strchr("efg", code)) {
        if (modifier && modifier != 'l' && modifier != 'L')
            return false;
        field->storage = modifier == 'L' ? 16 : modifier == 'l' ? 8 : 4;
    }
    else if (modifier == 'L' || (modifier && strchr("cs[", code))) {
        return false;
    }
    if (!field->width)
        field->width = code == 'c' ? 1 : INT32_MAX;
    if (code != '[')
        return true;

    Byte specifier;
    if (!stdlib_scan_format_byte(format, &specifier))
        return false;
    if (specifier == '^') {
        field->inverted_set = true;
        if (!stdlib_scan_format_byte(format, &specifier))
            return false;
    }
    if (specifier == ']' || specifier == '-') {
        field->members[specifier] = 1;
        if (!stdlib_scan_format_byte(format, &specifier))
            return false;
    }
    Byte previous = 0;
    while (specifier && specifier != ']') {
        if (specifier == '-' && previous) {
            Byte end;
            if (!stdlib_scan_format_byte(format, &end))
                return false;
            if (end && end != ']' && end >= previous) {
                for (unsigned value = previous; value <= end; ++value)
                    field->members[value] = 1;
                previous = end;
            }
            else {
                field->members['-'] = 1;
                if (end == ']')
                    return true;
                if (!end)
                    return false;
                field->members[end] = 1;
                previous = end;
            }
        }
        else {
            field->members[specifier] = 1;
            previous = specifier;
        }
        if (!stdlib_scan_format_byte(format, &specifier))
            return false;
    }
    return specifier == ']';
}

static bool stdlib_scan_supported_format(uint32 format)
{
    Byte byte;
    while (stdlib_scan_format_byte(&format, &byte)) {
        if (!byte)
            return true;
        if (byte != '%')
            continue;
        if (!toolbox_utils_read_byte(format, &byte))
            return false;
        if (byte == '%') {
            if (format == UINT32_MAX)
                return false;
            ++format;
            continue;
        }
        stdlib_scan_field field;
        if (!stdlib_scan_parse_field(&format, &field))
            return false;
    }
    return false;
}

static int stdlib_scan_read(stdlib_scan_input* input)
{
    uint32 byte;
    if (input->stream) {
        if (!stdlib_companion_stream_read_byte(input->reference, input->stream, &byte)) {
            input->failed = true;
            return EOF;
        }
        if (byte == UINT32_MAX)
            return EOF;
    }
    else {
        Byte character;
        if (input->string > UINT32_MAX - input->consumed ||
            !toolbox_utils_read_byte(input->string + input->consumed, &character)) {
            input->failed = true;
            return EOF;
        }
        if (!character)
            return EOF;
        byte = character;
    }
    ++input->consumed;
    return (int)byte;
}

static bool stdlib_scan_push_back(stdlib_scan_input* input, int byte)
{
    if (byte == EOF)
        return !input->failed;
    if (input->stream) {
        const uint32 args[] = {(uint32)byte, input->stream};
        uint32 result;
        if (!cfp_private(input->reference, 0x149f4, args, NELEM(args), &result) || result == UINT32_MAX)
            return false;
    }
    --input->consumed;
    return true;
}

static int stdlib_scan_nonspace(stdlib_scan_input* input)
{
    int byte;
    do {
        byte = stdlib_scan_read(input);
    } while (byte != EOF && (input->classification[byte] & 8));
    return byte;
}

static bool stdlib_scan_write_value(uint32 address, unsigned size, uint64_t value)
{
    if (!ROMlib_carbon_try_guest_memory(address, size, 1))
        return false;
    if (size == 2)
        return toolbox_utils_write_half(address, value);
    if (size == 8)
        return cfp_write(address, value >> 32) && cfp_write(address + 4, value);
    return cfp_write(address, value);
}

static int stdlib_scan_digit(int byte)
{
    if (byte >= '0' && byte <= '9')
        return byte - '0';
    if (byte >= 'A' && byte <= 'F')
        return byte - 'A' + 10;
    if (byte >= 'a' && byte <= 'f')
        return byte - 'a' + 10;
    return 16;
}

static int stdlib_scan_number(stdlib_scan_input* input, const stdlib_scan_field* field, uint32 destination)
{
    uint32 left = field->width;
    int byte = stdlib_scan_nonspace(input);
    if (byte == EOF)
        return input->failed ? -2 : -1;
    const bool negative = byte == '-';
    if (negative || byte == '+') {
        if (!--left)
            return 0;
        byte = stdlib_scan_read(input);
    }
    unsigned base = field->conversion == 'o' ? 8 : strchr("xp", field->conversion) ? 16 : 10;
    unsigned digits = 0;
    uint64_t value = 0;
    if (byte == '0' && (base == 16 || field->conversion == 'i')) {
        digits = 1;
        if (field->conversion == 'i')
            base = 8;
        if (--left) {
            byte = stdlib_scan_read(input);
            if (byte == 'x' || byte == 'X') {
                base = 16;
                digits = 0;
                if (--left)
                    byte = stdlib_scan_read(input);
            }
        }
    }
    while (left) {
        const unsigned digit = stdlib_scan_digit(byte);
        if (digit >= base) {
            if (!stdlib_scan_push_back(input, byte))
                return -2;
            break;
        }
        value = value * base + digit;
        ++digits;
        if (--left)
            byte = stdlib_scan_read(input);
    }
    if (!digits)
        return 0;
    if (!destination)
        return 1;
    return stdlib_scan_write_value(destination, field->storage, negative ? 0u - value : value) ? 1 : -2;
}

static int stdlib_scan_decimal(stdlib_scan_input* input, const stdlib_scan_field* field, uint32 destination,
                               ROMlib_carbon_ppc_frame* call)
{
    int byte = stdlib_scan_nonspace(input);
    if (byte == EOF)
        return input->failed ? -2 : -1;

    char prefix[80];
    unsigned char decimal[ROMLIB_PPC_DECIMAL_SIZE];
    const uint32 width = MIN(field->width, sizeof(prefix));
    int accepted = 0;
    int valid = 0;
    for (uint32 i = 0; i < width; ++i) {
        prefix[i] = byte == EOF ? (char)0xff : (char)byte;
        accepted = 0;
        if (!ROMlib_ppc_str2dec(prefix, i + 1, &accepted, decimal, &valid))
            return -2;
        if (!valid || byte == EOF) {
            if (!stdlib_scan_push_back(input, byte))
                return -2;
            break;
        }
        if (i + 1 < width)
            byte = stdlib_scan_read(input);
    }
    if (!accepted || (valid && field->width > sizeof(prefix)))
        return 0;
    if (!destination)
        return 1;

    if (!ROMlib_carbon_try_guest_memory(destination, field->storage, 1))
        return -2;
    double binary;
    if (field->storage != 16 && !ROMlib_ppc_dec2num(decimal, &binary))
        return -2;
    if (field->storage == 8) {
        uint64_t bits;
        memcpy(&bits, &binary, sizeof(bits));
        return stdlib_scan_write_value(destination, 8, bits) ? 1 : -2;
    }
    ROMlib_carbon_ppc_frame conversion = {.fpscr = call->fpscr};
    if (field->storage == 16) {
        if (!ROMlib_carbon_math_dec_to_binary(&conversion, decimal, 0) ||
            !stdlib_scan_write_value(destination, 8, conversion.floating[0]) ||
            !stdlib_scan_write_value(destination + 8, 8, conversion.floating[1]))
            return -2;
        call->fpscr = conversion.fpscr;
        return 1;
    }

    if (fabs(binary) <= 0x1p-126) {
        if (!ROMlib_carbon_math_dec_to_binary(&conversion, decimal, 1))
            return -2;
        memcpy(&binary, &conversion.floating[0], sizeof(binary));
        call->fpscr = conversion.fpscr;
    }
    const float value = (float)binary;
    uint32 bits;
    memcpy(&bits, &value, sizeof(bits));
    return cfp_write(destination, bits) ? 1 : -2;
}

static int stdlib_scan_bytes(stdlib_scan_input* input, const stdlib_scan_field* field, uint32 destination)
{
    const bool chars = field->conversion == 'c';
    const bool set = field->conversion == '[';
    int byte = chars || set ? stdlib_scan_read(input) : stdlib_scan_nonspace(input);
    uint32 length = 0;
    while (length < field->width && byte != EOF) {
        const bool allowed =
            chars || (set ? (field->members[byte] != 0) != field->inverted_set : !(input->classification[byte] & 8));
        if (!allowed) {
            if (!stdlib_scan_push_back(input, byte))
                return -2;
            break;
        }
        if (destination) {
            Byte* output =
                length <= UINT32_MAX - destination ? ROMlib_carbon_try_guest_memory(destination + length, 1, 1) : NULL;
            if (!output)
                return -2;
            *output = byte;
        }
        if (++length < field->width)
            byte = stdlib_scan_read(input);
    }
    if (input->failed)
        return -2;
    if (!length)
        return byte == EOF ? -1 : 0;
    if (!chars && destination) {
        Byte* end =
            length <= UINT32_MAX - destination ? ROMlib_carbon_try_guest_memory(destination + length, 1, 1) : NULL;
        if (!end)
            return -2;
        *end = 0;
    }
    return 1;
}

static int stdlib_scan_companion(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool from_string,
                                 bool from_stdin, bool from_list)
{
    ROMlib_carbon_reference reference;
    const int disposition = stdlib_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 format = call->words[from_stdin ? 0 : 1];
    const uint32 string = from_string ? call->words[0] : 0;
    uint32 stream = from_string ? 0 : call->words[0], type_slot, classification;
    if (!format || !stdlib_scan_supported_format(format) || !cfp_get(toc - 0x1cc, &type_slot) || !type_slot ||
        !cfp_get(type_slot, &classification) || !classification || (from_stdin && !cfp_get(toc - 0x1e0, &stream)) ||
        (!stream && !string))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const Byte* types = ROMlib_carbon_try_guest_memory(classification, 256, 0);
    if (!types || (stream && !ROMlib_carbon_try_guest_memory(stream, 0x16, 1)))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    stdlib_scan_input input = {.reference = &reference, .classification = types, .stream = stream, .string = string};
    uint32 arg = from_stdin ? 1 : 2, list = from_list ? call->words[2] : 0;
    uint32 assignments = 0;
    bool converted = false;
    Byte literal;
    for (;;) {
        if (!stdlib_scan_format_byte(&format, &literal))
            return 0;
        if (!literal)
            break;
        if (types[literal] & 8) {
            const int next = stdlib_scan_nonspace(&input);
            if (!stdlib_scan_push_back(&input, next))
                return 0;
            continue;
        }
        Byte next;
        if (literal != '%' || (toolbox_utils_read_byte(format, &next) && next == '%')) {
            if (literal == '%')
                ++format;
            const int byte = stdlib_scan_read(&input);
            if (literal != byte) {
                if (!stdlib_scan_push_back(&input, byte))
                    return 0;
                if (byte == EOF && !converted)
                    assignments = UINT32_MAX;
                break;
            }
            continue;
        }

        stdlib_scan_field field;
        if (!stdlib_scan_parse_field(&format, &field))
            return 0;
        uint32 destination = 0;
        if (!field.suppress) {
            if (from_list) {
                if (!list || list > UINT32_MAX - 7)
                    return 0;
                list = (list + 3) & ~3u;
                if (!cfp_get(list, &destination))
                    return 0;
                list += 4;
            }
            else if (!ROMlib_carbon_frame_word(call, arg++, &destination)) {
                return 0;
            }
            if (!destination)
                return 0;
        }

        if (field.conversion == 'n') {
            if (destination && !stdlib_scan_write_value(destination, MIN(field.storage, 4), input.consumed))
                return 0;
            continue;
        }
        int status;
        if (strchr("cs[", field.conversion))
            status = stdlib_scan_bytes(&input, &field, destination);
        else if (strchr("efg", field.conversion))
            status = stdlib_scan_decimal(&input, &field, destination, call);
        else
            status = stdlib_scan_number(&input, &field, destination);
        if (status == -2)
            return 0;
        if (status <= 0) {
            if (status == -1 && !converted)
                assignments = UINT32_MAX;
            break;
        }
        converted = true;
        if (!field.suppress)
            ++assignments;
    }
    call->words[0] = assignments;
    return 1;
}

static int carbon_std_scanf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_scan_companion(call, "scanf", 0x93b8, false, true, false);
}

static int carbon_std_fscanf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_scan_companion(call, "fscanf", 0x9408, false, false, false);
}

static int carbon_std_sscanf(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_scan_companion(call, "sscanf", 0x9450, true, false, false);
}

static int carbon_std__doscan(ROMlib_carbon_ppc_frame* call)
{
    return stdlib_scan_companion(call, "_doscan", 0x956c, false, false, true);
}

#endif
