/*+===================================================================
  File:      quicktime_vr.h

  Summary:   Dispatch QuickTime VR requests through Classic movie controllers.

  Origin:    QuickTimeVRLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_VR_H
#define ROMAW_CARBON_QUICKTIME_VR_H

enum quicktime_vr_result {
    vr_result_status, vr_result_direct, vr_result_long, vr_result_byte, vr_result_word, vr_result_float,
    vr_result_boolean, vr_result_conditional_long, vr_result_get_units, vr_result_set_units, vr_result_get_instance,
    vr_result_angle,
};

enum quicktime_vr_word_kind {
    vr_value, vr_u32, vr_u16, vr_s16, vr_u8, vr_s8, vr_bool, vr_float, vr_angle, vr_scratch,
};

typedef struct {
    enum quicktime_vr_word_kind kind;
    uint32_t value;
} quicktime_vr_word;

enum {
    vr_record_words = 9,
    vr_units_word = 3,
    vr_controller_word = 4,
    vr_error_word = 7,
    vr_scratch_word = 15,
    vr_bad_instance = -2202,
    vr_no_node = -30540,
};

static uint32_t* quicktime_vr_record(uint32_t instance)
{
    const uint32_t* handle = instance && !(instance & 1) ?
        ROMlib_carbon_try_guest_memory(instance, sizeof *handle, 0) : NULL;
    if (!handle)
        return NULL;
    uint32_t address;
    memcpy(&address, handle, sizeof address);
    address = CL(address);
    uint32_t* record = address && !(address & 3) ?
        ROMlib_carbon_try_guest_memory(address, vr_record_words * sizeof *record, 1) : NULL;
    if (!record || CL(record[0]) != TICK("qtvr") || GetHandleSize((Handle)handle) != vr_record_words * sizeof *record)
        return NULL;
    return record;
}

static uint32_t quicktime_vr_argument(const ROMlib_carbon_ppc_frame* call, quicktime_vr_word word,
                                    uint32_t scratch, bool degrees)
{
    if (word.kind == vr_value)
        return word.value;
    if (word.kind == vr_scratch)
        return scratch;
    if (word.kind == vr_float || word.kind == vr_angle) {
        double incoming;
        memcpy(&incoming, &call->floating[word.value], sizeof incoming);
        float value = (float)incoming;
        if (word.kind == vr_angle && degrees)
            value = (float)(value * 0.017453292519943334);
        uint32_t bits;
        memcpy(&bits, &value, sizeof bits);
        return bits;
    }
    const uint32_t value = call->words[word.value];
    switch (word.kind) {
    case vr_u16: return (uint16_t)value;
    case vr_s16: return (int16_t)value;
    case vr_u8: return (uint8_t)value;
    case vr_s8: return (int8_t)value;
    case vr_bool: return (uint8_t)value == 1;
    default: return value;
    }
}

static void quicktime_vr_return(ROMlib_carbon_ppc_frame* call, enum quicktime_vr_result result, uint32_t value,
                               int32_t status, bool degrees)
{
    switch (result) {
    case vr_result_byte: call->words[0] = value >> 24; break;
    case vr_result_word: call->words[0] = value >> 16; break;
    case vr_result_boolean: call->words[0] = value != 0; break;
    case vr_result_conditional_long: call->words[0] = (int16_t)status ? 0 : value; break;
    case vr_result_long: call->words[0] = value; break;
    case vr_result_float:
    case vr_result_angle: {
        float single;
        memcpy(&single, &value, sizeof single);
        if (result == vr_result_angle && degrees) {
            const double fixed = single * 57.295779513082195 * 65536.0;
            const int32_t quantized = isnan(fixed) || fixed <= INT32_MIN ? INT32_MIN :
                                      fixed >= INT32_MAX ? INT32_MAX : (int32_t)fixed;
            single = (float)((double)quantized / 65536.0);
        }
        const double expanded = single;
        memcpy(&call->floating[0], &expanded, sizeof expanded);
        break;
    }
    default: call->words[0] = status; break;
    }
}

static int quicktime_vr_message(ROMlib_carbon_ppc_frame* call, const char* name, uint16_t action,
                               enum quicktime_vr_result result, uint8_t result_word, quicktime_vr_word initial,
                               const quicktime_vr_word* words, size_t count)
{
    const uint32_t instance = call->words[0];
    uint32_t* record = result == vr_result_get_instance ? NULL : quicktime_vr_record(instance);
    const uint32_t controller = result == vr_result_get_instance ? call->words[2] :
                                record ? CL(record[vr_controller_word]) : 0;
    const bool units = result == vr_result_get_units || result == vr_result_set_units;
    if (units ? !record : !ROMlib_component_can_dispatch(controller)) {
        ROMlib_carbon_reference saved;
        if (ROMlib_carbon_load_reference("QuickTimeVRLib", name, &saved))
            return ROMlib_carbon_invoke_frame(saved.function, call);
        if (result == vr_result_get_instance && instance) {
            uint32_t* output = ROMlib_carbon_try_guest_memory(instance, sizeof *output, 1);
            if (output)
                memset(output, 0, sizeof *output);
        }
        const int32_t status = result == vr_result_get_units ? -1 :
                               result == vr_result_set_units ? paramErr : vr_bad_instance;
        quicktime_vr_return(call, result, quicktime_vr_argument(call, initial, 0, false), status, false);
        return 1;
    }

    if (result == vr_result_get_units) {
        call->words[0] = CL(record[vr_units_word]);
        return 1;
    }
    if (result == vr_result_set_units) {
        record[vr_units_word] = CL(call->words[1]);
        call->words[0] = 0;
        return 1;
    }

    if (result == vr_result_get_instance) {
        uint32_t* output = instance ? ROMlib_carbon_try_guest_memory(instance, sizeof *output, 1) : NULL;
        if (output)
            memset(output, 0, sizeof *output);
        if (!output || !call->words[1]) {
            call->words[0] = vr_bad_instance;
            return 1;
        }
    }

    const bool degrees = record && CL(record[vr_units_word]) == 0;
    uint32_t* packet = NULL;
    uint32_t request;
    if (result == vr_result_direct)
        request = quicktime_vr_argument(call, words[0], 0, degrees);
    else {
        packet = (uint32_t*)NewPtr((vr_scratch_word + 1) * sizeof *packet);
        if (!packet) {
            quicktime_vr_return(call, result, quicktime_vr_argument(call, initial, 0, degrees), memFullErr, degrees);
            return 1;
        }
        request = US_TO_SYN68K(packet);
        const uint32_t scratch = request + vr_scratch_word * sizeof *packet;
        packet[vr_scratch_word] = CL(quicktime_vr_argument(call, initial, scratch, degrees));
        if (result == vr_result_get_instance) {
            memset(packet, 0, 7 * sizeof *packet);
            packet[1] = CL((uint32_t)action);
            packet[4] = CLC(2);
            packet[5] = CL(call->words[1]);
            packet[6] = CL(instance);
        } else
            for (size_t i = 0; i < count; ++i)
                packet[i] = CL(quicktime_vr_argument(call, words[i], scratch, degrees));
    }

    if (result != vr_result_get_instance) {
        record = quicktime_vr_record(instance);
        if (!record) {
            if (packet)
                DisposPtr((Ptr)packet);
            quicktime_vr_return(call, result, quicktime_vr_argument(call, initial, 0, degrees), vr_bad_instance, false);
            return 1;
        }
        record[vr_error_word] = 0;
    }

    ROMlib_carbon_ppc_frame message = {.words = {controller, action, request}};
    const int invoked = carbon_component_message(&message, 9, 024);
    int32_t status;
    if (result == vr_result_get_instance)
        status = message.words[0] == 1 ? noErr : message.words[0] == 0 ? vr_no_node : vr_bad_instance;
    else {
        record = quicktime_vr_record(instance);
        status = record ? (int32_t)CL(record[vr_error_word]) : vr_bad_instance;
    }
    const uint32_t value = packet && result_word <= vr_scratch_word ? CL(packet[result_word]) : 0;
    if (packet)
        DisposPtr((Ptr)packet);
    if (!invoked)
        return 0;
    quicktime_vr_return(call, result, value, status, record && CL(record[vr_units_word]) == 0);
    return 1;
}

#define QTVR_VALUE(n) {vr_value, n}
#define QTVR_U32(n) {vr_u32, n}
#define QTVR_U16(n) {vr_u16, n}
#define QTVR_S16(n) {vr_s16, n}
#define QTVR_U8(n) {vr_u8, n}
#define QTVR_S8(n) {vr_s8, n}
#define QTVR_BOOL(n) {vr_bool, n}
#define QTVR_FLOAT(n) {vr_float, n}
#define QTVR_ANGLE(n) {vr_angle, n}
#define QTVR_SCRATCH(n) {vr_scratch, n}
#define CARBON_QTVR(name, offset, index, action, result, position, initial, ...)                 \
    static int carbon_qtvr_##name(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                           \
        static const quicktime_vr_word packet[] = {__VA_ARGS__};                                \
        return quicktime_vr_message(call, #name, action, result, position,                        \
                                    (quicktime_vr_word)initial, packet, NELEM(packet));            \
    }
#include "quicktime_vr_entries.h"
#undef CARBON_QTVR
#undef QTVR_VALUE
#undef QTVR_U32
#undef QTVR_U16
#undef QTVR_S16
#undef QTVR_U8
#undef QTVR_S8
#undef QTVR_BOOL
#undef QTVR_FLOAT
#undef QTVR_ANGLE
#undef QTVR_SCRATCH

#endif
