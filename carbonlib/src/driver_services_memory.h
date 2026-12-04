/*+===================================================================
  File:      driver_services_memory.h

  Summary:   Implements Driver Services page queries, cache modes, contiguous memory and I/O preparation.

  Classes:   None.

  Functions: Private PowerPC frame adapters for logical page state.

  Origin:    Mac OS 9 DriverServicesLib 'sfvr' -16401 and Universal
             Interfaces 3.4.2 DriverServices.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DRIVER_SERVICES_MEMORY_H
#define ROMAW_CARBON_DRIVER_SERVICES_MEMORY_H

enum {
    driver_page_shift = 12,
    driver_page_protected = 0x01,
    driver_page_privileged = 0x02,
    driver_page_referenced = 0x08,
    driver_page_locked = 0x10,
    driver_page_resident = 0x20,
    driver_page_write_through = 0x80,
    driver_page_copy_back = 0x100,
    driver_page_held = 0x200,
};

static bool driver_page_call(const ROMlib_carbon_reference* reference, uint32 selector, uint32 page, uint32* status)
{
    const uint32 arguments[] = {US_TO_SYN68K(reference->toc) + 0x4ac, 0x1ef31832, selector, page, 0, 0};
    return cfp_import(reference, 0x49e0, "InterfaceLib", "CallUniversalProc", arguments, NELEM(arguments), status);
}

static bool driver_vm_query_state(const ROMlib_carbon_reference* reference, bool* query_residency)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 slot;
    if (!cfp_get(toc - 0x20, &slot))
        return false;
    Byte* cached = driver_queue_memory(toc + 0x4b8, 1);
    Byte* supported = driver_queue_memory(slot, 1);
    if (!cached || !supported)
        return false;
    if (!*cached) {
        const Byte* vm_flag = driver_interrupt_read(0x15a, 2);
        if (!vm_flag)
            return false;
        *cached = vm_flag[0] || vm_flag[1];
        if (*cached) {
            uint32 response = 0, status;
            const uint32 gestalt[] = {TICK("vm  "), US_TO_SYN68K(&response)};
            if (!cfp_import(reference, 0x4a88, "InterfaceLib", "Gestalt", gestalt, NELEM(gestalt), &status))
                return false;
            if (!status) {
                Byte* mapping_supported = driver_queue_memory(toc + 0x4b0, 1);
                if (!mapping_supported)
                    return false;
                *mapping_supported = (CL(response) & 2) != 0;
                *supported = (CL(response) & 0x20) != 0;
            }
        }
    }
    *query_residency = *supported != 0;
    return true;
}

static bool driver_page_information(const ROMlib_carbon_reference* reference, uint32 number, bool query_residency,
                                    uint32* value)
{
    uint32 raw;
    if (!driver_page_call(reference, 0x13, number, &raw))
        return false;
    raw = (uint16)raw;
    if ((raw & 3) != 1) {
        *value = 0;
        return true;
    }

    uint32 attributes = driver_page_resident | driver_page_locked | driver_page_held;
    if (query_residency) {
        uint32 procedure, state;
        if (!cfp_get(0x570, &procedure))
            return false;
        const uint32 arguments[] = {procedure, 0x02671832, (uint32)-10, 0xa05c, number};
        if (!cfp_import(reference, 0x4aa0, "InterfaceLib", "CallOSTrapUniversalProc", arguments, NELEM(arguments),
                        &state))
            return false;
        attributes = driver_page_resident;
        if ((uint16)state)
            attributes |= driver_page_locked;
        if (state >> 16)
            attributes |= driver_page_held;
    }
    if (raw & 8)
        attributes |= driver_page_referenced;
    if (raw & 4)
        attributes |= raw & 0x80 ? driver_page_privileged : driver_page_protected;
    const unsigned cache = (raw >> 5) & 3;
    if (cache == 0)
        attributes |= driver_page_write_through;
    else if (cache == 1)
        attributes |= driver_page_copy_back;
    *value = attributes;
    return true;
}

static int carbon_driver_GetPageInformation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("GetPageInformation", 0x2c68, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 space = call->words[0], base = call->words[1], length = call->words[2];
    if ((space && space != UINT32_MAX) || call->words[3] > 1)
        return driver_interrupt_status(call, paramErr);
    const uint32 output_address = call->words[4];
    if (!output_address)
        return driver_interrupt_status(call, noErr);
    const uint32 first = base >> driver_page_shift, last = (base + length - 1) >> driver_page_shift;
    const uint32 count = last - first + 1;
    Byte* output = driver_queue_memory(output_address, first <= last ? 8 + 4 * count : 8);
    if (!output)
        return 0;
    driver_queue_write_link(output, 0);
    driver_queue_write_link(output + 4, count);

    bool query_residency;
    if (!driver_vm_query_state(&reference, &query_residency))
        return 0;
    for (uint32 page = first; page <= last; ++page) {
        uint32 attributes;
        if (!driver_page_information(&reference, page, query_residency, &attributes))
            return 0;
        driver_queue_write_link(output + 8 + 4 * (page - first), attributes);
    }
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_SetProcessorCacheMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("SetProcessorCacheMode", 0x2e94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 space = call->words[0], base = call->words[1], length = call->words[2], mode = call->words[3];
    if (space && space != UINT32_MAX)
        return driver_interrupt_status(call, paramErr);

    const uint32 first = base >> driver_page_shift, last = (base + length - 1) >> driver_page_shift;
    const uint32 selectors[] = {0x11, 0x12, 0x18, 0x11};
    if (mode < NELEM(selectors)) {
        for (uint32 page = first; page <= last; ++page) {
            if (!driver_page_call(&reference, selectors[mode], page, NULL))
                return 0;
        }
    }
    return driver_page_call(&reference, 0xe, 0, NULL) && driver_interrupt_status(call, noErr);
}

static bool driver_dispose_contiguous_base(const ROMlib_carbon_reference* reference, uint32 base)
{
    return cfp_import(reference, 0x49f8, "InterfaceLib", "DisposePtr", &base, 1, NULL);
}

static int carbon_driver_MemAllocatePhysicallyContiguous(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("MemAllocatePhysicallyContiguous", 0x2fdc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 size = call->words[0];
    const bool clear = (Byte)call->words[1] != 0;
    const uint64 reserve = (((uint64)size + 0xfff) & ~UINT64_C(0xfff)) + 0x1020;
    if (reserve > INT32_MAX)
        return driver_interrupt_status(call, 0);

    const uint32 allocation = reserve;
    uint32 previous = 0;
    for (unsigned attempt = 0; attempt < 2; ++attempt) {
        uint32 base;
        if (!cfp_import(&reference, clear ? 0x4a10 : 0x4a28, "InterfaceLib", clear ? "NewPtrSysClear" : "NewPtrSys",
                        &allocation, 1, &base))
            return 0;
        if (previous && !driver_dispose_contiguous_base(&reference, previous))
            return 0;
        if (!base)
            return driver_interrupt_status(call, 0);
        if (base > UINT32_MAX - 0x101f)
            return driver_dispose_contiguous_base(&reference, base) && driver_interrupt_status(call, 0);

        const uint32 address = (base + 0x101f) & ~UINT32_C(0xfff);
        Byte* header = driver_queue_memory(address - 0x20, 12);
        if (!header)
            return driver_dispose_contiguous_base(&reference, base) && driver_interrupt_status(call, 0);
        const uint32 lock[] = {address, size};
        uint32 status;
        if (!cfp_import(&reference, 0x4ab8, "InterfaceLib", "LockMemoryContiguous", lock, NELEM(lock), &status))
            return 0;
        if (status) {
            previous = base;
            continue;
        }
        driver_queue_write_link(header, base);
        driver_queue_write_link(header + 4, size);
        driver_queue_write_link(header + 8, TICK("midl"));
        const uint32 resize[] = {base, address - base + size};
        if (!cfp_import(&reference, 0x4ad0, "InterfaceLib", "SetPtrSize", resize, NELEM(resize), NULL))
            return 0;
        call->words[0] = address;
        return 1;
    }
    return driver_dispose_contiguous_base(&reference, previous) && driver_interrupt_status(call, 0);
}

static int carbon_driver_MemDeallocatePhysicallyContiguous(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("MemDeallocatePhysicallyContiguous", 0x312c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    const Byte* header = address >= 0x20 ? driver_interrupt_read(address - 0x20, 12) : NULL;
    if (!header || driver_queue_read_link(header + 8) != TICK("midl"))
        return driver_interrupt_status(call, paramErr);
    const uint32 base = driver_queue_read_link(header), size = driver_queue_read_link(header + 4);
    if (!base || base >= address || (address & 0xfff) || address > UINT32_MAX - size)
        return driver_interrupt_status(call, paramErr);
    const uint32 unlock[] = {address, size};
    return cfp_import(&reference, 0x4a58, "InterfaceLib", "UnlockMemory", unlock, NELEM(unlock), NULL) &&
           driver_dispose_contiguous_base(&reference, base) && driver_interrupt_status(call, noErr);
}

enum {
    driver_io_multiple_ranges = 1,
    driver_io_logical_ranges = 2,
    driver_io_minimal_mapping = 4,
    driver_io_more_transfers = 4,
    driver_io_state_done = 1,
    driver_io_record_size = 0x30,
    driver_io_range_size = 8,
};

typedef struct {
    uint32 address;
    uint32 count;
    const Byte* records;
} driver_io_ranges;

static bool driver_io_open_ranges(uint32 address, const Byte* table, driver_io_ranges* ranges)
{
    const uint32 options = driver_queue_read_link(table);
    ranges->address = address + 0x28;
    ranges->count = 1;
    if (options & driver_io_multiple_ranges) {
        ranges->count = driver_queue_read_link(table + 0x28);
        ranges->address = driver_queue_read_link(table + 0x2c);
    }
    if (!ranges->count || ranges->count > UINT32_MAX / driver_io_range_size)
        return false;
    ranges->records = driver_interrupt_read(ranges->address, ranges->count * driver_io_range_size);
    return ranges->records != NULL;
}

static uint32 driver_io_initial_range(const driver_io_ranges* ranges, uint32* offset)
{
    for (uint32 index = 0; index < ranges->count; ++index) {
        const uint32 size = driver_queue_read_link(ranges->records + index * driver_io_range_size + 4);
        if (*offset < size)
            return index;
        *offset -= size;
    }
    return ranges->count;
}

static int carbon_driver_PrepareMemoryForIO(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("PrepareMemoryForIO", 0x282c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    const Byte* source = driver_interrupt_read(address, driver_io_record_size);
    if (!source)
        return address ? 0 : driver_interrupt_status(call, paramErr);
    const uint32 options = driver_queue_read_link(source), space = driver_queue_read_link(source + 12);
    if (!(options & driver_io_logical_ranges) || (space && space != UINT32_MAX))
        return driver_interrupt_status(call, paramErr);

    const uint32 mapping_count = driver_queue_read_link(source + 0x1c);
    const uint32 logical = driver_queue_read_link(source + 0x20), physical = driver_queue_read_link(source + 0x24);
    const bool no_mappings = !physical && (!logical || (options & driver_io_minimal_mapping));
    if ((mapping_count == 0) != no_mappings)
        return driver_interrupt_status(call, paramErr);
    driver_io_ranges ranges;
    if (!driver_io_open_ranges(address, source, &ranges))
        return driver_interrupt_status(call, paramErr);
    uint32 offset = driver_queue_read_link(source + 0x14);
    const uint32 first = driver_io_initial_range(&ranges, &offset);
    if (first == ranges.count)
        return driver_interrupt_status(call, paramErr);

    Byte* output = driver_queue_memory(address, driver_io_record_size);
    if (!output)
        return 0;
    _Alignas(32) uint32 request[7] = {
        CL(options), CL(driver_queue_read_link(source + 0x10)), 0, CL(mapping_count), CL(logical), CL(physical), 0};
    Byte* incomplete = (Byte*)(request + 6);
    uint32 status = 0;
    for (uint32 index = first; index < ranges.count && !*incomplete; ++index) {
        if (!request[3] && driver_queue_read_link(source + 0x1c)) {
            *incomplete = 1;
            break;
        }
        const uint32 arguments[] = {ranges.address + index * driver_io_range_size, offset, US_TO_SYN68K(request),
                                    US_TO_SYN68K(incomplete)};
        if (!cfp_private(&reference, 0x265c, arguments, NELEM(arguments), &status))
            return 0;
        if (status) {
            if (index == first)
                return driver_interrupt_status(call, status);
            *incomplete = 1;
            break;
        }
        offset = 0;
    }
    driver_queue_write_link(output + 8, address);
    driver_queue_write_link(output + 4, *incomplete ? 0 : driver_io_state_done);
    driver_queue_write_link(output + 0x18, CL(request[2]));
    return driver_interrupt_status(call, noErr);
}

static int carbon_driver_CheckpointIO(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = driver_services_reference("CheckpointIO", 0x2a90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (call->words[1] & driver_io_more_transfers)
        return driver_interrupt_status(call, noErr);
    const uint32 address = call->words[0];
    const Byte* table = driver_interrupt_read(address, driver_io_record_size);
    if (!table || driver_queue_read_link(table + 8) != address)
        return driver_interrupt_status(call, paramErr);
    driver_io_ranges ranges;
    if (!driver_io_open_ranges(address, table, &ranges))
        return driver_interrupt_status(call, paramErr);
    uint32 offset = driver_queue_read_link(table + 0x14), remaining = driver_queue_read_link(table + 0x18);
    const uint32 first = driver_io_initial_range(&ranges, &offset);
    if (first == ranges.count)
        return driver_interrupt_status(call, paramErr);

    for (uint32 index = first; index < ranges.count && (index == first || remaining); ++index) {
        const Byte* range = ranges.records + index * driver_io_range_size;
        const uint32 base = driver_queue_read_link(range);
        const uint32 size = driver_queue_read_link(range + 4) - offset;
        const uint32 count = size < remaining ? size : remaining;
        const uint32 arguments[] = {base + offset, count};
        if (!cfp_import(&reference, 0x4a58, "InterfaceLib", "UnlockMemory", arguments, NELEM(arguments), NULL))
            return 0;
        remaining -= count;
        offset = 0;
    }
    return driver_interrupt_status(call, remaining ? paramErr : noErr);
}

#endif
