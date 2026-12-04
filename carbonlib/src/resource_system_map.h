/*+===================================================================
  File:      resource_system_map.h

  Summary:   Native operations on the System 9 resource map chain.

  Origin:    System 9 Resources fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_RESOURCE_SYSTEM_MAP_H
#define ROMAW_CARBON_RESOURCE_SYSTEM_MAP_H

static int carbon_resource_system_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                             ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Resources", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xbbc0 && reference->toc &&
        reference->toc_offset == 0x170 && reference->toc_size == 0x548)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static const uint32 carbon_resource_registers[] = {1, 2, 5};

static int carbon_resource_preserve_registers(const ROMlib_carbon_reference* reference, uint32 saved[3], bool restore)
{
    bool ok = true;
    for (unsigned i = 0; i < NELEM(carbon_resource_registers); ++i) {
        if (restore) {
            const uint32 args[] = {carbon_resource_registers[i], saved[i]};
            ok = cfp_import(reference, 0xb654, "PrivateInterfaceLib", "SetEmulatorRegister", args, NELEM(args), NULL) &&
                 ok;
        }
        else if (!cfp_import(reference, 0xb63c, "PrivateInterfaceLib", "GetEmulatorRegister",
                             &carbon_resource_registers[i], 1, &saved[i])) {
            return 0;
        }
    }
    return ok;
}

static int carbon_resource_unique_volume(const ROMlib_carbon_reference* reference, uint32 volume, bool* special)
{
    uint32 volumes;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 0x10, &volumes) || !volumes)
        return 0;
    *special = false;
    for (unsigned i = 0; i < 3; ++i) {
        uint32 candidate;
        if (!cfp_get(volumes + 4 * i, &candidate))
            return 0;
        *special |= candidate == volume;
    }
    return 1;
}

static int carbon_resource_link_system_map(uint32 handle)
{
    uint32 data, next, system, system_data, previous, head;
    Byte flags;
    if (!handle || !cfp_get(handle, &data) || !data || !toolbox_utils_read_byte(data + 0x17, &flags) ||
        !cfp_get(0xa50, &head) || !cfp_get(data + 0x10, &next) || !cfp_get(0xa54, &system) || !system ||
        !cfp_get(system, &system_data) || !system_data || !cfp_get(system_data + 0x10, &previous))
        return 0;
    Byte* attributes = ROMlib_carbon_try_guest_memory(data + 0x17, 1, 1);
    if (!attributes)
        return 0;
    *attributes = (flags | 0x1c) & (previous ? 0xff : 0xf7);
    return (head != handle || cfp_write(0xa50, next)) && cfp_write(data + 0x10, previous) &&
           cfp_write(system_data + 0x10, handle);
}

static int carbon_resource_open_system_map(const ROMlib_carbon_reference* reference, uint32 spec, int8_t permission,
                                            uint32* file)
{
    _Alignas(16) Byte catalog[112] = {0};
    const uint32 address = US_TO_SYN68K(catalog);
    if (!cfp_write(address + 0x12, spec + 6) || !cfp_move(address + 0x16, spec, 2) ||
        !cfp_move(address + 0x30, spec + 2, 4))
        return 0;
    uint32 status;
    *file = UINT32_MAX;
    if (!cfp_import(reference, 0xb93c, "InterfaceLib", "PBGetCatInfoSync", &address, 1, &status))
        return 0;
    if (status)
        return toolbox_utils_write_half(0xa60, status);

    uint32 volume, expansion = 0;
    uint16 ext_open = 0;
    bool special;
    if (!cfp_get(address + 0x20, &volume) || !carbon_resource_unique_volume(reference, volume, &special))
        return 0;
    if (special) {
        if (!cfp_get(0x2b6, &expansion) || !expansion || !toolbox_utils_read_half(expansion + 0x1ea, &ext_open))
            return 0;
        if ((int16)ext_open >= 512)
            return toolbox_utils_write_half(0xa60, (uint16)-42);
    }

    uint32 system_zone, old_zone, old_map;
    uint16 old_file, error = 0;
    if (!cfp_get(0x2a6, &system_zone) || !cfp_get(0x118, &old_zone) || !cfp_get(0xa50, &old_map) ||
        !toolbox_utils_read_half(0xa5a, &old_file) || !cfp_write(0x118, system_zone))
        return 0;
    const uint32 open[] = {spec, (int32)permission};
    bool ok = cfp_import(reference, 0xb954, "InterfaceLib", "FSpOpenResFile", open, NELEM(open), file) &&
              toolbox_utils_read_half(0xa60, &error);
    if (ok && (int32)*file > 0) {
        uint32 head;
        ok = cfp_get(0xa50, &head);
        if (ok && head == old_map) {
            error = (uint16)-49;
        }
        else if (ok) {
            _Alignas(16) Byte fcb[64] = {0};
            const uint32 pb = US_TO_SYN68K(fcb);
            uint32 routine, address;
            ok = carbon_resource_link_system_map(head) &&
                 (!special || toolbox_utils_write_half(expansion + 0x1ea, ext_open + 1)) &&
                 toolbox_utils_write_half(pb + 0x18, *file) && cfp_get(0x580, &routine);
            if (ok) {
                const uint32 query[] = {routine, 0x02661022, 0x50, 0xa260, pb};
                ok = cfp_private(reference, 0xb774, query, NELEM(query), &status);
            }
            if (ok && !(int16)status)
                ok = cfp_get(pb + 0x1c, &address) && address &&
                     cfp_write(address, 0) && cfp_write(address + 4, 1);
        }
    }

    const bool zone_restored = cfp_write(0x118, old_zone);
    const bool file_restored = toolbox_utils_write_half(0xa5a, old_file);
    const bool error_restored = toolbox_utils_write_half(0xa60, error);
    return ok && zone_restored && file_restored && error_restored;
}

static int carbon_resource_close_system_map(const ROMlib_carbon_reference* reference, int16 file)
{
    const uint32 refnum = file;
    uint32 handle;
    if (!cfp_private(reference, 0x4a64, &refnum, 1, &handle))
        return 0;
    if (!handle)
        return 1;

    uint32 expansion, volume, data;
    _Alignas(16) uint32 fcb = 0;
    const uint32 resolve[] = {refnum, US_TO_SYN68K(&fcb)};
    bool special;
    if (!cfp_get(0x2b6, &expansion) || !expansion ||
        !cfp_import(reference, 0xb96c, "InterfaceLib", "UTResolveFCB", resolve, NELEM(resolve), NULL) ||
        !CL(fcb) || !cfp_get(CL(fcb) + 0x32, &volume) ||
        !carbon_resource_unique_volume(reference, volume, &special) || !cfp_get(handle, &data) || !data)
        return 0;
    if (special) {
        uint16 count;
        if (!toolbox_utils_read_half(expansion + 0x1ea, &count) ||
            !toolbox_utils_write_half(expansion + 0x1ea, count - 1))
            return 0;
    }

    Byte flags;
    if (!toolbox_utils_read_byte(data + 0x17, &flags))
        return 0;
    if (!(flags & 8)) {
        uint32 current;
        if (!cfp_get(0xa54, &current))
            return 0;
        while (current) {
            uint32 parent, next;
            if (!cfp_get(current, &parent) || !parent || !cfp_get(parent + 0x10, &next))
                return 0;
            if (next == handle)
                break;
            Byte* parent_flags = ROMlib_carbon_try_guest_memory(parent + 0x17, 1, 1);
            if (!parent_flags || current == next)
                return 0;
            *parent_flags &= (Byte)~8u;
            current = next;
            if (!current)
                return 1;
        }
    }

    uint16 system;
    if (!toolbox_utils_read_half(expansion + 0x128, &system) ||
        (system && !cfp_import(reference, 0xb984, "PrivateInterfaceLib", "BeginSystemMode", NULL, 0, NULL)))
        return 0;
    bool closed = false;
    if (cfp_get(handle, &data) && data) {
        Byte* attributes = ROMlib_carbon_try_guest_memory(data + 0x17, 1, 1);
        if (attributes) {
            *attributes &= (Byte)~0x10u;
            closed = cfp_import(reference, 0xb99c, "InterfaceLib", "CloseResFile", &refnum, 1, NULL);
        }
    }
    const bool ended = toolbox_utils_read_half(expansion + 0x128, &system) &&
                       (!system || cfp_import(reference, 0xb9b4, "PrivateInterfaceLib", "EndSystemMode", NULL, 0, NULL));
    return closed && ended;
}

static int carbon_resource_system__OpenResFileUnderSystemMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_resource_system_reference("__OpenResFileUnderSystemMap", 0x96ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 registers[3], result;
    if (!carbon_resource_preserve_registers(&reference, registers, false))
        return 0;
    const bool opened = carbon_resource_open_system_map(&reference, call->words[0], (int8_t)call->words[1], &result);
    if (!carbon_resource_preserve_registers(&reference, registers, true) || !opened)
        return 0;
    call->words[0] = result;
    return 1;
}

static int carbon_resource_system__CloseResFileUnderSystemMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_resource_system_reference("__CloseResFileUnderSystemMap", 0x98b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 registers[3];
    if (!carbon_resource_preserve_registers(&reference, registers, false))
        return 0;
    const bool closed = carbon_resource_close_system_map(&reference, (int16)call->words[0]);
    return carbon_resource_preserve_registers(&reference, registers, true) && closed;
}

static int carbon_resource_system__ResolveIDConflict(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_resource_system_reference("__ResolveIDConflict", 0xa664, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 refnum = (int16)call->words[0];
    uint32 handle;
    if (!cfp_private(&reference, 0x4a64, &refnum, 1, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    /* The stock renumbering algorithm is needed only for maps containing a
       font family list. Leave the map chain intact for that path. */
    if (handle) {
        uint32 map;
        uint16 types, last;
        if (!cfp_get(handle, &map) || !map || !toolbox_utils_read_half(map + 0x18, &types) ||
            !toolbox_utils_read_half(map + types, &last))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        for (uint32 i = 0; i < (uint16)(last + 1); ++i) {
            uint32 type;
            if (!cfp_get(map + types + 2 + 8 * i, &type) || type == TICK("FOND"))
                return ROMlib_carbon_invoke_frame(reference.function, call);
        }
    }
    uint32 registers[3];
    if (!carbon_resource_preserve_registers(&reference, registers, false))
        return 0;
    const bool resolved = cfp_import(&reference, 0xb7bc, "FontManager", "UnregisterFontsInFile", &refnum, 1, NULL) &&
                          cfp_import(&reference, 0xb9cc, "FontManager", "FontRenumberingAllowed", &refnum, 1, NULL) &&
                          cfp_import(&reference, 0xb894, "FontManager", "RegisterFontsInFile", &refnum, 1, NULL);
    if (!carbon_resource_preserve_registers(&reference, registers, true) || !resolved)
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_resource_zone_unlink(const ROMlib_carbon_reference* reference, uint32 target)
{
    uint32 head;
    if (!cfp_get(0xa50, &head))
        return 0;
    while (head != target) {
        uint32 data, saved[3];
        uint16 refnum;
        if (!head || !cfp_get(head, &data) || !data || !toolbox_utils_read_half(data + 0x14, &refnum) ||
            !carbon_resource_preserve_registers(reference, saved, false))
            return 0;
        const uint32 file = (int16)refnum;
        const bool closed = cfp_private(reference, 0x40d8, &file, 1, NULL);
        const uint32 previous = head;
        if (!carbon_resource_preserve_registers(reference, saved, true) || !closed ||
            !cfp_get(0xa50, &head) || head == previous)
            return 0;
    }
    return 1;
}

static int carbon_resource_reset_zone(const ROMlib_carbon_reference* reference)
{
    _Alignas(16) Byte selection[56] = {0};
    const uint32 address = US_TO_SYN68K(selection), save[] = {address, 1, 0, 0, 1};
    uint32 system_zone;
    uint16 selected;
    bool ok = cfp_private(reference, 0x264, save, NELEM(save), NULL) &&
              cfp_import(reference, 0xba5c, "InterfaceLib", "SystemZone", NULL, 0, &system_zone) &&
              toolbox_utils_read_half(address + 0xc, &selected);
    if (ok && (int16)selected >= 0) {
        uint32 expansion, cache, map;
        ok = cfp_get(0x2b6, &expansion) && expansion && toolbox_utils_write_half(expansion + 0x1d6, 0) &&
             cfp_get(expansion + 0x1d2, &cache) &&
             (!cache || (cfp_write(expansion + 0x1d2, 0) &&
                         cfp_import(reference, 0xb78c, "InterfaceLib", "DisposeHandle", &cache, 1, NULL))) &&
             cfp_get(address + 0x10, &map) && carbon_resource_zone_unlink(reference, map);
        while (ok && map) {
            uint32 data;
            uint16 file;
            ok = cfp_get(map, &data) && data && toolbox_utils_read_half(data + 0x14, &file);
            if (ok && file != 3) {
                _Alignas(16) uint32 offset = 0;
                _Alignas(16) uint16 count = 0;
                const uint32 table[] = {map, US_TO_SYN68K(&offset), US_TO_SYN68K(&count)};
                uint32 status;
                ok = cfp_private(reference, 0x404c, table, NELEM(table), &status);
                if (ok && !status) {
                    for (int32 i = 0; i <= (int16)CW(count); ++i) {
                        const uint32 entry = data + CL(offset) + 12u * i;
                        uint32 handle, zone;
                        if (!cfp_get(entry + 8, &handle) ||
                            (handle &&
                             (!cfp_import(reference, 0xba74, "InterfaceLib", "HandleZone", &handle, 1, &zone) ||
                              (zone != system_zone && !cfp_write(entry + 8, 0))))) {
                            ok = false;
                            break;
                        }
                    }
                }
            }
            const uint32 next[] = {map, address};
            if (ok)
                ok = cfp_private(reference, 0x88c, next, NELEM(next), &map);
        }
    }
    const uint32 restore[] = {address, 1, 0, 0};
    return cfp_private(reference, 0x564, restore, NELEM(restore), NULL) && ok;
}

static int carbon_resource_system__RsrcZoneInit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_resource_system_reference("__RsrcZoneInit", 0xac58, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 registers[3];
    if (!carbon_resource_preserve_registers(&reference, registers, false))
        return 0;
    const bool initialized = carbon_resource_reset_zone(&reference);
    return carbon_resource_preserve_registers(&reference, registers, true) && initialized;
}

#endif
