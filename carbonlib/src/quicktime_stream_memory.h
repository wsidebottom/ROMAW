#ifndef ROMAW_CARBON_QUICKTIME_STREAM_MEMORY_H
#define ROMAW_CARBON_QUICKTIME_STREAM_MEMORY_H

enum { qts_allocator_registry = 0x4a48, qts_tagged_handles = 0xc4, qts_unsupported_info = -0x1518 };

static int carbon_QTSMemAllocSetHints(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[0] == TICK("aloc")) {
        ROMlib_carbon_reference provider;
        const int mode = quicktime_stream_buffer_reference(call, "QTSMemAllocSetHints", 0x12808, &provider);
        if (mode != 1)
            return mode == 2;
        const uint32_t create = 0;
        uint32_t registry;
        if (!cfp_private(&provider, qts_allocator_registry, &create, 1, &registry))
            return 0;
        if (registry) {
            const uint8_t* options = ROMlib_carbon_try_guest_memory(call->words[1], 8, 0);
            uint8_t* data = ROMlib_carbon_try_guest_memory(registry, 8, 1);
            if (!options || !data)
                return 0;
            const uint32_t mask = quicktime_stream_read_word(options + 4);
            const uint32_t old = quicktime_stream_read_word(data + 4);
            const uint32_t value = quicktime_stream_read_word(options);
            quicktime_stream_write_word(data + 4, (old & ~mask) | (value & mask));
        }
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSMemAllocSetInfo(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = (uint32_t)(int32_t)qts_unsupported_info;
    return 1;
}

static int carbon_QTSMemAllocGetInfo(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[0] != TICK("mafm"))
        return carbon_QTSMemAllocSetInfo(call);
    uint8_t* info = ROMlib_carbon_try_guest_memory(call->words[1], 8, 1);
    if (!info)
        return 0;
    uint32_t bytes = FreeMem();
    if (!(quicktime_stream_read_word(info) & 2))
        bytes += C_TempFreeMem();
    quicktime_stream_write_word(info + 4, bytes);
    call->words[0] = 0;
    return 1;
}

static int quicktime_stream_tagged_handle(ROMlib_carbon_ppc_frame* call, bool set)
{
    const char* name = set ? "QTSSetTaggedHandle" : "QTSGetTaggedHandle";
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, name, set ? 0x4d90 : 0x4e30, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t arguments[] = {1, 0};
    uint32_t registry;
    if (!cfp_private(&provider, 0x45bc, arguments, NELEM(arguments), &registry))
        return 0;
    if (!registry) {
        call->words[0] = (uint32_t)(int32_t)memFullErr;
        return 1;
    }
    uint8_t* data = ROMlib_carbon_try_guest_memory(registry, qts_tagged_handles + 4, set);
    if (!data)
        return 0;
    uint8_t* slot = data + qts_tagged_handles;
    uint32_t address = quicktime_stream_read_word(slot);
    Handle handle = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
    if (address && !handle)
        return 0;
    const int32_t size = handle ? GetHandleSize(handle) : 0;
    if (size < 0 || size % 8)
        return 0;
    uint8_t* items = size ? (uint8_t*)STARH(handle) : NULL;
    if (size && !items)
        return 0;
    int32_t offset = 0;
    while (offset < size && quicktime_stream_read_word(items + offset) != call->words[0])
        offset += 8;

    OSErr status = noErr;
    if (!set) {
        if (!handle)
            status = memFullErr;
        else if (offset == size)
            status = paramErr;
        else {
            void* output = ROMlib_carbon_try_guest_memory(call->words[1], 4, 1);
            if (!output)
                return 0;
            quicktime_stream_write_word(output, quicktime_stream_read_word(items + offset + 4));
        }
    } else if (call->words[1]) {
        if (!handle) {
            ROMlib_carbon_ppc_frame allocation = *call;
            allocation.words[0] = 8;
            allocation.words[1] = allocation.words[2] = 0;
            if (!carbon_QTSNewHandle(&allocation))
                return 0;
            address = allocation.words[0];
            status = MemError();
            quicktime_stream_write_word(slot, address);
            handle = address ? ROMlib_carbon_try_guest_memory(address, 4, 0) : NULL;
            if (!handle && !status)
                status = memFullErr;
        } else if (offset == size) {
            if (size > INT32_MAX - 8)
                status = memFullErr;
            else {
                SetHandleSize(handle, size + 8);
                status = MemError();
            }
        }
        if (!status) {
            items = (uint8_t*)STARH(handle);
            quicktime_stream_write_word(items + offset + 4, call->words[1]);
            quicktime_stream_write_word(items + offset, call->words[0]);
        }
    } else if (offset < size) {
        if (size == 8) {
            DisposHandle(handle);
            quicktime_stream_write_word(slot, 0);
        } else {
            memmove(items + offset, items + offset + 8, size - offset - 8);
            SetHandleSize(handle, size - 8);
            status = MemError();
        }
    }
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSSetTaggedHandle(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_tagged_handle(call, true);
}

static int carbon_QTSGetTaggedHandle(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_tagged_handle(call, false);
}

#endif
