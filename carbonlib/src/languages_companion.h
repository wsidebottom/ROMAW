/*+===================================================================
  File:      languages_companion.h

  Summary:   Native System 9 Languages operations.

  Classes:   None.

  Functions: Private Languages PowerPC frame handlers.

  Origin:    System 9 Languages fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LANGUAGES_COMPANION_H
#define ROMAW_CARBON_LANGUAGES_COMPANION_H

static int languages_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                         ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Languages", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x46bc && reference->toc &&
        reference->toc_offset == 0xf4 && reference->toc_size == 0xdc)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int languages_result(ROMlib_carbon_ppc_frame* call, int32 result)
{
    call->words[0] = result;
    return 1;
}

static int languages_state(uint32* state)
{
    uint32 expansion;
    if (!cfp_get(0x2b6, &expansion))
        return 0;
    *state = 0;
    return !expansion || cfp_get(expansion + 0x13c, state);
}

static int languages_table_value(uint32 address, int16 index, uint32 stride, uint32 field, bool default_value,
                                 int16* value)
{
    *value = 0;
    if (!address)
        return 1;
    uint16 last, entry = 0;
    if (!toolbox_utils_read_half(address, &last))
        return 0;
    if (index >= 0 && index <= (int16)last) {
        if (!toolbox_utils_read_half(address + field + stride * (uint16)index, &entry))
            return 0;
    }
    else if (default_value && !toolbox_utils_read_half(address + 2, &entry))
        return 0;
    *value = entry;
    return 1;
}

static int languages_region_language(uint32 state, int16 region, int16* language)
{
    uint32 mapping = 0;
    return (!state || cfp_get(state + 0x50, &mapping)) && languages_table_value(mapping, region, 2, 4, true, language);
}

static int languages_script_language(int16 index, bool default_language, int16* value)
{
    uint32 expansion, mapping = 0;
    return cfp_get(0x2b6, &expansion) &&
           (!expansion || cfp_get(expansion + (default_language ? 0x164 : 0x168), &mapping)) &&
           languages_table_value(mapping, index, 4, 6, !default_language, value);
}

static int languages_convert_code(const char* name, uint32 entry, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 input = call->words[0];
    int16 value = input;
    if (entry == 0x1ccc || entry == 0x1db4) {
        uint32 state;
        if (!languages_state(&state) || !languages_region_language(state, input, &value))
            return 0;
    }
    if (entry != 0x1ccc && !languages_script_language(value, entry == 0x1de4, &value))
        return 0;
    return languages_result(call, value);
}

static int carbon_languages_LNGRegionToLanguage(ROMlib_carbon_ppc_frame* call)
{
    return languages_convert_code("LNGRegionToLanguage", 0x1ccc, call);
}

static int carbon_languages_LNGLanguageToScript(ROMlib_carbon_ppc_frame* call)
{
    return languages_convert_code("LNGLanguageToScript", 0x1d54, call);
}

static int carbon_languages_LNGRegionToScript(ROMlib_carbon_ppc_frame* call)
{
    return languages_convert_code("LNGRegionToScript", 0x1db4, call);
}

static int carbon_languages_LNGGetDefaultLanguage(ROMlib_carbon_ppc_frame* call)
{
    return languages_convert_code("LNGGetDefaultLanguage", 0x1de4, call);
}

static int languages_process_region(const ROMlib_carbon_reference* reference, uint32 psn, int16* region, uint32* status)
{
    _Alignas(4) Byte process_language[24] = {0};
    const uint32 query[] = {psn, US_TO_SYN68K(process_language)};
    if (!cfp_private(reference, 0x358, query, NELEM(query), status))
        return 0;
    if (*status) {
        const uint32 fallback_selector = 0x28;
        uint32 fallback;
        if (!cfp_private(reference, 0x4258, &fallback_selector, 1, &fallback))
            return 0;
        *region = fallback;
    }
    else {
        uint16 raw_region;
        memcpy(&raw_region, process_language + 12, sizeof(raw_region));
        *region = CW(raw_region);
    }
    return 1;
}

static int carbon_languages_LNGGetProcessRegion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetProcessRegion", 0x4c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!output)
        return languages_result(call, paramErr);
    const uint32 current_process[] = {CL(0), CL(2)};
    int16 region;
    uint32 status;
    return languages_process_region(&reference, US_TO_SYN68K(current_process), &region, &status) &&
           toolbox_utils_write_half(output, region) && languages_result(call, status);
}

static int carbon_languages_LNGGetProcessLanguage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetProcessLanguage", 0x544, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 current_process[] = {CL(0), CL(2)};
    int16 region, language;
    uint32 status, state;
    if (!languages_process_region(&reference, US_TO_SYN68K(current_process), &region, &status))
        return 0;
    if (status)
        return languages_result(call, status);
    if (!languages_state(&state) || !languages_region_language(state, region, &language))
        return 0;
    if (call->words[1] && !toolbox_utils_write_half(call->words[1], language))
        return 0;
    int16 script;
    return (!call->words[0] || (languages_script_language(language, false, &script) &&
                                toolbox_utils_write_half(call->words[0], script))) &&
           languages_result(call, noErr);
}

static int carbon_languages_LNGGetProcessScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetProcessScript", 0x5b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[0])
        return languages_result(call, paramErr);
    int16 region;
    uint32 status;
    if (!languages_process_region(&reference, args[0], &region, &status))
        return 0;
    if (args[2] && !toolbox_utils_write_half(args[2], region))
        return 0;
    if (args[1]) {
        uint32 state;
        int16 language, script;
        if (!languages_state(&state) || !languages_region_language(state, region, &language) ||
            !languages_script_language(language, false, &script) || !toolbox_utils_write_half(args[1], script))
            return 0;
    }
    return languages_result(call, status);
}

static int carbon_languages_LNGGetViewsScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetViewsScript", 0x1bd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    if (!languages_state(&state))
        return 0;
    if (!state) {
        const uint32 selector = 0x12;
        uint32 script;
        return cfp_private(&reference, 0x4258, &selector, 1, &script) && languages_result(call, (int16)script);
    }
    uint16 script;
    return cfp_private(&reference, 0x2a70, &state, 1, NULL) && toolbox_utils_read_half(state + 0x10, &script) &&
           languages_result(call, (int16)script);
}

static int languages_regions(const ROMlib_carbon_reference* reference, uint32* records, uint16* count, bool* available)
{
    uint32 state, handle;
    *available = false;
    if (!languages_state(&state))
        return 0;
    if (!state)
        return 1;
    if (!cfp_get(state + 0x54, &handle))
        return 0;
    if (!handle)
        return 1;
    Byte initialized;
    if (!toolbox_utils_read_byte(state + 0x58, &initialized))
        return 0;
    if (!initialized) {
        if (!cfp_private(reference, 0x2aac, &handle, 1, NULL))
            return 0;
        Byte* flag = ROMlib_carbon_guest_memory(state + 0x58, 1, 1);
        if (!flag)
            return 0;
        *flag = 1;
    }
    *available = true;
    return cfp_get(handle, records) && *records && toolbox_utils_read_half(*records + 4, count);
}

static int carbon_languages_LNGCountRegions(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGCountRegions", 0x40d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 records;
    uint16 count;
    bool available;
    return languages_regions(&reference, &records, &count, &available) &&
           languages_result(call, available ? (int16)count : 0);
}

static int carbon_languages_LNGGetNextRegion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetNextRegion", 0x2c2c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!output)
        return languages_result(call, paramErr);
    uint32 records;
    uint16 raw_count, current;
    bool available;
    if (!languages_regions(&reference, &records, &raw_count, &available))
        return 0;
    if (!available || !toolbox_utils_read_half(output, &current))
        return languages_result(call, paramErr);
    const int16 count = raw_count;
    if (current == UINT16_MAX) {
        uint16 first = UINT16_MAX;
        if (count > 0 && !toolbox_utils_read_half(records + 6, &first))
            return 0;
        return toolbox_utils_write_half(output, first) && languages_result(call, noErr);
    }
    for (int i = 0; i + 1 < count; ++i) {
        uint16 region;
        if (!toolbox_utils_read_half(records + 6 + 2 * i, &region))
            return 0;
        if (region == current)
            return toolbox_utils_read_half(records + 8 + 2 * i, &region) && toolbox_utils_write_half(output, region) &&
                   languages_result(call, noErr);
    }
    return toolbox_utils_write_half(output, UINT16_MAX) && languages_result(call, paramErr);
}

static int carbon_languages_LNGGetRegionFolderName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGGetRegionFolderName", 0x2df0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 region = call->words[0];
    const uint32 output = call->words[1];
    if (region < 0 || !output)
        return languages_result(call, paramErr);
    const uint32 query[] = {output, (uint32)(int32)-20958, (int16)((uint32)region + 1)};
    Byte length;
    return cfp_private(&reference, 0x4270, query, NELEM(query), NULL) && toolbox_utils_read_byte(output, &length) &&
           languages_result(call, length ? noErr : resNotFound);
}

static int languages_change_region(const char* name, uint32 entry, bool add, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 category = call->words[0], position = call->words[1];
    const uint16 region = add ? (uint16)call->words[2] : (uint16)category;
    if (category < 0 || (add && (position < 0 || region > INT16_MAX)))
        return languages_result(call, paramErr);
    uint32 state, master, records;
    uint16 count;
    bool available;
    if (!languages_regions(&reference, &records, &count, &available))
        return 0;
    if (!available)
        return languages_result(call, paramErr);
    if (count > INT16_MAX || !languages_state(&state) || !cfp_get(state + 0x54, &master))
        return 0;

    uint8* bytes = ROMlib_carbon_guest_memory(records, 6 + 2 * count, 1);
    if (!bytes)
        return 0;
    uint32 kept = 0;
    for (uint32 i = 0; i < count; ++i) {
        const uint16 value = ((uint16)bytes[6 + 2 * i] << 8) | bytes[7 + 2 * i];
        if (value != region)
            ++kept;
    }
    const uint32 target_count = kept + add;
    if (target_count > INT16_MAX)
        return languages_result(call, memFullErr);
    Handle handle = (Handle)SYN68K_TO_US(master);
    if (target_count > count) {
        SetHandleSize(handle, 6 + 2 * target_count);
        const OSErr error = MemError();
        if (error)
            return languages_result(call, error);
        if (!cfp_get(master, &records))
            return 0;
        bytes = ROMlib_carbon_guest_memory(records, 6 + 2 * target_count, 1);
        if (!bytes)
            return 0;
    }
    if (kept < count) {
        uint32 next = 0;
        for (uint32 i = 0; i < count; ++i) {
            const uint16 value = ((uint16)bytes[6 + 2 * i] << 8) | bytes[7 + 2 * i];
            if (value == region)
                continue;
            memmove(bytes + 6 + 2 * next++, bytes + 6 + 2 * i, 2);
        }
    }
    if (add) {
        const uint32 index = (uint16)position < kept ? (uint16)position : kept;
        uint8* item = bytes + 6 + 2 * index;
        memmove(item + 2, item, 2 * (kept - index));
        item[0] = region >> 8;
        item[1] = region;
    }
    if (!toolbox_utils_write_half(records + 4, target_count))
        return 0;
    if (target_count < count)
        SetHandleSize(handle, 6 + 2 * target_count);
    return languages_result(call, noErr);
}

static int carbon_languages_LNGRemoveRegion(ROMlib_carbon_ppc_frame* call)
{
    return languages_change_region("LNGRemoveRegion", 0x3eac, false, call);
}

static int carbon_languages_LNGAddRegion(ROMlib_carbon_ppc_frame* call)
{
    return languages_change_region("LNGAddRegion", 0x3f90, true, call);
}

typedef struct {
    uint32 start;
    uint32 metadata;
    uint32 end;
} LanguagesAppEntry;

static uint32 languages_padded_name_size(uint8 length)
{
    return ((uint32)length + 2) & ~1U;
}

static int languages_find_app_entry(const ROMlib_carbon_reference* reference, uint32 address, const uint8* bytes,
                                    uint32 size, uint16 count, uint32 volume, uint32 name, LanguagesAppEntry* entry)
{
    uint32 position = 6;
    *entry = (LanguagesAppEntry){0};
    for (unsigned i = 0; i < count; ++i) {
        if (position >= size)
            return 0;
        const uint32 next = position + languages_padded_name_size(bytes[position]);
        if (next >= size)
            return 0;
        const uint32 metadata = next + languages_padded_name_size(bytes[next]);
        if (metadata > size || size - metadata < 4)
            return 0;
        if (!entry->start) {
            const uint32 compare[] = {address + position, address + next, volume, name};
            uint32 same;
            if (!cfp_private(reference, 0xa40, compare, NELEM(compare), &same))
                return 0;
            if (same)
                *entry = (LanguagesAppEntry){position, metadata, metadata + 4};
        }
        position = metadata + 4;
    }
    return 1;
}

static int languages_app_file_language(const char* name, uint32 entry, bool set, bool remove,
                                       ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint8* file = args[0] ? ROMlib_carbon_guest_memory(args[0], 70, 0) : NULL;
    if (!file || file[6] > 63)
        return languages_result(call, paramErr);
    uint32 state;
    if (!languages_state(&state))
        return 0;
    if (!state)
        return languages_result(call, fnfErr);

    uint16 region = args[1];
    if (set && (int16)region < 0) {
        if (region != UINT16_MAX)
            return languages_result(call, paramErr);
        if (!toolbox_utils_read_half(state + 4, &region))
            return 0;
    }
    uint32 master;
    if (!cfp_private(&reference, 0x938, NULL, 0, &master))
        return 0;
    if (!master)
        return languages_result(call, fnfErr);
    uint8 volume_name[64] = {0};
    const uint32 volume = US_TO_SYN68K(volume_name), filename = args[0] + 6;
    const uint32 find[] = {args[0], volume};
    uint32 status;
    if (!cfp_private(&reference, 0x9f8, find, NELEM(find), &status))
        return 0;
    if (status)
        return languages_result(call, status);

    Handle handle = (Handle)SYN68K_TO_US(master);
    const Size length = GetHandleSize(handle);
    if (length < 6)
        return languages_result(call, mapReadErr);
    uint32 data;
    if (!cfp_get(master, &data))
        return 0;
    const uint8* bytes = ROMlib_carbon_guest_memory(data, length, 0);
    uint16 count;
    if (!bytes || !toolbox_utils_read_half(data + 4, &count) || count > INT16_MAX)
        return languages_result(call, mapReadErr);
    LanguagesAppEntry match;
    if (!languages_find_app_entry(&reference, data, bytes, length, count, volume, filename, &match))
        return 0;
    if (!set && !remove) {
        if (!match.start)
            return languages_result(call, fnfErr);
        uint16 language, extra;
        return toolbox_utils_read_half(data + match.metadata, &language) &&
               toolbox_utils_read_half(data + match.metadata + 2, &extra) &&
               (!args[1] || toolbox_utils_write_half(args[1], language)) &&
               (!args[2] || toolbox_utils_write_half(args[2], extra)) && languages_result(call, noErr);
    }

    const uint32 volume_width = languages_padded_name_size(volume_name[0]);
    const uint32 name_width = languages_padded_name_size(file[6]);
    const uint32 added = set ? volume_width + name_width + 4 : 0;
    const uint32 removed = match.end - match.start;
    const uint32 new_count = count + set - (removed != 0);
    if (new_count > INT16_MAX || (uint32)length - removed > INT32_MAX - added)
        return languages_result(call, memFullErr);
    const uint32 new_size = length - removed + added;
    uint8* replacement = malloc(new_size);
    if (!replacement)
        return languages_result(call, memFullErr);

    memcpy(replacement, bytes, 6);
    replacement[4] = new_count >> 8;
    replacement[5] = new_count;
    if (set) {
        uint8* record = replacement + 6;
        memset(record, 0, added);
        memcpy(record, volume_name, volume_name[0] + 1);
        memcpy(record + volume_width, file + 6, file[6] + 1);
        uint8* field = record + volume_width + name_width;
        field[0] = region >> 8;
        field[1] = region;
        field[2] = (uint16)args[2] >> 8;
        field[3] = args[2];
    }
    uint8* remaining = replacement + 6 + added;
    if (removed) {
        memcpy(remaining, bytes + 6, match.start - 6);
        memcpy(remaining + match.start - 6, bytes + match.end, length - match.end);
    }
    else
        memcpy(remaining, bytes + 6, length - 6);

    SetHandleSize(handle, new_size);
    const OSErr error = MemError();
    if (error) {
        free(replacement);
        return languages_result(call, error);
    }
    const int updated = cfp_get(master, &data);
    uint8* target = updated ? ROMlib_carbon_guest_memory(data, new_size, 1) : NULL;
    if (target)
        memcpy(target, replacement, new_size);
    free(replacement);
    return target && cfp_private(&reference, 0x1770, &master, 1, NULL) && languages_result(call, noErr);
}

static int carbon_languages_LNGGetAppFileLanguage(ROMlib_carbon_ppc_frame* call)
{
    return languages_app_file_language("LNGGetAppFileLanguage", 0xac4, false, false, call);
}

static int carbon_languages_LNGDeleteAppFileLanguage(ROMlib_carbon_ppc_frame* call)
{
    return languages_app_file_language("LNGDeleteAppFileLanguage", 0x1904, false, true, call);
}

static int carbon_languages_LNGSetAppFileLanguage(ROMlib_carbon_ppc_frame* call)
{
    return languages_app_file_language("LNGSetAppFileLanguage", 0x19e4, true, false, call);
}

static int languages_close_resource(uint32 state, int16 resource, int32* result)
{
    uint16 previous;
    if (!toolbox_utils_read_half(state + 0x46, &previous) || !toolbox_utils_write_half(state + 0x46, UINT16_MAX))
        return 0;
    C_CloseResFile(resource);
    *result = C_ResError();
    return toolbox_utils_write_half(state + 0x46, previous);
}

static int carbon_languages_LNGTermLanguages(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGTermLanguages", 0x14d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    if (!languages_state(&state))
        return 0;
    if (!state)
        return languages_result(call, noErr);
    const uint32 current[] = {CL(0), CL(2)};
    _Alignas(4) uint16 process[8] = {0};
    const uint32 args[] = {US_TO_SYN68K(current), US_TO_SYN68K(process)};
    uint32 status;
    if (!cfp_private(&reference, 0x358, args, NELEM(args), &status))
        return 0;
    const int16 resource = CW(process[4]);
    int32 result = status;
    if (!status && resource != -1 && !languages_close_resource(state, resource, &result))
        return 0;
    return languages_result(call, result);
}

static int carbon_languages_LNGHOpenResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGHOpenResFile", 0x1570, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 resource = call->words[0];
    const Handle map = C_GetMap(resource);
    if (!map)
        return languages_result(call, C_ResError());
    const uint32 address = US_TO_SYN68K(map);
    uint32 first;
    if (!cfp_private(&reference, 0x41f8, &address, 1, &first))
        return 0;
    if (first != address)
        return languages_result(call, noErr);
    const uint32 current[] = {CL(0), CL(2)};
    int16 region;
    uint32 status;
    if (!languages_process_region(&reference, US_TO_SYN68K(current), &region, &status))
        return 0;
    if (status)
        return languages_result(call, status);
    const uint32 overlay[] = {resource, region, 0};
    return cfp_private(&reference, 0x107c, overlay, NELEM(overlay), &status) && languages_result(call, status);
}

static int carbon_languages_LNGCloseResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGCloseResFile", 0x161c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    if (!languages_state(&state))
        return 0;
    const Handle target = state ? C_GetMap((int16)call->words[0]) : NULL;
    if (!target)
        return languages_result(call, noErr);

    const uint32 address = US_TO_SYN68K(target);
    uint32 system, current;
    if (!cfp_native_frame(carbon_resources___IsThisASystemResourceMap, &address, 1, &system))
        return 0;
    if (system)
        return languages_result(call, noErr);
    if (!cfp_private(&reference, 0x41f8, &address, 1, &current))
        return 0;
    OSErr error = C_ResError();
    for (unsigned count = 0; !error && current != address && count < UINT16_MAX; ++count) {
        uint32 record, next;
        uint16 resource;
        uint8 attributes;
        if (!current || !cfp_get(current, &record) || !record || !cfp_get(record + 0x10, &next) ||
            !toolbox_utils_read_half(record + 0x14, &resource))
            return 0;
        ROMlib_get_override_attributes((Handle)SYN68K_TO_US(current), &attributes);
        error = C_ResError();
        if (!error && !(attributes & 0x10)) {
            int32 closed;
            if (!languages_close_resource(state, (int16)resource, &closed))
                return 0;
            error = closed;
        }
        current = next;
    }
    return languages_result(call, error);
}

static int carbon_languages_LNGFindFolder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = languages_companion_reference("LNGFindFolder", 0x2e7c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const int16 region = args[3], volume = args[0];
    const uint8 create = args[2];
    if (!args[4] || !args[5])
        return languages_result(call, paramErr);
    if (!toolbox_utils_write_half(args[4], volume) || !cfp_write(args[5], args[1]))
        return 0;

    bool available;
    uint32 records;
    uint16 count;
    if (!languages_regions(&reference, &records, &count, &available))
        return 0;
    if (!available)
        return languages_result(call, paramErr);
    uint8 folder[256] = {0};
    const uint32 name = US_TO_SYN68K(folder);
    const uint32 read_root[] = {name, (uint32)(int32)-20959, 3};
    if (!cfp_private(&reference, 0x4270, read_root, NELEM(read_root), NULL))
        return 0;
    if (!folder[0])
        return languages_result(call, paramErr);

    uint16 local_volume = 0;
    uint32 directory = 0, status;
    const uint32 root[] = {volume, args[1], name, US_TO_SYN68K(&local_volume), US_TO_SYN68K(&directory), create};
    if (!cfp_private(&reference, 0x2d24, root, NELEM(root), &status))
        return 0;
    if (status)
        return languages_result(call, status);
    if (region == -2)
        return toolbox_utils_write_half(args[4], CW(local_volume)) && cfp_write(args[5], CL(directory)) &&
               languages_result(call, noErr);

    const bool search = region == -1 && !create;
    const uint32 lookup[] = {(int16)CW(local_volume), CL(directory), name, args[4], args[5], create};
    for (int i = 0; i < (search ? (int16)count : 1); ++i) {
        uint16 candidate = region;
        if (search && !toolbox_utils_read_half(records + 6 + 2 * i, &candidate))
            return 0;
        const uint32 ordinal[] = {(int16)candidate, name};
        if (!cfp_private(&reference, 0x41b0, ordinal, NELEM(ordinal), &status))
            return 0;
        if (!status) {
            if (!cfp_private(&reference, 0x2d24, lookup, NELEM(lookup), &status))
                return 0;
            if (!status)
                break;
        }
    }
    return languages_result(call, status);
}

static int languages_override_state(const ROMlib_carbon_reference* ref, uint32* state, uint32* status)
{
    uint32 encoded = 0;
    const uint32 output = US_TO_SYN68K(&encoded);
    if (!cfp_private(ref, 0x2b80, &output, 1, status))
        return 0;
    *state = CL(encoded);
    return 1;
}

static int languages_override_root(const ROMlib_carbon_reference* ref, uint32 name)
{
    const uint32 arguments[] = {name, (int32)-20959, 3};
    return cfp_private(ref, 0x4270, arguments, NELEM(arguments), NULL);
}

static int languages_override_region(uint32 state, int16 requested, int16* region)
{
    *region = requested;
    if (requested != -1)
        return 1;
    uint32 handle, table;
    uint16 first;
    if (!state || !cfp_get(state + 0x54, &handle) || !handle || !cfp_get(handle, &table) || !table ||
        !toolbox_utils_read_half(table + 6, &first))
        return 0;
    *region = (int16)first;
    return 1;
}

static int carbon_languages_LNGOverrideFolder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = languages_companion_reference("LNGOverrideFolder", 0x309c, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32* args = call->words;
    if (!args[3] || !args[4])
        return languages_result(call, paramErr);
    if (!toolbox_utils_write_half(args[3], (uint16)args[0]) || !cfp_write(args[4], args[1]))
        return 0;
    uint32 state, status;
    if (!languages_override_state(&ref, &state, &status))
        return 0;
    if (status)
        return languages_result(call, status);
    _Alignas(8) Str255 name = {0};
    const uint32 text = US_TO_SYN68K(name);
    if (!languages_override_root(&ref, text))
        return 0;
    if (!name[0])
        return languages_result(call, paramErr);

    uint16 volume = 0;
    uint32 directory = 0;
    const uint32 lookup_root[] = {(int16)args[0], args[1], text, US_TO_SYN68K(&volume), US_TO_SYN68K(&directory), 0};
    if (!cfp_private(&ref, 0x2d24, lookup_root, NELEM(lookup_root), &status))
        return 0;
    if (status)
        return languages_result(call, status);
    const uint32 selector = 0x28;
    uint32 current;
    if (!cfp_private(&ref, 0x4258, &selector, 1, &current))
        return 0;
    const int16 requested = args[2];
    int16 region;
    if (!languages_override_region(state, requested, &region))
        return 0;
    if ((int16)current == region)
        return languages_result(call, noErr);

    uint16 count = 1;
    uint32 table = 0, handle;
    if (requested == -1 && (!cfp_get(state + 0x54, &handle) || !handle || !cfp_get(handle, &table) || !table ||
                            !toolbox_utils_read_half(table + 4, &count)))
        return 0;
    const uint32 lookup[] = {(int16)CW(volume), CL(directory), text, args[3], args[4], 0};
    for (int i = 0; i < (int16)count; ++i) {
        uint16 candidate = requested;
        if (table && !toolbox_utils_read_half(table + 6 + (uint32)i * 2, &candidate))
            return 0;
        const uint32 get_name[] = {(int16)candidate, text};
        if (!cfp_private(&ref, 0x41b0, get_name, NELEM(get_name), &status))
            return 0;
        if (!status) {
            if (!cfp_private(&ref, 0x2d24, lookup, NELEM(lookup), &status))
                return 0;
            if (!status)
                break;
        }
    }
    return languages_result(call, status);
}

static int languages_search_override(const ROMlib_carbon_reference* ref, uint32 file, uint32 text, uint32 descriptor,
                                     uint32* status)
{
    uint16 volume;
    uint32 directory, callback;
    if (!toolbox_utils_read_half(file, &volume) || !cfp_get(file + 2, &directory) ||
        !cfp_get(US_TO_SYN68K(ref->toc) - 4, &callback))
        return 0;
    const uint32 search[] = {(int16)volume, directory, text, 2, callback, descriptor};
    return cfp_private(ref, 0x26f0, search, NELEM(search), status) &&
           (*status || cfp_private(ref, 0x34fc, &descriptor, 1, status));
}

static int carbon_languages_LNGOverrideFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = languages_companion_reference("LNGOverrideFile", 0x3cf8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    enum { file_spec_size = 70, result_offset = 0x26 };

    const uint32 file = call->words[0];
    const int16 requested = call->words[1];
    if (!file || !ROMlib_carbon_guest_memory(file, file_spec_size, 1))
        return languages_result(call, paramErr);
    uint32 state, status;
    if (!languages_override_state(&ref, &state, &status))
        return 0;
    if (status)
        return languages_result(call, status);
    _Alignas(8) Str255 name = {0}, override_name = {0};
    const uint32 text = US_TO_SYN68K(name);
    if (!languages_override_root(&ref, text))
        return 0;
    if (!name[0])
        return languages_result(call, paramErr);

    _Alignas(8) Byte work[result_offset + file_spec_size] = {0};
    const uint32 descriptor = US_TO_SYN68K(work);
    const uint32 describe[] = {file, descriptor};
    const uint32 original = C_CurResFile();
    bool completed = cfp_write(descriptor + 0x20, US_TO_SYN68K(override_name)) &&
                     cfp_private(&ref, 0x3b88, describe, NELEM(describe), &status);
    if (completed && !status) {
        int16 region;
        uint16 file_region;
        completed = languages_override_region(state, requested, &region) &&
                    toolbox_utils_read_half(descriptor + 0x12, &file_region);
        if (completed && (int16)file_region != region) {
            Handle scratch = NewHandleClear(4);
            if (scratch) {
                const uint32 scratch_address = US_TO_SYN68K(scratch);
                uint32 type, creator;
                completed = cfp_get(descriptor + 0x18, &type) && cfp_get(descriptor + 0x1c, &creator) &&
                            cfp_write(descriptor, state) && cfp_write(descriptor + 4, scratch_address) &&
                            cfp_write(descriptor + 8, type) && cfp_write(descriptor + 0xc, creator) &&
                            toolbox_utils_write_half(descriptor + 0x10, requested) &&
                            toolbox_utils_write_half(descriptor + 0x24, 1) &&
                            languages_search_override(&ref, file, text, descriptor, &status) &&
                            (status || cfp_move(file, descriptor + result_offset, file_spec_size));
                const bool released = cfp_private(&ref, 0x36a4, &scratch_address, 1, NULL);
                completed = completed && released;
            }
        }
    }
    const bool restored = cfp_private(&ref, 0x43c0, &original, 1, NULL);
    return completed && restored && languages_result(call, status);
}

static int carbon_languages_LNGOverrideResources(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = languages_companion_reference("LNGOverrideResources", 0x3720, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 file = call->words[0];
    const int16 requested = call->words[1];
    if (!file || !ROMlib_carbon_guest_memory(file, sizeof(FSSpec), 0))
        return languages_result(call, paramErr);
    uint32 state, status;
    if (!languages_override_state(&ref, &state, &status))
        return 0;
    if (status)
        return languages_result(call, status);
    _Alignas(8) FInfo info;
    const uint32 finder_info[] = {file, US_TO_SYN68K(&info)};
    if (!cfp_private(&ref, 0x4288, finder_info, NELEM(finder_info), &status))
        return 0;
    if (status)
        return languages_result(call, status);

    const int16 current = C_CurResFile();
    const Handle map = C_GetMap(current);
    if (map) {
        uint8 attributes;
        ROMlib_get_override_attributes(map, &attributes);
        if (attributes & 2)
            C_CloseResFile(current);
    }
    const Handle version = C_Get1Resource(TICK("vers"), 1);
    if (!version)
        return languages_result(call, noErr);
    uint32 extent;
    const Byte* metadata = cfp_handle_data(US_TO_SYN68K(version), &extent, 0);
    if (!metadata || extent < 6) {
        C_ReleaseResource(version);
        return languages_result(call, resNotFound);
    }
    uint32 version_number;
    uint16 file_region;
    memcpy(&version_number, metadata, sizeof version_number);
    memcpy(&file_region, metadata + 4, sizeof file_region);
    C_ReleaseResource(version);
    int16 region;
    if (!languages_override_region(state, requested, &region))
        return 0;
    if ((int16)CW(file_region) == region)
        return languages_result(call, noErr);
    _Alignas(8) Str255 name = {0};
    const uint32 text = US_TO_SYN68K(name);
    if (!languages_override_root(&ref, text))
        return 0;
    if (!name[0])
        return languages_result(call, paramErr);
    Handle scratch = NewHandleClear(4);
    if (!scratch)
        return languages_result(call, noErr);
    const uint32 scratch_address = US_TO_SYN68K(scratch);
    _Alignas(8) uint32 work[32] = {
        CL(state),
        CL(scratch_address),
        CL(TICK("rsrc")),
        CL(TICK("lang")),
        CL(((uint32)(uint16)requested << 16) | CW(file_region)),
        version_number,
        info.fdType,
        info.fdCreator,
    };
    const uint32 descriptor = US_TO_SYN68K(work);
    bool completed = languages_search_override(&ref, file, text, descriptor, &status);
    if (completed && !status) {
        uint32 resource;
        completed = cfp_private(&ref, 0x3650, &descriptor, 1, &resource);
        if (completed) {
            if ((int32)resource == -1)
                status = resNotFound;
            else {
                const Handle overlay = C_GetMap((int16)resource);
                const uint32 attributes[] = {overlay ? US_TO_SYN68K(overlay) : 0, 0xe};
                completed = cfp_private(&ref, 0x4300, attributes, NELEM(attributes), NULL);
            }
        }
    }
    const bool released = cfp_private(&ref, 0x36a4, &scratch_address, 1, NULL);
    return completed && released && languages_result(call, status);
}

static int carbon_languages_LNGInitFonts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = languages_companion_reference("LNGInitFonts", 0x14a4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    _Alignas(8) uint32 process[] = {CL(0), CL(2)};
    _Alignas(8) Byte preferences[0x14] = {0};
    const uint32 query[] = {US_TO_SYN68K(process), US_TO_SYN68K(preferences)};
    uint32 status;
    if (!cfp_private(&ref, 0x358, query, NELEM(query), &status))
        return 0;
    if (status)
        return languages_result(call, status);
    uint16 script;
    uint32 current;
    const uint32 selector = 0x12;
    if (!toolbox_utils_read_half(query[1] + 0xa, &script) || !cfp_private(&ref, 0x4258, &selector, 1, &current))
        return 0;
    if ((int16)script == (int16)current)
        return languages_result(call, noErr);
    uint32 enabled[] = {(int16)script, 4};
    if (!cfp_private(&ref, 0x4378, enabled, NELEM(enabled), &status))
        return 0;
    if (!status)
        return languages_result(call, paramErr);
    const uint32 no_save = 0;
    uint32 system_font, line_height, application_font;
    enabled[1] = 0x54;
    if (!cfp_private(&ref, 0, &no_save, 1, NULL) || !cfp_private(&ref, 0x4378, enabled, NELEM(enabled), &system_font) ||
        !toolbox_utils_write_half(0xba6, system_font >> 16) || !toolbox_utils_write_half(0xba8, (uint16)system_font) ||
        !cfp_private(&ref, 0x644, enabled, 1, &line_height) || !toolbox_utils_write_half(0xbac, line_height))
        return 0;
    enabled[1] = 0x56;
    if (!cfp_private(&ref, 0x4378, enabled, NELEM(enabled), &application_font) ||
        !toolbox_utils_write_half(0x988, UINT16_MAX) || !toolbox_utils_write_half(0x984, application_font >> 16))
        return 0;
    Byte* height = ROMlib_carbon_guest_memory(0x987, 1, 1);
    if (!height)
        return 0;
    *height = application_font;
    return languages_result(call, noErr);
}

#endif
