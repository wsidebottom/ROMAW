#ifndef ROMAW_CARBON_QUICKTIME_STREAM_STATE_H
#define ROMAW_CARBON_QUICKTIME_STREAM_STATE_H

static int carbon_QTSInitializeMediaParams(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    if (!address) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(address, 0x4f, 1);
    if (!state)
        return 0;
    memset(state, 0, 0x4f);
    quicktime_stream_write_word(state + 8, 0x10000);
    quicktime_stream_write_word(state + 24, 0x10000);
    quicktime_stream_write_word(state + 40, 0x40000000);
    const uint8_t defaults[] = {0, 0x40, 0x80, 0, 0x80, 0, 0x80, 0, 1, 0, 1, 0};
    memcpy(state + 0x38, defaults, sizeof defaults);
    call->words[0] = 0;
    return 1;
}

static bool quicktime_stream_next_local_id(const ROMlib_carbon_reference* provider, uint32_t* id)
{
    uint32_t globals;
    if (!cfp_private(provider, 0x3ef8, NULL, 0, &globals))
        return false;
    if (!globals) {
        *id = 0x55556789;
        return true;
    }
    uint8_t* state = ROMlib_carbon_try_guest_memory(globals, 12, 1);
    if (!state)
        return false;
    const uint32_t next = quicktime_stream_read_word(state + 8) + 1;
    *id = next ? next : 1;
    quicktime_stream_write_word(state + 8, *id);
    return true;
}

static int carbon_QTSGetLocalUniqueID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSGetLocalUniqueID", 0x4cb8, &provider);
    return mode == 1 ? quicktime_stream_next_local_id(&provider, &call->words[0]) : mode == 2;
}

static int carbon_QTSAutoConfigConnection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSAutoConfigConnection", 0x53b0, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 4, 1) : NULL;
    if (!output)
        return 0;
    _Alignas(4) uint32_t connection = 0;
    const uint32_t result = US_TO_SYN68K(&connection);
    uint32_t status;
    if (!cfp_private(&provider, 0x5458, &result, 1, &status))
        return 0;
    if (!(int16_t)status)
        quicktime_stream_write_word(output, CL(connection));
    call->words[0] = status;
    return 1;
}

static int quicktime_stream_autoconfig_update(ROMlib_carbon_ppc_frame* call, bool cancel)
{
    const char* name = cancel ? "QTSAutoConfigCancel" : "QTSAutoConfigIdle";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, cancel ? 0x5414 : 0x53f0, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t address = call->words[0];
    uint8_t* state = address ? ROMlib_carbon_try_guest_memory(address, 0x24, 1) : NULL;
    if (!state)
        return 0;
    if (!cancel) {
        quicktime_stream_write_word(state + 0x20, call->words[1]);
        return cfp_private(&provider, 0x5598, &address, 1, &call->words[0]);
    }

    _Alignas(4) uint32_t cancelled = 0;
    quicktime_stream_write_word(state + 0x20, US_TO_SYN68K(&cancelled));
    const uint32_t operation = address + 8;
    const uint32_t arguments[] = {address, 7};
    return cfp_private(&provider, 0x5274, &operation, 1, NULL) &&
           cfp_private(&provider, 0x57a4, arguments, NELEM(arguments), &call->words[0]);
}

static int carbon_QTSAutoConfigIdle(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_autoconfig_update(call, false);
}

static int carbon_QTSAutoConfigCancel(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_autoconfig_update(call, true);
}

static void quicktime_stream_version_append(char* text, unsigned capacity, unsigned* used,
                                            const char* suffix, unsigned length)
{
    const unsigned available = capacity - *used - 1;
    const unsigned copy = length < available ? length : available;
    memcpy(text + *used, suffix, copy);
    *used += copy;
    text[*used] = 0;
}

static bool quicktime_stream_version_format(const ROMlib_carbon_reference* provider, uint32_t version,
                                            uint32_t address, unsigned capacity)
{
    if (!capacity)
        return true;
    if (capacity > 256)
        capacity = 256;
    char* output = ROMlib_carbon_try_guest_memory(address, capacity, 1);
    if (!output)
        return false;
    output[0] = 0;
    unsigned used = 0;
    char number[8];
    const unsigned tens = version >> 28, major = (version >> 24) & 15;
    const unsigned minor = (version >> 20) & 15, fix = (version >> 16) & 15;
    const unsigned stage = (version >> 8) & 255;
    unsigned count = tens ? snprintf(number, sizeof number, "%u%u", tens, major) :
                            snprintf(number, sizeof number, "%u", major);
    quicktime_stream_version_append(output, capacity, &used, number, count);

    uint8_t localized[256] = {0};
    uint32_t arguments[] = {US_TO_SYN68K(localized), (uint32_t)(int32_t)-0x4725, 1};
    if (!cfp_private(provider, 0x43fc, arguments, NELEM(arguments), NULL))
        return false;
    quicktime_stream_version_append(output, capacity, &used, (const char*)localized + 1, localized[0]);
    count = snprintf(number, sizeof number, "%u", minor);
    quicktime_stream_version_append(output, capacity, &used, number, count);
    if (fix) {
        quicktime_stream_version_append(output, capacity, &used, (const char*)localized + 1, localized[0]);
        count = snprintf(number, sizeof number, "%u", fix);
        quicktime_stream_version_append(output, capacity, &used, number, count);
    }
    if (stage == 0x20 || stage == 0x40 || stage == 0x60) {
        arguments[2] = stage / 0x20 + 1;
        if (!cfp_private(provider, 0x43fc, arguments, NELEM(arguments), NULL))
            return false;
        quicktime_stream_version_append(output, capacity, &used, (const char*)localized + 1, localized[0]);
    }
    if (stage != 0x80) {
        const unsigned build_tens = (version >> 4) & 15, build_units = version & 15;
        count = build_tens ? snprintf(number, sizeof number, "%u%u", build_tens, build_units) :
                             snprintf(number, sizeof number, "%u", build_units);
        quicktime_stream_version_append(output, capacity, &used, number, count);
    }
    return true;
}

static int carbon_QTSVersionToString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSVersionToString", 0x1af0, &provider);
    if (mode != 1)
        return mode == 2;
    if (!quicktime_stream_version_format(&provider, call->words[0], call->words[2], call->words[1]))
        return 0;
    call->words[0] = call->words[2];
    return 1;
}

static int carbon_QTSGetQTSVersionString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSGetQTSVersionString", 0x1a08, &provider);
    if (mode != 1)
        return mode == 2;
    char* output = ROMlib_carbon_try_guest_memory(call->words[1], 1, 1);
    if (!output)
        return 0;
    *output = 0;

    const uint32_t resource[] = {TICK("vers"), 1};
    uint32_t address;
    if (!cfp_private(&provider, 0x44d4, resource, NELEM(resource), &address))
        return 0;
    if (address) {
        Handle version = ROMlib_carbon_try_guest_memory(address, 4, 0);
        if (!version)
            return 0;
        HLock(version);
        const int32_t size = GetHandleSize(version);
        const uint8_t* bytes = size >= 7 ? (const uint8_t*)STARH(version) : NULL;
        if (bytes && bytes[6] && bytes[6] <= size - 7) {
            output = ROMlib_carbon_try_guest_memory(call->words[1], bytes[6] + 1, 1);
            if (output)
                ROMlib_carbon_p2cstrcpy(output, bytes + 6);
            DisposHandle(version);
            call->words[0] = 0;
            return output != NULL;
        }
        DisposHandle(version);
    }

    LONGINT version = 0;
    const OSErr status = Gestalt(TICK("qtst"), &version);
    if (!status && !quicktime_stream_version_format(&provider, CL(version), call->words[1], call->words[0]))
        return 0;
    call->words[0] = status ? (uint32_t)(int32_t)status : call->words[1];
    return 1;
}

static int carbon_QTSPresSettingsDialogWithFilters(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_component(call, "QTSPresSettingsDialogWithFilters", 0xc884,
                                      0x904, 0444444, qts_component_stream);
}

static int carbon_QTSPresGetSettingsAsText(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSPresGetSettingsAsText";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, 0xc790, &provider);
    if (mode != 1)
        return mode == 2;

    _Alignas(4) uint32_t record = 0;
    const uint32_t lookup[] = {call->words[0], call->words[1], US_TO_SYN68K(&record)};
    uint32_t status;
    if (!cfp_private(&provider, 0xbe00, lookup, NELEM(lookup), &status))
        return 0;
    if ((int16_t)status) {
        call->words[0] = (uint32_t)(int32_t)(int16_t)status;
        return 1;
    }

    const uint8_t* state = ROMlib_carbon_try_guest_memory(CL(record), 12, 0);
    if (!state)
        return 0;
    const uint32_t component = quicktime_stream_read_word(state + 8);
    if (!ROMlib_component_can_dispatch(component))
        return ROMlib_carbon_invoke_frame(provider.function, call);

    void* output = call->words[4] ? ROMlib_carbon_try_guest_memory(call->words[4], 4, 1) : NULL;
    if (call->words[4] && !output)
        return 0;
    _Alignas(4) uint32_t settings[] = {CL(call->words[2]), CL(call->words[3] ? call->words[3] : TICK("set1")),
                                       0, CL(call->words[5]), CL(call->words[6])};
    ROMlib_carbon_ppc_frame request = *call;
    request.words[0] = component;
    request.words[2] = TICK("sttx");
    request.words[3] = US_TO_SYN68K(settings);
    if (!carbon_component_message(&request, 0x514, 0444))
        return 0;
    if (output)
        quicktime_stream_write_word(output, CL(settings[2]));
    call->words[0] = request.words[0];
    return 1;
}

static int quicktime_stream_sound_channel(ROMlib_carbon_ppc_frame* call, bool acquire)
{
    const char* name = acquire ? "QTSAcquireSoundSGChannel" : "QTSReleaseSoundSGChannel";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, acquire ? 0xc96c : 0xca14, &provider);
    if (mode != 1)
        return mode == 2;

    const uint32_t create = 1;
    uint32_t registry;
    if (!cfp_private(&provider, qts_presentation_registry, &create, 1, &registry))
        return 0;
    if (!registry) {
        call->words[0] = (uint32_t)(int32_t)-0x1519;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(registry, 12, 1);
    if (!state)
        return 0;
    const uint32_t record = registry + 4;
    uint32_t channel = quicktime_stream_read_word(state + 4);
    const uint32_t owners = quicktime_stream_read_word(state + 8);
    uint32_t status = 0;
    if (acquire) {
        if (owners)
            status = (uint32_t)(int32_t)-0x1519;
        else {
            void* result = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 4, 1) : NULL;
            void* reserved = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
            if (!result || (call->words[1] && !reserved))
                return 0;
            if (!channel && !cfp_private(&provider, 0xcb28, &record, 1, &status))
                return 0;
            if (!(int16_t)status) {
                channel = quicktime_stream_read_word(state + 4);
                quicktime_stream_write_word(state + 8, owners + 1);
                quicktime_stream_write_word(result, channel);
                if (reserved)
                    quicktime_stream_write_word(reserved, 0);
            }
        }
    } else {
        if (call->words[0] != channel)
            status = (uint32_t)(int32_t)-0x151a;
        else if (!owners)
            status = (uint32_t)(int32_t)-0x1519;
        else {
            quicktime_stream_write_word(state + 8, owners - 1);
            if (!cfp_private(&provider, 0xcbc8, &record, 1, NULL))
                return 0;
        }
    }
    call->words[0] = status;
    return 1;
}

static int carbon_QTSAcquireSoundSGChannel(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_sound_channel(call, true);
}

static int carbon_QTSReleaseSoundSGChannel(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_sound_channel(call, false);
}

static OSErr quicktime_stream_convert_to_utf8(const ROMlib_carbon_reference* provider,
                                             const uint8_t* input, uint32_t length, uint32_t handle)
{
    uint16_t lead = 0;
    _Alignas(4) uint32_t surrogate = 0;
    for (uint32_t i = 0; i < length; ++i) {
        const int16_t kind = CharByte((Ptr)input, (int16_t)i);
        const uint16_t byte = (uint16_t)(int16_t)(int8_t)input[i];
        if (kind == -1) {
            lead = byte;
        } else if (!kind || kind == 1 || kind == 2) {
            const uint16_t value = kind ? (uint16_t)((lead << 8) | byte) : byte;
            const uint32_t arguments[] = {value, US_TO_SYN68K(&surrogate), handle};
            uint32_t status;
            if (!cfp_private(provider, 0x644, arguments, NELEM(arguments), &status))
                return paramErr;
            if ((int16_t)status)
                return (int16_t)status;
        }
    }
    return noErr;
}

static OSErr quicktime_stream_convert_from_utf8(const uint8_t* input, uint32_t length, Handle output, bool double_byte)
{
    static const uint32_t offsets[] = {0, 0x3080, 0xe2080, 0x3c82080, 0xfa082080, 0x82082080};
    uint32_t used = 0;
    while (length) {
        const unsigned first = input[0];
        const unsigned width = first < 0xc0 ? 1 : first < 0xe0 ? 2 : first < 0xf0 ? 3 :
                               first < 0xf8 ? 4 : first < 0xfc ? 5 : 6;
        if (width > length)
            return paramErr;
        uint32_t value = 0;
        for (unsigned i = 0; i < width; ++i)
            value = (value << 6) + input[i];
        value -= offsets[width - 1];
        if ((value & 0xffffff00u) == 0xff00)
            value &= 0xffff00ffu;
        input += width;
        length -= width;

        unsigned bytes = 1;
        uint16_t units[2];
        if (value <= 0x7f || (!double_byte && value <= 0xff)) {
            units[0] = (uint16_t)value;
        } else if (double_byte && value <= 0xffff) {
            units[0] = CW((uint16_t)value);
            bytes = 2;
        } else if (value >= 0x10000 && value <= 0x10ffff) {
            value -= 0x10000;
            units[0] = CW((uint16_t)(0xd800 | (value >> 10)));
            units[1] = CW((uint16_t)(0xdc00 | (value & 0x3ff)));
            bytes = 4;
        } else if (double_byte && value > 0x10ffff) {
            units[0] = CW(0xfffd);
            bytes = 2;
        } else {
            continue;
        }
        if (used > INT32_MAX - bytes)
            return memFullErr;
        SetHandleSize(output, used + bytes);
        const OSErr status = MemError();
        if (status)
            return status;
        uint8_t* data = (uint8_t*)STARH(output);
        if (bytes == 1)
            data[used] = (uint8_t)units[0];
        else
            memcpy(data + used, units, bytes);
        used += bytes;
    }
    return noErr;
}

static int quicktime_stream_convert_text(ROMlib_carbon_ppc_frame* call, bool from_utf8)
{
    const char* name = from_utf8 ? "QTSConvertUTF8ToBuffer" : "QTSConvertBufferToUTF8";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, from_utf8 ? 0x988 : 0x848, &provider);
    if (mode != 1)
        return mode == 2;
    const bool double_byte = from_utf8 && (uint8_t)C_GetEnvirons(0x24);
    const uint32_t length = call->words[1];
    if (!call->words[0] || !call->words[2] || length > INT32_MAX) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    void* result = ROMlib_carbon_try_guest_memory(call->words[2], 4, 1);
    if (!result)
        return 0;

    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = allocation.words[1] = allocation.words[2] = 0;
    if (!carbon_QTSNewHandle(&allocation))
        return 0;
    OSErr status = MemError();
    Handle output = allocation.words[0] ? ROMlib_carbon_try_guest_memory(allocation.words[0], 4, 0) : NULL;
    if (!output && !status)
        status = memFullErr;
    if (!status && length) {
        const uint8_t* input = ROMlib_carbon_try_guest_memory(call->words[0], length, 0);
        if (!input)
            status = paramErr;
        else if (from_utf8)
            status = quicktime_stream_convert_from_utf8(input, length, output, double_byte);
        else
            status = quicktime_stream_convert_to_utf8(&provider, input, length, allocation.words[0]);
    }
    if (status && output)
        DisposHandle(output);
    quicktime_stream_write_word(result, status ? 0 : allocation.words[0]);
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSConvertBufferToUTF8(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_convert_text(call, false);
}

static int carbon_QTSConvertUTF8ToBuffer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_convert_text(call, true);
}

static int carbon_QTSGetStreamMediaComponent(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSGetStreamMediaComponent";
    const uint32_t id = call->words[0];
    uint32_t record, status;
    const int mode = quicktime_stream_lookup(call, name, 0xc4d0, qts_lookup_stream_owner, &record, &status);
    if (mode != 1)
        return mode == 2;
    call->words[0] = 0;
    if (status || !record)
        return 1;

    ROMlib_carbon_reference provider;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &provider))
        return 0;
    _Alignas(4) uint8_t cursor[16] = {0};
    _Alignas(4) uint32_t item[2] = {0, 0};
    const uint32_t iterator = US_TO_SYN68K(cursor);
    const uint32_t open[] = {iterator, record + 0x10, 0};
    if (!cfp_private(&provider, 0x18bc0, open, NELEM(open), NULL))
        return 0;
    const uint32_t next[] = {iterator, US_TO_SYN68K(item)};
    bool ok;
    while ((ok = cfp_private(&provider, 0x18cfc, next, NELEM(next), &status)) && (uint8_t)status) {
        if (CL(item[0]) == id) {
            call->words[0] = CL(item[1]);
            break;
        }
    }
    return cfp_private(&provider, 0x18c48, &iterator, 1, NULL) && ok;
}

static int carbon_QTSGetQTSUserAgentExtraTags(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSGetQTSUserAgentExtraTags", 0x1820, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    if (!output)
        return 0;
    quicktime_stream_write_word(output, 0);

    _Alignas(4) uint8_t builder[32] = {0};
    const uint32_t address = US_TO_SYN68K(builder);
    const uint32_t create[] = {0, address};
    uint32_t status, string = 0;
    bool ok = cfp_private(&provider, 0x196ac, create, NELEM(create), &status);
    if (!ok)
        return 0;
    if (!(int16_t)status)
        ok = cfp_private(&provider, 0x18d0, &address, 1, &status);
    if (ok && !(int16_t)status)
        ok = cfp_private(&provider, 0x19708, &address, 1, &status);
    if (ok && !(int16_t)status) {
        ok = cfp_private(&provider, 0x19728, &address, 1, &string);
        const uint32_t result[] = {string, call->words[1]};
        if (ok)
            ok = cfp_private(&provider, 0x17a40, result, NELEM(result), &status);
    }
    if (!cfp_private(&provider, 0x196e8, &address, 1, NULL) || !ok)
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_qts_debugf(ROMlib_carbon_ppc_frame* call)
{
    /* The reference only spills the incoming variadic registers. */
    if (!call->stack || call->stack > UINT32_MAX - 0x37)
        return 0;
    uint8_t* spill = ROMlib_carbon_try_guest_memory(call->stack + 0x1c, 7 * 4, 1);
    if (!spill)
        return 0;
    for (unsigned i = 1; i < 8; ++i)
        quicktime_stream_write_word(spill + (i - 1) * 4, call->words[i]);
    return 1;
}

static int carbon_QTSMacsBugAddLogEntry(ROMlib_carbon_ppc_frame* call)
{
    const void* debugger_slot = ROMlib_carbon_try_guest_memory(0xdf8, 4, 0);
    if (!debugger_slot)
        return 0;
    const uint32_t log = quicktime_stream_read_word(debugger_slot);
    if (!log)
        return 1;

    enum { record_size = 38, last_index = 4998 };
    uint8_t* state = ROMlib_carbon_try_guest_memory(log, 6, 1);
    const uint8_t* message = ROMlib_carbon_try_guest_memory(call->words[0], 32, 0);
    if (!state || !message)
        return 0;
    uint16_t index_be;
    memcpy(&index_be, state + 4, sizeof index_be);
    const unsigned previous = CW(index_be);
    if (previous > last_index)
        return 0;
    const unsigned index = previous == last_index ? 1 : previous + 1;
    if (log > UINT32_MAX - (index + 1) * record_size)
        return 0;
    uint8_t* records = ROMlib_carbon_try_guest_memory(log, (index + 1) * record_size, 1);
    if (!records)
        return 0;
    uint8_t* prior = records + (index - 1) * record_size;
    if (quicktime_stream_read_word(prior) == call->words[1] && !memcmp(prior + 6, message, 16)) {
        uint16_t repeats;
        memcpy(&repeats, prior + 4, sizeof repeats);
        repeats = CW((uint16_t)(CW(repeats) + 1));
        memcpy(prior + 4, &repeats, sizeof repeats);
        index_be = CW((uint16_t)(index - 1));
    } else {
        uint8_t* entry = records + index * record_size;
        memmove(entry + 6, message, 32);
        quicktime_stream_write_word(entry, call->words[1]);
        memset(entry + 4, 0, 2);
        index_be = CW((uint16_t)index);
    }
    memcpy(state + 4, &index_be, sizeof index_be);
    return 1;
}

#endif
