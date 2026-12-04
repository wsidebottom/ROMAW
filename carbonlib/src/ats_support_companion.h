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

typedef struct {
    int32 values[9];
} ats_support_matrix;

static bool ats_support_matrix_read(uint32 address, ats_support_matrix* matrix)
{
    const Byte* bytes = ROMlib_carbon_guest_memory(address, sizeof(*matrix), 0);
    if (!bytes)
        return false;
    for (size_t index = 0; index < NELEM(matrix->values); ++index)
        matrix->values[index] = (int32)font_read32(bytes + index * sizeof(uint32));
    return true;
}

static bool ats_support_matrix_write(uint32 address, const ats_support_matrix* matrix)
{
    uint32 output[NELEM(matrix->values)];
    void* bytes = ROMlib_carbon_guest_memory(address, sizeof(output), 1);
    if (!bytes)
        return false;
    for (size_t index = 0; index < NELEM(output); ++index)
        output[index] = CL((uint32)matrix->values[index]);
    memcpy(bytes, output, sizeof(output));
    return true;
}

static int ats_support_matrix_kind(const ats_support_matrix* matrix)
{
    const int32* m = matrix->values;
    if (m[2] || m[5] || m[8] != 0x40000000)
        return m[2] || m[5] || m[8] > 0 ? 6 : 7;
    const int translation = m[6] || m[7];
    if (m[1] || m[3])
        return 4 + translation;
    return (m[0] != 0x10000 || m[4] != 0x10000 ? 2 : 0) + translation;
}

static int carbon_ats_support_M3x3Flags(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Flags", 0x8fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[0], &matrix))
        return 0;
    call->words[0] = ats_support_matrix_kind(&matrix);
    return 1;
}

static bool ats_support_fixed_store(int64_t value, int32* result)
{
    if (value < INT32_MIN || value > INT32_MAX)
        return false;
    *result = (int32)value;
    return true;
}

static int64_t ats_support_round_fixed(int64_t value)
{
    // WideShift rounds at bit 15, including negative half-way results.
    const int64_t quotient = value / 0x10000;
    const int64_t remainder = value % 0x10000;
    return quotient + (remainder >= 0x8000) - (remainder < -0x8000);
}

static int64_t ats_support_fixed_product(int32 left, int32 right)
{
    return ats_support_round_fixed((int64_t)left * right);
}

static int64_t ats_support_wide_quotient(int64_t dividend, int32 divisor)
{
    const int64_t quotient = dividend / divisor;
    const int64_t remainder = dividend % divisor;
    const int64_t magnitude = remainder < 0 ? -remainder : remainder;
    const int64_t denominator = divisor < 0 ? -(int64_t)divisor : divisor;
    if (magnitude * 2 < denominator)
        return quotient;
    return quotient + ((dividend < 0) == (divisor < 0) ? 1 : -1);
}

static bool ats_support_matrix_inverse(ats_support_matrix* matrix, int kind)
{
    int32* m = matrix->values;
    if (kind <= 1) {
        if (kind) {
            m[6] = (int32)(0U - (uint32)m[6]);
            m[7] = (int32)(0U - (uint32)m[7]);
        }
        return true;
    }
    if (!m[0] || !m[4])
        return false;
    const int64_t x_inverse = ats_support_wide_quotient(INT64_C(0x100000000), m[0]);
    const int64_t y_inverse = ats_support_wide_quotient(INT64_C(0x100000000), m[4]);
    const int64_t x_offset = (kind & 1) ? -ats_support_wide_quotient((int64_t)m[6] * 0x10000, m[0]) : m[6];
    const int64_t y_offset = (kind & 1) ? -ats_support_wide_quotient((int64_t)m[7] * 0x10000, m[4]) : m[7];
    if (x_inverse == INT32_MIN || y_inverse == INT32_MIN || x_offset == -(int64_t)INT32_MIN ||
        y_offset == -(int64_t)INT32_MIN)
        return false;
    return ats_support_fixed_store(x_inverse, m) && ats_support_fixed_store(y_inverse, m + 4) &&
           ats_support_fixed_store(x_offset, m + 6) && ats_support_fixed_store(y_offset, m + 7);
}

static int carbon_ats_support_M3x3Inverse(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Inverse", 0x119c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int kind = (int16)call->words[1];
    if (kind < 0 || kind > 3)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!kind) {
        if (!ats_support_copy_matrix(call->words[0], call->words[2]))
            return 0;
    }
    else {
        ats_support_matrix matrix;
        if (!ats_support_matrix_read(call->words[0], &matrix))
            return 0;
        if (ats_support_matrix_kind(&matrix) != kind || !ats_support_matrix_inverse(&matrix, kind))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!ats_support_matrix_write(call->words[2], &matrix))
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_ats_support_InvertMapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("InvertMapping3x3", 0x28e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[1], &matrix))
        return 0;
    const int kind = ats_support_matrix_kind(&matrix);
    if (kind > 3 || !ats_support_matrix_inverse(&matrix, kind))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return ats_support_matrix_write(call->words[0], &matrix);
}

static int ats_support_map_points(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                  uint32 point_address, uint32 count, int kind)
{
    if (kind < 0 || kind > 5 || count > UINT32_MAX / 8)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    if (!count || !kind) {
        call->words[0] = 0;
        return 1;
    }
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[0], &matrix))
        return 0;
    if (ats_support_matrix_kind(&matrix) != kind)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    const size_t length = (size_t)count * 8;
    Byte* points = ROMlib_carbon_guest_memory(point_address, length, 1);
    if (!points)
        return 0;
    const int32* m = matrix.values;
    for (unsigned pass = 0; pass < 2; ++pass) {
        for (size_t offset = 0; offset < length; offset += 8) {
            const int32 x = (int32)font_read32(points + offset);
            const int32 y = (int32)font_read32(points + offset + 4);
            const int64_t xx = (int64_t)x * m[0];
            const int64_t yx = (int64_t)y * m[3];
            const int64_t xy = (int64_t)x * m[1];
            const int64_t yy = (int64_t)y * m[4];
            int64_t sum_x, sum_y;
            if (__builtin_add_overflow(xx, yx, &sum_x) || __builtin_add_overflow(xy, yy, &sum_y))
                return ROMlib_carbon_invoke_frame(reference->function, call);
            const int64_t scaled_x = ats_support_round_fixed(sum_x);
            const int64_t scaled_y = ats_support_round_fixed(sum_y);
            int32 mapped_x, mapped_y;
            if (!ats_support_fixed_store(scaled_x + m[6], &mapped_x) ||
                !ats_support_fixed_store(scaled_y + m[7], &mapped_y))
                return ROMlib_carbon_invoke_frame(reference->function, call);
            if (pass) {
                const uint32 result[] = {CL((uint32)mapped_x), CL((uint32)mapped_y)};
                memcpy(points + offset, result, sizeof(result));
            }
        }
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_ats_support_M3x3Mul(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Mul", 0x19a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_map_points(call, &reference, call->words[2], call->words[3], (int16)call->words[1]);
}

static int carbon_ats_support_MapPoints3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("MapPoints3x3", 0x2970, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[0], &matrix))
        return 0;
    return ats_support_map_points(call, &reference, call->words[2], call->words[1], ats_support_matrix_kind(&matrix));
}

static int ats_support_concat_matrices(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                       uint32 left_address, int left_kind, uint32 right_address, int right_kind,
                                       bool mapping)
{
    ats_support_matrix left, right;
    if (!ats_support_matrix_read(left_address, &left) || !ats_support_matrix_read(right_address, &right))
        return 0;
    if (left_kind == -1)
        left_kind = ats_support_matrix_kind(&left);
    if (right_kind == -1)
        right_kind = ats_support_matrix_kind(&right);
    if (left_kind < 0 || left_kind > 5 || right_kind < 0 || right_kind > 5)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    if (left_kind == 1 && right_kind != 0) {
        if (!ats_support_fixed_store((int64_t)right.values[6] + left.values[6], right.values + 6) ||
            !ats_support_fixed_store((int64_t)right.values[7] + left.values[7], right.values + 7))
            return ROMlib_carbon_invoke_frame(reference->function, call);
    }
    else if (left_kind != 0 && right_kind != 0) {
        const bool overlap = left_address >= right_address ? left_address - right_address < sizeof(left)
                                                           : right_address - left_address < sizeof(left);
        if (overlap || left_kind != ats_support_matrix_kind(&left) || right_kind != ats_support_matrix_kind(&right))
            return ROMlib_carbon_invoke_frame(reference->function, call);
        const ats_support_matrix original = right;
        for (size_t row = 0; row < 9; row += 3) {
            for (size_t axis = 0; axis < 2; ++axis) {
                int32 diagonal, mixed;
                if (!ats_support_fixed_store(
                        ats_support_fixed_product(original.values[row + axis], left.values[axis * 4]), &diagonal) ||
                    !ats_support_fixed_store(
                        (int64_t)diagonal +
                            ats_support_fixed_product(original.values[row + (1 - axis)], left.values[axis ? 1 : 3]),
                        &mixed) ||
                    !ats_support_fixed_store((int64_t)mixed + (row == 6 ? left.values[row + axis] : 0),
                                             right.values + row + axis))
                    return ROMlib_carbon_invoke_frame(reference->function, call);
            }
        }
    }
    if (left_kind && !ats_support_matrix_write(right_address, right_kind ? &right : &left))
        return 0;
    call->words[0] = mapping ? right_address : 0;
    return 1;
}

static int carbon_ats_support_M3x3Concat(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Concat", 0x1d40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_concat_matrices(call, &reference, call->words[0], (int16)call->words[1], call->words[2],
                                       (int16)call->words[3], false);
}

static int carbon_ats_support_MapMapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("MapMapping3x3", 0x2854, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_concat_matrices(call, &reference, call->words[1], -1, call->words[0], -1, true);
}

static int carbon_ats_support_ScaleMapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("ScaleMapping3x3", 0x277c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[0], &matrix))
        return 0;
    if (ats_support_matrix_kind(&matrix) > 5)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const int32 scale[] = {(int32)call->words[1], (int32)call->words[2]};
    const int32 origin[] = {(int32)call->words[3], (int32)call->words[4]};
    for (size_t axis = 0; axis < 2; ++axis) {
        int32* m = matrix.values + axis;
        int32 relative, scaled;
        if (origin[axis] == INT32_MIN || !ats_support_fixed_store((int64_t)m[6] - origin[axis], &relative) ||
            !ats_support_fixed_store(ats_support_fixed_product(relative, scale[axis]), &scaled) ||
            !ats_support_fixed_store((int64_t)scaled + origin[axis], m + 6) ||
            !ats_support_fixed_store(ats_support_fixed_product(m[0], scale[axis]), m) ||
            !ats_support_fixed_store(ats_support_fixed_product(m[3], scale[axis]), m + 3))
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    return ats_support_matrix_write(call->words[0], &matrix);
}

static int carbon_ats_support_M3x3Normalize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_companion_reference("M3x3Normalize", 0x9b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ats_support_matrix matrix;
    if (!ats_support_matrix_read(call->words[0], &matrix))
        return 0;
    const int kind = ats_support_matrix_kind(&matrix);
    if (kind != 6) {
        call->words[0] = kind == 7;
        return 1;
    }
    const int32 homogeneous = matrix.values[8];
    if (matrix.values[2] || matrix.values[5] || homogeneous <= 0 || (homogeneous & (homogeneous - 1)))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    // With a dominant power-of-two denominator the reference left-shifts the matrix.
    const int32 factor = 0x40000000 / homogeneous;
    for (size_t index = 0; index < 8; ++index) {
        const int32 value = matrix.values[index];
        if (value <= -homogeneous || value >= homogeneous)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        matrix.values[index] = value * factor;
    }
    matrix.values[8] = 0x40000000;
    if (!ats_support_matrix_write(call->words[0], &matrix))
        return 0;
    call->words[0] = 0;
    return 1;
}

static bool ats_support_extension_profile(const ROMlib_carbon_reference* reference)
{
    return reference->code_size == 0x4b44 && reference->toc && reference->toc_offset == 0x164 &&
           reference->toc_size == 0x348;
}

static int ats_support_allocator_reference(const char* name, uint32 offset, bool extension_only,
                                           ROMlib_carbon_ppc_frame* call, ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSSupport", name, reference))
        return 0;
    if (reference->code_offset == offset && (ats_support_extension_profile(reference) ||
                                             (!extension_only && reference->code_size == 0x4a58 && reference->toc &&
                                              reference->toc_offset == 0x14c && reference->toc_size == 0x310)))
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int ats_support_allocator_record(const ROMlib_carbon_reference* reference, uint32 record, uint32 client,
                                        uint32 kind, uint32 vectors, const uint32* fields, unsigned count)
{
    uint32 next = 0;
    if (!ROMlib_carbon_try_guest_memory(record, (8 + count) * 4, 1) || (client && !cfp_get(client + 8, &next)))
        return 0;

    if (!cfp_write(record, next) || !cfp_write(record + 4, client) || !cfp_write(record + 8, kind) ||
        !cfp_write(record + 0xc, 0))
        return 0;
    const uint32 toc = US_TO_SYN68K(reference->toc);
    for (unsigned index = 0; index < 4; ++index)
        if (!cfp_write(record + 0x10 + 4 * index, toc + vectors + 8 * index))
            return 0;
    for (unsigned index = 0; index < count; ++index)
        if (!cfp_write(record + 0x20 + 4 * index, fields[index]))
            return 0;
    return !client || cfp_write(client + 8, record);
}

static int carbon_ats_support_ATSNewBufferAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSNewBufferAllocator", 0x2f44, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 client = call->words[0], size = call->words[1], buffer = call->words[2];
    call->words[0] = 0;
    if (!buffer || size < 0x34)
        return 1;
    const uint32 fields[] = {buffer + 0x30, size - 0x30, 0, call->words[3]};
    if (!ats_support_allocator_record(&reference, buffer, client, 0x62756666, 0x144, fields, NELEM(fields)))
        return 0;
    call->words[0] = buffer;
    return 1;
}

static int carbon_ats_support_ATSNewCustomAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSNewCustomAllocator", 0x3120, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 client = call->words[0];
    if (client && !ROMlib_carbon_try_guest_memory(client + 8, 4, 1))
        return 0;
    const uint32 callbacks[] = {call->words[1], call->words[2], call->words[3], call->words[4], call->words[5]};
    const uint32 arguments[] = {callbacks[0], 0x34};
    uint32 record;
    if (!cfp_callback(callbacks[1], arguments, NELEM(arguments), &record) ||
        (record &&
         !ats_support_allocator_record(&reference, record, client, 0x63757374, 0x16c, callbacks, NELEM(callbacks))))
        return 0;
    call->words[0] = record;
    return 1;
}

static int carbon_ats_support_ATSNewAppHeapAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSNewAppHeapAllocator", 0x3a78, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 client = call->words[0], size = 0x4c;
    if (client && !ROMlib_carbon_try_guest_memory(client + 8, 4, 1))
        return 0;
    const bool extension = ats_support_extension_profile(&reference);
    uint32 record;
    if (!cfp_private(&reference, extension ? 0x4908 : 0x481c, &size, 1, &record) ||
        (record && !ats_support_allocator_record(&reference, record, client, 0x41704870, 0x1f4, NULL, 0)))
        return 0;
    call->words[0] = record;
    return 1;
}

static int ats_support_initialize_pool(uint32 pool)
{
    if (!ROMlib_carbon_try_guest_memory(pool, 0x28, 1))
        return 0;
    const uint32 sentinel = pool + 4;
    const uint32 fields[] = {sentinel, 0, sentinel, sentinel, 0, 0, 0x8000, 0, 0, 0};
    for (unsigned index = 0; index < NELEM(fields); ++index)
        if (!cfp_write(pool + 4 * index, fields[index]))
            return 0;
    return 1;
}

static int carbon_ats_support___init_pool_obj(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__init_pool_obj", 0x3d14, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_initialize_pool(call->words[0]);
}

static int carbon_ats_support_ATSNewPoolAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSNewPoolAllocator", 0x3c40, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 client = call->words[0], allocate = call->words[1], release = call->words[2];
    if (client && !ROMlib_carbon_try_guest_memory(client + 8, 4, 1))
        return 0;
    const uint32 arguments[] = {allocate, 0x4c, 0};
    const bool extension = ats_support_extension_profile(&reference);
    uint32 record;
    if (!cfp_private(&reference, extension ? 0x46f8 : 0x460c, arguments, NELEM(arguments), &record))
        return 0;
    if (record) {
        const uint32 toc = US_TO_SYN68K(reference.toc);
        if (!ats_support_initialize_pool(record + 0x20) || !cfp_write(record + 0x44, allocate) ||
            !cfp_write(record + 0x30, toc + 0x23c) || !cfp_write(record + 0x34, toc + 0x244) ||
            !cfp_write(record + 0x38, release) ||
            !ats_support_allocator_record(&reference, record, client, 0x706f6f6c, 0x21c, NULL, 0))
            return 0;
    }
    call->words[0] = record;
    return 1;
}

static int carbon_ats_support___pool_preassign(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_preassign", 0x42bc, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 pool = call->words[0], buffer = call->words[1], size = call->words[2];
    if (!buffer || size < 0x20)
        return 1;
    if (!ROMlib_carbon_try_guest_memory(buffer, size, 1) || !ROMlib_carbon_try_guest_memory(pool, 0x28, 1))
        return 0;
    uint32 tail, previous;
    if (!cfp_get(pool + 0xc, &tail) || !ROMlib_carbon_try_guest_memory(tail + 4, 4, 1) ||
        !cfp_get(pool + 0x20, &previous) || (previous && !ROMlib_carbon_try_guest_memory(previous, 4, 1)))
        return 0;
    const uint32 block = buffer + 0xc, end = buffer + size;
    return (!previous || cfp_write(previous, buffer)) && cfp_write(buffer, 0) && cfp_write(buffer + 4, previous) &&
           cfp_write(pool + 0x20, buffer) && cfp_write(buffer + 8, UINT32_MAX - 3) && cfp_write(block, size - 0x10) &&
           cfp_write(end - 8, size - 0x10) && cfp_write(end - 4, UINT32_MAX - 3) && cfp_write(block + 4, pool + 4) &&
           cfp_write(block + 8, tail) && cfp_write(tail + 4, block) && cfp_write(pool + 0xc, block) &&
           cfp_write(pool + 0x10, 0) && cfp_write(pool + 0x14, 0);
}

static int ats_support_pool_allocate(const ROMlib_carbon_reference* reference, uint32 pool, uint32 bytes,
                                     uint32* result);
static int ats_support_pool_release(const ROMlib_carbon_reference* reference, uint32 pool, uint32 pointer);

static int carbon_ats_support___pool_preallocate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_preallocate", 0x4260, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 pool = call->words[0];
    uint32 saved, block = 0;
    if (!cfp_get(pool + 0x14, &saved) || !cfp_write(pool + 0x14, 0))
        return 0;
    const bool allocated = ats_support_pool_allocate(&reference, pool, call->words[1], &block);
    const bool freed = !allocated || ats_support_pool_release(&reference, pool, block);
    if (!cfp_write(pool + 0x14, saved) || !cfp_write(pool + 0x1c, 1) || !allocated || !freed)
        return 0;
    call->words[0] = block != 0;
    return 1;
}

static int carbon_ats_support___pool_alloc_clear(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_alloc_clear", 0x4344, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 size = (call->words[1] + 7) & ~7U;
    uint32 block;
    if (!ats_support_pool_allocate(&reference, call->words[0], size, &block) ||
        (block && size && !cfp_clear(block, size)))
        return 0;
    call->words[0] = block;
    return 1;
}

static int carbon_ats_support_ATSNewScratchAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSNewScratchAllocator", 0x3688, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(reference.toc), client = call->words[0];
    const bool extension = ats_support_extension_profile(&reference);
    uint32 available;
    if (!cfp_get(toc + (extension ? 0x310 : 0x2d8), &available))
        return 0;
    if (!available) {
        call->words[0] = 0;
        return 1;
    }

    uint32 pool, counter, count, record;
    if ((client && !ROMlib_carbon_try_guest_memory(client + 8, 4, 1)) || !cfp_get(toc - 0x54, &pool) ||
        !cfp_get(toc - 0x4c, &counter) || !cfp_get(counter, &count))
        return 0;
    const uint32 arguments[] = {pool, 0x4c};
    if (!cfp_private(&reference, 0x3e94, arguments, NELEM(arguments), &record))
        return 0;
    if (record && (!ats_support_allocator_record(&reference, record, client, 0x73637261, 0x1a4, NULL, 0) ||
                   !cfp_write(counter, count + 1)))
        return 0;
    call->words[0] = record;
    return 1;
}

static int carbon_ats_support_ATSNewGlobalCacheAllocator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_support_allocator_reference("ATSNewGlobalCacheAllocator", 0x3808, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(reference.toc), client = call->words[0], capacity = call->words[1];
    const bool extension = ats_support_extension_profile(&reference);
    uint32 zone_address, zone, in_zone, allocate, record = 0;
    if ((client && !ROMlib_carbon_try_guest_memory(client + 8, 4, 1)) || !cfp_get(toc - 0x5c, &zone_address) ||
        !cfp_get(zone_address, &zone) || !cfp_get(toc - (extension ? 0x134 : 0xe0), &in_zone) ||
        !cfp_get(toc - (extension ? 0x140 : 0x13c), &allocate))
        return 0;

    const uint32 size = capacity + 0x4c;
    if (zone) {
        uint32 original_zone;
        const uint32 set_zone = extension ? 0x48c0 : 0x47d4;
        if (!cfp_private(&reference, extension ? 0x48a8 : 0x47bc, NULL, 0, &original_zone))
            return 0;
        const bool allocated =
            cfp_private(&reference, set_zone, &zone, 1, NULL) && cfp_callback(in_zone, &size, 1, &record);
        if (!cfp_private(&reference, set_zone, &original_zone, 1, NULL) || !allocated)
            return 0;
    }
    if (!record && !cfp_callback(allocate, &size, 1, &record))
        return 0;

    if (record) {
        const uint32 preassign[] = {record + 0x24, record + 0x4c, capacity};
        if (!ats_support_initialize_pool(preassign[0]) ||
            !cfp_private(&reference, extension ? 0x4680 : 0x4260, preassign, NELEM(preassign), NULL) ||
            !ats_support_allocator_record(&reference, record, client, 0x63616368, 0x1cc, &record, 1))
            return 0;
    }
    call->words[0] = record;
    return 1;
}

static int carbon_ats_support_ATSWalkFilesInDirectory(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("ATSWalkFilesInDirectory", 0x110, false, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 directory = call->words[1], types = call->words[2], count = call->words[3];
    const uint32 callback = call->words[4], context = call->words[5];
    if (!types || !count || !callback)
        return 1;
    if (count > UINT32_MAX / 4 || !ROMlib_carbon_guest_memory(types, count * 4, 0))
        return 0;

    _Alignas(128) CInfoPBRec info = {0};
    _Alignas(256) Byte name[256] = {0};
    _Alignas(128) FSSpec spec = {0};
    const uint32 block = US_TO_SYN68K(&info), filename = US_TO_SYN68K(name);
    const uint32 sync = ats_support_extension_profile(&reference) ? 0x4920 : 0x4834;
    if (!cfp_write(block + 0x12, filename))
        return 0;
    for (uint32 index = 1; index <= INT16_MAX; ++index) {
        uint32 status, type;
        uint16 io_result;
        if (!toolbox_utils_write_half(block + 0x16, (uint16)call->words[0]) ||
            !toolbox_utils_write_half(block + 0x1c, (uint16)index) || !cfp_write(block + 0x30, directory) ||
            !cfp_import(&reference, sync, "InterfaceLib", "PBGetCatInfoSync", &block, 1, &status) ||
            !toolbox_utils_read_half(block + 0x10, &io_result))
            return 0;
        if (status || io_result) {
            call->words[0] = status ? status : (uint32)(int32)(int16)io_result;
            return 1;
        }
        if (!cfp_get(block + 0x20, &type))
            return 0;
        bool matches = false;
        for (uint32 format = 0; format < count && !matches; ++format) {
            uint32 accepted;
            if (!cfp_get(types + 4 * format, &accepted))
                return 0;
            matches = type == accepted;
        }
        if (!matches || name[0] >= sizeof(spec.name))
            continue;

        uint16 volume;
        uint32 parent;
        if (!toolbox_utils_read_half(block + 0x16, &volume) || !cfp_get(block + 0x64, &parent))
            return 0;
        spec.vRefNum = CW(volume);
        spec.parID = CL(parent);
        memcpy(spec.name, name, (uint32)name[0] + 1);
        const uint32 visit[] = {US_TO_SYN68K(&spec), context};
        if (!cfp_callback(callback, visit, NELEM(visit), &status))
            return 0;
        if (!status) {
            call->words[0] = 0;
            return 1;
        }
    }
    return 1;
}

static int ats_support_pool_add_block(const ROMlib_carbon_reference* reference, uint32 pool, uint32 procedure,
                                      uint32 size, uint32* block)
{
    if (size > UINT32_MAX - 0x10) {
        *block = 0;
        return 1;
    }
    const uint32 total = size + 0x10;
    const uint32 allocate[] = {total, pool};
    uint32 buffer;
    if (!cfp_callback(procedure, allocate, NELEM(allocate), &buffer))
        return 0;
    const uint32 assign[] = {buffer, total, pool};
    return cfp_private(reference, 0x3d54, assign, NELEM(assign), block);
}

static int ats_support_pool_take_free(uint32 pool, uint32 size, uint32* chosen)
{
    uint32 head;
    if (!cfp_get(pool, &head) || !head)
        return 0;
    uint32 next = head;
    *chosen = 0;
    do {
        uint32 header, following;
        if (!cfp_get(next, &header) || !cfp_get(next + 8, &following) || !following)
            return 0;
        if ((header & ~3u) >= size) {
            uint32 previous;
            if (!cfp_get(next + 4, &previous) || !previous || !cfp_write(pool, following) ||
                !cfp_write(following + 4, previous) || !cfp_write(previous + 8, following))
                return 0;
            *chosen = next;
            return 1;
        }
        next = following;
    } while (next != head);
    return 1;
}

static int ats_support_pool_allocate(const ROMlib_carbon_reference* reference, uint32 pool, uint32 bytes,
                                     uint32* result)
{
    *result = 0;
    if (!bytes || bytes > UINT32_MAX - 11)
        return 1;
    uint32 slab_size, allocate, preallocation;
    if (!cfp_get(pool + 0x18, &slab_size) || !cfp_get(pool + 0x10, &allocate) || !cfp_get(pool + 0x1c, &preallocation))
        return 0;

    uint32 block = 0, size = (bytes + 11) & ~7u, header;
    if (size >= slab_size && allocate && !preallocation) {
        if (!ats_support_pool_add_block(reference, pool, allocate, size, &block))
            return 0;
        if (!block)
            return 1;
        if (!cfp_get(block, &header))
            return 0;
        size = header & ~3u;
    }
    else {
        size = MAX(size, 0x10);
        if (!ats_support_pool_take_free(pool, size, &block) ||
            (!block && allocate &&
             !ats_support_pool_add_block(reference, pool, allocate, MAX(size, slab_size), &block)))
            return 0;
        if (!block)
            return 1;
        const uint32 split[] = {pool, block, size};
        if (!cfp_private(reference, 0x3dac, split, NELEM(split), &size) || !cfp_get(block, &header))
            return 0;
    }
    uint32 next_header;
    if (size > UINT32_MAX - block || !cfp_get(block + size, &next_header) || !cfp_write(block, header | 1) ||
        !cfp_write(block + size, next_header | 2))
        return 0;
    *result = block + 4;
    return 1;
}

static int ats_support_pool_release(const ROMlib_carbon_reference* reference, uint32 pool, uint32 pointer)
{
    if (!pointer)
        return 1;
    const uint32 block = pointer - 4;
    uint32 header, following;
    if (pointer < 4 || !cfp_get(block, &header))
        return 0;
    const uint32 size = header & ~3u;
    if (size < 0x10 || size > UINT32_MAX - block || !cfp_get(block + size, &following))
        return 0;
    if (!cfp_write(block, header & ~1u) || !cfp_write(block + size, following & ~2u) ||
        !cfp_write(block + size - 4, size))
        return 0;

    const uint32 merge[] = {pool, block};
    uint32 merged, release;
    if (!cfp_private(reference, 0x407c, merge, NELEM(merge), &merged) || !merged || !cfp_get(pool + 0x14, &release))
        return 0;
    if (release) {
        uint32 merged_header, before, after;
        if (!cfp_get(merged, &merged_header) || !cfp_get(merged - 4, &before) ||
            !cfp_get(merged + (merged_header & ~3u), &after))
            return 0;
        if (!(merged_header & 2) && (int32)before < 0 && (int32)after < 0) {
            uint32 previous, next;
            const uint32 slab = merged - 0xc;
            if (!cfp_get(slab, &previous) || !cfp_get(slab + 4, &next) ||
                !cfp_write(previous ? previous + 4 : pool + 0x20, next) || (next && !cfp_write(next, previous)))
                return 0;
            const uint32 dispose[] = {slab, pool};
            return cfp_callback(release, dispose, NELEM(dispose), NULL);
        }
    }

    uint32 tail;
    return cfp_get(pool + 0xc, &tail) && cfp_write(merged + 4, pool + 4) && cfp_write(merged + 8, tail) &&
           cfp_write(tail + 4, merged) && cfp_write(pool + 0xc, merged);
}

static int carbon_ats_support___pool_alloc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_alloc", 0x3e94, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_pool_allocate(&reference, call->words[0], call->words[1], &call->words[0]);
}

static int carbon_ats_support___pool_free(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_free", 0x4158, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_support_pool_release(&reference, call->words[0], call->words[1]);
}

static int carbon_ats_support___pool_realloc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_support_allocator_reference("__pool_realloc", 0x445c, true, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 pool = call->words[0], pointer = call->words[1], bytes = call->words[2];
    call->words[0] = 0;
    if (!pointer)
        return ats_support_pool_allocate(&reference, pool, bytes, &call->words[0]);
    if (!bytes)
        return ats_support_pool_release(&reference, pool, pointer);
    if (bytes > UINT32_MAX - 11)
        return 1;

    uint32 current;
    const uint32 block = pointer - 4, size = MAX((bytes + 11) & ~7u, 0x10);
    if (pointer < 4 || !cfp_get(block, &current))
        return 0;
    current &= ~3u;
    if (size != current) {
        const uint32 resize[] = {pool, block, size};
        if (size < current) {
            if (!cfp_private(&reference, 0x3dac, resize, NELEM(resize), NULL))
                return 0;
        }
        else {
            if (!cfp_private(&reference, 0x43bc, resize, NELEM(resize), &current))
                return 0;
            if (current < size) {
                uint32 replacement;
                if (!ats_support_pool_allocate(&reference, pool, size - 4, &replacement))
                    return 0;
                if (!replacement)
                    return 1;
                if (current < 4 || !cfp_move(replacement, pointer, (current & ~3u) - 4)) {
                    ats_support_pool_release(&reference, pool, replacement);
                    return 0;
                }
                if (!ats_support_pool_release(&reference, pool, pointer))
                    return 0;
                call->words[0] = replacement;
                return 1;
            }
        }
    }
    call->words[0] = pointer;
    return 1;
}

#endif
