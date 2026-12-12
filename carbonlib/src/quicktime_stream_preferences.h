/*+===================================================================
  File:      quicktime_stream_preferences.h

  Summary:   QuickTime streaming preferences and transport record access.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_PREFERENCES_H
#define ROMAW_CARBON_QUICKTIME_STREAM_PREFERENCES_H

enum {
    qts_transport_pref_size = 16,
    qts_no_proxy_default_size = 9,
};

static int32_t quicktime_stream_open_preference(const ROMlib_carbon_reference* reference, uint32_t* atoms,
                                                uint32_t* parent, uint32_t* child)
{
    _Alignas(16) uint32_t output[3] = {0};
    const uint32_t address = US_TO_SYN68K(output);
    const uint32_t arguments[] = {address, address + 4, 0, 0, address + 8, 0};
    uint32_t status;
    if (!cfp_private(reference, 0x1ebc, arguments, NELEM(arguments), &status))
        return paramErr;
    *atoms = CL(output[0]);
    *parent = CL(output[1]);
    *child = CL(output[2]);
    return (int16_t)status;
}

static bool quicktime_stream_release_preferences(const ROMlib_carbon_reference* reference, uint32_t atoms, bool save)
{
    if (!atoms)
        return true;
    const uint32_t arguments[] = {atoms, save};
    return cfp_private(reference, 0x251bc, arguments, NELEM(arguments), NULL);
}

static int carbon_QTSPrefsGetNoProxyURLs(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    Handle output = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
    if (!output) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPrefsGetNoProxyURLs", 0x3548, &reference);
    if (mode != 1)
        return mode == 2;

    SetHandleSize(output, qts_no_proxy_default_size);
    OSErr status = MemError();
    if (status) {
        call->words[0] = (uint32_t)(int32_t)status;
        return 1;
    }
    uint8_t* data = (uint8_t*)STARH(output);
    quicktime_stream_write_word(data, 1);
    quicktime_stream_write_word(data + 4, UINT32_MAX);
    data[8] = 0;

    uint32_t atoms = 0, parent = 0, child = 0;
    status = quicktime_stream_open_preference(&reference, &atoms, &parent, &child);
    uint8_t dirty = 0;
    if (!status) {
        _Alignas(8) uint32_t range[2] = {0};
        const uint32_t result = US_TO_SYN68K(range);
        const uint32_t arguments[] = {atoms, child, result, result + 4};
        uint32_t raw;
        if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomDataPtr, arguments, NELEM(arguments), &raw))
            status = paramErr;
        else
            status = (int16_t)raw;
        if (status) {
            const uint32_t removal[] = {atoms, child};
            dirty = cfp_native_frame(carbon_quicktime_trap_QTRemoveAtom, removal, NELEM(removal), NULL);
        }
        else {
            const uint32_t size = CL(range[0]);
            if (size >= 10 && size <= INT32_MAX) {
                const void* copy = ROMlib_carbon_try_guest_memory(CL(range[1]), size, 0);
                if (!copy)
                    status = paramErr;
                else {
                    void* saved = malloc(size);
                    if (!saved)
                        status = memFullErr;
                    else {
                        memcpy(saved, copy, size);
                        SetHandleSize(output, size);
                        status = MemError();
                        if (!status)
                            memcpy(STARH(output), saved, size);
                        free(saved);
                    }
                }
            }
            if (!status && (quicktime_stream_read_word(STARH(output)) & 1)) {
                _Alignas(1) uint8_t changed = 0;
                const uint32_t normalize[] = {atoms, child, address, US_TO_SYN68K(&changed)};
                if (!cfp_private(&reference, 0x3494, normalize, NELEM(normalize), NULL))
                    status = paramErr;
                dirty = changed;
            }
        }
    }
    if (!quicktime_stream_release_preferences(&reference, atoms, dirty))
        return 0;
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSPrefsSetNoProxyURLs(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t urls = call->words[0];
    if (!urls) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPrefsSetNoProxyURLs", 0x36bc, &reference);
    if (mode != 1)
        return mode == 2;

    uint32_t atoms = 0, parent = 0, child = 0;
    int32_t status = quicktime_stream_open_preference(&reference, &atoms, &parent, &child);
    Handle storage = NULL;
    if (!status) {
        uint32_t length;
        if (!cfp_private(&reference, 0x23dd4, &urls, 1, &length) || length > INT32_MAX - 10)
            status = paramErr;
        else {
            const uint32_t size = length + 10;
            const uint32_t allocate[] = {size, qts_clear_memory, 0};
            uint32_t address;
            const void* string = ROMlib_carbon_try_guest_memory(urls, length + 1, 0);
            if (!string)
                status = paramErr;
            else if (!cfp_native_frame(carbon_QTSNewHandle, allocate, NELEM(allocate), &address) || !address)
                status = MemError() ? MemError() : memFullErr;
            else {
                storage = (Handle)SYN68K_TO_US(address);
                HLock(storage);
                uint8_t* data = (uint8_t*)STARH(storage);
                quicktime_stream_write_word(data, call->words[1]);
                quicktime_stream_write_word(data + 4, call->words[2]);
                memcpy(data + 8, string, length + 1);
                const uint32_t payload = US_TO_SYN68K(data);
                if (child)
                    status = quicktime_stream_set_atom(atoms, child, size, payload);
                else {
                    const uint32_t insert[] = {atoms, parent, TICK("nopr"), 1, 0, size, payload, 0};
                    uint32_t raw;
                    status = cfp_native_frame(carbon_quicktime_trap_QTInsertChild, insert, NELEM(insert), &raw) ?
                                 (int16_t)raw : paramErr;
                }
                HUnlock(storage);
            }
        }
    }
    const bool released = quicktime_stream_release_preferences(&reference, atoms, true);
    if (storage)
        DisposHandle(storage);
    if (!released)
        return 0;
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_QTSPrefsFindConnectionByType(ROMlib_carbon_ppc_frame* call);
static int carbon_QTSPrefsAddConnectionSetting(ROMlib_carbon_ppc_frame* call);

static int carbon_QTSPrefsGetActiveConnection(ROMlib_carbon_ppc_frame* call)
{
    uint8_t* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], qts_transport_pref_size, 1) : NULL;
    if (!output) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPrefsGetActiveConnection", 0x2958, &reference);
    if (mode != 1)
        return mode == 2;

    memset(output, 0, 12);
    quicktime_stream_write_word(output + 12, UINT32_MAX);
    const uint32_t allocate[] = {4, 0, 0};
    uint32_t scratch;
    if (!cfp_native_frame(carbon_QTSNewHandle, allocate, NELEM(allocate), &scratch) || !scratch) {
        call->words[0] = (uint32_t)(int32_t)(MemError() ? MemError() : memFullErr);
        return 1;
    }

    _Alignas(2) uint16_t count = 0;
    const uint32_t protocol = call->words[0];
    const uint32_t arguments[] = {protocol, 1, 1, scratch, US_TO_SYN68K(&count)};
    uint32_t result = paramErr;
    bool handled = true;
    for (unsigned attempt = 0; attempt < 2 && !count && handled; ++attempt) {
        handled = cfp_native_frame(carbon_QTSPrefsFindConnectionByType, arguments, NELEM(arguments), &result);
        if (handled && !protocol && ((int16_t)result || !count)) {
            const uint32_t defaults[] = {TICK("udp "), 554, 1, 0};
            handled = cfp_native_frame(carbon_QTSPrefsAddConnectionSetting, defaults, NELEM(defaults), &result);
        }
    }

    Handle temporary = (Handle)SYN68K_TO_US(scratch);
    if (handled && !(int16_t)result) {
        if (!count || GetHandleSize(temporary) < qts_transport_pref_size)
            result = paramErr;
        else
            memcpy(output, STARH(temporary), qts_transport_pref_size);
    }
    DisposHandle(temporary);
    call->words[0] = (uint32_t)(int32_t)(int16_t)result;
    return handled;
}


enum { qts_proxy_pref_size = 268 };

static int32_t quicktime_stream_open_setting(const ROMlib_carbon_reference* reference, bool proxy, uint32_t* atoms,
                                            uint32_t* parent)
{
    _Alignas(16) uint32_t output[3] = {0};
    const uint32_t address = US_TO_SYN68K(output);
    const uint32_t arguments[] = {address, address + 4, proxy ? 0 : address + 8, proxy ? address + 8 : 0, 0, 0};
    uint32_t status;
    if (!cfp_private(reference, 0x1ebc, arguments, NELEM(arguments), &status))
        return paramErr;
    *atoms = CL(output[0]);
    *parent = CL(output[2]);
    return (int16_t)status;
}

static int32_t quicktime_stream_store_setting(uint32_t atoms, uint32_t parent, uint32_t type,
                                             uint32_t id, uint32_t size, uint32_t data)
{
    uint32_t atom;
    if (!quicktime_stream_find_atom(atoms, parent, type, id, true, &atom))
        return paramErr;
    if (atom)
        return quicktime_stream_set_atom(atoms, atom, size, data);

    const uint32_t arguments[] = {atoms, parent, type, id, 1, size, data, 0};
    uint32_t result;
    return cfp_native_frame(carbon_quicktime_trap_QTInsertChild, arguments, NELEM(arguments), &result) ?
               (int16_t)result : paramErr;
}

static int quicktime_stream_add_setting(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                        bool proxy, uint32_t size, uint32_t payload)
{
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &reference);
    if (mode != 1)
        return mode == 2;
    uint32_t atoms = 0, parent = 0;
    int32_t status = quicktime_stream_open_setting(&reference, proxy, &atoms, &parent);
    if (!status)
        status = quicktime_stream_store_setting(atoms, parent, proxy ? TICK("prxy") : TICK("conn"),
                                                call->words[0], size, payload);
    if (!quicktime_stream_release_preferences(&reference, atoms, true))
        return 0;
    call->words[0] = (uint32_t)status;
    return 1;
}

static int carbon_QTSPrefsAddConnectionSetting(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    _Alignas(16) uint32_t connection[] = {
        CL(call->words[0]), CL(call->words[1]), CL(call->words[2]), CL(call->words[3]),
    };
    return quicktime_stream_add_setting(call, "QTSPrefsAddConnectionSetting", 0x2838, false, sizeof connection,
                                        US_TO_SYN68K(connection));
}

static int carbon_QTSPrefsAddProxySetting(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[4];
    const uint8_t* hostname = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    const size_t length = hostname ? (size_t)hostname[0] + 1 : 0;
    if (!call->words[0] || !length || !ROMlib_carbon_try_guest_memory(address, length, 0)) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    _Alignas(512) uint8_t proxy[qts_proxy_pref_size] = {0};
    quicktime_stream_write_word(proxy, call->words[2]);
    quicktime_stream_write_word(proxy + 4, call->words[1]);
    quicktime_stream_write_word(proxy + 8, call->words[3]);
    memcpy(proxy + 12, hostname, length);
    return quicktime_stream_add_setting(call, "QTSPrefsAddProxySetting", 0x2308, true, sizeof proxy,
                                        US_TO_SYN68K(proxy));
}

static int32_t quicktime_stream_scan_settings(const ROMlib_carbon_reference* reference, bool proxy, uint32_t atoms,
                                              uint32_t parent, uint32_t protocol, uint32_t flags, uint32_t mask,
                                              Handle output, uint8_t* count, bool* found, bool* dirty)
{
    const uint32_t type = proxy ? TICK("prxy") : TICK("conn");
    const uint32_t record_size = proxy ? qts_proxy_pref_size : qts_transport_pref_size;
    const uint32_t count_arguments[] = {atoms, parent, type};
    uint32_t children;
    if (!cfp_native_frame(carbon_quicktime_trap_QTCountChildrenOfType, count_arguments, NELEM(count_arguments), &children))
        return paramErr;

    int32_t status = noErr;
    uint16_t matches = 0;
    for (int32_t index = 1; index <= (int16_t)children; ++index) {
        uint32_t atom;
        if (!quicktime_stream_find_atom(atoms, parent, type, (uint32_t)index, false, &atom))
            return paramErr;
        if (!atom)
            continue;
        if (protocol) {
            _Alignas(4) uint32_t id = 0;
            const uint32_t arguments[] = {atoms, atom, 0, US_TO_SYN68K(&id)};
            if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomTypeAndID, arguments, NELEM(arguments), NULL))
                return paramErr;
            if (CL(id) != protocol)
                continue;
        }

        _Alignas(8) uint32_t range[2] = {0};
        const uint32_t result = US_TO_SYN68K(range);
        const uint32_t arguments[] = {atoms, atom, result, result + 4};
        uint32_t error;
        if (!cfp_native_frame(carbon_quicktime_trap_QTGetAtomDataPtr, arguments, NELEM(arguments), &error))
            return paramErr;
        status = (int16_t)error;
        if (status || CL(range[0]) != record_size) {
            const uint32_t remove[] = {atoms, atom};
            if (!cfp_native_frame(carbon_quicktime_trap_QTRemoveAtom, remove, NELEM(remove), NULL))
                return paramErr;
            continue;
        }
        const uint32_t address = CL(range[1]);
        const uint8_t* storage = ROMlib_carbon_try_guest_memory(address, record_size, 0);
        if (!storage)
            return paramErr;
        if (proxy && (quicktime_stream_read_word(storage) & 2)) {
            if (!cfp_native_frame(carbon_quicktime_trap_QTLockContainer, &atoms, 1, NULL))
                return paramErr;
            _Alignas(1) uint8_t changed = 0;
            _Alignas(4) uint32_t id = 0;
            const uint32_t id_arguments[] = {atoms, atom, 0, US_TO_SYN68K(&id)};
            const bool have_id =
                cfp_native_frame(carbon_quicktime_trap_QTGetAtomTypeAndID, id_arguments, NELEM(id_arguments), NULL);
            const uint32_t normalize[] = {atoms, atom, CL(id), address, US_TO_SYN68K(&changed)};
            const bool normalized = have_id && cfp_private(reference, 0x2480, normalize, NELEM(normalize), NULL);
            const bool unlocked = cfp_native_frame(carbon_quicktime_trap_QTUnlockContainer, &atoms, 1, NULL);
            *dirty |= changed != 0;
            if (!normalized || !unlocked)
                return paramErr;
            storage = ROMlib_carbon_try_guest_memory(address, record_size, 0);
            if (!storage)
                return paramErr;
        }
        *found = true;
        uint8_t record[qts_proxy_pref_size];
        memcpy(record, storage, record_size);
        if ((quicktime_stream_read_word(record + (proxy ? 0 : 8)) & mask) != flags)
            continue;
        status = PtrAndHand((Ptr)record, output, record_size);
        if (status)
            return status;
        const uint16_t result_count = CW(++matches);
        memcpy(count, &result_count, sizeof result_count);
    }
    return status;
}

static int carbon_QTSPrefsFindConnectionByType(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[3], count_address = call->words[4];
    Handle output = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
    uint8_t* count = count_address ? ROMlib_carbon_try_guest_memory(count_address, 2, 1) : NULL;
    if (!output || !count) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPrefsFindConnectionByType", 0x2d78, &reference);
    if (mode != 1)
        return mode == 2;

    SetHandleSize(output, 0);
    memset(count, 0, 2);
    uint32_t atoms = 0, parent = 0;
    int32_t status = quicktime_stream_open_setting(&reference, false, &atoms, &parent);
    if (!status) {
        const uint32_t mask = call->words[2];
        bool found = false, dirty = false;
        status = quicktime_stream_scan_settings(&reference, false, atoms, parent, call->words[0],
                                                call->words[1] & mask, mask, output, count, &found, &dirty);
    }
    if (!quicktime_stream_release_preferences(&reference, atoms, false))
        return 0;
    if (status) {
        SetHandleSize(output, 0);
        memset(count, 0, 2);
    }
    call->words[0] = (uint32_t)status;
    return 1;
}


static int carbon_QTSPrefsFindProxyByType(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[3], count_address = call->words[4];
    Handle output = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
    uint8_t* count = count_address ? ROMlib_carbon_try_guest_memory(count_address, 2, 1) : NULL;
    if (!output || !count) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSPrefsFindProxyByType", 0x2548, &reference);
    if (mode != 1)
        return mode == 2;

    SetHandleSize(output, 0);
    memset(count, 0, 2);
    const uint32_t type = call->words[0], mask = call->words[2], flags = call->words[1] & mask;
    int32_t status = noErr;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        uint32_t atoms = 0, parent = 0;
        bool found = false, dirty = false;
        status = quicktime_stream_open_setting(&reference, true, &atoms, &parent);
        if (!status)
            status = quicktime_stream_scan_settings(&reference, true, atoms, parent, type, flags, mask, output,
                                                    count, &found, &dirty);

        const bool retry = attempt == 0 && !found && type && !count[0] && !count[1] && atoms;
        if (retry) {
            _Alignas(1) uint8_t empty_name = 0;
            const uint32_t arguments[] = {type, 0, 2, 0, US_TO_SYN68K(&empty_name)};
            uint32_t added;
            const bool inserted = cfp_native_frame(carbon_QTSPrefsAddProxySetting, arguments, NELEM(arguments), &added)
                                  && !(int16_t)added;
            if (!quicktime_stream_release_preferences(&reference, atoms, dirty || inserted))
                return 0;
            if (inserted)
                continue;
        }
        else if (!quicktime_stream_release_preferences(&reference, atoms, dirty))
            return 0;
        break;
    }

    if (status) {
        SetHandleSize(output, 0);
        memset(count, 0, 2);
    }
    call->words[0] = (uint32_t)status;
    return 1;
}

static bool quicktime_stream_proxy_copy_pascal(uint8_t* target, uint32_t address)
{
    if (!address) {
        *target = 0;
        return true;
    }
    const uint8_t* length = ROMlib_carbon_try_guest_memory(address, 1, 0);
    if (!length)
        return false;
    const unsigned size = *length + 1;
    const void* source = ROMlib_carbon_try_guest_memory(address, size, 0);
    if (!source)
        return false;
    memcpy(target, source, size);
    return true;
}

static int quicktime_stream_proxy_user_info(ROMlib_carbon_ppc_frame* call, bool save)
{
    const char* name = save ? "QTSPrefsAddProxyUserInfo" : "QTSPrefsFindProxyUserInfoByType";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, save ? 0x2abc : 0x2c40, &provider);
    if (mode != 1)
        return mode == 2;

    _Alignas(4) uint8_t entry[512] = {0};
    const uint32_t fields[] = {call->words[3], call->words[4]};
    if (save) {
        if (!quicktime_stream_proxy_copy_pascal(entry, fields[0]) ||
            !quicktime_stream_proxy_copy_pascal(entry + 256, fields[1]))
            return 0;
    } else {
        for (unsigned i = 0; i < NELEM(fields); ++i) {
            if (fields[i]) {
                uint8_t* output = ROMlib_carbon_try_guest_memory(fields[i], 1, 1);
                if (!output)
                    return 0;
                *output = 0;
            }
        }
    }

    _Alignas(4) uint32_t prefs[3] = {0, 0, 0};
    const uint32_t address = US_TO_SYN68K(prefs);
    const uint32_t open[] = {address, address + 4, 0, 0, 0, address + 8};
    uint32_t status, atom;
    if (!cfp_private(&provider, 0x1ebc, open, NELEM(open), &status))
        return 0;
    const uint32_t container = CL(prefs[0]), parent = CL(prefs[2]), type = call->words[0];
    bool ok = true;
    if (!(int16_t)status) {
        ok = quicktime_stream_find_atom(container, parent, type, 1, true, &atom);
        if (ok && save) {
            if (atom && !entry[0]) {
                const uint32_t args[] = {container, atom};
                ok = cfp_native_frame(carbon_quicktime_trap_QTRemoveAtom, args, NELEM(args), NULL);
            } else if (atom) {
                const uint32_t args[] = {container, atom, sizeof entry, US_TO_SYN68K(entry)};
                ok = cfp_native_frame(carbon_quicktime_trap_QTSetAtomData, args, NELEM(args), &status);
            } else if (entry[0]) {
                const uint32_t args[] = {container, parent, type, 1, 0, sizeof entry, US_TO_SYN68K(entry), 0};
                ok = cfp_native_frame(carbon_quicktime_trap_QTInsertChild, args, NELEM(args), &status);
            }
        } else if (ok && atom) {
            uint32_t copy_status;
            const uint32_t args[] = {container, atom, 1, sizeof entry, US_TO_SYN68K(entry), 0};
            ok = cfp_native_frame(carbon_quicktime_trap_QTCopyAtomDataToPtr, args, NELEM(args), &copy_status);
            if (ok && !(int16_t)copy_status) {
                for (unsigned i = 0; i < NELEM(fields); ++i) {
                    const uint8_t* source = entry + i * 256;
                    const unsigned size = source[0] + 1;
                    if (fields[i]) {
                        void* output = ROMlib_carbon_try_guest_memory(fields[i], size, 1);
                        if (!output) {
                            ok = false;
                            break;
                        }
                        memcpy(output, source, size);
                    }
                }
            }
        }
    }
    if (!quicktime_stream_release_preferences(&provider, container, save) || !ok)
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_QTSPrefsAddProxyUserInfo(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_proxy_user_info(call, true);
}

static int carbon_QTSPrefsFindProxyUserInfoByType(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_proxy_user_info(call, false);
}

static int carbon_QTSSURLNeedsNoProxy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSSURLNeedsNoProxy", 0x1250, &provider);
    if (mode != 1)
        return mode == 2;

    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = 4;
    allocation.words[1] = allocation.words[2] = 0;
    if (!carbon_QTSNewHandle(&allocation))
        return 0;
    Handle list = allocation.words[0] ? ROMlib_carbon_try_guest_memory(allocation.words[0], 4, 0) : NULL;
    uint32_t match = 0;
    bool ok = true;
    if (list) {
        ROMlib_carbon_ppc_frame lookup = *call;
        lookup.words[0] = allocation.words[0];
        ok = carbon_QTSPrefsGetNoProxyURLs(&lookup);
        if (ok && !(int16_t)lookup.words[0]) {
            HLock(list);
            const int32_t size = GetHandleSize(list);
            if (size > 8) {
                const char* url_list = (const char*)STARH(list) + 8;
                const void* terminator = memchr(url_list, 0, size - 8);
                const size_t length = terminator ? (const char*)terminator - url_list : (size_t)size - 8;
                if (length) {
                    const uint32_t arguments[] = {call->words[0], call->words[1], US_TO_SYN68K(url_list), length};
                    ok = cfp_private(&provider, 0x1338, arguments, NELEM(arguments), &match);
                }
            }
            HUnlock(list);
        }
        DisposHandle(list);
    }
    call->words[0] = match & 0xff;
    return ok;
}

#endif
