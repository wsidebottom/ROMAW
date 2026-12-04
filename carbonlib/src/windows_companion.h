/*+===================================================================
  File:      windows_companion.h

  Summary:   Native entry bodies for the System 9 WindowsLib fragment.

  Classes:   None.

  Functions: Private WindowsLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 WindowsLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_WINDOWS_COMPANION_H
#define ROMAW_CARBON_WINDOWS_COMPANION_H

static int windows_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("WindowsLib", name, reference))
        return cfp_failure("Could not load the original WindowsLib entry");
    if (reference->code_offset == offset && reference->code_size == 0x1cd10 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0x27ec)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int windows_companion_aux(const ROMlib_carbon_reference* reference, uint32 window, uint32* auxiliary)
{
    const uint32 table = cfp_toc(reference, 0x241c);
    return toolbox_utils_lookup_record(table, window, auxiliary);
}

static int windows_companion_size(const ROMlib_carbon_reference* reference, uint32 collection, uint32 creator,
                                  uint32 tag, uint32 output, uint32* result)
{
    const uint32 arguments[] = {collection, creator, tag, output, 0};
    if (!cfp_write(output, 0))
        return 0;
    if (collection)
        return cfp_private(reference, 0x1afc8, arguments, NELEM(arguments), result);
    *result = (uint32)-0x15e4;
    return 1;
}

static int windows_companion_get(const ROMlib_carbon_reference* reference, uint32 collection, uint32 creator,
                                 uint32 tag, const uint32* args, uint32* result)
{
    _Alignas(16) uint32 size = CL(args[0]);
    const uint32 arguments[] = {collection, creator, tag, US_TO_SYN68K(&size), args[2]};
    if (!cfp_private(reference, 0x1afc8, arguments, NELEM(arguments), result))
        return 0;
    if ((int16)*result)
        return 1;

    const uint32 actual = CL(size);
    if (actual != args[0] && ((!args[0] && args[2]) || !args[1]))
        *result = (uint32)paramErr;
    return !args[1] || cfp_write(args[1], actual);
}

static int windows_companion_remove(const ROMlib_carbon_reference* reference, uint32 auxiliary, uint32 collection,
                                    uint32 creator, uint32 tag, uint32* result)
{
    const uint32 arguments[] = {collection, creator, tag};
    uint32 count;
    if (!cfp_private(reference, 0x1bfe8, arguments, NELEM(arguments), result) ||
        !cfp_private(reference, 0x1c000, &collection, 1, &count))
        return 0;
    return count || (cfp_private(reference, 0x1afe0, &collection, 1, NULL) && cfp_write(auxiliary + 0x44, 0));
}

static int windows_companion_set(const ROMlib_carbon_reference* reference, uint32 auxiliary, uint32 collection,
                                 uint32 creator, uint32 tag, const uint32* args, uint32* result)
{
    if (!collection) {
        if (!cfp_private(reference, 0x1c018, NULL, 0, &collection))
            return 0;
        if (!collection)
            return cfp_private(reference, 0x1ab90, NULL, 0, result);
        const uint32 defaults[] = {collection, 0x40000000, 0};
        if (!cfp_private(reference, 0x1c030, defaults, NELEM(defaults), NULL) ||
            !cfp_write(auxiliary + 0x44, collection))
            return 0;
    }

    const uint32 arguments[] = {collection, creator, tag, args[0], args[1]};
    return cfp_private(reference, 0x1c048, arguments, NELEM(arguments), result);
}

static int windows_companion_attributes(const ROMlib_carbon_reference* reference, uint32 collection, uint32 creator,
                                        uint32 tag, uint32 output, uint32* result)
{
    _Alignas(16) uint32 attributes = 0;
    const uint32 arguments[] = {collection, creator, tag, 0, 0, US_TO_SYN68K(&attributes)};
    if (!cfp_private(reference, 0x1c6f0, arguments, NELEM(arguments), result))
        return 0;
    return (int16)*result || cfp_write(output, (CL(attributes) >> 30) & 1);
}

static int windows_companion_change(const ROMlib_carbon_reference* reference, uint32 collection, uint32 creator,
                                    uint32 tag, const uint32* args, uint32* result)
{
    const uint32 enable = (args[0] & 1) << 30, disable = (args[1] & 1) << 30;
    const uint32 add_flags[] = {collection, creator, tag, enable, enable};
    const uint32 clear_flags[] = {collection, creator, tag, disable, 0};
    if (!cfp_private(reference, 0x1ca38, add_flags, NELEM(add_flags), result))
        return 0;
    return (int16)*result || cfp_private(reference, 0x1ca38, clear_flags, NELEM(clear_flags), result);
}

static int windows_companion_property(const char* name, uint32 offset, enum carbon_property_operation operation,
                                      bool system, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32* words = call->words;
    const uint32 system_creator = 0x6d616373;
    const uint32 creator = system ? system_creator : words[1];
    const uint32* args = words + (system ? 2 : 3);
    const uint32 tag = args[-1];
    const bool missing_buffer =
        (operation == property_set && !args[1]) || (!system && operation == property_get && !args[2]);
    uint32 result, auxiliary, collection;
    if (!system && creator == system_creator)
        result = (uint32)-0x15e3;
    else if (!system && missing_buffer)
        result = (uint32)paramErr;
    else if (!windows_companion_aux(&reference, words[0], &auxiliary))
        return 0;
    else if (!auxiliary)
        result = (uint32)-0x15e0;
    else if (missing_buffer || (operation == property_attributes && !args[0]))
        result = (uint32)paramErr;
    else {
        if (!cfp_get(auxiliary + 0x44, &collection))
            return 0;
        if (operation == property_size) {
            if (!windows_companion_size(&reference, collection, creator, tag, args[0], &result))
                return 0;
        }
        else if (operation == property_set) {
            if (!windows_companion_set(&reference, auxiliary, collection, creator, tag, args, &result))
                return 0;
        }
        else if (!collection)
            result = (uint32)-0x15e4;
        else {
            switch (operation) {
            case property_get:
                if (!windows_companion_get(&reference, collection, creator, tag, args, &result))
                    return 0;
                break;
            case property_remove:
                if (!windows_companion_remove(&reference, auxiliary, collection, creator, tag, &result))
                    return 0;
                break;
            case property_attributes:
                if (!windows_companion_attributes(&reference, collection, creator, tag, args[0], &result))
                    return 0;
                break;
            case property_change:
                if (!windows_companion_change(&reference, collection, creator, tag, args, &result))
                    return 0;
                break;
            default:
                return 0;
            }
        }
    }
    int16 error = (int16)result;
    if (operation != property_set && error == -0x1677)
        error = -0x15e4;
    call->words[0] = (uint32)(int32)error;
    return 1;
}

#define WINDOW_COMPANION_PROPERTY(name, offset, operation, system)                            \
    static int carbon_win_##name(ROMlib_carbon_ppc_frame* call)                               \
    {                                                                                         \
        return windows_companion_property(#name, offset, property_##operation, system, call); \
    }

WINDOW_COMPANION_PROPERTY(SetWindowProperty, 0x27c8, set, 0)
WINDOW_COMPANION_PROPERTY(GetWindowPropertySize, 0x2914, size, 0)
WINDOW_COMPANION_PROPERTY(GetWindowProperty, 0x2a0c, get, 0)
WINDOW_COMPANION_PROPERTY(RemoveWindowProperty, 0x2af0, remove, 0)
WINDOW_COMPANION_PROPERTY(GetWindowPropertyAttributes, 0x2bf4, attributes, 0)
WINDOW_COMPANION_PROPERTY(ChangeWindowPropertyAttributes, 0x2ca8, change, 0)
WINDOW_COMPANION_PROPERTY(SetWindowSystemProperty, 0x2dec, set, 1)
WINDOW_COMPANION_PROPERTY(GetWindowSystemPropertySize, 0x2f04, size, 1)
WINDOW_COMPANION_PROPERTY(GetWindowSystemProperty, 0x2fd8, get, 1)
WINDOW_COMPANION_PROPERTY(RemoveWindowSystemProperty, 0x3078, remove, 1)
WINDOW_COMPANION_PROPERTY(GetWindowSystemPropertyAttributes, 0x3158, attributes, 1)
WINDOW_COMPANION_PROPERTY(ChangeWindowSystemPropertyAttributes, 0x31e8, change, 1)

#undef WINDOW_COMPANION_PROPERTY

static int windows_companion_metadata(const char* name, uint32 offset, uint32 field, bool clone,
                                      ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[1];
    uint32 auxiliary, value;
    if (field == 0x14 && !cfp_write(output, 6))
        return 0;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }
    call->words[0] = noErr;
    return cfp_get(auxiliary + field, &value) &&
           (clone ? cfp_write(auxiliary + field, value + 1) : cfp_write(output, value));
}

static int carbon_win_GetWindowClass(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_metadata("GetWindowClass", 0xec, 0x14, false, call);
}

static int carbon_win_GetWindowAttributes(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_metadata("GetWindowAttributes", 0x150, 0x18, false, call);
}

static int carbon_win_CloneWindow(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_metadata("CloneWindow", 0xea0, 0x24, true, call);
}

static int carbon_win_GetWindowOwnerCount(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_metadata("GetWindowOwnerCount", 0xefc, 0x24, false, call);
}

static int carbon_win_IsValidWindowPtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("IsValidWindowPtr", 0x21d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    call->words[0] = auxiliary != 0;
    return 1;
}

static int carbon_win_GetWindowWidgetHilite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("GetWindowWidgetHilite", 0x5c18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    uint16 highlight;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    call->words[0] = auxiliary ? noErr : (uint32)-0x15e0;
    return !auxiliary || (toolbox_utils_read_half(auxiliary + 0x48, &highlight) &&
                          toolbox_utils_write_half(call->words[1], highlight));
}

static int windows_companion_floating_state(uint32* state)
{
    uint32 process, toolbox;
    return cfp_get(0x2b6, &process) && cfp_get(process + 0x2a4, &toolbox) && cfp_get(toolbox + 8, state);
}

static int windows_companion_floating_flag(const char* name, uint32 offset, uint32 field, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    Byte flag = 0;
    if (!windows_companion_floating_state(&state) || (state && !toolbox_utils_read_byte(state + field, &flag)))
        return 0;
    call->words[0] = flag;
    return 1;
}

static int carbon_win_AreFloatingWindowsVisible(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_floating_flag("AreFloatingWindowsVisible", 0x8910, 0x15, call);
}

static int carbon_win_AreFloatingWindowsActive(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_floating_flag("AreFloatingWindowsActive", 0x8940, 0x17, call);
}

static int carbon_win_FrontNonFloatingWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("FrontNonFloatingWindow", 0x8cf4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    Byte floating = 0;
    if (!windows_companion_floating_state(&state) || (state && !toolbox_utils_read_byte(state + 0x16, &floating)))
        return 0;
    if (!floating)
        return cfp_private(&reference, 0x1c498, NULL, 0, &call->words[0]);
    uint32 list;
    return cfp_get(0xa90, &list) && cfp_private(&reference, 0x8d5c, &list, 1, &call->words[0]);
}

static int windows_companion_ideal_state(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    const uint32 rectangle = call->words[1];
    if (!auxiliary || !rectangle) {
        call->words[0] = (uint32)(auxiliary ? paramErr : -0x15e0);
        return 1;
    }
    call->words[0] = noErr;
    return set ? cfp_move(auxiliary + 0x54, rectangle, 8) : cfp_move(rectangle, auxiliary + 0x54, 8);
}

static int carbon_win_GetWindowIdealUserState(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_ideal_state("GetWindowIdealUserState", 0xfe28, false, call);
}

static int carbon_win_SetWindowIdealUserState(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_ideal_state("SetWindowIdealUserState", 0xfea8, true, call);
}

static int carbon_win_InternalMonitorDesktopListChanged(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("InternalMonitorDesktopListChanged", 0x19244, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 zone, system_zone;
    if (!cfp_private(&reference, 0x1aa10, NULL, 0, &zone) || !cfp_private(&reference, 0x1aa28, NULL, 0, &system_zone) ||
        !cfp_private(&reference, 0x1aa40, &system_zone, 1, NULL))
        return 0;
    const int updated = cfp_private(&reference, 0x14fd4, NULL, 0, NULL);
    return cfp_private(&reference, 0x1aa40, &zone, 1, NULL) && updated;
}

static int windows_companion_bounds(const ROMlib_carbon_reference* reference, uint32 window, uint32 part, uint32 output,
                                    uint32* result)
{
    if (!output) {
        *result = (uint32)paramErr;
        return 1;
    }
    uint32 region;
    if (!cfp_private(reference, 0x136f8, NULL, 0, &region))
        return 0;
    if (!region) {
        *result = (uint32)memFullErr;
        return cfp_clear(output, sizeof(Rect));
    }

    const uint32 arguments[] = {window, part, region};
    int ok = cfp_private(reference, 0x6458, arguments, NELEM(arguments), result);
    if (ok && !*result) {
        uint32 record;
        ok = cfp_get(region, &record) && cfp_move(output, record + 2, sizeof(Rect));
    }
    const int released = cfp_private(reference, 0x137bc, &region, 1, NULL);
    if (ok && *result)
        ok = cfp_clear(output, sizeof(Rect));
    return released && ok;
}

static int carbon_win_GetWindowBounds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("GetWindowBounds", 0xed90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return windows_companion_bounds(&reference, call->words[0], call->words[1], call->words[2], &call->words[0]);
}

static int carbon_win_GetWindowStructureWidths(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("GetWindowStructureWidths", 0x10258, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], output = call->words[1];
    uint32 auxiliary, region;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    if (!auxiliary || !output) {
        call->words[0] = auxiliary ? (uint32)paramErr : (uint32)-0x15e0;
        return 1;
    }

    Byte* flags = ROMlib_carbon_guest_memory(auxiliary + 0x60, 1, 1);
    if (!flags || !cfp_private(&reference, 0x136f8, NULL, 0, &region))
        return 0;
    if (!region) {
        call->words[0] = (uint32)memFullErr;
        return 1;
    }

    const bool collapsed = (*flags & 1) != 0;
    *flags &= ~1;
    _Alignas(16) Rect structure, content;
    const uint32 structure_region[] = {window, 0x20, region}, content_region[] = {window, 0x21, region};
    uint32 record;
    const int read = cfp_private(&reference, 0x6458, structure_region, NELEM(structure_region), NULL) &&
                     cfp_get(region, &record) && cfp_move(US_TO_SYN68K(&structure), record + 2, sizeof structure) &&
                     cfp_private(&reference, 0x6458, content_region, NELEM(content_region), NULL) &&
                     cfp_get(region, &record) && cfp_move(US_TO_SYN68K(&content), record + 2, sizeof content);
    if (collapsed)
        *flags |= 1;
    if (!cfp_private(&reference, 0x137bc, &region, 1, NULL) || !read)
        return 0;

    call->words[0] = noErr;
    return toolbox_utils_write_half(output, (uint16)(CW(content.top) - CW(structure.top))) &&
           toolbox_utils_write_half(output + 2, (uint16)(CW(content.left) - CW(structure.left))) &&
           toolbox_utils_write_half(output + 4, (uint16)(CW(structure.bottom) - CW(content.bottom))) &&
           toolbox_utils_write_half(output + 6, (uint16)(CW(structure.right) - CW(content.right)));
}

static int carbon_win_IsWindowInStandardState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("IsWindowInStandardState", 0xff2c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], ideal = call->words[1], output = call->words[2];
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    call->words[0] = 0;
    if (!auxiliary)
        return 1;

    _Alignas(16) uint32 standard[2] = {0}, current[2];
    const uint32 standard_address = US_TO_SYN68K(standard);
    if (ideal) {
        uint32 size;
        if (!cfp_get(ideal, &size))
            return 0;
        const uint32 arguments[] = {auxiliary, size, standard_address};
        if (!cfp_private(&reference, 0x100b4, arguments, NELEM(arguments), NULL))
            return 0;
    }
    else {
        uint32 state, data;
        if (!cfp_get(window + 0x82, &state) || !cfp_get(state, &data) ||
            (data && !cfp_move(standard_address, data + 8, sizeof standard)))
            return 0;
    }
    if (output && !cfp_move(output, standard_address, sizeof standard))
        return 0;

    const uint32 bounds[] = {window, US_TO_SYN68K(current)};
    uint32 near;
    if (!cfp_private(&reference, 0x14588, bounds, NELEM(bounds), NULL))
        return 0;
    for (unsigned i = 0; i < NELEM(standard); ++i) {
        const uint32 pair[] = {CL(standard[i]), CL(current[i])};
        if (!cfp_private(&reference, 0x10054, pair, NELEM(pair), &near))
            return 0;
        if (!(Byte)near)
            return 1;
    }
    call->words[0] = 1;
    return 1;
}

static int carbon_win_GetWindowContentColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("GetWindowContentColor", 0xd31c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[1];
    uint32 auxiliary, status;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }
    const uint32 read[] = {auxiliary, 0x77726762, output};
    if (!cfp_private(&reference, 0xd75c, read, NELEM(read), &status))
        return 0;
    if (status) {
        uint32 background;
        if (!toolbox_utils_write_half(output, UINT16_MAX) || !toolbox_utils_write_half(output + 2, UINT16_MAX) ||
            !toolbox_utils_write_half(output + 4, UINT16_MAX) || !cfp_get(auxiliary + 0x40, &background))
            return 0;
        if (background == cfp_toc(&reference, 0x604))
            status = noErr;
    }
    call->words[0] = status;
    return 1;
}

static int carbon_win_SetWindowContentColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("SetWindowContentColor", 0xd234, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 color = call->words[1], creator = 0x6d616373, color_tag = 0x77726762;
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }

    const uint32 remove_pattern[] = {auxiliary, 1}, remove_theme[] = {auxiliary, creator, 0x7774686d};
    uint16 red, green, blue;
    if (!cfp_private(&reference, 0xd3c0, remove_pattern, NELEM(remove_pattern), NULL) ||
        !cfp_private(&reference, 0x2678, remove_theme, NELEM(remove_theme), NULL) ||
        !toolbox_utils_read_half(color, &red) || !toolbox_utils_read_half(color + 2, &green) ||
        !toolbox_utils_read_half(color + 4, &blue))
        return 0;

    call->words[0] = noErr;
    if (red == UINT16_MAX && green == UINT16_MAX && blue == UINT16_MAX) {
        const uint32 clear[] = {auxiliary, creator, color_tag};
        return cfp_private(&reference, 0x2678, clear, NELEM(clear), NULL) &&
               cfp_write(auxiliary + 0x40, cfp_toc(&reference, 0x604));
    }
    const uint32 set[] = {auxiliary, color_tag, color};
    if (!cfp_private(&reference, 0xd674, set, NELEM(set), &call->words[0]))
        return 0;
    return call->words[0] || cfp_write(auxiliary + 0x40, cfp_toc(&reference, 0x644));
}

static int windows_companion_set_floating_visibility(const ROMlib_carbon_reference* reference, uint32 window,
                                                     uint32 auxiliary, bool show)
{
    const uint32 show_hide[] = {window, show}, activate[] = {auxiliary, show};
    const uint32 saved_visibility = 0x77667669;
    if (show) {
        _Alignas(16) Byte visible = 1;
        const uint32 query[] = {auxiliary, saved_visibility, US_TO_SYN68K(&visible)};
        uint32 status;
        if (!cfp_private(reference, 0xa388, query, NELEM(query), &status))
            return 0;
        if ((status || visible) && (!cfp_private(reference, 0x1bf10, show_hide, NELEM(show_hide), NULL) ||
                                    !cfp_private(reference, 0x8264, activate, NELEM(activate), NULL)))
            return 0;
        const uint32 remove[] = {auxiliary, 0x6d616373, saved_visibility};
        return status || cfp_private(reference, 0x2678, remove, NELEM(remove), NULL);
    }

    Byte visible, highlighted;
    if (!toolbox_utils_read_byte(window + 0x6e, &visible))
        return 0;
    _Alignas(16) Byte previous = visible != 0;
    const uint32 set[] = {auxiliary, saved_visibility, US_TO_SYN68K(&previous)};
    if (!cfp_private(reference, 0xa350, set, NELEM(set), NULL) || !toolbox_utils_read_byte(window + 0x6e, &visible))
        return 0;
    if (!visible)
        return 1;
    return toolbox_utils_read_byte(window + 0x6f, &highlighted) &&
           (!highlighted || cfp_private(reference, 0x8264, activate, NELEM(activate), NULL)) &&
           cfp_private(reference, 0x1bf10, show_hide, NELEM(show_hide), NULL);
}

static int windows_companion_floating_visibility(const char* name, uint32 offset, bool show,
                                                 ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    Byte initialized = 0;
    if (!windows_companion_floating_state(&state) || (state && !toolbox_utils_read_byte(state + 0x16, &initialized)))
        return 0;
    if (!initialized) {
        call->words[0] = (uint32)-0x15e9;
        return 1;
    }
    Byte* visible = ROMlib_carbon_guest_memory(state + 0x15, 1, 1);
    if (!visible)
        return 0;
    call->words[0] = noErr;
    if ((*visible != 0) == show)
        return 1;

    uint32 window;
    if (!cfp_get(0x9d6, &window))
        return 0;
    if (show)
        *visible = 1;
    while (window) {
        uint32 auxiliary, window_class = 6;
        if (!windows_companion_aux(&reference, window, &auxiliary) ||
            (auxiliary && !cfp_get(auxiliary + 0x14, &window_class)))
            return 0;
        if (window_class == 5) {
            if (!windows_companion_set_floating_visibility(&reference, window, auxiliary, show))
                return 0;
        }
        else if (!show || window_class == 6)
            break;
        if (!cfp_get(window + 0x90, &window))
            return 0;
    }
    if (!show) {
        if (!windows_companion_floating_state(&state))
            return 0;
        visible = ROMlib_carbon_guest_memory(state + 0x15, 1, 1);
        if (!visible)
            return 0;
        *visible = 0;
    }
    return 1;
}

static int carbon_win_ShowFloatingWindows(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_floating_visibility("ShowFloatingWindows", 0x86d8, true, call);
}

static int carbon_win_HideFloatingWindows(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_floating_visibility("HideFloatingWindows", 0x87fc, false, call);
}

static int windows_companion_update_floating_activation(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 front, auxiliary;
    if (!cfp_private(&reference, 0x8cf4, NULL, 0, &front))
        return 0;
    if (!front)
        return 1;
    if (!windows_companion_aux(&reference, front, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;

    uint32 state;
    Byte initialized, active;
    uint16 kind;
    if (!windows_companion_floating_state(&state) || !toolbox_utils_read_byte(state + 0x16, &initialized) ||
        !toolbox_utils_read_byte(state + 0x17, &active) || !toolbox_utils_read_half(auxiliary + 0x1c, &kind))
        return 0;
    const uint32 activate = kind != 0;
    return !initialized || ((active != 0) == activate) || cfp_private(&reference, 0x8b0c, &activate, 1, NULL);
}

static int carbon_win_ActivateFloatingWindows(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_update_floating_activation("ActivateFloatingWindows", 0x8954, call);
}

static int carbon_win_DeactivateFloatingWindows(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_update_floating_activation("DeactivateFloatingWindows", 0x8a30, call);
}

static int carbon_win_InitFloatingWindows(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("InitFloatingWindows", 0x141fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte initialized;
    if (!toolbox_utils_read_byte(0x8f2, &initialized))
        return 0;
    if (!initialized) {
        call->words[0] = (uint32)-0x15e8;
        return 1;
    }

    uint32 state;
    if (!cfp_private(&reference, 0x1cc00, NULL, 0, NULL) || !windows_companion_floating_state(&state))
        return 0;
    Byte* supports_floating = ROMlib_carbon_guest_memory(state + 0x16, 1, 1);
    if (!supports_floating)
        return 0;
    *supports_floating = 1;
    call->words[0] = noErr;
    return 1;
}

static int windows_companion_notification(const char* name, uint32 offset, bool install, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], tag = 0x776e7473;
    _Alignas(16) uint32 list = 0, entry[] = {CL(call->words[1]), CL(call->words[2]), CL(call->words[3])};
    const uint32 list_address = US_TO_SYN68K(&list), entry_address = US_TO_SYN68K(entry);
    uint32 auxiliary, status;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }

    const uint32 property[] = {auxiliary, tag, list_address};
    if (!cfp_private(&reference, 0x13bf0, property, NELEM(property), &status))
        return 0;
    if (install && status) {
        const uint32 allocate[] = {12, 2, 0x77696e64, tag, list_address};
        if (!cfp_private(&reference, 0x1a920, allocate, NELEM(allocate), &status))
            return 0;
        if (!status) {
            if (!cfp_private(&reference, 0x13bb8, property, NELEM(property), &status))
                return 0;
            const uint32 temporary = CL(list);
            if (status && !cfp_private(&reference, 0x1c210, &temporary, 1, NULL))
                return 0;
        }
    }
    call->words[0] = status;
    if (status)
        return 1;

    const uint32 stack = CL(list);
    if (install) {
        const uint32 append[] = {stack, (uint32)-2, entry_address};
        return cfp_private(&reference, 0x1cbe8, append, NELEM(append), &call->words[0]);
    }

    _Alignas(16) uint32 position = CL(1);
    const uint32 search[] = {stack, entry_address, US_TO_SYN68K(&position), cfp_toc(&reference, 0x70c)};
    if (!cfp_private(&reference, 0x1cbd0, search, NELEM(search), &status))
        return 0;
    if (!(Byte)status) {
        call->words[0] = (uint32)-0x29a;
        return 1;
    }

    const uint32 remove[] = {stack, CL(position)};
    uint32 count;
    if (!cfp_private(&reference, 0x1bf70, remove, NELEM(remove), NULL) ||
        !cfp_private(&reference, 0x1bd60, &stack, 1, &count))
        return 0;
    const uint32 delete_property[] = {window, tag};
    return count || (cfp_private(&reference, 0x3078, delete_property, NELEM(delete_property), NULL) &&
                     cfp_private(&reference, 0x1c210, &stack, 1, NULL));
}

static int carbon_win_RegisterWindowNotificationProc(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_notification("RegisterWindowNotificationProc", 0x1381c, true, call);
}

static int carbon_win_UnregisterWindowNotificationProc(ROMlib_carbon_ppc_frame* call)
{
    return windows_companion_notification("UnregisterWindowNotificationProc", 0x13950, false, call);
}

static int carbon_win_SetWindowBounds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("SetWindowBounds", 0xee64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], region = call->words[1], bounds = call->words[2];
    const uint16 part = (uint16)region;
    call->words[0] = (uint32)paramErr;
    if (!bounds || (part != 0x20 && part != 0x21))
        return 1;

    uint16 input[4];
    for (unsigned i = 0; i < NELEM(input); ++i)
        if (!toolbox_utils_read_half(bounds + 2 * i, &input[i]))
            return 0;
    int32 top = (int16)input[0], left = (int16)input[1];
    int32 height = (int16)input[2] - top, width = (int16)input[3] - left;
    uint32 empty;
    if (!cfp_private(&reference, 0x1b628, &bounds, 1, &empty))
        return 0;
    if ((Byte)empty)
        return 1;

    uint32 auxiliary;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }

    _Alignas(4) Rect existing, content;
    if (!windows_companion_bounds(&reference, window, region, US_TO_SYN68K(&existing), &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    const uint32 get_content[] = {window, US_TO_SYN68K(&content)};
    if (!cfp_private(&reference, 0x14588, get_content, NELEM(get_content), NULL))
        return 0;
    const int32 content_top = (int16)CW(content.top), content_left = (int16)CW(content.left);
    const int32 content_height = (int16)CW(content.bottom) - content_top;
    const int32 content_width = (int16)CW(content.right) - content_left;
    if (part == 0x20) {
        const int32 top_border = content_top - (int16)CW(existing.top);
        const int32 left_border = content_left - (int16)CW(existing.left);
        top += top_border;
        left += left_border;
        height -= top_border + (int16)CW(existing.bottom) - (int16)CW(content.bottom);
        width -= left_border + (int16)CW(existing.right) - (int16)CW(content.right);
    }
    const bool resize = (int16)height != content_height || (int16)width != content_width;
    const uint32 apply[] = {auxiliary, (uint32)left, (uint32)top, (uint32)height, (uint32)width, 0, resize};
    return cfp_private(&reference, 0x10c70, apply, NELEM(apply), NULL);
}

static int carbon_win_MoveWindowStructure(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("MoveWindowStructure", 0x10b34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0];
    const uint32 left = call->words[1], top = call->words[2];
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)-0x15e0;
        return 1;
    }
    if (!cfp_private(&reference, 0x8bec, NULL, 0, NULL))
        return 0;
    _Alignas(4) Rect structure, content;
    uint32 status;
    if (!windows_companion_bounds(&reference, window, 0x20, US_TO_SYN68K(&structure), &status) ||
        !windows_companion_bounds(&reference, window, 0x21, US_TO_SYN68K(&content), &status))
        return 0;
    const uint32 apply[] = {auxiliary,
                            left + (int16)CW(content.left) - (int16)CW(structure.left),
                            top + (int16)CW(content.top) - (int16)CW(structure.top),
                            0,
                            0,
                            0,
                            0};
    call->words[0] = noErr;
    return cfp_private(&reference, 0x10c70, apply, NELEM(apply), NULL);
}

static int carbon_win_ResizeWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = windows_companion_reference("ResizeWindow", 0xf450, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], output = call->words[3];
    if (!cfp_private(&reference, 0x8bec, NULL, 0, NULL))
        return 0;
    uint32 auxiliary;
    if (!windows_companion_aux(&reference, window, &auxiliary))
        return 0;
    if (!auxiliary || !output) {
        call->words[0] = 0;
        return 1;
    }
    _Alignas(4) uint32 point = CL(call->words[1]);
    const uint32 track[] = {window, 12, US_TO_SYN68K(&point), call->words[2], output};
    if (!cfp_private(&reference, 0xf038, track, NELEM(track), &call->words[0]))
        return 0;
    if (!(Byte)call->words[0])
        return 1;
    uint16 bounds[4];
    for (unsigned i = 0; i < NELEM(bounds); ++i)
        if (!toolbox_utils_read_half(output + 2 * i, &bounds[i]))
            return 0;
    const uint32 resize[] = {window, (uint32)((int16)bounds[3] - (int16)bounds[1]),
                             (uint32)((int16)bounds[2] - (int16)bounds[0]), 1};
    return cfp_private(&reference, 0x1c3f0, resize, NELEM(resize), NULL);
}

#endif
