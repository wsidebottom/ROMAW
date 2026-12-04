/*+===================================================================
  File:      date_time_cache.h

  Summary:   System 9 international date cache initialization.

  Origin:    System 9 DateTimeUtils fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DATE_TIME_CACHE_H
#define ROMAW_CARBON_DATE_TIME_CACHE_H

static int carbon_date_cache_write_byte(uint32 address, Byte value)
{
    Byte* field = ROMlib_carbon_try_guest_memory(address, sizeof value, 1);
    if (!field)
        return 0;
    *field = value;
    return 1;
}

static int carbon_date_cache_fields(const ROMlib_carbon_reference* reference, uint32 output, uint32 source,
                                    uint32 space, uint32 table)
{
    if (table == 0) {
        const uint32 am[] = {source + 0x10, output + 0x16a, 4, 1, space};
        const uint32 pm[] = {source + 0xc, output + 0x17a, 4, 1, space};
        const uint32 suffix[] = {source + 0x15, output + 0x18a, 1, 1, space};
        Byte first, second, separator;
        return cfp_private(reference, 0x1efc, am, NELEM(am), NULL) &&
               cfp_private(reference, 0x1efc, pm, NELEM(pm), NULL) &&
               cfp_private(reference, 0x1efc, suffix, NELEM(suffix), NULL) &&
               toolbox_utils_read_byte(source + 0x14, &first) &&
               toolbox_utils_read_byte(source + 9, &second) &&
               toolbox_utils_read_byte(source + 7, &separator) &&
               carbon_date_cache_write_byte(output + 0x19a, first) &&
               carbon_date_cache_write_byte(output + 0x19b, second) &&
               carbon_date_cache_write_byte(output + 0x19e, separator);
    }

    Byte order, separator;
    if (!toolbox_utils_read_byte(source + 0x131, &order) ||
        !toolbox_utils_read_byte(source + 0x133, &separator))
        return 0;
    Byte mode = 1;
    if (order != UINT8_MAX) {
        int32 mode_bits = (int8)order;
        while ((mode_bits & 3) == 1 || (mode_bits & 3) == 2)
            mode_bits >>= 2;
        mode = (mode_bits & 3) == 3 ? 2 : 0;
    }
    const uint32 months[] = {output + 0xaa, source + 0x70, 12, space};
    const uint32 weekdays[] = {output + 0x3a, source, 7, space};
    return carbon_date_cache_write_byte(output + 0x19f, mode) &&
           carbon_date_cache_write_byte(output + 0x1a0, separator) &&
           cfp_private(reference, 0x2050, months, NELEM(months), NULL) &&
           cfp_private(reference, 0x2050, weekdays, NELEM(weekdays), NULL);
}

static int carbon_date_cache__InitDateCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("DateTimeUtils", "__InitDateCache", &reference))
        return 0;
    const uint32 output = call->words[0];
    if (reference.code_offset != 0x20cc || reference.code_size != 0x3520 || !reference.toc ||
        reference.toc_offset != 0xa0 || reference.toc_size != 0x1dc ||
        !ROMlib_carbon_try_guest_memory(output, 0x1e6, 1))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 script, spacing;
    if (!cfp_import(&reference, 0x3388, "InterfaceLib", "IntlScript", NULL, 0, &script))
        return 0;
    const uint32 variable[] = {script, 6};
    if (!cfp_import(&reference, 0x33a0, "InterfaceLib", "GetScriptVariable", variable, NELEM(variable), &spacing))
        return 0;
    Byte space = 0x20;
    if (spacing) {
        _Alignas(16) Byte character[256] = {0};
        const uint32 lookup[] = {script, 1, US_TO_SYN68K(character)};
        if (!cfp_private(&reference, 0x1e30, lookup, NELEM(lookup), &spacing))
            return 0;
        space = spacing ? character[1] : 0xa0;
    }

    _Alignas(16) uint32 seconds[2] = {0};
    const uint32 current = US_TO_SYN68K(&seconds[1]);
    uint32 date[] = {US_TO_SYN68K(seconds), output + 2};
    if (!cfp_import(&reference, 0x32c8, "InterfaceLib", "GetDateTime", &current, 1, NULL) ||
        !cfp_import(&reference, 0x3370, "InterfaceLib", "LongSecondsToDate", date, NELEM(date), NULL))
        return 0;
    seconds[0] = seconds[1] = 0;
    date[1] = output + 0x1e;
    if (!cfp_import(&reference, 0x3370, "InterfaceLib", "LongSecondsToDate", date, NELEM(date), NULL))
        return 0;

    for (uint32 table = 0; table < 2; ++table) {
        uint32 handle, status, source;
        if (!cfp_import(&reference, 0x33b8, "InterfaceLib", "GetIntlResource", &table, 1, &handle) ||
            !cfp_import(&reference, 0x33d0, "InterfaceLib", "ResError", NULL, 0, &status))
            return 0;
        if (status) {
            call->words[0] = (int16)status;
            return 1;
        }
        if (!handle || (table == 0 && !cfp_get(handle, &source)) ||
            !cfp_import(&reference, 0x33e8, "InterfaceLib", "HLock", &handle, 1, NULL))
            return 0;
        const int filled = (table == 0 || cfp_get(handle, &source)) && source &&
                           carbon_date_cache_fields(&reference, output, source, (int8)space, table);
        if (!cfp_import(&reference, 0x3400, "InterfaceLib", "HUnlock", &handle, 1, NULL) || !filled)
            return 0;
    }

    _Alignas(16) Byte tokens[32] = {0};
    if (!cfp_write(output + 0x1aa, US_TO_SYN68K(tokens)) || !cfp_write(output + 0x1ae, 2) ||
        !cfp_write(output + 0x1b2, 0) || !cfp_write(output + 0x1c2, 0))
        return 0;
    for (uint32 offset = 0x1c6; offset <= 0x1e0; offset += 2) {
        if (!toolbox_utils_write_half(output + offset, 0x7f))
            return 0;
    }
    const uint32 table = 4, tokenize = output + 0x1a2;
    uint32 handle, status;
    if (!cfp_import(&reference, 0x33b8, "InterfaceLib", "GetIntlResource", &table, 1, &handle) ||
        !cfp_write(output + 0x1e2, handle) || !cfp_write(tokenize, output + 0x19a) ||
        !cfp_write(output + 0x1a6, 2) ||
        !cfp_import(&reference, 0x3418, "InterfaceLib", "IntlTokenize", &tokenize, 1, &status))
        return 0;
    if (status) {
        call->words[0] = (uint32)-32768;
        return 1;
    }
    if (!toolbox_utils_write_half(output + 0x19a, ((uint16)tokens[0] << 8) | tokens[1]) ||
        !cfp_write(output + 0x1ae, 32) ||
        !toolbox_utils_write_half(output + 0x19c, ((uint16)tokens[14] << 8) | tokens[15]))
        return 0;
    call->words[0] = 0;
    return 1;
}

enum {
    carbon_date_token_size = 14,
    carbon_date_token_capacity = 32,
    carbon_date_token_white = 1,
    carbon_date_token_alpha = 4,
    carbon_date_token_numeric = 5,
    carbon_date_token_numeric_alt = 11,
};

typedef struct {
    _Alignas(16) Byte strings[300];
    _Alignas(16) Byte tokens[carbon_date_token_size * carbon_date_token_capacity];
    uint32 count;
} carbon_date_input;

static int carbon_date_parse_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("DateTimeUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3520 && reference->toc &&
        reference->toc_offset == 0xa0 && reference->toc_size == 0x1dc)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_date_tokenize(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                carbon_date_input* input)
{
    const uint32 text = call->words[0], length = call->words[1], cache = call->words[2], used = call->words[3];
    if (length && (!used || !cfp_write(used, 0)))
        return 0;
    if (!text || !length) {
        call->words[0] = (uint32)-0x7c00;
        return 2;
    }

    const uint32 block_address = cache + 0x1a2;
    uint32 status, capacity;
    if (!cache || !cfp_get(cache + 0x1ae, &capacity) || capacity > carbon_date_token_capacity)
        return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
    if (!cfp_write(block_address, text) || !cfp_write(cache + 0x1a6, length) ||
        !cfp_write(cache + 0x1aa, US_TO_SYN68K(input->tokens)) ||
        !cfp_write(cache + 0x1b6, US_TO_SYN68K(input->strings)) || !cfp_write(cache + 0x1ba, sizeof(input->strings)) ||
        !carbon_date_cache_write_byte(cache + 0x1c2, 0xff) ||
        !cfp_import(reference, 0x3418, "InterfaceLib", "IntlTokenize", &block_address, 1, &status))
        return 0;
    if (status) {
        call->words[0] = (uint32)-0x8000;
        return 2;
    }
    return cfp_get(cache + 0x1b2, &input->count) && input->count <= carbon_date_token_capacity;
}

static int carbon_date_numeric_token(uint32 token, int32* value)
{
    uint32 text;
    Byte digits;
    if (!cfp_get(token + 10, &text) || !text || !toolbox_utils_read_byte(text, &digits))
        return 0;
    const Byte* pascal_text = ROMlib_carbon_try_guest_memory(text, (uint32)digits + 1, 0);
    if (!pascal_text)
        return 0;
    uint32 number = digits ? 0 : 0x80000000u;
    for (unsigned digit = 1; digit <= digits; ++digit)
        number = 10u * number + pascal_text[digit] - '0';
    *value = (int32)number;
    return 1;
}

static int carbon_date_upper_token(const ROMlib_carbon_reference* reference, uint32 token, uint32* text, uint32* length)
{
    uint32 pascal_text, size, script;
    if (!cfp_get(token + 6, &size) || !cfp_get(token + 10, &pascal_text) || !pascal_text ||
        !cfp_import(reference, 0x3388, "InterfaceLib", "IntlScript", NULL, 0, &script))
        return 0;
    *text = pascal_text + 1;
    *length = (int16)size;
    const uint32 args[] = {*text, *length, script};
    return cfp_import(reference, 0x3430, "InterfaceLib", "UppercaseText", args, NELEM(args), NULL);
}

static int carbon_date_trailing_tokens(const Byte* tokens, uint32 count, uint32 last, uint32 excess, uint16* warnings)
{
    if (excess != UINT32_MAX && last >= excess)
        *warnings |= 0x10;
    for (uint32 i = last + 1; i < count; ++i) {
        uint16 kind;
        if (!toolbox_utils_read_half(US_TO_SYN68K(tokens + i * carbon_date_token_size), &kind))
            return 0;
        if (kind != carbon_date_token_white) {
            *warnings |= 2;
            break;
        }
    }
    return 1;
}

static int carbon_date_result_bytes(uint32 used, uint32 text, const Byte* tokens, uint32 last)
{
    const uint32 entry = US_TO_SYN68K(tokens + last * carbon_date_token_size);
    uint32 beginning, extent;
    return cfp_get(entry + 2, &beginning) && cfp_get(entry + 6, &extent) && cfp_write(used, beginning + extent - text);
}

static int carbon_date_parse_time_tokens(const ROMlib_carbon_reference* reference, uint32 cache, const Byte* tokens,
                                         uint32 count, int16 fields[3], uint32* last_token, uint16* warnings)
{
    uint16 primary_separator;
    if (!toolbox_utils_read_half(cache + 0x19a, &primary_separator))
        return 0;

    unsigned numbers = 0, separators = 0;
    int meridian = 0;
    uint16 expected_separator = 0;
    uint32 excess = UINT32_MAX;
    bool stopped = false;
    *last_token = UINT32_MAX;
    for (uint32 i = 0; i < count; ++i) {
        const uint32 token = US_TO_SYN68K(tokens + i * carbon_date_token_size);
        uint16 kind;
        if (!toolbox_utils_read_half(token, &kind))
            return 0;
        if ((int16)kind >= 16) {
            if (separators++)
                *warnings |= 0x20;
            if (!numbers)
                *warnings |= 0x10;
            else if (numbers == 1)
                expected_separator = kind;
            else if (expected_separator != kind)
                *warnings |= 0x44;
        }
        else if (kind == carbon_date_token_numeric || kind == carbon_date_token_numeric_alt) {
            if (!separators) {
                if (numbers == 1)
                    expected_separator = carbon_date_token_white;
                else if (numbers > 1 && expected_separator != carbon_date_token_white)
                    *warnings |= 0x44;
            }
            separators = 0;
            if (numbers < 3) {
                int32 value;
                if (!carbon_date_numeric_token(token, &value))
                    return 0;
                if (value < 0) {
                    stopped = true;
                    break;
                }
                fields[numbers++] = value;
                *last_token = i;
            }
            else if (excess == UINT32_MAX) {
                excess = i;
            }
        }
        else if (kind == carbon_date_token_alpha) {
            uint32 text, length, match;
            if (!carbon_date_upper_token(reference, token, &text, &length))
                return 0;
            const uint32 lookup[] = {text, length, 2, cache + 0x16a, 0xf, 3};
            if (!cfp_private(reference, 0x24b0, lookup, NELEM(lookup), &match))
                return 0;
            if ((int32)match > 0) {
                meridian = match == 1 ? -1 : match == 2 ? 1 : 0;
                if (separators)
                    *warnings |= 0x20;
                *last_token = i;
                break;
            }
            if (excess == UINT32_MAX)
                excess = i;
            separators = 0;
        }
    }
    if (stopped || !numbers) {
        if (!stopped)
            *warnings |= 0x8400;
        return 1;
    }

    if (!carbon_date_trailing_tokens(tokens, count, *last_token, excess, warnings))
        return 0;
    if (numbers > 1 && primary_separator != expected_separator)
        *warnings |= 4;
    if (meridian > 0 && fields[0] >= 12)
        fields[0] -= 12;
    else if (meridian < 0 && fields[0] < 12)
        fields[0] += 12;
    if (fields[0] == 24)
        fields[0] = 0;
    return 2;
}

static int carbon_date_cache__StringToTime(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_date_parse_reference("__StringToTime", 0x25f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 text = call->words[0], cache = call->words[2], used = call->words[3], result = call->words[4];
    carbon_date_input input = {0};
    const int tokenized = carbon_date_tokenize(&reference, call, &input);
    if (tokenized != 1)
        return tokenized == 2;
    uint32 status;
    int16 time[3] = {0};
    uint16 warnings = 0;
    uint32 last;
    const int parsed =
        carbon_date_parse_time_tokens(&reference, cache, input.tokens, input.count, time, &last, &warnings);
    if (parsed != 2) {
        call->words[0] = (int16)warnings;
        return parsed == 1;
    }

    _Alignas(16) uint16 date[14] = {0};
    const uint32 date_address = US_TO_SYN68K(date);
    uint16 weekday;
    if (!toolbox_utils_read_half(cache + 0x2c, &weekday) || !toolbox_utils_read_half(cache + 0x1e, &date[0]) ||
        !toolbox_utils_read_half(cache + 0x20, &date[1]) || !toolbox_utils_read_half(cache + 0x22, &date[2]) ||
        !toolbox_utils_read_half(cache + 0x24, &date[3]))
        return 0;
    for (unsigned i = 0; i < 4; ++i)
        date[i] = CW(date[i]);
    for (unsigned i = 0; i < NELEM(time); ++i)
        date[i + 4] = CW(time[i]);
    date[7] = CW(weekday);
    _Alignas(16) uint32 validated[2] = {0};
    const uint32 validate[] = {date_address, 0x70, US_TO_SYN68K(validated)};
    if (!cfp_import(&reference, 0x3448, "InterfaceLib", "ValidDate", validate, NELEM(validate), &status))
        return 0;
    if (status != UINT32_MAX) {
        call->words[0] = (int16)(warnings | 0x8800);
        return 1;
    }

    for (unsigned i = 0; i < NELEM(time); ++i) {
        if (!toolbox_utils_write_half(result + 8 + 2 * i, CW(date[i + 4])))
            return 0;
    }
    call->words[0] = (int16)warnings;
    return carbon_date_result_bytes(used, text, input.tokens, last);
}

static int carbon_date_parse_date_tokens(const ROMlib_carbon_reference* reference, uint32 cache,
                                         const carbon_date_input* input, int16 fields[3], unsigned* numbers,
                                         int* month_slot, uint16* weekday, uint32* last_token, uint16* warnings)
{
    uint16 primary_separator;
    Byte match_length;
    if (!toolbox_utils_read_half(cache + 0x19c, &primary_separator) ||
        !toolbox_utils_read_byte(cache + 0x1a0, &match_length))
        return 0;

    unsigned separators = 0;
    uint16 expected_separator = 0;
    uint32 excess = UINT32_MAX;
    for (uint32 i = 0; i < input->count; ++i) {
        const uint32 token = US_TO_SYN68K(input->tokens + i * carbon_date_token_size);
        uint16 kind;
        if (!toolbox_utils_read_half(token, &kind))
            return 0;
        if ((int16)kind >= 16) {
            if (separators++)
                *warnings |= 0x20;
            if (*numbers == 0) {
                if (primary_separator != kind)
                    *warnings |= 4;
            }
            else if (*numbers == 1) {
                expected_separator = kind;
            }
            else if (expected_separator != kind) {
                *warnings |= 0x44;
            }
        }
        else if (kind == carbon_date_token_numeric || kind == carbon_date_token_numeric_alt) {
            if (!separators) {
                if (*numbers == 1)
                    expected_separator = carbon_date_token_white;
                else if (*numbers > 1 && expected_separator != carbon_date_token_white)
                    *warnings |= 0x44;
            }
            separators = 0;
            if (*numbers < 3) {
                int32 value;
                if (!carbon_date_numeric_token(token, &value))
                    return 0;
                if (value < 0)
                    return 1;
                fields[(*numbers)++] = value;
                *last_token = i;
            }
            else if (excess == UINT32_MAX) {
                excess = i;
            }
        }
        else if (kind == carbon_date_token_alpha) {
            separators = 0;
            uint32 text, length, found = 0;
            const unsigned limit = *month_slot < 0 ? 19 : *weekday ? 0 : 7;
            if (!carbon_date_upper_token(reference, token, &text, &length))
                return 0;
            const uint32 names[] = {text, length, (uint32)(int8)match_length, cache + 0x3a, 0xf, limit};
            if (limit && !cfp_private(reference, 0x24b0, names, NELEM(names), &found))
                return 0;

            if ((int32)found > 7 && *numbers < 3) {
                *month_slot = *numbers;
                fields[(*numbers)++] = found - 7;
                *last_token = i;
            }
            else if ((int32)found > 0 && found <= 7 && !*weekday) {
                *weekday = found;
                if (*numbers)
                    *warnings |= 8;
                *last_token = i;
            }
            else if (excess == UINT32_MAX) {
                excess = i;
            }
        }
        if (*numbers == 3 && *weekday)
            break;
    }
    if (*numbers == 0) {
        *warnings |= 0x8400;
        return 1;
    }
    if (!carbon_date_trailing_tokens(input->tokens, input->count, *last_token, excess, warnings))
        return 0;
    if (*month_slot < 0 && *numbers > 1 && primary_separator != expected_separator)
        *warnings |= 4;
    return 2;
}

static int carbon_date_cache__StringToDate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_date_parse_reference("__StringToDate", 0x29e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 text = call->words[0], cache = call->words[2], output = call->words[4];
    uint32 order_table;
    if (!cfp_get(toc - 8, &order_table) || !order_table)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    carbon_date_input input = {0};
    const int tokenized = carbon_date_tokenize(&reference, call, &input);
    if (tokenized != 1)
        return tokenized == 2;

    int16 fields[3] = {0};
    unsigned numbers = 0;
    int month_slot = -1;
    uint32 last;
    uint16 weekday = 0, warnings = 0;
    const int parsed = carbon_date_parse_date_tokens(&reference, cache, &input, fields, &numbers, &month_slot, &weekday,
                                                     &last, &warnings);
    if (parsed != 2) {
        call->words[0] = (int16)warnings;
        return parsed == 1;
    }

    Byte ordering;
    if (!toolbox_utils_read_byte(cache + (month_slot < 0 ? 0x19e : 0x19f), &ordering) || ordering > 5)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (month_slot >= 0) {
        warnings = (warnings | 1) & 0xffb3;
        if (numbers == 1)
            fields[numbers++] = 1;
        if (!toolbox_utils_read_byte(toc + 0x148 + 6 * month_slot + ordering, &ordering) || ordering > 5)
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }

    _Alignas(16) uint16 date[14] = {0};
    for (unsigned i = 0; i < 7; ++i) {
        if (!toolbox_utils_read_half(cache + 2 + 2 * i, &date[i]))
            return 0;
    }
    const uint32 order = order_table + (numbers - 1) * 24 + ordering * 4;
    for (unsigned i = 0; i < 3; ++i) {
        Byte position;
        if (!toolbox_utils_read_byte(order + i, &position))
            return 0;
        if ((int8)position >= 0) {
            if (position >= numbers)
                return ROMlib_carbon_invoke_frame(reference.function, call);
            date[1 + i] = fields[position];
        }
    }
    if (numbers == 3) {
        uint16 earliest, current;
        if (!toolbox_utils_read_half(cache + 0x20, &earliest) || !toolbox_utils_read_half(cache + 4, &current))
            return 0;
        int year = (int16)date[1];
        if (year < (int16)earliest) {
            if (year >= 1000)
                return ROMlib_carbon_invoke_frame(reference.function, call);
            int modulus = 1000;
            if (year < 100) {
                const int end = (int16)current % 100;
                if (end > 90 && year <= 10)
                    year += 100;
                else if (end <= 10 && year > 90)
                    year -= 100;
                modulus = 100;
            }
            date[1] = ((int16)current / modulus) * modulus + year;
        }
    }

    date[7] = weekday;
    for (unsigned i = 0; i <= 7; ++i)
        date[i] = CW(date[i]);
    _Alignas(16) uint32 seconds[2] = {0};
    const uint32 validate[] = {US_TO_SYN68K(date), weekday ? 0x8e : 0xe, US_TO_SYN68K(seconds)};
    uint32 status;
    if (!cfp_import(&reference, 0x3448, "InterfaceLib", "ValidDate", validate, NELEM(validate), &status))
        return 0;
    if (status != UINT32_MAX) {
        call->words[0] = (int16)(warnings | 0x8800);
        return 1;
    }
    for (unsigned i = 0; i < 4; ++i) {
        if (!toolbox_utils_write_half(output + 2 * i, CW(date[i])))
            return 0;
    }
    if (!toolbox_utils_write_half(output + 0xe, CW(date[7])))
        return 0;
    call->words[0] = (int16)warnings;
    return carbon_date_result_bytes(call->words[3], text, input.tokens, last);
}

enum {
    carbon_toggle_ok = 1,
    carbon_toggle_bad_field = 2,
    carbon_toggle_bad_delta = 3,
    carbon_toggle_bad_char = 4,
    carbon_toggle_bad_date = 5,
    carbon_toggle_bad_number = 6,
    carbon_toggle_out_of_range = 7,
};

enum {
    carbon_toggle_year = 1,
    carbon_toggle_hour = 4,
    carbon_toggle_second = 6,
    carbon_toggle_pm = 10,
};

static int carbon_toggle_return(ROMlib_carbon_ppc_frame* call, uint32 status)
{
    call->words[0] = status;
    return 1;
}

static int carbon_toggle_validate(const ROMlib_carbon_reference* reference, uint16 date[14], uint32 flags,
                                  uint32 output[2], int32* status)
{
    const uint32 args[] = {US_TO_SYN68K(date), flags, US_TO_SYN68K(output)};
    uint32 result;
    if (!cfp_import(reference, 0x3448, "InterfaceLib", "ValidDate", args, NELEM(args), &result))
        return 0;
    *status = (int16)result;
    return 1;
}

static int carbon_toggle_save(ROMlib_carbon_ppc_frame* call, void* time, const uint32 result[2])
{
    memcpy(time, result, 2 * sizeof *result);
    return carbon_toggle_return(call, carbon_toggle_ok);
}

static int carbon_toggle_century(const uint32 time[2])
{
    const uint32 low = CL(time[1]);
    if ((int32)CL(time[0]) < 0 || (!time[0] && low < 0x1e187e00u))
        return 100;
    if (time[0] || low > 0xda319179u)
        return -100;
    return 0;
}

static int carbon_toggle_display_hour(int hour, uint32 flags)
{
    if (hour > 12 || (hour == 12 && (flags & 0x20000000u)))
        return hour - 12;
    if (!hour && !(flags & 0x20000000u))
        return 12;
    return hour;
}

static int carbon_toggle_clock_hour(int hour, bool afternoon, uint32 flags)
{
    const bool zero_based = (flags & 0x20000000u) != 0;
    if (hour > 12 || (hour == 12 && zero_based) || (!hour && !zero_based))
        return -1;
    if (hour == 12)
        return afternoon ? 12 : 0;
    return afternoon ? hour + 12 : hour;
}

static int carbon_toggle_digit(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call, uint16 date[14],
                               void* time, uint32 flags, int field, int digit)
{
    const bool edit_twelve_hour = field == carbon_toggle_hour && (flags & 0x40000000u);
    int value = (int16)CW(date[field]);
    if (edit_twelve_hour)
        value = carbon_toggle_display_hour(value, flags);
    const int leading = value / 100 * 100;
    value %= 100;
    if (value < 0)
        digit = -digit;
    uint32 seconds[2] = {0};
    for (;;) {
        value = (value * 10) % 100;
        int candidate = leading + value + digit;
        if (edit_twelve_hour)
            candidate = carbon_toggle_clock_hour(candidate, date[carbon_toggle_pm] != 0, flags);
        date[field] = CW(candidate);
        int32 status;
        if (!carbon_toggle_validate(reference, date, flags, seconds, &status))
            return 0;
        if (status == -1)
            return carbon_toggle_save(call, time, seconds);

        if (field == carbon_toggle_year && (flags & 0x88000000u) == 0x88000000u) {
            const int base_century = carbon_toggle_century(seconds);
            if (base_century) {
                date[field] = CW(candidate + base_century);
                if (!carbon_toggle_validate(reference, date, flags, seconds, &status))
                    return 0;
                if (status == -1)
                    return carbon_toggle_save(call, time, seconds);
            }
        }
        if (!value) {
            if (!digit)
                return carbon_toggle_return(call, carbon_toggle_bad_number);
            value = digit;
            digit = 0;
        }
    }
}

static int carbon_toggle_step(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call, uint16 date[14],
                              void* time, uint32 flags, int field, int delta)
{
    uint16 saved[14];
    memcpy(saved, date, sizeof saved);
    uint32 seconds[2] = {0};
    date[field] = CW((int16)CW(date[field]) + delta);
    int32 status;
    if (!carbon_toggle_validate(reference, date, flags, seconds, &status))
        return 0;
    if (status == -1)
        return carbon_toggle_save(call, time, seconds);

    const uint32 toc = US_TO_SYN68K(reference->toc);
    const int invalid = status == carbon_toggle_pm ? carbon_toggle_hour : status;
    if (invalid > field && invalid < 14) {
        uint16 attempts;
        if (!toolbox_utils_read_half(toc + 0xb8 + 2 * invalid, &attempts))
            return 0;
        for (unsigned i = 0; i <= attempts; ++i) {
            date[invalid] = CW((int16)CW(date[invalid]) - 1);
            if (!carbon_toggle_validate(reference, date, flags, seconds, &status))
                return 0;
            if (status == -1)
                return carbon_toggle_save(call, time, seconds);
        }
    }

    memcpy(date, saved, sizeof saved);
    uint16 span;
    if (!toolbox_utils_read_half(toc + 0xb8 + 2 * field, &span))
        return 0;
    int value = (int16)CW(date[field]) - delta * span;
    for (unsigned i = 0; i <= span; ++i) {
        value = (int16)(value + delta);
        date[field] = CW(value);
        if (!carbon_toggle_validate(reference, date, flags, seconds, &status))
            return 0;
        if (status == -1)
            return carbon_toggle_save(call, time, seconds);
    }
    return carbon_toggle_return(call, carbon_toggle_bad_date);
}

static int carbon_date_cache__ToggleDate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("DateTimeUtils", "__ToggleDate", &reference))
        return 0;
    const uint32 address = call->words[0];
    void* time = address ? ROMlib_carbon_try_guest_memory(address, 8, 1) : NULL;
    const TogglePB* parameters =
        call->words[4] ? ROMlib_carbon_try_guest_memory(call->words[4], sizeof(TogglePB), 0) : NULL;
    if (reference.code_offset != 0x13c || reference.code_size != 0x3520 || !reference.toc ||
        reference.toc_offset != 0xa0 || reference.toc_size != 0x1dc || !time || !parameters)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 flags = CL(parameters->togFlags) & 0xffff007fu;
    if (flags & 0x10000000u)
        flags |= 0x0400;
    uint16 date[14] = {0};
    const uint32 decode[] = {address, US_TO_SYN68K(date)};
    if (!cfp_import(&reference, 0x3370, "InterfaceLib", "LongSecondsToDate", decode, NELEM(decode), NULL))
        return 0;
    if ((int16)CW(date[0]) < 0)
        return carbon_toggle_return(call, carbon_toggle_bad_date);
    if (flags & 0x80000000u) {
        uint32 prior[2];
        memcpy(prior, time, sizeof prior);
        if (prior[0])
            return carbon_toggle_return(call, carbon_toggle_out_of_range);
        if (flags & 0x08000000u)
            date[carbon_toggle_year] = CW((int16)CW(date[carbon_toggle_year]) + carbon_toggle_century(prior));
    }

    const int field = (int8)call->words[1], delta = (int8)call->words[2];
    if (delta < -1 || delta > 1)
        return carbon_toggle_return(call, carbon_toggle_bad_delta);
    if ((field < carbon_toggle_year || field > carbon_toggle_second) && field != carbon_toggle_pm)
        return carbon_toggle_return(call, carbon_toggle_bad_field);
    if (delta && field != carbon_toggle_pm)
        return carbon_toggle_step(&reference, call, date, time, flags, field, delta);

    uint16 character = CW(call->words[3]);
    if (!delta) {
        const uint32 upper[] = {US_TO_SYN68K(&character), sizeof character};
        if (!cfp_import(&reference, 0x3478, "InterfaceLib", "UpperText", upper, NELEM(upper), NULL))
            return 0;
        if (!character)
            return carbon_toggle_return(call, carbon_toggle_bad_char);
    }
    const uint16 key = CW(character);
    const int hour = (int16)CW(date[carbon_toggle_hour]);
    const Byte* toggle_keys =
        (const Byte*)parameters + (hour < 12 ? offsetof(TogglePB, pmChars) : offsetof(TogglePB, amChars));
    if (field == carbon_toggle_pm && (delta || memchr(toggle_keys, (Byte)key, 4))) {
        date[carbon_toggle_hour] = CW(hour < 12 ? hour + 12 : hour - 12);
        const uint32 encode[] = {US_TO_SYN68K(date), address};
        if (!cfp_import(&reference, 0x3460, "InterfaceLib", "LongDateToSeconds", encode, NELEM(encode), NULL))
            return 0;
        return carbon_toggle_return(call, carbon_toggle_ok);
    }
    const Byte ascii = key & 0x7f;
    if (key > UINT8_MAX || ascii < '0' || ascii > '9')
        return carbon_toggle_return(call, carbon_toggle_bad_number);
    return carbon_toggle_digit(&reference, call, date, time, flags, field, ascii - '0');
}

#endif
