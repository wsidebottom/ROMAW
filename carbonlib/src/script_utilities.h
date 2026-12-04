/*+===================================================================
  File:      script_utilities.h

  Summary:   Implements Script Manager utilities with PowerPC callbacks and records.

  Classes:   None.

  Functions: Private CarbonLib frame adapters.

  Origin:    CarbonLib 1.4 exports, Mac OS 9.2 ScriptUtils and Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMLIB_CARBON_SCRIPT_UTILITIES_H
#define ROMLIB_CARBON_SCRIPT_UTILITIES_H

#include "rsys/osevent.h"
#include "rsys/osutil.h"

static int carbon_IsShowContextualMenuClick(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    const EventRecord* event =
        address ? ROMlib_carbon_try_guest_memory(address, sizeof *event, false) : NULL;
    const uint16_t modifiers = ControlKey | optionKey | shiftKey | cmdKey;
    call->words[0] = event && CW(event->what) == mouseDown && (CW(event->modifiers) & modifiers) == ControlKey;
    return 1;
}

static int carbon_IsCmdChar(ROMlib_carbon_ppc_frame* call)
{
    const EventRecord* event = ROMlib_carbon_guest_memory(call->words[0], sizeof *event, 0);
    if (!event)
        return 0;
    const Ptr keyboard = ROMlib_kchr_ptr();
    const int16_t expected = (int16_t)call->words[1];
    const uint16_t key = (CL(event->message) >> 8) & 0xff;
    const uint16_t original = key | (CW(event->modifiers) & 0xff00);
    const uint16_t without_command = original & ~cmdKey;
    const uint16_t without_shift = without_command ^ shiftKey;
    const uint16_t variants[] = {original, without_command, without_shift, without_shift | cmdKey};
    call->words[0] = false;
    for (unsigned i = 0; keyboard && i < NELEM(variants); ++i) {
        LONGINT state = 0;
        if ((int8_t)C_KeyTrans(keyboard, variants[i], &state) == expected) {
            call->words[0] = true;
            break;
        }
    }
    return 1;
}

static void script_reverse_order(uint16_t* order, unsigned first, unsigned last)
{
    while (first < last) {
        uint16_t swap = order[first];
        order[first++] = order[last];
        order[last--] = swap;
    }
}

static int carbon_GetFormatOrder(ROMlib_carbon_ppc_frame* call)
{
    const int first = (int16_t)call->words[1], last = (int16_t)call->words[2];
    if (first < 0 || last < first)
        return 1;
    const unsigned count = last - first + 1;
    const uint32_t procedure = call->words[4], context = call->words[5];
    const bool right = (uint8_t)call->words[3] != 0;
    uint16_t* order = ROMlib_carbon_guest_memory(call->words[0], count * sizeof *order, 1);
    if (!order)
        return 0;
    int run = -1;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned index = right ? count - 1 - i : i;
        order[index] = CW(first + i);
        uint32_t direction = right;
        const ROMlib_carbon_ppc_frame arguments = {.words = {first + i, context}};
        if (procedure && !ROMlib_carbon_invoke_pascal(procedure, 0x390, &arguments, &direction))
            return 0;
        if (((uint8_t)direction != 0) != right) {
            if (run < 0)
                run = i;
        }
        else if (run >= 0) {
            script_reverse_order(order, right ? count - i : (unsigned)run, right ? count - 1 - run : i - 1);
            run = -1;
        }
    }
    if (run >= 0)
        script_reverse_order(order, right ? 0 : (unsigned)run, right ? count - 1 - run : count - 1);
    return 1;
}

enum {
    carbon_date_standard_fields = 0x7f,
    carbon_date_valid_fields = -1,
};

static const uint32_t carbon_date_small_range = UINT32_C(0x80000000);

static int carbon_date_invalid_field(const int fields[7])
{
    static const uint8_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const int year = fields[1], month = fields[2];
    const bool leap = year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
    const bool valid_month = month >= 1 && month <= 12;
    const bool invalid[] = {
        fields[0] != 0 && fields[0] != -1,
        year <= 0 || year > (fields[0] == -1 ? 30081 : 29940),
        !valid_month,
        fields[3] < 1 || (valid_month && fields[3] > month_days[month - 1] + (month == 2 && leap)),
        fields[4] < 0 || fields[4] > 23,
        fields[5] < 0 || fields[5] > 59,
        fields[6] < 0 || fields[6] > 59,
    };
    for (unsigned field = 0; field < NELEM(invalid); ++field) {
        if (invalid[field])
            return field;
    }
    return carbon_date_valid_fields;
}

static int carbon_date_fallback(const char* name, uint32_t procedure, uint32_t selector, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_probe_reference("InterfaceLib", name, &saved) && saved.function)
        return ROMlib_carbon_invoke_frame(saved.function, call);
    uint32_t result;
    if (!ROMlib_carbon_call_toolbox_vector(0x10d4, procedure, selector, call, &result))
        return 0;
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_ValidDate(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t flags = call->words[1];
    const LongDateRec* date = ROMlib_carbon_guest_memory(call->words[0], sizeof *date, 0);
    if (!date)
        return 0;
    if ((flags & ~carbon_date_small_range) == carbon_date_standard_fields && C_FontScript() == smRoman) {
        const int fields[] = {CW(date->era),  CW(date->year),  CW(date->month), CW(date->day),
                              CW(date->hour), CW(date->minute), CW(date->second)};
        const int invalid = carbon_date_invalid_field(fields);
        if (invalid != carbon_date_valid_fields) {
            call->words[0] = invalid;
            return 1;
        }
        if (fields[0] == 0 && fields[1] >= 1904) {
            const uint64_t seconds = ROMlib_long_long_secs(fields[1], fields[2], fields[3], fields[4], fields[5], fields[6]);
            if (!(flags & carbon_date_small_range) || seconds <= UINT32_MAX) {
                const uint32_t wide[] = {CL(seconds >> 32), CL(seconds)};
                void* output = ROMlib_carbon_guest_memory(call->words[2], sizeof wide, 1);
                if (!output)
                    return 0;
                memcpy(output, wide, sizeof wide);
                call->words[0] = (uint32_t)carbon_date_valid_fields;
                return 1;
            }
        }
    }
    return carbon_date_fallback("ValidDate", 0x3fee, 0x820cffe4, call);
}

static int carbon_ToggleDate(ROMlib_carbon_ppc_frame* call)
{
    enum { toggle_ok = 1 };
    uint32_t wide[2];
    void* time = ROMlib_carbon_guest_memory(call->words[0], sizeof wide, 1);
    const TogglePB* parameters = ROMlib_carbon_guest_memory(call->words[4], sizeof *parameters, 0);
    if (!time || !parameters)
        return 0;

    memcpy(wide, time, sizeof wide);
    const uint32_t flags = CL(parameters->togFlags);
    const unsigned field = (uint8_t)call->words[1];
    const int delta = (int8_t)call->words[2];
    if ((flags & ~carbon_date_small_range) == carbon_date_standard_fields && C_FontScript() == smRoman && !wide[0] &&
        field >= 1 && field <= 6 && (delta == -1 || delta == 1)) {
        INTEGER date[7];
        date_to_swapped_fields(CL(wide[1]), &date[1], &date[2], &date[3], &date[4], &date[5], &date[6], NULL,
                               NULL, NULL);
        int fields[] = {0, CW(date[1]), CW(date[2]), CW(date[3]), CW(date[4]), CW(date[5]), CW(date[6])};
        fields[field] += delta > 0 ? 1 : -1;
        if (fields[1] >= 1904 && carbon_date_invalid_field(fields) == carbon_date_valid_fields) {
            const uint64_t adjusted = ROMlib_long_long_secs(fields[1], fields[2], fields[3], fields[4], fields[5],
                                                           fields[6]);
            if (!(flags & carbon_date_small_range) || adjusted <= UINT32_MAX) {
                wide[0] = CL(adjusted >> 32);
                wide[1] = CL(adjusted);
                memcpy(time, wide, sizeof wide);
                call->words[0] = toggle_ok;
                return 1;
            }
        }
    }

    /* The guest handles character entry, calendar transitions, and locale flags. */
    return carbon_date_fallback("ToggleDate", 0x397ee, 0x820effee, call);
}

static int carbon_FindScriptRun(ROMlib_carbon_ppc_frame* call)
{
    if (C_FontScript() != smRoman) {
        ROMlib_carbon_reference saved;
        return ROMlib_carbon_reference_function("CarbonLib", "FindScriptRun", &saved) &&
               ROMlib_carbon_invoke_frame(saved.function, call);
    }

    /* The CFM ABI returns ScriptRunStatus through a hidden pointer in r3. */
    void* status = ROMlib_carbon_guest_memory(call->words[0], sizeof(uint16_t), 1);
    const int32_t length = (int32_t)call->words[2];
    Ptr text = length > 0 ? ROMlib_carbon_guest_memory(call->words[1], length, 0) : NULL;
    LONGINT* used = ROMlib_carbon_guest_memory(call->words[3], sizeof(LONGINT), 1);
    if (!status || !used || (length > 0 && !text))
        return 0;

    LONGINT actual;
    const uint16_t script_status = CW(C_FindScriptRun(text, length, &actual));
    memcpy(used, &actual, sizeof actual);
    memcpy(status, &script_status, sizeof script_status);
    return 1;
}

static uint32_t token_resource_word(const Byte* bytes)
{
    uint32_t value;
    memcpy(&value, bytes, sizeof value);
    return CL(value);
}

static const Byte* intl_single_byte_token_map(uint32_t address)
{
    const Handle handle = address && address <= UINT32_MAX - 3 ?
                          ROMlib_carbon_try_guest_memory(address, 4, false) : NULL;
    uint32_t data;
    if (!handle || !cfp_get(address, &data) || !data)
        return NULL;
    const Size extent = GetHandleSize(handle);
    const Byte* header = extent >= 68 + 256 && (uint64_t)data + extent <= UINT64_C(0x100000000) ?
                         ROMlib_carbon_try_guest_memory(data, extent, false) : NULL;
    if (!header || token_resource_word(header + 2) != TICK("itl4") || header[10] || header[11] != 1)
        return NULL;
    const uint32_t map = token_resource_word(header + 20);
    const uint32_t fetch = token_resource_word(header + 28);
    if (map < 68 || map > (uint32_t)extent - 256 || fetch != map + 256)
        return NULL;
    return header + map;
}

static int carbon_IntlTokenize(ROMlib_carbon_ppc_frame* call)
{
    enum { token_white = 1, token_alpha = 4, token_numeric = 5, token_newline = 6, token_real = 12, token_record_size = 14 };
    const uint32_t block_address = call->words[0];
    Byte* block = block_address && block_address <= UINT32_MAX - 99 ?
                  ROMlib_carbon_try_guest_memory(block_address, 100, true) : NULL;
    if (!block) {
        call->words[0] = 5; /* crash: invalid token block. */
        return 1;
    }
    const uint32_t source = token_resource_word(block), length = token_resource_word(block + 4);
    const uint32_t list = token_resource_word(block + 8), capacity = token_resource_word(block + 12);
    uint32_t count = block[33] ? token_resource_word(block + 16) : 0;
    const Byte* map = intl_single_byte_token_map(token_resource_word(block + 64));
    const Byte* text = length && source && length <= INT32_MAX &&
                       (uint64_t)source + length <= UINT64_C(0x100000000) ?
                       ROMlib_carbon_try_guest_memory(source, length, false) : NULL;
    const uint64_t list_size = (uint64_t)capacity * token_record_size;
    Byte* tokens = list && list_size && (uint64_t)list + list_size <= UINT64_C(0x100000000) ?
                   ROMlib_carbon_try_guest_memory(list, list_size, true) : NULL;
    const bool make_strings = block[32] != 0;
    const uint32_t string_list = token_resource_word(block + 20);
    const uint32_t string_capacity = token_resource_word(block + 24);
    uint32_t string_count = block[33] ? token_resource_word(block + 28) : 0;
    Byte* strings = make_strings && string_list && string_capacity &&
                    (uint64_t)string_list + string_capacity <= UINT64_C(0x100000000) ?
                    ROMlib_carbon_try_guest_memory(string_list, string_capacity, true) : NULL;
    if (!map || (length && !text) || (capacity && !tokens) || count > capacity ||
        (make_strings && ((string_capacity && !strings) || string_count > string_capacity)))
        goto saved;
    /* Comments, literals and resource-defined punctuation are handled by the saved tokenizer. */
    for (unsigned i = 36; i < 60; i += 2)
        if (block[i] != 0xff || block[i + 1] != 0xfe)
            goto saved;
    const uint16_t decimal = ((uint16_t)block[62] << 8) | block[63];
    bool seen_decimal = false;
    for (uint32_t i = 0; i < length; ++i) {
        const Byte kind = map[text[i]];
        if (decimal > token_newline && kind == decimal) {
            if (!i || map[text[i - 1]] != token_numeric || block[34] || seen_decimal)
                goto saved;
            seen_decimal = true;
            continue;
        }
        if (kind != token_numeric)
            seen_decimal = false;
        if (kind != token_white && kind != token_alpha && kind != token_numeric && kind != token_newline)
            goto saved;
    }

    uint32_t position = 0;
    uint32_t status = 0;
    while (position < length && count < capacity) {
        const uint32_t start = position++;
        const Byte kind = map[text[start]];
        while (position < length && kind != token_newline &&
               (map[text[position]] == kind ||
                (block[34] && kind == token_alpha && map[text[position]] == token_numeric)))
            ++position;
        const uint32_t separator = position - start;
        const bool real = kind == token_numeric && decimal > token_newline && position < length &&
                          map[text[position]] == decimal;
        if (real) {
            ++position;
            while (position < length && map[text[position]] == token_numeric)
                ++position;
        }
        uint32_t string_address = 0;
        const uint32_t token_length = position - start;
        if (make_strings) {
            const uint32_t padded = (token_length + 3) & ~UINT32_C(1);
            if (token_length > UINT8_MAX || padded > string_capacity - string_count) {
                status = 2; /* stringOverflow */
                break;
            }
            Byte* string = strings + string_count;
            string[0] = (uint8_t)token_length;
            memmove(string + 1, text + start, token_length);
            if (real)
                string[1 + separator] = '.';
            memset(string + 1 + token_length, 0, padded - 1 - token_length);
            string_address = string_list + string_count;
            string_count += padded;
        }
        Byte* record = tokens + (size_t)count++ * token_record_size;
        const uint16_t type = CW((uint16_t)(real ? token_real : kind));
        const uint32_t fields[] = {CL(source + start), CL(token_length), CL(string_address)};
        memcpy(record, &type, sizeof type);
        memcpy(record + sizeof type, fields, sizeof fields);
    }
    if (!cfp_write(block_address + 16, count))
        return 0;
    if (make_strings && !cfp_write(block_address + 28, string_count))
        return 0;
    call->words[0] = status ? status : position < length ? 1 : 0;
    return 1;

saved: {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_probe_reference("CarbonLib", "IntlTokenize", &reference) && reference.function)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        call->words[0] = 5;
        return 1;
    }
}

static int carbon_FindWordBreaks(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    int16_t script = (int16_t)args[6];
    const int16_t length = (int16_t)args[1];
    if (script == smSystemScript)
        script = C_GetEnvirons(smSysScript);
    else if (script == smCurrentScript)
        script = C_FontScript();
    if (args[4] || script != smRoman) {
        ROMlib_carbon_reference ref;
        return ROMlib_carbon_reference_function("CarbonLib", "FindWordBreaks", &ref) &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    }
    if (!args[5])
        return 1;
    INTEGER* offsets = ROMlib_carbon_try_guest_memory(args[5], 6 * sizeof *offsets, true);
    Ptr text = length > 0 && args[0] ? ROMlib_carbon_try_guest_memory(args[0], length, false) : NULL;
    if (!offsets || (length > 0 && !text))
        return 0;
    _Alignas(16) INTEGER result[6];
    C_FindWord(text, length, (int16_t)args[2], (uint8_t)args[3] != 0, NULL, result);
    memcpy(offsets, result, sizeof result);
    return 1;
}

static int carbon_HiliteText(ROMlib_carbon_ppc_frame* call)
{
    if (C_FontScript() != smRoman) {
        ROMlib_carbon_reference saved;
        return ROMlib_carbon_reference_function("CarbonLib", "HiliteText", &saved) &&
               ROMlib_carbon_invoke_frame(saved.function, call);
    }
    const int length = MAX(0, (int16_t)call->words[1]);
    const int first = (int16_t)call->words[2], last = (int16_t)call->words[3];
    const uint16_t ranges[6] = {CW(MAX(0, MIN(first, length))), CW(MAX(0, MIN(last, length)))};
    void* output = ROMlib_carbon_guest_memory(call->words[4], sizeof ranges, 1);
    if (!output)
        return 0;
    memcpy(output, ranges, sizeof ranges);
    return 1;
}

#endif
