/*+===================================================================
  File:      window_definitions_companion.h

  Summary:   System 9 window definition message dispatch and window state.

  Origin:    System 9 WindowDefinitions fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_WINDOW_DEFINITIONS_COMPANION_H
#define ROMAW_CARBON_WINDOW_DEFINITIONS_COMPANION_H

enum carbon_window_style { wdef_document, wdef_modal, wdef_plain, wdef_popup, wdef_utility, wdef_side_utility };

static int carbon_wdef_dispatch(uint32 object, int16 message, uint32 parameter, uint32* result)
{
    static const Byte offsets[] = {0x24, 0x28, 0x2c, 0x30, 0x34, 0x38, 0x3c, 0x44,
                                   0x40, 0x20, 0x10, 0x24, 0xc,  0x48, 0x4c};
    *result = 0;
    if (message < 0 || (unsigned)message >= NELEM(offsets))
        return 1;

    uint32 table, descriptor, response = 0;
    if (!cfp_get(object, &table) || !table || !cfp_get(table + offsets[message], &descriptor) || !descriptor)
        return 0;
    void* method = ROMlib_carbon_try_guest_memory(descriptor, 8, 0);
    if (!method)
        return 0;

    uint32 args[] = {object, parameter, 0, 0};
    unsigned count = 2;
    switch (message) {
    case 2:
    case 3:
    case 4:
    case 6:
    case 7:
        count = 1;
        break;
    case 8: {
        uint16 region_code;
        if (!toolbox_utils_read_half(parameter + 4, &region_code) || !cfp_get(parameter, &args[2]))
            return 0;
        args[1] = region_code;
        count = 3;
        break;
    }
    case 9:
    case 10:
        args[1] = (int32)parameter > 0;
        break;
    case 14: {
        Byte flags;
        if (!toolbox_utils_read_byte(parameter + 4, &flags))
            return 0;
        args[1] = flags;
        args[2] = parameter;
        args[3] = parameter + 2;
        count = 4;
        break;
    }
    }
    if (!ROMlib_carbon_invoke_callback(method, args, count, &response))
        return 0;
    if (message == 7) {
        *result = 1;
        return cfp_write(parameter, response);
    }
    if (message == 8)
        *result = response;
    else if (message == 1)
        *result = (int16)response;
    return 1;
}

static int carbon_wdef_window_flag(const ROMlib_carbon_reference* reference, uint32 window, uint32* flags)
{
    _Alignas(16) uint32 attributes = 0;
    const uint32 args[] = {window, US_TO_SYN68K(&attributes)};
    uint32 status;
    if (!cfp_import(reference, 0x44d8, "WindowsLib", "GetWindowAttributes", args, NELEM(args), &status))
        return 0;
    if ((int32)status == -50 || (CL(attributes) & 8))
        *flags |= 0x40;
    return 1;
}

static int carbon_wdef_window_title(const ROMlib_carbon_reference* reference, uint32 window, uint32* flags)
{
    _Alignas(16) uint32 length = 0;
    const uint32 args[] = {window, US_TO_SYN68K(&length)};
    if (!cfp_import(reference, 0x4d90, "WindowsLib", "GetWindowTitleLength", args, NELEM(args), NULL))
        return 0;
    if (length)
        *flags |= 0x80;
    return 1;
}

static int carbon_wdef_window_collapsed(const ROMlib_carbon_reference* reference, uint32 window, uint32* flags)
{
    uint32 collapsed;
    if (!cfp_import(reference, 0x44a8, "AppearanceLib", "IsWindowCollapsed", &window, 1, &collapsed))
        return 0;
    if (collapsed & 0xff)
        *flags |= 0x100;
    return 1;
}

static int carbon_wdef_document_setup(const ROMlib_carbon_reference* reference, uint32 window, uint32 object,
                                      uint16 variant, int16 message, bool* rectangular_structure)
{
    uint32 flags = 0, regular = 0;
    if (!carbon_wdef_window_flag(reference, window, &flags) || !cfp_private(reference, 0x3298, &window, 1, &regular))
        return 0;

    const bool resize = variant & 0x10, border = variant & 1;
    const bool managed = (regular & 0xff) != 0;
    if (border ? (!resize || managed || message == 1 || message == 7)
               : (managed && (message == 0 || message == 2 || message == 11)))
        flags |= 1;
    if (variant & 4)
        flags |= 8;
    if (variant & 2)
        flags |= 0x10;
    Byte go_away;
    if (!toolbox_utils_read_byte(window + 0x70, &go_away))
        return 0;
    if (go_away)
        flags |= 0x20;
    if (!carbon_wdef_window_title(reference, window, &flags) ||
        !carbon_wdef_window_collapsed(reference, window, &flags))
        return 0;
    if (resize)
        flags |= 4;
    const uint32 args[] = {object, window, flags};
    if (!cfp_import(reference, 0x4dd8, "ToolboxUtils", "SetSystemFontForWindow", &window, 1, NULL) ||
        !cfp_private(reference, 0x24e0, args, NELEM(args), NULL))
        return 0;

    const bool adjust_structure = resize && !border && (managed || message == 6) && !(flags & 0x100);
    *rectangular_structure = adjust_structure && message == 2;
    Byte visible;
    if (!toolbox_utils_read_byte(window + 0x6e, &visible))
        return 0;
    return message != 6 || !visible || !resize || (flags & 0x100) || (managed && !adjust_structure) ||
           (cfp_private(reference, 0x32ec, &window, 1, NULL) &&
            cfp_import(reference, 0x4e50, "WindowsLib", "PostDelayedWindowReshape", &window, 1, NULL));
}

static int carbon_wdef_modal_setup(const ROMlib_carbon_reference* reference, uint32 window, uint32 object,
                                   uint16 variant, int16 message)
{
    if (!cfp_import(reference, 0x4dd8, "ToolboxUtils", "SetSystemFontForWindow", &window, 1, NULL))
        return 0;
    const uint16 subtype = variant & 15;
    const bool movable = subtype == 4 || subtype == 5;
    const bool title = subtype == 3 || subtype == 5 || subtype == 6;
    Byte* go_away = ROMlib_carbon_try_guest_memory(window + 0x70, 1, 1);
    if (!go_away)
        return 0;
    if (message == 3)
        *go_away = 0;
    uint32 flags = (variant & 0x10 ? 4 : 0) | (variant & 0x20 ? 0x18 : 0);
    if (!movable && (variant & 0x10) && *go_away)
        flags |= 0x20;
    if (!movable && !(variant & 0x10) && subtype == 6)
        flags |= 1;
    if (title && !carbon_wdef_window_title(reference, window, &flags))
        return 0;
    const uint32 args[] = {object, window, flags, title, movable};
    return cfp_private(reference, 0x3330, args, NELEM(args), NULL);
}

static int carbon_wdef_utility_setup(const ROMlib_carbon_reference* reference, uint32 window, uint32 object,
                                     uint16 variant, bool side)
{
    uint32 flags = (variant & 2 ? 1 : 0) | (variant & 8 ? 8 : 0) | (variant & 4 ? 0x10 : 0) | (variant & 0x10 ? 4 : 0);
    Byte go_away;
    if (!toolbox_utils_read_byte(window + 0x70, &go_away) || !carbon_wdef_window_collapsed(reference, window, &flags))
        return 0;
    if (go_away)
        flags |= 0x20;
    _Alignas(16) Byte threshold[2] = {0};
    const uint32 drop[] = {window, US_TO_SYN68K(threshold)};
    if (!cfp_import(reference, 0x44c0, "WindowsLib", "GetWindowGadgetDropThreshold", drop, NELEM(drop), NULL))
        return 0;
    if (threshold[0])
        flags |= 0x200;
    if ((!side && !carbon_wdef_window_title(reference, window, &flags)) ||
        !carbon_wdef_window_flag(reference, window, &flags))
        return 0;
    const uint32 font[] = {2, UINT32_MAX}, args[] = {object, window, flags, side};
    return cfp_import(reference, 0x44f0, "AppearanceLib", "UseThemeFont", font, NELEM(font), NULL) &&
           cfp_private(reference, 0x3efc, args, NELEM(args), NULL);
}

static int carbon_wdef_entry(ROMlib_carbon_ppc_frame* call, enum carbon_window_style style)
{
    static const char* const names[] = {
        "DocWindowEntry",   "ModalDialogEntry",   "PlainDialogEntry",
        "PopupWindowEntry", "UtilityWindowEntry", "SideUtilityWindowEntry",
    };
    static const uint32 offsets[] = {0x28d8, 0x2b3c, 0x2cb4, 0x2d50, 0x2de8, 0x2f64};
    static const uint32 destructors[] = {0x251c, 0x3398, 0x374c, 0x3b2c, 0x3f40, 0x3f40};
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("WindowDefinitions", names[style], &reference))
        return 0;
    if (reference.code_offset != offsets[style] || reference.code_size != 0x4e88 || !reference.toc ||
        reference.toc_offset != 0 || reference.toc_size != 0x7dc || !call->words[1])
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint16 variant = call->words[0];
    const int16 message = call->words[2];
    const uint32 window = call->words[1], parameter = call->words[3];
    _Alignas(16) Byte object_data[48] = {0}, graphics_state[112] = {0};
    const uint32 object = US_TO_SYN68K(object_data), graphics = US_TO_SYN68K(graphics_state);
    Byte* highlighted = ROMlib_carbon_try_guest_memory(window + 0x6f, 1, 1);
    if (!highlighted)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const Byte previous_highlight = *highlighted;

    const uint32 save[] = {graphics, (int16)message}, restore[] = {graphics, UINT32_MAX};
    if (!cfp_private(&reference, 0x41cc, save, NELEM(save), NULL))
        return 0;
    bool setup;
    bool rectangular_structure = false;
    if (style == wdef_document) {
        setup = carbon_wdef_document_setup(&reference, window, object, variant, message, &rectangular_structure);
    }
    else if (style == wdef_modal) {
        setup = carbon_wdef_modal_setup(&reference, window, object, variant, message);
    }
    else if (style == wdef_plain) {
        const uint32 construct[] = {object, window, 0, (variant & 15) == 1};
        setup = cfp_private(&reference, 0x3708, construct, NELEM(construct), NULL) &&
                cfp_import(&reference, 0x4dd8, "ToolboxUtils", "SetSystemFontForWindow", &window, 1, NULL);
    }
    else if (style == wdef_popup) {
        const uint32 construct[] = {object, window, 0x81};
        setup = cfp_private(&reference, 0x3a7c, construct, NELEM(construct), NULL);
        if (setup) {
            *highlighted = 1;
            setup = cfp_import(&reference, 0x4dd8, "ToolboxUtils", "SetSystemFontForWindow", &window, 1, NULL);
        }
    }
    else {
        if (!(variant & 1))
            *highlighted = 1;
        setup = carbon_wdef_utility_setup(&reference, window, object, variant, style == wdef_side_utility);
    }

    uint32 result;
    bool ok = setup && carbon_wdef_dispatch(object, message, parameter, &result);
    if (ok && rectangular_structure) {
        uint32 region, data;
        _Alignas(16) Rect bounds;
        const uint32 rect = US_TO_SYN68K(&bounds);
        ok = cfp_get(window + 0x76, &region) && region && cfp_get(region, &data) && data &&
             cfp_move(rect, data + 2, sizeof(bounds));
        if (ok) {
            const uint32 args[] = {region, rect};
            ok = cfp_import(&reference, 0x4868, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
        }
    }

    if (style == wdef_popup)
        *highlighted = previous_highlight;
    const uint32 destroy[] = {object, UINT32_MAX};
    uint32 table;
    if (cfp_get(object, &table) && table)
        ok = cfp_private(&reference, destructors[style], destroy, NELEM(destroy), NULL) && ok;
    if (style >= wdef_utility)
        *highlighted = previous_highlight;
    if (!cfp_private(&reference, 0x4224, restore, NELEM(restore), NULL) || !ok)
        return 0;
    call->words[0] = result;
    return 1;
}

#define CARBON_WINDOW_ENTRY(name, kind)                          \
    static int carbon_wdef_##name(ROMlib_carbon_ppc_frame* call) \
    {                                                            \
        return carbon_wdef_entry(call, kind);                    \
    }

CARBON_WINDOW_ENTRY(DocWindowEntry, wdef_document)
CARBON_WINDOW_ENTRY(ModalDialogEntry, wdef_modal)
CARBON_WINDOW_ENTRY(PlainDialogEntry, wdef_plain)
CARBON_WINDOW_ENTRY(PopupWindowEntry, wdef_popup)
CARBON_WINDOW_ENTRY(UtilityWindowEntry, wdef_utility)
CARBON_WINDOW_ENTRY(SideUtilityWindowEntry, wdef_side_utility)
#undef CARBON_WINDOW_ENTRY

#endif
