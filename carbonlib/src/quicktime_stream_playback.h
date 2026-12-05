/*+===================================================================
  File:      quicktime_stream_playback.h

  Summary:   QuickTime streaming presentation playback transitions.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_PLAYBACK_H
#define ROMAW_CARBON_QUICKTIME_STREAM_PLAYBACK_H

enum quicktime_stream_transition {
    qts_playback_preview,
    qts_playback_preroll,
    qts_playback_start,
    qts_playback_stop,
};

static int quicktime_stream_transition(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                       enum quicktime_stream_transition operation)
{
    const uint32_t id = call->words[0], stream = call->words[1];
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0xc6, 1) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    const bool has_auxiliary = state && quicktime_stream_read_word(state + 0xc2);
    const bool sending = state && (quicktime_stream_read_word(state + 0x40) & 0x10000);
    if (!state || has_auxiliary || !ROMlib_component_can_dispatch(component) ||
        (operation == qts_playback_start && sending))
        return quicktime_stream_fallback(name, call);

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &reference);
    if (mode != 1)
        return mode == 2;

    const uint8_t original = state[0xc0];
    ROMlib_carbon_ppc_frame message = *call;
    if (operation == qts_playback_stop) {
        if (!stream) {
            state[0xc0] = 0;
            if (!sending) {
                const uint32_t stop_time[] = {quicktime_stream_read_word(state + 0x44), 0};
                if (!cfp_native_frame(carbon_quicktime_trap_SetTimeBaseRate, stop_time, NELEM(stop_time), NULL))
                    return 0;
            }
        }
        if (!quicktime_stream_send_component(&message, component, 0x506, 044, true))
            return 0;
        if (!stream) {
            uint32_t current = 0;
            if (!quicktime_stream_find_presentation(&reference, id, true, &current, &status))
                return 0;
            if (!status && current == record) {
                const uint8_t* updated = ROMlib_carbon_try_guest_memory(record, 12, 0);
                const uint32_t target = updated ? quicktime_stream_read_word(updated + 8) : 0;
                if (ROMlib_component_can_dispatch(target)) {
                    ROMlib_carbon_ppc_frame complete = {.words = {target, 0}};
                    if (!carbon_component_message(&complete, 0x508, 04))
                        return 0;
                }
            }
        }
        call->words[0] = (uint32_t)(int32_t)(int16_t)message.words[0];
        return 1;
    }

    const bool preview = operation == qts_playback_preview;
    const bool start = operation == qts_playback_start;
    const bool valid = original == 0 || original == 3 || (!preview && original == 1);
    status = (uint32_t)(int32_t)qts_no_presentation_component;
    if (valid) {
        const uint32_t ready[] = {record, 0};
        if (start && !cfp_private(&reference, 0xa0e8, ready, NELEM(ready), NULL))
            return 0;

        state[0xc0] = start ? 4 : preview ? 1 : 2;
        const uint16_t selector = start ? 0x505 : preview ? 0x503 : 0x504;
        if (!quicktime_stream_send_component(&message, component, selector, start ? 044 : 04444, true))
            return 0;
        status = message.words[0];
    }

    if (status) {
        uint32_t current = 0, lookup_status;
        if (!quicktime_stream_find_presentation(&reference, id, false, &current, &lookup_status))
            return 0;
        if (!lookup_status && current == record) {
            state = ROMlib_carbon_try_guest_memory(current, 0xc1, 1);
            if (!state)
                return 0;
            state[0xc0] = original;
            const uint32_t event = start ? TICK("sack") : preview ? TICK("pvak") : TICK("pack");
            const uint32_t acknowledge[] = {current, status, event, stream};
            if (!cfp_private(&reference, 0x9b48, acknowledge, NELEM(acknowledge), NULL))
                return 0;
            if (start)
                status = noErr;
        }
    }
    call->words[0] = (uint32_t)(int32_t)(int16_t)status;
    return 1;
}

static int carbon_QTSPresPreview(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_transition(call, "QTSPresPreview", 0xaa5c, qts_playback_preview);
}

static int carbon_QTSPresPreroll64(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_transition(call, "QTSPresPreroll64", 0xabb4, qts_playback_preroll);
}

static int carbon_QTSPresStart(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_transition(call, "QTSPresStart", 0xace8, qts_playback_start);
}

static int carbon_QTSPresStop(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_transition(call, "QTSPresStop", 0xb038, qts_playback_stop);
}


static int carbon_QTSPresExport(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSPresExport";
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, 0x8ed0, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    _Alignas(64) uint32_t options[11] = {CL(1), 0, 0, 0, 0, 0, CL(1)};
    if (call->words[2]) {
        const void* input = ROMlib_carbon_try_guest_memory(call->words[2], sizeof options, 0);
        if (!input || !quicktime_stream_read_word(input)) {
            call->words[0] = (uint32_t)(int32_t)paramErr;
            return 1;
        }
        memcpy(options, input, sizeof options);
    }
    const uint32_t arguments[] = {record, call->words[1], US_TO_SYN68K(options)};
    const uint32_t worker = CL(options[6]) & 1 ? 0x8fb4 : 0x9068;
    if (!quicktime_stream_worker(call, name, 0x8ed0, worker, arguments, NELEM(arguments)))
        return 0;
    if (call->words[0] == (uint32_t)(int32_t)userCanceledErr)
        call->words[0] = noErr;
    return 1;
}

static bool quicktime_stream_idle_one(const ROMlib_carbon_reference* reference, uint32_t record, uint32_t params)
{
    const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0xc6, 0);
    if (!state)
        return false;
    const uint32_t component = quicktime_stream_read_word(state + 8);
    if (quicktime_stream_read_word(state + 0xc2) || (component && !ROMlib_component_can_dispatch(component))) {
        const uint32_t arguments[] = {record, params};
        return cfp_private(reference, 0xa95c, arguments, NELEM(arguments), NULL);
    }
    if (!component)
        return true;

    _Alignas(32) uint32_t automatic[5] = {0};
    uint8_t* request = params ? ROMlib_carbon_try_guest_memory(params, sizeof automatic, 1) : (uint8_t*)automatic;
    if (!request)
        return false;
    if (!params) {
        _Alignas(16) uint32_t time[4] = {0};
        const uint32_t arguments[] = {
            quicktime_stream_read_word(state + 0x44), quicktime_stream_read_word(state + 0x48), US_TO_SYN68K(time),
        };
        if (!cfp_native_frame(carbon_quicktime_trap_GetTimeBaseTime, arguments, NELEM(arguments), NULL))
            return false;
        automatic[1] = time[0];
        automatic[2] = time[1];
        params = US_TO_SYN68K(automatic);
    }

    const uint32_t accumulated = quicktime_stream_read_word(request + 16);
    quicktime_stream_write_word(request + 16, 0);
    ROMlib_carbon_ppc_frame call = {.words = {component, quicktime_stream_read_word(request), params + 4,
                                            quicktime_stream_read_word(request + 12), params + 16}};
    if (!carbon_component_message(&call, 0x507, 04444))
        return false;
    quicktime_stream_write_word(request + 16, quicktime_stream_read_word(request + 16) | accumulated);
    return true;
}

static int carbon_QTSPresIdle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPresIdle", 0xa888, &reference);
    if (mode != 1)
        return mode == 2;

    const uint32_t id = call->words[0], params = call->words[1];
    uint8_t* output = params ? ROMlib_carbon_try_guest_memory(params, 20, 1) : NULL;
    if (params && !output)
        return 0;
    if (id) {
        uint32_t record = 0, status;
        if (!quicktime_stream_find_presentation(&reference, id, false, &record, &status) ||
            (!status && !quicktime_stream_idle_one(&reference, record, params)))
            return 0;
    }
    else {
        const uint32_t create = 0;
        uint32_t registry;
        if (!cfp_private(&reference, 0x4ac8, &create, 1, &registry))
            return 0;
        const void* head = registry ? ROMlib_carbon_try_guest_memory(registry, 4, 0) : NULL;
        if (registry && !head)
            return 0;

        uint32_t record = head ? quicktime_stream_read_word(head) : 0;
        uint32_t checkpoint = record, flags = 0;
        size_t interval = 1, steps = 0;
        while (record) {
            const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 8, 0);
            if (!state)
                return 0;
            const uint32_t current_id = quicktime_stream_read_word(state + 4);
            if (output)
                quicktime_stream_write_word(output + 16, 0);
            if (!quicktime_stream_idle_one(&reference, record, params))
                return 0;
            if (output)
                flags |= quicktime_stream_read_word(output + 16);

            uint32_t current = 0, status;
            if (!quicktime_stream_find_presentation(&reference, current_id, false, &current, &status))
                return 0;
            if (status || current != record)
                break;
            state = ROMlib_carbon_try_guest_memory(current, 4, 0);
            if (!state)
                return 0;
            record = quicktime_stream_read_word(state);
            if (record && record == checkpoint)
                break;
            if (++steps == interval) {
                checkpoint = record;
                interval *= 2;
                steps = 0;
            }
        }
        if (output && registry)
            quicktime_stream_write_word(output + 16, flags);
    }
    return cfp_private(&reference, 0x12d40, NULL, 0, NULL);
}

#endif
