/*+===================================================================
  File:      controls_companion.h

  Summary:   Native entry bodies for the System 9 ControlsLib fragment.

  Classes:   None.

  Functions: Private ControlsLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 ControlsLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_CONTROLS_COMPANION_H
#define ROMAW_CARBON_CONTROLS_COMPANION_H

static int controls_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                        ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ControlsLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xc580 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0xfd8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int controls_companion_aux(const ROMlib_carbon_reference* reference, uint32 handle, uint32* auxiliary)
{
    if (!handle) {
        *auxiliary = 0;
        return 1;
    }
    uint32 process, context, table = 0;
    if (!cfp_get(0x2b6, &process) || !cfp_get(process + 0x2a4, &context))
        return 0;
    if (context && !cfp_get(context + 0xc, &table))
        return 0;
    if (!toolbox_utils_lookup_record(table, handle, auxiliary))
        return 0;
    if (*auxiliary)
        return 1;

    uint32 system_context;
    const uint32 global = cfp_toc(reference, 0x1f8);
    table = 0;
    if (global && !cfp_get(global, &system_context))
        return 0;
    if (global && system_context && !cfp_get(system_context + 0xc, &table))
        return 0;
    return toolbox_utils_lookup_record(table, handle, auxiliary);
}

static int controls_companion_collection(const ROMlib_carbon_reference* reference, uint32 auxiliary, bool create,
                                         uint32* collection)
{
    if (!cfp_get(auxiliary + 0x2e, collection))
        return 0;
    if (!create || *collection)
        return 1;

    uint32 old_zone, new_zone;
    if (!cfp_get(auxiliary + 0x14, &new_zone) || !cfp_private(reference, 0xb758, NULL, 0, &old_zone) ||
        !cfp_private(reference, 0xb788, &new_zone, 1, NULL))
        return 0;
    const int allocated = cfp_private(reference, 0xc4d8, NULL, 0, collection);
    const int restored = cfp_private(reference, 0xb788, &old_zone, 1, NULL);
    if (!allocated || !restored)
        return 0;
    if (!*collection)
        return 1;

    const uint32 defaults[] = {*collection, 0x40000000, 0};
    return cfp_write(auxiliary + 0x2e, *collection) && cfp_private(reference, 0xc4f0, defaults, NELEM(defaults), NULL);
}

static int controls_companion_property_call(const ROMlib_carbon_reference* reference,
                                            enum carbon_property_operation operation, uint32 collection, uint32 creator,
                                            uint32 tag, const uint32* args, uint32* status)
{
    _Alignas(16) uint32 length = CL(args[0]), attributes = 0;
    const uint32 get[] = {collection, creator, tag, US_TO_SYN68K(&length), args[2]};
    const uint32 size[] = {collection, creator, tag, args[0], 0};
    const uint32 set[] = {collection, creator, tag, args[0], args[1]};
    const uint32 remove[] = {collection, creator, tag};
    const uint32 info[] = {collection, creator, tag, 0, 0, US_TO_SYN68K(&attributes)};
    const uint32 enable = (args[0] & 1) << 30, disable = (args[1] & 1) << 30;
    const uint32 add_flags[] = {collection, creator, tag, enable, enable};
    const uint32 clear_flags[] = {collection, creator, tag, disable, 0};

    uint32 result;
    switch (operation) {
    case property_get:
        if (!cfp_private(reference, 0xc568, get, NELEM(get), &result))
            return 0;
        if (!(int16)result && args[1] && !cfp_write(args[1], CL(length)))
            return 0;
        break;
    case property_size:
        if (!cfp_private(reference, 0xc568, size, NELEM(size), &result))
            return 0;
        break;
    case property_set:
        if (!cfp_private(reference, 0xc550, set, NELEM(set), &result))
            return 0;
        break;
    case property_remove:
        if (!cfp_private(reference, 0xc538, remove, NELEM(remove), &result))
            return 0;
        break;
    case property_attributes:
        if (!cfp_private(reference, 0xc520, info, NELEM(info), &result))
            return 0;
        if (!(int16)result && !cfp_write(args[0], (CL(attributes) >> 30) & 1))
            return 0;
        break;
    case property_change:
        if (!cfp_private(reference, 0xc508, add_flags, NELEM(add_flags), &result))
            return 0;
        if (!(int16)result && !cfp_private(reference, 0xc508, clear_flags, NELEM(clear_flags), &result))
            return 0;
        break;
    default:
        return 0;
    }
    const int16 error = (int16)result;
    const bool read_or_remove = operation == property_get || operation == property_size || operation == property_remove;
    *status =
        (uint32)(int32)(((read_or_remove && error) || error == -0x1677) && operation != property_set ? -0x15e4 : error);
    return 1;
}

static int controls_companion_property(const char* name, uint32 offset, enum carbon_property_operation operation,
                                       bool system, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32* words = call->words;
    const uint32 system_creator = 0x6d616373;
    const uint32 creator = system ? system_creator : words[1];
    uint32 status = 0, auxiliary, collection;
    if (!system && creator == system_creator)
        status = (uint32)-0x15e3;
    else if (!controls_companion_aux(&reference, words[0], &auxiliary))
        return 0;
    else if (!auxiliary)
        status = (uint32)-0x7787;
    else {
        const uint32* args = words + (system ? 2 : 3);
        if ((operation == property_get && !args[2]) || (operation == property_set && !args[1]) ||
            ((operation == property_size || operation == property_attributes) && !args[0]))
            status = (uint32)paramErr;
        else if (!controls_companion_collection(&reference, auxiliary, operation == property_set, &collection))
            return 0;
        else if (!collection)
            status = (uint32)(operation == property_set ? memFullErr : -0x15e4);
        else if (!controls_companion_property_call(&reference, operation, collection, creator, args[-1], args, &status))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

#define CONTROL_COMPANION_PROPERTY(name, offset, operation, system)                            \
    static int carbon_ctl_##name(ROMlib_carbon_ppc_frame* call)                                \
    {                                                                                          \
        return controls_companion_property(#name, offset, property_##operation, system, call); \
    }

CONTROL_COMPANION_PROPERTY(GetControlProperty, 0xa6c8, get, 0)
CONTROL_COMPANION_PROPERTY(GetControlPropertySize, 0xa70c, size, 0)
CONTROL_COMPANION_PROPERTY(SetControlProperty, 0xa750, set, 0)
CONTROL_COMPANION_PROPERTY(RemoveControlProperty, 0xa794, remove, 0)
CONTROL_COMPANION_PROPERTY(GetControlPropertyAttributes, 0xa7d8, attributes, 0)
CONTROL_COMPANION_PROPERTY(ChangeControlPropertyAttributes, 0xa81c, change, 0)
CONTROL_COMPANION_PROPERTY(GetControlSystemProperty, 0xa860, get, 1)
CONTROL_COMPANION_PROPERTY(GetControlSystemPropertySize, 0xa8a4, size, 1)
CONTROL_COMPANION_PROPERTY(SetControlSystemProperty, 0xa8d8, set, 1)
CONTROL_COMPANION_PROPERTY(RemoveControlSystemProperty, 0xa914, remove, 1)
CONTROL_COMPANION_PROPERTY(GetControlSystemPropertyAttributes, 0xa940, attributes, 1)
CONTROL_COMPANION_PROPERTY(ChangeControlSystemPropertyAttributes, 0xa974, change, 1)

#undef CONTROL_COMPANION_PROPERTY

static int carbon_ctl_IsValidControlHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("IsValidControlHandle", 0x2c84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    call->words[0] = auxiliary != 0;
    return 1;
}

static int controls_companion_id(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    const uint32 identifier = call->words[1];
    if (!auxiliary || (set && !identifier)) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    call->words[0] = noErr;
    return !identifier || (set ? cfp_move(auxiliary + 0x38, identifier, 8) : cfp_move(identifier, auxiliary + 0x38, 8));
}

static int carbon_ctl_SetControlID(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_id("SetControlID", 0x2ccc, true, call);
}

static int carbon_ctl_GetControlID(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_id("GetControlID", 0x2d54, false, call);
}

static int controls_companion_record_field(const char* name, uint32 offset, uint32 field, bool set,
                                           ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary, record;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        if (!set)
            call->words[0] = 0;
        return 1;
    }
    if (!cfp_get(call->words[0], &record))
        return 0;
    return set ? cfp_write(record + field, call->words[1]) : cfp_get(record + field, &call->words[0]);
}

static int carbon_ctl___GetControlAction(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_record_field("__GetControlAction", 0x3db4, 0x20, false, call);
}

static int carbon_ctl___SetControlAction(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_record_field("__SetControlAction", 0x3e18, 0x20, true, call);
}

static int carbon_ctl___GetControlReference(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_record_field("__GetControlReference", 0x3e78, 0x24, false, call);
}

static int carbon_ctl___SetControlReference(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_record_field("__SetControlReference", 0x3edc, 0x24, true, call);
}

static int carbon_ctl___GetControlTitle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetControlTitle", 0x3f3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary, record;
    Byte length;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    return cfp_get(call->words[0], &record) && toolbox_utils_read_byte(record + 0x28, &length) &&
           cfp_move(call->words[1], record + 0x28, length + 1u);
}

static int carbon_ctl___GetControlVariant(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetControlVariant", 0x5c80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = 0;
        return 1;
    }

    _Alignas(16) uint32 output;
    const uint32 arguments[] = {call->words[0], US_TO_SYN68K(&output)};
    uint32 record, flags;
    if (!cfp_private(&reference, 0xc2e0, arguments, NELEM(arguments), NULL) || !cfp_get(CL(output), &record) ||
        !cfp_get(record + 0xe, &flags))
        return 0;
    call->words[0] = (flags >> 24) & 0x0f;
    return 1;
}

static int controls_companion_tree_lookup(const ROMlib_carbon_reference* reference, uint32 handle, uint32* record,
                                          uint32* node)
{
    _Alignas(16) uint32 output;
    uint32 window, result;
    if (!cfp_get(handle, record) || !cfp_get(*record + 4, &window))
        return 0;
    const uint32 args[] = {window, handle, US_TO_SYN68K(&output)};
    if (!cfp_private(reference, 0x6c40, args, NELEM(args), &result))
        return 0;
    *node = (Byte)result ? CL(output) : 0;
    return 1;
}

static int controls_companion_state(const char* name, uint32 offset, bool visible, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary, record, node;
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = 0;
        return 1;
    }
    if (!controls_companion_tree_lookup(&reference, call->words[0], &record, &node))
        return 0;
    if (node)
        return cfp_private(&reference, visible ? 0x7b14 : 0x8714, &node, 1, &call->words[0]);
    Byte value;
    if (!toolbox_utils_read_byte(record + (visible ? 0x10 : 0x11), &value))
        return 0;
    call->words[0] = visible ? value != 0 : value < 0xfe;
    return 1;
}

static int carbon_ctl___IsControlVisible(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_state("__IsControlVisible", 0x7e8, true, call);
}

static int carbon_ctl___IsControlActive(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_state("__IsControlActive", 0x868, false, call);
}

static int controls_companion_activate(const char* name, uint32 offset, bool activate, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    uint32 auxiliary, record, node;
    if (!controls_companion_aux(&reference, handle, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    if (!controls_companion_tree_lookup(&reference, handle, &record, &node))
        return 0;
    call->words[0] = noErr;
    if (node) {
        const uint32 args[] = {node, activate ? 1 : 0xff, 1};
        return cfp_private(&reference, activate ? 0x8404 : 0x8220, args, activate ? 2 : 3, NULL);
    }

    const uint32 query[] = {handle, 0x10};
    const uint32 message[] = {handle, 0x16, activate};
    uint32 supports_activation;
    if (!cfp_private(&reference, 0xbba8, query, NELEM(query), &supports_activation))
        return 0;
    if ((Byte)supports_activation && !cfp_private(&reference, 0x304, message, NELEM(message), NULL))
        return 0;
    if (!cfp_get(handle, &record))
        return 0;
    Byte* highlight = ROMlib_carbon_guest_memory(record + 0x11, 1, 1);
    if (!highlight)
        return 0;
    *highlight = activate ? 0 : 0xff;
    return cfp_private(&reference, 0xc2f8, &handle, 1, NULL);
}

static int carbon_ctl___ActivateControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_activate("__ActivateControl", 0x8e4, true, call);
}

static int carbon_ctl___DeactivateControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_activate("__DeactivateControl", 0x994, false, call);
}

static int carbon_ctl___GetControlFeatures(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetControlFeatures", 0x1424, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0], output = call->words[1];
    uint32 auxiliary, features;
    Byte cached, supports_features;
    if (!output || !handle) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    if (!controls_companion_aux(&reference, handle, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    if (!cfp_write(output, 0) || !toolbox_utils_read_byte(auxiliary + 0x29, &cached))
        return 0;
    if (!cached) {
        if (!toolbox_utils_read_byte(auxiliary + 0x28, &supports_features))
            return 0;
        if (!supports_features) {
            call->words[0] = (uint32)-0x7774;
            return 1;
        }
        const uint32 message[] = {handle, 0x13, 0};
        if (!cfp_private(&reference, 0xbbc0, message, NELEM(message), &features) ||
            !cfp_write(auxiliary + 0x2a, features))
            return 0;
        Byte* valid_cache = ROMlib_carbon_guest_memory(auxiliary + 0x29, 1, 1);
        if (!valid_cache)
            return 0;
        *valid_cache = 1;
    }
    call->words[0] = noErr;
    return cfp_get(auxiliary + 0x2a, &features) && cfp_write(output, features);
}

static int controls_companion_drag(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 auxiliary;
    const uint32 value = call->words[1];
    if (!controls_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    if (!auxiliary || (!set && !value)) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    Byte* flag = ROMlib_carbon_guest_memory(auxiliary + 0x36, 1, set);
    if (!flag)
        return 0;
    call->words[0] = noErr;
    if (set) {
        *flag = (Byte)value;
        uint32 window;
        if (!cfp_get(auxiliary + 0xc, &window))
            return 0;
        const uint32 args[] = {auxiliary, window};
        return cfp_private(&reference, 0xb29c, args, NELEM(args), NULL);
    }
    Byte* out = ROMlib_carbon_guest_memory(value, 1, 1);
    if (!out)
        return 0;
    *out = *flag;
    return 1;
}

static int carbon_ctl_SetControlDragTrackingEnabled(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_drag("SetControlDragTrackingEnabled", 0xb0fc, true, call);
}

static int carbon_ctl_IsControlDragTrackingEnabled(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_drag("IsControlDragTrackingEnabled", 0xb160, false, call);
}

static int carbon_ctl_IsAutomaticControlDragTrackingEnabledForWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        controls_companion_reference("IsAutomaticControlDragTrackingEnabledForWindow", 0xb214, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (!output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(16) Byte flag = 0;
    const uint32 args[] = {call->words[0], 0x63647267, 1, 0, US_TO_SYN68K(&flag)};
    uint32 status;
    if (!cfp_private(&reference, 0xbdd0, args, NELEM(args), &status))
        return 0;
    if (status == (uint32)-0x15e4) {
        flag = 1;
        status = noErr;
    }
    call->words[0] = status;
    return status || cfp_move(output, US_TO_SYN68K(&flag), 1);
}

static int carbon_ctl___GetRootControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetRootControl", 0x5cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], output = call->words[1];
    uint32 valid, root;
    if ((output && !cfp_write(output, 0)) || !cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!output || !(Byte)valid) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(16) uint32 node;
    const uint32 args[] = {window, US_TO_SYN68K(&node)};
    if (!cfp_private(&reference, 0x6740, args, NELEM(args), &valid))
        return 0;
    if (!(Byte)valid) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }
    root = CL(node);
    call->words[0] = noErr;
    return cfp_private(&reference, 0x6818, &root, 1, &root) && cfp_write(output, root);
}

static int controls_companion_data(const char* name, uint32 offset, unsigned operation, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32* words = call->words;
    const uint32 output = operation == 2 ? words[3] : operation == 1 ? words[5] : 0;
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, words[0], &auxiliary))
        return 0;
    if (!auxiliary || (operation == 2 && !output)) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }

    _Alignas(16) uint32 features = 0;
    const uint32 query[] = {words[0], operation == 2 ? 0x40 : US_TO_SYN68K(&features)};
    uint32 status;
    if (!cfp_private(&reference, operation == 2 ? 0xbba8 : 0xbd10, query, NELEM(query), &status))
        return 0;
    if (operation == 2 ? !(Byte)status : (int16)status || !(CL(features) & 0x40)) {
        call->words[0] = (uint32)-0x7774;
        return 1;
    }

    _Alignas(16) uint32 data[] = {
        CL(words[2]),
        CL((uint32)(int32)(int16)words[1]),
        CL(operation == 2 ? 0 : words[3]),
        CL(operation == 2 ? 0 : words[4]),
    };
    const uint32 message[] = {words[0], operation ? 0x15 : 0x14, US_TO_SYN68K(data)};
    if (!cfp_private(&reference, 0xbbc0, message, NELEM(message), &status))
        return 0;
    call->words[0] = status;
    return status || !output || cfp_write(output, CL(data[2]));
}

static int carbon_ctl___SetControlData(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_data("__SetControlData", 0x1510, 0, call);
}

static int carbon_ctl___GetControlData(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_data("__GetControlData", 0x15b4, 1, call);
}

static int carbon_ctl___GetControlDataSize(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_data("__GetControlDataSize", 0x1678, 2, call);
}

static int carbon_ctl___ScrollDelay(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__ScrollDelay", 0x20b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 interval = call->words[1] - call->words[0] + 4;
    const uint32 deadline = call->words[1] + (interval ? 48 / interval : 0);
    uint32 now, still_down;
    for (;;) {
        if (!cfp_private(&reference, 0xc010, NULL, 0, &now))
            return 0;
        if (now >= deadline)
            break;
        if (!cfp_private(&reference, 0xc058, NULL, 0, &still_down))
            return 0;
        if (!(Byte)still_down)
            break;
        if (!cfp_private(&reference, 0xc178, NULL, 0, NULL))
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int controls_companion_range(const char* name, uint32 offset, unsigned index, bool set,
                                    ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], input = (uint32)(int32)(int16)call->words[1];
    uint32 auxiliary, current;
    if (!controls_companion_aux(&reference, handle, &auxiliary))
        return 0;
    if (!auxiliary) {
        if (!set)
            call->words[0] = 0;
        return 1;
    }

    const uint32 field = auxiliary + 0x18 + 4 * index;
    if (!cfp_private(&reference, 0x3098, &auxiliary, 1, NULL) || !cfp_get(field, &current))
        return 0;
    if (!set) {
        call->words[0] = (current & 0x7fff) | ((current >> 16) & 0x8000);
        return 1;
    }
    if (current == input)
        return 1;
    uint32 record;
    return cfp_get(handle, &record) && cfp_write(field, input) &&
           toolbox_utils_write_half(record + 0x12 + 2 * index, (uint16)input) &&
           cfp_private(&reference, 0x3124, &auxiliary, 1, NULL);
}

static int carbon_ctl___GetControlValue(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__GetControlValue", 0x3988, 0, false, call);
}

static int carbon_ctl___SetControlValue(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__SetControlValue", 0x3a30, 0, true, call);
}

static int carbon_ctl___GetControlMaximum(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__GetControlMaximum", 0x3aec, 2, false, call);
}

static int carbon_ctl___SetControlMaximum(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__SetControlMaximum", 0x3b94, 2, true, call);
}

static int carbon_ctl___GetControlMinimum(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__GetControlMinimum", 0x3c50, 1, false, call);
}

static int carbon_ctl___SetControlMinimum(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_range("__SetControlMinimum", 0x3cf8, 1, true, call);
}

static int carbon_ctl___GetKeyboardFocus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetKeyboardFocus", 0x10ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], output = call->words[1];
    uint32 status;
    if (!cfp_private(&reference, 0xba88, &window, 1, &status))
        return 0;
    if (!(Byte)status || !output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(16) uint32 node;
    const uint32 args[] = {window, US_TO_SYN68K(&node)};
    if (!cfp_private(&reference, 0x6740, args, NELEM(args), &status))
        return 0;
    if (!(Byte)status) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }
    if (!cfp_private(&reference, 0x8e18, args, NELEM(args), &status))
        return 0;
    call->words[0] = (uint32)(int32)(int16)status;
    if (call->words[0])
        return 1;
    uint32 focus = CL(node);
    if (focus && !cfp_private(&reference, 0x6818, &focus, 1, &focus))
        return 0;
    return cfp_write(output, focus);
}

static int carbon_ctl_SetAutomaticControlDragTrackingEnabledForWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        controls_companion_reference("SetAutomaticControlDragTrackingEnabledForWindow", 0xb1e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0];
    const bool enable = (Byte)call->words[1] != 0;
    _Alignas(16) Byte state = 0;
    uint32 status = noErr;
    call->words[0] = noErr;

    if (!enable) {
        const uint32 get[] = {window, 0x63647267, 1, 0, US_TO_SYN68K(&state)};
        if (!cfp_private(&reference, 0xbdd0, get, NELEM(get), &status))
            return 0;
        if (status || state != 1)
            return 1;
    }
    state = enable;
    const uint32 set[] = {window, 0x63647267, 1, US_TO_SYN68K(&state)};
    if (!cfp_private(&reference, 0xbde8, set, NELEM(set), &status))
        return 0;
    if (enable && status)
        return 1;

    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 tracking[] = {toc + 0x86c, window, 0};
    const uint32 receive[] = {toc + 0x88c, window, 0};
    return cfp_private(&reference, enable ? 0xbe48 : 0xbfe0, tracking, enable ? 3 : 2, NULL) &&
           cfp_private(&reference, enable ? 0xbe60 : 0xbff8, receive, enable ? 3 : 2, NULL);
}

static int controls_companion_hierarchy_query(const char* name, uint32 offset, unsigned operation,
                                              ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0], output = call->words[operation == 2 ? 2 : 1];
    const uint16 index = (uint16)call->words[1];
    uint32 auxiliary, window, record, status;
    if (!controls_companion_aux(&reference, handle, &auxiliary))
        return 0;
    if (!auxiliary || !output || (operation == 2 && !index)) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(16) uint32 root;
    if (!cfp_get(handle, &record) || !cfp_get(record + 4, &window))
        return 0;
    const uint32 args[] = {window, US_TO_SYN68K(&root)};
    if (!cfp_private(&reference, 0x6740, args, NELEM(args), &status))
        return 0;
    if (!(Byte)status) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }

    const uint32 feature[] = {handle, 2};
    if (operation == 2) {
        if (!cfp_private(&reference, 0xbba8, feature, NELEM(feature), &status))
            return 0;
        if (!(Byte)status) {
            call->words[0] = (uint32)-0x777e;
            return 1;
        }
    }
    uint32 node;
    if (!controls_companion_tree_lookup(&reference, handle, &record, &node))
        return 0;
    if (!node) {
        call->words[0] = (uint32)-0x7778;
        return 1;
    }

    call->words[0] = noErr;
    if (operation == 1) {
        uint32 count;
        if (!cfp_private(&reference, 0x67a0, &node, 1, &count) || !toolbox_utils_write_half(output, (uint16)count))
            return 0;
        if (!(uint16)count) {
            if (!cfp_private(&reference, 0xbba8, feature, NELEM(feature), &status))
                return 0;
            if (!(Byte)status)
                call->words[0] = (uint32)-0x777e;
        }
        return 1;
    }

    const uint32 query[] = {node, index};
    uint32 selected;
    if (!cfp_private(&reference, operation == 2 ? 0x67c8 : 0x6794, query, operation == 2 ? 2 : 1, &selected))
        return 0;
    if (!selected) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    return cfp_private(&reference, 0x6818, &selected, 1, &selected) && cfp_write(output, selected);
}

static int carbon_ctl___GetSuperControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_hierarchy_query("__GetSuperControl", 0x173c, 0, call);
}

static int carbon_ctl___CountSubControls(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_hierarchy_query("__CountSubControls", 0x1808, 1, call);
}

static int carbon_ctl___GetIndexedSubControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_hierarchy_query("__GetIndexedSubControl", 0x18e4, 2, call);
}

#endif
