/*+===================================================================
  File:      control_definitions_companion.h

  Summary:   Message handling for System 9 control definitions.

  Origin:    System 9 ControlDefinitions fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_CONTROL_DEFINITIONS_COMPANION_H
#define ROMAW_CARBON_CONTROL_DEFINITIONS_COMPANION_H

typedef struct {
    uint32 control;
    uint16 variant;
    uint16 message;
    uint32 parameter;
    Byte private_data[24];
} carbon_cdef_context;

static int carbon_cdef_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                 ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ControlDefinitions", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x2594c && reference->toc &&
        reference->toc_offset == 0 && reference->toc_size == 0x1ee8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static void carbon_cdef_init_context(carbon_cdef_context* context, const ROMlib_carbon_ppc_frame* call)
{
    context->control = CL(call->words[1]);
    context->variant = CW((uint16)call->words[0]);
    context->message = CW((uint16)call->words[2]);
    context->parameter = CL(call->words[3]);
    memset(context->private_data, 0, sizeof(context->private_data));
}

static int carbon_cdef_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

static const Byte* carbon_cdef_record(uint32 control, uint32* record)
{
    return control && cfp_get(control, record) && *record ? ROMlib_carbon_try_guest_memory(*record, 0x20, 0) : NULL;
}

static int carbon_cdef_rect_region(const ROMlib_carbon_reference* reference, uint32 record, uint32 region)
{
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    const uint32 args[] = {region, address};
    return cfp_move(address, record + 8, sizeof(bounds)) &&
           cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_flat(ROMlib_carbon_ppc_frame* call, bool divider)
{
    const char* name = divider ? "DividerCDEF" : "PopupArrowCDEF";
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference(name, divider ? 0x9ce8 : 0x15cb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const int16 message = call->words[2];
    const uint32 parameter = call->words[3];
    if (message == 27)
        return carbon_cdef_result(call, TICK(" ok "));
    if (message != 0 && message != 10 && (message != 2 || (int32)parameter <= 0))
        return carbon_cdef_result(call, 0);
    uint32 record;
    const Byte* data = carbon_cdef_record(call->words[1], &record);
    if (!data)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (message != 0) {
        const uint32 region = message == 2 ? parameter & 0xffffff : parameter;
        return carbon_cdef_rect_region(&reference, record, region) && carbon_cdef_result(call, 0);
    }

    _Alignas(16) Rect bounds;
    _Alignas(16) uint32 port = 0;
    const uint32 address = US_TO_SYN68K(&bounds), port_address = US_TO_SYN68K(&port);
    const uint32 visibility[] = {call->words[1], port_address, address};
    uint32 visible;
    if ((!divider && !cfp_import(&reference, 0x23ce8, "InterfaceLib", "GetPort", &port_address, 1, NULL)) ||
        !cfp_import(&reference, 0x23d30, "ToolboxUtils", "ControlIsVisible", visibility, NELEM(visibility), &visible))
        return 0;
    if (!(visible & 0xff))
        return carbon_cdef_result(call, 0);
    const bool disabled = data[0x11] >= 0xfe;
    const uint32 state = disabled ? 0 : 1;
    if (divider) {
        const uint32 draw[] = {address, state};
        return cfp_import(&reference, 0x24af8, "AppearanceLib", "DrawThemeSeparator", draw, NELEM(draw), NULL) &&
               carbon_cdef_result(call, 0);
    }

    static const Byte directions[] = {2, 0, 3, 1};
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint16 variant = call->words[0];
    const uint32 draw[] = {address,
                           directions[variant & 3],
                           variant & 4 ? 1 : 3,
                           state,
                           US_TO_SYN68K(reference.toc) + 0x1690,
                           US_TO_SYN68K(&context)};
    return cfp_import(&reference, 0x252d8, "AppearanceLib", "DrawThemePopupArrow", draw, NELEM(draw), NULL) &&
           carbon_cdef_result(call, 0);
}

static int carbon_cdef_DividerCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_flat(call, true);
}

static int carbon_cdef_PopupArrowCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_flat(call, false);
}

static int carbon_cdef_progress_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record)
{
    const uint32 size = 16;
    uint32 handle, storage;
    if (!cfp_import(reference, 0x24840, "InterfaceLib", "NewHandle", &size, 1, &handle))
        return 0;
    if (!handle)
        return 1;
    Byte* flag;
    if (!cfp_get(handle, &storage) || !storage || !(flag = ROMlib_carbon_try_guest_memory(storage + 2, 1, 1)) ||
        !toolbox_utils_write_half(storage, 1) || !cfp_clear(storage + 4, 12) || !cfp_write(record + 0x1c, handle))
        return 0;
    *flag = 0;
    const uint32 animation[] = {control, 8}, attributes[] = {control, 0x40};
    return cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", animation, NELEM(animation), NULL) &&
           cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", attributes, NELEM(attributes), NULL);
}

static int carbon_cdef_progress_idle(const ROMlib_carbon_reference* reference, uint32 handle,
                                     carbon_cdef_context* context)
{
    uint32 storage, ticks, previous;
    if (!handle || !cfp_get(handle, &storage) || !storage)
        return 0;
    const Byte* flag = ROMlib_carbon_try_guest_memory(storage + 2, 1, 0);
    if (!flag)
        return 0;
    if (!*flag)
        return 1;
    if (!cfp_import(reference, 0x24450, "InterfaceLib", "TickCount", NULL, 0, &ticks) ||
        !cfp_get(storage + 4, &previous))
        return 0;
    if (ticks - previous <= 1)
        return 1;
    context->parameter = 0;
    const uint32 address = US_TO_SYN68K(context);
    uint16 phase;
    if (!cfp_private(reference, 0x19138, &address, 1, NULL) || !cfp_get(handle, &storage) || !storage ||
        !toolbox_utils_read_half(storage, &phase) ||
        !toolbox_utils_write_half(storage, (int16)(phase + 1) > 4 ? 1 : phase + 1) ||
        !cfp_import(reference, 0x24450, "InterfaceLib", "TickCount", NULL, 0, &ticks))
        return 0;
    return cfp_get(handle, &storage) && storage && cfp_write(storage + 4, ticks);
}

static int carbon_cdef_ProgressBarCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ProgressBarCDEF", 0x18db4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;
    uint32 result = 0;
    bool ok = true;
    switch ((int16)call->words[2]) {
    case 0:
        ok = cfp_private(&reference, 0x19138, &address, 1, NULL);
        break;
    case 2:
        if ((int32)parameter <= 0) {
            ok = cfp_import(&reference, 0x254d0, "InterfaceLib", "SetEmptyRgn", &parameter, 1, NULL);
            break;
        }
        /* The legacy message packs the region into the low 24 bits. */
        {
            const uint32 args[] = {control, parameter & 0xffffff, address};
            ok = cfp_private(&reference, 0x19084, args, NELEM(args), NULL);
        }
        break;
    case 3:
        ok = carbon_cdef_progress_init(&reference, control, record);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 10: {
        const uint32 args[] = {control, parameter, address};
        ok = cfp_private(&reference, 0x19084, args, NELEM(args), NULL);
        break;
    }
    case 18:
        ok = carbon_cdef_progress_idle(&reference, handle, &context);
        break;
    case 19:
        result = 0x48;
        break;
    case 20:
    case 21: {
        const uint32 worker = (int16)call->words[2] == 20 ? 0x1932c : 0x192d8;
        ok = cfp_private(&reference, worker, &address, 1, &result);
        result = (int16)result;
        break;
    }
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_radio_init(const ROMlib_carbon_reference* reference, uint32 record)
{
    const uint32 size = 8;
    uint32 handle, storage;
    return cfp_import(reference, 0x24840, "InterfaceLib", "NewHandle", &size, 1, &handle) &&
           (!handle || (cfp_get(handle, &storage) && storage && cfp_clear(storage, 7))) &&
           cfp_write(record + 0x1c, handle);
}

static int carbon_cdef_RadioGroupCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("RadioGroupCDEF", 0x19370, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    context.private_data[1] = data[0x11] >= 0xfe;
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xe, handle) || !toolbox_utils_write_half(record + 0x14, 0))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x195d4, &address, 1, NULL);
        break;
    case 1:
        ok = cfp_private(&reference, 0x196b4, &address, 1, &result);
        break;
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_rect_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_radio_init(&reference, record);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 10:
        ok = carbon_cdef_rect_region(&reference, record, parameter);
        break;
    case 15:
        ok = cfp_private(&reference, 0x1998c, &address, 1, &result);
        break;
    case 19:
        result = 0x22;
        break;
    case 25:
        ok = cfp_private(&reference, 0x19a94, &address, 1, NULL);
        break;
    case 28:
    case 29:
        ok = cfp_private(&reference, message == 28 ? 0x19748 : 0x19834, &address, 1, NULL);
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_static_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record)
{
    const uint32 size = 30, empty_size = 0;
    uint32 handle, text, storage;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle))
        return 0;
    if (!handle)
        return cfp_write(record + 0x1c, 0);
    if (!cfp_import(reference, 0x24840, "InterfaceLib", "NewHandle", &empty_size, 1, &text) ||
        !cfp_get(handle, &storage) || !storage || !cfp_write(storage + 0x18, text))
        return 0;
    if (!text)
        return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
               cfp_write(record + 0x1c, 0);
    const uint32 attributes[] = {control, 0x40};
    return toolbox_utils_write_half(storage + 0x1c, UINT16_MAX) && cfp_write(record + 0x1c, handle) &&
           cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", attributes, NELEM(attributes), NULL);
}

static int carbon_cdef_StaticTextCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("StaticTextCDEF", 0x1f5d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x1f860, &address, 1, NULL);
        break;
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_rect_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_static_init(&reference, control, record);
        break;
    case 4:
        if (handle) {
            uint32 storage, text;
            ok = cfp_get(handle, &storage) && storage && cfp_get(storage + 0x18, &text) &&
                 cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &text, 1, NULL) &&
                 cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        }
        break;
    case 10:
        ok = carbon_cdef_rect_region(&reference, record, parameter);
        break;
    case 14:
        ok = cfp_private(&reference, 0x1ffc4, &address, 1, &result);
        break;
    case 19:
        result = 0x40240;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x1fdd8 : 0x1fc08, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_image_init(const ROMlib_carbon_reference* reference, uint32 record)
{
    const uint32 size = 30;
    uint32 handle;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle))
        return 0;
    if (handle) {
        uint32 storage;
        uint16 kind, resource;
        if (!cfp_get(handle, &storage) || !storage || !toolbox_utils_read_half(record + 0x14, &kind) ||
            !toolbox_utils_read_half(record + 0x12, &resource))
            return 0;
        const bool legacy = kind >= 1 && kind <= 3;
        if (!toolbox_utils_write_half(storage, legacy || (kind >= 0x81 && kind <= 0x84) ? kind : 0) ||
            (legacy && !toolbox_utils_write_half(storage + 2, resource)))
            return 0;
    }
    return toolbox_utils_write_half(record + 0x14, 0) && toolbox_utils_write_half(record + 0x16, 1) &&
           toolbox_utils_write_half(record + 0x12, 0) && cfp_write(record + 0x1c, handle);
}

static int carbon_cdef_image_dispose(const ROMlib_carbon_reference* reference, uint32 handle)
{
    if (!handle)
        return 1;
    uint32 storage, icon;
    uint16 kind;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &icon) ||
        !toolbox_utils_read_half(storage, &kind))
        return 0;
    if (icon) {
        const uint32 suite[] = {icon, 0};
        if ((kind == 1 &&
             !cfp_import(reference, 0x243a8, "InterfaceLib", "DisposeIconSuite", suite, NELEM(suite), NULL)) ||
            (kind == 2 && !cfp_import(reference, 0x243c0, "InterfaceLib", "DisposeCIcon", &icon, 1, NULL)) ||
            (kind == 0x84 && !cfp_import(reference, 0x243f0, "IconServicesLib", "ReleaseIconRef", &icon, 1, NULL)))
            return 0;
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
}

static int carbon_cdef_image_region(const ROMlib_carbon_reference* reference, uint32 record, uint32 region)
{
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    if (!cfp_move(address, record + 8, sizeof(bounds)))
        return 0;
    bounds.top = CW((int16)CW(bounds.top) - 2);
    bounds.left = CW((int16)CW(bounds.left) - 2);
    bounds.bottom = CW((int16)CW(bounds.bottom) + 2);
    bounds.right = CW((int16)CW(bounds.right) + 2);
    const uint32 args[] = {region, address};
    return cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_ImageWellCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ImageWellCDEF", 0x10674, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool disabled = data[0x11] >= 0xfe;
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    context.private_data[0x16] = disabled;
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;
    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x109bc, &address, 1, NULL);
        break;
    case 1:
        if (!disabled) {
            const int16 y = parameter >> 16, x = parameter;
            Rect bounds;
            memcpy(&bounds, data + 8, sizeof(bounds));
            if (x >= (int16)CW(bounds.left) && x < (int16)CW(bounds.right) && y >= (int16)CW(bounds.top) &&
                y < (int16)CW(bounds.bottom))
                result = 26;
        }
        break;
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_image_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_image_init(&reference, record);
        break;
    case 4:
        ok = carbon_cdef_image_dispose(&reference, handle);
        break;
    case 10:
        ok = carbon_cdef_image_region(&reference, record, parameter);
        break;
    case 19:
        result = 0x40;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x11a74 : 0x118a0, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_chasing_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record)
{
    const uint32 size = 8, animation[] = {control, 8};
    uint32 handle, storage;
    return cfp_import(reference, 0x24840, "InterfaceLib", "NewHandle", &size, 1, &handle) &&
           (!handle || (cfp_get(handle, &storage) && storage && cfp_clear(storage + 2, 6))) &&
           cfp_write(record + 0x1c, handle) &&
           cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", animation, NELEM(animation), NULL);
}

static int carbon_cdef_chasing_idle(const ROMlib_carbon_reference* reference, uint32 handle,
                                    carbon_cdef_context* context)
{
    uint32 storage, ticks, previous;
    if (!handle || !cfp_import(reference, 0x24450, "InterfaceLib", "TickCount", NULL, 0, &ticks) ||
        !cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &previous))
        return 0;
    if (ticks - previous <= 1)
        return 1;
    context->parameter = 0;
    const uint32 address = US_TO_SYN68K(context);
    uint16 phase;
    if (!cfp_private(reference, 0x58cc, &address, 1, NULL) || !cfp_get(handle, &storage) || !storage ||
        !toolbox_utils_read_half(storage + 2, &phase) || !toolbox_utils_write_half(storage + 2, phase + 1) ||
        !cfp_import(reference, 0x24450, "InterfaceLib", "TickCount", NULL, 0, &ticks))
        return 0;
    return cfp_get(handle, &storage) && storage && cfp_write(storage + 4, ticks);
}

static int carbon_cdef_ChasingArrowsCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ChasingArrowsCDEF", 0x5654, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch ((int16)call->words[2]) {
    case 0:
        ok = cfp_private(&reference, 0x58cc, &address, 1, NULL);
        break;
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_rect_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_chasing_init(&reference, control, record);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 10:
        ok = carbon_cdef_rect_region(&reference, record, parameter);
        break;
    case 18:
        ok = carbon_cdef_chasing_idle(&reference, handle, &context);
        break;
    case 19:
        result = 8;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_icon_init(const ROMlib_carbon_reference* reference, uint32 record, uint16 variant,
                                 uint32 context)
{
    const uint32 size = 18;
    uint32 handle;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle) ||
        !cfp_write(record + 0x1c, handle) || !cfp_write(context + 0xc, handle))
        return 0;
    if (handle) {
        uint16 resource;
        if (!toolbox_utils_read_half(record + 0x12, &resource))
            return 0;
        const uint32 args[] = {context, variant == 2 ? 1 : 2, (int16)resource, 0};
        if (!cfp_private(reference, 0xf73c, args, NELEM(args), NULL))
            return 0;
    }
    return toolbox_utils_write_half(record + 0x12, 0);
}

static int carbon_cdef_IconCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("IconCDEF", 0xf488, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const uint16 variant = call->words[0];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    static const uint16 icon_variants[] = {0, 2, 3, 0};
    const uint16 icon_variant = icon_variants[(variant >> 1) & 3];
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    context.variant = CW(message);
    context.message = CW(icon_variant);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = !handle || cfp_private(&reference, 0xf9f0, &address, 1, NULL);
        break;
    case 1: {
        const uint32 hit[] = {parameter, address};
        ok = cfp_private(&reference, 0xfe20, hit, NELEM(hit), &result);
        break;
    }
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_rect_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_icon_init(&reference, record, icon_variant, address);
        break;
    case 4:
        ok = !handle || (cfp_private(&reference, 0xf8dc, &address, 1, NULL) &&
                         cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL));
        break;
    case 10:
        ok = carbon_cdef_rect_region(&reference, record, parameter);
        break;
    case 15:
        ok = cfp_private(&reference, 0x10484, &address, 1, &result);
        break;
    case 16:
        ok = cfp_private(&reference, 0x104b0, &address, 1, &result);
        break;
    case 17:
        if (data[0x11] != 0xff && handle) {
            uint32 storage;
            uint16 focus;
            ok = cfp_get(handle, &storage) && storage && toolbox_utils_read_half(storage + 0x10, &focus) &&
                 (!focus || cfp_private(&reference, 0x10534, &address, 1, &result));
        }
        break;
    case 19:
        result = variant & 1 ? 0x60 : 0x40;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x10144 : 0xff44, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_LittleArrowsCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("LittleArrowsCDEF", 0x14340, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle, storage;
    uint16 focused = 0, value;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle) || !toolbox_utils_read_half(record + 0x12, &value) ||
        (handle && (!cfp_get(handle, &storage) || !storage || !toolbox_utils_read_half(storage, &focused))))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    const Byte highlight = data[0x11];
    const uint32 state = highlight == 0 ? 1 : highlight == 20 ? 2 : highlight == 21 ? 3 : 0;
    if (!cfp_write(address + 0xc, handle) || !cfp_write(address + 0x10, state) ||
        !toolbox_utils_write_half(address + 0x14, value) || !toolbox_utils_write_half(address + 0x16, focused ? 4 : 0))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x1475c, &address, 1, NULL);
        break;
    case 1:
        ok = cfp_private(&reference, 0x14898, &address, 1, &result);
        break;
    case 2:
    case 10:
        if (message == 10 || (int32)parameter > 0) {
            const uint32 args[] = {address, message == 2 ? parameter & 0xffffff : parameter};
            ok = cfp_private(&reference, 0x146c4, args, NELEM(args), NULL);
        }
        break;
    case 3: {
        const uint32 size = 2;
        uint32 new_handle;
        ok = cfp_import(&reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &new_handle) &&
             cfp_write(record + 0x1c, new_handle);
        break;
    }
    case 4:
        ok = (!handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL)) &&
             cfp_write(record + 0x1c, 0);
        break;
    case 16:
        ok = cfp_private(&reference, 0x14a78, &address, 1, &result);
        break;
    case 17:
        ok = highlight == 0xff || !focused || cfp_private(&reference, 0x14bac, &address, 1, &result);
        break;
    case 19:
        result = 0x2000;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34:
        ok = cfp_private(&reference, 0x145e4, &parameter, 1, NULL);
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_picture_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record, bool track)
{
    const uint32 size = 6;
    uint32 handle;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle))
        return 0;
    if (handle) {
        uint16 id;
        uint32 picture, storage;
        if (!toolbox_utils_read_half(record + 0x12, &id))
            return 0;
        const uint32 resource = (int16)id, attributes[] = {control, 0x40}, tracking[] = {control, 0x20};
        if (!cfp_import(reference, 0x23e38, "InterfaceLib", "GetPicture", &resource, 1, &picture) ||
            !cfp_get(handle, &storage) || !storage || !cfp_write(storage, picture) ||
            !cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", attributes, NELEM(attributes), NULL) ||
            (track &&
             !cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", tracking, NELEM(tracking), NULL)))
            return 0;
    }
    return toolbox_utils_write_half(record + 0x12, 0) && cfp_write(record + 0x1c, handle);
}

static int carbon_cdef_PictureCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("PictureCDEF", 0x14c94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool track = call->words[0] & 1;
    const Byte highlight = data[0x11];
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    uint32 state;
    if (!cfp_write(address + 0xc, handle) ||
        !cfp_import(&reference, 0x24330, "InterfaceLib", "HGetState", &control, 1, &state) ||
        !cfp_import(&reference, 0x23d78, "InterfaceLib", "HLock", &control, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x14f84, &address, 1, NULL);
        break;
    case 1: {
        const uint32 args[] = {address, parameter};
        ok = cfp_private(&reference, 0x152c8, args, NELEM(args), &result);
        break;
    }
    case 2:
        ok = (int32)parameter <= 0 || carbon_cdef_rect_region(&reference, record, parameter & 0xffffff);
        break;
    case 3:
        ok = carbon_cdef_picture_init(&reference, control, record, track);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 10:
        ok = carbon_cdef_rect_region(&reference, record, parameter);
        break;
    case 15:
        ok = cfp_private(&reference, 0x156c0, &address, 1, &result);
        break;
    case 16:
        ok = cfp_private(&reference, 0x15824, &address, 1, &result);
        break;
    case 17:
        if (highlight != 0xff && handle) {
            uint32 storage;
            uint16 focus;
            ok = cfp_get(handle, &storage) && storage && toolbox_utils_read_half(storage + 4, &focus) &&
                 (!focus || cfp_private(&reference, 0x158a8, &address, 1, &result));
        }
        break;
    case 19:
        result = track ? 0x62 : 0x42;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x157cc : 0x15778, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }

    const uint32 restore[] = {control, state};
    return cfp_import(&reference, 0x24390, "InterfaceLib", "HSetState", restore, NELEM(restore), NULL) && ok &&
           carbon_cdef_result(call, result);
}

static int carbon_cdef_header_region(const ROMlib_carbon_reference* reference, uint32 record, uint32 region, int16 part,
                                     bool list_header, uint32* result)
{
    if (part == -1)
        return carbon_cdef_rect_region(reference, record, region);
    if (part != -2) {
        *result = (uint32)-0x777c;
        return 1;
    }
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    const uint32 inset[] = {address, 3, 3}, args[] = {region, address};
    if (!cfp_move(address, record + 8, sizeof(bounds)) ||
        !cfp_import(reference, 0x23d48, "InterfaceLib", "InsetRect", inset, NELEM(inset), NULL))
        return 0;
    if (list_header)
        bounds.bottom = CW(CW(bounds.bottom) + 1);
    return cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_panel_header(ROMlib_carbon_ppc_frame* call, bool finder)
{
    const char* name = finder ? "FinderHeaderCDEF" : "PlacardCDEF";
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference(name, finder ? 0xd7c0 : 0x1593c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[1], parameter = call->words[3];
    const bool list_header = finder && (call->words[0] & 1);
    const int16 message = call->words[2];
    uint32 record, result = 0;
    if (message == 19)
        return carbon_cdef_result(call, 0x20082);
    if (message == 27)
        return carbon_cdef_result(call, TICK(" ok "));
    if (message == 3) {
        const uint32 embed[] = {control, 2}, title[] = {control, 0x80};
        return cfp_import(&reference, 0x24858, "ToolboxUtils", "SetControlFeature", embed, NELEM(embed), NULL) &&
               (finder ||
                cfp_import(&reference, 0x24858, "ToolboxUtils", "SetControlFeature", title, NELEM(title), NULL)) &&
               carbon_cdef_result(call, 0);
    }
    if (message != 0 && message != 10 && message != 23 && message != 30 && message != 31 &&
        (message != 2 || (int32)parameter <= 0))
        return carbon_cdef_result(call, 0);

    const Byte* data = carbon_cdef_record(control, &record);
    if (!data)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const Byte highlight = data[0x11];
    if (message == 2 || message == 10) {
        return carbon_cdef_rect_region(&reference, record, message == 2 ? parameter & 0xffffff : parameter) &&
               carbon_cdef_result(call, 0);
    }
    if (message == 31) {
        uint32 region;
        uint16 part;
        return cfp_get(parameter, &region) && toolbox_utils_read_half(parameter + 4, &part) &&
               carbon_cdef_header_region(&reference, record, region, (int16)part, list_header, &result) &&
               carbon_cdef_result(call, result);
    }

    const bool disabled = highlight >= 0xfe;
    _Alignas(16) Rect bounds;
    const uint32 bounds_address = US_TO_SYN68K(&bounds);
    bool ok;
    if (message == 0) {
        _Alignas(16) uint32 port = 0;
        const uint32 visibility[] = {control, US_TO_SYN68K(&port), bounds_address};
        uint32 visible;
        if (!cfp_import(&reference, 0x23d30, "ToolboxUtils", "ControlIsVisible", visibility, NELEM(visibility),
                        &visible))
            return 0;
        if (!(visible & 0xff))
            return carbon_cdef_result(call, 0);
        const uint32 draw[] = {bounds_address, !disabled};
        if (finder) {
            ok = list_header ? cfp_import(&reference, 0x24eb8, "AppearanceLib", "DrawThemeWindowListViewHeader", draw,
                                          NELEM(draw), NULL)
                             : cfp_import(&reference, 0x24ed0, "AppearanceLib", "DrawThemeWindowHeader", draw,
                                          NELEM(draw), NULL);
        }
        else {
            ok = cfp_import(&reference, 0x252c0, "AppearanceLib", "DrawThemePlacard", draw, NELEM(draw), NULL);
        }
    }
    else {
        const Byte* style = parameter ? ROMlib_carbon_try_guest_memory(parameter, 4, 0) : NULL;
        if (!style)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        const uint32 depth = (int16)((uint16)style[0] << 8 | style[1]), color = style[2];
        if (message == 23) {
            const uint32 kind = finder ? (list_header ? 4 : 3) : 2;
            const uint32 state = disabled ? 0 : (!finder && highlight ? 2 : 1);
            const uint32 args[] = {kind, bounds_address, state, depth, color};
            ok = cfp_move(bounds_address, record + 8, sizeof(bounds)) &&
                 cfp_import(&reference, 0x24ee8, "AppearanceLib", "ApplyThemeBackground", args, NELEM(args), NULL);
        }
        else {
            const uint32 theme_color =
                finder ? (!disabled && !style[3] ? 8 : 7) : (disabled ? (highlight ? 11 : 9) : 10);
            if (!finder && !disabled && style[3])
                return ROMlib_carbon_invoke_frame(reference.function, call);
            const uint32 args[] = {theme_color, depth, color};
            ok = cfp_import(&reference, 0x24f00, "AppearanceLib", "SetThemeTextColor", args, NELEM(args), NULL);
        }
    }
    return ok && carbon_cdef_result(call, 0);
}

static int carbon_cdef_FinderHeaderCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_panel_header(call, true);
}

static int carbon_cdef_PlacardCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_panel_header(call, false);
}

static int carbon_cdef_user_pane_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record,
                                      int16 variant)
{
    const uint32 size = 42;
    uint32 handle, storage;
    uint16 value;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle) ||
        !cfp_write(record + 0x1c, handle))
        return 0;
    if (!handle)
        return 1;
    if (!cfp_get(handle, &storage) || !storage || !toolbox_utils_read_half(record + 0x12, &value) ||
        (variant == 1 && !toolbox_utils_write_half(storage, value)))
        return 0;
    const uint32 features = (variant == 1 ? 0u : (uint32)(int16)value) | 0x40;
    const uint32 args[] = {control, features};
    return cfp_write(storage + 0x26, features) &&
           cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", args, NELEM(args), NULL) &&
           toolbox_utils_write_half(record + 0x12, 0);
}

static int carbon_cdef_UserPaneCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("UserPaneCDEF", 0x232dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;

    uint32 result = 0;
    switch (message) {
    case 2:
    case 10:
        if (message == 10 || (int32)parameter > 0) {
            if (!carbon_cdef_rect_region(&reference, record, message == 2 ? parameter & 0xffffff : parameter))
                return 0;
        }
        break;
    case 3:
        if (!carbon_cdef_user_pane_init(&reference, control, record, (int16)call->words[0]))
            return 0;
        break;
    case 4:
        if (handle && !cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL))
            return 0;
        break;
    case 19:
        if (handle) {
            uint32 storage;
            if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 0x26, &result))
                return 0;
        }
        break;
    case 27:
        result = TICK(" ok ");
        break;
    default: {
        /* The saved leaves call client-installed definition procedures. */
        static const uint32 workers[] = {
            [0] = 0x235a4,  [1] = 0x23644,  [15] = 0x236a8, [16] = 0x2381c, [17] = 0x23760,
            [18] = 0x23714, [20] = 0x23ab4, [21] = 0x23880, [22] = 0x237cc, [23] = 0x23c58,
        };
        if (message >= 0 && (unsigned)message < NELEM(workers) && workers[message]) {
            const bool returns_value =
                message == 1 || message == 15 || message == 16 || message == 17 || message == 20 || message == 21;
            if (!cfp_private(&reference, workers[message], &address, 1, returns_value ? &result : NULL))
                return 0;
            if (message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return carbon_cdef_result(call, result);
}

static int carbon_cdef_disclosure_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record,
                                       uint16 variant, uint32 context)
{
    const uint32 size = 34;
    uint32 handle;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle))
        return 0;
    if (handle) {
        const uint32 attributes[] = {control, 0x40}, tracking[] = {control, 0x20};
        _Alignas(16) uint32 info[2] = {0};
        const uint32 info_address = US_TO_SYN68K(info), args[] = {context, info_address, 0};
        uint32 storage;
        if (!cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", attributes, NELEM(attributes), NULL) ||
            ((variant & 2) &&
             !cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", tracking, NELEM(tracking), NULL)) ||
            !cfp_private(reference, 0x22bd8, args, NELEM(args), NULL) || !cfp_get(handle, &storage) || !storage ||
            !cfp_move(storage + 2, info_address, sizeof(info)) || !toolbox_utils_write_half(storage + 0xa, 0))
            return 0;
    }
    return cfp_write(record + 0x1c, handle);
}

static int carbon_cdef_direction_tag(uint32 parameter, bool disclosure)
{
    uint16 kind, direction;
    if (!toolbox_utils_read_half(parameter, &kind) || !toolbox_utils_read_half(parameter + 2, &direction))
        return 0;
    static const uint32 tabs[] = {0, TICK("tabp"), TICK("tabe"), TICK("tabx"), TICK("tabr")};
    static const uint32 triangles[] = {0, TICK("dscp"), TICK("dsce"), TICK("dscx"), TICK("dscr")};
    const bool assign = (disclosure ? kind == 4 : kind != 0xff) && direction < NELEM(tabs);
    return cfp_write(parameter + 4, assign ? (disclosure ? triangles[direction] : tabs[direction]) : 0);
}

static int carbon_cdef_DisclosureCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("DisclosureCDEF", 0x225c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const uint16 variant = call->words[0];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x22944, &address, 1, NULL);
        break;
    case 1: {
        const uint32 args[] = {address, parameter};
        ok = cfp_private(&reference, 0x22cf8, args, NELEM(args), &result);
        break;
    }
    case 2:
    case 10:
        if (message == 10 || (int32)parameter > 0) {
            const uint32 args[] = {address, message == 2 ? parameter & 0xffffff : parameter};
            ok = cfp_private(&reference, 0x228c0, args, NELEM(args), NULL);
        }
        break;
    case 3:
        ok = carbon_cdef_disclosure_init(&reference, control, record, variant, address);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 15:
        ok = cfp_private(&reference, 0x22d78, &address, 1, &result);
        result = (int16)result;
        break;
    case 16:
        ok = cfp_private(&reference, 0x231a8, &address, 1, &result);
        break;
    case 17:
        if (data[0x11] != 0xff && handle) {
            uint32 storage;
            uint16 state;
            ok = cfp_get(handle, &storage) && storage && toolbox_utils_read_half(storage, &state) &&
                 (!state || cfp_private(&reference, 0x23230, &address, 1, &result));
        }
        break;
    case 19:
        result = variant & 2 ? 0x2060 : 0x2040;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x230f4 : 0x23038, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34:
        ok = carbon_cdef_direction_tag(parameter, true);
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_group_box_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record,
                                      uint16 variant, uint32 context)
{
    const uint32 size = 42, embed[] = {control, 2}, attributes[] = {control, 0x40};
    uint32 handle;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle) ||
        !cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", embed, NELEM(embed), NULL) ||
        !cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", attributes, NELEM(attributes), NULL))
        return 0;
    if (!handle)
        return cfp_write(record + 0x1c, 0);
    uint32 storage;
    if (!cfp_get(handle, &storage) || !storage)
        return 0;

    const uint16 kind = variant & 3;
    if (kind == 1 || kind == 2) {
        uint32 child;
        if (!cfp_private(reference, kind == 1 ? 0xef20 : 0xefe4, &context, 1, &child) || !cfp_get(handle, &storage) ||
            !storage || !cfp_write(storage, child))
            return 0;
        if (kind == 1) {
            if (!toolbox_utils_write_half(record + 0x14, 0) || !toolbox_utils_write_half(record + 0x16, 1) ||
                !toolbox_utils_write_half(record + 0x12, 0))
                return 0;
        }
        else {
            uint32 child_record;
            if (!carbon_cdef_record(child, &child_record) || !cfp_move(record + 0x12, child_record + 0x12, 6) ||
                !cfp_write(record + 0x20, UINT32_MAX))
                return 0;
        }
    }
    return toolbox_utils_write_half(storage + 0xc, 3) && toolbox_utils_write_half(storage + 0xe, 3) &&
           cfp_write(record + 0x1c, handle);
}

static int carbon_cdef_group_box_child(uint32 handle, uint32* child)
{
    *child = 0;
    uint32 storage;
    return !handle || (cfp_get(handle, &storage) && storage && cfp_get(storage, child));
}

static int carbon_cdef_group_box_dispose(const ROMlib_carbon_reference* reference, uint32 handle)
{
    if (!handle)
        return 1;
    uint32 child, valid;
    if (!carbon_cdef_group_box_child(handle, &child))
        return 0;
    if (child) {
        if (!cfp_import(reference, 0x25020, "ControlsLib", "IsValidControlHandle", &child, 1, &valid))
            return 0;
        if ((valid & 0xff) &&
            (!cfp_private(reference, 0xf0fc, &child, 1, NULL) || !carbon_cdef_group_box_child(handle, &child) ||
             !cfp_import(reference, 0x25038, "InterfaceLib", "DisposeControl", &child, 1, NULL)))
            return 0;
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
}

static int carbon_cdef_part_region(const ROMlib_carbon_reference* reference, uint32 worker, uint32 context,
                                   int16 message, uint32 parameter, uint32* result)
{
    if (message == 31) {
        uint32 region;
        uint16 part;
        if (!cfp_get(parameter, &region) || !toolbox_utils_read_half(parameter + 4, &part))
            return 0;
        const uint32 args[] = {(int16)part, region, context};
        return cfp_private(reference, worker, args, NELEM(args), result);
    }
    if (message == 2 && (int32)parameter <= 0)
        return 1;
    const uint32 args[] = {UINT32_MAX, message == 2 ? parameter & 0xffffff : parameter, context};
    return cfp_private(reference, worker, args, NELEM(args), NULL);
}

static int carbon_cdef_GroupBoxCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("GroupBoxCDEF", 0xdb34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0x1e, handle))
        return 0;
    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0xe0f0, &address, 1, NULL);
        break;
    case 1:
        ok = cfp_private(&reference, 0xece8, &address, 1, &result);
        break;
    case 2:
    case 10:
    case 31:
        ok = carbon_cdef_part_region(&reference, 0xdea4, address, message, parameter, &result);
        break;
    case 3:
        ok = carbon_cdef_group_box_init(&reference, control, record, call->words[0], address);
        break;
    case 4:
        ok = carbon_cdef_group_box_dispose(&reference, handle);
        break;
    case 8:
        ok = cfp_private(&reference, 0xdff0, &address, 1, NULL);
        break;
    case 19:
    case 34: {
        uint32 child;
        ok = carbon_cdef_group_box_child(handle, &child);
        if (ok && message == 19) {
            result = child ? 0x22042 : 0x20042;
        }
        else if (ok && child) {
            const uint32 args[] = {child, 34, parameter};
            ok = cfp_import(&reference, 0x24630, "AppearanceLib", "SendControlMessage", args, NELEM(args), NULL);
        }
        break;
    }
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0xf34c : 0xf11c, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_tab_dispose(const ROMlib_carbon_reference* reference, uint32 handle)
{
    if (!handle)
        return 1;
    uint32 storage, list;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage, &list))
        return 0;
    if (list) {
        _Alignas(16) Byte tab[268];
        const uint32 tab_address = US_TO_SYN68K(tab);
        for (int32 index = 1;; ++index) {
            uint16 count;
            if (!cfp_get(list, &storage) || !storage || !toolbox_utils_read_half(storage + 2, &count))
                return 0;
            if (index > (int16)count)
                break;
            uint32 suite;
            const uint32 read[] = {list, (uint32)index, tab_address};
            if (!cfp_private(reference, 0x21a94, read, NELEM(read), NULL) || !cfp_get(tab_address + 0x102, &suite))
                return 0;
            const uint32 dispose[] = {suite, 0};
            if (suite &&
                !cfp_import(reference, 0x243a8, "InterfaceLib", "DisposeIconSuite", dispose, NELEM(dispose), NULL))
                return 0;
        }
        if (!cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &list, 1, NULL))
            return 0;
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
}

static int carbon_cdef_TabCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("TabCDEF", 0x2026c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (message == 23 || message == 30)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) struct {
        carbon_cdef_context context;
        Byte font_state[32];
    } scratch;

    memset(&scratch, 0, sizeof(scratch));
    carbon_cdef_init_context(&scratch.context, call);
    const uint32 address = US_TO_SYN68K(&scratch);
    if (!cfp_write(address + 0xe, handle) || !cfp_private(&reference, 0x2044c, &address, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x20a54, &address, 1, NULL);
        break;
    case 1:
        ok = cfp_private(&reference, 0x20ed4, &address, 1, &result);
        break;
    case 2:
    case 10:
    case 31:
        ok = carbon_cdef_part_region(&reference, 0x20884, address, message, parameter, &result);
        break;
    case 3:
        ok = cfp_private(&reference, 0x20554, &address, 1, NULL);
        break;
    case 4:
        ok = carbon_cdef_tab_dispose(&reference, handle);
        break;
    case 15:
        ok = cfp_private(&reference, 0x21044, &address, 1, &result);
        result = (int16)result;
        break;
    case 19:
        result = 0x220e2;
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x21eb0 : 0x21bf0, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34:
        ok = carbon_cdef_direction_tag(parameter, false);
        break;
    }
    return cfp_private(&reference, 0x20518, &address, 1, NULL) && ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_track_features(const ROMlib_carbon_reference* reference, uint32 control, bool live)
{
    const uint32 tracking[] = {control, 1}, continuous[] = {control, 0x400};
    return cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", tracking, NELEM(tracking), NULL) &&
           (!live ||
            cfp_import(reference, 0x24858, "ToolboxUtils", "SetControlFeature", continuous, NELEM(continuous), NULL));
}

static int carbon_cdef_track_init(const ROMlib_carbon_reference* reference, uint32 control, uint32 record,
                                  uint32 context, uint16 variant, bool slider)
{
    uint32 handle, region;
    if (!slider) {
        return cfp_import(reference, 0x23e68, "ToolboxUtils", "NewRgnSys", NULL, 0, &region) &&
               cfp_write(context + 8, region) && cfp_write(record + 0x1c, region) &&
               carbon_cdef_track_features(reference, control, variant & 2);
    }

    const uint32 size = 8;
    if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle))
        return 0;
    if (handle) {
        uint32 storage;
        if (!cfp_import(reference, 0x23e68, "ToolboxUtils", "NewRgnSys", NULL, 0, &region) ||
            !cfp_write(context + 0xc, region) || !cfp_get(handle, &storage) || !storage ||
            !cfp_write(storage + 4, region))
            return 0;
        if ((variant & 0xa) == 2) {
            uint16 ticks;
            if (!toolbox_utils_read_half(record + 0x12, &ticks) || !toolbox_utils_write_half(storage, ticks) ||
                !cfp_move(record + 0x12, record + 0x14, 2))
                return 0;
        }
    }
    return cfp_write(record + 0x1c, handle) && carbon_cdef_track_features(reference, control, variant & 1);
}

static int carbon_cdef_track_dispose(const ROMlib_carbon_reference* reference, uint32 record, uint32 context,
                                     uint32 handle, uint32 region, bool slider)
{
    if (slider && handle && !cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL))
        return 0;
    return (!region || cfp_import(reference, 0x23fa0, "InterfaceLib", "DisposeRgn", &region, 1, NULL)) &&
           (!slider || cfp_write(context + 0xc, 0)) && cfp_write(context + 8, 0) && cfp_write(record + 0x1c, 0);
}

static int carbon_cdef_track(ROMlib_carbon_ppc_frame* call, bool slider)
{
    const char* name = slider ? "SliderCDEF" : "StdScrollBarCDEF";
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference(name, slider ? 0x1e8ac : 0x19e78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const uint16 variant = call->words[0];
    const int16 message = call->words[2];
    uint32 record, handle, region = 0;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (slider && handle) {
        uint32 storage;
        if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &region))
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    if (!slider)
        region = handle;

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    context.variant = CW(slider ? variant : (uint16)message);
    context.message = CW(slider ? (uint16)message : variant);
    context.parameter = CL(handle);
    const uint32 address = US_TO_SYN68K(&context);
    if ((slider && !cfp_write(address + 0xc, region)) ||
        !cfp_private(&reference, slider ? 0x1ec40 : 0x1a1d4, &address, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 3:
        ok = carbon_cdef_track_init(&reference, control, record, address, variant, slider);
        break;
    case 4:
        ok = carbon_cdef_track_dispose(&reference, record, address, handle, region, slider);
        break;
    case 19:
        result = slider ? (0x2001 | ((variant & 1) ? 0x400 : 0)) : (0x2011 | ((variant & 2) ? 0x400 : 0));
        break;
    case 22:
        if (!slider) {
            const uint32 args[] = {address, parameter};
            ok = cfp_private(&reference, 0x1a378, args, NELEM(args), NULL);
        }
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34: {
        const uint32 args[] = {parameter, slider ? (variant & 1) != 0 : (variant & 2) != 0};
        ok = cfp_private(&reference, slider ? 0x1ede0 : 0x1a3b4, args, NELEM(args), NULL);
        break;
    }
    default: {
        static const uint32 scrollbar_workers[] = {
            [0] = 0x1a618,  [1] = 0x1a780,  [2] = 0x1a4f8,  [5] = 0x1a854,  [6] = 0x1aa58,
            [10] = 0x1a530, [11] = 0x1a560, [13] = 0x1abdc, [26] = 0x1a954,
        };
        static const uint32 slider_workers[] = {
            [0] = 0x1ef58,  [1] = 0x1f0c0,  [2] = 0x1ee50,  [5] = 0x1f168,  [6] = 0x1f32c,
            [10] = 0x1ee88, [11] = 0x1eec8, [13] = 0x1f4b8, [26] = 0x1f268,
        };
        if (message >= 0 && (unsigned)message < NELEM(scrollbar_workers)) {
            const uint32 worker = slider ? slider_workers[message] : scrollbar_workers[message];
            const uint32 args[] = {parameter, address};
            if (worker)
                ok = cfp_private(&reference, worker, args, NELEM(args), message == 1 ? &result : NULL);
        }
        break;
    }
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_StdScrollBarCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_track(call, false);
}

static int carbon_cdef_SliderCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_track(call, true);
}

static int carbon_cdef_button_init(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle,
                                   uint16 button, uint32 context)
{
    const uint32 size = 48;
    if (handle) {
        const uint32 resize[] = {handle, size};
        if (!cfp_import(reference, 0x247f8, "ToolboxUtils", "SetHandleSizeClear", resize, NELEM(resize), NULL))
            return 0;
    }
    else if (!cfp_import(reference, 0x242d0, "InterfaceLib", "NewHandleClear", &size, 1, &handle)) {
        return 0;
    }
    if (!handle)
        return 1;
    if (!cfp_write(record + 0x1c, handle))
        return 0;
    uint32 storage;
    if (!cfp_get(handle, &storage) || !storage)
        return 0;
    if (button == 6 || button == 7) {
        if (!cfp_move(storage, record + 0x16, 2) || !toolbox_utils_write_half(record + 0x16, 1))
            return 0;
    }
    _Alignas(16) uint32 info[2];
    const uint32 info_address = US_TO_SYN68K(info), args[] = {context, info_address, 0};
    return cfp_private(reference, 0x4d40, args, NELEM(args), NULL) && cfp_get(handle, &storage) && storage &&
           cfp_move(storage + 0xc, info_address, sizeof(info));
}

static int carbon_cdef_StdButtonCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("StdButtonCDEF", 0x4070, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    uint16 variant = call->words[0], button = variant & 7;
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (variant & 0x10) {
        if (button != 0 && button != 2 && button != 6 && button != 7)
            variant = (variant & (uint16)~7u) | 1;
        variant &= (uint16)~0x10u;
        button = variant & 7;
    }
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    context.variant = CW(variant);
    context.private_data[4] = button == 0 || button == 6 || button == 7;
    context.private_data[5] = button == 2 || button == 4;
    const Byte highlight = data[0x11];
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle) || !toolbox_utils_write_half(address + 0x14, highlight))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 0:
        ok = cfp_private(&reference, 0x43c0, &address, 1, NULL);
        break;
    case 1:
        ok = cfp_private(&reference, 0x45dc, &address, 1, &result);
        break;
    case 2:
    case 10:
        if (message == 10 || (int32)parameter > 0) {
            const uint32 args[] = {address, message == 2 ? parameter & 0xffffff : parameter};
            ok = cfp_private(&reference, 0x47b8, args, NELEM(args), NULL);
        }
        result = message == 10;
        break;
    case 3:
        ok = carbon_cdef_button_init(&reference, record, handle, button, address);
        break;
    case 4:
        ok = !handle || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    case 14:
        ok = cfp_private(&reference, 0x48a0, &address, 1, NULL);
        break;
    case 16:
        ok = cfp_private(&reference, 0x54ac, &address, 1, &result);
        break;
    case 17:
        if (highlight != 0xff && handle) {
            uint32 storage;
            uint16 active;
            ok = cfp_get(handle, &storage) && storage && toolbox_utils_read_half(storage + 2, &active) &&
                 (!active || cfp_private(&reference, 0x5560, &address, 1, &result));
        }
        break;
    case 19:
        result = 0x2240 | (button == 3 || button == 4 ? 0x4000 : 0) | (context.private_data[5] ? 0x800 : 0);
        break;
    case 20:
    case 21:
        ok = cfp_private(&reference, message == 20 ? 0x4be4 : 0x4a84, &address, 1, &result);
        result = (int16)result;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34: {
        const uint32 args[] = {address, parameter};
        ok = cfp_private(&reference, 0x429c, args, NELEM(args), NULL);
        break;
    }
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_bevel_dispose(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle)
{
    if (!handle)
        return 1;
    uint32 storage, icon;
    uint16 kind;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &icon) ||
        !toolbox_utils_read_half(storage, &kind))
        return 0;
    if (icon) {
        const uint32 suite[] = {icon, 0};
        if ((kind == 1 &&
             !cfp_import(reference, 0x243a8, "InterfaceLib", "DisposeIconSuite", suite, NELEM(suite), NULL)) ||
            (kind == 2 && !cfp_import(reference, 0x243c0, "InterfaceLib", "DisposeCIcon", &icon, 1, NULL)) ||
            (kind == 3 && !cfp_import(reference, 0x243d8, "InterfaceLib", "ReleaseResource", &icon, 1, NULL)) ||
            (kind == 0x84 && !cfp_import(reference, 0x243f0, "IconServicesLib", "ReleaseIconRef", &icon, 1, NULL)))
            return 0;
    }

    uint32 menu;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 8, &menu))
        return 0;
    if (menu) {
        Byte owned;
        if (!toolbox_utils_read_byte(storage + 0x4c, &owned))
            return 0;
        if (!owned) {
            uint16 id;
            if (!toolbox_utils_read_half(storage + 0xc, &id))
                return 0;
            const uint32 args[] = {(int16)id};
            if (!cfp_import(reference, 0x24378, "InterfaceLib", "DeleteMenu", args, NELEM(args), NULL) ||
                !cfp_write(storage + 8, 0))
                return 0;
        }
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
           cfp_write(record + 0x1c, 0);
}

static int carbon_cdef_BevelButtonCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("BevelButtonCDEF", 0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    const Byte* data = carbon_cdef_record(control, &record);
    if (!data || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const Byte highlight = data[0x11];

    _Alignas(16) struct {
        carbon_cdef_context context;
        Byte bevel_state[24];
    } scratch;

    memset(&scratch, 0, sizeof(scratch));
    carbon_cdef_init_context(&scratch.context, call);
    const uint32 address = US_TO_SYN68K(&scratch);
    if (!cfp_write(address + 0xc, handle) || !cfp_private(&reference, 0x190, &address, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 1:
    case 2:
    case 10: {
        const uint32 live_parameter = CL(scratch.context.parameter);
        const uint32 args[] = {address, message == 1 ? live_parameter : parameter};
        const uint32 worker = message == 1 ? 0x9d0 : message == 2 ? 0x744 : 0x770;
        ok = cfp_private(&reference, worker, args, NELEM(args), message == 1 ? &result : NULL);
        break;
    }
    case 4:
        ok = carbon_cdef_bevel_dispose(&reference, record, handle) && cfp_write(address + 0xc, 0);
        break;
    case 17:
        if (highlight != 0xff && handle) {
            uint32 storage;
            Byte active;
            ok = cfp_get(handle, &storage) && storage && toolbox_utils_read_byte(storage + 0x4f, &active) &&
                 (!active || cfp_private(&reference, 0x3f94, &address, 1, &result));
        }
        break;
    case 19:
        if (handle) {
            uint32 storage, menu;
            uint16 kind;
            ok = cfp_get(handle, &storage) && storage && cfp_get(storage + 8, &menu) &&
                 toolbox_utils_read_half(storage + 0x1e, &kind);
            if (ok)
                result = 0x2240 | (kind == 0x200 ? 0x820 : 0) | (menu ? 0x20 : kind == 0x100 ? 0x4000 : 0);
        }
        break;
    case 27:
        result = TICK(" ok ");
        break;
    case 34: {
        uint16 kind, direction;
        static const uint32 tags[] = {0, TICK("bevp"), TICK("beve"), TICK("bevx"), TICK("bevr")};
        ok = toolbox_utils_read_half(parameter, &kind) && toolbox_utils_read_half(parameter + 2, &direction) &&
             cfp_write(parameter + 4, kind == 10 && direction < NELEM(tags) ? tags[direction] : 0);
        break;
    }
    default: {
        static const uint32 workers[] = {
            [0] = 0x808, [3] = 0x2b8, [14] = 0x3c2c, [15] = 0xa50, [16] = 0x3ed0, [20] = 0x36e4, [21] = 0x3268,
        };
        if (message >= 0 && (unsigned)message < NELEM(workers) && workers[message]) {
            ok = cfp_private(&reference, workers[message], &address, 1, message == 0 || message == 3 ? NULL : &result);
            if (message == 15 || message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return cfp_private(&reference, 0x284, &address, 1, NULL) && ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_scroll_text_dispose(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle)
{
    if (!handle)
        return 1;
    uint32 storage, scrollbar;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &scrollbar))
        return 0;
    if (scrollbar) {
        uint32 child, action;
        if (!carbon_cdef_record(scrollbar, &child) || !cfp_get(child + 0x20, &action) ||
            (action && !cfp_import(reference, 0x23ef8, "InterfaceLib", "DisposeRoutineDescriptor", &action, 1, NULL)) ||
            !cfp_import(reference, 0x25038, "InterfaceLib", "DisposeControl", &scrollbar, 1, NULL) ||
            !cfp_get(handle, &storage) || !storage || !cfp_write(storage + 4, 0))
            return 0;
    }
    uint32 editor;
    if (!cfp_get(storage, &editor))
        return 0;
    if (editor && (!cfp_import(reference, 0x24c60, "InterfaceLib", "TEDispose", &editor, 1, NULL) ||
                   !cfp_get(handle, &storage) || !storage || !cfp_write(storage, 0)))
        return 0;
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
           cfp_write(record + 0x1c, 0);
}

static int carbon_cdef_ScrollTextBoxCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ScrollTextBoxCDEF", 0x1ad08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0xc, handle))
        return 0;
    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 2:
    case 10:
        ok = (message == 2 && (int32)parameter <= 0) ||
             carbon_cdef_rect_region(&reference, record, message == 2 ? parameter & 0xffffff : parameter);
        break;
    case 4:
        ok = carbon_cdef_scroll_text_dispose(&reference, record, handle);
        break;
    case 19:
        result = handle ? 0x48 : 0;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    default: {
        static const uint32 workers[] = {
            [0] = 0x1b328,  [1] = 0x1b44c,  [3] = 0x1ae50,  [15] = 0x1b454, [16] = 0x1b6fc, [17] = 0x1b6f0,
            [18] = 0x1b45c, [20] = 0x1b824, [21] = 0x1b704, [22] = 0x1b6f8, [23] = 0x1ba50,
        };
        if (message >= 0 && (unsigned)message < NELEM(workers) && workers[message]) {
            const bool returns_value =
                message == 1 || (message >= 15 && message <= 17) || message == 20 || message == 21;
            ok = cfp_private(&reference, workers[message], &address, 1, returns_value ? &result : NULL);
            if (message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_list_box_dispose(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle)
{
    if (!handle)
        return cfp_write(record + 0x1c, 0);
    uint32 storage, list;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage, &list))
        return 0;
    if (list) {
        _Alignas(16) uint32 root = 0;
        uint32 window, status;
        if (!cfp_get(record + 4, &window))
            return 0;
        const uint32 args[] = {window, US_TO_SYN68K(&root)};
        if (!cfp_import(reference, 0x24600, "AppearanceLib", "GetRootControl", args, NELEM(args), &status))
            return 0;
        if (!(int16)status) {
            uint32 data;
            if (!cfp_get(list, &data) || !data || !cfp_clear(data + 0x1c, 8))
                return 0;
        }
        if (!cfp_import(reference, 0x25230, "InterfaceLib", "LDispose", &list, 1, NULL))
            return 0;
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
           cfp_write(record + 0x1c, 0);
}

static int carbon_cdef_list_box_region(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle,
                                       uint32 region)
{
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    uint32 storage;
    uint16 focused;
    if (!handle || !cfp_get(handle, &storage) || !storage || !toolbox_utils_read_half(storage + 0xc, &focused) ||
        !cfp_move(address, record + 8, sizeof(bounds)))
        return 0;
    const uint32 inset = focused ? (uint32)-5 : (uint32)-2;
    const uint32 adjust[] = {address, inset, inset}, args[] = {region, address};
    return cfp_import(reference, 0x23d48, "InterfaceLib", "InsetRect", adjust, NELEM(adjust), NULL) &&
           cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_ListBoxCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ListBoxCDEF", 0x11d8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle) || message == 17)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (!cfp_write(address + 0x14, handle))
        return 0;

    uint32 result = 0;
    bool ok = true;
    const bool setup = message == 0 || message == 1 || message == 2 || message == 10 || message == 15 ||
                       message == 16 || message == 22;
    if (setup && !cfp_private(&reference, 0x11f9c, &address, 1, NULL))
        return 0;
    switch (message) {
    case 2:
    case 10:
        ok = (message == 2 && (int32)parameter <= 0) ||
             carbon_cdef_list_box_region(&reference, record, handle, message == 2 ? parameter & 0xffffff : parameter);
        break;
    case 4:
        ok = carbon_cdef_list_box_dispose(&reference, record, handle);
        break;
    case 19:
        result = 0x174;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    default: {
        static const uint32 workers[] = {
            [0] = 0x1243c,  [1] = 0x12ae8,  [3] = 0x12068,  [15] = 0x12f9c,
            [16] = 0x12b5c, [20] = 0x132dc, [21] = 0x13138, [22] = 0x12a08,
        };
        if (message >= 0 && (unsigned)message < NELEM(workers) && workers[message]) {
            const bool returns_value = message == 1 || message == 15 || message == 16 || message == 20 || message == 21;
            ok = cfp_private(&reference, workers[message], &address, 1, returns_value ? &result : NULL);
            if (message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return cfp_private(&reference, 0x12034, &address, 1, NULL) && ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_edit_dispose(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle, bool shrink)
{
    if (!handle)
        return cfp_write(record + 0x1c, 0);
    const uint32 document_offset = shrink ? 4 : 0x3a;
    uint32 storage, document;
    if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + document_offset, &document))
        return 0;
    if (document) {
        if (!cfp_import(reference, 0x24c18, "InterfaceLib", "FixTSMDocument", &document, 1, NULL) ||
            !cfp_get(handle, &storage) || !storage || !cfp_get(storage + document_offset, &document) ||
            !cfp_import(reference, 0x24c30, "InterfaceLib", "DeactivateTSMDocument", &document, 1, NULL) ||
            !cfp_get(handle, &storage) || !storage || !cfp_get(storage + document_offset, &document) ||
            !cfp_import(reference, 0x24c48, "InterfaceLib", "DeleteTSMDocument", &document, 1, NULL))
            return 0;
    }
    uint16 flags = 0;
    uint32 editor;
    if (!cfp_get(handle, &storage) || !storage || (!shrink && !toolbox_utils_read_half(storage + 0x36, &flags)) ||
        !cfp_get(storage + (flags & 1 ? 8 : 0), &editor))
        return 0;
    if ((flags & 1) ? !cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &editor, 1, NULL)
                    : !cfp_import(reference, 0x24c60, "InterfaceLib", "TEDispose", &editor, 1, NULL))
        return 0;
    if (!shrink) {
        uint32 auxiliary;
        if (!cfp_get(handle, &storage) || !storage || !cfp_get(storage + 4, &auxiliary) ||
            (auxiliary && !cfp_import(reference, 0x24c60, "InterfaceLib", "TEDispose", &auxiliary, 1, NULL)))
            return 0;
    }
    return cfp_import(reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
           cfp_write(record + 0x1c, 0);
}

static int carbon_cdef_edit_region(const ROMlib_carbon_reference* reference, uint32 control, uint32 record,
                                   uint32 handle, uint32 region, bool shrink)
{
    uint32 storage, bounds_source = record + 8;
    uint16 focus;
    if (!handle || !cfp_get(handle, &storage) || !storage ||
        !toolbox_utils_read_half(storage + (shrink ? 0x5a : 0x14), &focus))
        return 0;

    int32 inset;
    if (shrink) {
        uint32 editor, data, active = 0;
        if (!cfp_get(storage, &editor) || !editor || !cfp_get(editor, &data) || !data)
            return 0;
        bounds_source = data + 8;
        if (focus && !cfp_import(reference, 0x24768, "AppearanceLib", "IsControlActive", &control, 1, &active))
            return 0;
        inset = active & 0xff ? -3 : -1;
    }
    else {
        inset = focus ? -5 : -4;
    }
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    const uint32 adjust[] = {address, (uint32)inset, (uint32)inset}, args[] = {region, address};
    return cfp_move(address, bounds_source, sizeof(bounds)) &&
           cfp_import(reference, 0x23d48, "InterfaceLib", "InsetRect", adjust, NELEM(adjust), NULL) &&
           cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_edit_field(ROMlib_carbon_ppc_frame* call, bool shrink)
{
    const char* name = shrink ? "ShrinkToFitEditFieldCDEF" : "EditTextCDEF";
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference(name, shrink ? 0x1bf5c : 0x9f04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle) || message == 45)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) carbon_cdef_context context;
    carbon_cdef_init_context(&context, call);
    const uint32 address = US_TO_SYN68K(&context);
    if (shrink) {
        if (!toolbox_utils_write_half(address + 4, message) || !cfp_write(address + 6, parameter) ||
            !cfp_write(address + 0xa, handle))
            return 0;
    }
    else if (!cfp_write(address + 0xc, handle)) {
        return 0;
    }
    if (message != 3 && (handle || message != 4) &&
        !cfp_private(&reference, shrink ? 0x1c430 : 0xc234, &address, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 2:
    case 10:
        ok = (message == 2 && (int32)parameter <= 0) ||
             carbon_cdef_edit_region(&reference, control, record, handle,
                                     message == 2 ? parameter & 0xffffff : parameter, shrink);
        break;
    case 3: {
        const uint32 args[] = {address, call->words[0]};
        ok = cfp_private(&reference, shrink ? 0x1c0ec : 0xa074, args, shrink ? 2 : 1, NULL);
        break;
    }
    case 4:
        ok = carbon_cdef_edit_dispose(&reference, record, handle, shrink);
        break;
    case 19:
        result = 0x1037c;
        break;
    case 27:
        result = TICK(" ok ");
        break;
    default: {
        static const uint32 standard_workers[] = {
            [0] = 0xa56c,  [1] = 0xab2c,  [14] = 0xbc0c, [15] = 0xcdcc, [16] = 0xaba0,
            [17] = 0xd1a4, [18] = 0xd320, [20] = 0xb51c, [21] = 0xb058, [22] = 0xaa44,
        };
        static const uint32 shrink_workers[] = {
            [0] = 0x1cee8,  [1] = 0x1cd68,  [14] = 0x1ce40, [15] = 0x1d420, [16] = 0x1d984,
            [17] = 0x1d5f0, [18] = 0x1d534, [20] = 0x1e28c, [21] = 0x1df70, [22] = 0x1d334,
        };
        if (message >= 0 && (unsigned)message < NELEM(standard_workers)) {
            const uint32 worker = shrink ? shrink_workers[message] : standard_workers[message];
            const bool returns_value =
                message == 1 || (message >= 14 && message <= 17) || message == 20 || message == 21;
            if (worker)
                ok = cfp_private(&reference, worker, &address, 1, returns_value ? &result : NULL);
            if (message == 15 || message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_EditTextCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_edit_field(call, false);
}

static int carbon_cdef_ShrinkToFitEditFieldCDEF(ROMlib_carbon_ppc_frame* call)
{
    return carbon_cdef_edit_field(call, true);
}

static int carbon_cdef_clock_sound(uint32 parameter)
{
    uint16 part, action;
    if (!toolbox_utils_read_half(parameter, &part) || !toolbox_utils_read_half(parameter + 2, &action))
        return 0;
    static const uint32 increment[] = {0, TICK("laup"), TICK("lare"), TICK("larx"), TICK("laur")};
    static const uint32 decrement[] = {0, TICK("ladp"), TICK("lare"), TICK("larx"), TICK("ladr")};
    uint32 tag = 0;
    if (action < NELEM(increment)) {
        if (part == 20)
            tag = increment[action];
        else if (part == 21)
            tag = decrement[action];
    }
    return cfp_write(parameter + 4, tag);
}

static int carbon_cdef_clock_region(const ROMlib_carbon_reference* reference, uint32 record, uint32 handle,
                                    uint32 region)
{
    _Alignas(16) Rect bounds;
    const uint32 address = US_TO_SYN68K(&bounds);
    const uint32 inset[] = {address, (uint32)-3, (uint32)-3}, args[] = {region, address};
    return cfp_move(address, record + 8, sizeof(bounds)) &&
           (!handle || cfp_import(reference, 0x23d48, "InterfaceLib", "InsetRect", inset, NELEM(inset), NULL)) &&
           cfp_import(reference, 0x23e98, "InterfaceLib", "RectRgn", args, NELEM(args), NULL);
}

static int carbon_cdef_ClockCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("ClockCDEF", 0x59dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[1], parameter = call->words[3];
    const int16 message = call->words[2];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle) || (message != 3 && !handle) ||
        message == 15 || message == 17)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(16) struct {
        carbon_cdef_context context;
        Byte drawing_state[84];
    } scratch;

    memset(&scratch, 0, sizeof(scratch));
    carbon_cdef_init_context(&scratch.context, call);
    const uint32 address = US_TO_SYN68K(&scratch);
    if (!cfp_write(address + 0x14, handle) || !cfp_private(&reference, 0x5c08, &address, 1, NULL))
        return 0;

    uint32 result = 0;
    bool ok = true;
    switch (message) {
    case 2:
    case 10:
        ok = (message == 2 && (int32)parameter <= 0) ||
             carbon_cdef_clock_region(&reference, record, handle, message == 2 ? parameter & 0xffffff : parameter);
        break;
    case 4: {
        uint32 storage, clock;
        ok = cfp_get(handle, &storage) && storage && cfp_get(storage, &clock) &&
             (!clock || cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &clock, 1, NULL)) &&
             cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL);
        break;
    }
    case 18:
    case 19: {
        uint32 storage, clock;
        ok = cfp_get(handle, &storage) && storage && cfp_get(storage, &clock);
        if (ok && message == 19) {
            uint32 current;
            uint16 flags;
            ok = clock && cfp_get(clock, &current) && current && toolbox_utils_read_half(current + 0x30, &flags);
            if (ok)
                result = flags & 2 ? 0x278 : 0x237c;
        }
        else if (ok && clock) {
            uint32 visible;
            ok = cfp_import(&reference, 0x24a08, "AppearanceLib", "IsControlVisible", &control, 1, &visible) &&
                 cfp_get(handle, &storage) && storage && cfp_get(storage, &clock);
            if (ok) {
                const uint32 update[] = {clock, visible};
                ok = cfp_private(&reference, 0x9884, update, NELEM(update), NULL);
            }
        }
        break;
    }
    case 27:
        result = TICK(" ok ");
        break;
    case 34:
        ok = carbon_cdef_clock_sound(parameter);
        break;
    default: {
        static const uint32 workers[] = {
            [0] = 0x5ff8,  [1] = 0x6058,  [3] = 0x5d20,  [14] = 0x63d8,
            [16] = 0x629c, [20] = 0x61d0, [21] = 0x60f0, [22] = 0x6398,
        };
        if (message >= 0 && (unsigned)message < NELEM(workers) && workers[message]) {
            ok = cfp_private(&reference, workers[message], &address, 1,
                             message == 0 || message == 3 || message == 22 ? NULL : &result);
            if (message == 20 || message == 21)
                result = (int16)result;
        }
        break;
    }
    }
    return cfp_private(&reference, 0x5cd0, &address, 1, NULL) && ok && carbon_cdef_result(call, result);
}

static int carbon_cdef_PopupButtonCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_cdef_reference("PopupButtonCDEF", 0x15f54, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 message = call->words[2];
    if (message != 4 && message != 19 && message != 27)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 control = call->words[1];
    uint32 record, handle;
    if (!carbon_cdef_record(control, &record) || !cfp_get(record + 0x1c, &handle))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (handle) {
        uint32 storage;
        Byte external_menu;
        if (!cfp_get(handle, &storage) || !storage || !toolbox_utils_read_byte(storage + 0x2c, &external_menu))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!external_menu) {
            /* The saved path installs and later restores a temporarily loaded menu. */
            return ROMlib_carbon_invoke_frame(reference.function, call);
        }
    }
    if (message == 19)
        return carbon_cdef_result(call, call->words[0] & 0x10 ? 0x2240 : 0x2260);
    if (message == 27)
        return carbon_cdef_result(call, TICK(" ok "));
    if (!handle)
        return carbon_cdef_result(call, 0);

    uint32 state;
    if (!cfp_import(&reference, 0x24330, "InterfaceLib", "HGetState", &control, 1, &state) ||
        !cfp_import(&reference, 0x23d78, "InterfaceLib", "HLock", &control, 1, NULL))
        return 0;
    const bool disposed = cfp_import(&reference, 0x24408, "InterfaceLib", "DisposeHandle", &handle, 1, NULL) &&
                          cfp_write(record + 0x1c, 0);
    const uint32 restore[] = {control, state};
    return cfp_import(&reference, 0x24390, "InterfaceLib", "HSetState", restore, NELEM(restore), NULL) && disposed &&
           carbon_cdef_result(call, 0);
}

#endif
