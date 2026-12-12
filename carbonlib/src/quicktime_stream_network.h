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

static int carbon_QTSRegionTagToLanguageTagString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSRegionTagToLanguageTagString", 0x2ac, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    if (!output)
        return 0;
    quicktime_stream_write_word(output, 0);
    uint32_t table, atom, result = (uint32_t)(int32_t)-0x1519;
    if (!cfp_private(&provider, 0x4b88, NULL, 0, &table))
        return 0;
    if (table) {
        if (!quicktime_stream_find_atom(table, 0, TICK("RLTM"), (uint32_t)(int32_t)(int16_t)call->words[0],
                                        true, &atom))
            return 0;
        result = (uint32_t)(int32_t)-0x151a;
        if (atom) {
            ROMlib_carbon_ppc_frame allocation = *call;
            allocation.words[0] = allocation.words[1] = allocation.words[2] = 0;
            if (!carbon_QTSNewHandle(&allocation))
                return 0;
            result = (uint32_t)(int32_t)MemError();
            const uint32_t copy[] = {table, atom, allocation.words[0]};
            if (!(int16_t)result && allocation.words[0] &&
                !cfp_native_frame(carbon_quicktime_trap_QTCopyAtomDataToHandle, copy, NELEM(copy), &result))
                result = (uint32_t)(int32_t)paramErr;
            if (!(int16_t)result && allocation.words[0])
                quicktime_stream_write_word(output, allocation.words[0]);
            else if (allocation.words[0])
                DisposHandle((Handle)SYN68K_TO_US(allocation.words[0]));
        }
    }
    call->words[0] = result;
    return 1;
}

static bool quicktime_stream_lookup_language(const ROMlib_carbon_reference* provider, uint32_t table,
                                              uint32_t name, uint32_t length, uint16_t* region)
{
    _Alignas(4) uint32_t id, bytes, size, strength;
    uint32_t child[] = {table, 0, TICK("RLTM"), 1, US_TO_SYN68K(&id)};
    for (; child[3] <= UINT16_MAX; ++child[3]) {
        uint32_t atom, result;
        if (!cfp_native_frame(carbon_quicktime_trap_QTFindChildByIndex, child, NELEM(child), &atom))
            return false;
        if (!atom)
            return true;
        const uint32_t data[] = {table, atom, US_TO_SYN68K(&size), US_TO_SYN68K(&bytes)};
        if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomDataPtr, data, NELEM(data), &result))
            return false;
        if ((int16_t)result || !CL(size))
            continue;
        const uint32_t compare[] = {name, CL(bytes), length, CL(size) - 1, US_TO_SYN68K(&strength)};
        if (!cfp_private(provider, 0x4d4, compare, NELEM(compare), &result))
            return false;
        if (!(uint8_t)result)
            continue;
        if (CL(strength))
            *region = (uint16_t)CL(id);
        if (CL(strength) == INT32_MAX)
            return true;
    }
    return true;
}

static int carbon_QTSLanguageTagStringToRegionTag(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSLanguageTagStringToRegionTag", 0x398, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = ROMlib_carbon_try_guest_memory(call->words[1], 2, 1);
    if (!output)
        return 0;
    const uint16_t zero = 0;
    memcpy(output, &zero, 2);

    uint32_t table, length;
    const uint32_t name = call->words[0];
    if (!name || !cfp_private(&provider, 0x23dd4, &name, 1, &length) ||
        !cfp_private(&provider, 0x4b88, NULL, 0, &table))
        return 0;
    if (!table) {
        call->words[0] = (uint32_t)(int32_t)-0x1519;
        return 1;
    }

    uint32_t status;
    if (!cfp_native_frame(carbon_quicktime_trap_QTLockContainer, &table, 1, &status))
        return 0;
    uint16_t region = 0;
    const bool found = quicktime_stream_lookup_language(&provider, table, name, length, &region);
    if (!cfp_native_frame(carbon_quicktime_trap_QTUnlockContainer, &table, 1, &status) || !found)
        return 0;
    region = CW(region);
    memcpy(output, &region, 2);
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSFindNetworkComponent(ROMlib_carbon_ppc_frame* call)
{
    uint8_t* info = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 4, 0) : NULL;
    void* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!info || !output) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    _Alignas(4) uint32_t query[] = {CL(TICK("netw")), CL(quicktime_stream_read_word(info)), 0, 0, 0};
    _Alignas(4) uint32_t container = 0;
    uint32_t component = 0;
    int32_t status = noErr;
    while (!status) {
        const uint32_t find[] = {component, US_TO_SYN68K(query)};
        if (!cfp_native_frame(carbon_component_FindNextComponent, find, NELEM(find), &component)) {
            status = paramErr;
            break;
        }
        if (!component)
            break;

        _Alignas(4) uint32_t instance = 0;
        const uint32_t open[] = {component, US_TO_SYN68K(&instance)};
        uint32_t result;
        if (!cfp_native_frame(carbon_component_OpenAComponent, open, NELEM(open), &result)) {
            status = paramErr;
            break;
        }
        if ((int16_t)result || !CL(instance))
            continue;

        const uint32_t active = CL(instance);
        uint8_t capability = 0;
        const uint32_t capability_args[] = {active, TICK("qncp"), US_TO_SYN68K(&capability)};
        const uint32_t info_args[] = {active, TICK("qnfi"), call->words[0]};
        bool ok = !(call->words[1] & 1) ||
                  cfp_native_frame(carbon_qtstream_component_QTSSMGetInfo, capability_args, NELEM(capability_args), NULL);
        if (!ok)
            status = paramErr;
        if (ok && !capability) {
            ok = cfp_native_frame(carbon_qtstream_component_QTSSMGetInfo, info_args, NELEM(info_args), &result);
            if (!ok)
                status = paramErr;
            if (ok && !result) {
                if (!container) {
                    const uint32_t address = US_TO_SYN68K(&container);
                    status = cfp_native_frame(carbon_quicktime_trap_QTNewAtomContainer, &address, 1, &result) ?
                                 (int16_t)result : paramErr;
                }
                if (!status) {
                    capability = 0;
                    ok = cfp_native_frame(carbon_qtstream_component_QTSSMGetInfo, capability_args,
                                          NELEM(capability_args), NULL);
                    _Alignas(4) uint32_t flags = CL(capability ? 0 : 1);
                    const uint32_t insert[] = {CL(container), 0, TICK("qnca"), component, capability ? 0 : 1,
                                               4, US_TO_SYN68K(&flags), 0};
                    status = ok && cfp_native_frame(carbon_quicktime_trap_QTInsertChild, insert,
                                                    NELEM(insert), &result) ? (int16_t)result : paramErr;
                }
            }
        }
        if (!cfp_native_frame(carbon_component_CloseComponent, &active, 1, NULL) && !status)
            status = paramErr;
    }

    const uint32_t atoms = CL(container);
    if (!status)
        quicktime_stream_write_word(output, atoms);
    else if (atoms)
        cfp_native_frame(carbon_quicktime_trap_QTDisposeAtomContainer, &atoms, 1, NULL);
    call->words[0] = (uint32_t)status;
    return 1;
}

#endif
