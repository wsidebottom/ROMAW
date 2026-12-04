/*+===================================================================
  File:      font_cache_companion.h

  Summary:   System 9 font cache directory and fragment operations.

  Classes:   None.

  Functions: Private FMSharedCaches PowerPC frame handlers.

  Origin:    System 9 FMSharedCaches fragment and Resource Manager interfaces.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_FONT_CACHE_COMPANION_H
#define ROMAW_CARBON_FONT_CACHE_COMPANION_H

static int font_cache_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("FMSharedCaches", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x3810 && ref->toc && ref->toc_offset == 0xcc &&
        ref->toc_size == 0x150)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int font_cache_result(ROMlib_carbon_ppc_frame* call, uint32 value)
{
    call->words[0] = value;
    return 1;
}

enum font_cache_directory_key { font_cache_resource_key, font_cache_directory_pointer };

static int font_cache_find_directory(uint32 globals, uint32 key, enum font_cache_directory_key kind, uint32* handle)
{
    if (!cfp_get(globals + 8, handle))
        return 0;
    for (unsigned i = 0; *handle && i < UINT16_MAX; ++i) {
        uint32 record, candidate;
        if (!cfp_get(*handle, &record) || !record ||
            !cfp_get(record + (kind == font_cache_directory_pointer ? 0x1c : 0xc), &candidate))
            return 0;
        if (kind == font_cache_directory_pointer)
            candidate += record;
        if (candidate == key)
            return 1;
        if (!cfp_get(record + 4, handle))
            return 0;
    }
    return *handle == 0;
}

static int font_cache_unlock_directory(const ROMlib_carbon_reference* ref, uint32 handle)
{
    uint32 record;
    uint16 locks;
    if (!cfp_get(handle, &record) || !record || !toolbox_utils_read_half(record + 0x26, &locks))
        return 0;
    if ((int16)locks <= 0)
        return 1;
    return toolbox_utils_write_half(record + 0x26, locks - 1) &&
           (locks != 1 || cfp_private(ref, 0x3604, &handle, 1, NULL));
}

static int font_cache_lookup_directory(const ROMlib_carbon_reference* ref, uint32 key, uint32 resource, bool data_fork,
                                       int16 file, uint32 directory_offset, uint32* handle)
{
    const uint32 lookup[] = {key, resource, data_fork, file, directory_offset};
    return cfp_private(ref, 0x15a4, lookup, NELEM(lookup), handle);
}

static int font_cache_directory_pointer_from_handle(uint32 handle, uint32* pointer)
{
    *pointer = 0;
    if (!handle)
        return 1;
    uint32 record, offset;
    if (!cfp_get(handle, &record) || !record || !cfp_get(record + 0x1c, &offset))
        return 0;
    *pointer = record + offset;
    return 1;
}

static int font_cache_get_directory(const char* name, uint32 offset, bool data_fork, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 handle, pointer;
    return font_cache_lookup_directory(&ref, call->words[0], 0, data_fork, data_fork ? (int16)call->words[1] : 0,
                                       data_fork ? call->words[2] : 0, &handle) &&
           font_cache_directory_pointer_from_handle(handle, &pointer) && font_cache_result(call, pointer);
}

static int carbon_font_cache_GetSplineDirectoryPointer(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_get_directory("GetSplineDirectoryPointer", 0x169c, false, call);
}

static int carbon_font_cache_GetDataForkDirectoryPointer(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_get_directory("GetDataForkDirectoryPointer", 0x232c, true, call);
}

static int font_cache_release_directory(const char* name, uint32 offset, enum font_cache_directory_key kind,
                                        ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, handle;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0xc, &globals) || !globals ||
        !font_cache_find_directory(globals, call->words[0], kind, &handle))
        return 0;
    return (!handle || font_cache_unlock_directory(&ref, handle)) && font_cache_result(call, handle ? 0 : -1);
}

static int carbon_font_cache_ReleaseSplineDirectoryPointer(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_release_directory("ReleaseSplineDirectoryPointer", 0x1b7c, font_cache_directory_pointer, call);
}

static int carbon_font_cache_ReleaseSplineDirectory(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_release_directory("ReleaseSplineDirectory", 0x1d20, font_cache_resource_key, call);
}

static int carbon_font_cache_ReleaseDataForkDirectory(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_release_directory("ReleaseDataForkDirectory", 0x2378, font_cache_resource_key, call);
}

static int font_cache_read(const char* name, uint32 entry, bool data_fork, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32* args = call->words;
    const int16 file = data_fork ? args[1] : 0;
    if (data_fork && (!args[0] || file <= 0))
        return font_cache_result(call, paramErr);
    uint32 handle;
    if (!font_cache_lookup_directory(&ref, args[0], 0, data_fork, file, data_fork ? args[2] : 0, &handle))
        return 0;
    if (!handle)
        return font_cache_result(call, -108);
    const unsigned start = data_fork ? 3 : 1;
    uint32 read[] = {0, args[start + 2], args[start], args[start + 1]}, status;
    const bool completed =
        cfp_get(handle, &read[0]) && read[0] && cfp_private(&ref, 0x11d4, read, NELEM(read), &status);
    const bool unlocked = font_cache_unlock_directory(&ref, handle);
    return completed && unlocked && font_cache_result(call, status);
}

static int carbon_font_cache_ReadSfntBytes(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_read("ReadSfntBytes", 0x1ecc, false, call);
}

static int carbon_font_cache_ReadDataForkBytes(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_read("ReadDataForkBytes", 0x24e4, true, call);
}

static int carbon_font_cache_CheckSfntRsrcLoading(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("CheckSfntRsrcLoading", 0x10f8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 key = call->words[0];
    Byte* load = ROMlib_carbon_guest_memory(0xa5e, 1, 1);
    if (!load)
        return 0;
    const Byte old = *load;
    *load = 0;
    const uint32 lookup[] = {TICK("sfnt"), (int16)(key >> 16)};
    uint32 resource, data;
    const bool found =
        cfp_private(&ref, 0x355c, lookup, NELEM(lookup), &resource) &&
        (!resource || (cfp_get(resource, &data) && (!data || cfp_private(&ref, 0x3634, &resource, 1, NULL))));
    *load = old;
    if (!found)
        return 0;
    if (!resource)
        return font_cache_result(call, 0);
    uint32 handle;
    return font_cache_lookup_directory(&ref, key, resource, false, 0, 0, &handle) &&
           (!handle || font_cache_unlock_directory(&ref, handle)) && font_cache_result(call, handle ? resource : 0);
}

static int font_cache_allocate_fragment(const ROMlib_carbon_reference* ref, uint32 directory, uint32 start,
                                        uint32 length, uint32* fragment, uint32* status)
{
    uint32 output = 0;
    const uint32 lock[] = {US_TO_SYN68K(&output), start, length, directory};
    if (!cfp_private(ref, 0x19ac, lock, NELEM(lock), status))
        return 0;
    *fragment = CL(output);
    return 1;
}

static int font_cache_fragment_pointer(uint32 handle, uint32 start, uint32* pointer)
{
    *pointer = 0;
    if (!handle)
        return 1;
    uint32 data, base;
    if (!cfp_get(handle, &data) || !data || !cfp_get(data + 8, &base))
        return 0;
    *pointer = data + 0x18 + (start - base);
    return 1;
}

static int font_cache_lock_sfnt(const ROMlib_carbon_reference* ref, uint32 key, uint32 start, uint32 length,
                                uint32* pointer)
{
    *pointer = 0;
    uint32 directory;
    if (!font_cache_lookup_directory(ref, key, 0, false, 0, 0, &directory))
        return 0;
    if (!directory)
        return 1;
    uint32 globals, capacity, fragment = 0, status;
    if (!cfp_get(US_TO_SYN68K(ref->toc) - 0xc, &globals) || !globals || !cfp_get(globals + 4, &capacity))
        return 0;
    if (length < capacity - 0x4000 && !font_cache_allocate_fragment(ref, directory, start, length, &fragment, &status))
        return 0;
    if (fragment)
        return font_cache_fragment_pointer(fragment, start, pointer);

    uint32 directory_pointer, found;
    return font_cache_directory_pointer_from_handle(directory, &directory_pointer) &&
           font_cache_find_directory(globals, directory_pointer, font_cache_directory_pointer, &found) &&
           (!found || font_cache_unlock_directory(ref, found));
}

static int carbon_font_cache_LockSfntFragment(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("LockSfntFragment", 0x1c14, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 pointer;
    return font_cache_lock_sfnt(&ref, call->words[0], call->words[1], call->words[2], &pointer) &&
           font_cache_result(call, pointer);
}

static int carbon_font_cache_LockDataForkFragment(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("LockDataForkFragment", 0x240c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const int16 file = args[1];
    if (!args[0] || file <= 0)
        return font_cache_result(call, 0);
    uint32 directory, fragment, status, pointer = 0;
    if (!font_cache_lookup_directory(&ref, args[0], 0, true, file, args[2], &directory))
        return 0;
    if (directory && (!font_cache_allocate_fragment(&ref, directory, args[3], args[4], &fragment, &status) ||
                      (!status && !font_cache_fragment_pointer(fragment, args[3], &pointer))))
        return 0;
    return font_cache_result(call, pointer);
}

static int carbon_font_cache_GetFontTableFragmentPtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("GetFontTableFragmentPtr", 0x1db4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    uint32 handle, directory, pointer = 0;
    if (!font_cache_lookup_directory(&ref, args[0], 0, false, 0, 0, &handle) ||
        !font_cache_directory_pointer_from_handle(handle, &directory))
        return 0;
    if (!directory)
        return font_cache_result(call, 0);

    uint32 index = args[3];
    bool completed = true;
    if (!index) {
        const uint32 lookup[] = {args[4], directory};
        completed = cfp_private(&ref, 0x1094, lookup, NELEM(lookup), &index);
    }
    if (completed && (int32)index > 0) {
        uint32 start, length = args[2];
        const uint32 entry = directory + index * 16;
        completed = cfp_get(entry + 4, &start) && (length != UINT32_MAX || cfp_get(entry + 8, &length)) &&
                    font_cache_lock_sfnt(&ref, args[0], start + args[1], length, &pointer);
    }
    const bool unlocked = font_cache_unlock_directory(&ref, handle);
    return completed && unlocked && font_cache_result(call, pointer);
}

static int carbon_font_cache_FindTablesInNFNT(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("FindTablesInNFNT", 0x2e9c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 font = args[0];
    uint16 flags, first, last, upper, offset;
    if (!font || !toolbox_utils_read_half(font, &flags) || !toolbox_utils_read_half(font + 2, &first) ||
        !toolbox_utils_read_half(font + 4, &last) || !toolbox_utils_read_half(font + 0xa, &upper) ||
        !toolbox_utils_read_half(font + 0x10, &offset))
        return 0;
    const uint32 distance = 2 * ((int16)last - (int16)first) + 6;
    const uint32 wide_offset = (int16)upper > 0 ? ((uint32)upper << 16) | offset : offset;
    const uint32 widths = font + 0x10 + 2 * wide_offset;
    return (!args[1] || cfp_write(args[1], widths)) && (!args[2] || cfp_write(args[2], widths - distance)) &&
           (!args[3] || cfp_write(args[3], (flags & 2) ? widths + distance : 0));
}

static int font_cache_find_fragment(uint32 head, uint32 pointer, uint32* fragment, uint32* record, uint16* locks)
{
    *fragment = 0;
    for (unsigned i = 0; head && i < UINT16_MAX; ++i) {
        uint32 length;
        if (!cfp_get(head, record) || !*record || !toolbox_utils_read_half(*record + 0x14, locks) ||
            !cfp_get(*record + 0xc, &length))
            return 0;
        const uint32 base = *record + 0x18;
        if ((int16)*locks > 0 && pointer >= base && pointer - base < length) {
            *fragment = head;
            return 1;
        }
        if (!cfp_get(*record + 4, &head))
            return 0;
    }
    return head == 0;
}

static int font_cache_unlink(uint32 record, uint32 head_slot, uint32 tail_slot)
{
    uint32 previous, next, previous_record, next_record;
    if (!cfp_get(record, &previous) || !cfp_get(record + 4, &next) ||
        (previous && (!cfp_get(previous, &previous_record) || !previous_record)) ||
        (next && (!cfp_get(next, &next_record) || !next_record)))
        return 0;
    return cfp_write(previous ? previous_record + 4 : head_slot, next) &&
           cfp_write(next ? next_record : tail_slot, previous);
}

static int font_cache_remove_fragment(const ROMlib_carbon_reference* ref, uint32 globals, uint32 directory,
                                      uint32 fragment)
{
    uint32 data, total;
    uint16 count;
    return cfp_private(ref, 0x361c, &fragment, 1, NULL) && cfp_get(directory, &data) && data &&
           toolbox_utils_read_half(data + 0x20, &count) && toolbox_utils_write_half(data + 0x20, count - 1) &&
           cfp_get(globals + 0x14, &total) && cfp_write(globals + 0x14, total - 1);
}

static int font_cache_release_fragment(const char* name, uint32 entry, bool data_fork, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 key = call->words[0], pointer = call->words[1];
    if (data_fork && !pointer)
        return font_cache_result(call, 0);

    uint32 globals, directory;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0xc, &globals) || !globals ||
        !font_cache_find_directory(globals, key, font_cache_resource_key, &directory))
        return 0;
    if (!directory)
        return font_cache_result(call, -1);
    uint32 data;
    uint16 hint, count;
    if (!cfp_get(directory, &data) || !data || !toolbox_utils_read_half(data + 0x22, &hint) ||
        !toolbox_utils_read_half(data + 0x24, &count))
        return 0;

    uint32 fragment = 0, record;
    uint16 locks;
    uint32 bucket = 0;
    for (unsigned index = 0; !fragment && index <= count; ++index) {
        if (!index && hint >= count)
            continue;
        const unsigned candidate = index ? index - 1 : hint;
        bucket = 0x2c + 12 * candidate;
        uint32 head;
        if (!cfp_get(data + bucket + 4, &head) || !font_cache_find_fragment(head, pointer, &fragment, &record, &locks))
            return 0;
    }
    if (!fragment)
        return data_fork ? font_cache_result(call, -1)
                         : font_cache_unlock_directory(&ref, directory) && font_cache_result(call, 0);
    if (!toolbox_utils_write_half(record + 0x14, locks - 1))
        return 0;
    if (locks == 1) {
        Byte transient;
        if (!cfp_private(&ref, 0x3604, &fragment, 1, NULL) || !cfp_get(fragment, &record) || !record ||
            !toolbox_utils_read_byte(record + 0x16, &transient) || !cfp_get(directory, &data) || !data)
            return 0;
        if (transient == 1 && (!font_cache_unlink(record, data + bucket + 4, data + bucket + 8) ||
                               !font_cache_remove_fragment(&ref, globals, directory, fragment)))
            return 0;
    }
    if (data_fork && locks != 1)
        return font_cache_result(call, 0);
    return font_cache_unlock_directory(&ref, directory) && font_cache_result(call, 0);
}

static int carbon_font_cache_ReleaseSfntFragment(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_release_fragment("ReleaseSfntFragment", 0x1f6c, false, call);
}

static int carbon_font_cache_ReleaseDataForkFragment(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_release_fragment("ReleaseDataForkFragment", 0x25a0, true, call);
}

static int font_cache_flush(const char* name, uint32 entry, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 key = call->words[0], globals = US_TO_SYN68K(ref.toc) + 0x12c;
    uint32 directory;
    if (!cfp_get(globals + 8, &directory))
        return 0;
    for (unsigned i = 0; directory && i < UINT16_MAX; ++i) {
        uint32 data, next, candidate;
        if (!cfp_get(directory, &data) || !data || !cfp_get(data + 4, &next) || !cfp_get(data + 0xc, &candidate))
            return 0;
        if (key == UINT32_MAX || candidate == key) {
            uint16 tables, locks;
            if (!toolbox_utils_read_half(data + 0x24, &tables))
                return 0;
            for (unsigned j = 0; j < tables; ++j) {
                uint32 fragment;
                if (!cfp_get(data + 0x30 + 12 * j, &fragment))
                    return 0;
                for (unsigned step = 0; fragment && step < UINT16_MAX; ++step) {
                    uint32 record, following;
                    if (!cfp_get(fragment, &record) || !record || !cfp_get(record + 4, &following) ||
                        !toolbox_utils_read_half(record + 0x14, &locks) ||
                        ((int16)locks > 0 && !cfp_private(&ref, 0x3604, &fragment, 1, NULL)) ||
                        !font_cache_remove_fragment(&ref, globals, directory, fragment) || !cfp_get(directory, &data) ||
                        !data)
                        return 0;
                    fragment = following;
                }
                if (fragment)
                    return 0;
                if (!cfp_write(data + 0x30 + 12 * j, 0) || !cfp_write(data + 0x34 + 12 * j, 0))
                    return 0;
            }
            uint32 count;
            if (!toolbox_utils_read_half(data + 0x26, &locks) ||
                ((int16)locks > 0 && !cfp_private(&ref, 0x3604, &directory, 1, NULL)) || !cfp_get(directory, &data) ||
                !data || !font_cache_unlink(data, globals + 8, globals + 0xc) ||
                !cfp_private(&ref, 0x361c, &directory, 1, NULL) || !cfp_get(globals + 0x10, &count) ||
                !cfp_write(globals + 0x10, count - 1))
                return 0;
        }
        directory = next;
    }
    return directory == 0;
}

static int carbon_font_cache_FlushSfntTables(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_flush("FlushSfntTables", 0x21b8, call);
}

static int carbon_font_cache_FlushDataForkTables(ROMlib_carbon_ppc_frame* call)
{
    return font_cache_flush("FlushDataForkTables", 0x27fc, call);
}

static int carbon_font_cache_InitializeSfntFragmentCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("InitializeSfntFragmentCache", 0xf54, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 globals, existing;
    if (!cfp_get(toc - 0xc, &globals) || !globals || !cfp_get(globals, &existing))
        return 0;
    if (existing)
        return font_cache_result(call, 0);

    uint32 old_zone, gestalt_result, result;
    const uint32 gestalt[] = {TICK("ram "), US_TO_SYN68K(&gestalt_result)};
    if (!cfp_private(&ref, 0x352c, NULL, 0, &old_zone) || !cfp_private(&ref, 0x3544, gestalt, NELEM(gestalt), &result))
        return 0;
    uint32 capacity = 0x24000;
    if (!result) {
        const uint32 lookup[] = {TICK("fcsz"), 0};
        uint32 resource;
        if (!cfp_private(&ref, 0x355c, lookup, NELEM(lookup), &resource))
            return 0;
        if (resource) {
            uint32 contents;
            const bool measured = cfp_get(resource, &contents) && (!contents || cfp_get(contents, &capacity));
            if (!cfp_private(&ref, 0x3574, &resource, 1, NULL) || !measured)
                return 0;
        }
    }
    uint32 base;
    if (!cfp_private(&ref, 0x34b4, &capacity, 1, &base) || !cfp_write(globals, base))
        return 0;
    uint32 status = (uint32)-108;
    bool completed = true;
    if (base) {
        uint32 system, setup[] = {0, 0xf0, 1}, descriptor;
        completed = cfp_write(globals + 4, capacity) && cfp_private(&ref, 0x358c, NULL, 0, &system) &&
                    cfp_private(&ref, 0x35a4, &system, 1, NULL) && cfp_get(toc - 8, &setup[0]) &&
                    cfp_private(&ref, 0x35bc, setup, NELEM(setup), &descriptor);
        if (completed && descriptor) {
            const uint32 init[] = {descriptor, (int16)(capacity >> 10), base + capacity, base};
            completed =
                cfp_private(&ref, 0x35d4, init, NELEM(init), NULL) && cfp_private(&ref, 0x35ec, NULL, 0, &status);
        }
    }
    const bool restored = cfp_private(&ref, 0x35a4, &old_zone, 1, NULL);
    return completed && restored && font_cache_result(call, status);
}

static int font_cache_nfnt_record(const ROMlib_carbon_reference* ref, uint32 source, uint32* handle, uint32* data,
                                  uint32* status)
{
    *status = paramErr;
    if (!source || !cfp_get(source, handle) || !*handle)
        return 1;
    if (!cfp_get(*handle, data) || (!*data && (!cfp_private(ref, 0x3514, handle, 1, NULL) || !cfp_get(*handle, data))))
        return 0;
    *status = *data ? noErr : resNotFound;
    return 1;
}

typedef struct {
    uint32 resource, data, selector, count, codes, output, stream, remaining;
    uint32 widths, locations, variant, stride, metrics, width;
} font_cache_glyph_request;

static int font_cache_nfnt_emit(const ROMlib_carbon_reference* ref, const font_cache_glyph_request* request,
                                uint32* status)
{
    uint32 emitted = 0;
    _Alignas(8) uint32 length = 0;
    uint32 remaining = CL(request->remaining);
    const uint32 capacity = US_TO_SYN68K(&remaining);
    const uint32 measured = US_TO_SYN68K(&length);
    const bool metrics = request->selector == TICK("mrdr");
    uint32 stream = request->stream;
    for (; emitted < request->count; ++emitted) {
        uint16 glyph;
        if (!toolbox_utils_read_half(request->codes + emitted * 2, &glyph))
            return 0;
        length = 0;
        if (request->variant && (glyph >> 8)) {
            const uint32 variant[] = {request->selector, stream, capacity,       request->variant, request->metrics,
                                      request->stride,   glyph,  request->width, measured};
            if (!cfp_private(ref, 0x2d14, variant, NELEM(variant), status))
                return 0;
        }
        else {
            const uint32 regular[] = {request->resource,  request->selector,    stream,
                                      capacity,           request->data + 0x1a, glyph,
                                      request->locations, request->widths,      measured};
            if (!cfp_private(ref, 0x2a78, regular, NELEM(regular), status))
                return 0;
        }
        const uint32 bytes = CL(length);
        if (*status) {
            if (!emitted && request->output && !cfp_write(request->output + 4, bytes))
                return 0;
            break;
        }
        if (request->output && (!metrics || request->variant) && !cfp_write(request->output + 4 + emitted * 4, bytes))
            return 0;
        const uint32 available = CL(remaining);
        if (bytes > available || bytes > UINT32_MAX - stream)
            return 0;
        stream += bytes;
        remaining = CL(available - bytes);
        if (!metrics && (available - bytes) / 2 < bytes) {
            ++emitted;
            break;
        }
    }
    return !request->output || cfp_write(request->output, emitted);
}

static int carbon_font_cache_NFNTGetGlyphData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("NFNTGetGlyphData", 0x2f38, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[2])
        return font_cache_result(call, paramErr);
    uint32 status;
    font_cache_glyph_request request = {.selector = args[1],
                                        .count = args[2],
                                        .codes = args[3],
                                        .output = args[4],
                                        .stream = args[5],
                                        .remaining = args[6]};
    if (!font_cache_nfnt_record(&ref, args[0], &request.resource, &request.data, &status))
        return 0;
    if (status)
        return font_cache_result(call, status);

    _Alignas(8) uint32 tables[2] = {0};
    const uint32 locate[] = {request.data, US_TO_SYN68K(tables), US_TO_SYN68K(tables + 1), 0};
    if (!cfp_private(&ref, 0x3454, locate, NELEM(locate), NULL))
        return 0;
    request.widths = CL(tables[0]);
    request.locations = CL(tables[1]);
    return font_cache_nfnt_emit(&ref, &request, &status) && font_cache_result(call, status);
}

static int carbon_font_cache_NFNTVariantGetGlyphData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_cache_reference("NFNTVariantGetGlyphData", 0x3124, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[3])
        return font_cache_result(call, paramErr);
    uint32 status;
    font_cache_glyph_request request = {.selector = args[2],
                                        .count = args[3],
                                        .codes = args[4],
                                        .output = args[5],
                                        .stream = args[6],
                                        .remaining = args[7]};
    if (!font_cache_nfnt_record(&ref, args[0], &request.resource, &request.data, &status))
        return 0;
    if (status)
        return font_cache_result(call, status);

    _Alignas(8) uint32 variant = 0, tables[2] = {0}, metrics[9] = {0};
    _Alignas(8) uint16 dimensions[3] = {0};
    const uint32 select[] = {US_TO_SYN68K(&variant),
                             (int16)args[1],
                             request.resource,
                             US_TO_SYN68K(dimensions),
                             US_TO_SYN68K(dimensions + 1),
                             US_TO_SYN68K(dimensions + 2)};
    if (!cfp_private(&ref, 0x34e4, select, NELEM(select), NULL))
        return 0;
    request.variant = CL(variant);
    if (!request.variant)
        return font_cache_result(call, paramErr);
    if (!cfp_get(request.resource, &request.data) || !request.data)
        return 0;
    const uint32 locate[] = {request.data, US_TO_SYN68K(tables), US_TO_SYN68K(tables + 1), 0};
    if (!cfp_private(&ref, 0x3454, locate, NELEM(locate), NULL))
        return 0;
    request.widths = CL(tables[0]);
    request.locations = CL(tables[1]);
    request.metrics = US_TO_SYN68K(metrics);
    request.width = (int16)CW(dimensions[2]);
    Byte default_glyph, bearing;
    uint16 offset;
    if (!toolbox_utils_read_byte(request.variant + 0xa, &default_glyph) ||
        !toolbox_utils_read_byte(request.widths + 2 * default_glyph, &bearing) ||
        !toolbox_utils_read_half(request.data + 8, &offset))
        return 0;
    metrics[0] = CL(request.width << 16);
    metrics[2] = CL((uint32)((int16)offset + bearing) << 16);
    metrics[3] = CL((uint32)CW(dimensions[0]) << 16);
    metrics[4] = CL((request.width << 16) | (uint16)request.width);
    const uint32 stride = ((int32)request.width + 7) / 8;
    request.stride = stride < 3 ? stride : (stride + 3) & ~UINT32_C(3);
    if (request.selector == TICK("mrdr") && (uint64_t)request.count * sizeof metrics > request.remaining)
        return font_cache_result(call, 19);
    return font_cache_nfnt_emit(&ref, &request, &status) && font_cache_result(call, status);
}

#endif
