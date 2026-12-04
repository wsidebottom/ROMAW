/*+===================================================================
  File:      cf_arrays.c

  Summary:   CoreFoundation 1.4 array layouts, callback dispatch, backing-store transitions and sorting.

  Classes:   None.

  Functions: ROMlib_cfarray_append, ROMlib_cfarray_append_array, ROMlib_cfarray_contains, ROMlib_cfarray_count_value,
             ROMlib_cfarray_create_copy, ROMlib_cfarray_create_mutable, ROMlib_cfarray_create_mutable_copy,
             ROMlib_cfarray_exchange, ROMlib_cfarray_first, ROMlib_cfarray_insert, ROMlib_cfarray_last,
             ROMlib_cfarray_remove, ROMlib_cfarray_remove_all, ROMlib_cfarray_replace, ROMlib_cfarray_set,
             ROMlib_cfarray_sort, ROMlib_cfarray_try_call, ROMlib_cfarray_try_finalize

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

#include "cf_batch.h"
#include <limits.h>

static uint32 array_header(uint32 flags)
{
    return ((flags & 3) ? 16 : 12) + (((flags >> 2) & 3) == 3 ? 20 : 0);
}

static uint32 array_callbacks(const ROMlib_carbon_reference* reference, uint32 array)
{
    uint32 flags = cfp_read(array + 4), kind = (flags >> 2) & 3;
    if (kind == 0)
        return US_TO_SYN68K(reference->toc) + 0x3248;
    if (kind == 1)
        return US_TO_SYN68K(reference->toc) + 0x3234;
    return array + ((flags & 3) ? 16 : 12);
}

static int array_callbacks_equal(uint32 first, uint32 second)
{
    for (unsigned i = 4; i <= 16; i += 4)
        if (cfp_read(first + i) != cfp_read(second + i))
            return 0;
    return 1;
}

static uint32 array_factory(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 mode, uint32 capacity,
                            uint32 callbacks)
{
    if ((int32)capacity < 0)
        return 0;
    callbacks = ROMlib_carbon_canonical_cf_callbacks(callbacks, reference->toc);
    uint32 null_callbacks = US_TO_SYN68K(reference->toc) + 0x3248;
    uint32 type_callbacks = US_TO_SYN68K(reference->toc) + 0x3234;
    unsigned kind = !callbacks || array_callbacks_equal(callbacks, null_callbacks)                    ? 0
                    : callbacks == type_callbacks || array_callbacks_equal(callbacks, type_callbacks) ? 1
                                                                                                      : 3;
    uint32 flags = (mode & 3) | (kind << 2);
    uint64 extra = array_header(flags) - 8;
    if ((mode & 3) < 2)
        extra += (uint64)capacity * 4;
    if (extra > INT32_MAX)
        return 0;
    uint32 create[] = {allocator, cfp_toc(reference, 0x8c0), (uint32)extra, 0}, array;
    if (!cfp_call("_CFRuntimeCreateInstance", create, 4, &array) || !array)
        return 0;
    cfp_write(array + 4, (cfp_read(array + 4) & ~127u) | flags);
    cfp_write(array + 8, 0);
    if ((mode & 3) == 1)
        cfp_write(array + 12, capacity);
    else if ((mode & 3) >= 2)
        cfp_write(array + 12, 0);
    if (kind == 3 && !cfp_move(array + ((mode & 3) ? 16 : 12), callbacks, 20))
        return 0;
    return array;
}

static int array_range(uint32 array, uint32 location, uint32 length, uint32* count)
{
    if (!array || !cfp_get(array + 8, count))
        return cfp_failure("Native Carbon CFArray requires an object");
    if ((int32)location < 0 || (int32)length < 0 || (int32)*count < 0 || (uint64)location + length > *count)
        return cfp_failure("Native Carbon CFArray range is invalid");
    return 1;
}

static int array_slot(uint32 array, uint32 index, uint32* slot)
{
    uint32 flags = cfp_read(array + 4), mode = flags & 3;
    if (mode < 2) {
        *slot = array + array_header(flags) + index * 4;
        return 1;
    }
    uint32 storage = cfp_read(array + 12);
    if (mode == 2) {
        const Byte* first = ROMlib_carbon_guest_memory(storage, 1, 0);
        if (!first)
            return 0;
        *slot = storage + 4 + ((uint32)*first + index) * 4;
        return 1;
    }
    *slot = ROMlib_cfc_storage_index(storage, index, 0, NULL);
    return *slot != 0;
}

static int array_value(uint32 array, uint32 index, uint32* value)
{
    uint32 slot;
    return array_slot(array, index, &slot) && cfp_get(slot, value);
}

static int array_builtin_callback(const ROMlib_carbon_reference* reference, uint32 callbacks, uint32 procedure,
                                  uint32 descriptor, uint32 worker)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (callbacks != toc + 0x3234 || procedure != toc + descriptor)
        return 0;
    const uint32 entry = cfp_read(US_TO_SYN68K(reference->function));
    return cfp_read(procedure) == entry - reference->code_offset + worker && cfp_read(procedure + 4) == toc;
}

static int array_retain_value(const ROMlib_carbon_reference* reference, uint32 callbacks, uint32 allocator,
                              uint32* value)
{
    const uint32 procedure = cfp_read(callbacks + 4);
    if (!procedure)
        return 1;
    if (array_builtin_callback(reference, callbacks, procedure, 0x1294, 0x17a50)) {
        void* object = *value ? ROMlib_carbon_guest_memory(*value, 8, 1) : NULL;
        if (!object)
            return cfp_failure("Invalid CFArray value for the type retain callback");
        void* retained = ROMlib_carbon_cf_retain(object);
        if (!retained)
            return 0;
        *value = US_TO_SYN68K(retained);
        return 1;
    }
    const uint32 arguments[] = {allocator, *value};
    return cfp_callback(procedure, arguments, 2, value);
}

static int array_release_value(const ROMlib_carbon_reference* reference, uint32 callbacks, uint32 allocator,
                               uint32 value)
{
    const uint32 procedure = cfp_read(callbacks + 8);
    if (!procedure)
        return 1;
    if (array_builtin_callback(reference, callbacks, procedure, 0x128c, 0x17a78)) {
        void* object = value ? ROMlib_carbon_guest_memory(value, 8, 1) : NULL;
        if (!object)
            return cfp_failure("Invalid CFArray value for the type release callback");
        ROMlib_carbon_cf_release(object);
        return 1;
    }
    const uint32 arguments[] = {allocator, value};
    return cfp_callback(procedure, arguments, 2, NULL);
}

/* Preserve identity before invoking equality, searched value as the first
   callback argument, and fresh callback/storage reads after reentrant calls. */
static int array_matches(const ROMlib_carbon_reference* reference, uint32 array, uint32 callbacks, uint32 index,
                         uint32 sought, uint32* matches)
{
    uint32 value;
    if (!array_value(array, index, &value))
        return 0;
    *matches = value == sought;
    if (!*matches) {
        uint32 procedure = cfp_read(callbacks + 16);
        if (procedure) {
            if (array_builtin_callback(reference, callbacks, procedure, 0x20ac, 0x5367c))
                *matches = ROMlib_cfvalue_equal(sought, value);
            else {
                uint32 arguments[] = {sought, value};
                if (!cfp_callback(procedure, arguments, 2, matches))
                    return 0;
            }
        }
    }
    return 1;
}

static int array_publish_storage(uint32 array, uint32 storage, uint32 mode)
{
    uint32 flags;
    return cfp_get(array + 4, &flags) && cfp_write(array + 12, storage) &&
           cfp_write(array + 4, (flags & ~3u) | mode);
}

static int array_release_range(const ROMlib_carbon_reference* reference, uint32 array, uint32 location, uint32 length,
                               uint32 clear)
{
    const uint32 mode = cfp_read(array + 4) & 3;
    const uint32 callbacks = array_callbacks(reference, array);
    const uint32 storage = mode >= 2 ? cfp_read(array + 12) : 0;
    const int release_values = length && cfp_read(callbacks + 8) && (mode < 2 || storage);
    const int release_storage = clear && !location && length == cfp_read(array + 8) && mode >= 2;
    uint32 allocator = 0;
    if ((release_values || (release_storage && mode == 2 && storage)) &&
        !cfp_call("CFGetAllocator", &array, 1, &allocator))
        return 0;
    if (release_values) {
        uint32 start;
        if (mode != 3 && !array_slot(array, location, &start))
            return 0;
        for (uint32 offset = 0; offset < length; ++offset) {
            uint32 value;
            const int read = mode == 3 ? array_value(array, location + offset, &value)
                                      : cfp_get(start + offset * 4, &value);
            if (!read || !array_release_value(reference, callbacks, allocator, value))
                return 0;
        }
    }
    if (release_storage) {
        if (storage) {
            const uint32 arguments[] = {allocator, storage};
            if (mode == 3 ? !cfp_call("CFRelease", &storage, 1, NULL)
                          : !cfp_call("CFAllocatorDeallocate", arguments, NELEM(arguments), NULL))
                return 0;
        }
        return array_publish_storage(array, 0, 2);
    }
    return 1;
}

int ROMlib_cfarray_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 array)
{
    if (!cfp_is_original_callback(reference, finalize, 0x1474, 0x1b54c))
        return 0;
    uint32 count;
    if (!cfp_get(array + 8, &count))
        return -1;
    return array_release_range(reference, array, 0, count, 1) ? 1 : -1;
}

static int array_storage_resize(uint32 storage, uint32 location, uint32 removed, uint32 inserted)
{
    if (inserted > removed)
        return ROMlib_cfc_storage_insert(storage, location + removed, inserted - removed);
    if (removed > inserted)
        return ROMlib_cfc_storage_delete(storage, location + inserted, removed - inserted);
    return 1;
}

static unsigned array_deque_capacity(unsigned count)
{
    unsigned capacity = 4;
    while (capacity <= count)
        capacity *= 2;
    return MIN(capacity, 254);
}

static int array_create_deque(uint32 allocator, uint32 count, uint32* storage, uint32* values)
{
    const unsigned capacity = array_deque_capacity(count);
    const uint32 allocate[] = {allocator, capacity * 4 + 4, 0};
    if (!cfp_call("CFAllocatorAllocate", allocate, NELEM(allocate), storage) || !*storage)
        return cfp_failure("Native Carbon CFArray deque allocation failed");
    Byte* header = ROMlib_carbon_guest_memory(*storage, 2, 1);
    if (!header)
        return 0;
    header[0] = (Byte)((capacity - count) / 2);
    header[1] = (Byte)capacity;
    *values = *storage + 4 + header[0] * 4;
    return 1;
}

static int array_create_tree(const ROMlib_carbon_reference* reference, uint32 array, uint32 allocator,
                             uint32 count, uint32 values)
{
    const uint32 storage = ROMlib_cfc_storage_create(reference, allocator, 4);
    if (!storage)
        return cfp_failure("Native Carbon CFArray storage allocation failed");
    if (!ROMlib_cfc_storage_insert(storage, 0, count) ||
        (values && !ROMlib_cfc_storage_transfer(storage, 0, count, values, 1))) {
        cfp_call("CFRelease", &storage, 1, NULL);
        return 0;
    }
    return array_publish_storage(array, storage, 3);
}

static int array_downgrade_storage(uint32 array, uint32 allocator, uint32 storage, uint32 count)
{
    uint32 deque, values;
    if (!array_create_deque(allocator, count, &deque, &values))
        return 0;
    if (!ROMlib_cfc_storage_transfer(storage, 0, count, values, 0)) {
        const uint32 release[] = {allocator, deque};
        cfp_call("CFAllocatorDeallocate", release, NELEM(release), NULL);
        return 0;
    }
    return array_publish_storage(array, deque, 2) && cfp_call("CFRelease", &storage, 1, NULL);
}

/* The reference moves the shorter side when removing values. For growth,
   it prefers the side with spare slots and recenters only when necessary. */
static int array_resize_deque(uint32 array, uint32 allocator, uint32 storage, uint32 count,
                              uint32 prefix, uint32 removed, uint32 inserted)
{
    const uint32 required = count - removed + inserted, suffix = count - removed - prefix;
    Byte* header = ROMlib_carbon_guest_memory(storage, 2, 1);
    if (!header)
        return 0;
    const int left = header[0], delta = (int)inserted - (int)removed;
    uint32 capacity = header[1];
    if (left + count > capacity)
        return cfp_failure("Native Carbon CFArray deque header is invalid");
    if (required > capacity) {
        capacity = array_deque_capacity(required);
        const uint32 resize[] = {allocator, storage, capacity * 4 + 4, 0};
        if (!cfp_call("CFAllocatorReallocate", resize, NELEM(resize), &storage) || !storage)
            return cfp_failure("Native Carbon CFArray deque resize failed");
        header = ROMlib_carbon_guest_memory(storage, 2, 1);
        if (!header || !cfp_write(array + 12, storage))
            return 0;
        header[1] = (Byte)capacity;
    }

    const int right = capacity - left - count;
    const uint32 values = storage + 4;
    int base = left;
    if ((delta < 0 && prefix < suffix) || (delta >= 0 && (!prefix || right <= left) && delta <= left)) {
        base = left - delta;
        if (!cfp_move(values + base * 4, values + left * 4, prefix * 4))
            return 0;
    }
    else if ((delta < 0 && suffix <= prefix) || (delta >= 0 && (!suffix || left < right) && delta <= right)) {
        if (!cfp_move(values + (left + prefix + inserted) * 4, values + (left + prefix + removed) * 4, suffix * 4))
            return 0;
    }
    else {
        base = (capacity - required) / 2;
        if (!cfp_move(values + base * 4, values + left * 4, prefix * 4) ||
            !cfp_move(values + (base + prefix + inserted) * 4, values + (left + prefix + removed) * 4, suffix * 4))
            return 0;
    }
    header[0] = (Byte)base;
    return 1;
}

static int array_replace(const ROMlib_carbon_reference* reference, uint32 array, uint32 location, uint32 removed,
                         uint32 incoming, uint32 inserted)
{
    uint32 count;
    if (!array_range(array, location, removed, &count))
        return 0;
    if ((int32)inserted < 0)
        return cfp_failure("Native Carbon CFArray replacement count is negative");
    uint64 required = (uint64)count - removed + inserted;
    if (required > INT32_MAX / 4)
        return cfp_failure("Native Carbon CFArray replacement length overflow");
    uint32 mode = cfp_read(array + 4) & 3;
    if (!mode)
        return cfp_failure("Native Carbon cannot resize an immutable CFArray");
    if (mode == 1 && required > cfp_read(array + 12))
        return cfp_failure("Native Carbon CFArray replacement exceeds fixed capacity");
    uint32 callbacks = array_callbacks(reference, array), allocator;
    if (!cfp_call("CFGetAllocator", &array, 1, &allocator))
        return 0;
    _Alignas(1024) uint32 local[256];
    uint32 temporary = US_TO_SYN68K(local);
    int allocated = inserted > NELEM(local);
    if (allocated) {
        uint32 arguments[] = {allocator, inserted * 4, 0};
        if (!cfp_call("CFAllocatorAllocate", arguments, 3, &temporary))
            return 0;
        if (!temporary)
            return cfp_failure("Native Carbon CFArray replacement allocation failed");
    }
    if (!cfp_move(temporary, incoming, inserted * 4))
        return 0;
    if (cfp_read(callbacks + 4)) {
        for (uint32 i = 0; i < inserted; ++i) {
            uint32 value;
            if (!cfp_get(temporary + i * 4, &value) || !array_retain_value(reference, callbacks, allocator, &value) ||
                !cfp_write(temporary + i * 4, value))
                return 0;
        }
    }
    /* Retains may change flags. The reference chooses its fixed/variable path
       only after all incoming values have been copied and retained. */
    mode = cfp_read(array + 4) & 3;
    if (mode == 1) {
        uint32 base = array + array_header(cfp_read(array + 4));
        if (!array_release_range(reference, array, location, removed, 0))
            return 0;
        uint32 tail = count - location - removed;
        if (inserted != removed && tail &&
            !cfp_move(base + (location + inserted) * 4, base + (location + removed) * 4, tail * 4))
            return 0;
        if (!cfp_move(base + location * 4, temporary, inserted * 4))
            return 0;
    }
    else {
        if (!array_release_range(reference, array, location, removed, 0))
            return 0;
        mode = cfp_read(array + 4) & 3;
        uint32 storage = cfp_read(array + 12);
        if (mode == 3) {
            if (!array_storage_resize(storage, location, removed, inserted) ||
                (required <= 127 && !array_downgrade_storage(array, allocator, storage, (uint32)required)))
                return 0;
        }
        else if (!storage) {
            if (required >= 254) {
                if (!array_create_tree(reference, array, allocator, (uint32)required, 0))
                    return 0;
            }
            else {
                uint32 base;
                if (!array_create_deque(allocator, inserted, &storage, &base) ||
                    !array_publish_storage(array, storage, 2))
                    return 0;
            }
        }
        else if (required >= 254) {
            uint32 base;
            const uint32 release[] = {allocator, storage};
            if (!array_slot(array, 0, &base) || !array_create_tree(reference, array, allocator, count, base) ||
                !cfp_call("CFAllocatorDeallocate", release, NELEM(release), NULL) ||
                !array_storage_resize(cfp_read(array + 12), location, removed, inserted))
                return 0;
        }
        else if (inserted != removed &&
                 !array_resize_deque(array, allocator, storage, count, location, removed, inserted))
            return 0;
        if (inserted) {
            if ((cfp_read(array + 4) & 3) == 3) {
                if (!ROMlib_cfc_storage_transfer(cfp_read(array + 12), location, inserted, temporary, 1))
                    return 0;
            }
            else {
                uint32 slot;
                if (!array_slot(array, location, &slot) || !cfp_move(slot, temporary, inserted * 4))
                    return 0;
            }
        }
    }
    cfp_write(array + 8, (uint32)required);
    if (allocated) {
        uint32 arguments[] = {allocator, temporary};
        if (!cfp_call("CFAllocatorDeallocate", arguments, 2, NULL))
            return 0;
    }
    return 1;
}

uint32 ROMlib_cfarray_create_mutable(uint32 allocator, uint32 capacity, uint32 callbacks)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {allocator, capacity, callbacks}, result = 0;
    if (cfp_reference("CFArrayCreateMutable", 0x1ba48, arguments, 3, &reference, &result))
        result = array_factory(&reference, allocator, capacity ? 1 : 2, capacity, callbacks);
    return result;
}

static uint32 array_create_copy(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 source)
{
    uint32 count, callbacks = array_callbacks(reference, source);
    if (!cfp_get(source + 8, &count))
        return 0;
    const uint32 array = array_factory(reference, allocator, 0, count, callbacks);
    if (!array)
        return 0;
    const uint32 destination = array + array_header(cfp_read(array + 4));
    uint32 owner;
    if (!cfp_call("CFGetAllocator", &array, 1, &owner)) {
        cfp_call("CFRelease", &array, 1, NULL);
        return 0;
    }
    for (uint32 i = 0; i < count; ++i) {
        uint32 value;
        if (!array_value(source, i, &value) || !array_retain_value(reference, callbacks, owner, &value) ||
            !cfp_write(destination + i * 4, value) || !cfp_write(array + 8, i + 1)) {
            cfp_call("CFRelease", &array, 1, NULL);
            return 0;
        }
    }
    return array;
}

uint32 ROMlib_cfarray_create_copy(uint32 allocator, uint32 source)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {allocator, source}, result = 0;
    if (cfp_reference("CFArrayCreateCopy", 0x1ba84, arguments, 2, &reference, &result))
        result = array_create_copy(&reference, allocator, source);
    return result;
}

static uint32 array_create_mutable_copy(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 capacity,
                                        uint32 source)
{
    uint32 count;
    if (!cfp_get(source + 8, &count) || (int32)count < 0 || (capacity && count > capacity))
        return 0;
    const uint32 array = array_factory(reference, allocator, capacity ? 1 : 2, capacity, array_callbacks(reference, source));
    if (!array)
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        uint32 value;
        _Alignas(16) uint32 word;
        if (!array_value(source, i, &value)) {
            cfp_call("CFRelease", &array, 1, NULL);
            return 0;
        }
        word = CL(value);
        if (!array_replace(reference, array, i, 0, US_TO_SYN68K(&word), 1)) {
            cfp_call("CFRelease", &array, 1, NULL);
            return 0;
        }
    }
    return array;
}

uint32 ROMlib_cfarray_create_mutable_copy(uint32 allocator, uint32 capacity, uint32 source)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {allocator, capacity, source}, result = 0;
    if (cfp_reference("CFArrayCreateMutableCopy", 0x1bc38, arguments, 3, &reference, &result))
        result = array_create_mutable_copy(&reference, allocator, capacity, source);
    return result;
}

static uint32 array_search(const ROMlib_carbon_reference* reference, uint32 array, uint32 location, uint32 length,
                           uint32 value, unsigned kind)
{
    uint32 count;
    if (!array_range(array, location, length, &count))
        return 0;
    uint32 callbacks = array_callbacks(reference, array), matches = 0, total = 0;
    for (uint32 i = 0; i < length; ++i) {
        uint32 index = location + (kind == 3 ? length - i - 1 : i);
        if (!array_matches(reference, array, callbacks, index, value, &matches))
            return 0;
        if (matches) {
            if (kind == 1)
                return 1;
            if (kind >= 2)
                return index;
            ++total;
        }
    }
    return kind >= 2 ? UINT32_MAX : total;
}

uint32 ROMlib_cfarray_count_value(uint32 array, uint32 location, uint32 length, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, value}, result = 0;
    if (cfp_reference("CFArrayGetCountOfValue", 0x1bd74, arguments, 4, &reference, &result))
        result = array_search(&reference, array, location, length, value, 0);
    return result;
}

uint32 ROMlib_cfarray_contains(uint32 array, uint32 location, uint32 length, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, value}, result = 0;
    if (cfp_reference("CFArrayContainsValue", 0x1bf54, arguments, 4, &reference, &result))
        result = array_search(&reference, array, location, length, value, 1);
    return result;
}

uint32 ROMlib_cfarray_first(uint32 array, uint32 location, uint32 length, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, value}, result = 0;
    if (cfp_reference("CFArrayGetFirstIndexOfValue", 0x1c468, arguments, 4, &reference, &result))
        result = array_search(&reference, array, location, length, value, 2);
    return result;
}

uint32 ROMlib_cfarray_last(uint32 array, uint32 location, uint32 length, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, value}, result = 0;
    if (cfp_reference("CFArrayGetLastIndexOfValue", 0x1c64c, arguments, 4, &reference, &result))
        result = array_search(&reference, array, location, length, value, 3);
    return result;
}

void ROMlib_cfarray_replace(uint32 array, uint32 location, uint32 length, uint32 values, uint32 count)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, values, count}, ignored = 0;
    if (cfp_reference("CFArrayReplaceValues", 0x1d4a0, arguments, 5, &reference, &ignored))
        array_replace(&reference, array, location, length, values, count);
}

static int array_insert_one(const ROMlib_carbon_reference* reference, uint32 array, uint32 index, uint32 value)
{
    _Alignas(16) uint32 word = CL(value);
    return array_replace(reference, array, index, 0, US_TO_SYN68K(&word), 1);
}

static void array_replace_single(const char* name, uint32 offset, uint32 array, uint32 index, uint32 value,
                                 uint32 append)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, append ? value : index, value}, ignored = 0;
    if (!cfp_reference(name, offset, arguments, append ? 2 : 3, &reference, &ignored))
        return;
    if (append)
        index = cfp_read(array + 8);
    array_insert_one(&reference, array, index, value);
}

void ROMlib_cfarray_append(uint32 array, uint32 value)
{
    array_replace_single("CFArrayAppendValue", 0x1c830, array, 0, value, 1);
}

void ROMlib_cfarray_insert(uint32 array, uint32 index, uint32 value)
{
    array_replace_single("CFArrayInsertValueAtIndex", 0x1cb74, array, index, value, 0);
}

static int array_set(const ROMlib_carbon_reference* reference, uint32 array, uint32 index, uint32 value)
{
    uint32 count;
    if (!array_range(array, index, 0, &count))
        return 0;
    if (index == count)
        return array_insert_one(reference, array, index, value);

    const uint32 callbacks = array_callbacks(reference, array);
    uint32 allocator;
    if (!cfp_call("CFGetAllocator", &array, 1, &allocator) ||
        !array_retain_value(reference, callbacks, allocator, &value))
        return 0;
    uint32 slot, old;
    if (!array_slot(array, index, &slot) || !cfp_get(slot, &old) || !cfp_write(slot, value))
        return 0;
    return array_release_value(reference, callbacks, allocator, old);
}

void ROMlib_cfarray_set(uint32 array, uint32 index, uint32 value)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, index, value}, ignored = 0;
    if (cfp_reference("CFArraySetValueAtIndex", 0x1c888, arguments, 3, &reference, &ignored))
        array_set(&reference, array, index, value);
}

void ROMlib_cfarray_exchange(uint32 array, uint32 first, uint32 second)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, first, second}, ignored = 0, count;
    if (!cfp_reference("CFArrayExchangeValuesAtIndices", 0x1cbc8, arguments, 3, &reference, &ignored) ||
        !array_range(array, first, 1, &count) || !array_range(array, second, 1, &count))
        return;
    uint32 value, first_slot, second_slot, other;
    if (!array_value(array, first, &value) || !array_slot(array, first, &first_slot) ||
        !array_value(array, second, &other) || !cfp_write(first_slot, other) ||
        !array_slot(array, second, &second_slot))
        return;
    cfp_write(second_slot, value);
}

void ROMlib_cfarray_remove(uint32 array, uint32 index)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, index}, ignored = 0;
    if (cfp_reference("CFArrayRemoveValueAtIndex", 0x1cf50, arguments, 2, &reference, &ignored))
        array_replace(&reference, array, index, 1, 0, 0);
}

void ROMlib_cfarray_remove_all(uint32 array)
{
    ROMlib_carbon_reference reference;
    uint32 ignored = 0;
    if (cfp_reference("CFArrayRemoveAllValues", 0x1cfa0, &array, 1, &reference, &ignored) &&
        array_release_range(&reference, array, 0, cfp_read(array + 8), 1))
        cfp_write(array + 8, 0);
}

void ROMlib_cfarray_append_array(uint32 array, uint32 source, uint32 location, uint32 length)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, source, location, length}, ignored = 0, count;
    if (!cfp_reference("CFArrayAppendArray", 0x1de94, arguments, 4, &reference, &ignored) ||
        !array_range(source, location, length, &count))
        return;
    for (uint32 i = 0; i < length; ++i) {
        uint32 value;
        if (!array_value(source, location + i, &value))
            return;
        _Alignas(16) uint32 word = CL(value);
        if (!array_replace(&reference, array, cfp_read(array + 8), 0, US_TO_SYN68K(&word), 1))
            return;
    }
}

static int array_copy_values(uint32 array, uint32 location, uint32 length, uint32 output)
{
    if (!length)
        return 1;
    if ((cfp_read(array + 4) & 3) == 3)
        return ROMlib_cfc_storage_transfer(cfp_read(array + 12), location, length, output, 0);
    uint32 first;
    return array_slot(array, location, &first) && cfp_move(output, first, length * 4);
}

int ROMlib_cfarray_try_call(const ROMlib_carbon_reference* reference, const uint32* args, unsigned count, uint32* result)
{
    const uint32 operation = reference->code_offset;
    switch (operation) {
    case 0x1ba48: /* CFArrayCreateMutable */
    case 0x1ba84: /* CFArrayCreateCopy */
    case 0x1bc38: /* CFArrayCreateMutableCopy */
    case 0x1c134: /* CFArrayGetValueAtIndex */
    case 0x1c220: /* CFArrayGetValues */
    case 0x1c830: /* CFArrayAppendValue */
    case 0x1c888: /* CFArraySetValueAtIndex */
    case 0x1cb74: /* CFArrayInsertValueAtIndex */
    case 0x1cf50: /* CFArrayRemoveValueAtIndex */
    case 0x1cfa0: /* CFArrayRemoveAllValues */
    case 0x1d4a0: /* CFArrayReplaceValues */
        break;
    default:
        return 0;
    }
    if (!cfp_is_reference_14(reference, operation) || !count)
        return 0;
    if (operation == 0x1ba48 && count == 3 && result) {
        *result = array_factory(reference, args[0], args[1] ? 1 : 2, args[1], args[2]);
        return 1;
    }
    const int copy = operation == 0x1ba84 && count == 2 && result;
    const int mutable_copy = operation == 0x1bc38 && count == 3 && result;
    const uint32 array = copy ? args[1] : mutable_copy ? args[2] : args[0];
    if (!array || array > UINT32_MAX - 12)
        return 0;
    const void* header = ROMlib_carbon_try_guest_memory(array, 12, 0);
    if (!header)
        return 0;
    uint32 flags, size;
    memcpy(&flags, (const Byte*)header + 4, 4);
    memcpy(&size, (const Byte*)header + 8, 4);
    flags = CL(flags);
    size = CL(size);
    const uint32 type = cfp_toc(reference, 0x8c0);
    if (!type || ((flags >> 8) & 255) != type || size > INT32_MAX / 4)
        return 0;
    if (copy || mutable_copy) {
        *result = mutable_copy ? array_create_mutable_copy(reference, args[0], args[1], array)
                               : array_create_copy(reference, args[0], array);
        return 1;
    }
    if (operation == 0x1c134 && count == 2 && result && args[1] < size)
        return array_value(array, args[1], result) ? 1 : -1;
    if (operation == 0x1c220 && count == 4 && args[1] <= size && args[2] <= size - args[1] &&
        (!args[2] || args[3])) {
        if (result)
            *result = 0; /* The PPC entry returns void. */
        return array_copy_values(array, args[1], args[2], args[3]) ? 1 : -1;
    }
    int handled;
    if (operation == 0x1c830 && count == 2)
        handled = array_insert_one(reference, array, size, args[1]);
    else if (operation == 0x1c888 && count == 3)
        handled = array_set(reference, array, args[1], args[2]);
    else if (operation == 0x1cb74 && count == 3)
        handled = array_insert_one(reference, array, args[1], args[2]);
    else if (operation == 0x1cf50 && count == 2)
        handled = array_replace(reference, array, args[1], 1, 0, 0);
    else if (operation == 0x1cfa0 && count == 1)
        handled = array_release_range(reference, array, 0, size, 1) && cfp_write(array + 8, 0);
    else if (operation == 0x1d4a0 && count == 5)
        handled = array_replace(reference, array, args[1], args[2], args[3], args[4]);
    else
        return 0;
    if (result)
        *result = 0;
    return handled ? 1 : -1;
}

static int array_compare_at(uint32 values, uint32 first, uint32 second, uint32 comparator, uint32 context,
                            int32* order)
{
    uint32 arguments[3], result;
    arguments[2] = context;
    if (!cfp_get(values + first * 4, &arguments[0]) || !cfp_get(values + second * 4, &arguments[1]) ||
        !cfp_callback(comparator, arguments, NELEM(arguments), &result))
        return 0;
    *order = (int32)result;
    return 1;
}

static int array_swap_at(uint32 values, uint32 first, uint32 second)
{
    uint32 left, right;
    return cfp_get(values + first * 4, &left) && cfp_get(values + second * 4, &right) &&
           cfp_write(values + first * 4, right) && cfp_write(values + second * 4, left);
}

static int array_sift_down(uint32 values, uint32 root, uint32 length, uint32 comparator, uint32 context)
{
    while (root < length / 2) {
        uint32 child = root * 2 + 1;
        int32 order;
        if (child + 1 < length) {
            if (!array_compare_at(values, child, child + 1, comparator, context, &order))
                return 0;
            if (order < 0)
                ++child;
        }
        if (!array_compare_at(values, root, child, comparator, context, &order))
            return 0;
        if (order >= 0)
            break;
        if (!array_swap_at(values, root, child))
            return 0;
        root = child;
    }
    return 1;
}

static int array_sort_range(uint32 values, uint32 length, uint32 comparator, uint32 context)
{
    for (uint32 parent = length / 2; parent; --parent)
        if (!array_sift_down(values, parent - 1, length, comparator, context))
            return 0;
    while (length > 1) {
        --length;
        if (!array_swap_at(values, 0, length) || !array_sift_down(values, 0, length, comparator, context))
            return 0;
    }
    return 1;
}

void ROMlib_cfarray_sort(uint32 array, uint32 location, uint32 length, uint32 comparator, uint32 context)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {array, location, length, comparator, context}, ignored = 0, count;
    if (!cfp_reference("CFArraySortValues", 0x1da74, arguments, 5, &reference, &ignored) ||
        !array_range(array, location, length, &count) || !length)
        return;
    uint32 mode = cfp_read(array + 4) & 3;
    if (!mode)
        return;
    if (length > INT32_MAX / 4) {
        cfp_failure("Native Carbon CFArray sort length overflow");
        return;
    }
    _Alignas(1024) uint32 local[256];
    uint32 values, allocator = 0, storage = 0;
    int allocated = mode == 3 && length > NELEM(local);
    if (mode == 3) {
        storage = cfp_read(array + 12);
        if (!cfp_call("CFGetAllocator", &array, 1, &allocator))
            return;
        values = US_TO_SYN68K(local);
        if (allocated) {
            uint32 allocate[] = {allocator, length * 4, 0};
            if (!cfp_call("CFAllocatorAllocate", allocate, 3, &values) || !values) {
                cfp_failure("Native Carbon CFArray sort allocation failed");
                return;
            }
        }
    }
    else if (!array_slot(array, location, &values))
        return;
    if (mode != 3 || ROMlib_cfc_storage_transfer(storage, location, length, values, 0))
        if (array_sort_range(values, length, comparator, context) && mode == 3)
            ROMlib_cfc_storage_transfer(storage, location, length, values, 1);
    if (allocated) {
        uint32 release[] = {allocator, values};
        cfp_call("CFAllocatorDeallocate", release, 2, NULL);
    }
}
