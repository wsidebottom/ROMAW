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

#endif
