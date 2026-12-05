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
    vr_result_angle, vr_result_checked_angle, vr_result_signed_word,
};

enum quicktime_vr_word_kind {
    vr_value, vr_u32, vr_u16, vr_s16, vr_u8, vr_s8, vr_bool, vr_float, vr_angle, vr_scratch, vr_float_address, vr_angle_address,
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
    vr_float_scratch_word = 16,
    vr_packet_words = 18,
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

static float quicktime_vr_degrees(float radians)
{
    const double fixed = radians * 57.295779513082195 * 65536.0;
    const int32_t quantized = isnan(fixed) || fixed <= INT32_MIN ? INT32_MIN :
                              fixed >= INT32_MAX ? INT32_MAX : (int32_t)fixed;
    return (float)quantized * 0.0000152587890625f;
}

static void quicktime_vr_return(ROMlib_carbon_ppc_frame* call, enum quicktime_vr_result result, uint32_t value,
                               int32_t status, bool degrees)
{
    switch (result) {
    case vr_result_byte: call->words[0] = value >> 24; break;
    case vr_result_word: call->words[0] = value >> 16; break;
    case vr_result_signed_word: call->words[0] = (uint32_t)(int32_t)(int16_t)(value >> 16); break;
    case vr_result_boolean: call->words[0] = value != 0; break;
    case vr_result_conditional_long: call->words[0] = (int16_t)status ? 0 : value; break;
    case vr_result_long: call->words[0] = value; break;
    case vr_result_float:
    case vr_result_checked_angle:
    case vr_result_angle: {
        float single;
        memcpy(&single, &value, sizeof single);
        if (degrees && (result == vr_result_angle || (result == vr_result_checked_angle && !(int16_t)status))) {
            single = quicktime_vr_degrees(single);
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
        packet = (uint32_t*)NewPtr(vr_packet_words * sizeof *packet);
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
            for (size_t i = 0; i < count; ++i) {
                quicktime_vr_word word = words[i];
                if (word.kind == vr_float_address || word.kind == vr_angle_address) {
                    const size_t slot = vr_float_scratch_word + word.value;
                    word.kind = word.kind == vr_angle_address ? vr_angle : vr_float;
                    packet[slot] = CL(quicktime_vr_argument(call, word, scratch, degrees));
                    packet[i] = CL(request + (uint32_t)(slot * sizeof *packet));
                }
                else
                    packet[i] = CL(quicktime_vr_argument(call, word, scratch, degrees));
            }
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
#define QTVR_FLOAT_ADDRESS(n) {vr_float_address, n}
#define QTVR_ANGLE_ADDRESS(n) {vr_angle_address, n}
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
#undef QTVR_FLOAT_ADDRESS
#undef QTVR_ANGLE_ADDRESS


static int quicktime_vr_coordinate_request(ROMlib_carbon_ppc_frame* call, const char* name, uint16_t action)
{
    const uint32_t instance = call->words[0];
    const bool write_coordinate = action == 0x1093;
    const bool float_point = action == 0x1092;
    uint32_t* record = quicktime_vr_record(instance);
    const uint32_t controller = record ? CL(record[vr_controller_word]) : 0;
    if (!ROMlib_component_can_dispatch(controller)) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("QuickTimeVRLib", name, &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        call->words[0] = (uint32_t)(int32_t)(float_point && !call->words[1] ? paramErr : vr_bad_instance);
        return 1;
    }

    _Alignas(16) uint32_t packet[4] = {0};
    if (write_coordinate) {
        const bool degrees = CL(record[vr_units_word]) == 0;
        for (unsigned axis = 0; axis < 2; ++axis) {
            double incoming;
            memcpy(&incoming, &call->floating[axis], sizeof incoming);
            const float angle = degrees ? (float)(incoming * 0.017453292519943334) : (float)incoming;
            uint32_t bits;
            memcpy(&bits, &angle, sizeof bits);
            packet[axis + 2] = CL(bits);
        }
    }
    else if (float_point) {
        const void* point = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 8, 0) : NULL;
        if (!point) {
            call->words[0] = (uint32_t)(int32_t)paramErr;
            return 1;
        }
        memcpy(packet, point, 8);
    }
    else
        packet[0] = CL(call->words[1]);

    const unsigned first_output = write_coordinate ? 3 : 2;
    const unsigned output_count = write_coordinate ? 1 : 2;
    void* output[2] = {0};
    for (unsigned i = 0; i < output_count; ++i) {
        const uint32_t address = call->words[first_output + i];
        if (address) {
            output[i] = ROMlib_carbon_try_guest_memory(address, write_coordinate ? 8 : 4, 1);
            if (!output[i]) {
                call->words[0] = (uint32_t)(int32_t)paramErr;
                return 1;
            }
        }
    }

    record[vr_error_word] = 0;
    ROMlib_carbon_ppc_frame message = {.words = {controller, action, US_TO_SYN68K(packet)}};
    if (!carbon_component_message(&message, 9, 024))
        return 0;
    record = quicktime_vr_record(instance);
    const int32_t status = record ? (int32_t)CL(record[vr_error_word]) : vr_bad_instance;
    if (write_coordinate) {
        if (output[0])
            memcpy(output[0], packet, 8);
    }
    else if (record && !(int16_t)status) {
        for (unsigned axis = 0; axis < output_count; ++axis) {
            if (!output[axis])
                continue;
            uint32_t bits = CL(packet[(float_point ? 2 : 1) + axis]);
            if (CL(record[vr_units_word]) == 0) {
                float angle;
                memcpy(&angle, &bits, sizeof angle);
                angle = quicktime_vr_degrees(angle);
                memcpy(&bits, &angle, sizeof bits);
            }
            bits = CL(bits);
            memcpy(output[axis], &bits, sizeof bits);
        }
    }
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_qtvr_QTVRCoordToAngles(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_vr_coordinate_request(call, "QTVRCoordToAngles", 0x1092);
}

static int carbon_qtvr_QTVRPtToAngles(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_vr_coordinate_request(call, "QTVRPtToAngles", 0x121f);
}

static int carbon_qtvr_QTVRAnglesToCoord(ROMlib_carbon_ppc_frame* call)
{
    /* The PPC ABI reserves the two floating parameters' integer argument slots. */
    return quicktime_vr_coordinate_request(call, "QTVRAnglesToCoord", 0x1093);
}

static int carbon_qtvr_QTVRGetQTVRTrack(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t movie = call->words[0];
    if (!movie) {
        call->words[0] = 0;
        return 1;
    }
    const char* name = "QTVRGetQTVRTrack";
    if (!ROMlib_carbon_quicktime_vector_available(0xaaaa, 0x208)) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("QuickTimeVRLib", name, &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }

    uint32_t arguments[] = {movie, call->words[1], TICK("qtvr"), 5};
    uint32_t track;
    if (!cfp_native_frame(carbon_quicktime_trap_GetMovieIndTrackType, arguments, NELEM(arguments), &track))
        return 0;
    if (!track) {
        arguments[1] = 1;
        arguments[2] = TICK("STpn");
        if (!cfp_native_frame(carbon_quicktime_trap_GetMovieIndTrackType, arguments, NELEM(arguments), &track))
            return 0;
    }
    if (!track) {
        uint32_t user_data, status;
        if (!cfp_native_frame(carbon_quicktime_trap_GetMovieUserData, &movie, 1, &user_data))
            return 0;
        if (user_data) {
            _Alignas(4) uint32_t type = 0;
            const uint32_t item[] = {user_data, US_TO_SYN68K(&type), 4, TICK("ctyp"), 0};
            if (!cfp_native_frame(carbon_quicktime_trap_GetUserDataItem, item, NELEM(item), &status))
                return 0;
            if (!(int16_t)status && CL(type) == TICK("stna")) {
                arguments[2] = TICK("vide");
                if (!cfp_native_frame(carbon_quicktime_trap_GetMovieIndTrackType, arguments, NELEM(arguments), &track))
                    return 0;
            }
        }
    }
    call->words[0] = track;
    return 1;
}

#endif
