/*+===================================================================
  File:      carbon_scrap.c

  Summary:   Implements Carbon Scrap Manager access to the initialized flavor list.

  Classes:   None.

  Functions: ROMlib_carbon_scrap.

  Origin:    CarbonLib 1.4 Scrap Manager and Universal Interfaces 3.4.2 Scrap.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#include "carbon_scrap.h"
#include "cf_batch.h"
#include "toolbox_vectors.h"

enum {
    scrap_slot_mode = -0xbcc,
    scrap_slot_keeper = -0xbc8,
    scrap_slot_keeper_data = -0xbc4,
    scrap_slot_handle = -0xba0,
    scrap_slot_generation = -0xb9c,
    scrap_bad_process_state = -4991,
    scrap_stale = -4990,
    scrap_flags_invalid = -4997,
    scrap_size_mismatch = -4996,
    scrap_flags_mismatch = -4995,
    scrap_bad_legacy_flavor = -4988,
    scrap_duplicate_promise = -4989,
    scrap_type_invalid = -4998,
    scrap_size_invalid = -4999,
    scrap_data_missing = -4994,
    scrap_keeper_missing = -4993,
    scrap_promise_unfulfilled = -4992,
    scrap_flavor_missing = -102,
    scrap_reserved_type = 0x73726674,
    scrap_sender_only = 1,
    scrap_flavor_bytes = 24,
};

static int scrap_result(ROMlib_carbon_ppc_frame* call, uint32_t status)
{
    call->words[0] = status;
    return 1;
}

static int scrap_slot(const ROMlib_carbon_reference* ref, int offset, uint32_t* slot)
{
    return cfp_get(US_TO_SYN68K(ref->toc) + offset, slot);
}

static int scrap_global(const ROMlib_carbon_reference* ref, int offset, uint32_t* value)
{
    uint32_t slot;
    return scrap_slot(ref, offset, &slot) && cfp_get(slot, value);
}

static int scrap_set(const ROMlib_carbon_reference* ref, int offset, uint32_t value)
{
    uint32_t slot;
    return scrap_slot(ref, offset, &slot) && cfp_write(slot, value);
}

static int scrap_generation(const ROMlib_carbon_reference* ref, uint32_t* generation)
{
    uint32_t info;
    if (!cfp_private(ref, 0xb4ea8, NULL, 0, &info) || !info)
        return 0;
    const uint16_t* data = ROMlib_carbon_guest_memory(info + 8, 2, 0);
    if (!data)
        return 0;
    uint16_t value;
    memcpy(&value, data, sizeof value);
    *generation = CW(value);
    return 1;
}

static int scrap_allocate(const ROMlib_carbon_reference* ref, uint32_t* handle, uint32_t* status)
{
    const uint32_t bytes = 4;
    return cfp_native_frame(carbon_vector_NewHandleClear, &bytes, 1, handle) && scrap_set(ref, scrap_slot_handle, *handle) &&
           (*handle || cfp_private(ref, 0xb5928, NULL, 0, status));
}

static int dispose_flavor_table(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* status);

static int clear_scrap(const ROMlib_carbon_reference* ref, uint32_t mode, uint32_t handle,
                       ROMlib_carbon_ppc_frame* call)
{
    if (!(mode & 1))
        return scrap_result(call, scrap_bad_process_state);
    uint32_t status = 0;
    if (handle) {
        if (!dispose_flavor_table(ref, handle, &status))
            return 0;
        if (status)
            return scrap_result(call, status);
        if (!scrap_set(ref, scrap_slot_handle, 0))
            return 0;
    }
    if (!scrap_allocate(ref, &handle, &status))
        return 0;
    if (!handle)
        return scrap_result(call, status);
    if (!cfp_private(ref, 0xb4ec0, NULL, 0, &status))
        return 0;
    if (status) {
        uint32_t discarded_status;
        if (!dispose_flavor_table(ref, handle, &discarded_status) || !scrap_set(ref, scrap_slot_handle, 0))
            return 0;
    }
    else if (!scrap_set(ref, scrap_slot_keeper, 0))
        return 0;
    return scrap_result(call, status);
}

static int load_legacy_flavors(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* status);

/* Existing entries can be purged by the Memory Manager. */
static int prepare_flavors(const ROMlib_carbon_reference* ref, uint32_t* handle, uint32_t* status)
{
    *status = 0;
    if (!*handle) {
        if (!scrap_allocate(ref, handle, status))
            return 0;
        if (*handle && !load_legacy_flavors(ref, *handle, status))
            return 0;
    }
    if (*handle) {
        if (!*status && (!cfp_native_frame(carbon_vector_GetHandleSize, handle, 1, NULL) || !cfp_private(ref, 0xb5928, NULL, 0, status)))
            return 0;
        if (*status) {
            uint32_t discarded_status;
            return dispose_flavor_table(ref, *handle, &discarded_status) && scrap_set(ref, scrap_slot_handle, 0);
        }
    }
    return 1;
}

static int flavor_table(uint32_t handle, uint32_t* entries, uint32_t* count)
{
    uint32_t table;
    if (!handle || !cfp_get(handle, &table) || !table || !cfp_get(table, count) || table > UINT32_MAX - 4 ||
        *count > (UINT32_MAX - table - 4) / scrap_flavor_bytes)
        return 0;
    *entries = table + 4;
    return 1;
}

static int dispose_flavor_table(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* status)
{
    uint32_t entries, count;
    if (!flavor_table(handle, &entries, &count)) {
        /* A purged table can still require the saved Memory Manager cleanup. */
        return cfp_private(ref, 0x51bb4, &handle, 1, status);
    }
    *status = noErr;
    if (count) {
        if (!cfp_native_frame(carbon_vector_HLock, &handle, 1, NULL) ||
            !cfp_private(ref, 0xb5928, NULL, 0, status))
            return 0;
        for (uint32_t index = 0; index < count && !*status; ++index) {
            uint32_t payload;
            if (!cfp_get(entries + index * scrap_flavor_bytes + 16, &payload))
                return 0;
            if (payload && (!cfp_native_frame(carbon_vector_DisposeHandle, &payload, 1, NULL) ||
                            !cfp_private(ref, 0xb5928, NULL, 0, status)))
                return 0;
        }
    }
    return cfp_native_frame(carbon_vector_DisposeHandle, &handle, 1, NULL) &&
           (*status || cfp_private(ref, 0xb5928, NULL, 0, status));
}

static int find_flavor(uint32_t handle, uint32_t type, uint32_t* match)
{
    uint32_t entries, count;
    if (!flavor_table(handle, &entries, &count))
        return 0;
    *match = 0;
    while (count) {
        const uint32_t entry = entries + --count * scrap_flavor_bytes;
        uint32_t candidate;
        if (!cfp_get(entry, &candidate))
            return 0;
        if (candidate == type) {
            *match = entry;
            break;
        }
    }
    return 1;
}

typedef struct {
    uint32_t type;
    uint32_t flags;
    uint32_t length;
    uint32_t reserved;
    uint32_t data;
    uint16_t attributes;
    uint16_t padding;
} scrap_flavor_record;

static int append_flavor_record(uint32_t handle, const scrap_flavor_record* flavor, uint32_t count,
                                uint32_t* status)
{
    const uint32_t append[] = {US_TO_SYN68K(flavor), handle, scrap_flavor_bytes};
    uint32_t table;
    return cfp_native_frame(carbon_vector_PtrAndHand, append, NELEM(append), status) &&
           (*status || (cfp_get(handle, &table) && cfp_write(table, count + 1)));
}

static int import_legacy_record(uint32_t handle, uint32_t type, uint32_t length, uint32_t* status)
{
    uint32_t existing;
    if (!find_flavor(handle, type, &existing))
        return 0;
    if (existing)
        return 1;

    uint32_t entries, count;
    const _Alignas(8) scrap_flavor_record flavor = {CL(type), 0, CL(length), 0, 0, CW(0x2000), 0};
    return flavor_table(handle, &entries, &count) && append_flavor_record(handle, &flavor, count, status);
}

static int load_memory_flavors(const ROMlib_carbon_reference* ref, uint32_t source, uint32_t handle,
                               uint32_t* status)
{
    uint32_t size;
    if (!cfp_native_frame(carbon_vector_GetHandleSize, &source, 1, &size) ||
        !cfp_private(ref, 0xb5928, NULL, 0, status))
        return 0;
    if (*status)
        return 1;

    for (uint32_t offset = 0; offset < size;) {
        uint32_t data, type, length;
        if (size - offset < 8 || !cfp_get(source, &data) || data > UINT32_MAX - size ||
            !cfp_get(data + offset, &type) || !cfp_get(data + offset + 4, &length))
            return 0;
        if (length > INT32_MAX || length + (length & 1) > size - offset - 8) {
            *status = scrap_bad_legacy_flavor;
            return 1;
        }

        if (!import_legacy_record(handle, type, length, status))
            return 0;
        if (*status)
            return 1;
        /* Classic records start on even boundaries, including zero-length records. */
        offset += 8 + length + (length & 1);
    }
    return 1;
}

static int scan_scrap_file(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t file,
                           uint32_t size, uint32_t* status)
{
    for (uint32_t offset = 0; offset < size;) {
        const uint32_t seek[] = {file, 1, offset};
        if (!cfp_private(ref, 0xb7c50, seek, NELEM(seek), status))
            return 0;
        if (*status)
            return 1;

        _Alignas(8) uint32_t header[2] = {0};
        _Alignas(8) uint32_t count = CL(sizeof header);
        const uint32_t read[] = {file, US_TO_SYN68K(&count), US_TO_SYN68K(header)};
        if (!cfp_private(ref, 0xb7c80, read, NELEM(read), status))
            return 0;
        if (*status)
            return 1;
        const uint32_t length = CL(header[1]);
        if (CL(count) != sizeof header || size - offset < sizeof header ||
            length > INT32_MAX || length + (length & 1) > size - offset - sizeof header) {
            *status = scrap_bad_legacy_flavor;
            return 1;
        }
        if (!import_legacy_record(handle, CL(header[0]), length, status))
            return 0;
        if (*status)
            return 1;
        offset += sizeof header + length + (length & 1);
    }
    return 1;
}

static int load_disk_flavors(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* status)
{
    uint32_t info, name;
    if (!cfp_private(ref, 0xb4ea8, NULL, 0, &info) || !info || !cfp_get(info + 12, &name))
        return 0;

    _Alignas(8) uint16_t volume = 0, file = 0;
    _Alignas(8) uint32_t directory = 0;
    const uint32_t folder[] = {(uint32_t)-32768, 0x6d616373, 0, US_TO_SYN68K(&volume), US_TO_SYN68K(&directory)};
    if (!cfp_private(ref, 0xb23b8, folder, NELEM(folder), status))
        return 0;
    if (*status)
        return 1;
    const uint32_t open[] = {(int16_t)CW(volume), CL(directory), name, 1, US_TO_SYN68K(&file)};
    if (!cfp_private(ref, 0xb8118, open, NELEM(open), status))
        return 0;
    if (*status)
        return 1;

    uint32_t size, close_status;
    const uint32_t refnum = (int16_t)CW(file);
    const int scanned = cfp_private(ref, 0xb4ea8, NULL, 0, &info) && info && cfp_get(info, &size) &&
                        scan_scrap_file(ref, handle, refnum, size, status);
    if (!cfp_private(ref, 0xb7c98, &refnum, 1, &close_status) || !scanned)
        return 0;
    if (!*status)
        *status = close_status;
    return 1;
}

static int load_legacy_flavors(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t* status)
{
    uint32_t info;
    if (!cfp_private(ref, 0xb4ea8, NULL, 0, &info) || !info)
        return 0;
    uint16_t raw_state;
    const void* field = ROMlib_carbon_guest_memory(info + 10, sizeof raw_state, 0);
    if (!field)
        return 0;
    memcpy(&raw_state, field, sizeof raw_state);
    const int16_t state = CW(raw_state);
    *status = noErr;
    if (state < 0)
        return 1;
    if (state == 0) {
        if (!load_disk_flavors(ref, handle, status))
            return 0;
    }
    else {
        uint32_t source;
        if (!cfp_private(ref, 0xb4ea8, NULL, 0, &info) || !info ||
            !cfp_get(info + 4, &source) || !load_memory_flavors(ref, source, handle, status))
            return 0;
    }
    if (*status)
        return 1;

    uint32_t entries, count;
    if (!flavor_table(handle, &entries, &count))
        return 0;
    if (!count)
        return 1;

    /* The saved conversion routines own the registered translators and their handles. */
    _Alignas(8) uint32_t translators = 0;
    const uint32_t output = US_TO_SYN68K(&translators);
    if (!cfp_private(ref, 0x50de4, &output, 1, status))
        return 0;
    if (*status || !translators)
        return 1;

    const uint32_t translate[] = {handle, CL(translators)};
    uint32_t list, cleanup_status;
    if (!cfp_private(ref, 0x51684, translate, NELEM(translate), status) ||
        !cfp_get(CL(translators), &list) || !cfp_private(ref, 0x50d84, &list, 1, &cleanup_status))
        return 0;
    if (!cleanup_status) {
        const uint32_t dispose = CL(translators);
        if (!cfp_native_frame(carbon_vector_DisposeHandle, &dispose, 1, NULL) ||
            !cfp_private(ref, 0xb5928, NULL, 0, &cleanup_status))
            return 0;
    }
    if (!*status)
        *status = cleanup_status;
    return 1;
}

static int append_flavor(const ROMlib_carbon_reference* ref, uint32_t handle, scrap_flavor_record* flavor,
                          uint32_t data, uint32_t* status)
{
    uint32_t entries, count;
    if (!flavor_table(handle, &entries, &count))
        return 0;

    const bool sender_only = CL(flavor->flags) & scrap_sender_only;
    const bool has_data = CW(flavor->attributes) & 0x2000;
    *status = noErr;
    if (sender_only && has_data) {
        const uint32_t copy[] = {data, US_TO_SYN68K(&flavor->data), CL(flavor->length)};
        if (!cfp_private(ref, 0xb6ca8, copy, NELEM(copy), status))
            return 0;
        if (*status)
            return 1;
    }

    if (!append_flavor_record(handle, flavor, count, status))
        return 0;
    if (*status) {
        const uint32_t payload = CL(flavor->data);
        return !payload || cfp_native_frame(carbon_vector_DisposeHandle, &payload, 1, NULL);
    }
    if (sender_only || !has_data)
        return 1;

    const uint32_t publish[] = {data ? CL(flavor->length) : 0, CL(flavor->type), data};
    if (!cfp_private(ref, 0xb4ef0, publish, NELEM(publish), status))
        return 0;
    if (*status) {
        uint32_t bytes, memory_status;
        if (!cfp_native_frame(carbon_vector_GetHandleSize, &handle, 1, &bytes) ||
            !cfp_private(ref, 0xb5928, NULL, 0, &memory_status))
            return 0;
        if (!memory_status && bytes >= scrap_flavor_bytes) {
            const uint32_t resize[] = {handle, bytes - scrap_flavor_bytes};
            if (!cfp_native_frame(carbon_vector_SetHandleSize, resize, NELEM(resize), NULL) ||
                !cfp_private(ref, 0xb5928, NULL, 0, &memory_status))
                return 0;
            if (!memory_status) {
                uint32_t table;
                return cfp_get(handle, &table) && cfp_write(table, count);
            }
        }
    }
    return 1;
}

static int flavor_attributes(uint32_t entry, uint16_t* attributes);

static int replace_flavor(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t entry,
                          const scrap_flavor_record* flavor, uint32_t data, uint32_t* status)
{
    const uint32_t type = CL(flavor->type);
    const uint32_t length = CL(flavor->length);
    const uint32_t flags = CL(flavor->flags);
    uint32_t old_length, old_flags;
    if (!cfp_get(entry + 8, &old_length) || !cfp_get(entry + 4, &old_flags))
        return 0;
    if (old_flags != flags)
        *status = scrap_flags_mismatch;
    else if (old_length == UINT32_MAX)
        *status = length == UINT32_MAX ? scrap_duplicate_promise : noErr;
    else if (old_length != length)
        *status = scrap_size_mismatch;
    else
        *status = data ? noErr : scrap_data_missing;
    if (*status)
        return 1;
    if (!data)
        return cfp_write(entry + 8, length);

    uint32_t payload;
    if (!cfp_get(entry + 16, &payload))
        return 0;
    _Alignas(8) uint32_t guest_payload = CL(payload);
    if (flags & scrap_sender_only) {
        const uint32_t copy[] = {data, US_TO_SYN68K(&guest_payload), length};
        if (!cfp_private(ref, 0xb6ca8, copy, NELEM(copy), status))
            return 0;
    }
    else {
        const uint32_t publish[] = {length, type, data};
        if (!cfp_private(ref, 0xb4ef0, publish, NELEM(publish), status))
            return 0;
    }
    if (*status)
        return 1;

    /* Publishing can move the flavor array, so resolve the entry again. */
    uint16_t attributes;
    if (!find_flavor(handle, type, &entry) || !entry || !flavor_attributes(entry, &attributes))
        return 0;
    uint16_t* saved_attributes = ROMlib_carbon_guest_memory(entry + 20, sizeof *saved_attributes, 1);
    if (!saved_attributes || !cfp_write(entry + 16, CL(guest_payload)) || !cfp_write(entry + 8, length))
        return 0;
    const uint16_t updated = CW(attributes | 0x2000);
    memcpy(saved_attributes, &updated, sizeof updated);
    return 1;
}

static int put_flavor(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t mode, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t type = call->words[1], flags = call->words[2], data = call->words[4];
    const int32_t length = call->words[3];
    if (length < -1)
        return scrap_result(call, scrap_size_invalid);
    if (type == scrap_reserved_type)
        return scrap_result(call, scrap_type_invalid);
    if (flags & ~scrap_sender_only)
        return scrap_result(call, scrap_flags_invalid);
    if (length > 0 && !data)
        return scrap_result(call, scrap_data_missing);
    if (!handle)
        return scrap_result(call, noScrapErr);
    uint32_t generation, existing, status;
    if (!scrap_generation(ref, &generation))
        return 0;
    if (call->words[0] != generation)
        return scrap_result(call, scrap_stale);
    if (!(mode & 5))
        return scrap_result(call, scrap_bad_process_state);
    if (length > 0 && !ROMlib_carbon_guest_memory(data, (uint32_t)length, 0))
        return 0;

    _Alignas(32) scrap_flavor_record flavor = {
        CL(type), CL(flags), CL((uint32_t)length), 0, 0, CW(!data || length == -1 ? 0x4000 : 0x2000), 0};

    if (!find_flavor(handle, type, &existing))
        return 0;
    if (!existing)
        return append_flavor(ref, handle, &flavor, data, &status) && scrap_result(call, status);
    return replace_flavor(ref, handle, existing, &flavor, data, &status) && scrap_result(call, status);
}

static int list_flavors(uint32_t handle, uint32_t capacity, uint32_t output, uint32_t count_output)
{
    uint32_t entries, count;
    if (!flavor_table(handle, &entries, &count))
        return 0;
    if (count > capacity)
        count = capacity;
    if (count && (count > (UINT32_MAX - output) / 8 || !ROMlib_carbon_guest_memory(output, count * 8, 1)))
        return 0;
    for (uint32_t i = 0; i < count; ++i)
        if (!cfp_move(output + 8 * i, entries + scrap_flavor_bytes * i, 8))
            return 0;
    return cfp_write(count_output, count);
}

static int flavor_attributes(uint32_t entry, uint16_t* attributes)
{
    const void* saved = ROMlib_carbon_guest_memory(entry + 20, sizeof *attributes, 0);
    if (!saved)
        return 0;
    memcpy(attributes, saved, sizeof *attributes);
    *attributes = CW(*attributes);
    return 1;
}

static int call_scrap_keeper(const ROMlib_carbon_reference* ref, uint32_t scrap, uint32_t type, uint32_t keeper,
                             uint32_t* status)
{
    uint32_t context;
    if (!scrap_global(ref, scrap_slot_keeper_data, &context))
        return 0;
    const uint32_t args[] = {scrap, type, context, keeper};
    return cfp_private(ref, 0xb30d8, args, NELEM(args), status);
}

static int call_in_promises(const ROMlib_carbon_reference* ref, uint32_t handle, ROMlib_carbon_ppc_frame* call)
{
    uint32_t entries, remaining, scrap;
    if (!flavor_table(handle, &entries, &remaining) || !scrap_generation(ref, &scrap))
        return 0;
    while (remaining) {
        uint32_t count, flags, keeper;
        uint16_t attributes;
        if (!flavor_table(handle, &entries, &count) || remaining > count)
            return 0;
        const uint32_t entry = entries + --remaining * scrap_flavor_bytes;
        if (!cfp_get(entry + 4, &flags) || !flavor_attributes(entry, &attributes))
            return 0;
        if ((flags & scrap_sender_only) || (attributes & 0x6000) != 0x4000)
            continue;
        if (!scrap_global(ref, scrap_slot_keeper, &keeper))
            return 0;
        if (keeper) {
            uint32_t type, ignored_status;
            if (!cfp_get(entry, &type) || !call_scrap_keeper(ref, scrap, type, keeper, &ignored_status))
                return 0;
        }
    }
    return scrap_result(call, noErr);
}

static int read_flavor_size(const ROMlib_carbon_reference* ref, uint32_t scrap, uint32_t handle, uint32_t type,
                            uint32_t output, uint32_t* status)
{
    uint32_t entry, size;
    if (!find_flavor(handle, type, &entry))
        return 0;
    *status = noErr;
    if (!entry) {
        *status = scrap_flavor_missing;
        return 1;
    }
    if (!cfp_get(entry + 8, &size))
        return 0;
    if (size != UINT32_MAX)
        return cfp_write(output, size);

    uint32_t entries, count;
    uint16_t attributes;
    if (!flavor_attributes(entry, &attributes) || !flavor_table(handle, &entries, &count))
        return 0;
    const uint32_t index = (entry - entries) / scrap_flavor_bytes;
    if (attributes & 0x8000) {
        /* A system scrap flavor may publish another flavor before fetching its size. */
        const uint32_t args[] = {scrap, handle, index, type};
        if (!cfp_private(ref, 0x503d8, args, NELEM(args), status))
            return 0;
    }
    else if (attributes & 0x4000) {
        uint32_t keeper;
        if (!scrap_global(ref, scrap_slot_keeper, &keeper))
            return 0;
        if (!keeper) {
            *status = scrap_keeper_missing;
            return 1;
        }
        if (!call_scrap_keeper(ref, scrap, type, keeper, status))
            return 0;
        if (!*status) {
            if (!flavor_table(handle, &entries, &count) || index >= count ||
                !flavor_attributes(entries + index * scrap_flavor_bytes, &attributes))
                return 0;
            if (!(attributes & 0x2000))
                *status = scrap_promise_unfulfilled;
        }
    }
    if (*status)
        return 1;

    /* A promise keeper may resize the handle while adding the data. */
    if (!flavor_table(handle, &entries, &count) || index >= count ||
        !cfp_get(entries + index * scrap_flavor_bytes + 8, &size))
        return 0;
    if (size == UINT32_MAX) {
        *status = scrap_promise_unfulfilled;
        return 1;
    }
    return cfp_write(output, size);
}

static int read_public_flavor(const ROMlib_carbon_reference* ref, uint32_t type, uint32_t capacity,
                              uint32_t output, ROMlib_carbon_ppc_frame* call)
{
    _Alignas(8) uint16_t allocation_status = 0;
    const uint32_t allocate[] = {0, US_TO_SYN68K(&allocation_status)};
    uint32_t handle;
    if (!cfp_native_frame(carbon_vector_TempNewHandle, allocate, NELEM(allocate), &handle)) {
        const uint32_t args[] = {type, capacity, output};
        uint32_t status;
        return cfp_private(ref, 0x521cc, args, NELEM(args), &status) && scrap_result(call, status);
    }
    if (allocation_status)
        return scrap_result(call, (int16_t)CW(allocation_status));

    _Alignas(8) uint32_t offset = 0;
    const uint32_t read[] = {handle, type, US_TO_SYN68K(&offset)};
    uint32_t size;
    int ok = cfp_private(ref, 0xb4ed8, read, NELEM(read), &size);
    if (ok && (int32_t)size > 0) {
        const uint32_t bytes = size < capacity ? size : capacity;
        uint32_t payload;
        ok = !bytes || (cfp_get(handle, &payload) && cfp_move(output, payload, bytes));
    }
    if (!cfp_native_frame(carbon_vector_DisposeHandle, &handle, 1, NULL) || !ok)
        return 0;
    if ((int32_t)size < 0 && (int16_t)size)
        return scrap_result(call, (int16_t)size);
    uint32_t status;
    return cfp_private(ref, 0xb5928, NULL, 0, &status) && scrap_result(call, status);
}

static int flavor_payload(const ROMlib_carbon_reference* ref, uint32_t handle, int operation, uint32_t capacity,
                          ROMlib_carbon_ppc_frame* call)
{
    const uint32_t type = call->words[1], output = call->words[2];
    uint32_t status;
    if (!read_flavor_size(ref, call->words[0], handle, type, output, &status))
        return 0;
    if (status || operation == carbon_scrap_size)
        return scrap_result(call, status);
    uint32_t entry, flags;
    if (!find_flavor(handle, type, &entry) || !entry || !cfp_get(entry + 4, &flags))
        return 0;
    if (!(flags & scrap_sender_only))
        return read_public_flavor(ref, type, capacity, call->words[3], call);
    uint32_t size, payload_handle, payload;
    if (!cfp_get(output, &size) || (int32_t)size < 0)
        return 0;
    const uint32_t bytes = size < capacity ? size : capacity;
    if (bytes && (!cfp_get(entry + 16, &payload_handle) || !cfp_get(payload_handle, &payload) ||
                  !cfp_move(call->words[3], payload, bytes)))
        return 0;
    return scrap_result(call, noErr);
}

static int read_flavors(const ROMlib_carbon_reference* ref, uint32_t handle, uint32_t mode, int operation,
                        ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const uint32_t output = operation == carbon_scrap_count || operation == carbon_scrap_list ? args[1] : args[2];
    const uint32_t type = args[1];
    uint32_t capacity = 0, generation, status;
    if (!output || (operation == carbon_scrap_list && !args[2]) || (operation == carbon_scrap_data && !args[3]))
        return scrap_result(call, paramErr);
    if ((operation == carbon_scrap_list || operation == carbon_scrap_data) && !cfp_get(output, &capacity))
        return 0;
    if (operation == carbon_scrap_list && !capacity)
        return scrap_result(call, noErr);
    if (operation == carbon_scrap_data && (int32_t)capacity < 0)
        return scrap_result(call, paramErr);
    if (operation >= carbon_scrap_flags && type == scrap_reserved_type)
        return scrap_result(call, scrap_type_invalid);
    if (!ROMlib_carbon_guest_memory(output, 4, 1) ||
        (operation == carbon_scrap_data && capacity && !ROMlib_carbon_guest_memory(args[3], capacity, 1)) ||
        !scrap_generation(ref, &generation))
        return 0;
    if (args[0] != generation)
        return scrap_result(call, scrap_stale);
    if (!(mode & ~2u))
        return scrap_result(call, scrap_bad_process_state);
    if (!prepare_flavors(ref, &handle, &status))
        return 0;
    if (status)
        return scrap_result(call, status);
    if (operation == carbon_scrap_count) {
        uint32_t entries, count;
        return flavor_table(handle, &entries, &count) && cfp_write(output, count) && scrap_result(call, noErr);
    }
    if (operation == carbon_scrap_list)
        return list_flavors(handle, capacity, args[2], output) && scrap_result(call, noErr);
    if (operation == carbon_scrap_flags) {
        uint32_t entry, flags;
        if (!find_flavor(handle, type, &entry))
            return 0;
        if (!entry)
            return scrap_result(call, scrap_flavor_missing);
        return cfp_get(entry + 4, &flags) && cfp_write(output, flags) && scrap_result(call, noErr);
    }
    return flavor_payload(ref, handle, operation, capacity, call);
}

int ROMlib_carbon_scrap(const char* name, uint32_t offset, int operation, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (ref.code_offset != offset || ref.code_size != 0xb8fb4 || !ref.toc || ref.toc_offset != 0x2f78 ||
        ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32_t mode, handle, generation;
    if (!scrap_global(&ref, scrap_slot_mode, &mode) || !scrap_global(&ref, scrap_slot_handle, &handle))
        return 0;
    switch (operation) {
    case carbon_scrap_get:
        if (!call->words[0])
            return scrap_result(call, paramErr);
        return ((mode & 5) ? scrap_generation(&ref, &generation)
                           : scrap_global(&ref, scrap_slot_generation, &generation)) &&
               cfp_write(call->words[0], generation) && scrap_result(call, noErr);
    case carbon_scrap_clear:
        return clear_scrap(&ref, mode, handle, call);
    case carbon_scrap_put:
        return put_flavor(&ref, handle, mode, call);
    case carbon_scrap_promises:
        if (!(mode & 5))
            return scrap_result(call, scrap_bad_process_state);
        if (!handle)
            return scrap_result(call, noErr);
        return call_in_promises(&ref, handle, call);
    case carbon_scrap_keeper:
        if (!scrap_generation(&ref, &generation))
            return 0;
        if (call->words[0] != generation)
            return scrap_result(call, scrap_stale);
        if (!(mode & 255))
            return scrap_result(call, scrap_bad_process_state);
        return scrap_set(&ref, scrap_slot_keeper, call->words[1]) &&
               scrap_set(&ref, scrap_slot_keeper_data, call->words[2]) && scrap_result(call, noErr);
    default:
        return read_flavors(&ref, handle, mode, operation, call);
    }
}
