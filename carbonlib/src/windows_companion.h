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

#endif
