/*+===================================================================
  File:      script_utils_state.h

  Summary:   Native System 9 script cache and keyboard menu state.

  Origin:    System 9 ScriptUtils fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SCRIPT_UTILS_STATE_H
#define ROMAW_CARBON_SCRIPT_UTILS_STATE_H

static int carbon_script_state_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                         ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ScriptUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x116a4 && reference->toc &&
        reference->toc_offset == 0x324 && reference->toc_size == 0x73c)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_script_state__ReInitScripts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__ReInitScripts", 0x264, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 expansion;
    if (!cfp_get(0x2b6, &expansion) || !expansion)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    for (uint32 offset = 0x160; offset <= 0x168; offset += 4) {
        uint32 cache;
        if (!cfp_get(expansion + offset, &cache))
            return 0;
        if (cache && (!cfp_import(&reference, 0x10868, "InterfaceLib", "DisposePtr", &cache, 1, NULL) ||
                      !cfp_write(expansion + offset, 0)))
            return 0;
    }
    uint32 status;
    if (!cfp_import(&reference, 0x10880, "PrivateInterfaceLib", "InitScripts", NULL, 0, &status) ||
        !cfp_private(&reference, 0x144, NULL, 0, NULL))
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_script_state__RebuildKeybdMenu(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__RebuildKeybdMenu", 0x94bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, table;
    uint16 updates;
    if (!cfp_get(0xba0, &globals) || !globals || !cfp_get(globals + 0x66, &table) ||
        !toolbox_utils_read_half(globals + 2, &updates))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!toolbox_utils_write_half(globals + 2, updates + 1))
        return 0;

    if (table) {
        uint32 bytes;
        Byte visible;
        if (!cfp_import(&reference, 0x10928, "InterfaceLib", "GetPtrSize", &table, 1, &bytes) ||
            !toolbox_utils_read_byte(globals + 0x6a, &visible))
            return 0;
        const int32 count = (int16)bytes / 16;
        if (visible && count > 1) {
            uint32 menu;
            if (!cfp_get(globals + 0x62, &menu))
                return 0;
            const uint32 args[] = {menu, 1};
            for (int32 i = 1; i < count; ++i) {
                if (!cfp_import(&reference, 0x10940, "InterfaceLib", "DeleteMenuItem", args, NELEM(args), NULL))
                    return 0;
            }
        }
        for (int32 i = 0; i < count; ++i) {
            const uint32 entry = table + 16u * i;
            uint32 icon;
            uint16 keyboard;
            if (!cfp_get(entry + 0xc, &icon) || !toolbox_utils_read_half(entry + 8, &keyboard))
                return 0;
            const uint32 suite[] = {icon, 1};
            if (icon && !cfp_import(&reference, 0x10958, "InterfaceLib", "DisposeIconSuite", suite, NELEM(suite), NULL))
                return 0;
            if (keyboard == UINT16_MAX) {
                for (unsigned offset = 0; offset < 8; offset += 4) {
                    uint32 text;
                    if (!cfp_get(entry + offset, &text) ||
                        (text && !cfp_import(&reference, 0x10970, "InterfaceLib", "DisposeHandle", &text, 1, NULL)))
                        return 0;
                }
            }
        }
        uint32 current;
        if (!cfp_get(globals + 0x66, &current) ||
            !cfp_import(&reference, 0x10868, "InterfaceLib", "DisposePtr", &current, 1, NULL) ||
            !cfp_write(globals + 0x66, 0))
            return 0;
    }
    return cfp_import(&reference, 0x10988, "PrivateInterfaceLib", "InitKeybdMenu", NULL, 0, &call->words[0]);
}

static int carbon_script_state__SetKbdMenuInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__SetKbdMenuInfo", 0x95dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 index = call->words[1];
    const uint32 output = call->words[2];
    uint32 globals, table;
    if (!output || index < 0 || !cfp_get(0xba0, &globals) || !globals || !cfp_get(globals + 0x66, &table) || !table)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 entry = table + 16u * index;
    uint32 icon;
    uint16 keyboard;
    if (!cfp_get(entry + 0xc, &icon) || !toolbox_utils_read_half(entry + 8, &keyboard) || !cfp_write(output, icon) ||
        !toolbox_utils_write_half(output + 4, icon ? 0x20 : 0) || !toolbox_utils_write_half(output + 6, 0))
        return 0;

    uint32 title = 0;
    if (keyboard == UINT16_MAX) {
        const uint32 args[] = {call->words[0], (uint16)index};
        uint32 enabled;
        if (!cfp_import(&reference, 0x109a0, "MenusLib", "IsMenuItemEnabled", args, NELEM(args), &enabled) ||
            !cfp_get(entry + (enabled ? 0 : 4), &title) || !toolbox_utils_read_half(globals + 0x26, &keyboard))
            return 0;
    }
    if (!cfp_write(output + 0xa, title) || !toolbox_utils_write_half(output + 8, keyboard))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_script_state__InitScripts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__InitScripts", 0xe48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    if (!cfp_get(0xba0, &globals) || !globals)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 initial, resource;
    const uint32 resource_args[] = {TICK("itlm"), 0};
    if (!toolbox_utils_write_half(globals + 0x3c, 0x8000) || !cfp_private(&reference, 0, NULL, 0, NULL) ||
        !cfp_private(&reference, 0x5f0, &globals, 1, &initial) ||
        !cfp_import(&reference, 0x10820, "InterfaceLib", "GetResource", resource_args, NELEM(resource_args), &resource))
        return 0;
    if (!resource) {
        uint32 status;
        if (!cfp_import(&reference, 0x10838, "InterfaceLib", "ResError", NULL, 0, &status))
            return 0;
        call->words[0] = status ? status : (uint32)-192;
        return 1;
    }

    uint32 expansion, data;
    if (!cfp_get(0x2b6, &expansion) || !expansion ||
        !cfp_import(&reference, 0x107f0, "InterfaceLib", "HLock", &resource, 1, NULL) || !cfp_get(resource, &data) ||
        !data)
        return 0;
    _Alignas(16) uint16 count = 0;
    uint32 status = 0;
    const uint32 read[] = {globals, expansion, data, US_TO_SYN68K(&count)};
    bool ok = cfp_private(&reference, 0x92c, read, NELEM(read), &status);
    if (ok && !status) {
        const uint32 tables[] = {expansion, data, (int16)CW(count)};
        ok = cfp_private(&reference, 0xbac, tables, NELEM(tables), &status);
    }
    if (ok && !status) {
        const uint32 tables[] = {expansion, data}, install[] = {globals, expansion};
        ok = cfp_private(&reference, 0xcc4, tables, NELEM(tables), &status);
        if (ok && !status) {
            uint32 direction = 0;
            ok = cfp_import(&reference, 0x10808, "InterfaceLib", "HUnlock", &resource, 1, NULL) &&
                 cfp_private(&reference, 0xd88, install, NELEM(install), NULL);
            if (ok && (int32)initial < 0) {
                uint16 primary;
                uint32 script;
                Byte right_to_left;
                ok = toolbox_utils_read_half(globals + 0x26, &primary) &&
                     cfp_get(globals + 0x72 + 4 * (int16)primary, &script) && script &&
                     toolbox_utils_read_byte(script + 5, &right_to_left);
                if (ok && right_to_left)
                    direction = UINT32_MAX;
            }
            if (ok)
                ok = cfp_import(&reference, 0x10850, "InterfaceLib", "SetSysDirection", &direction, 1, NULL);
        }
    }

    const bool unloaded = cfp_import(&reference, 0x10808, "InterfaceLib", "HUnlock", &resource, 1, NULL) &&
                          cfp_private(&reference, 0xd6f4, NULL, 0, NULL);
    if (!ok || !unloaded)
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_script_state__RawPrinterValues(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__RawPrinterValues", 0x14e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 length = call->words[1];
    const uint32 text = call->words[0];
    uint32 script, globals, entry;
    if (!cfp_private(&reference, 0x10658, NULL, 0, &script) || !cfp_get(0xba0, &globals) || !globals || script >= 32 ||
        !cfp_get(globals + 0x72 + 4 * script, &entry))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint16 flags = 0;
    if (script && (!entry || !toolbox_utils_read_half(entry + 0x12, &flags)))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!script || (flags & 0x40)) {
        call->words[0] = 0;
        return 1;
    }

    const Byte* bytes = length > 0 ? ROMlib_carbon_try_guest_memory(text, length, 0) : NULL;
    if (length > 0 && !bytes)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint16 spaces = 0, total = 0;
    for (int32 i = 0; i < length; ++i) {
        Byte type;
        if (!toolbox_utils_read_byte(entry + 0x160 + (int8_t)bytes[i], &type))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (type == 0xff)
            ++i;
        else if (bytes[i] == ' ')
            ++spaces;
        ++total;
    }
    if (!toolbox_utils_write_half(call->words[5], 0x20))
        return 0;
    _Alignas(16) uint32 port = 0;
    _Alignas(16) Point numerator = {CW(1), CW(1)}, denominator = {CW(1), CW(1)};
    _Alignas(16) Byte metrics[16] = {0};
    const uint32 port_address = US_TO_SYN68K(&port);
    Byte previous, keep_fractional;
    if (!toolbox_utils_read_byte(0xbf4, &previous) ||
        !cfp_import(&reference, 0x109e8, "InterfaceLib", "GetPort", &port_address, 1, NULL) ||
        !toolbox_utils_read_byte(CL(port) + 0x46, &keep_fractional))
        return 0;
    const uint32 enable = 1, restore = previous;
    if (!keep_fractional && !cfp_import(&reference, 0x10a00, "InterfaceLib", "SetFractEnable", &enable, 1, NULL))
        return 0;
    const uint32 measure[] = {(int32)length, text, US_TO_SYN68K(&numerator), US_TO_SYN68K(&denominator),
                              US_TO_SYN68K(metrics)};
    uint32 qd, unscaled;
    const bool measured = cfp_import(&reference, 0x10a18, "InterfaceLib", "StdTxMeas", measure, NELEM(measure), NULL) &&
                          cfp_import(&reference, 0x10a30, "PrivateInterfaceLib", "GetQDGlobals", NULL, 0, &qd) && qd &&
                          cfp_get(qd + 0x1e, &unscaled);
    if (!cfp_import(&reference, 0x10a00, "InterfaceLib", "SetFractEnable", &restore, 1, NULL) || !measured)
        return 0;
    const uint32 ratio[] = {(int16)CW(numerator.h), (int16)CW(denominator.h)};
    uint32 scale, width;
    if (!cfp_import(&reference, 0x10a48, "InterfaceLib", "FixRatio", ratio, NELEM(ratio), &scale))
        return 0;
    const uint32 product[] = {unscaled, scale};
    if (!cfp_import(&reference, 0x10a60, "InterfaceLib", "FixMul", product, NELEM(product), &width) ||
        !cfp_write(call->words[2], width) || !toolbox_utils_write_half(call->words[3], spaces) ||
        !toolbox_utils_write_half(call->words[4], total))
        return 0;
    call->words[0] = 1;
    return 1;
}

static int carbon_script_state__InitKeybdMenu(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_script_state_reference("__InitKeybdMenu", 0x92a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, menu, flags;
    if (!cfp_get(0xba0, &globals) || !globals || !cfp_get(globals + 0x62, &menu) || !cfp_get(globals + 0xa, &flags))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (!menu) {
        const uint32 toc = US_TO_SYN68K(reference.toc);
        uint32 shutdown_target, notification_target, shutdown, notification;
        if (!cfp_private(&reference, 0x8da4, NULL, 0, NULL) || !cfp_get(toc - 0x38, &shutdown_target) ||
            !cfp_get(toc - 0x34, &notification_target))
            return 0;
        const uint32 make_shutdown[] = {shutdown_target, 0x1002, 1};
        const uint32 make_notification[] = {notification_target, 0xff0, 1};
        if (!cfp_import(&reference, 0x108b0, "InterfaceLib", "NewRoutineDescriptor", make_shutdown, 3, &shutdown))
            return 0;
        const uint32 install[] = {shutdown, 4};
        if (!cfp_import(&reference, 0x108c8, "InterfaceLib", "ShutDwnInstall", install, 2, NULL) ||
            !cfp_private(&reference, 0x9238, NULL, 0, &menu) || !cfp_write(globals + 0x62, menu) ||
            !cfp_import(&reference, 0x108b0, "InterfaceLib", "NewRoutineDescriptor", make_notification, 3,
                        &notification) ||
            !cfp_import(&reference, 0x108e0, "TextServices", "TSMRegisterSMNotification", &notification, 1, NULL))
            return 0;
    }

    _Alignas(16) uint32 count = 0;
    const uint32 count_address = US_TO_SYN68K(&count), menu_id = (uint32)-0x406b;
    uint32 keyboards, status;
    if (!cfp_private(&reference, 0x8a9c, &count_address, 1, &keyboards))
        return 0;
    if (!keyboards) {
        if (!cfp_import(&reference, 0x108f8, "InterfaceLib", "MemError", NULL, 0, &status) ||
            !cfp_private(&reference, 0x9898, &menu_id, 1, NULL))
            return 0;
        call->words[0] = status;
        return 1;
    }

    Byte previously_visible;
    if (!toolbox_utils_read_byte(globals + 0x6a, &previously_visible))
        return 0;
    uint32 extra = 1, table;
    if ((int32)CL(count) > 1 || (flags & 0x80000000)) {
        uint32 sections;
        if (!cfp_private(&reference, 0x8bb8, &keyboards, 1, &sections))
            return 0;
        extra = sections + 3;
        if (!previously_visible) {
            const uint32 insert[] = {menu, (uint32)-0x4069};
            if (!cfp_private(&reference, 0x9824, insert, NELEM(insert), NULL))
                return 0;
        }
    }
    else if (previously_visible && !cfp_private(&reference, 0x9898, &menu_id, 1, NULL)) {
        return 0;
    }

    const uint32 entries = CL(count) + extra, bytes = entries * 16;
    if (!cfp_import(&reference, 0x10910, "InterfaceLib", "NewPtrSysClear", &bytes, 1, &table))
        return 0;
    if (!table) {
        if (!cfp_import(&reference, 0x108f8, "InterfaceLib", "MemError", NULL, 0, &status) ||
            !cfp_import(&reference, 0x10868, "InterfaceLib", "DisposePtr", &keyboards, 1, NULL) ||
            !cfp_private(&reference, 0x9898, &menu_id, 1, NULL))
            return 0;
        call->words[0] = status;
        return 1;
    }

    uint32 installed;
    uint16 script;
    Byte* visible = ROMlib_carbon_try_guest_memory(globals + 0x6a, 1, 1);
    if (!visible || !cfp_private(&reference, 0x98f4, &menu_id, 1, &installed))
        return 0;
    const uint32 fill_args[] = {keyboards, entries, installed, table};
    if (!cfp_private(&reference, 0x8828, fill_args, NELEM(fill_args), NULL) || !cfp_write(globals + 0x66, table) ||
        !toolbox_utils_read_half(globals + (*visible ? 0x2a : 0x26), &script))
        return 0;
    *visible = installed != 0;
    if (!cfp_import(&reference, 0x10868, "InterfaceLib", "DisposePtr", &keyboards, 1, NULL))
        return 0;

    uint32 script_data;
    Byte command;
    const uint32 slot = script == 0x7e ? globals + 0x3e : globals + 0x72 + 4 * (int16)script;
    if (!cfp_get(slot, &script_data) || !script_data || !toolbox_utils_read_byte(script_data + 0x60, &command))
        return 0;
    if (!command && (!cfp_get(globals + 0x72, &script_data) || !script_data ||
                     !toolbox_utils_read_byte(script_data + 0x60, &command)))
        return 0;
    const uint32 set[] = {(int32)(int8_t)command, 0};
    if (!cfp_private(&reference, 0x9cd0, set, NELEM(set), NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

#endif
