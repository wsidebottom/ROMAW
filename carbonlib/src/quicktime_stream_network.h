/*+===================================================================
  File:      quicktime_stream_network.h

  Summary:   QuickTime streaming network name and error string access.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_NETWORK_H
#define ROMAW_CARBON_QUICKTIME_STREAM_NETWORK_H

static int carbon_QTSGetErrorString(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t length = call->words[1], buffer = call->words[2];
    if (!buffer || !length || !ROMlib_carbon_try_guest_memory(buffer, length, 1)) {
        call->words[0] = 0;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSGetErrorString", 0x14e0, &reference);
    if (mode != 1)
        return mode == 2;

    uint32_t errors, atom;
    if (!cfp_private(&reference, 0x4c20, NULL, 0, &errors))
        return 0;
    if (!errors || !quicktime_stream_find_atom(errors, 0, TICK("ERRC"), call->words[0], true, &atom) || !atom) {
        call->words[0] = 0;
        return 1;
    }

    const uint32_t arguments[] = {errors, atom, 1, length, buffer, 0};
    uint32_t result;
    if (!cfp_native_frame(carbon_quicktime_trap_QTCopyAtomDataToPtr, arguments, NELEM(arguments), &result))
        return 0;
    call->words[0] = !(int16_t)result;
    return 1;
}

static bool quicktime_stream_network_name_slot(const ROMlib_carbon_reference* reference, bool create, uint8_t** slot)
{
    const uint32_t arguments[] = {create, 0};
    uint32_t registry;
    if (!cfp_private(reference, 0x45bc, arguments, NELEM(arguments), &registry))
        return false;
    *slot = NULL;
    if (registry) {
        uint8_t* record = ROMlib_carbon_try_guest_memory(registry, 0xc4, 1);
        if (!record)
            return false;
        *slot = record + 0xc0;
    }
    return true;
}

static void quicktime_stream_dispose_network_name(uint32_t name)
{
    Ptr storage = name ? ROMlib_carbon_try_guest_memory(name, 1, 0) : NULL;
    if (storage)
        DisposPtr(storage);
}

static int carbon_QTSGetNetworkAppName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t destination = call->words[1];
    uint8_t* output = destination ? ROMlib_carbon_try_guest_memory(destination, 4, 1) : NULL;
    if (!output) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSGetNetworkAppName", 0x15a0, &reference);
    if (mode != 1)
        return mode == 2;
    quicktime_stream_write_word(output, 0);

    uint8_t* slot;
    if (!quicktime_stream_network_name_slot(&reference, false, &slot))
        return 0;
    uint32_t name = slot ? quicktime_stream_read_word(slot) : 0;
    uint32_t status;
    if (!name) {
        _Alignas(4) uint32_t result = 0;
        const uint32_t arguments[] = {0, US_TO_SYN68K(&result)};
        if (!cfp_private(&reference, 0x16a8, arguments, NELEM(arguments), &status))
            return 0;
        name = CL(result);
        if ((int16_t)status || !name) {
            call->words[0] = (uint32_t)(int32_t)((int16_t)status ? (int16_t)status : memFullErr);
            return 1;
        }
        if (!quicktime_stream_network_name_slot(&reference, true, &slot) || !slot) {
            quicktime_stream_dispose_network_name(name);
            call->words[0] = (uint32_t)(int32_t)memFullErr;
            return 1;
        }
        const uint32_t existing = quicktime_stream_read_word(slot);
        if (existing) {
            quicktime_stream_dispose_network_name(name);
            name = existing;
        }
        else
            quicktime_stream_write_word(slot, name);
    }

    const uint32_t arguments[] = {name, destination};
    if (!cfp_private(&reference, 0x17a40, arguments, NELEM(arguments), &status))
        return 0;
    call->words[0] = (uint32_t)(int32_t)(int16_t)status;
    return 1;
}

static int carbon_QTSSetNetworkAppName(ROMlib_carbon_ppc_frame* call)
{
    const bool literal = (call->words[1] & 1) != 0;
    if (literal && !call->words[0]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSSetNetworkAppName", 0x1624, &reference);
    if (mode != 1)
        return mode == 2;

    _Alignas(4) uint32_t result = 0;
    const uint32_t arguments[] = {call->words[0], US_TO_SYN68K(&result)};
    uint32_t status;
    if (!cfp_private(&reference, literal ? 0x17a40 : 0x16a8, arguments, NELEM(arguments), &status))
        return 0;
    if (!(int16_t)status) {
        const uint32_t name = CL(result);
        uint8_t* slot;
        if (!quicktime_stream_network_name_slot(&reference, true, &slot) || !slot) {
            quicktime_stream_dispose_network_name(name);
            status = memFullErr;
        }
        else {
            const uint32_t previous = quicktime_stream_read_word(slot);
            quicktime_stream_write_word(slot, name);
            quicktime_stream_dispose_network_name(previous);
        }
    }
    call->words[0] = (uint32_t)(int32_t)(int16_t)status;
    return 1;
}

#endif
