/*+===================================================================
  File:      appletalk_nav_companion.h

  Summary:   Native System 9 AppleTalk Navigation Real operations.

  Classes:   None.

  Functions: Private AppleTalk Navigation Real PowerPC frame handlers.

  Origin:    System 9 AppleTalk Navigation Real fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_APPLETALK_NAV_COMPANION_H
#define ROMAW_CARBON_APPLETALK_NAV_COMPANION_H

static int appletalk_nav_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                             ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("AppleTalk Navigation Real", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x7e28 && reference->toc &&
        reference->toc_offset == 0x0 && reference->toc_size == 0x1308)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int appletalk_result(ROMlib_carbon_ppc_frame* call, uint32 value)
{
    call->words[0] = value;
    return 1;
}

static const Byte* appletalk_pascal_string(uint32 address)
{
    const Byte* head = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    return head ? ROMlib_carbon_try_guest_memory(address, *head + 1, 0) : NULL;
}

enum appletalk_match_kind { at_exact, at_prefix, at_suffix, at_substring };

static int appletalk_match(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset,
                           enum appletalk_match_kind kind, bool negate)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* text = appletalk_pascal_string(call->words[0]);
    const Byte* query = appletalk_pascal_string(call->words[1]);
    if (!text || !query)
        return appletalk_result(call, 0);

    const unsigned length = text[0], sought = query[0];
    if (sought > length || (kind == at_exact && length != sought))
        return appletalk_result(call, negate);
    const unsigned first = kind == at_suffix ? length - sought : 0;
    const unsigned last = kind == at_substring ? length - sought : first;
    _Alignas(8) Str255 candidate;
    candidate[0] = (Byte)sought;
    const uint32 arguments[] = {call->words[1], US_TO_SYN68K(candidate), 0, 1};
    bool matched = false;
    for (unsigned i = first; i <= last && !matched; ++i) {
        uint32 equal;
        memcpy(candidate + 1, text + 1 + i, sought);
        if (!cfp_private(&ref, 0x6f80, arguments, NELEM(arguments), &equal))
            return 0;
        matched = (Byte)equal != 0;
    }
    return appletalk_result(call, matched != negate);
}

static int carbon_appletalk_nav_ATIs(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATIs", 0x1ab0, at_exact, false);
}

static int carbon_appletalk_nav_ATStartsWith(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATStartsWith", 0x1adc, at_prefix, false);
}

static int carbon_appletalk_nav_ATEndsWith(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATEndsWith", 0x1b50, at_suffix, false);
}

static int carbon_appletalk_nav_ATContains(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATContains", 0x1bcc, at_substring, false);
}

static int carbon_appletalk_nav_ATIsNot(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATIsNot", 0x1c6c, at_exact, true);
}

static int carbon_appletalk_nav_ATDoesntStartWith(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATDoesntStartWith", 0x1c98, at_prefix, true);
}

static int carbon_appletalk_nav_ATDoesntEndWith(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATDoesntEndWith", 0x1cc4, at_suffix, true);
}

static int carbon_appletalk_nav_ATDoesntContain(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_match(call, "ATDoesntContain", 0x1cf0, at_substring, true);
}

static bool appletalk_find_byte(uint32 address, Byte delimiter, uint32* found)
{
    *found = 0;
    for (uint32 position = address; position; ++position) {
        const Byte* value = ROMlib_carbon_try_guest_memory(position, 1, 0);
        if (!value)
            return false;
        if (*value == delimiter) {
            *found = position;
            return true;
        }
        if (!*value)
            return true;
    }
    return address == 0;
}

static bool appletalk_store_span(uint32 start, uint32 end, uint32 pointer, uint32 length)
{
    return (!pointer || cfp_write(pointer, start)) && (!length || cfp_write(length, end - start));
}

static int carbon_appletalk_nav_FindSeparator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("FindSeparator", 0x479c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 found;
    return appletalk_find_byte(call->words[0], (Byte)call->words[1], &found) && appletalk_result(call, found);
}

static int carbon_appletalk_nav_FindSchemeInURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("FindSchemeInURL", 0x47c0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 url = call->words[0];
    uint32 separator;
    return appletalk_find_byte(url, ':', &separator) &&
           (!separator || appletalk_store_span(url, separator, call->words[1], call->words[2])) &&
           appletalk_result(call, separator != 0);
}

static int carbon_appletalk_nav_FindHostInURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("FindHostInURL", 0x4828, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 separator;
    if (!appletalk_find_byte(call->words[0], ':', &separator))
        return 0;
    const Byte* rest = separator ? ROMlib_carbon_try_guest_memory(separator + 1, 3, 0) : NULL;
    if (!rest || rest[0] != '/' || rest[1] != '/' || rest[2] == 0)
        return appletalk_result(call, 0);
    const uint32 start = separator + 3;
    uint32 end;
    return appletalk_find_byte(start, '/', &end) && (end || appletalk_find_byte(start, 0, &end)) &&
           appletalk_store_span(start, end, call->words[1], call->words[2]) && appletalk_result(call, 1);
}

static Byte appletalk_lowercase(Byte value)
{
    return value >= 'A' && value <= 'Z' ? value - 'A' + 'a' : value;
}

static int appletalk_url_scheme(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, const char* name,
                                bool allow_secure)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    uint32 separator;
    if (!appletalk_find_byte(address, ':', &separator))
        return 0;
    if (!separator)
        return appletalk_result(call, 0);
    const uint32 count = separator - address;
    const size_t length = strlen(name);
    const Byte* scheme = ROMlib_carbon_try_guest_memory(address, count ? count : 1, 0);
    if (!scheme ||
        (count != length && !(allow_secure && count == length + 1 && appletalk_lowercase(scheme[length]) == 's')))
        return appletalk_result(call, 0);
    for (size_t i = 0; i < length; ++i)
        if (appletalk_lowercase(scheme[i]) != (Byte)name[i])
            return appletalk_result(call, 0);
    return appletalk_result(call, 1);
}

static int carbon_appletalk_nav_IsFTPURL(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_url_scheme(call, "IsFTPURL", 0x49bc, "ftp", false);
}

static int carbon_appletalk_nav_IsHTTPURL(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_url_scheme(call, "IsHTTPURL", 0x4a54, "http", true);
}

static int carbon_appletalk_nav_IsRTSPURL(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_url_scheme(call, "IsRTSPURL", 0x4b24, "rtsp", false);
}

static int carbon_appletalk_nav_IsAppleTalkURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("IsAppleTalkURL", 0x1f6c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0], toc = US_TO_SYN68K(ref.toc);
    uint32 configuration, separator, terminator;
    if (!cfp_get(toc + 0x1a0, &configuration) || !configuration ||
        !appletalk_find_byte(configuration + 5, 0, &terminator) || !appletalk_find_byte(address, ':', &separator))
        return 0;
    if (!separator || separator - address != terminator - (configuration + 5))
        return appletalk_result(call, 0);
    const uint32 length = separator - address;
    const Byte* expected = ROMlib_carbon_try_guest_memory(configuration + 5, length, 0);
    const Byte* found = ROMlib_carbon_try_guest_memory(address, length, 0);
    const Byte* character_map = (const Byte*)ref.toc + 0x7ec;
    if (!expected || !found)
        return 0;
    for (uint32 i = 0; i < length; ++i) {
        const int actual = found[i] == 255 ? -1 : character_map[found[i]];
        const int wanted = expected[i] == 255 ? -1 : character_map[expected[i]];
        if (actual != wanted)
            return appletalk_result(call, 0);
    }
    return appletalk_result(call, 1);
}

static Byte appletalk_hex_value(Byte value)
{
    if (value >= '0' && value <= '9')
        return value - '0';
    value = appletalk_lowercase(value);
    return value >= 'a' && value <= 'f' ? value - 'a' + 10 : 0;
}

static size_t appletalk_decode(const Byte* input, size_t length, Byte* output)
{
    size_t written = 0;
    for (size_t i = 0; i < length; ++i) {
        Byte value = input[i];
        if (value == '%' && length - i >= 3) {
            value = 16 * appletalk_hex_value(input[i + 1]) + appletalk_hex_value(input[i + 2]);
            i += 2;
        }
        output[written++] = value;
    }
    return written;
}

static int carbon_appletalk_nav_DecodeURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("DecodeURL", 0x4478, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const int16 length = (int16)call->words[1];
    if (length <= 0)
        return toolbox_utils_write_half(call->words[3], 0);
    const Byte* source = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    Byte* output = ROMlib_carbon_guest_memory(call->words[2], length, 1);
    if (!source || !output || !ROMlib_carbon_guest_memory(call->words[3], 2, 1))
        return 0;
    if (call->words[2] > call->words[0] && call->words[2] - call->words[0] < (uint32)length) {
        Ptr buffer = NewPtr(length);
        if (!buffer)
            return 0;
        memcpy(buffer, source, length);
        const size_t count = appletalk_decode((const Byte*)buffer, length, output);
        DisposPtr(buffer);
        return toolbox_utils_write_half(call->words[3], count);
    }
    return toolbox_utils_write_half(call->words[3], appletalk_decode(source, length, output));
}

static int carbon_appletalk_nav_DecodeURLStr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("DecodeURLStr", 0x4950, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* input = appletalk_pascal_string(call->words[0]);
    Byte* string = input ? ROMlib_carbon_guest_memory(call->words[0], input[0] + 1, 1) : NULL;
    if (!string)
        return 0;
    string[0] = (Byte)appletalk_decode(string + 1, string[0], string + 1);
    return 1;
}

static bool appletalk_is_running(const ROMlib_carbon_reference* ref, bool* running)
{
    const uint32 driver = (int32)-10;
    uint32 handle, control;
    uint16 flags;
    *running = false;
    if (!cfp_private(ref, 0x71d8, &driver, 1, &handle))
        return false;
    if (!handle)
        return true;
    if (!cfp_get(handle, &control) || !control || !toolbox_utils_read_half(control + 4, &flags))
        return false;
    *running = (flags & 0x20) != 0;
    return true;
}

static int carbon_appletalk_nav_ATAppleTalkIsOn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATAppleTalkIsOn", 0x1d9c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool running;
    return appletalk_is_running(&ref, &running) && appletalk_result(call, running);
}

static int carbon_appletalk_nav_ATNetworkHasZones(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATNetworkHasZones", 0x1d6c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool running;
    if (!appletalk_is_running(&ref, &running))
        return 0;
    uint32 globals;
    if (running && !cfp_get(0x2d8, &globals))
        return 0;
    const Byte* zones = running && globals ? ROMlib_carbon_guest_memory(globals + 0x19, 1, 0) : NULL;
    return appletalk_result(call, zones && *zones);
}

enum { appletalk_bad_enumerator = 2, appletalk_zone_vtable = 0x714, appletalk_nbp_vtable = 0x6ec };

static bool appletalk_transport_available(const ROMlib_carbon_reference* ref, bool* available)
{
    const uint32 toc = US_TO_SYN68K(ref->toc);
    Byte* state = ROMlib_carbon_guest_memory(toc + 0x1fa, 2, 1);
    if (!state)
        return false;
    if (!state[0]) {
        _Alignas(8) uint32 attributes = 0;
        const uint32 arguments[] = {TICK("otan"), US_TO_SYN68K(&attributes)};
        uint32 status;
        if (!cfp_private(ref, 0x7028, arguments, NELEM(arguments), &status))
            return false;
        state[1] = !(OSErr)status && (CL(attributes) & 5) == 5;
        state[0] = 1;
    }
    *available = state[1] == 1;
    return true;
}

static int carbon_appletalk_nav_ATInitNavigationAPI(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATInitNavigationAPI", 0x148c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    const uint32 flags = 3;
    return appletalk_transport_available(&ref, &available) &&
           (!available || cfp_private(&ref, 0x6e84, &flags, 1, NULL)) && appletalk_result(call, 0);
}

static int carbon_appletalk_nav_ATCloseNavigationAPI(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATCloseNavigationAPI", 0x14d8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool available;
    const uint32 destroy = 1;
    uint32 transport;
    return appletalk_transport_available(&ref, &available) &&
           (!available ||
            (cfp_get(US_TO_SYN68K(ref.toc) + 0x18c, &transport) && cfp_private(&ref, 0x7070, &transport, 1, NULL))) &&
           cfp_private(&ref, 0x2594, &destroy, 1, NULL);
}

static int appletalk_create_enumerator(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool zones)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const unsigned count = zones ? 5 : 3;
    const uint32 result = call->words[count];
    if (!ROMlib_carbon_guest_memory(result, 4, 1))
        return appletalk_result(call, appletalk_bad_enumerator);

    bool available;
    if (!appletalk_transport_available(&ref, &available))
        return 0;
    const uint32 size = zones ? 16 : 8;
    uint32 object = 0;
    if (available && !cfp_private(&ref, 0x2494, &size, 1, &object))
        return 0;
    uint32 status = appletalk_bad_enumerator;
    if (object) {
        const uint32 table = US_TO_SYN68K(ref.toc) + (zones ? appletalk_zone_vtable : appletalk_nbp_vtable);
        uint32 arguments[6] = {object};
        memcpy(arguments + 1, call->words, count * sizeof *arguments);
        if (!cfp_clear(object, size) || !cfp_write(object, table) ||
            !cfp_private(&ref, zones ? 0x2b10 : 0x2d80, arguments, count + 1, &status))
            return 0;
    }
    return cfp_write(result, object) && appletalk_result(call, status);
}

static int carbon_appletalk_nav_ATCreateZonesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_create_enumerator(call, "ATCreateZonesEnumerator", 0x1510, true);
}

static int carbon_appletalk_nav_ATCreateNBPEntitiesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_create_enumerator(call, "ATCreateNBPEntitiesEnumerator", 0x17e8, false);
}

static int appletalk_enum_state(const ROMlib_carbon_reference* ref, uint32 object, bool zones,
                                ROMlib_carbon_ppc_frame* call, uint32* state)
{
    uint32 table;
    if (!cfp_get(object, &table))
        return 0;
    if (table != US_TO_SYN68K(ref->toc) + (zones ? appletalk_zone_vtable : appletalk_nbp_vtable))
        return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
    return cfp_get(object + 4, state) ? 1 : 0;
}

static int appletalk_delete_enumerator(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool zones)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 slot = call->words[0];
    uint32 object, state;
    if (!slot || !cfp_get(slot, &object) || !object)
        return appletalk_result(call, appletalk_bad_enumerator);
    disposition = appletalk_enum_state(&ref, object, zones, call, &state);
    if (disposition != 1)
        return disposition == 2;

    const uint32 arguments[] = {state, 1};
    const uint32 base = US_TO_SYN68K(ref.toc) + (zones ? 0x6bc : 0x694);
    return (!state || cfp_private(&ref, zones ? 0x3c74 : 0x368, arguments, NELEM(arguments), NULL)) &&
           cfp_write(object, base) && cfp_private(&ref, 0x24f4, &object, 1, NULL) && cfp_write(slot, 0) &&
           appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATDeleteZonesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_delete_enumerator(call, "ATDeleteZonesEnumerator", 0x173c, true);
}

static int carbon_appletalk_nav_ATDeleteNBPEntitiesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_delete_enumerator(call, "ATDeleteNBPEntitiesEnumerator", 0x1a04, false);
}

static int appletalk_enum_list(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool zones)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state, list;
    disposition = appletalk_enum_state(&ref, object, zones, call, &state);
    if (disposition != 1)
        return disposition == 2;
    return state && cfp_get(state + (zones ? 0xe : 0xb68), &list) && cfp_write(call->words[1], list) &&
           appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATGetZonesListPtr(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_enum_list(call, "ATGetZonesListPtr", 0x16b4, true);
}

static int carbon_appletalk_nav_ATGetNBPEntitiesListPtr(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_enum_list(call, "ATGetNBPEntitiesListPtr", 0x1930, false);
}

static bool appletalk_write_byte(uint32 address, Byte value)
{
    Byte* output = ROMlib_carbon_guest_memory(address, 1, 1);
    if (!output)
        return false;
    *output = value;
    return true;
}

static int carbon_appletalk_nav_ATGetZonesCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATGetZonesCount", 0x15b4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], finished = call->words[1], count = call->words[2];
    if (!object)
        return appletalk_write_byte(finished, 0) && cfp_write(count, 0) &&
               appletalk_result(call, appletalk_bad_enumerator);
    uint32 state, answer;
    uint16 size;
    disposition = appletalk_enum_state(&ref, object, true, call, &state);
    if (disposition != 1)
        return disposition == 2;
    return state && cfp_private(&ref, 0x3d3c, &state, 1, &answer) && toolbox_utils_read_half(state + 0xc, &size) &&
           appletalk_write_byte(finished, (Byte)answer) && cfp_write(count, (int16)size) &&
           appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATGetNBPEntitiesCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATGetNBPEntitiesCount", 0x18b8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state, status, pending, secondary, count;
    disposition = appletalk_enum_state(&ref, object, false, call, &state);
    if (disposition != 1)
        return disposition == 2;
    if (!state || !cfp_get(state, &status) || !cfp_get(state + 0xb50, &pending) ||
        !cfp_get(state + 0xbee, &secondary) || !cfp_get(state + 0xb78, &count))
        return 0;
    const Byte* scanning = ROMlib_carbon_guest_memory(state + 0xbfa, 1, 0);
    return scanning && appletalk_write_byte(call->words[1], !pending && (!secondary || *scanning)) &&
           cfp_write(call->words[2], count) && appletalk_result(call, status);
}

static int carbon_appletalk_nav_ATGetMachineZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATGetMachineZone", 0x160c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[1];
    if (!object)
        return appletalk_write_byte(output, 0) && appletalk_result(call, appletalk_bad_enumerator);
    uint32 state;
    disposition = appletalk_enum_state(&ref, object, true, call, &state);
    if (disposition != 1)
        return disposition == 2;
    const Byte* zone = state ? appletalk_pascal_string(state + 0x12) : NULL;
    return zone && cfp_move(output, state + 0x12, zone[0] + 1) && appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATGetIndexedZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATGetIndexedZone", 0x1660, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[2];
    if (!appletalk_write_byte(output, 0))
        return 0;
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state, list;
    uint16 count;
    disposition = appletalk_enum_state(&ref, object, true, call, &state);
    if (disposition != 1)
        return disposition == 2;
    if (!state || !toolbox_utils_read_half(state + 0xc, &count) || !cfp_get(state + 0xe, &list))
        return 0;
    const uint32 index = call->words[1];
    if (!list || !index || (int16)count <= 0 || index > (uint16)count)
        return appletalk_result(call, noErr);
    uint32 zone;
    if (!cfp_get(list + 4 * (index - 1), &zone))
        return 0;
    const Byte* name = appletalk_pascal_string(zone);
    return name && cfp_move(output, zone, name[0] + 1) && appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATGetIndexedNBPEntity(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATGetIndexedNBPEntity", 0x18f4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state;
    disposition = appletalk_enum_state(&ref, object, false, call, &state);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) Byte socket[8] = {0};
    const uint32 socket_address = US_TO_SYN68K(socket);
    const uint32 arguments[] = {state, call->words[1], call->words[4], call->words[3], call->words[2], socket_address};
    uint32 status;
    if (!state || !cfp_private(&ref, 0x8fc, arguments, NELEM(arguments), &status))
        return 0;
    if (status)
        return appletalk_result(call, 1);
    return cfp_move(call->words[5], socket_address + 2, 4) && appletalk_result(call, noErr);
}

static const Byte* appletalk_c_string(uint32 start, uint32* length)
{
    uint32 end;
    if (!start || !appletalk_find_byte(start, 0, &end) || end < start)
        return NULL;
    *length = end - start;
    return ROMlib_carbon_try_guest_memory(start, *length + 1, 0);
}

static size_t appletalk_encode(const Byte* source, size_t length, const Byte* special, Byte* output, size_t capacity)
{
    static const Byte hex[] = "0123456789abcdef";
    size_t written = 0;
    for (size_t i = 0; i < length && written < capacity; ++i) {
        const Byte value = source[i];
        if (special && !value)
            break;
        if (special && strchr((const char*)special, value)) {
            if (capacity - written < 3)
                break;
            output[written++] = '%';
            output[written++] = hex[value >> 4];
            output[written++] = hex[value & 15];
        }
        else
            output[written++] = value;
    }
    return written;
}

static int carbon_appletalk_nav_EncodeString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("EncodeString", 0x473c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte* input = appletalk_pascal_string(call->words[0]);
    uint32 special_length;
    const Byte* special = call->words[1] ? appletalk_c_string(call->words[1], &special_length) : NULL;
    if (!input || (call->words[1] && !special))
        return 0;
    Str255 encoded;
    encoded[0] = (Byte)appletalk_encode(input + 1, input[0], special, encoded + 1, sizeof encoded - 1);
    Byte* output = ROMlib_carbon_guest_memory(call->words[2], encoded[0] + 1, 1);
    if (!output)
        return 0;
    memcpy(output, encoded, encoded[0] + 1);
    return 1;
}

static size_t appletalk_trailing_start(const Byte* text, size_t length, const Byte* special)
{
    size_t first = length;
    while (first > 2 && strchr((const char*)special, text[first - 1]))
        --first;
    if (first == length && length && text[length - 1] == '/')
        return length - 1;
    return first;
}

static int carbon_appletalk_nav_EncodeTrailingInvisibles(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("EncodeTrailingInvisibles", 0x4588, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 set, length, ignored;
    const uint32 address = call->words[0];
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x1b4, &set))
        return 0;
    const Byte* special = appletalk_c_string(set, &ignored);
    const Byte* url = appletalk_c_string(address, &length);
    if (!url || !special)
        return 0;
    const size_t first = appletalk_trailing_start(url, length, special);
    if (first == length)
        return 1;
    const size_t size = ((size_t)length - first) * 3 + 1;
    if (size > INT32_MAX)
        return 0;
    Ptr buffer = NewPtr((Size)size);
    if (!buffer)
        return 0;
    const Byte* escape = first + 1 == length && url[first] == '/' ? (const Byte*)"/" : special;
    const size_t count = appletalk_encode(url + first, length - first, escape, (Byte*)buffer, size - 1);
    Byte* output = ROMlib_carbon_guest_memory(address + (uint32)first, count + 1, 1);
    if (output) {
        memcpy(output, buffer, count);
        output[count] = 0;
    }
    DisposPtr(buffer);
    return output != NULL;
}

static int carbon_appletalk_nav_NewAppleTalkURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("NewAppleTalkURL", 0x1e40, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 set, trailing;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x1a0, &set) || !cfp_get(US_TO_SYN68K(ref.toc) + 0x1b4, &trailing))
        return 0;
    uint32 length, ignored;
    const Byte* scheme = appletalk_c_string(set + 5, &length);
    const Byte* prefix = appletalk_c_string(set + 8, &ignored);
    const Byte* slash = appletalk_c_string(set + 11, &ignored);
    const Byte* special = appletalk_c_string(trailing, &ignored);
    const Byte* ordinary = appletalk_c_string(set, &ignored);
    const Byte* zone = appletalk_c_string(set + 2, &ignored);
    if (!scheme || !prefix || !slash || !special || !ordinary || !zone || length > 64 ||
        strlen((const char*)prefix) > 16 || strlen((const char*)slash) > 16)
        return 0;
    Byte joined[1024];
    memcpy(joined, scheme, length);
    size_t used = length;
    for (unsigned i = 0; i < 3; ++i) {
        const Byte* part = appletalk_pascal_string(call->words[i]);
        if (!part)
            return appletalk_result(call, 0);
        if (i == 2 && part[0] == 0)
            continue;
        const Byte* delimiter = i == 0 ? prefix : slash;
        const size_t separator_length = strlen((const char*)delimiter);
        memcpy(joined + used, delimiter, separator_length);
        used += separator_length;
        used += appletalk_encode(part + 1, part[0], i == 1 ? zone : ordinary, joined + used, 255);
    }
    if (!used)
        return appletalk_result(call, 0);
    if (joined[used - 1] != '/') {
        const size_t first = appletalk_trailing_start(joined, used, special);
        if (first < used) {
            Byte suffix[768];
            const size_t count = appletalk_encode(joined + first, used - first, special, suffix, sizeof suffix);
            if (count >= sizeof joined - first)
                return appletalk_result(call, 0);
            memcpy(joined + first, suffix, count);
            used = first + count;
        }
    }
    joined[used] = 0;
    const uint32 size = (uint32)used + 1;
    uint32 url;
    if (!cfp_private(&ref, 0x2538, &size, 1, &url))
        return 0;
    if (url) {
        Byte* output = ROMlib_carbon_guest_memory(url, size, 1);
        if (!output)
            return 0;
        memcpy(output, joined, size);
    }
    return appletalk_result(call, url);
}

static int carbon_appletalk_nav_ParseAppleTalkURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ParseAppleTalkURL", 0x2010, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0], result[] = {call->words[1], call->words[2], call->words[3]};
    for (size_t i = 0; i < NELEM(result); ++i)
        if (result[i] && !appletalk_write_byte(result[i], 0))
            return 0;
    uint32 length, qualified;
    const Byte* url = appletalk_c_string(address, &length);
    if (!url)
        return appletalk_result(call, 1);
    if (!cfp_native_frame(carbon_appletalk_nav_IsAppleTalkURL, &address, 1, &qualified))
        return 0;
    const Byte* separator = (const Byte*)strchr((const char*)url, ':');
    if (!qualified || !separator || (separator[1] && separator[1] != '/'))
        return appletalk_result(call, 1);
    const Byte* position = (const Byte*)strchr((const char*)url, '/');
    const Byte* end = url + length;
    Str255 fields[3] = {{0}};
    for (size_t i = 0; i < NELEM(fields) && position && position < end; ++i) {
        ++position;
        const Byte* slash = (const Byte*)strchr((const char*)position, '/');
        const Byte* limit = slash ? slash : end;
        const size_t count = (size_t)(limit - position);
        const size_t stored = count < 256 ? count : 255;
        fields[i][0] = (Byte)appletalk_decode(position, stored, fields[i] + 1);
        position = slash;
    }
    for (size_t i = 0; i < NELEM(fields); ++i) {
        if (result[i]) {
            Byte* output = ROMlib_carbon_guest_memory(result[i], fields[i][0] + 1, 1);
            if (!output)
                return 0;
            memcpy(output, fields[i], fields[i][0] + 1);
        }
    }
    const uint32 status = fields[0][0] ? 3 : fields[1][0] > 32 ? 4 : fields[2][0] ? 3 : 0;
    return appletalk_result(call, status);
}

enum { appletalk_afp_unavailable = -2804 };

static int appletalk_create_shared_volumes(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                           bool callback)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 entry;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x1c, &entry))
        return 0;
    if (!entry)
        return appletalk_result(call, appletalk_afp_unavailable);
    if (!call->stack || call->stack > UINT32_MAX - 0x44)
        return 0;

    uint32 args[12] = {call->words[1], call->words[0], call->words[2], call->words[3], call->words[4], 0, 0, 0};
    if (callback) {
        memcpy(args + 5, call->words + 5, 3 * sizeof *args);
        for (unsigned index = 0; index < 4; ++index)
            if (!cfp_get(call->stack + 0x38 + index * 4, &args[8 + index]))
                return 0;
    }
    else {
        args[7] = call->words[5];
        args[8] = call->words[6];
        args[9] = call->words[7];
        if (!cfp_get(call->stack + 0x38, &args[10]) || !cfp_get(call->stack + 0x3c, &args[11]))
            return 0;
    }
    uint32 result;
    return cfp_private(&ref, 0x7160, args, NELEM(args), &result) && appletalk_result(call, result);
}

static int carbon_appletalk_nav_ATCreateSharedVolumesEnumeratorCB(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_create_shared_volumes(call, "ATCreateSharedVolumesEnumeratorCB", 0x20, true);
}

static int carbon_appletalk_nav_ATCreateSharedVolumesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_create_shared_volumes(call, "ATCreateSharedVolumesEnumerator", 0x8c, false);
}

static int carbon_appletalk_nav_ATDeleteSharedVolumesEnumerator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATDeleteSharedVolumesEnumerator", 0x1d4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 entry, result;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x20, &entry))
        return 0;
    if (!entry)
        return appletalk_result(call, appletalk_afp_unavailable);
    return cfp_private(&ref, 0x70b8, call->words, 1, &result) && appletalk_result(call, result);
}

static int appletalk_sort_or_cancel(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool zones,
                                    bool cancel)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state;
    disposition = appletalk_enum_state(&ref, object, zones, call, &state);
    if (disposition != 1)
        return disposition == 2;
    if (zones || cancel) {
        if (!cfp_private(&ref, cancel ? 0xa14 : 0x3f80, &state, 1, NULL))
            return 0;
    }
    else {
        uint32 items, count;
        if (!cfp_get(state + 0xb68, &items) || !cfp_get(state + 0xb78, &count))
            return 0;
        const uint32 sort[] = {items, count, 0x20};
        if (!cfp_private(&ref, 0x3650, sort, NELEM(sort), NULL))
            return 0;
    }
    return appletalk_result(call, noErr);
}

static int carbon_appletalk_nav_ATSortZones(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_sort_or_cancel(call, "ATSortZones", 0x16f0, true, false);
}

static int carbon_appletalk_nav_ATSortNBPEntities(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_sort_or_cancel(call, "ATSortNBPEntities", 0x196c, false, false);
}

static int carbon_appletalk_nav_ATCancelNBPEntitiesLookup(ROMlib_carbon_ppc_frame* call)
{
    return appletalk_sort_or_cancel(call, "ATCancelNBPEntitiesLookup", 0x19b8, false, true);
}

static int carbon_appletalk_nav_ATStartNBPEntitiesLookup(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    int disposition = appletalk_nav_companion_reference("ATStartNBPEntitiesLookup", 0x187c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return appletalk_result(call, appletalk_bad_enumerator);
    uint32 state;
    disposition = appletalk_enum_state(&ref, object, false, call, &state);
    if (disposition != 1)
        return disposition == 2;
    const Byte* requested_type = call->words[3] ? appletalk_pascal_string(call->words[3]) : NULL;
    Str255 type = "\001=";
    if (call->words[3]) {
        if (!requested_type)
            return 0;
        memcpy(type, requested_type, requested_type[0] + 1);
    }
    uint32 local_mode;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x10c, &local_mode))
        return 0;
    if ((Byte)call->words[6] && !cfp_private(&ref, 0x774, &state, 1, NULL))
        return 0;
    const uint32 type_address = US_TO_SYN68K(type);
    const uint32 zone_address = call->words[2];
    uint32 result;
    if (call->words[1] != local_mode) {
        const uint32 args[] = {state, call->words[1], zone_address, type_address, call->words[4], call->words[5]};
        return cfp_private(&ref, 0x650, args, NELEM(args), &result) && appletalk_result(call, result);
    }
    if (!cfp_native_frame(carbon_appletalk_nav_ATNetworkHasZones, NULL, 0, &result))
        return 0;
    if (!result) {
        const Byte* zone = appletalk_pascal_string(zone_address);
        if (!zone)
            return 0;
        if (zone[0] != 1 || zone[1] != '*')
            return appletalk_result(call, noErr);
    }
    const uint32 args[] = {state, call->words[4], call->words[5], type_address, zone_address};
    return cfp_private(&ref, 0x480, args, NELEM(args), &result) && appletalk_result(call, result);
}

static int carbon_appletalk_nav_ATLibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("ATLibraryVersion", 0x1dec, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) Byte version[0x20a] = {0};
    _Alignas(4) Byte resource_scope[8] = {0};
    const uint32 scope = US_TO_SYN68K(resource_scope);
    if (!cfp_private(&ref, 0x33f4, &scope, 1, NULL))
        return 0;
    const uint32 load[] = {US_TO_SYN68K(version), 1, UINT32_MAX, 1};
    const bool loaded = cfp_private(&ref, 0x302c, load, NELEM(load), NULL);
    const uint32 dispose[] = {scope, UINT32_MAX};
    uint32 version_number;
    return cfp_private(&ref, 0x34ac, dispose, NELEM(dispose), NULL) && loaded &&
           cfp_get(load[0] + 0x206, &version_number) && appletalk_result(call, version_number);
}

static int carbon_appletalk_nav_DisposeAppleTalkURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("DisposeAppleTalkURL", 0x1f4c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 url = call->words[0];
    if (!url)
        return 1;
    uint32 flags;
    if (url < 4 || !cfp_get(url - 4, &flags) || !cfp_write(url - 4, 0u - flags))
        return 0;
    if (flags)
        return 1;
    uint32 handle;
    const uint32 block = url - 4;
    return cfp_private(&ref, 0x7088, &block, 1, &handle) && cfp_private(&ref, 0x70a0, &handle, 1, NULL);
}

static int carbon_appletalk_nav_NavigationAPIInit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("NavigationAPIInit", 0x28b0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result;
    return cfp_private(&ref, 0x6bb8, NULL, 0, NULL) && cfp_private(&ref, 0x330c, call->words, 1, NULL) &&
           cfp_native_frame(carbon_appletalk_nav_ATInitNavigationAPI, NULL, 0, &result) &&
           appletalk_result(call, result);
}

static int carbon_appletalk_nav_NavigationAPITerm(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("NavigationAPITerm", 0x28e8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result;
    return cfp_private(&ref, 0x336c, NULL, 0, NULL) &&
           cfp_native_frame(carbon_appletalk_nav_ATCloseNavigationAPI, NULL, 0, NULL) &&
           cfp_private(&ref, 0x6c04, NULL, 0, &result) && appletalk_result(call, result);
}

static int carbon_appletalk_nav_IsLocalAFPURL(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = appletalk_nav_companion_reference("IsLocalAFPURL", 0x4bd0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 local, valid;
    const uint32 address = call->words[0];
    if (!cfp_private(&ref, 0x3908, NULL, 0, &local) || !cfp_private(&ref, 0x7568, &address, 1, &valid))
        return 0;
    if (!(Byte)valid)
        return appletalk_result(call, 0);
    uint32 available, url_length, name_length;
    if (!local || !cfp_get(local, &available))
        return 0;
    if (!available)
        return appletalk_result(call, 0);
    const Byte* url = appletalk_c_string(address, &url_length);
    const Byte* name = appletalk_c_string(local + 4, &name_length);
    if (!url || !name)
        return 0;
    const char* match = strstr((const char*)url, (const char*)name);
    if (match)
        return appletalk_result(call, match[name_length] < '0' || match[name_length] > '9');
    name = appletalk_c_string(local + 0x14, &name_length);
    return name && appletalk_result(call, name_length && strstr((const char*)url, (const char*)name));
}

#endif
