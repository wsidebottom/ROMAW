/*+===================================================================
  File:      ats_support_companion.h

  Summary:   Native System 9 ATSSupport operations.

  Classes:   None.

  Functions: Private ATSSupport PowerPC frame handlers.

  Origin:    System 9 ATSSupport fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATS_SUPPORT_COMPANION_H
#define ROMAW_CARBON_ATS_SUPPORT_COMPANION_H

static int ats_support_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                           ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSSupport", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x4a58 && reference->toc &&
        reference->toc_offset == 0x14c && reference->toc_size == 0x310)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int ats_support_transfer(ROMlib_carbon_ppc_frame* call, bool overlap)
{
    const uint32 length = call->words[2];
    if (length) {
        const void* source = ROMlib_carbon_guest_memory(call->words[0], length, 0);
        void* destination = ROMlib_carbon_guest_memory(call->words[1], length, 1);
        if (!source || !destination)
            return 0;
        if (overlap)
            memmove(destination, source, length);
        else
            memcpy(destination, source, length);
    }
    call->words[0] = call->words[1];
    return 1;
}

static int ats_support_initialize_info(ROMlib_carbon_ppc_frame* call, size_t bytes)
{
    void* output = ROMlib_carbon_guest_memory(call->words[0], bytes, 1);
    if (!output)
        return 0;
    const uint32 state[] = {0, CL(call->words[1]), 0, 0};
    memcpy(output, state, bytes);
    call->words[0] = noErr;
    return 1;
}

static int ats_support_copy_matrix(uint32 source, uint32 destination)
{
    if (source == destination)
        return 1;
    const Byte* input = ROMlib_carbon_guest_memory(source, 36, 0);
    Byte* output = ROMlib_carbon_guest_memory(destination, 36, 1);
    if (!input || !output)
        return 0;
    for (size_t offset = 36; offset > 0; offset -= 4)
        memmove(output + offset - 4, input + offset - 4, 4);
    return 1;
}

static int carbon_ats_support_MoveBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("MoveBytes", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_transfer(call, true);
}

static int carbon_ats_support_CopyBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("CopyBytes", 0x30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_transfer(call, false);
}

static int carbon_ats_support_FillBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("FillBytes", 0x60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 length = call->words[1];
    if (!length)
        return 1;
    void* bytes = ROMlib_carbon_guest_memory(call->words[0], length, 1);
    if (!bytes)
        return 0;
    memset(bytes, (Byte)call->words[2], length);
    return 1;
}

static int carbon_ats_support_EqualBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("EqualBytes", 0x90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 length = call->words[2];
    if (!length) {
        call->words[0] = true;
        return 1;
    }
    const void* left = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    const void* right = ROMlib_carbon_guest_memory(call->words[1], length, 0);
    if (!left || !right)
        return 0;
    call->words[0] = memcmp(left, right, length) == 0;
    return 1;
}

static int carbon_ats_support_ATSSwapLongValue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSSwapLongValue", 0xc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 value = call->words[0];
    call->words[0] = (value >> 16) | (value << 16);
    return 1;
}

static int carbon_ats_support_ATSSwapWordValue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSSwapWordValue", 0xd0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint16 value = (uint16)call->words[0];
    call->words[0] = (uint16)((value >> 8) | (value << 8));
    return 1;
}

static int carbon_ats_support_ATSSwapWordPointer(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSSwapWordPointer", 0xec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 cursor = call->words[0];
    uint32 address;
    uint16 value;
    if (!cfp_get(cursor, &address) || !toolbox_utils_read_half(address, &value) || !cfp_write(cursor, address + 2))
        return 0;
    call->words[0] = value;
    return 1;
}

static int carbon_ats_support_ATSCreateLock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSCreateLock", 0x260, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_initialize_info(call, 8);
}

static int carbon_ats_support_ATSCreateReadWriteLock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSCreateReadWriteLock", 0x274, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_initialize_info(call, 16);
}

static int carbon_ats_support_ATSCompareAndSwapAligned(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSCompareAndSwapAligned", 0x290, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[2];
    uint32 value;
    if (!cfp_get(address, &value))
        return 0;
    const bool matched = value == call->words[0];
    if (matched && !cfp_write(address, call->words[1]))
        return 0;
    call->words[0] = matched;
    return 1;
}

static int carbon_ats_support_ATSMultiplyDivide(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSMultiplyDivide", 0x3b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int64 product = (int64)(int32)call->words[0] * (int32)call->words[1];
    _Alignas(8) uint32 wide[2] = {CL((uint32)((uint64)product >> 32)), CL((uint32)product)};
    call->words[0] = US_TO_SYN68K(wide);
    call->words[1] = call->words[2];
    call->words[2] = 0;
    return ROMlib_carbon_fixmath_wide(call, fixmath_divide_long);
}

static int carbon_ats_support_ATSMagnitude(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSMagnitude", 0x3f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int64 horizontal = (int32)call->words[0], vertical = (int32)call->words[1];
    if (!horizontal || !vertical) {
        const int64 axis = horizontal ? horizontal : vertical;
        call->words[0] = (uint32)(axis < 0 ? -axis : axis);
        return 1;
    }
    const uint64 squared = (uint64)(horizontal * horizontal) + (uint64)(vertical * vertical);
    _Alignas(8) uint32 wide[2] = {CL((uint32)(squared >> 32)), CL((uint32)squared)};
    call->words[0] = US_TO_SYN68K(wide);
    return ROMlib_carbon_fixmath_wide(call, fixmath_root);
}

static int carbon_ats_support_M3x3Flags(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Flags", 0x8fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* matrix = ROMlib_carbon_guest_memory(call->words[0], 36, 0);
    if (!matrix)
        return 0;
    const int32 homogeneous = (int32)font_read32(matrix + 32);
    if (font_read32(matrix + 8) || font_read32(matrix + 20) || homogeneous != 0x40000000) {
        call->words[0] = font_read32(matrix + 8) || font_read32(matrix + 20) || homogeneous > 0 ? 6 : 7;
        return 1;
    }
    const bool translated = font_read32(matrix + 24) || font_read32(matrix + 28);
    if (font_read32(matrix + 4) || font_read32(matrix + 12))
        call->words[0] = 4 + translated;
    else if (font_read32(matrix) != 0x10000 || font_read32(matrix + 16) != 0x10000)
        call->words[0] = 2 + translated;
    else
        call->words[0] = translated;
    return 1;
}

static int carbon_ats_support_M3x3Copy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Copy", 0x116c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_copy_matrix(call->words[0], call->words[1]);
}

static int carbon_ats_support_CopyToMapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("CopyToMapping3x3", 0x2740, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_copy_matrix(call->words[1], call->words[0]);
}

static int carbon_ats_support_ResetMapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ResetMapping3x3", 0x2704, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 identity;
    return cfp_get(US_TO_SYN68K(reference.toc) - 0x80, &identity) && ats_support_copy_matrix(identity, call->words[0]);
}

static int carbon_ats_support_ATSInitClient(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSInitClient", 0x2a04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 client = call->words[0];
    if (!client)
        return 1;
    void* state = ROMlib_carbon_guest_memory(client, 16, 1);
    if (!state)
        return 0;
    const uint32 initial[4] = {CL(call->words[1]), CL(call->words[2]), 0, 0};
    memcpy(state, initial, sizeof initial);
    return 1;
}

static int carbon_ats_support_ATSGetBlockSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSGetBlockSize", 0x2b04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 value = 0;
    if (call->words[0] && !cfp_get(call->words[0] - 4, &value))
        return 0;
    call->words[0] = value;
    return 1;
}

static int carbon_ats_support_ATSGetAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSGetAllocator", 0x2b1c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 value = 0;
    if (call->words[0] && !cfp_get(call->words[0] - 8, &value))
        return 0;
    call->words[0] = value;
    return 1;
}

static int ats_support_block(uint32 data, uint32* allocator, uint32* size)
{
    return data >= 8 && cfp_get(data - 8, allocator) && *allocator && cfp_get(data - 4, size);
}

static int ats_support_store_block(uint32 allocator, uint32 storage, uint32 size, uint32 added)
{
    uint32 usage;
    return cfp_get(allocator + 0xc, &usage) && cfp_write(storage, allocator) && cfp_write(storage + 4, size) &&
           cfp_write(allocator + 0xc, usage + added);
}

static int ats_support_allocate(uint32 allocator, uint32 size, Byte clear, uint32* data)
{
    *data = 0;
    if (!allocator)
        return 1;
    uint32 callback, storage;
    const uint32 args[] = {allocator, size + 8, clear};
    if (!cfp_get(allocator + 0x10, &callback) || !cfp_callback(callback, args, NELEM(args), &storage))
        return 0;
    if (storage && !ats_support_store_block(allocator, storage, size, size + 8))
        return 0;
    *data = storage ? storage + 8 : 0;
    return 1;
}

static int ats_support_dispose_allocator(uint32 allocator)
{
    if (!allocator)
        return 1;
    uint32 client, callback;
    if (!cfp_get(allocator + 4, &client) || !cfp_get(allocator + 0x1c, &callback))
        return 0;
    if (client) {
        uint32 link = client + 8, entry;
        while (cfp_get(link, &entry) && entry) {
            if (entry == allocator) {
                uint32 next;
                if (!cfp_get(allocator, &next) || !cfp_write(link, next))
                    return 0;
                break;
            }
            link = entry;
        }
    }
    return cfp_callback(callback, &allocator, 1, NULL);
}

static int carbon_ats_support_ATSAlloc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSAlloc", 0x2b34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_allocate(call->words[0], call->words[1], (Byte)call->words[2], &call->words[0]);
}

static int carbon_ats_support_ATSGrow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSGrow", 0x2bc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 data = call->words[0], size = call->words[1];
    if (!data)
        return 1;
    uint32 allocator, old_size, callback, storage;
    if (!ats_support_block(data, &allocator, &old_size) || !cfp_get(allocator + 0x18, &callback))
        return 0;
    const uint32 args[] = {allocator, data - 8, old_size + 8, size + 8};
    if (!cfp_callback(callback, args, NELEM(args), &storage))
        return 0;
    if (storage && !ats_support_store_block(allocator, storage, size, size - old_size))
        return 0;
    call->words[0] = storage ? storage + 8 : 0;
    return 1;
}

static int carbon_ats_support_ATSDuplicate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSDuplicate", 0x2c5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 data = call->words[0];
    if (!data)
        return 1;
    uint32 allocator, size, copy;
    if (!ats_support_block(data, &allocator, &size))
        return 0;
    if (size && !ROMlib_carbon_guest_memory(data, size, 0))
        return 0;
    if (!ats_support_allocate(allocator, size + call->words[1], 0, &copy))
        return 0;
    if (copy && size && !cfp_move(copy, data, size))
        return 0;
    call->words[0] = copy;
    return 1;
}

static int carbon_ats_support_ATSFree(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSFree", 0x2d00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 data = call->words[0];
    if (!data)
        return 1;
    uint32 allocator, size, callback, usage;
    if (!ats_support_block(data, &allocator, &size) || !cfp_get(allocator + 0x14, &callback))
        return 0;
    const uint32 args[] = {allocator, data - 8};
    if (!cfp_callback(callback, args, NELEM(args), NULL) || !cfp_get(allocator + 0xc, &usage) ||
        !cfp_write(allocator + 0xc, usage - size - 8))
        return 0;
    call->words[0] = size + 8;
    return 1;
}

static int carbon_ats_support_ATSDisposeAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSDisposeAllocator", 0x2a24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_dispose_allocator(call->words[0]);
}

static int carbon_ats_support_ATSCleanupClient(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ATSCleanupClient", 0x2ab4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 first;
    while (cfp_get(call->words[0] + 8, &first)) {
        if (!first)
            return 1;
        uint32 client;
        if (!cfp_get(first + 4, &client) || client != call->words[0] || !ats_support_dispose_allocator(first))
            return 0;
    }
    return 0;
}

#endif
