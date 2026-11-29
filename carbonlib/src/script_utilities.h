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
    if ((flags & ~carbon_date_small_range) == carbon_date_standard_fields && C_FontScript() == smRoman &&
        !wide[0] && field >= 1 && field <= 6 && delta) {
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
