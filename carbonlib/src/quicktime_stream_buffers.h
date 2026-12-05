/*+===================================================================
  File:      quicktime_stream_buffers.h

  Summary:   QuickTime streaming message allocation, copying, and release.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_BUFFERS_H
#define ROMAW_CARBON_QUICKTIME_STREAM_BUFFERS_H

enum {
    qts_buffer_next = 8,
    qts_buffer_read = 12,
    qts_buffer_write = 16,
    qts_buffer_metadata = 24,
    qts_buffer_flags = 40,
    qts_buffer_backing = 44,
    qts_buffer_storage_flags = 48,
    qts_buffer_more_metadata = 56,
    qts_buffer_header_size = 88,
    qts_buffer_backing_size = 22,
    qts_backing_references = 8,
    qts_buffer_embedded = 1,
    qts_copy_data = 1,
    qts_flatten = 2,
};

static int quicktime_stream_buffer_reference(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                             ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, reference))
        return 0;
    if (reference->code_offset == entry && reference->code_size == qts_lookup_code_size &&
        reference->toc_offset == 0 && reference->toc_size == qts_lookup_toc_size)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static void quicktime_stream_release_storage(const ROMlib_carbon_reference* reference, uint32_t storage)
{
    const uint32_t arguments[] = {storage, 0};
    cfp_private(reference, 0x127e8, arguments, NELEM(arguments), NULL);
}

static int32_t quicktime_stream_allocate_buffer(const ROMlib_carbon_reference* reference, uint32_t bytes,
                                                uint32_t* result)
{
    const uint32_t header_size = qts_buffer_backing_size + qts_buffer_header_size;
    if (bytes > INT32_MAX - header_size)
        return memFullErr;
    const uint32_t arguments[] = {bytes + header_size, 0};
    uint32_t storage;
    if (!cfp_private(reference, 0x12780, arguments, NELEM(arguments), &storage))
        return memFullErr;
    if (!storage)
        return MemError() ? MemError() : memFullErr;

    uint8_t* backing = ROMlib_carbon_try_guest_memory(storage, header_size, 1);
    if (!backing || storage > UINT32_MAX - header_size - bytes) {
        quicktime_stream_release_storage(reference, storage);
        return memFullErr;
    }
    uint8_t* buffer = backing + qts_buffer_backing_size;
    const uint32_t data = storage + header_size;
    memset(backing, 0, header_size);
    quicktime_stream_write_word(backing, data);
    quicktime_stream_write_word(backing + 4, data + bytes);
    quicktime_stream_write_word(backing + qts_backing_references, 1);
    quicktime_stream_write_word(buffer + qts_buffer_read, data);
    quicktime_stream_write_word(buffer + qts_buffer_write, data);
    quicktime_stream_write_word(buffer + qts_buffer_backing, storage);
    quicktime_stream_write_word(buffer + qts_buffer_storage_flags, qts_buffer_embedded);
    *result = storage + qts_buffer_backing_size;
    return 0;
}

static int quicktime_stream_allocate_message(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                             bool direct)
{
    void* output = !direct && call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!direct && !output) {
        if (call->words[2])
            return quicktime_stream_fallback(name, call);
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &reference);
    if (mode != 1)
        return mode == 2;
    uint32_t buffer = 0;
    const int32_t error = quicktime_stream_allocate_buffer(&reference, call->words[0], &buffer);
    if (output && !error)
        quicktime_stream_write_word(output, buffer);
    call->words[0] = direct ? buffer : (uint32_t)error;
    return 1;
}

static int carbon_QTSNewStreamBuffer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_allocate_message(call, "QTSNewStreamBuffer", 0x134e8, false);
}

static int carbon_QTSAllocBuffer(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_allocate_message(call, "QTSAllocBuffer", 0x139dc, true);
}

static bool quicktime_stream_release_chain(const ROMlib_carbon_reference* reference, uint32_t node)
{
    while (node) {
        const uint8_t* message = ROMlib_carbon_try_guest_memory(node, qts_buffer_next + 4, 0);
        if (!message)
            return false;
        const uint32_t next = quicktime_stream_read_word(message + qts_buffer_next);
        if (!cfp_private(reference, 0x135f4, &node, 1, NULL))
            return false;
        node = next;
    }
    return true;
}

static bool quicktime_stream_validate_chain(uint32_t node, uint32_t* size)
{
    *size = 0;
    uint32_t checkpoint = node;
    size_t interval = 1, steps = 0;
    while (node) {
        const uint8_t* message = ROMlib_carbon_try_guest_memory(node, qts_buffer_header_size, 0);
        if (!message)
            return false;
        const uint32_t start = quicktime_stream_read_word(message + qts_buffer_read);
        const uint32_t end = quicktime_stream_read_word(message + qts_buffer_write);
        const uint32_t backing = quicktime_stream_read_word(message + qts_buffer_backing);
        if (!backing || !ROMlib_carbon_try_guest_memory(backing, qts_backing_references + 4, 0) ||
            end < start || end - start > INT32_MAX - *size)
            return false;
        *size += end - start;
        node = quicktime_stream_read_word(message + qts_buffer_next);
        if (node && node == checkpoint)
            return false;
        if (++steps == interval) {
            checkpoint = node;
            interval *= 2;
            steps = 0;
        }
    }
    return true;
}

static int carbon_QTSFreeMessage(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0])
        return 1;
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSFreeMessage", 0x135b8, &reference);
    if (mode != 1)
        return mode == 2;
    uint32_t size;
    return quicktime_stream_validate_chain(call->words[0], &size) &&
           quicktime_stream_release_chain(&reference, call->words[0]);
}

static int32_t quicktime_stream_duplicate_block(const ROMlib_carbon_reference* reference, const uint8_t* source,
                                                bool copy, uint32_t* result)
{
    if (copy) {
        const uint32_t start = quicktime_stream_read_word(source + qts_buffer_read);
        const uint32_t size = quicktime_stream_read_word(source + qts_buffer_write) - start;
        const void* data = size ? ROMlib_carbon_try_guest_memory(start, size, 0) : NULL;
        if (size && !data)
            return paramErr;

        const int32_t error = quicktime_stream_allocate_buffer(reference, size, result);
        if (error)
            return error;
        uint8_t* output = ROMlib_carbon_try_guest_memory(*result, qts_buffer_header_size + size, 1);
        if (!output)
            return memFullErr;
        if (size)
            memcpy(output + qts_buffer_header_size, data, size);
        quicktime_stream_write_word(output + qts_buffer_write, *result + qts_buffer_header_size + size);
        memcpy(output + qts_buffer_metadata, source + qts_buffer_metadata, qts_buffer_flags + 4 - qts_buffer_metadata);
        memcpy(output + qts_buffer_more_metadata, source + qts_buffer_more_metadata,
               qts_buffer_header_size - qts_buffer_more_metadata);
        return noErr;
    }

    const uint32_t base = quicktime_stream_read_word(source + qts_buffer_backing);
    uint8_t* backing = ROMlib_carbon_try_guest_memory(base, qts_backing_references + 4, 1);
    if (!backing)
        return paramErr;
    const uint32_t arguments[] = {qts_buffer_header_size, 0};
    if (!cfp_private(reference, 0x12780, arguments, NELEM(arguments), result) || !*result)
        return MemError() ? MemError() : memFullErr;

    uint8_t* output = ROMlib_carbon_try_guest_memory(*result, qts_buffer_header_size, 1);
    if (!output) {
        quicktime_stream_release_storage(reference, *result);
        *result = 0;
        return memFullErr;
    }
    memcpy(output, source, qts_buffer_header_size);
    memset(output, 0, qts_buffer_next + 4);
    const uint32_t flags = quicktime_stream_read_word(output + qts_buffer_storage_flags);
    quicktime_stream_write_word(output + qts_buffer_storage_flags, flags & ~qts_buffer_embedded);
    const uint32_t count = quicktime_stream_read_word(backing + qts_backing_references);
    quicktime_stream_write_word(backing + qts_backing_references, count + 1);
    return noErr;
}

static int32_t quicktime_stream_flatten_chain(const ROMlib_carbon_reference* reference, uint32_t node,
                                              uint32_t size, uint32_t* result)
{
    const int32_t error = quicktime_stream_allocate_buffer(reference, size, result);
    if (error)
        return error;
    uint8_t* output = ROMlib_carbon_try_guest_memory(*result, qts_buffer_header_size + size, 1);
    if (!output)
        return memFullErr;

    uint32_t used = 0;
    while (node) {
        const uint8_t* source = ROMlib_carbon_try_guest_memory(node, qts_buffer_header_size, 0);
        if (!source)
            return paramErr;
        const uint32_t start = quicktime_stream_read_word(source + qts_buffer_read);
        const uint32_t count = quicktime_stream_read_word(source + qts_buffer_write) - start;
        const void* data = count ? ROMlib_carbon_try_guest_memory(start, count, 0) : NULL;
        if (count > size - used || (count && !data))
            return paramErr;
        if (count)
            memcpy(output + qts_buffer_header_size + used, data, count);
        used += count;
        node = quicktime_stream_read_word(source + qts_buffer_next);
    }
    quicktime_stream_write_word(output + qts_buffer_write, *result + qts_buffer_header_size + used);
    return noErr;
}

static int quicktime_stream_duplicate(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                     uint32_t flags, bool direct)
{
    void* output = !direct && call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!direct && !output) {
        if (call->words[2])
            return quicktime_stream_fallback(name, call);
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint32_t node = call->words[0];
    if (!node) {
        call->words[0] = !direct && (flags & qts_flatten) ? (uint32_t)(int32_t)paramErr : 0;
        return 1;
    }
    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, name, entry, &reference);
    if (mode != 1)
        return mode == 2;

    uint32_t size, first = 0;
    int32_t error = paramErr;
    if (quicktime_stream_validate_chain(node, &size)) {
        const uint8_t* initial = ROMlib_carbon_try_guest_memory(node, qts_buffer_header_size, 0);
        if ((flags & qts_flatten) && quicktime_stream_read_word(initial + qts_buffer_next))
            error = quicktime_stream_flatten_chain(&reference, node, size, &first);
        else {
            uint32_t tail = 0;
            error = noErr;
            while (node && !error) {
                const uint8_t* source = ROMlib_carbon_try_guest_memory(node, qts_buffer_header_size, 0);
                uint32_t copy = 0;
                if (!source) {
                    error = paramErr;
                    break;
                }
                error = quicktime_stream_duplicate_block(&reference, source, (flags & qts_copy_data) != 0, &copy);
                if (!error && tail) {
                    uint8_t* previous = ROMlib_carbon_try_guest_memory(tail, qts_buffer_header_size, 1);
                    if (previous)
                        quicktime_stream_write_word(previous + qts_buffer_next, copy);
                    else
                        error = paramErr;
                }
                if (error && copy)
                    quicktime_stream_release_chain(&reference, copy);
                if (!error && !first)
                    first = copy;
                tail = copy;
                node = quicktime_stream_read_word(source + qts_buffer_next);
            }
        }
    }

    if (error && first) {
        if (!quicktime_stream_release_chain(&reference, first))
            return 0;
        first = 0;
    }
    if (output)
        quicktime_stream_write_word(output, first);
    call->words[0] = direct ? first : (uint32_t)error;
    return 1;
}

static int carbon_QTSDuplicateMessage(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_duplicate(call, "QTSDuplicateMessage", 0x13698, call->words[1], false);
}

static int carbon_QTSDupMessage(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_duplicate(call, "QTSDupMessage", 0x13a10, 0, true);
}

static int carbon_QTSCopyMessage(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_duplicate(call, "QTSCopyMessage", 0x13a44, qts_copy_data, true);
}

static int carbon_QTSFlattenMessage(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_duplicate(call, "QTSFlattenMessage", 0x13a78, qts_copy_data | qts_flatten, true);
}


static int carbon_QTSAllocMemPtr(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t requested = call->words[0], flags = call->words[1];
    if (requested > INT32_MAX - 0x217) {
        call->words[0] = 0;
        return 1;
    }

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSAllocMemPtr", 0x12780, &reference);
    if (mode != 1)
        return mode == 2;

    const uint32_t create = 1;
    uint32_t pool;
    if (!cfp_private(&reference, 0x4a48, &create, 1, &pool))
        return 0;
    uint32_t pointer = 0;
    if (pool) {
        const bool large = requested > 1000;
        const uint32_t capacity = large ? ((requested + 0x217) & ~UINT32_C(0x1ff)) - 24 :
                                 requested <= 40 ? 40 : requested <= 232 ? 232 : requested <= 488 ? 488 : 1000;
        const uint32_t pooled[] = {pool, capacity, large ? 1 : 2, requested, flags};
        if (!(flags & 0x01010000) && !cfp_private(&reference, 0x12a20, pooled, NELEM(pooled), &pointer))
            return 0;
        if (!pointer) {
            const uint32_t fresh[] = {pool, capacity, requested, flags};
            if (!cfp_private(&reference, 0x12bf4, fresh, NELEM(fresh), &pointer))
                return 0;
        }
    }
    call->words[0] = pointer;
    return 1;
}

static int carbon_QTSReleaseMemPtr(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t pointer = call->words[0];
    if (!pointer)
        return 1;

    ROMlib_carbon_reference reference;
    const int mode = quicktime_stream_buffer_reference(call, "QTSReleaseMemPtr", 0x127e8, &reference);
    if (mode != 1)
        return mode == 2;
    const uint32_t header = pointer >= 24 ? pointer - 24 : 0;
    const uint8_t* storage = header ? ROMlib_carbon_try_guest_memory(header, 24, 0) : NULL;
    if (!storage)
        return quicktime_stream_fallback("QTSReleaseMemPtr", call);
    const uint32_t owner = quicktime_stream_read_word(storage);
    if (!owner)
        return 1;
    const uint32_t arguments[] = {owner, pointer, call->words[1]};
    return cfp_private(&reference, 0x1324c, arguments, NELEM(arguments), NULL);
}

#endif
