/*+===================================================================
  File:      cfc_storage.c

  Summary:   Native CFStorage tree reads, range copying, leaf allocation, insertion and deletion.

  Classes:   None.

  Functions: ROMlib_cfc_CFStorageApplyFunction, ROMlib_cfc_CFStorageCreate, ROMlib_cfc_CFStorageDeleteValues,
             ROMlib_cfc_CFStorageGetCount, ROMlib_cfc_CFStorageGetTypeID, ROMlib_cfc_CFStorageGetValueAtIndex,
             ROMlib_cfc_CFStorageGetValues, ROMlib_cfc_CFStorageInsertValues, ROMlib_cfc_CFStorageReplaceValues,
             ROMlib_cfc_storage_create, ROMlib_cfc_storage_delete, ROMlib_cfc_storage_index, ROMlib_cfc_storage_insert,
             ROMlib_cfc_storage_transfer, ROMlib_cfc_storage_try_finalize

  Origin:    C reconstruction of the local CoreFoundationLib 1.4 disassembly at offsets 0x49ab8..0x4b298; private ABI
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

static int storage_resize_leaf(uint32 object, uint32 node, uint32 span, int shrink, uint32* values)
{
    uint32 capacity;
    if (!cfp_get(node + 8, &capacity) || !cfp_get(node + 12, values))
        return 0;
    const uint32 alignment = span <= 2048 ? 64 : 4096;
    if (span > INT32_MAX - (alignment - 1))
        return cfp_failure("Native Carbon CFStorage leaf allocation exceeds its extent");
    const uint32 needed = (span + alignment - 1) & ~(alignment - 1);
    if (shrink ? needed == capacity : (*values && needed <= capacity))
        return 1;

    uint32 allocator;
    if (!cfp_call("CFGetAllocator", &object, 1, &allocator))
        return 0;
    const uint32 arguments[] = {allocator, *values, needed, 0};
    if (!cfp_call("CFAllocatorReallocate", arguments, NELEM(arguments), values) ||
        !cfp_write(node + 12, *values) || !cfp_write(node + 8, *values ? needed : 0))
        return 0;
    return !needed || *values || cfp_failure("Native Carbon CFStorage could not resize its leaf");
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
            uint32 values;
            if (!storage_resize_leaf(object, node, span, 0, &values))
                return 0;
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

static int storage_insert_leaf(uint32 object, uint32 node, uint32 position, uint32 length, uint32 span)
{
    uint32 values;
    if (!cfp_get(node + 12, &values))
        return 0;
    /* A leaf acquires a buffer only when an operation accesses its values.
       An insertion into an unmaterialized leaf just extends its logical size. */
    if (values && (!storage_resize_leaf(object, node, span + length, 0, &values) ||
                   !cfp_move(values + position + length, values + position, span - position)))
        return 0;
    return cfp_write(node, span + length);
}

enum { storage_node_size = 20, storage_max_depth = 32, storage_leaf_bytes = 65536 };

struct storage_insert_frame {
    uint32 node;
    uint32 span;
    uint32 children[4];
    unsigned count;
    unsigned child;
    uint32 sibling;
};

static int storage_init_leaf(uint32 node, uint32 span)
{
    return cfp_clear(node, storage_node_size) && cfc_byte(node + 4, 1) && cfp_write(node, span);
}

static int storage_store_branch(uint32 node, uint32 span, const uint32* children, unsigned count)
{
    return cfp_write(node, span) && cfc_byte(node + 4, 0) && cfp_write(node + 8, count ? children[0] : 0) &&
           cfp_write(node + 12, count >= 2 ? children[1] : 0) && cfp_write(node + 16, count == 3 ? children[2] : 0);
}

static int storage_split_leaf(uint32 object, uint32 leaf, uint32 sibling, uint32 position, uint32 length,
                              uint32 span, uint32 limit)
{
    if (position == span)
        return storage_init_leaf(sibling, length);
    if (!position)
        return cfp_move(sibling, leaf, storage_node_size) && storage_init_leaf(leaf, length);

    const uint32 inserted_end = position + length;
    const uint32 left_span = MIN(inserted_end, limit);
    const uint32 right_span = span + length - left_span;
    uint32 values;
    if (!storage_init_leaf(sibling, right_span) || !cfp_get(leaf + 12, &values))
        return 0;
    if (values) {
        uint32 right;
        if (!storage_resize_leaf(object, sibling, right_span, 0, &right) ||
            !cfp_move(right + inserted_end - left_span, values + position, span - position) ||
            !storage_resize_leaf(object, leaf, left_span, 0, &values))
            return 0;
    }
    return cfp_write(leaf, left_span);
}

static int storage_insert_path(uint32 node, uint32* position, struct storage_insert_frame* path, unsigned* depth)
{
    for (unsigned i = 0; i < storage_max_depth; ++i) {
        struct storage_insert_frame* entry = &path[i];
        entry->node = node;
        const Byte* leaf = ROMlib_carbon_guest_memory(node + 4, 1, 0);
        if (!leaf || !cfp_get(node, &entry->span))
            return 0;
        if (*position > entry->span)
            return cfp_failure("Native Carbon CFStorage insertion range is invalid");
        if (*leaf) {
            *depth = i;
            return 1;
        }

        uint32 remaining = *position, selected = 0;
        for (unsigned child = 0; child < 3; ++child) {
            uint32 span;
            if (!cfp_get(node + 8 + child * 4, &entry->children[child]))
                return 0;
            if (!entry->children[child])
                break;
            if (entry->children[child] > UINT32_MAX - storage_node_size ||
                !cfp_get(entry->children[child], &span))
                return 0;
            if (!selected && remaining <= span) {
                entry->child = child;
                *position = remaining;
                selected = entry->children[child];
            }
            else if (!selected)
                remaining -= span;
            ++entry->count;
        }
        if (!selected)
            return cfp_failure("Native Carbon CFStorage insertion could not select a branch");
        node = selected;
    }
    return cfp_failure("Native Carbon CFStorage tree exceeds its depth limit");
}

static uint32 storage_new_node(uint32 allocator)
{
    const uint32 args[] = {allocator, storage_node_size, 0};
    uint32 node;
    if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &node) || !node) {
        cfp_failure("Native Carbon CFStorage node allocation failed");
        return 0;
    }
    return node;
}

static int storage_dispose_node(uint32 allocator, uint32 node)
{
    const uint32 args[] = {allocator, node};
    return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
}

static int storage_insert_chunk(uint32 object, uint32 position, uint32 length, uint32 limit)
{
    struct storage_insert_frame path[storage_max_depth] = {0};
    const uint32 root = object + 24;
    unsigned depth;
    if (!storage_insert_path(root, &position, path, &depth))
        return 0;
    if (path[0].span > INT32_MAX - length)
        return cfp_failure("Native Carbon CFStorage insertion size is invalid");

    struct storage_insert_frame* leaf = &path[depth];
    uint32 allocator = 0, root_left = 0;
    if (leaf->span + length > limit) {
        if (!cfp_call("CFGetAllocator", &object, 1, &allocator))
            return 0;
        /* Reserve nodes before shifting any values. A split propagates only
           through ancestors that already have three children. */
        for (unsigned i = depth;; --i) {
            path[i].sibling = storage_new_node(allocator);
            if (!path[i].sibling)
                goto failed;
            if (!i || path[i - 1].count < 3)
                break;
        }
        if (path[0].sibling && !(root_left = storage_new_node(allocator)))
            goto failed;
    }

    if (!leaf->sibling) {
        if (!storage_insert_leaf(object, leaf->node, position, length, leaf->span))
            goto failed;
    }
    else if (!storage_split_leaf(object, leaf->node, leaf->sibling, position, length, leaf->span, limit)) {
        uint32 values;
        if (position && position < leaf->span && cfp_get(leaf->sibling + 12, &values) && values)
            storage_dispose_node(allocator, values);
        goto failed;
    }
    for (unsigned i = depth; i; --i) {
        struct storage_insert_frame* parent = &path[i - 1];
        const uint32 sibling = path[i].sibling;
        if (sibling) {
            const unsigned next = parent->child + 1;
            memmove(parent->children + next + 1, parent->children + next,
                    (parent->count - next) * sizeof(parent->children[0]));
            parent->children[next] = sibling;
            ++parent->count;
        }
        const uint32 total = parent->span + length;
        if (parent->count <= 3) {
            if (!storage_store_branch(parent->node, total, parent->children, parent->count))
                return 0;
        }
        else {
            uint32 first, second;
            if (!cfp_get(parent->children[0], &first) || !cfp_get(parent->children[1], &second) ||
                !storage_store_branch(parent->node, first + second, parent->children, 2) ||
                !storage_store_branch(parent->sibling, total - first - second, parent->children + 2, 2))
                return 0;
        }
    }
    if (root_left) {
        const uint32 children[] = {root_left, path[0].sibling};
        return cfp_move(root_left, root, storage_node_size) &&
               storage_store_branch(root, path[0].span + length, children, NELEM(children));
    }
    return 1;

failed:
    if (root_left)
        storage_dispose_node(allocator, root_left);
    for (unsigned i = 0; i <= depth; ++i)
        if (path[i].sibling)
            storage_dispose_node(allocator, path[i].sibling);
    return 0;
}

int ROMlib_cfc_storage_insert(uint32 object, uint32 location, uint32 length)
{
    uint32 size, position, remaining, span;
    if (!storage_size(object, &size) || !cfc_product(location, size, &position) ||
        !cfc_product(length, size, &remaining) || !cfp_get(object + 24, &span))
        return 0;
    if (position > span || span > INT32_MAX - remaining)
        return cfp_failure("Native Carbon CFStorage insertion range is invalid");
    /* Keep every element within one leaf even when the element size does not
       divide 64 KiB. The cache and range accessors use whole-element offsets. */
    const uint32 limit = (storage_leaf_bytes / size) * size;
    if (remaining && !limit)
        return cfp_failure("Native Carbon CFStorage insertion value exceeds node extent");
    if (!storage_invalidate(object))
        return 0;
    while (remaining) {
        const uint32 chunk = MIN(remaining, limit);
        if (!storage_insert_chunk(object, position, chunk, limit))
            return 0;
        remaining -= chunk;
        position += chunk;
    }
    return 1;
}

void ROMlib_cfc_CFStorageInsertValues(uint32 object, uint32 location, uint32 length)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length}, ignored = 0;
    if (cfp_reference("CFStorageInsertValues", 0x4ae28, arguments, 3, &reference, &ignored))
        ROMlib_cfc_storage_insert(object, location, length);
}

static int storage_read_children(uint32 node, uint32 children[3], unsigned* count)
{
    *count = 0;
    for (unsigned i = 0; i < 3; ++i) {
        if (!cfp_get(node + 8 + i * 4, &children[i]))
            return 0;
        if (children[i]) {
            if (*count != i || children[i] > UINT32_MAX - storage_node_size)
                return cfp_failure("Native Carbon CFStorage branch has an invalid child");
            ++*count;
        }
    }
    return 1;
}

static int storage_delete_leaf(uint32 object, uint32 node, uint32 position, uint32 length, uint32 span)
{
    uint32 values;
    if (!cfp_get(node + 12, &values))
        return 0;
    if (values && !cfp_move(values + position, values + position + length, span - length - position))
        return 0;
    if (!cfp_write(node, span - length))
        return 0;
    return !values || storage_resize_leaf(object, node, span - length, 1, &values);
}

static int storage_merge_leaves(uint32 node, uint32 span, uint32 allocator, const uint32* children, unsigned count)
{
    uint32 buffers[3], lengths[3], capacity;
    if (!cfp_get(children[0] + 8, &capacity))
        return 0;
    int materialized = 0;
    for (unsigned i = 0; i < count; ++i) {
        if (!cfp_get(children[i], &lengths[i]) || !cfp_get(children[i] + 12, &buffers[i]))
            return 0;
        materialized |= buffers[i] != 0;
    }
    uint32 destination = buffers[0];
    if (materialized) {
        const uint32 alignment = span <= 2048 ? 64 : 4096;
        const uint32 needed = (span + alignment - 1) & ~(alignment - 1);
        if (!destination || capacity < needed) {
            const uint32 args[] = {allocator, needed, 0};
            if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &destination))
                return 0;
            /* Merging is optional. The shortened leaves still form a valid
               branch when the concatenated buffer cannot be allocated. */
            if (!destination)
                return 1;
            capacity = needed;
        }
        uint32 offset = 0;
        for (unsigned i = 0; i < count; ++i) {
            if (buffers[i] && buffers[i] != destination &&
                !cfp_move(destination + offset, buffers[i], lengths[i])) {
                if (destination != buffers[0])
                    storage_dispose_node(allocator, destination);
                return 0;
            }
            offset += lengths[i];
        }
    }
    if (!cfp_write(children[0] + 12, destination) || !cfp_write(children[0] + 8, destination ? capacity : 0) ||
        !cfp_write(children[0], span) || !storage_store_branch(node, span, children, 1))
        return 0;
    int released = 1;
    for (unsigned i = 0; i < count; ++i) {
        if (buffers[i] && buffers[i] != destination && !storage_dispose_node(allocator, buffers[i]))
            released = 0;
        if (i && !storage_dispose_node(allocator, children[i]))
            released = 0;
    }
    return released;
}

static int storage_repack_branches(uint32 node, uint32 span, uint32 allocator, const uint32* children, unsigned count)
{
    /* CoreFoundation 1.4 packs runs of one through nine grandchildren into
       groups of three, except when two pairs avoid a single-child branch. */
    static const Byte first[] = {0, 1, 2, 3, 2, 3, 3, 3, 3, 3};
    static const Byte second[] = {0, 0, 0, 0, 2, 2, 3, 2, 3, 3};
    uint32 grandchildren[9], lengths[9];
    unsigned used = 0;
    for (unsigned i = 0; i < count; ++i) {
        uint32 branch[3];
        unsigned n;
        if (!storage_read_children(children[i], branch, &n))
            return 0;
        for (unsigned j = 0; j < n; ++j) {
            if (!cfp_get(branch[j], &lengths[used]))
                return 0;
            grandchildren[used++] = branch[j];
        }
    }

    const unsigned group[] = {first[used], second[used], used - first[used] - second[used]};
    unsigned base = 0, retained = 0;
    for (; retained < count && group[retained]; ++retained) {
        uint32 child_span = 0;
        for (unsigned i = 0; i < group[retained]; ++i)
            child_span += lengths[base + i];
        if (!storage_store_branch(children[retained], child_span, grandchildren + base, group[retained]))
            return 0;
        base += group[retained];
    }
    if (!storage_store_branch(node, span, children, retained))
        return 0;
    int released = 1;
    for (unsigned i = retained; i < count; ++i)
        if (!storage_dispose_node(allocator, children[i]))
            released = 0;
    return released;
}

static int storage_delete_node(uint32 object, uint32 node, uint32 position, uint32 length, uint32 limit,
                               uint32 allocator, unsigned depth)
{
    if (depth == storage_max_depth)
        return cfp_failure("Native Carbon CFStorage tree exceeds its depth limit");
    uint32 span;
    const Byte* leaf = ROMlib_carbon_guest_memory(node + 4, 1, 0);
    if (!leaf || !cfp_get(node, &span))
        return 0;
    if (position > span || length > span - position)
        return cfp_failure("Native Carbon CFStorage deletion range is invalid");
    if (*leaf)
        return storage_delete_leaf(object, node, position, length, span);

    uint32 children[3], detached[3];
    unsigned count, retained = 0, discarded = 0;
    if (!storage_read_children(node, children, &count))
        return 0;
    uint32 remaining = length;
    for (unsigned i = 0; i < count; ++i) {
        uint32 child = children[i], child_span;
        if (!cfp_get(child, &child_span))
            return 0;
        if (remaining && position < child_span) {
            const uint32 removed = MIN(remaining, child_span - position);
            if (!storage_delete_node(object, child, position, removed, limit, allocator, depth + 1))
                return 0;
            remaining -= removed;
            child_span -= removed;
            position = 0;
        }
        else if (remaining)
            position -= child_span;
        if (child_span)
            children[retained++] = child;
        else
            detached[discarded++] = child;
    }
    if (remaining || !storage_store_branch(node, span - length, children, retained))
        return 0;
    int released = 1;
    for (unsigned i = 0; i < discarded; ++i)
        if (!storage_dispose_node(allocator, detached[i]))
            released = 0;
    if (!released || !retained)
        return released;
    const Byte* child_leaf = ROMlib_carbon_guest_memory(children[0] + 4, 1, 0);
    if (!child_leaf)
        return 0;
    if (*child_leaf)
        return retained == 1 || span - length > limit ||
               storage_merge_leaves(node, span - length, allocator, children, retained);
    return storage_repack_branches(node, span - length, allocator, children, retained);
}

int ROMlib_cfc_storage_delete(uint32 object, uint32 location, uint32 length)
{
    uint32 size, position, bytes, span;
    if (!storage_size(object, &size) || !cfc_product(location, size, &position) ||
        !cfc_product(length, size, &bytes) || !cfp_get(object + 24, &span))
        return 0;
    if (position > span || bytes > span - position)
        return cfp_failure("Native Carbon CFStorage deletion range is invalid");
    if (!bytes)
        return 1;
    uint32 allocator;
    if (!cfp_call("CFGetAllocator", &object, 1, &allocator) || !storage_invalidate(object))
        return 0;
    const uint32 root = object + 24;
    const uint32 limit = (storage_leaf_bytes / size) * size;
    if (!storage_delete_node(object, root, position, bytes, limit, allocator, 0))
        return 0;
    for (unsigned depth = 0; depth < storage_max_depth; ++depth) {
        const Byte* leaf = ROMlib_carbon_guest_memory(root + 4, 1, 0);
        if (!leaf)
            return 0;
        if (*leaf)
            return 1;
        uint32 children[3];
        unsigned count;
        if (!storage_read_children(root, children, &count))
            return 0;
        if (count > 1)
            return 1;
        if (!count)
            return storage_init_leaf(root, 0);
        if (children[0] == root || !cfp_move(root, children[0], storage_node_size) ||
            !storage_dispose_node(allocator, children[0]))
            return 0;
    }
    return cfp_failure("Native Carbon CFStorage tree exceeds its depth limit");
}

void ROMlib_cfc_CFStorageDeleteValues(uint32 object, uint32 location, uint32 length)
{
    ROMlib_carbon_reference reference;
    uint32 arguments[] = {object, location, length}, ignored = 0;
    if (cfp_reference("CFStorageDeleteValues", 0x4af34, arguments, 3, &reference, &ignored))
        ROMlib_cfc_storage_delete(object, location, length);
}

static int storage_release_descendants(uint32 allocator, uint32 node, unsigned depth)
{
    if (depth == storage_max_depth)
        return cfp_failure("Native Carbon CFStorage tree exceeds its depth limit");
    const Byte* leaf = ROMlib_carbon_guest_memory(node + 4, 1, 0);
    if (!leaf)
        return 0;
    if (*leaf) {
        uint32 values;
        return cfp_get(node + 12, &values) && (!values || storage_dispose_node(allocator, values));
    }

    uint32 children[3];
    unsigned count;
    if (!storage_read_children(node, children, &count))
        return 0;
    for (unsigned i = 0; i < count; ++i) {
        if (!storage_release_descendants(allocator, children[i], depth + 1) ||
            !cfp_write(node + 8 + i * 4, 0) || !storage_dispose_node(allocator, children[i]))
            return 0;
    }
    return 1;
}

int ROMlib_cfc_storage_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (finalize != toc + 0x1ecc)
        return 0;
    const uint32 entry = cfp_read(US_TO_SYN68K(reference->function));
    if (cfp_read(finalize) != entry - reference->code_offset + 0x4ac48 || cfp_read(finalize + 4) != toc)
        return 0;
    uint32 allocator;
    if (!cfp_call("CFGetAllocator", &object, 1, &allocator) || !storage_invalidate(object))
        return -1;
    return storage_release_descendants(allocator, object + 24, 0) ? 1 : -1;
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
