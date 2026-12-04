/*+===================================================================
  File:      cfc_storage.c

  Summary:   Native CFStorage tree reads, range copying and leaf allocation. Uses saved node balancing workers.

  Classes:   None.

  Functions: ROMlib_cfc_CFStorageApplyFunction, ROMlib_cfc_CFStorageCreate, ROMlib_cfc_CFStorageDeleteValues,
             ROMlib_cfc_CFStorageGetCount, ROMlib_cfc_CFStorageGetTypeID, ROMlib_cfc_CFStorageGetValueAtIndex,
             ROMlib_cfc_CFStorageGetValues, ROMlib_cfc_CFStorageInsertValues, ROMlib_cfc_CFStorageReplaceValues,
             ROMlib_cfc_storage_create, ROMlib_cfc_storage_delete, ROMlib_cfc_storage_index, ROMlib_cfc_storage_insert,
             ROMlib_cfc_storage_transfer

  Origin:    C reconstruction of the local CoreFoundationLib 1.4 disassembly at offsets 0x4acb0..0x4b298; private ABI
             taken from register use.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

#include "cfc_cohort.h"

static int storage_size(uint32 object, uint32* size)
{
    if (!object || object > UINT32_MAX - 44 || !cfp_get(object + 8, size))
        return 0;
    if (!*size || *size > INT32_MAX)
        return cfp_failure("Native Carbon CFStorage requires a positive value size");
    return 1;
}

static int storage_invalidate(uint32 object)
{
    return cfp_write(object + 20, 0) && cfp_write(object + 12, 0) && cfp_write(object + 16, 0);
}

/* Each branch has up to three child pointers. Lengths are in bytes, and
   the cached range is local to the chosen leaf until descent finishes. */
static int storage_find_leaf(uint32 object, uint32 offset, uint32* start, uint32* length,
                             uint32* result)
{
    uint32 node = object + 24;
    *start = 0;
    for (unsigned depth = 0; depth < 32; ++depth) {
        uint32 span;
        const Byte* leaf = ROMlib_carbon_guest_memory(node + 4, 1, 0);
        if (!leaf || !cfp_get(node, &span))
            return 0;
        if (offset >= span)
            return cfp_failure("Native Carbon CFStorage index is outside its node");
        if (*leaf) {
            uint32 capacity, values;
            if (!cfp_get(node + 8, &capacity) || !cfp_get(node + 12, &values))
                return 0;
            const uint32 alignment = span <= 2048 ? 64 : 4096;
            if (span > INT32_MAX - (alignment - 1))
                return cfp_failure("Native Carbon CFStorage leaf allocation exceeds its extent");
            const uint32 needed = (span + alignment - 1) & ~(alignment - 1);
            if (capacity < needed || !values) {
                uint32 allocator;
                if (!cfp_call("CFGetAllocator", &object, 1, &allocator))
                    return 0;
                const uint32 arguments[] = {allocator, values, needed, 0};
                if (!cfp_call("CFAllocatorReallocate", arguments, NELEM(arguments), &values) ||
                    !cfp_write(node + 12, values) || !cfp_write(node + 8, values ? needed : 0))
                    return 0;
            }
            if (!values || values > UINT32_MAX - offset)
                return cfp_failure("Native Carbon CFStorage leaf could not supply its values");
            *length = span;
            *result = values + offset;
            return 1;
        }

        uint32 child = 0;
        for (unsigned i = 0; i < 3; ++i) {
            uint32 candidate, size;
            if (!cfp_get(node + 8 + i * 4, &candidate))
                return 0;
            if (!candidate)
                break;
            if (!cfp_get(candidate, &size))
                return 0;
            if (offset < size) {
                child = candidate;
                break;
            }
            offset -= size;
            *start += size;
        }
        if (!child || child > UINT32_MAX - 20)
            return cfp_failure("Native Carbon CFStorage branch has no matching child");
        node = child;
    }
    return cfp_failure("Native Carbon CFStorage tree exceeds its depth limit");
}

uint32 ROMlib_cfc_storage_index(uint32 object, uint32 index, uint32 output,
                                uint32* native_range)
{
    uint32 start, count, size, bytes, result;
    if (!storage_size(object, &size) || !cfp_get(object + 12, &start) || !cfp_get(object + 16, &count))
        return 0;
    if ((int32)index >= (int32)start && (int64)(int32)index < (int64)(int32)start + (int32)count) {
        if (!cfc_product(index - start, size, &bytes) || !cfp_get(object + 20, &result))
            return 0;
        result += bytes;
    }
    else {
        if (!cfc_product(index, size, &bytes))
            return 0;
        if (!storage_find_leaf(object, bytes, &start, &count, &result))
            return 0;
        start /= size;
        count /= size;
        uint32 displacement;
        if (index < start || !cfc_product(index - start, size, &displacement) || !cfp_write(object + 12, start) ||
            !cfp_write(object + 16, count) || !cfp_write(object + 20, result - displacement))
            return 0;
    }
    if (output && (!cfp_write(output, start) || !cfp_write(output + 4, count)))
        return 0;
    if (native_range) {
        native_range[0] = start;
        native_range[1] = count;
    }
    return result;
}

uint32 ROMlib_cfc_storage_create(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 size)
{
    uint32 result = cfc_allocate_instance(reference, allocator, cfp_toc(reference, 0x9ec), 36);
    if (!result)
        return 0;
    if (!cfp_write(result + 8, size) || !storage_invalidate(result) || !cfp_clear(result + 24, 20) ||
        !cfc_byte(result + 28, 1))
        return 0;
    return result;
}

uint32 ROMlib_cfc_CFStorageCreate(uint32 allocator, uint32 size)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {allocator, size}, result = 0;
    if (cfp_reference("CFStorageCreate", 0x4acb0, arguments, 2, &reference, &result))
        return ROMlib_cfc_storage_create(&reference, allocator, size);
    return result;
}

uint32 ROMlib_cfc_CFStorageGetTypeID(void)
{
    ROMlib_carbon_reference reference;
    uint32 result = 0;
    if (cfp_reference("CFStorageGetTypeID", 0x4ad34, NULL, 0, &reference, &result))
        result = cfp_toc(&reference, 0x9ec);
    return result;
}

uint32 ROMlib_cfc_CFStorageGetCount(uint32 object)
{
    ROMlib_carbon_reference reference;
    uint32 result = 0, size;
    if (cfp_reference("CFStorageGetCount", 0x4ad3c, &object, 1, &reference, &result)) {
        if (!storage_size(object, &size))
            return 0;
        result = (int32)cfp_read(object + 24) / (int32)size;
    }
    return result;
}

uint32 ROMlib_cfc_CFStorageGetValueAtIndex(uint32 object, uint32 index, uint32 range)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, index, range}, result = 0;
    if (cfp_reference("CFStorageGetValueAtIndex", 0x4ad4c, arguments, 3, &reference, &result))
        result = ROMlib_cfc_storage_index(object, index, range, NULL);
    return result;
}

int ROMlib_cfc_storage_insert(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                              uint32 length)
{
    uint32 size, position, remaining;
    if (!storage_size(object, &size) || !cfc_product(location, size, &position) ||
        !cfc_product(length, size, &remaining))
        return 0;
    while (remaining) {
        uint32 chunk = remaining;
        if (chunk > 65536)
            chunk = (65536 / size) * size;
        if (!chunk)
            return cfp_failure("Native Carbon CFStorage insertion value exceeds node extent");
        uint32 insert[] = {object, object + 24, position, chunk}, node = 0;
        if (!cfp_private(reference, 0x4a484, insert, 4, &node))
            return 0;
        if (node) {
            uint32 allocator, root;
            if (!cfp_call("CFGetAllocator", &object, 1, &allocator))
                return 0;
            const uint32 allocate[] = {allocator, 20, 0};
            if (!cfp_call("CFAllocatorAllocate", allocate, NELEM(allocate), &root) || !root)
                return cfp_failure("Native Carbon CFStorage root allocation failed");
            uint32 first_span, second_span;
            if (!cfp_move(root, object + 24, 20) || !cfp_get(root, &first_span) || !cfp_get(node, &second_span) ||
                !cfc_byte(object + 28, 0) || !cfp_write(object + 32, root) || !cfp_write(object + 36, node) ||
                !cfp_write(object + 40, 0) || !cfp_write(object + 24, first_span + second_span))
                return 0;
        }
        remaining -= chunk;
        position += chunk;
    }
    return storage_invalidate(object);
}

void ROMlib_cfc_CFStorageInsertValues(uint32 object, uint32 location, uint32 length)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length}, ignored = 0;
    if (cfp_reference("CFStorageInsertValues", 0x4ae28, arguments, 3, &reference, &ignored))
        ROMlib_cfc_storage_insert(&reference, object, location, length);
}

static int storage_child_count(uint32 node, uint32* children, int* is_leaf)
{
    const Byte* leaf = ROMlib_carbon_guest_memory(node + 4, 1, 0);
    if (!leaf)
        return 0;
    *is_leaf = *leaf != 0;
    *children = 0;
    if (*is_leaf)
        return 1;
    for (unsigned index = 3; index; --index) {
        uint32 child;
        if (!cfp_get(node + index * 4 + 4, &child))
            return 0;
        if (child) {
            *children = index;
            break;
        }
    }
    return 1;
}

int ROMlib_cfc_storage_delete(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                              uint32 length)
{
    uint32 size, position, bytes;
    if (!storage_size(object, &size) || !cfc_product(location, size, &position) ||
        !cfc_product(length, size, &bytes))
        return 0;
    const uint32 root = object + 24;
    const uint32 remove[] = {object, root, position, bytes, 1};
    if (!cfp_private(reference, 0x49e20, remove, NELEM(remove), NULL))
        return 0;
    uint32 children;
    int leaf;
    if (!storage_child_count(root, &children, &leaf))
        return 0;
    while (children == 1) {
        uint32 node, owner;
        if (!cfp_get(root + 8, &node) || !node || node == root || !cfp_move(root, node, 20) ||
            !cfp_call("CFGetAllocator", &object, 1, &owner))
            return 0;
        const uint32 cleanup[] = {owner, node};
        if (!cfp_call("CFAllocatorDeallocate", cleanup, NELEM(cleanup), NULL) ||
            !storage_child_count(root, &children, &leaf))
            return 0;
    }
    if (!children && !leaf && (!cfc_byte(root + 4, 1) || !cfp_write(root + 8, 0) || !cfp_write(root + 12, 0)))
        return 0;
    return storage_invalidate(object);
}

void ROMlib_cfc_CFStorageDeleteValues(uint32 object, uint32 location, uint32 length)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length}, ignored = 0;
    if (cfp_reference("CFStorageDeleteValues", 0x4af34, arguments, 3, &reference, &ignored))
        ROMlib_cfc_storage_delete(&reference, object, location, length);
}

int ROMlib_cfc_storage_transfer(uint32 object, uint32 location, uint32 length,
                             uint32 buffer, int replace)
{
    uint32 size;
    if (!storage_size(object, &size))
        return 0;
    while ((int32)length > 0) {
        _Alignas(16) uint32 range[2] = {0, 0};
        uint32 pointer = ROMlib_cfc_storage_index(object, location, 0, range);
        uint32 start = range[0], count = range[1];
        if (!pointer || location < start || location - start >= count) {
            cfp_failure("Native Carbon CFStorage transfer made no progress");
            return 0;
        }
        uint32 chunk = MIN(length, count - (location - start)), bytes;
        if (!cfc_product(chunk, size, &bytes) ||
            !cfp_move(replace ? pointer : buffer, replace ? buffer : pointer, bytes))
            return 0;
        buffer += bytes;
        location += chunk;
        length -= chunk;
    }
    return 1;
}

void ROMlib_cfc_CFStorageGetValues(uint32 object, uint32 location, uint32 length, uint32 output)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length, output}, ignored = 0;
    if (cfp_reference("CFStorageGetValues", 0x4b048, arguments, 4, &reference, &ignored))
        ROMlib_cfc_storage_transfer(object, location, length, output, 0);
}

void ROMlib_cfc_CFStorageReplaceValues(uint32 object, uint32 location, uint32 length, uint32 input)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length, input}, ignored = 0;
    if (cfp_reference("CFStorageReplaceValues", 0x4b1d8, arguments, 4, &reference, &ignored))
        ROMlib_cfc_storage_transfer(object, location, length, input, 1);
}

void ROMlib_cfc_CFStorageApplyFunction(uint32 object, uint32 location, uint32 length, uint32 procedure, uint32 context)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length, procedure, context}, ignored = 0, size;
    if (!cfp_reference("CFStorageApplyFunction", 0x4b110, arguments, 5, &reference, &ignored) ||
        !storage_size(object, &size))
        return;
    while ((int32)length > 0) {
        _Alignas(16) uint32 range[2] = {0, 0};
        uint32 pointer = ROMlib_cfc_storage_index(object, location, 0, range);
        uint32 start = range[0], count = range[1];
        if (!pointer || location < start || location - start >= count) {
            cfp_failure("Native Carbon CFStorage iteration made no progress");
            return;
        }
        uint32 chunk = MIN(length, count - (location - start));
        for (uint32 i = 0; i < chunk; ++i) {
            uint32 callback[] = {pointer, context};
            if (!cfp_callback(procedure, callback, 2, NULL))
                return;
            pointer += size;
        }
        location += chunk;
        length -= chunk;
    }
}
