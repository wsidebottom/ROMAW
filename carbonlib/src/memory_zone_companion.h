/*+===================================================================
  File:      memory_zone_companion.h

  Summary:   Pageable heap growth and free-block release.

  Origin:    System 9 MemoryMgr fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MEMORY_ZONE_COMPANION_H
#define ROMAW_CARBON_MEMORY_ZONE_COMPANION_H

static int carbon_memory_zone_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                        ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MemoryMgr", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xc9a8 && reference->toc &&
        reference->toc_offset == 0xc0 && reference->toc_size == 0x2ec)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_memory_zone__PageableSysZoneGZProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__PageableSysZoneGZProc", 0x1160, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 rounded = (call->words[0] + 0xfffffu) & 0xfff00000u;
    const uint32 mapping[] = {UINT32_MAX, rounded};
    uint32 status;
    if (!cfp_import(&reference, 0xc900, "PrivateInterfaceLib", "VM_GrowFileMapping", mapping, NELEM(mapping), &status))
        return 0;
    if (status) {
        call->words[0] = 0;
        return 1;
    }

    const uint32 selector = 0xa0a4;
    uint32 zone, base;
    if (!cfp_private(&reference, 0xc540, &selector, 1, &zone) || !zone || !cfp_get(zone, &base))
        return 0;
    const uint32 growth = rounded - 0x20;
    const uint32 extend[] = {base + growth, zone};
    if (!cfp_private(&reference, 0x6704, extend, NELEM(extend), NULL))
        return 0;
    call->words[0] = growth;
    return 1;
}

static int carbon_memory_zone__ReleaseZonesFreeBlocks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ReleaseZonesFreeBlocks", 0x1184, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 zone = call->words[1];
    Byte enabled;
    if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0x2e8, &enabled))
        return 0;
    if (!enabled)
        return 1;
    uint32 flags, block;
    if (!zone || !cfp_get(zone + 0x1c, &flags))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (((flags >> 8) & 0xffu) != 3)
        return 1;
    if (!cfp_get(zone + 0x54, &block))
        return 0;

    const uint32 sentinel = zone + 0x48;
    const uint32 release_limit = 0x100000;
    const uint32 resident_pages = 0x10000000;
    uint32 released = 0;
    while (block != sentinel && released < release_limit) {
        if (!block || !cfp_get(block + 4, &flags))
            return 0;
        if (flags & resident_pages) {
            uint32 size;
            if (!cfp_get(block + 8, &size))
                return 0;
            if (size >= 0x2024) {
                uint32 resume;
                if (!cfp_get(zone + 0x74, &resume))
                    return 0;
                const uint32 start = block + 0x20, end = block + size - 4;
                const uint32 first = start <= resume && resume < end ? resume : start;
                const uint32 length = MIN(end - first, release_limit - released);
                const uint32 range[] = {first, length};
                if (!cfp_import(&reference, 0xc6f0, "PrivateInterfaceLib", "VM_ReleaseMemory", range, NELEM(range),
                                NULL))
                    return 0;
                released += length;
                const uint32 next = first + length;
                if (next < end) {
                    if (!cfp_write(zone + 0x74, MAX(start, next & 0xffffe000u)))
                        return 0;
                }
                else if (!cfp_write(zone + 0x74, next) || !cfp_get(block + 4, &flags) ||
                         !cfp_write(block + 4, flags & ~resident_pages)) {
                    return 0;
                }
            }
            else if (!cfp_write(block + 4, flags & ~resident_pages)) {
                return 0;
            }
        }
        if (!cfp_get(block + 0xc, &block))
            return 0;
    }
    return 1;
}

static int carbon_memory_zone_set_emulator_status(const ROMlib_carbon_reference* reference, int16 status)
{
    const uint32 args[] = {0, (uint32)status};
    return cfp_import(reference, 0xc6d8, "PrivateInterfaceLib", "SetEmulatorRegister", args, NELEM(args), NULL);
}

static int carbon_memory_zone_compatibility(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool write)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[1];
    uint16 value = 0, error;
    if (!zone || !toolbox_utils_read_half(0x220, &error) || !ROMlib_carbon_try_guest_memory(zone + 0x1c, 2, write))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (write ? !toolbox_utils_write_half(zone + 0x1c, call->words[2]) : !toolbox_utils_read_half(zone + 0x1c, &value))
        return 0;
    if (!carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = value;
    return 1;
}

static int carbon_memory_zone__SetZoneCompatibilityFlags(ROMlib_carbon_ppc_frame* call)
{
    return carbon_memory_zone_compatibility(call, "__SetZoneCompatibilityFlags", 0xe6c, true);
}

static int carbon_memory_zone__GetZoneCompatibilityFlags(ROMlib_carbon_ppc_frame* call)
{
    return carbon_memory_zone_compatibility(call, "__GetZoneCompatibilityFlags", 0xeb8, false);
}

static int carbon_memory_zone__RegisterDisposeProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__RegisterDisposeProc", 0xf00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[2];
    if (!zone || !ROMlib_carbon_try_guest_memory(zone + 0x44, 4, 1))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = 0;
    return cfp_write(zone + 0x44, call->words[1]);
}

static int carbon_memory_zone__GetNextBlockInHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__GetNextBlockInHeap", 0xdd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 pointer = call->words[1], zone = call->words[2];
    uint32 block, limit, size, flags;
    uint16 error;
    if (!zone || !cfp_get(zone + 0x40, &limit) || !limit || (!pointer && !cfp_get(zone + 0x18, &block)) ||
        !toolbox_utils_read_half(0x220, &error))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (pointer)
        block = pointer - 0x10;
    uint32 result = 0;
    for (;;) {
        if (!block || !cfp_get(block + 8, &size) || !size || block >= limit || size > limit - block)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        block += size;
        if (block == limit)
            break;
        if (!cfp_get(block + 4, &flags))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if ((flags & 0x40010000u) != 0x40010000u) {
            result = block + 0x10;
            error = 0;
            if (!toolbox_utils_write_half(0x220, error))
                return 0;
            break;
        }
    }
    if (!carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = result;
    return 1;
}

static int carbon_memory_zone__ExtendSystemZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ExtendSystemZone", 0xc0c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 zone, limit;
    if (!cfp_get(0x2a6, &zone) || !zone || !cfp_get(zone + 0x40, &limit))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 increment = MAX(0x20u, (call->words[1] + 0xf) & ~0xfu);
    const uint32 args[] = {limit + increment, zone};
    return cfp_private(&reference, 0x6704, args, NELEM(args), &call->words[0]);
}

static int carbon_memory_zone_high_result(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                          uint32 handle, int16 error)
{
    if (!toolbox_utils_write_half(0x220, error) || !carbon_memory_zone_set_emulator_status(reference, error))
        return 0;
    call->words[0] = handle;
    return 1;
}

static int carbon_memory_zone__NewHandleHi(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__NewHandleHi", 0xd94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 options = (uint16)call->words[0], size = call->words[1];
    uint32 zone, zone_flags, master, status;
    if (!cfp_get(options & 0x400 ? 0x2a6 : 0x118, &zone) || !zone || !cfp_get(zone + 0x1c, &zone_flags))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (((zone_flags >> 8) & 0xff) != 3)
        return carbon_memory_zone_high_result(&reference, call, 0, -113);
    if ((int32)size < 0)
        return carbon_memory_zone_high_result(&reference, call, 0, -116);
    if (!cfp_get(zone + 8, &master))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!master) {
        if (!cfp_private(&reference, 0x9a4c, &zone, 1, &status))
            return 0;
        if (status)
            return carbon_memory_zone_high_result(&reference, call, 0, -108);
    }

    const uint32 allocated = MAX(0x20u, (size + 0x1f) & ~0xfu);
    const uint32 find[] = {allocated, 4, zone};
    uint32 block_address;
    if (!cfp_private(&reference, 0x8f78, find, NELEM(find), &block_address))
        return 0;
    if (!block_address)
        return carbon_memory_zone_high_result(&reference, call, 0, -108);

    const uint32 payload = block_address + 0x10;
    if (size >= 0x2000) {
        Byte pageable;
        const uint32 release[] = {payload, allocated};
        if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0x2e8, &pageable) ||
            (pageable &&
             !cfp_import(&reference, 0xc6f0, "PrivateInterfaceLib", "VM_ReleaseMemory", release, NELEM(release), NULL)))
            return 0;
    }
    uint32 next, extent;
    if (!cfp_get(zone + 8, &master) || !master || !cfp_get(master, &next) || !cfp_write(zone + 8, next) ||
        !cfp_write(master, payload) || !cfp_get(block_address + 8, &extent) ||
        !cfp_write(block_address + 0x0c, master - zone) ||
        !cfp_write(block_address + 4, extent - size + 0xab000000u - 0x0c))
        return 0;
    const uint32 clear[] = {payload, allocated - 0x10};
    if ((options & 0x200) && !cfp_private(&reference, 0xbb78, clear, NELEM(clear), NULL))
        return 0;
    return carbon_memory_zone_high_result(&reference, call, master, 0);
}

static bool carbon_memory_zone_observer_table(uint32* handle, uint32* table, uint32* count)
{
    return cfp_get(0x1e0c, handle) && *handle && cfp_get(*handle, table) && *table && cfp_get(*table, count) &&
           *table <= UINT32_MAX - 10 && *count <= (UINT32_MAX - *table - 10) / 10 &&
           ROMlib_carbon_try_guest_memory(*table, 10 + 10u * *count, 0);
}

static int carbon_memory_zone__RegisterHandleTrashNotification(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__RegisterHandleTrashNotification", 0x97c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 handle, table, count, target, owner;
    uint16 priority;
    const uint32 notification = call->words[1];
    if (!notification || !carbon_memory_zone_observer_table(&handle, &table, &count) ||
        !cfp_get(notification, &owner) || !toolbox_utils_read_half(notification + 4, &priority) ||
        !cfp_get(notification + 6, &target))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 index = 1;
    for (; index <= count; ++index) {
        const uint32 row = table + 10 * index;
        uint32 observer;
        uint16 order;
        if (!cfp_get(row, &observer) || !toolbox_utils_read_half(row + 8, &order))
            return 0;
        if (observer == target) {
            uint16 owners;
            if (!toolbox_utils_read_half(row + 6, &owners) || !toolbox_utils_write_half(row + 6, owners + 1))
                return 0;
            call->words[0] = 0;
            return 1;
        }
        if ((int16)order > (int16)priority)
            break;
    }

    _Alignas(16) Byte record[10] = {0};
    const uint32 location = US_TO_SYN68K(record);
    if (!cfp_write(location, target) || !toolbox_utils_write_half(location + 6, 1) ||
        !toolbox_utils_write_half(location + 8, priority))
        return 0;
    record[4] = owner == 0;
    const uint32 insert[] = {handle, 10 * index, 0, 0, location, 10};
    uint16 status;
    if (!cfp_import(&reference, 0xc738, "InterfaceLib", "Munger", insert, NELEM(insert), NULL) ||
        !toolbox_utils_read_half(0x220, &status))
        return 0;
    if (!status && (!cfp_get(handle, &table) || !table || !cfp_get(table, &count) || !cfp_write(table, count + 1)))
        return 0;
    call->words[0] = (int16)status;
    return 1;
}

static int carbon_memory_zone__UnregisterHandleTrashNotification(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        carbon_memory_zone_reference("__UnregisterHandleTrashNotification", 0x9a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 handle, table, count;
    if (!carbon_memory_zone_observer_table(&handle, &table, &count))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    for (uint32 index = 1; index <= count; ++index) {
        const uint32 row = table + 10 * index;
        uint32 target;
        if (!cfp_get(row, &target))
            return 0;
        if (target != call->words[1])
            continue;
        uint16 owners;
        if (!toolbox_utils_read_half(row + 6, &owners) || !toolbox_utils_write_half(row + 6, --owners))
            return 0;
        if (!owners) {
            const uint32 remove_args[] = {handle, 10 * index, 0, 10, UINT32_MAX, 0};
            if (!cfp_import(&reference, 0xc738, "InterfaceLib", "Munger", remove_args, NELEM(remove_args), NULL) ||
                !cfp_get(handle, &table) || !table || !cfp_get(table, &count) || !cfp_write(table, count - 1))
                return 0;
        }
        call->words[0] = 0;
        return 1;
    }
    call->words[0] = (uint32)-50;
    return 1;
}

static int carbon_memory_zone__TrashProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__TrashProcess", 0xa28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(16) uint32 current[2] = {0};
    uint32 process = call->words[1], status;
    if (!process) {
        process = US_TO_SYN68K(current);
        if (!cfp_import(&reference, 0xc768, "InterfaceLib", "GetCurrentProcess", &process, 1, &status))
            return 0;
        if (status) {
            call->words[0] = status;
            return 1;
        }
    }

    _Alignas(16) uint32 information[0x3c / sizeof(uint32)] = {0};
    information[0] = CL(0x3c);
    const uint32 args[] = {process, US_TO_SYN68K(information)};
    if (!cfp_import(&reference, 0xc780, "InterfaceLib", "GetProcessInformation", args, NELEM(args), &status))
        return 0;
    if (!status) {
        const uint32 base = CL(information[7]), extent = CL(information[8]);
        const uint32 trash[] = {base, base + extent};
        if (!cfp_import(&reference, 0xc750, "PrivateInterfaceLib", "TrashMemoryArea", trash, NELEM(trash), &status))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

static int carbon_memory_zone__DisposeZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__DisposeZone", 0xe24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[1];
    uint32 first, limit;
    if (!zone || !cfp_get(zone + 0x18, &first) || !cfp_get(zone + 0x40, &limit))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32 header = zone - 0x10;
    uint32 owner, valid;
    if (!cfp_private(&reference, 0x58a8, &header, 1, &owner))
        return 0;
    if (owner) {
        const uint32 lookup[] = {header, owner};
        uint32 flags;
        if (!cfp_private(&reference, 0x5904, lookup, NELEM(lookup), &valid) ||
            (valid && (!cfp_get(header + 4, &flags) || !cfp_write(header + 4, flags & ~0x20000u))))
            return 0;
    }
    const uint32 range[] = {first, limit};
    return cfp_private(&reference, 0x5d30, range, NELEM(range), NULL) &&
           carbon_memory_zone_high_result(&reference, call, 0, 0);
}

static int carbon_memory_zone_notify_range(const ROMlib_carbon_reference* reference, uint32 start, uint32 end)
{
    uint32 handle, table, count;
    if (!carbon_memory_zone_observer_table(&handle, &table, &count))
        return 0;
    uint32 index = 1;
    while (index <= count) {
        uint32 row = table + 10 * index, observer;
        uint16 owners;
        if (!cfp_get(row, &observer) || !toolbox_utils_read_half(row + 6, &owners) ||
            !toolbox_utils_write_half(row + 6, owners + 1))
            return 0;
        const uint32 callback[] = {observer, 0x3c0, start, end};
        if (!cfp_import(reference, 0xc720, "InterfaceLib", "CallUniversalProc", callback, NELEM(callback), NULL))
            return 0;

        uint32 active_handle, current_count;
        if (!carbon_memory_zone_observer_table(&active_handle, &table, &current_count) || active_handle != handle)
            return 0;
        row = table + 10 * index;
        if (index <= current_count && !toolbox_utils_read_half(row + 6, &owners))
            return 0;
        if (index <= current_count && owners > 1) {
            if (!toolbox_utils_write_half(row + 6, owners - 1))
                return 0;
        }
        else {
            for (uint32 candidate = 1; candidate <= current_count; ++candidate) {
                uint32 target;
                row = table + 10 * candidate;
                if (!cfp_get(row, &target))
                    return 0;
                if (target != observer)
                    continue;
                if (!toolbox_utils_read_half(row + 6, &owners) || !toolbox_utils_write_half(row + 6, --owners))
                    return 0;
                if (!owners) {
                    const uint32 remove_args[] = {handle, 10 * candidate, 0, 10, UINT32_MAX, 0};
                    if (!cfp_import(reference, 0xc738, "InterfaceLib", "Munger", remove_args, NELEM(remove_args), NULL) ||
                        !cfp_get(handle, &table) || !table || !cfp_get(table, &current_count) ||
                        !cfp_write(table, --current_count))
                        return 0;
                }
                break;
            }
        }
        if (current_count > count || count - current_count >= index + 1)
            index = 1;
        else
            index += 1 - (count - current_count);
        count = current_count;
    }
    return 1;
}

static int carbon_memory_zone__TrashMemoryArea(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__TrashMemoryArea", 0x9fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 handle, table, count;
    if (!carbon_memory_zone_observer_table(&handle, &table, &count))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return carbon_memory_zone_notify_range(&reference, call->words[1], call->words[2]);
}

static int carbon_memory_zone__TrashZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__TrashZone", 0x9d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 upper, handle, table, count;
    const uint32 zone = call->words[1];
    if (!zone || !cfp_get(zone, &upper) || !carbon_memory_zone_observer_table(&handle, &table, &count))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return carbon_memory_zone_notify_range(&reference, zone, upper);
}

static int carbon_memory_zone__StraddleBlockSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__StraddleBlockSize", 0xc60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 result = call->words[1];
    uint32 input[5];
    if (!result || !ROMlib_carbon_try_guest_memory(result, sizeof(input), 0))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    for (unsigned i = 0; i < NELEM(input); ++i) {
        if (!cfp_get(result + 4 * i, &input[i]))
            return 0;
    }
    const uint32 query[] = {input[2], input[1]};
    uint32 high, low, expansion, reserve;
    if (!cfp_get(0x2b6, &expansion) || !expansion || !cfp_get(expansion + 0x1ae, &reserve))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_import(&reference, 0xc8a0, "PrivateInterfaceLib", "GetSystemHiFreeBytes", NULL, 0, &high) ||
        (input[3] && !cfp_write(input[3], high)) ||
        !cfp_import(&reference, 0xc858, "PrivateInterfaceLib", "GetProcessMgrLoFreeBytes", query, NELEM(query), &low) ||
        !cfp_write(input[4], low))
        return 0;
    uint16 error;
    if (!toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    const uint32 total = low + high;
    call->words[0] = total < reserve ? 0 : total - reserve;
    return 1;
}

static int carbon_memory_zone__GetProcessMgrLoFreeBytes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__GetProcessMgrLoFreeBytes", 0xd04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 system, zone, first, size, limit, target = 0;
    const uint32 handle = call->words[1], contains = call->words[2];
    if (!cfp_get(0x2a6, &system) || !system || !cfp_get(system + 0x20, &zone) || !zone ||
        !cfp_get(zone + 0x18, &first) || !first || !cfp_get(first + 8, &size) || !cfp_get(zone + 0x40, &limit) ||
        !limit || (handle && (!contains || !cfp_get(handle, &target))))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (handle)
        target -= 0x10;
    bool matches = false;
    uint32 free_bytes = 0;
    for (uint32 block = first + size; block < limit; block += size) {
        uint32 flags;
        if (!cfp_get(block + 4, &flags) || !cfp_get(block + 8, &size) || !size || size > limit - block)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        matches |= block == target;
        if (!(flags & 0xef000000u)) {
            free_bytes += size;
            continue;
        }
        if (!(flags & 0x80000000u) || (flags & 0x00800000u))
            break;
        if (flags & 0x00400000u)
            free_bytes += size;
    }
    if (handle) {
        Byte* found = ROMlib_carbon_try_guest_memory(contains, 1, 1);
        if (!found)
            return 0;
        *found = matches;
    }
    uint16 error;
    if (!toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = free_bytes;
    return 1;
}

static int carbon_memory_zone__ShrinkSysHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ShrinkSysHeap", 0xb4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 system, expansion, reserve, flags;
    if (!cfp_get(0x2a6, &system) || !system || !cfp_get(system + 0x14, &flags) || !cfp_get(0x2b6, &expansion) ||
        !expansion || !cfp_get(expansion + 0x1ae, &reserve))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 released = call->words[1] < 0x20 ? 0x20 : (call->words[1] + 0xf) & ~0xfu;
    if (released + reserve >= 0x80000000u || released + reserve < released)
        return carbon_memory_zone_high_result(&reference, call, 0, (int16)CW(MemErr));
    if (!cfp_write(system + 0x14, flags & ~0x800u))
        return 0;
    const uint32 request[] = {(released + reserve + 0xf) & ~0xfu, 0x60002, system};
    uint32 available;
    bool ok = cfp_private(&reference, 0x8984, request, NELEM(request), &available);
    if (ok && available) {
        const uint32 shrink[] = {released, system};
        ok = cfp_private(&reference, 0x98f0, shrink, NELEM(shrink), NULL);
    }
    else {
        released = 0;
    }
    uint32 current_flags;
    if (!cfp_get(system + 0x14, &current_flags) ||
        !cfp_write(system + 0x14, (current_flags & ~0x800u) | (flags & 0x800u)) || !ok)
        return 0;
    uint16 error;
    if (!toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = released;
    return 1;
}

static int carbon_memory_zone__ShrinkProcessMgrZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ShrinkProcessMgrZone", 0xbc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[2], request = call->words[1];
    uint32 old_base, grow_zone;
    if (!request) {
        uint16 error;
        if (!toolbox_utils_read_half(0x220, &error) ||
            !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
            return 0;
        call->words[0] = 0;
        return 1;
    }
    if (!zone || !cfp_get(zone + 0x18, &old_base) || !old_base || old_base < 0x30 || !cfp_get(zone + 0x10, &grow_zone))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 amount = request < 0x20 ? 0x20 : (request + 0xf) & ~0xfu;
    const uint32 locate[] = {old_base, amount + 0x20, zone};
    uint32 found;
    if (!cfp_write(zone + 0x10, 0))
        return 0;
    const bool found_block = cfp_private(&reference, 0x9d4c, locate, NELEM(locate), &found);
    if (!cfp_write(zone + 0x10, grow_zone) || !found_block)
        return 0;

    if (found) {
        uint32 original_extent, free_block;
        const uint32 base = found + amount;
        const uint32 initialize[] = {base, 0, zone};
        const uint32 free_block_args[] = {base, zone};
        const uint32 relocate[] = {old_base - 0x30, base - 0x30, 0x30};
        if (!cfp_get(found + 8, &original_extent) || !cfp_write(base, 0) ||
            !cfp_write(base + 8, original_extent - amount) ||
            !cfp_private(&reference, 0x98d4, initialize, NELEM(initialize), NULL) ||
            !cfp_write(found + original_extent, base) || !cfp_write(zone + 0x18, base) ||
            !cfp_private(&reference, 0x5e74, free_block_args, NELEM(free_block_args), &free_block) ||
            !cfp_write(zone + 0x2c, free_block) ||
            !cfp_import(&reference, 0xc828, "InterfaceLib", "BlockMove", relocate, NELEM(relocate), NULL))
            return 0;
    }
    uint16 error;
    if (!toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = found ? amount : 0;
    return 1;
}

static int carbon_memory_zone__LowerProcessMgrZoneBottom(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__LowerProcessMgrZoneBottom", 0xb94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[2], amount = (call->words[1] + 0xf) & ~0xfu;
    uint32 base;
    if (!zone || !cfp_get(zone + 0x18, &base) || base < 0x30 || amount > base - 0x30)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 new_base = base - amount;
    const uint32 move[] = {base - 0x30, new_base - 0x30, 0x30};
    const uint32 initialize[] = {new_base, 0, zone};
    if (!cfp_import(&reference, 0xc828, "InterfaceLib", "BlockMove", move, NELEM(move), NULL) ||
        !cfp_write(new_base, 0) || !cfp_write(new_base + 8, 0x20) ||
        !cfp_private(&reference, 0x98d4, initialize, NELEM(initialize), NULL) || !cfp_write(zone + 0x18, new_base))
        return 0;
    uint32 new_extent, old_extent;
    if (!cfp_get(new_base + 8, &new_extent) || !cfp_get(base + 8, &old_extent))
        return 0;
    const uint32 free_block = new_base + new_extent;
    const uint32 trim[] = {free_block, zone};
    if (!cfp_write(zone + 0x2c, free_block) || !cfp_write(free_block, new_base) ||
        !cfp_write(free_block + 8, old_extent + amount - new_extent) || !cfp_write(base + old_extent, free_block) ||
        !cfp_private(&reference, 0x5f34, trim, NELEM(trim), NULL))
        return 0;

    _Alignas(16) uint32 flags = 0;
    const uint32 query[] = {TICK("vm  "), US_TO_SYN68K(&flags)};
    uint32 status;
    if (!cfp_import(&reference, 0xc708, "InterfaceLib", "Gestalt", query, NELEM(query), &status))
        return 0;
    if (!status && (CL(flags) & 1) &&
        !cfp_import(&reference, 0xc840, "PrivateInterfaceLib", "VM_HoldSystemHeap", NULL, 0, &status))
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_memory_zone__ReclaimSpaceIfSysHeapLow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ReclaimSpaceIfSysHeapLow", 0xc34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle_pointer = call->words[1], process_zone = call->words[2];
    uint32 expansion, reserve, available;
    if (!cfp_get(0x2b6, &expansion) || !expansion || !cfp_get(expansion + 0x1ae, &reserve))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 query[] = {0, 0};
    if (!cfp_import(&reference, 0xc858, "PrivateInterfaceLib", "GetProcessMgrLoFreeBytes", query, NELEM(query),
                    &available))
        return 0;
    call->words[0] = available;
    if ((int32)available >= (int32)reserve)
        return 1;

    uint32 handle;
    if (!handle_pointer || !cfp_get(handle_pointer, &handle))
        return 0;
    _Alignas(16) uint32 measured[3] = {0};
    const uint32 address = US_TO_SYN68K(measured);
    const uint32 measure[] = {address, address + 4, handle, address + 8, process_zone};
    uint32 status;
    if (!cfp_import(&reference, 0xc870, "PrivateInterfaceLib", "StraddleBlockSize", measure, NELEM(measure), &status))
        return 0;
    call->words[0] = status;
    if (status || !((Byte*)measured)[8])
        return 1;

    uint32 payload, extent;
    if (!cfp_get(handle_pointer, &handle) || !handle || !cfp_get(handle, &payload) || payload < 8 ||
        !cfp_get(payload - 8, &extent))
        return 0;
    const uint32 remaining = CL(measured[1]);
    uint32 take = CL(measured[0]) + extent;
    if ((int32)(take + remaining) > (int32)reserve)
        take = reserve - remaining;
    const uint32 shrink[] = {take, process_zone};
    if (!cfp_import(&reference, 0xc7c8, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) ||
        !cfp_import(&reference, 0xc888, "PrivateInterfaceLib", "ShrinkProcessMgrZone", shrink, NELEM(shrink), &status))
        return 0;
    if (status) {
        uint32 system, limit;
        if (!cfp_get(0x2a6, &system) || !system || !cfp_get(system + 0x40, &limit))
            return 0;
        const uint32 extend[] = {limit + status, system};
        if (!cfp_private(&reference, 0x6704, extend, NELEM(extend), &status))
            return 0;
    }
    call->words[0] = status;
    return toolbox_utils_write_half(0x220, -108) && cfp_write(handle_pointer, 0);
}

static int carbon_memory_zone__InitZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__InitZone", 0x634, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 packed = call->words[1];
    uint32 base, limit, grow, maximum;
    uint16 masters;
    if (!packed || !cfp_get(packed, &base) || !cfp_get(packed + 4, &limit) ||
        !toolbox_utils_read_half(packed + 8, &masters) || !cfp_get(packed + 0xa, &grow) || !cfp_get(0x1e10, &maximum))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (limit > maximum && !cfp_write(0x1e10, limit))
        return 0;

    _Alignas(16) uint32 flags = 0;
    const uint32 query[] = {TICK("vm  "), US_TO_SYN68K(&flags)};
    uint32 status;
    if (!cfp_import(&reference, 0xc708, "InterfaceLib", "Gestalt", query, NELEM(query), &status))
        return 0;
    const bool pageable = !status && (CL(flags) & 4u);
    Byte* pageable_flag = ROMlib_carbon_try_guest_memory(US_TO_SYN68K(reference.toc) + 0x2e8, 1, 1);
    if (!pageable_flag)
        return 0;
    *pageable_flag = pageable;
    const uint32 release[] = {base, limit - base};
    if (pageable &&
        !cfp_import(&reference, 0xc6f0, "PrivateInterfaceLib", "VM_ReleaseMemory", release, NELEM(release), NULL))
        return 0;

    const uint32 create[] = {grow, (uint32)(int16)masters, limit, base};
    uint32 zone, compatibility;
    if (!cfp_private(&reference, 0x596c, create, NELEM(create), &zone) || !zone || !cfp_write(0x118, zone) ||
        !cfp_get(zone + 0x1c, &compatibility))
        return 0;
    if (((compatibility >> 8) & 0xffu) != 3)
        return toolbox_utils_write_half(0x220, -113) && carbon_memory_zone_set_emulator_status(&reference, -113);

    uint32 application, system, child;
    if (!cfp_get(0x2aa, &application) || !cfp_get(0x2a6, &system) || !system || !cfp_get(system + 0x24, &child))
        return 0;
    if (zone == application) {
        uint32 trailer, size, heap_end;
        if (!cfp_get(zone + 0x40, &trailer) || !trailer || !cfp_get(trailer + 8, &size) || !cfp_get(0xbae, &heap_end) ||
            (trailer + size > heap_end && !cfp_write(0xbae, trailer + size)))
            return 0;
    }
    if (child != zone && !cfp_private(&reference, 0x9a4c, &base, 1, NULL))
        return 0;
    return toolbox_utils_write_half(0x220, 0) && carbon_memory_zone_set_emulator_status(&reference, 0);
}

static int carbon_memory_zone__MaxApplZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__MaxApplZone", 0x67c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 zone, flags, attributes;
    if (!cfp_get(0x2aa, &zone) || !zone || !cfp_get(zone + 0x1c, &attributes) || !cfp_get(zone + 0x14, &flags))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    int16 error = 0;
    if (((attributes >> 8) & 0xffu) != 3) {
        error = -113;
    }
    else if (!(flags & 2)) {
        uint32 limit;
        const uint32 grow[] = {0x7ffffff0u, zone};
        if (!cfp_get(0x130, &limit) || !cfp_write(0xbae, limit) ||
            !cfp_private(&reference, 0x69f8, grow, NELEM(grow), NULL) || !cfp_get(zone + 0x14, &flags) ||
            !cfp_write(zone + 0x14, flags | 2))
            return 0;
    }
    return toolbox_utils_write_half(0x220, error) && carbon_memory_zone_set_emulator_status(&reference, error);
}

static int carbon_memory_zone__InitProcessMgrHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__InitProcessMgrHeap", 0xb04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 old_zone = call->words[1];
    uint32 system, maximum, zone;
    if (!old_zone || !cfp_get(0x2a6, &system) || !system || !cfp_get(0x1e10, &maximum))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_private(&reference, 0x5c48, &old_zone, 1, &zone) || !zone || (zone > maximum && !cfp_write(0x1e10, zone)))
        return 0;

    const uint32 allocate[] = {0x40, 1, zone};
    uint32 owner;
    if (!cfp_private(&reference, 0x8f78, allocate, NELEM(allocate), &owner) || !owner)
        return 0;
    Byte* owner_record = ROMlib_carbon_try_guest_memory(owner, 0x40, 1);
    uint32 limit;
    uint16 compatibility;
    if (!owner_record || !cfp_get(zone, &limit) || !toolbox_utils_read_half(zone + 0x1e, &compatibility))
        return 0;
    memset(owner_record, 0, 0x30);
    const uint32 first = owner + 0x30;
    const uint32 initialize[] = {first, 0, zone};
    if (!cfp_write(owner, limit) || !cfp_write(owner + 4, TICK("jeff")) || !cfp_write(owner + 0x18, TICK("bri ")) ||
        !cfp_write(owner + 0x1c, compatibility) || !cfp_write(owner + 0x20, TICK("mike")) ||
        !cfp_write(owner + 0x24, TICK("andy")) || !cfp_write(owner + 0x2c, TICK("eric")) || !cfp_write(first, 0) ||
        !cfp_write(first + 8, 0x10) || !cfp_private(&reference, 0x98d4, initialize, NELEM(initialize), NULL) ||
        !cfp_write(first + 0xc, zone))
        return 0;
    uint32 extent;
    if (!cfp_get(first + 8, &extent) || !cfp_write(first + extent, first) || !cfp_write(zone + 0x18, first) ||
        !cfp_write(zone + 0x2c, first + extent) || !cfp_write(system + 0x20, zone))
        return 0;

    _Alignas(16) uint32 vm = 0;
    const uint32 query[] = {TICK("vm  "), US_TO_SYN68K(&vm)};
    uint32 status, flags;
    if (!cfp_import(&reference, 0xc708, "InterfaceLib", "Gestalt", query, NELEM(query), &status))
        return 0;
    if ((status || !(CL(vm) & 1)) && (!cfp_get(system + 0x14, &flags) || !cfp_write(system + 0x14, flags | 0x800u)))
        return 0;

    static const uint32 zone_globals[] = {0x118, 0x2aa};
    for (unsigned i = 0; i < NELEM(zone_globals); ++i) {
        uint32 current;
        if (!cfp_get(zone_globals[i], &current) || (current == old_zone && !cfp_write(zone_globals[i], zone)))
            return 0;
    }
    if (!cfp_get(zone + 0x40, &limit) || !cfp_get(zone + 0x14, &flags))
        return 0;
    const uint32 pages = MIN(0x7d00, (int32)(limit - first) / 0x2000);
    const uint32 masters = (MAX(flags >> 16, pages) << 16) | (flags & 0xffffu) | 0x2000u;
    uint16 error;
    if (!cfp_write(zone + 0x14, masters) || !cfp_private(&reference, 0x9a4c, &zone, 1, NULL) ||
        !toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = zone;
    return 1;
}

static int carbon_memory_zone__InitApplZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__InitApplZone", 0x10cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 observers, before, after;
    if (call->stack < 0x58 || !cfp_get(0x1e0c, &observers) || !cfp_get(0x6e8, &before) || !cfp_get(0x6ec, &after))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!observers) {
        const uint32 bytes = 10;
        if (!cfp_import(&reference, 0xc990, "InterfaceLib", "NewHandleSysClear", &bytes, 1, &observers) ||
            !cfp_write(0x1e0c, observers))
            return 0;
    }
    uint32 pageable, system, application;
    const uint32 before_args[] = {before, 0};
    if (!cfp_import(&reference, 0xc720, "InterfaceLib", "CallUniversalProc", before_args, NELEM(before_args), NULL) ||
        !cfp_import(&reference, 0xc8b8, "InterfaceLib", "RsrcZoneInit", NULL, 0, NULL) ||
        !cfp_import(&reference, 0xc8d0, "PrivateInterfaceLib", "GetPageableSystemZone", NULL, 0, &pageable) ||
        !cfp_get(0x2a6, &system) || !system || !cfp_get(0x2aa, &application))
        return 0;

    uint32 system_end;
    if (!cfp_get(system, &system_end))
        return 0;
    if (system == application) {
        if (pageable == application) {
            if (!cfp_write(application + 0x20, 0))
                return 0;
        }
        else if (!pageable || !cfp_write(application + 0x20, pageable) || !cfp_write(pageable + 0x20, 0)) {
            return 0;
        }
    }
    else {
        uint32 next;
        if (!cfp_get(system + 0x20, &next))
            return 0;
        if (next && next != pageable) {
            if (system_end <= next) {
                if (!cfp_get(next + 0x20, &next) || !cfp_write(system + 0x20, next))
                    return 0;
            }
            else if (pageable == system) {
                if (!cfp_write(system + 0x20, 0))
                    return 0;
            }
            else if (!pageable || !cfp_write(system + 0x20, pageable) || !cfp_write(pageable + 0x20, 0)) {
                return 0;
            }
        }
    }

    uint32 stack_reserve;
    if (!cfp_get(0x322, &stack_reserve))
        return 0;
    const uint32 app_limit = call->stack - 0x58 - stack_reserve;
    const uint32 app_base = system_end + 0x10;
    const uint32 initialize[] = {0, 0x40, MIN(system_end + 0x1810, app_limit), app_base};
    uint32 zone, limit;
    if (!cfp_write(0x2aa, 0) || !cfp_write(0x130, app_limit) || !cfp_write(0xbae, app_limit) ||
        !cfp_write(0x2aa, app_base) ||
        !cfp_import(&reference, 0xc8e8, "InterfaceLib", "InitZone", initialize, NELEM(initialize), NULL) ||
        !cfp_get(0x118, &zone) || !zone || !cfp_get(zone, &limit) || !cfp_write(0x114, limit) ||
        !toolbox_utils_write_half(0x220, 0))
        return 0;
    const uint32 after_args[] = {after, 0};
    return cfp_import(&reference, 0xc720, "InterfaceLib", "CallUniversalProc", after_args, NELEM(after_args), NULL) &&
           toolbox_utils_write_half(0x220, 0) && carbon_memory_zone_set_emulator_status(&reference, 0);
}

static int carbon_memory_zone__ProcessMgrMaxBlock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_memory_zone_reference("__ProcessMgrMaxBlock", 0xcbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[1];
    uint32 first, limit, size, system, last, adjacent, flags;
    if (!zone || !cfp_get(zone + 0x18, &first) || !first || !cfp_get(first + 8, &size) ||
        !cfp_get(zone + 0x40, &limit) || !cfp_get(0x2a6, &system) || !system || !cfp_get(system + 0x40, &last) ||
        !last || !cfp_get(last, &adjacent) || !adjacent || !cfp_get(adjacent + 4, &flags))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    /* The trailer in this profile bounds the straddling block on the system-heap side. */
    if ((flags & 0x80000000u) ? !(flags & 0x00800000u) : !(flags & 0x40000000u))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    bool after_boundary = false;
    uint32 largest = 0, run = 0;
    for (uint32 block_address = first + size; block_address < limit; block_address += size) {
        if (!cfp_get(block_address + 4, &flags) || !cfp_get(block_address + 8, &size) || !size ||
            size > limit - block_address)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        const bool relocatable = flags & 0x80000000u;
        const bool boundary = flags & (relocatable ? 0x00800000u : 0x40000000u);
        if (boundary) {
            if (after_boundary && (int32)run > (int32)largest)
                largest = run;
            after_boundary = true;
            run = 0;
        }
        else if (!relocatable || (flags & 0x00400000u)) {
            run += size;
        }
    }
    if (largest)
        largest -= 0x10;

    _Alignas(16) uint32 free_low = 0;
    const uint32 measure[] = {US_TO_SYN68K(&free_low), 0, 0, 0, zone};
    uint32 straddle;
    if (!cfp_import(&reference, 0xc870, "PrivateInterfaceLib", "StraddleBlockSize", measure, NELEM(measure), &straddle))
        return 0;
    const int32 limit_after_header = (int32)straddle >= 0x21 ? (int32)straddle - 0x20 : 0;
    uint16 error;
    if (!toolbox_utils_read_half(0x220, &error) || !carbon_memory_zone_set_emulator_status(&reference, (int16)error))
        return 0;
    call->words[0] = MAX((int32)largest, limit_after_header);
    return 1;
}

#endif
