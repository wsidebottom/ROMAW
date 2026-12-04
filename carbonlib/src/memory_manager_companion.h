/*+===================================================================
  File:      memory_manager_companion.h

  Summary:   Native System 9 Memory Manager CFM heap operations.

  Classes:   None.

  Functions: Private Memory Manager PowerPC frame handlers.

  Origin:    System 9 Memory Manager PEF entry and virtual method layouts.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MEMORY_MANAGER_COMPANION_H
#define ROMAW_CARBON_MEMORY_MANAGER_COMPANION_H

enum {
    mm_default_heap_slot = 0x53c,
    mm_heap_kind = 8,
    mm_heap_reserved_size = 0x1a,
    mm_heap_block_size = 0x34,
    mm_heap_set_object = 0x48,
    mm_heap_is_object = 0x4c,
    mm_heap_owning_heap = 0x50,
};

static int mm_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call, ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("Memory Manager", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x356c && ref->toc && ref->toc_offset == 0 &&
        ref->toc_size == 0x54c)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int mm_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

static bool mm_heap(const ROMlib_carbon_reference* ref, uint32 supplied, uint32* heap)
{
    if (supplied) {
        *heap = supplied;
        return true;
    }
    return cfp_get(US_TO_SYN68K(ref->toc) + mm_default_heap_slot, heap);
}

static bool mm_method(uint32 heap, uint32 method, const uint32* args, unsigned count, uint32* result)
{
    uint32 table, vector;
    return heap && cfp_get(heap, &table) && table && table <= UINT32_MAX - method && cfp_get(table + method, &vector) &&
           vector && cfp_callback(vector, args, count, result);
}

static bool mm_owning_heap(const ROMlib_carbon_reference* ref, uint32 block, uint32* owner)
{
    *owner = 0;
    if (!block)
        return true;
    uint32 heap;
    if (!mm_heap(ref, 0, &heap))
        return false;
    const uint32 args[] = {heap, block};
    return mm_method(heap, mm_heap_owning_heap, args, NELEM(args), owner);
}

static int carbon_mm_MMGetDefaultHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMGetDefaultHeap", 0x248, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 heap;
    return mm_heap(&ref, 0, &heap) && mm_result(call, heap);
}

static int carbon_mm_MMSetDefaultHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSetDefaultHeap", 0x254, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 old_heap;
    return mm_heap(&ref, 0, &old_heap) && cfp_write(US_TO_SYN68K(ref.toc) + mm_default_heap_slot, call->words[0]) &&
           mm_result(call, old_heap);
}

static int carbon_mm_MMDisposeHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMDisposeHeap", 0x210, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 heap = call->words[0], args[] = {heap, 1};
    uint32 result = 0;
    return (!heap || mm_method(heap, 0x20, args, NELEM(args), &result)) && mm_result(call, result);
}

static int carbon_mm_MMSlushFundSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSlushFundSize", 0x388, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 heap, size;
    return mm_heap(&ref, call->words[0], &heap) && heap && heap <= UINT32_MAX - mm_heap_reserved_size &&
           cfp_get(heap + mm_heap_reserved_size, &size) && mm_result(call, size);
}

static int mm_allocate(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool explicit_heap, bool clear)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 size = call->words[0];
    uint32 heap = call->words[1], block;
    if (!explicit_heap && !mm_heap(&ref, 0, &heap))
        return 0;

    /* Keep the original allocator and its heap accounting shared with callers in the real fragment. */
    const uint32 args[] = {heap, size};
    if (!heap || !cfp_private(&ref, 0x241c, args, NELEM(args), &block))
        return 0;
    if (block && clear && size) {
        void* bytes = ROMlib_carbon_guest_memory(block, size, 1);
        if (!bytes) {
            const uint32 release[] = {heap, block};
            cfp_private(&ref, 0x2500, release, NELEM(release), NULL);
            return mm_result(call, 0);
        }
        memset(bytes, 0, size);
    }
    return mm_result(call, block);
}

static int carbon_mm_MMAllocate(ROMlib_carbon_ppc_frame* call)
{
    return mm_allocate(call, "MMAllocate", 0x3dc, false, false);
}

static int carbon_mm_MMAllocateIn(ROMlib_carbon_ppc_frame* call)
{
    return mm_allocate(call, "MMAllocateIn", 0x40c, true, false);
}

static int carbon_mm_MMAllocateClear(ROMlib_carbon_ppc_frame* call)
{
    return mm_allocate(call, "MMAllocateClear", 0x43c, false, true);
}

static int carbon_mm_MMAllocateClearIn(ROMlib_carbon_ppc_frame* call)
{
    return mm_allocate(call, "MMAllocateClearIn", 0x468, true, true);
}

static int carbon_mm_MMGetHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMGetHeap", 0x720, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 owner;
    return mm_owning_heap(&ref, call->words[0], &owner) && mm_result(call, owner);
}

static int carbon_mm_MMBlockSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMBlockSize", 0x6b0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0];
    uint32 owner, size = 0;
    if (!mm_owning_heap(&ref, block, &owner))
        return 0;
    const uint32 args[] = {owner, block};
    return (!owner || mm_method(owner, mm_heap_block_size, args, NELEM(args), &size)) && mm_result(call, size);
}

static int carbon_mm_MMFree(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMFree", 0x658, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0];
    if (!block)
        return 1;
    uint32 heap;
    if (!mm_owning_heap(&ref, block, &heap) || !heap)
        return 0;
    const uint32 args[] = {heap, block};
    return cfp_private(&ref, 0x2500, args, NELEM(args), NULL);
}

static int carbon_mm_MMSetIsObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSetIsObject", 0x76c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0];
    uint32 owner;
    if (!mm_owning_heap(&ref, block, &owner))
        return 0;
    const uint32 args[] = {owner, block, (int8_t)call->words[1]};
    return !owner || mm_method(owner, mm_heap_set_object, args, NELEM(args), NULL);
}

static int carbon_mm_MMIsObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMIsObject", 0x7e4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0];
    uint32 owner, object_flag = 0;
    if (!mm_owning_heap(&ref, block, &owner))
        return 0;
    const uint32 args[] = {owner, block};
    return (!owner || mm_method(owner, mm_heap_is_object, args, NELEM(args), &object_flag)) &&
           mm_result(call, object_flag);
}

static int carbon_mm_MMMove(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMMove", 0x854, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0], source = call->words[1], size = call->words[2];
    return !size || destination == source || cfp_move(destination, source, size);
}

static int carbon_mm_MMNewHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMNewHeap", 0x158, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 kind = call->words[0], init[] = {0x18a, kind};
    uint32 storage, heap;
    if (!cfp_private(&ref, 0x2b90, init, NELEM(init), &storage))
        return 0;
    if (!storage)
        return mm_result(call, 0);
    const uint32 create[] = {storage, call->words[1], call->words[2], 0, kind};
    if (!cfp_private(&ref, 0x1dd0, create, NELEM(create), &heap))
        return 0;
    if (heap) {
        if (!cfp_private(&ref, 0x1d94, &heap, 1, NULL))
            return 0;
        const uint32 options[] = {heap, call->words[3]};
        if (options[1] && !mm_method(heap, 0x28, options, NELEM(options), NULL))
            return 0;
    }
    return mm_result(call, heap);
}

static int carbon_mm_MMGetFreeSpace(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMGetFreeSpace", 0x268, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 total_address = call->words[1], contiguous_address = call->words[2];
    if ((total_address && !ROMlib_carbon_guest_memory(total_address, 4, 1)) ||
        (contiguous_address && !ROMlib_carbon_guest_memory(contiguous_address, 4, 1)))
        return 0;
    uint32 heap, threshold, total, contiguous;
    Byte kind;
    if (!mm_heap(&ref, call->words[0], &heap) || !heap || heap > UINT32_MAX - 0x66 ||
        !toolbox_utils_read_byte(heap + mm_heap_kind, &kind))
        return 0;
    uint32 free_space[2] = {0};
    const uint32 query[] = {kind, US_TO_SYN68K(&free_space[0]), US_TO_SYN68K(&free_space[1])};
    if (!cfp_private(&ref, 0xd94, query, NELEM(query), NULL) || !mm_method(heap, 0xc, &heap, 1, &contiguous) ||
        !cfp_get(heap + 0x66, &threshold))
        return 0;
    total = CL(free_space[0]);
    if (CL(free_space[1]) < threshold || total < threshold + 0x10000) {
        if (!mm_method(heap, 0x10, &heap, 1, &contiguous))
            return 0;
    }
    else {
        total += contiguous;
        contiguous = CL(free_space[1]);
    }
    return (!total_address || cfp_write(total_address, total)) &&
           (!contiguous_address || cfp_write(contiguous_address, contiguous));
}

static int carbon_mm_MMAllocateSlushFund(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMAllocateSlushFund", 0x350, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 heap, result;
    if (!mm_heap(&ref, call->words[0], &heap) || !heap)
        return 0;
    if (!call->words[1])
        return cfp_private(&ref, 0x2904, &heap, 1, NULL) && mm_result(call, 1);
    const uint32 args[] = {heap, call->words[1], call->words[2]};
    return cfp_private(&ref, 0x2760, args, NELEM(args), &result) && mm_result(call, result);
}

static int carbon_mm_MMFreeSlushFund(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMFreeSlushFund", 0x3a4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 heap, reserve;
    if (!mm_heap(&ref, call->words[0], &heap) || !heap || heap > UINT32_MAX - 0x1e || !cfp_get(heap + 0x16, &reserve))
        return 0;
    uint32 size;
    if (!cfp_get(heap + mm_heap_reserved_size, &size))
        return 0;
    const uint32 args[] = {heap, reserve};
    if (reserve && !cfp_private(&ref, 0x2500, args, NELEM(args), NULL))
        return 0;
    return cfp_write(heap + 0x16, 0) && cfp_write(heap + mm_heap_reserved_size, 0) && cfp_write(heap + 0x1e, 0) &&
           mm_result(call, size);
}

static int carbon_mm_MMReallocate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMReallocate", 0x4cc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0], size = call->words[1];
    uint32 heap, replacement;
    if (!block) {
        if (!mm_heap(&ref, 0, &heap) || !heap)
            return 0;
        const uint32 allocate[] = {heap, size};
        return cfp_private(&ref, 0x241c, allocate, NELEM(allocate), &replacement) && mm_result(call, replacement);
    }
    if (!mm_owning_heap(&ref, block, &heap))
        return 0;
    if (!heap)
        return mm_result(call, 0);
    const uint32 resize[] = {heap, block, size};
    return cfp_private(&ref, 0x263c, resize, NELEM(resize), &replacement) && mm_result(call, replacement);
}

static int carbon_mm_MMSplice(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSplice", 0x54c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 block = call->words[0], offset = call->words[1];
    const int32_t delta = (int32_t)call->words[2];
    if (!delta)
        return 1;
    uint32 heap, size;
    if (!mm_owning_heap(&ref, block, &heap))
        return 0;
    if (!heap)
        return mm_result(call, 0);
    const uint32 previous[] = {heap, block};
    if (!mm_method(heap, mm_heap_block_size, previous, NELEM(previous), &size))
        return 0;
    const uint32 removed = delta < 0 ? 0u - (uint32)delta : 0;
    const uint32 inserted = delta > 0 ? (uint32)delta : 0;
    if (offset > size || removed > size - offset || inserted > UINT32_MAX - size ||
        (size && !ROMlib_carbon_guest_memory(block, size, 0)))
        return 0;
    const uint32 new_size = size - removed + inserted;
    uint32 replacement = 0;
    const uint32 allocate[] = {heap, new_size};
    if (new_size && !cfp_private(&ref, 0x241c, allocate, NELEM(allocate), &replacement))
        return 0;
    if (replacement) {
        if (!ROMlib_carbon_guest_memory(replacement, new_size, 1)) {
            const uint32 discard[] = {heap, replacement};
            if (!cfp_private(&ref, 0x2500, discard, NELEM(discard), NULL))
                return 0;
            return 0;
        }
        const uint32 tail = size - offset - removed;
        if ((offset && !cfp_move(replacement, block, offset)) ||
            (tail && !cfp_move(replacement + offset + inserted, block + offset + removed, tail)))
            return 0;
    }
    return cfp_private(&ref, 0x2500, previous, NELEM(previous), NULL) && mm_result(call, replacement);
}

static bool mm_get_error(const ROMlib_carbon_reference* ref, uint32* error)
{
    return cfp_private(ref, 0x3230, NULL, 0, error);
}

static bool mm_new_handle(const ROMlib_carbon_reference* ref, uint32 size, Byte kind, uint32* handle)
{
    *handle = 0;
    if (kind > 2)
        return true;
    if (kind == 1) {
        uint32 zone;
        if (!cfp_private(ref, 0x3248, NULL, 0, &zone) || !cfp_private(ref, 0x3260, &zone, 1, NULL))
            return false;
    }
    uint32 unused_error = 0;
    if (kind == 2) {
        const uint32 args[] = {size, US_TO_SYN68K(&unused_error)};
        if (!cfp_private(ref, 0x3290, args, NELEM(args), handle))
            return false;
    }
    else if (!cfp_private(ref, kind == 1 ? 0x3278 : 0x3218, &size, 1, handle) || !mm_get_error(ref, &unused_error))
        return false;
    if (!*handle)
        return true;
    uint32 zone, error;
    if (!cfp_private(ref, 0x32a8, handle, 1, &zone) || !mm_get_error(ref, &error))
        return false;
    if ((int16)error) {
        if (!cfp_private(ref, 0x3320, handle, 1, NULL))
            return false;
        *handle = 0;
        return true;
    }
    uint32 space[2] = {0};
    const uint32 args[] = {zone, US_TO_SYN68K(&space[0]), US_TO_SYN68K(&space[1])};
    return cfp_private(ref, 0xea0, args, NELEM(args), NULL);
}

static bool mm_default_kind(const ROMlib_carbon_reference* ref, Byte* kind)
{
    uint32 heap;
    return mm_heap(ref, 0, &heap) && heap && heap <= UINT32_MAX - mm_heap_kind &&
           toolbox_utils_read_byte(heap + mm_heap_kind, kind);
}

static int carbon_mm_MMAllocateHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMAllocateHandle", 0x894, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    Byte kind;
    uint32 handle;
    return mm_default_kind(&ref, &kind) && mm_new_handle(&ref, call->words[0], kind, &handle) &&
           mm_result(call, handle);
}

static int carbon_mm_MMAllocateHandleIn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMAllocateHandleIn", 0x8c4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 handle;
    return mm_new_handle(&ref, call->words[0], (Byte)call->words[1], &handle) && mm_result(call, handle);
}

static int carbon_mm_MMFreeHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMFreeHandle", 0xa50, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return !call->words[0] || cfp_private(&ref, 0x3320, call->words, 1, NULL);
}

static int carbon_mm_MMCopyHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMCopyHandle", 0xa7c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 original = call->words[0];
    if (!original)
        return 1;
    uint32 size, error;
    if (!cfp_private(&ref, 0x33c8, &original, 1, &size) || !mm_get_error(&ref, &error))
        return 0;
    if ((int16)error)
        return mm_result(call, 0);
    uint32 copied;
    Byte kind;
    if (!mm_default_kind(&ref, &kind) || !mm_new_handle(&ref, size, kind, &copied))
        return 0;
    if (copied && size) {
        uint32 source, destination;
        if (!cfp_get(original, &source) || !cfp_get(copied, &destination) || !cfp_move(destination, source, size)) {
            if (!cfp_private(&ref, 0x3320, &copied, 1, NULL))
                return 0;
            return mm_result(call, 0);
        }
    }
    return mm_result(call, copied);
}

static int carbon_mm_MMGetHandleSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMGetHandleSize", 0xb24, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 size, error;
    return cfp_private(&ref, 0x33c8, call->words, 1, &size) && mm_get_error(&ref, &error) &&
           mm_result(call, (int16)error ? 0 : size);
}

static int carbon_mm_MMSetHandleSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSetHandleSize", 0xb6c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], target = call->words[1];
    uint32 previous, error;
    if (!cfp_private(&ref, 0x33c8, &handle, 1, &previous))
        return 0;
    if (target == previous)
        return mm_result(call, 1);
    if (!cfp_private(&ref, 0x33e0, call->words, 2, NULL) || !mm_get_error(&ref, &error))
        return 0;
    if ((int16)error)
        return mm_result(call, 0);
    if (target > previous && handle) {
        uint32 zone;
        if (!cfp_private(&ref, 0x32a8, &handle, 1, &zone) || !mm_get_error(&ref, &error))
            return 0;
        if ((int16)error) {
            const uint32 restore[] = {handle, previous};
            return cfp_private(&ref, 0x33e0, restore, NELEM(restore), NULL) && mm_result(call, 0);
        }
        uint32 space[2] = {0};
        const uint32 args[] = {zone, US_TO_SYN68K(&space[0]), US_TO_SYN68K(&space[1])};
        if (!cfp_private(&ref, 0xea0, args, NELEM(args), NULL))
            return 0;
    }
    return mm_result(call, 1);
}

static int carbon_mm_MMLockHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMLockHandle", 0xcbc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 error, block = 0;
    return cfp_private(&ref, 0x3350, call->words, 1, NULL) && mm_get_error(&ref, &error) &&
           ((int16)error || cfp_get(call->words[0], &block)) && mm_result(call, block);
}

static int carbon_mm_MMUnlockPtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMUnlockPtr", 0xd0c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return 1;
    uint32 handle, error;
    return cfp_private(&ref, 0x33b0, call->words, 1, &handle) && mm_get_error(&ref, &error) &&
           ((int16)error || !handle || cfp_private(&ref, 0x3398, &handle, 1, NULL));
}

static int carbon_mm_MMUnlockHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMUnlockHandle", 0xd68, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 error;
    return cfp_private(&ref, 0x3398, call->words, 1, NULL) && mm_get_error(&ref, &error) && mm_result(call, error);
}

static int carbon_mm_MMSystemFreeSpace(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMSystemFreeSpace", 0xd94, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte kind = (Byte)call->words[0];
    if (kind > 1)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    uint32 zone, unused[2];
    if (!cfp_private(&ref, kind ? 0x3248 : 0x3380, NULL, 0, &zone))
        return 0;
    const uint32 args[] = {zone, call->words[1] ? call->words[1] : US_TO_SYN68K(&unused[0]),
                           call->words[2] ? call->words[2] : US_TO_SYN68K(&unused[1])};
    return cfp_private(&ref, 0xea0, args, NELEM(args), NULL);
}

static int carbon_mm_MMEndOverridePlatform(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMEndOverridePlatform", 0x15c8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(ref.toc);
    const uint32 counters[] = {toc + 0x104, toc + 0x100};
    for (unsigned index = 0; index < NELEM(counters); ++index) {
        if (!(Byte)call->words[index])
            continue;
        uint32 count;
        if (!cfp_get(counters[index], &count) || ((int32_t)count > 0 && !cfp_write(counters[index], count - 1)))
            return 0;
    }
    return 1;
}

static int carbon_mm_MMOverridingPlatform(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = mm_reference("MMOverridingPlatform", 0x1604, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(ref.toc);
    const uint32 counters[] = {toc + 0x104, toc + 0x100};
    for (unsigned index = 0; index < NELEM(counters); ++index) {
        if (!call->words[index])
            continue;
        uint32 count;
        Byte* output = ROMlib_carbon_guest_memory(call->words[index], 1, 1);
        if (!output || !cfp_get(counters[index], &count))
            return 0;
        *output = (int32_t)count > 0;
    }
    return 1;
}

#endif
