/*+===================================================================
  File:      navigation_real_companion.h

  Summary:   Native System 9 Navigation Real operations.

  Classes:   None.

  Functions: Private Navigation Real PowerPC frame handlers.

  Origin:    System 9 Navigation Real fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_NAVIGATION_REAL_COMPANION_H
#define ROMAW_CARBON_NAVIGATION_REAL_COMPANION_H

static int navigation_real_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                               ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Navigation Real", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x95dd4 && reference->toc &&
        reference->toc_offset == 0x8000 && reference->toc_size == 0xabb4)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

typedef struct {
    _Alignas(8) Byte storage[0x40];
} navigation_panel_scope;

static bool navigation_panel_enter(const ROMlib_carbon_reference* ref, navigation_panel_scope* scope, uint32 panel)
{
    memset(scope, 0, sizeof *scope);
    const uint32 arguments[] = {US_TO_SYN68K(scope), panel};
    return cfp_private(ref, 0x50e90, arguments, NELEM(arguments), NULL);
}

static bool navigation_panel_leave(const ROMlib_carbon_reference* ref, navigation_panel_scope* scope)
{
    const uint32 arguments[] = {US_TO_SYN68K(scope), UINT32_MAX};
    return cfp_private(ref, 0x51074, arguments, NELEM(arguments), NULL);
}

static bool navigation_panel_member(const ROMlib_carbon_reference* ref, uint32 field, uint32* value)
{
    uint32 slot, panel;
    return cfp_get(US_TO_SYN68K(ref->toc) - 0x75d4, &slot) && slot && cfp_get(slot, &panel) && panel &&
           cfp_get(panel + field, value);
}

static bool navigation_panel_method(uint32 object, uint32 method, const uint32* args, unsigned count, uint32* answer)
{
    uint32 table, procedure;
    return object && cfp_get(object, &table) && table && cfp_get(table + method, &procedure) && procedure &&
           cfp_callback(procedure, args, count, answer);
}

static int navigation_panel_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

static int carbon_navigation_real_GetBoundsNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetBoundsNavigationPanel", 0x51a30, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], output = call->words[1];
    uint32 top_left;
    return panel && cfp_move(output, panel + 0x1c0, sizeof(Rect)) && cfp_get(output, &top_left) &&
           navigation_panel_result(call, top_left);
}

static int carbon_navigation_real_AdjustRectNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("AdjustRectNavigationPanel", 0x51a64, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], bounds = call->words[1];
    if (!panel || !ROMlib_carbon_guest_memory(bounds, sizeof(Rect), 0))
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view, primary, list, path;
    bool completed = navigation_panel_member(&ref, 0x26, &view) && view && cfp_get(view + 0x1c, &primary) &&
                     cfp_get(view + 0x10, &list) && cfp_get(view + 0x18, &path);
    if (completed && primary && list && path) {
        const uint32 arguments[] = {view, bounds};
        completed = cfp_move(panel + 0x1c0, bounds, sizeof(Rect)) &&
                    cfp_private(&ref, 0x5c6b4, arguments, NELEM(arguments), NULL);
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_GetThreadCountNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetThreadCountNavigationPanel", 0x51830, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 counter;
    uint16 count;
    const bool completed =
        cfp_get(US_TO_SYN68K(ref.toc) - 0x7340, &counter) && counter && toolbox_utils_read_half(counter, &count);
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, (int16)count);
}

static int carbon_navigation_real_GetCurrentNumItemsNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        navigation_real_companion_reference("GetCurrentNumItemsNavigationPanel", 0x51f38, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], output = call->words[1];
    if (!panel || !ROMlib_carbon_guest_memory(output, 4, 1))
        return navigation_panel_result(call, paramErr);
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view, list = 0;
    bool completed = navigation_panel_member(&ref, 0x26, &view) && (!view || cfp_get(view + 0x10, &list));
    if (completed && list) {
        uint32 collection, count;
        completed = cfp_get(list + 0x9a, &collection) &&
                    navigation_panel_method(collection, 0xc, &collection, 1, &count) && cfp_write(output, count);
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, noErr);
}

static int carbon_navigation_real_GetScanStateNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetScanStateNavigationPanel", 0x51ef0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], output = call->words[1];
    Byte* scanning = ROMlib_carbon_guest_memory(output, 1, 1);
    if (!panel || !scanning)
        return navigation_panel_result(call, paramErr);
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view, active;
    const bool completed = navigation_panel_member(&ref, 0x2a, &view) && view && cfp_get(view + 0xf6, &active);
    if (completed)
        *scanning = active != 0;
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, noErr);
}

static int carbon_navigation_real_SetCallBackUDNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("SetCallBackUDNavigationPanel", 0x52254, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    if (!panel)
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    const bool completed = cfp_write(panel + 0x1f6, call->words[1]);
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int navigation_panel_set_visibility(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset,
                                           uint32 worker, uint32 flag)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    Byte* value = panel ? ROMlib_carbon_guest_memory(panel + flag, 1, 1) : NULL;
    if (!value)
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view;
    bool completed = navigation_panel_member(&ref, 0x26, &view);
    if (completed && view) {
        const uint32 arguments[] = {view, call->words[1]};
        completed = cfp_private(&ref, worker, arguments, NELEM(arguments), NULL);
    }
    if (completed)
        *value = (Byte)call->words[1];
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_EnableNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_set_visibility(call, "EnableNavigationPanel", 0x51968, 0x5db64, 0x207);
}

static int carbon_navigation_real_ShowHideNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_set_visibility(call, "ShowHideNavigationPanel", 0x51988, 0x5d748, 0x206);
}

static int carbon_navigation_real_GetLocationNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetLocationNavigationPanel", 0x51e0c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (!ROMlib_carbon_guest_memory(output, 8, 1))
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 view;
    bool completed = navigation_panel_member(&ref, 0x2a, &view);
    if (completed && view) {
        const uint32 arguments[] = {view, output};
        completed = cfp_private(&ref, 0x25e24, arguments, NELEM(arguments), NULL);
    }
    else if (completed)
        completed = cfp_write(output, TICK("null")) && cfp_write(output + 4, 0);
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_SetFilterNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("SetFilterNavigationPanel", 0x520cc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], filter = call->words[1];
    if (!panel)
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view, list;
    bool completed = cfp_write(panel + 0x1d6, filter) && navigation_panel_member(&ref, 0x26, &view) && view &&
                     cfp_write(view + 0x24, filter) && cfp_get(view + 0x20, &list);
    if (completed && list)
        completed = cfp_private(&ref, 0x2482c, &list, 1, NULL);
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_ResetViewFontNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("ResetViewFontNavigationPanel", 0x5216c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 list, controls;
    const bool completed =
        navigation_panel_member(&ref, 0x2a, &list) && list && cfp_private(&ref, 0x2d820, &list, 1, NULL) &&
        navigation_panel_member(&ref, 0x26, &controls) && controls && cfp_private(&ref, 0x5b6a0, &controls, 1, NULL);
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, noErr);
}

static bool navigation_real_version_supported(const ROMlib_carbon_reference* ref, bool* supported)
{
    _Alignas(8) uint32 version = 0;
    const uint32 result = US_TO_SYN68K(&version);
    const uint32 system[] = {TICK("sysv"), result};
    const uint32 appearance[] = {TICK("apvr"), result};
    uint32 status;
    *supported = false;
    if (!cfp_private(ref, 0x88c50, system, NELEM(system), &status))
        return false;
    if ((OSErr)status || (int32)CL(version) < 0x870)
        return true;
    if (!cfp_private(ref, 0x88c50, appearance, NELEM(appearance), &status))
        return false;
    *supported = !(OSErr)status && (int32)CL(version) >= 0x101;
    return true;
}

static int carbon_navigation_real___NavServicesCanRun(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavServicesCanRun", 0x7520, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool supported;
    return navigation_real_version_supported(&ref, &supported) && navigation_panel_result(call, supported);
}

static int carbon_navigation_real___NavDisposeReply(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavDisposeReply", 0x75bc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    bool supported;
    if (!navigation_real_version_supported(&ref, &supported))
        return 0;
    if (!supported)
        return navigation_panel_result(call, (uint32)-5696);

    const uint32 reply = call->words[0];
    if (!ROMlib_carbon_guest_memory(reply, 0x1c, 1))
        return navigation_panel_result(call, paramErr);
    const uint32 selection = reply + 6, name = reply + 0x14;
    uint32 translation;
    if (!cfp_get(reply + 0x10, &translation))
        return 0;
    return cfp_private(&ref, 0x88d58, &selection, 1, NULL) && cfp_private(&ref, 0x88d58, &name, 1, NULL) &&
           (!translation ||
            (cfp_private(&ref, 0x88a58, &translation, 1, NULL) && cfp_private(&ref, 0x88968, &translation, 1, NULL))) &&
           navigation_panel_result(call, noErr);
}

static int carbon_navigation_real___NavLibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavLibraryVersion", 0x7648, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope = {0};
    const uint32 context = US_TO_SYN68K(&scope);
    if (!cfp_private(&ref, 0x50e4c, &context, 1, NULL))
        return 0;
    uint32 slot, resource_owner, version = 0;
    bool completed = cfp_get(US_TO_SYN68K(ref.toc) - 0x7610, &slot) && slot && cfp_get(slot, &resource_owner);
    if (completed && resource_owner) {
        uint32 resource;
        const uint32 arguments[] = {resource_owner, TICK("nvrs"), (int32)-20481};
        completed = cfp_private(&ref, 0xeda8, arguments, NELEM(arguments), &resource);
        if (completed && resource && !C_ResError()) {
            uint32 extent;
            const Byte* bytes = cfp_handle_data(resource, &extent, 0);
            if (bytes && extent >= 4)
                completed = cfp_get(US_TO_SYN68K(bytes), &version);
            completed = cfp_private(&ref, 0x88d40, &resource, 1, NULL) && completed;
        }
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, version);
}

static int carbon_navigation_real___NavHasPreview(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavHasPreview", 0x9e90, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return navigation_panel_result(call, paramErr);

    _Alignas(8) AEDesc file = {0};
    _Alignas(8) FSSpec spec;
    _Alignas(8) uint32 type = CL(TICK("fss "));
    const uint32 descriptor = US_TO_SYN68K(&file), address = US_TO_SYN68K(&spec);
    const uint32 coerce[] = {call->words[0], TICK("fss "), descriptor};
    uint32 status;
    if (!cfp_private(&ref, 0x88cc8, coerce, NELEM(coerce), &status))
        return 0;
    bool completed = true;
    if (!(OSErr)status) {
        const uint32 decode[] = {descriptor, US_TO_SYN68K(&type), address, sizeof spec, 0};
        completed = cfp_private(&ref, 0x59980, decode, NELEM(decode), &status);
        if (completed && !(OSErr)status) {
            const uint32 inspect[] = {address, call->words[1]};
            completed = cfp_private(&ref, 0xf494, inspect, NELEM(inspect), &status);
        }
    }
    return cfp_private(&ref, 0x88d58, &descriptor, 1, NULL) && completed && navigation_panel_result(call, status);
}

static int carbon_navigation_real_DisposeNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("DisposeNavigationPanel", 0x51878, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    if (!panel)
        return 1;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 child;
    bool completed = navigation_panel_member(&ref, 0x18c, &child);
    if (completed && child) {
        const uint32 dispose[] = {child, 1};
        completed = navigation_panel_method(child, 8, dispose, NELEM(dispose), NULL);
    }
    const uint32 dispose[] = {panel, 1};
    return navigation_panel_leave(&ref, &scope) && completed &&
           navigation_panel_method(panel, 8, dispose, NELEM(dispose), NULL);
}

static int carbon_navigation_real_ActivateNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("ActivateNavigationPanel", 0x51948, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const Byte active = (Byte)call->words[1];
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 controls;
    bool completed = cfp_private(&ref, active ? 0x66b0c : 0x66cc0, NULL, 0, NULL) &&
                     cfp_private(&ref, active ? 0x64320 : 0x64ac8, NULL, 0, NULL) &&
                     navigation_panel_member(&ref, 0x26, &controls);
    if (completed && controls) {
        const uint32 arguments[] = {controls, active};
        completed = cfp_private(&ref, 0x5d9b4, arguments, NELEM(arguments), NULL);
    }
    if (completed) {
        Byte* foreground = (Byte*)ref.toc + 0x449c;
        *foreground = active;
        completed = !active || cfp_private(&ref, 0x4c54, NULL, 0, NULL);
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_KeyDownNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("KeyDownNavigationPanel", 0x519f0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 controls, list = 0, handled = 0;
    bool completed = cfp_private(&ref, 0x4c54, NULL, 0, NULL) && navigation_panel_member(&ref, 0x26, &controls) &&
                     (!controls || cfp_get(controls + 0x10, &list));
    if (completed && list) {
        const uint32 arguments[] = {list, call->words[1]};
        completed = cfp_private(&ref, 0x2a6ac, arguments, NELEM(arguments), &handled);
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, handled);
}

static int carbon_navigation_real_RedrawNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("RedrawNavigationPanel", 0x519a8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    const Byte* visible = panel ? ROMlib_carbon_guest_memory(panel + 0x206, 1, 0) : NULL;
    if (!visible)
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 controls, list;
    bool completed = true;
    if (*visible) {
        completed = navigation_panel_member(&ref, 0x26, &controls) && navigation_panel_member(&ref, 0x2a, &list);
        if (completed && controls && list) {
            const uint32 arguments[] = {controls, 1, 1, 1};
            completed = cfp_private(&ref, 0x25ed8, &list, 1, NULL) &&
                        cfp_private(&ref, 0x5d890, arguments, NELEM(arguments), NULL);
        }
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_CheckTypeSelectNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("CheckTypeSelectNavigationPanel", 0x519d0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 controls, list;
    const bool completed = navigation_panel_member(&ref, 0x26, &controls) && controls &&
                           cfp_get(controls + 0x10, &list) && list && cfp_private(&ref, 0x2a624, &list, 1, NULL);
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real___NavGetDefaultDialogOptions(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavGetDefaultDialogOptions", 0x7c88, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 address = call->words[0];
    Byte* options = address ? ROMlib_carbon_guest_memory(address, 0x612, 1) : NULL;
    if (!options)
        return navigation_panel_result(call, paramErr);
    if (!cfp_write(address + 2, 0xe4))
        return 0;
    memset(options, 0, 2);
    memset(options + 6, 0xff, 4);
    for (unsigned index = 0; index < 6; ++index)
        options[0xa + index * 0x100] = 0;
    memset(options + 0x60a, 0, 8);
    return navigation_panel_result(call, noErr);
}

static int carbon_navigation_real___NavCreatePreviewReference(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavCreatePreviewReference", 0x9c8c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 size = 0x25c;
    uint32 object;
    if (!cfp_private(&ref, 0x370fc, &size, 1, &object))
        return 0;
    return (!object || cfp_private(&ref, 0xf564, &object, 1, NULL)) && navigation_panel_result(call, object);
}

static int carbon_navigation_real___NavSetupPreview(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavSetupPreview", 0x9ccc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {call->words[0], call->words[2], call->words[1],
                           call->words[3], call->words[4], call->words[5]};
    uint32 result;
    return navigation_panel_method(args[0], 0xc, args, NELEM(args), &result) && navigation_panel_result(call, result);
}

static int carbon_navigation_real___NavDisposePreviewReference(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavDisposePreviewReference", 0x9d5c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], args[] = {object, 1};
    return !object || navigation_panel_method(object, 8, args, NELEM(args), NULL);
}

static int carbon_navigation_real___NavCreatePreview(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavCreatePreview", 0x9d94, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    AEDesc descriptor = {0};
    uint32 type = CL(TICK("fss "));
    const uint32 descriptor_address = US_TO_SYN68K(&descriptor);
    const uint32 coerce[] = {call->words[0], TICK("fss "), descriptor_address};
    uint32 result;
    bool completed = cfp_private(&ref, 0x88cc8, coerce, NELEM(coerce), &result);
    if (completed && !(int16)result) {
        FSSpec spec;
        const uint32 spec_address = US_TO_SYN68K(&spec);
        const uint32 extract[] = {descriptor_address, US_TO_SYN68K(&type), spec_address, sizeof spec, 0};
        completed = cfp_private(&ref, 0x59980, extract, NELEM(extract), &result);
        if (completed && !(int16)result) {
            const uint32 create[] = {spec_address, call->words[1], call->words[2], call->words[3]};
            completed = cfp_private(&ref, 0x10140, create, NELEM(create), &result);
        }
    }
    return cfp_private(&ref, 0x88d58, &descriptor_address, 1, NULL) && completed &&
           navigation_panel_result(call, result);
}

static int carbon_navigation_real_StartNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("StartNavigationPanel", 0x51920, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {call->words[0], call->words[1], 0, call->words[2]};
    uint32 result;
    return cfp_private(&ref, 0x4ab68, args, NELEM(args), &result) && navigation_panel_result(call, result);
}

static int carbon_navigation_real_GetSelectionNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetSelectionNavigationPanel", 0x51aa4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 selection, output;
    return cfp_private(&ref, 0x4b7ec, call->words, 2, &selection) &&
           cfp_private(&ref, 0x24de0, &selection, 1, &output) && navigation_panel_result(call, output);
}

static int carbon_navigation_real_SetLocationNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("SetLocationNavigationPanel", 0x51e2c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {call->words[0], call->words[1], 0};
    uint32 result;
    return cfp_private(&ref, 0x4cb40, args, NELEM(args), &result) && navigation_panel_result(call, result);
}

static int carbon_navigation_real_RefreshNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("RefreshNavigationPanel", 0x5202c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    if (!panel)
        return 0;
    AEDesc location = {0};
    uint32 descriptor_address = US_TO_SYN68K(&location);
    if (!cfp_private(&ref, 0x6d7ac, &descriptor_address, 1, NULL))
        return 0;
    const uint32 dispose[] = {descriptor_address, UINT32_MAX};
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel)) {
        cfp_private(&ref, 0x6d7c4, dispose, NELEM(dispose), NULL);
        return 0;
    }
    uint32 slot, active;
    Byte* mode = NULL;
    Byte temporary;
    if (cfp_get(US_TO_SYN68K(ref.toc) - 0x75d4, &slot) && slot && cfp_get(slot, &active) && active &&
        active <= UINT32_MAX - 0x195 && toolbox_utils_read_byte(US_TO_SYN68K(ref.toc) - 0x6b0e, &temporary))
        mode = ROMlib_carbon_guest_memory(active + 0x195, 1, 1);
    bool completed = false;
    if (mode) {
        const Byte previous = *mode;
        *mode = temporary;
        const uint32 args[] = {panel, descriptor_address, 0};
        completed = cfp_private(&ref, 0x4ca20, args, 2, NULL) && cfp_private(&ref, 0x4cb40, args, NELEM(args), NULL);
        *mode = previous;
    }
    const bool left = navigation_panel_leave(&ref, &scope);
    return cfp_private(&ref, 0x6d7c4, dispose, NELEM(dispose), NULL) && left && completed &&
           navigation_panel_result(call, noErr);
}

static bool navigation_original_preview_method(const ROMlib_carbon_reference* ref, uint32 object, uint32 slot,
                                               uint32 descriptor, uint32 worker)
{
    uint32 table, target;
    return object && cfp_get(object, &table) && table == US_TO_SYN68K(ref->toc) + 0x4c58 &&
           cfp_get(table + slot, &target) && cfp_is_original_callback(ref, target, descriptor - 0x8000, worker);
}

static int carbon_navigation_real___NavDrawPreview(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavDrawPreview", 0x9d04, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    uint32 result;
    if (!navigation_original_preview_method(&ref, object, 0x10, 0x1d9c, 0xffc4))
        return navigation_panel_method(object, 0x10, call->words, 3, &result) && navigation_panel_result(call, result);
    const uint32 rectangle = object + 0x4e;
    if ((Byte)call->words[2] && !cfp_private(&ref, 0x89220, &rectangle, 1, NULL))
        return 0;
    return navigation_panel_method(object, 0x2c, call->words, 2, &result) && navigation_panel_result(call, result);
}

static int carbon_navigation_real___NavHandlePreviewEvent(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("__NavHandlePreviewEvent", 0x9d30, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], event = call->words[1];
    uint32 result;
    if (!navigation_original_preview_method(&ref, object, 0x14, 0x1d94, 0x1001c))
        return navigation_panel_method(object, 0x14, call->words, 2, &result) && navigation_panel_result(call, result);
    if (!event)
        return navigation_panel_result(call, 0);
    uint32 component;
    Byte ready, handled = 0;
    if (!cfp_get(object + 0x256, &component) || !toolbox_utils_read_byte(object + 0x25a, &ready))
        return 0;
    const uint32 args[] = {component, event, US_TO_SYN68K(&handled)};
    return (!component || !ready || cfp_private(&ref, 0x89238, args, NELEM(args), NULL)) &&
           navigation_panel_result(call, handled);
}

static int navigation_real_preview_area(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool set)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], area = call->words[1];
    const uint32 method = set ? 0x20 : 0x1c;
    uint32 result;
    if (!navigation_original_preview_method(&ref, object, method, set ? 0x1d7c : 0x1d84, set ? 0x109a4 : 0x10978))
        return navigation_panel_method(object, method, call->words, 2, &result) &&
               navigation_panel_result(call, result);
    if (!area)
        return navigation_panel_result(call, paramErr);
    const uint32 rectangle = object + 0x4e;
    return cfp_move(set ? rectangle : area, set ? area : rectangle, sizeof(Rect)) &&
           navigation_panel_result(call, noErr);
}

static int carbon_navigation_real___NavGetPreviewArea(ROMlib_carbon_ppc_frame* call)
{
    return navigation_real_preview_area(call, "__NavGetPreviewArea", 0x9e38, false);
}

static int carbon_navigation_real___NavSetPreviewArea(ROMlib_carbon_ppc_frame* call)
{
    return navigation_real_preview_area(call, "__NavSetPreviewArea", 0x9e64, true);
}

static int carbon_navigation_real_EmbedControlsNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("EmbedControlsNavigationPanel", 0x51900, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 controls;
    bool completed = navigation_panel_member(&ref, 0x26, &controls) && controls;
    if (completed) {
        const uint32 args[] = {controls, call->words[1]};
        completed = cfp_private(&ref, 0x5c5ac, args, NELEM(args), NULL);
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int navigation_panel_url_descriptor(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, bool set)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], address = call->words[1];
    Byte length;
    if (!address || !toolbox_utils_read_byte(address, &length) || address == UINT32_MAX)
        return 0;
    const Byte* bytes = length ? ROMlib_carbon_guest_memory(address + 1, length, 0) : NULL;
    if (length && !bytes)
        return 0;
    char url[256] = {0};
    if (length)
        memcpy(url, bytes, length);
    AEDesc temporary = {0};
    const uint32 descriptor = set ? US_TO_SYN68K(&temporary) : call->words[2];
    if (!descriptor)
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;

    bool completed = !set || cfp_private(&ref, 0x6d7ac, &descriptor, 1, NULL);
    const uint32 parse[] = {US_TO_SYN68K(url), descriptor};
    uint32 result = paramErr;
    if (completed)
        completed = cfp_private(&ref, 0x35870, parse, NELEM(parse), &result);
    if (set) {
        if (completed && !(int16)result) {
            const uint32 args[] = {panel, descriptor, 0};
            completed = cfp_private(&ref, 0x4cb40, args, NELEM(args), NULL);
        }
        const uint32 dispose[] = {descriptor, UINT32_MAX};
        completed = cfp_private(&ref, 0x6d7c4, dispose, NELEM(dispose), NULL) && completed;
    }
    return navigation_panel_leave(&ref, &scope) && completed && (set || navigation_panel_result(call, result));
}

static int carbon_navigation_real_GetAEDescFromURLNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_url_descriptor(call, "GetAEDescFromURLNavigationPanel", 0x51e50, false);
}

static int carbon_navigation_real_SetURLLocationNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_url_descriptor(call, "SetURLLocationNavigationPanel", 0x51e90, true);
}

static int carbon_navigation_real_GetConnectToURLNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetConnectToURLNavigationPanel", 0x51f78, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 view, connect_view, result = paramErr;
    bool completed =
        navigation_panel_member(&ref, 0x26, &view) && view && cfp_get(view + 0x30, &connect_view) && connect_view;
    if (completed) {
        const uint32 args[] = {connect_view, call->words[1]};
        completed = cfp_private(&ref, 0x5f934, args, NELEM(args), &result);
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, result);
}

static int carbon_navigation_real_LocationEqualNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("LocationEqualNavigationPanel", 0x52190, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 equal = 0;
    const bool completed = !call->words[1] || !call->words[2] || cfp_private(&ref, 0x34864, call->words + 1, 2, &equal);
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, equal);
}

static bool navigation_panel_dispose_location(uint32 object)
{
    const uint32 dispose[] = {object, 1};
    return !object || navigation_panel_method(object, 8, dispose, NELEM(dispose), NULL);
}

static int carbon_navigation_real_ObjectIsAFPVolumeNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        navigation_real_companion_reference("ObjectIsAFPVolumeNavigationPanel", 0x521d4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 location = call->words[1];
    if (!location)
        return navigation_panel_result(call, 0);
    uint32 object_raw = 0, info = 0, status, kind = 0;
    const uint32 args[] = {location, 0, US_TO_SYN68K(&object_raw), US_TO_SYN68K(&info), 0};
    bool completed = cfp_private(&ref, 0x34fa0, args, NELEM(args), &status);
    const uint32 object = CL(object_raw);
    if (completed && !(int16)status && object)
        completed = navigation_panel_method(object, 0xa8, &object, 1, &kind);
    return navigation_panel_dispose_location(object) && completed && navigation_panel_result(call, (Byte)kind == 5);
}

static int carbon_navigation_real_GetDragAttributesNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        navigation_real_companion_reference("GetDragAttributesNavigationPanel", 0x521b0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 type, object_raw = 0, status;
    if (!cfp_get(call->words[1], &type))
        return 0;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    bool completed = true;
    if (type != TICK("null")) {
        const uint32 args[] = {call->words[1], 0, US_TO_SYN68K(&object_raw), 0, 0};
        completed = cfp_private(&ref, 0x34fa0, args, NELEM(args), &status);
        const uint32 object = CL(object_raw);
        if (completed && !(int16)status) {
            Byte flags;
            Byte* first = ROMlib_carbon_guest_memory(call->words[2], 1, 1);
            Byte* second = ROMlib_carbon_guest_memory(call->words[3], 1, 1);
            completed = object && first && second && toolbox_utils_read_byte(object + 0x22, &flags);
            if (completed) {
                *first = (flags >> 1) & 1;
                *second = (flags >> 2) & 1;
            }
        }
        completed = navigation_panel_dispose_location(object) && completed;
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, noErr);
}

static int carbon_navigation_real_GotoNetworkNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GotoNetworkNavigationPanel", 0x52234, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    const uint32 panel = call->words[0];
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    const bool completed = cfp_private(&ref, 0x4d4ec, &panel, 1, NULL);
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int navigation_panel_set_view(ROMlib_carbon_ppc_frame* call, const char* entry, uint32 offset, uint32 worker)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference(entry, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 view;
    bool completed = navigation_panel_member(&ref, 0x26, &view) && view;
    if (completed) {
        const uint32 args[] = {view, call->words[1]};
        completed = cfp_private(&ref, worker, args, NELEM(args), NULL);
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_SetSelectionNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_set_view(call, "SetSelectionNavigationPanel", 0x51ac8, 0x5b43c);
}

static int carbon_navigation_real_ObjectChosenNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    return navigation_panel_set_view(call, "ObjectChosenNavigationPanel", 0x5210c, 0x5b774);
}

static int carbon_navigation_real_AddToFavoritesNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("AddToFavoritesNavigationPanel", 0x5200c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 view, favorites = 0;
    bool completed = navigation_panel_member(&ref, 0x26, &view) && view && cfp_get(view + 0x38, &favorites);
    if (completed && favorites) {
        const uint32 args[] = {favorites, call->words[1]};
        completed = cfp_private(&ref, 0x62dcc, args, NELEM(args), NULL);
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static int carbon_navigation_real_NavCreateInternetLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("NavCreateInternetLocation", 0x51630, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return navigation_panel_result(call, paramErr);
    uint32 method, length, result;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0x7ed4, &method))
        return 0;
    if (!method)
        return navigation_panel_result(call, noErr);
    if (!cfp_private(&ref, 0x804ac, call->words, 1, &length))
        return 0;
    const uint32 args[] = {call->words[1], TICK("????"), call->words[0], length};
    return cfp_private(&ref, 0x8ab40, args, NELEM(args), &result) && navigation_panel_result(call, result);
}

static int carbon_navigation_real_CreateInternetLocationNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        navigation_real_companion_reference("CreateInternetLocationNavigationPanel", 0x5214c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, call->words[0]))
        return 0;
    uint32 raw_object = 0, result;
    uint16 info = 0;
    const uint32 map[] = {call->words[1], 0, US_TO_SYN68K(&raw_object), US_TO_SYN68K(&info), 0};
    bool completed = cfp_private(&ref, 0x34fa0, map, NELEM(map), &result);
    const uint32 object = CL(raw_object);
    if (completed && !(int16)result && object) {
        uint32 active;
        Byte temporary;
        uint32 slot;
        completed = cfp_get(US_TO_SYN68K(ref.toc) - 0x75d4, &slot) && slot && cfp_get(slot, &active) && active &&
                    active <= UINT32_MAX - 0x197 && toolbox_utils_read_byte(US_TO_SYN68K(ref.toc) - 0x6b12, &temporary);
        Byte* flag = completed ? ROMlib_carbon_guest_memory(active + 0x197, 1, 1) : NULL;
        if (flag) {
            const Byte saved = *flag;
            *flag = temporary;
            const uint32 args[] = {object, call->words[2], 0, 0, 0, 0};
            uint32 ready;
            completed = cfp_private(&ref, 0x67f94, args, 2, &ready);
            if (completed && !(int16)ready)
                completed = cfp_private(&ref, 0x68f60, args, NELEM(args), &result);
            completed = navigation_panel_dispose_location(object) && completed;
            *flag = saved;
        }
        else {
            navigation_panel_dispose_location(object);
            completed = false;
        }
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, result);
}

static int carbon_navigation_real_IdleNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("IdleNavigationPanel", 0x51a84, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0];
    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 toc = US_TO_SYN68K(ref.toc), counter, panel_slot, active;
    uint16 count;
    bool completed = cfp_get(toc - 0x7340, &counter) && counter && toolbox_utils_read_half(counter, &count) &&
                     cfp_get(toc - 0x75d4, &panel_slot) && panel_slot && cfp_get(panel_slot, &active) && active;
    if (completed && (int16)count > 0) {
        const uint32 zero = 0;
        uint32 busy;
        completed = cfp_private(&ref, 0x1568c, &zero, 1, &busy) && (busy || cfp_private(&ref, 0x8aff0, NULL, 0, NULL));
    }
    Byte* pending = completed ? ROMlib_carbon_guest_memory(active + 0x1ae, 1, 1) : NULL;
    completed = pending != NULL;
    if (completed && *pending) {
        *pending = 0;
        uint32 view, status;
        const uint32 data = active + 0x1a6;
        completed = navigation_panel_member(&ref, 0x26, &view);
        if (completed) {
            const uint32 update[] = {view, data, 0, 0};
            completed = cfp_private(&ref, 0x5a670, update, NELEM(update), &status);
        }
        if (completed && !(int16)status) {
            uint32 owner;
            completed = navigation_panel_member(&ref, 0x22, &owner);
            if (completed) {
                const uint32 notify[] = {owner, data};
                completed = navigation_panel_method(owner, 0x24, notify, NELEM(notify), NULL);
            }
        }
        completed = cfp_private(&ref, 0x88d58, &data, 1, NULL) && completed;
    }
    Byte* deferred = completed ? ROMlib_carbon_guest_memory(panel + 0x20b, 1, 1) : NULL;
    completed = deferred != NULL;
    if (completed && *deferred) {
        completed = cfp_private(&ref, 0x4cd0c, &panel, 1, NULL);
        *deferred = 0;
    }
    uint32 view;
    if (completed)
        completed = navigation_panel_member(&ref, 0x26, &view) && (!view || cfp_private(&ref, 0x5cea8, &view, 1, NULL));
    _Alignas(4) Byte event[16];
    const uint32 idle_event = US_TO_SYN68K(event);
    if (completed) {
        const uint32 args[] = {panel, call->words[1]};
        completed = cfp_move(idle_event, toc + 0x7884, sizeof event);
        if (completed) {
            memset(event, 0, 2);
            completed =
                cfp_private(&ref, 0x32f38, &idle_event, 1, NULL) && cfp_private(&ref, 0x4c808, args, NELEM(args), NULL);
        }
    }
    return navigation_panel_leave(&ref, &scope) && completed;
}

static bool navigation_panel_selection_query(const ROMlib_carbon_reference* ref, uint32 panel, bool leaf,
                                             uint32* result)
{
    uint32 selection, empty, items;
    if (!cfp_private(ref, 0x4b900, &panel, 1, &selection) || !selection)
        return false;
    const uint32 check_selection[] = {selection, UINT32_MAX};
    if (!cfp_private(ref, 0x24e00, check_selection, NELEM(check_selection), &empty))
        return false;
    *result = 0;
    if ((Byte)empty)
        return true;
    if (!cfp_get(selection + 4, &items))
        return false;

    _Alignas(4) Byte iterator[16], descriptor[8];
    uint32 item, available;
    const uint32 stack = US_TO_SYN68K(iterator), desc = US_TO_SYN68K(descriptor);
    const uint32 setup[] = {stack, items, 0};
    const uint32 next[] = {stack, US_TO_SYN68K(&item)};
    const uint32 destroy[] = {stack, UINT32_MAX};
    const uint32 dispose[] = {desc, UINT32_MAX};
    if (!cfp_private(ref, 0x32748, setup, NELEM(setup), NULL))
        return false;
    bool completed = true, leaf_blocked = false, missing = false;
    while ((completed = cfp_private(ref, 0x328bc, next, NELEM(next), &available)) && (Byte)available) {
        uint32 guest_item, object, value;
        completed = cfp_get(next[1], &guest_item);
        if (!completed)
            break;
        const uint32 find[] = {panel, guest_item};
        completed = cfp_private(ref, 0x4b8a0, find, NELEM(find), &object) && cfp_private(ref, 0x6d7ac, &desc, 1, NULL);
        if (!completed)
            break;
        if (object) {
            completed = navigation_panel_method(object, leaf ? 0xa8 : 0x6c, &object, 1, &value);
            if (completed) {
                if (!leaf) {
                    *result = (Byte)value;
                }
                else {
                    *result = (Byte)value == 5;
                    if (!*result) {
                        const Byte* flags = ROMlib_carbon_guest_memory(object + 0x22, 1, 0);
                        completed = flags != NULL;
                        leaf_blocked |= flags && (*flags & 0x80);
                    }
                }
            }
        }
        else if (leaf) {
            missing = true;
            *result = 0;
        }
        completed = cfp_private(ref, 0x6d7c4, dispose, NELEM(dispose), NULL) && completed;
        if (!completed || missing)
            break;
    }
    if (leaf && !leaf_blocked && !missing)
        *result = 1;
    return cfp_private(ref, 0x327a0, destroy, NELEM(destroy), NULL) && completed;
}

static int carbon_navigation_real_CanNavigateObjectNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        navigation_real_companion_reference("CanNavigateObjectNavigationPanel", 0x52214, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result;
    return navigation_panel_selection_query(&ref, call->words[0], false, &result) &&
           navigation_panel_result(call, result);
}

static int carbon_navigation_real_ObjectIsLeafNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("ObjectIsLeafNavigationPanel", 0x521f4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result;
    return navigation_panel_selection_query(&ref, call->words[0], true, &result) &&
           navigation_panel_result(call, result);
}

static int carbon_navigation_real_GetLocationDataNavigationPanel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = navigation_real_companion_reference("GetLocationDataNavigationPanel", 0x51eb0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 panel = call->words[0], location = call->words[1], list = call->words[2];
    if (!panel)
        return navigation_panel_result(call, (uint32)paramErr);
    if (!ROMlib_carbon_guest_memory(location, 4, 1) || !ROMlib_carbon_guest_memory(list, 8, 1))
        return 0;

    navigation_panel_scope scope;
    if (!navigation_panel_enter(&ref, &scope, panel))
        return 0;
    uint32 view, path, components;
    bool completed = navigation_panel_member(&ref, 0x26, &view) && view && cfp_get(view + 0x18, &path) && path &&
                     cfp_get(path + 0x20, &components) && components;
    _Alignas(4) Byte descriptor[8];
    const uint32 desc = US_TO_SYN68K(descriptor);
    const uint32 dispose[] = {desc, UINT32_MAX};
    const uint32 insert[] = {list, 0, desc};
    for (uint32 index = 0; completed; ++index) {
        uint32 count, component, object;
        completed = navigation_panel_method(components, 0xc, &components, 1, &count);
        if (!completed || (int32)index >= (int32)count)
            break;
        if (!cfp_private(&ref, 0x6d7ac, &desc, 1, NULL)) {
            completed = false;
            break;
        }
        const uint32 at[] = {components, index};
        completed = navigation_panel_method(components, 0x18, at, NELEM(at), &component);
        if (completed) {
            const uint32 key = component + 6;
            completed = cfp_private(&ref, 0x1fb64, &key, 1, &object);
            if (completed && object) {
                const uint32 export_descriptor[] = {object, desc, 1, 0};
                completed = navigation_panel_method(object, 0x38, export_descriptor, NELEM(export_descriptor), NULL) &&
                            cfp_private(&ref, 0x6d820, insert, NELEM(insert), NULL);
            }
        }
        completed = cfp_private(&ref, 0x6d7c4, dispose, NELEM(dispose), NULL) && completed;
    }
    if (completed && cfp_private(&ref, 0x6d7ac, &desc, 1, NULL)) {
        uint32 count, status, location_info, location_id;
        const uint32 count_items[] = {list, US_TO_SYN68K(&count)};
        completed = cfp_private(&ref, 0x6d820, insert, NELEM(insert), NULL) &&
                    cfp_import(&ref, 0x89a60, "InterfaceLib", "AECountItems", count_items, NELEM(count_items), &status);
        if (completed && !(int16)status) {
            uint32 count_value;
            completed = cfp_get(count_items[1], &count_value);
            if (completed) {
                const uint32 remove[] = {list, count_value};
                completed = cfp_import(&ref, 0x89a78, "InterfaceLib", "AEDeleteItem", remove, NELEM(remove), NULL);
            }
        }
        completed = completed && cfp_get(path + 0x1c, &location_info) && location_info &&
                    cfp_get(location_info + 4, &location_id) && cfp_write(location, location_id);
        completed = cfp_private(&ref, 0x6d7c4, dispose, NELEM(dispose), NULL) && completed;
    }
    else {
        completed = false;
    }
    return navigation_panel_leave(&ref, &scope) && completed && navigation_panel_result(call, 0);
}

#endif
