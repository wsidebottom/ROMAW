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

#include "rsys/ctl.h"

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
    uint32 process, context = 0, table = 0;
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

enum controls_companion_focus_operation {
    controls_focus_set,
    controls_focus_clear,
    controls_focus_advance,
    controls_focus_reverse,
};

static int controls_companion_focus(const char* name, uint32 offset, enum controls_companion_focus_operation operation,
                                    ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], control = call->words[1], part = call->words[2];
    uint32 valid, auxiliary = 0;
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    if (operation == controls_focus_set) {
        if (!controls_companion_aux(&reference, control, &auxiliary))
            return 0;
        if (!auxiliary) {
            call->words[0] = (uint32)paramErr;
            return 1;
        }
    }

    _Alignas(16) uint32 node = 0, previous_port = 0;
    const uint32 node_address = US_TO_SYN68K(&node), port_address = US_TO_SYN68K(&previous_port);
    const uint32 root[] = {window, node_address};
    if (!cfp_private(&reference, 0x6740, root, NELEM(root), &valid))
        return 0;
    if (!(Byte)valid) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }
    if (operation == controls_focus_set) {
        const uint32 lookup[] = {window, control, node_address};
        if (!cfp_private(&reference, 0x6c40, lookup, NELEM(lookup), &valid))
            return 0;
        if (!(Byte)valid) {
            call->words[0] = (uint32)-0x7778;
            return 1;
        }
    }

    if (!cfp_private(&reference, 0xb7d0, &port_address, 1, NULL) || !cfp_private(&reference, 0xbbf0, &window, 1, NULL))
        return 0;
    uint32 status;
    int ok;
    if (operation == controls_focus_set) {
        const uint32 args[] = {window, CL(node), part};
        ok = cfp_private(&reference, 0x8e74, args, NELEM(args), &status);
    }
    else if (operation == controls_focus_clear)
        ok = cfp_private(&reference, 0x8f58, &window, 1, &status);
    else {
        const uint32 args[] = {window, operation == controls_focus_reverse};
        ok = cfp_private(&reference, 0x8fbc, args, NELEM(args), &status);
    }
    const uint32 restore = CL(previous_port);
    if (!cfp_private(&reference, 0xbbf0, &restore, 1, NULL) || !ok)
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_ctl___SetKeyboardFocus(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_focus("__SetKeyboardFocus", 0x116c, controls_focus_set, call);
}

static int carbon_ctl___ClearKeyboardFocus(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_focus("__ClearKeyboardFocus", 0x1254, controls_focus_clear, call);
}

static int carbon_ctl___AdvanceKeyboardFocus(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_focus("__AdvanceKeyboardFocus", 0x12ec, controls_focus_advance, call);
}

static int carbon_ctl___ReverseKeyboardFocus(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_focus("__ReverseKeyboardFocus", 0x1388, controls_focus_reverse, call);
}

static int carbon_ctl___SetControlSupervisor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__SetControlSupervisor", 0x19d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], supervisor = call->words[1];
    uint32 auxiliary, supervisor_auxiliary, record, window;
    if (!controls_companion_aux(&reference, control, &auxiliary) ||
        !controls_companion_aux(&reference, supervisor, &supervisor_auxiliary))
        return 0;
    call->words[0] = (uint32)paramErr;
    if (!auxiliary || (supervisor && !supervisor_auxiliary))
        return 1;
    if (!cfp_get(control, &record) || !cfp_get(record + 4, &window))
        return 0;
    if (supervisor) {
        uint32 supervisor_record, supervisor_window;
        if (!cfp_get(supervisor, &supervisor_record) || !cfp_get(supervisor_record + 4, &supervisor_window))
            return 0;
        if (supervisor_window != window)
            return 1;
    }
    _Alignas(16) uint32 root;
    const uint32 args[] = {window, US_TO_SYN68K(&root)};
    uint32 valid, node;
    if (!cfp_private(&reference, 0x6740, args, NELEM(args), &valid))
        return 0;
    if (!(Byte)valid) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;
    if (!node) {
        call->words[0] = (uint32)-0x7778;
        return 1;
    }
    uint32 storage;
    call->words[0] = noErr;
    return cfp_get(node, &storage) && cfp_write(storage + 0x10, supervisor);
}

static int carbon_ctl___GetBestControlRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetBestControlRect", 0x1ac8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], rectangle = call->words[1], baseline = call->words[2];
    uint32 auxiliary, record, supported;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary || !rectangle || !baseline) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    const uint32 query[] = {control, 0x200};
    if (!toolbox_utils_write_half(baseline, 0) || !cfp_get(control, &record) || !cfp_move(rectangle, record + 8, 8) ||
        !cfp_private(&reference, 0xbba8, query, NELEM(query), &supported))
        return 0;
    call->words[0] = noErr;
    if (!(Byte)supported)
        return 1;

    _Alignas(16) uint16 metrics[3] = {0};
    const uint32 message[] = {control, 0xe, US_TO_SYN68K(metrics)};
    uint16 top, left;
    return cfp_private(&reference, 0xbbc0, message, NELEM(message), NULL) &&
           toolbox_utils_write_half(baseline, CW(metrics[2])) && toolbox_utils_read_half(rectangle, &top) &&
           toolbox_utils_read_half(rectangle + 2, &left) &&
           toolbox_utils_write_half(rectangle + 4, top + CW(metrics[0])) &&
           toolbox_utils_write_half(rectangle + 6, left + CW(metrics[1]));
}

static int carbon_ctl___GetAuxiliaryControlRecord(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetAuxiliaryControlRecord", 0x60d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], output = call->words[1];
    call->words[0] = 0;
    if (!output)
        return 1;
    uint32 auxiliary, handle = 0;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (control && !auxiliary)
        return 1;

    if (auxiliary) {
        if (!cfp_get(auxiliary + 8, &handle))
            return 0;
    }
    else {
        uint32 cursor;
        if (!cfp_get(0x0cd4, &cursor))
            return 0;
        while (cursor) {
            handle = cursor;
            uint32 data;
            if (!cfp_get(handle, &data) || !cfp_get(data, &cursor))
                return 0;
        }
    }
    if (!cfp_write(output, handle))
        return 0;
    if (control || handle) {
        uint32 record, table, data;
        if (!cfp_get(handle, &record) || !cfp_get(record + 8, &table) || !cfp_get(table, &data))
            return 0;
        if (!data && !cfp_private(&reference, 0xbb18, &table, 1, NULL))
            return 0;
        call->words[0] = 1;
    }
    return 1;
}

static int carbon_ctl___TestControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__TestControl", 0x25dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], point = call->words[1];
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    call->words[0] = 0;
    if (!auxiliary)
        return 1;
    uint32 record;
    Byte visible, highlighted;
    if (!cfp_get(control, &record) || !toolbox_utils_read_byte(record + 0x10, &visible) ||
        !toolbox_utils_read_byte(record + 0x11, &highlighted))
        return 0;
    const uint32 args[] = {control, 1, point};
    return !visible || highlighted == 0xff || cfp_private(&reference, 0x304, args, NELEM(args), &call->words[0]);
}

static int carbon_ctl___SetControlFontStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__SetControlFontStyle", 0x1bd0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], style = call->words[1];
    uint32 auxiliary, feature;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary || !style) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    const uint32 query[] = {control, 0x40};
    if (!cfp_private(&reference, 0xbba8, query, NELEM(query), &feature))
        return 0;
    if (!(Byte)feature) {
        call->words[0] = (uint32)-0x7774;
        return 1;
    }
    _Alignas(32) Byte copy[24];
    const uint32 args[] = {control, 0, 0x666f6e74, sizeof copy, US_TO_SYN68K(copy)};
    return cfp_move(args[4], style, sizeof copy) && cfp_private(&reference, 0xb980, args, NELEM(args), &call->words[0]);
}

static int carbon_ctl___SetUpControlBackground(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__SetUpControlBackground", 0x1c90, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], depth = call->words[1], color_device = call->words[2];
    uint32 auxiliary, status;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    const uint32 color_proc[] = {control, 0x17, depth, color_device};
    if (!cfp_private(&reference, 0x1e6c, color_proc, NELEM(color_proc), &status))
        return 0;
    call->words[0] = noErr;
    if (!status)
        return 1;

    _Alignas(16) uint32 root;
    uint32 node, record, window;
    if (!cfp_get(control, &record) || !cfp_get(record + 4, &window))
        return 0;
    const uint32 tree[] = {window, US_TO_SYN68K(&root)};
    if (!cfp_private(&reference, 0x6740, tree, NELEM(tree), &status))
        return 0;
    if (!(Byte)status) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;
    if (!node) {
        call->words[0] = (uint32)-0x7778;
        return 1;
    }
    const uint32 setup[] = {node, depth, color_device};
    return cfp_private(&reference, 0x76a8, setup, NELEM(setup), &call->words[0]);
}

static int carbon_ctl_HandleControlContextualMenuClick(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("HandleControlContextualMenuClick", 0xc98, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], point = call->words[1], output = call->words[2];
    uint32 auxiliary, supports_menu;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary || !output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    Byte* handled = ROMlib_carbon_guest_memory(output, 1, 1);
    if (!handled)
        return 0;
    *handled = 0;
    call->words[0] = noErr;
    const uint32 query[] = {control, 0x00200000};
    if (!cfp_private(&reference, 0xbba8, query, NELEM(query), &supports_menu))
        return 0;
    if (!(Byte)supports_menu)
        return 1;

    _Alignas(16) struct {
        uint32 point;
        Byte handled;
    } menu = {CL(point), 0};

    const uint32 message[] = {control, 0x2f, US_TO_SYN68K(&menu)};
    if (!cfp_private(&reference, 0xbbc0, message, NELEM(message), &call->words[0]))
        return 0;
    if (!call->words[0]) {
        handled = ROMlib_carbon_guest_memory(output, 1, 1);
        if (!handled)
            return 0;
        *handled = menu.handled;
    }
    return 1;
}

static int carbon_ctl___HandleControlKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__HandleControlKey", 0xeec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0];
    uint32 auxiliary;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    call->words[0] = 0;
    if (!auxiliary)
        return 1;

    _Alignas(16) uint32 previous_port;
    const uint32 saved_port = US_TO_SYN68K(&previous_port);
    uint32 record, window;
    if (!cfp_private(&reference, 0xb7d0, &saved_port, 1, NULL) || !cfp_get(control, &record) ||
        !cfp_get(record + 4, &window) || !cfp_private(&reference, 0xbbf0, &window, 1, NULL))
        return 0;

    const uint32 query[] = {control, 4};
    uint32 supports_keys;
    int ok = cfp_private(&reference, 0xbba8, query, NELEM(query), &supports_keys);
    if (ok && (Byte)supports_keys) {
        _Alignas(16)
            uint16 event[] = {CW((uint16)call->words[3]), CW((uint16)call->words[1]), CW((uint16)call->words[2])};
        const uint32 message[] = {control, 0x11, US_TO_SYN68K(event)};
        ok = cfp_private(&reference, 0xbbc0, message, NELEM(message), &call->words[0]);
    }
    const uint32 restore = CL(previous_port);
    return cfp_private(&reference, 0xbbf0, &restore, 1, NULL) && ok;
}

static int carbon_ctl___FindControlUnderMouse(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__FindControlUnderMouse", 0xab4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 point = call->words[0], window = call->words[1], output = call->words[2];
    uint32 status;
    if (!cfp_private(&reference, 0xba88, &window, 1, &status))
        return 0;
    call->words[0] = 0;
    if (!(Byte)status || !output)
        return 1;

    _Alignas(16) uint32 tree, match = 0;
    const uint32 query[] = {window, US_TO_SYN68K(&tree)};
    if (!toolbox_utils_write_half(output, 0) || !cfp_private(&reference, 0x6740, query, NELEM(query), &status))
        return 0;
    if ((Byte)status) {
        const uint32 find[] = {CL(tree), point, US_TO_SYN68K(&match)};
        if (!cfp_private(&reference, 0x68b0, find, NELEM(find), &status))
            return 0;
        call->words[0] = CL(match);
        return toolbox_utils_write_half(output, (uint16)status);
    }

    uint32 control;
    if (!cfp_get(window + 0x8c, &control))
        return 0;
    while (control) {
        uint32 record;
        Byte visible;
        if (!cfp_get(control, &record) || !toolbox_utils_read_byte(record + 0x10, &visible))
            return 0;
        if (visible) {
            const uint32 hit[] = {point, record + 8};
            if (!cfp_private(&reference, 0xc0b8, hit, NELEM(hit), &status))
                return 0;
            if ((Byte)status) {
                const uint32 test[] = {control, point};
                if (!cfp_private(&reference, 0xc028, test, NELEM(test), &status))
                    return 0;
                call->words[0] = control;
                return toolbox_utils_write_half(output, (uint16)status);
            }
        }
        if (!cfp_get(control, &record) || !cfp_get(record, &control))
            return 0;
    }
    return 1;
}

static int controls_companion_classic_draw(const ROMlib_carbon_reference* reference, uint32 control)
{
    _Alignas(16) Byte glyph_state[8];
    const uint32 state = US_TO_SYN68K(glyph_state);
    if (!cfp_private(reference, 0xbe78, &state, 1, NULL))
        return 0;
    uint32 record;
    Byte visible;
    const uint32 draw[] = {control, 0, 0};
    const int drawn = cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x10, &visible) &&
                      (!visible || cfp_private(reference, 0x304, draw, NELEM(draw), NULL));
    return cfp_private(reference, 0xbe90, &state, 1, NULL) && drawn;
}

static int carbon_ctl___DrawControlInCurrentPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__DrawControlInCurrentPort", 0x26c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0];
    uint32 auxiliary, record, node;
    Byte visible;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    if (!cfp_get(control, &record) || !toolbox_utils_read_byte(record + 0x10, &visible))
        return 0;
    if (!visible)
        return 1;
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;
    if (node)
        return cfp_private(&reference, 0x6ea0, &node, 1, NULL);
    const uint32 draw[] = {control, 0x7f, 0};
    return cfp_private(&reference, 0xbbc0, draw, NELEM(draw), NULL);
}

static int carbon_ctl___Draw1Control(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__Draw1Control", 0x2654, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0];
    uint32 auxiliary, status, window;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;

    _Alignas(16) uint32 root;
    if (!cfp_get(auxiliary + 0xc, &window))
        return 0;
    const uint32 get_root[] = {window, US_TO_SYN68K(&root)};
    if (!cfp_private(&reference, 0xbb90, get_root, NELEM(get_root), &status))
        return 0;
    if ((int16)status)
        return controls_companion_classic_draw(&reference, control);
    if (!cfp_private(&reference, 0xbf68, &control, 1, &status))
        return 0;
    if (!(Byte)status)
        return 1;

    uint32 record, node;
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;
    return node ? cfp_private(&reference, 0x6e64, &node, 1, NULL)
                : controls_companion_classic_draw(&reference, control);
}

static int controls_companion_update_hit(const ROMlib_carbon_reference* reference, uint32 control, uint32 bounds,
                                         uint32 region, uint32 scratch, uint32* hit)
{
    if (!scratch) {
        const uint32 arguments[] = {bounds, region};
        return cfp_private(reference, 0xbc80, arguments, NELEM(arguments), hit);
    }

    const uint32 region_message[] = {control, 0xa, scratch};
    uint32 empty;
    if (!cfp_private(reference, 0x304, region_message, NELEM(region_message), NULL) ||
        !cfp_private(reference, 0xbbd8, &scratch, 1, &empty))
        return 0;
    if ((Byte)empty) {
        uint32 record;
        if (!cfp_get(control, &record))
            return 0;
        const uint32 rectangle[] = {scratch, record + 8};
        if (!cfp_private(reference, 0xbce0, &rectangle[1], 1, &empty) ||
            (!(Byte)empty && !cfp_private(reference, 0xb8f0, rectangle, NELEM(rectangle), NULL)))
            return 0;
    }

    const uint32 intersection[] = {scratch, region, scratch};
    if (!cfp_private(reference, 0xbc68, intersection, NELEM(intersection), NULL) ||
        !cfp_private(reference, 0xbbd8, &scratch, 1, &empty))
        return 0;
    *hit = !(Byte)empty;
    return 1;
}

static int controls_companion_classic_draw_list(const ROMlib_carbon_reference* reference, uint32 window, uint32 region,
                                                bool update)
{
    uint32 control, scratch = 0;
    if (!cfp_get(window + 0x8c, &control) || (update && !cfp_private(reference, 0xbc50, NULL, 0, &scratch)))
        return 0;

    int ok = 1;
    while (ok && control) {
        uint32 auxiliary, record, hit = 1;
        ok = controls_companion_aux(reference, control, &auxiliary);
        if (!ok || !auxiliary)
            break;
        if (update) {
            Byte visible;
            ok = cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x10, &visible);
            if (!ok)
                break;
            if (!visible)
                hit = 0;
            else
                ok = controls_companion_update_hit(reference, control, record + 8, region, scratch, &hit);
        }
        if (ok && (Byte)hit)
            ok = controls_companion_classic_draw(reference, control);
        if (ok)
            ok = cfp_get(control, &record) && cfp_get(record, &control);
    }
    return (!scratch || cfp_private(reference, 0xb920, &scratch, 1, NULL)) && ok;
}

static int controls_companion_draw_window(const char* name, uint32 offset, bool update, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], region = call->words[1];
    uint32 valid;
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid)
        return 1;

    _Alignas(32) PenState pen;
    _Alignas(16) uint32 port, root;
    const uint32 pen_address = US_TO_SYN68K(&pen), port_address = US_TO_SYN68K(&port);
    const uint32 tree[] = {window, US_TO_SYN68K(&root)};
    uint32 has_root = 0;
    if (!update && !cfp_private(&reference, 0x6740, tree, NELEM(tree), &has_root))
        return 0;
    if (!cfp_private(&reference, 0xb7d0, &port_address, 1, NULL) || !cfp_private(&reference, 0xbbf0, &window, 1, NULL))
        return 0;

    const int have_pen = cfp_private(&reference, 0xb860, &pen_address, 1, NULL);
    int ok = have_pen && cfp_private(&reference, 0xb968, NULL, 0, NULL);
    if (ok && update)
        ok = cfp_private(&reference, 0x6740, tree, NELEM(tree), &has_root);
    if (ok && (Byte)has_root) {
        const uint32 arguments[] = {window, region};
        ok = cfp_private(&reference, update ? 0x6da4 : 0x6d2c, arguments, update ? 2 : 1, NULL);
    }
    else if (ok)
        ok = controls_companion_classic_draw_list(&reference, window, region, update);
    const int restored_pen = !have_pen || cfp_private(&reference, 0xba10, &pen_address, 1, NULL);
    const uint32 restore = CL(port);
    return cfp_private(&reference, 0xbbf0, &restore, 1, NULL) && restored_pen && ok;
}

static int carbon_ctl___DrawControls(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_draw_window("__DrawControls", 0x277c, false, call);
}

static int carbon_ctl___UpdateControls(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_draw_window("__UpdateControls", 0x28cc, true, call);
}

static int carbon_ctl___FindControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__FindControl", 0x2ab0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 point = call->words[0], window = call->words[1], output = call->words[2];
    call->words[0] = 0;
    if (!output)
        return 1;
    uint32 hit;
    if (!cfp_write(output, 0) || !cfp_private(&reference, 0xba88, &window, 1, &hit))
        return 0;
    if (!(Byte)hit)
        return 1;
    Byte visible;
    const uint32 bounds[] = {point, window + 0x10};
    if (!toolbox_utils_read_byte(window + 0x6e, &visible))
        return 0;
    if (!visible)
        return 1;
    if (!cfp_private(&reference, 0xc0b8, bounds, NELEM(bounds), &hit))
        return 0;
    if (!(Byte)hit)
        return 1;

    _Alignas(16) uint32 previous_port, root;
    const uint32 saved_port = US_TO_SYN68K(&previous_port), tree[] = {window, US_TO_SYN68K(&root)};
    if (!cfp_private(&reference, 0xb7d0, &saved_port, 1, NULL) || !cfp_private(&reference, 0xbbf0, &window, 1, NULL))
        return 0;
    int ok = cfp_private(&reference, 0x6740, tree, NELEM(tree), &hit);
    if (ok && (Byte)hit) {
        const uint32 search[] = {CL(root), point, output};
        ok = cfp_private(&reference, 0x68b0, search, NELEM(search), &call->words[0]);
    }
    if (ok && !(int16)call->words[0]) {
        uint32 control;
        ok = cfp_get(window + 0x8c, &control);
        while (ok && control) {
            uint32 auxiliary, record, part;
            ok = controls_companion_aux(&reference, control, &auxiliary);
            if (!ok || !auxiliary)
                break;
            Byte highlighted;
            ok = cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x11, &highlighted);
            if (ok && highlighted != 0xff) {
                const uint32 arguments[] = {control, point};
                ok = cfp_private(&reference, 0xc028, arguments, NELEM(arguments), &part);
                if (ok && (int16)part) {
                    call->words[0] = part;
                    ok = cfp_write(output, control);
                }
            }
            if (ok)
                ok = cfp_get(control, &record) && cfp_get(record, &control);
        }
    }

    const uint32 restore = CL(previous_port);
    return cfp_private(&reference, 0xbbf0, &restore, 1, NULL) && ok;
}

static int carbon_ctl___KillControls(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__KillControls", 0x2bec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0];
    uint32 status;
    if (!cfp_private(&reference, 0xba88, &window, 1, &status))
        return 0;
    if (!(Byte)status)
        return 1;

    _Alignas(16) uint32 root;
    const uint32 find[] = {window, US_TO_SYN68K(&root)};
    if (!cfp_private(&reference, 0xb3e4, &window, 1, NULL) ||
        !cfp_private(&reference, 0xbb90, find, NELEM(find), &status))
        return 0;
    if (!(int16)status) {
        const uint32 control = CL(root);
        if (!cfp_private(&reference, 0xbf38, &control, 1, NULL))
            return 0;
    }
    uint32 control;
    if (!cfp_get(window + 0x8c, &control))
        return 0;
    while (control) {
        uint32 auxiliary, head;
        if (!controls_companion_aux(&reference, control, &auxiliary))
            return 0;
        if (!auxiliary)
            break;
        if (!cfp_private(&reference, 0xbf38, &control, 1, NULL) || !cfp_get(window + 0x8c, &head))
            return 0;
        if (head == control)
            return cfp_failure("Control disposal did not unlink the window's first control");
        control = head;
    }
    return 1;
}

static int controls_companion_idle_control(const ROMlib_carbon_reference* reference, uint32 control, uint32 node)
{
    _Alignas(64) Byte pen[0x40];
    const uint32 state[] = {US_TO_SYN68K(pen), 1};
    bool saved = false;
    if (node) {
        if (!cfp_private(reference, 0xbc08, state, NELEM(state), NULL))
            return 0;
        saved = true;
    }

    const uint32 query[] = {control, 8}, message[] = {control, 0x12, 0};
    uint32 supports_idle;
    const int ok = (!node || cfp_private(reference, 0x762c, &node, 1, NULL)) &&
                   cfp_private(reference, 0xbba8, query, NELEM(query), &supports_idle) &&
                   (!(Byte)supports_idle || cfp_private(reference, 0xbbc0, message, NELEM(message), NULL));
    return (!saved || cfp_private(reference, 0xbcb0, state, NELEM(state), NULL)) && ok;
}

static int carbon_ctl___IdleControls(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__IdleControls", 0xfa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0];
    uint32 status, control;
    if (!cfp_private(&reference, 0xba88, &window, 1, &status))
        return 0;
    if (!(Byte)status)
        return 1;

    _Alignas(16) uint32 previous_port, node;
    const uint32 saved_port = US_TO_SYN68K(&previous_port);
    if (!cfp_get(window + 0x8c, &control) || !cfp_private(&reference, 0xb7d0, &saved_port, 1, NULL))
        return 0;
    int ok = 1;
    while (ok && control) {
        uint32 auxiliary, record, owner;
        ok = controls_companion_aux(&reference, control, &auxiliary);
        if (!ok || !auxiliary)
            break;
        const uint32 tree[] = {window, control, US_TO_SYN68K(&node)};
        ok = cfp_get(control, &record) && cfp_get(record + 4, &owner) &&
             cfp_private(&reference, 0xbbf0, &owner, 1, NULL) &&
             cfp_private(&reference, 0x6c40, tree, NELEM(tree), &status) &&
             controls_companion_idle_control(&reference, control, (Byte)status ? CL(node) : 0) &&
             cfp_get(control, &record) && cfp_get(record, &control);
    }
    const uint32 restore = CL(previous_port);
    return cfp_private(&reference, 0xbbf0, &restore, 1, NULL) && ok;
}

static int controls_companion_erase_control(const ROMlib_carbon_reference* reference, uint32 control, uint32 record)
{
    _Alignas(16) uint32 old_port;
    const uint32 saved_port = US_TO_SYN68K(&old_port);
    uint32 window;
    if (!cfp_get(record + 4, &window) || !cfp_private(reference, 0xb7d0, &saved_port, 1, NULL) ||
        !cfp_private(reference, 0xbbf0, &window, 1, NULL))
        return 0;

    uint32 region;
    int ok = cfp_private(reference, 0xbc50, NULL, 0, &region);
    if (ok && region) {
        const uint32 shape[] = {control, 0xa, region};
        ok = cfp_private(reference, 0x304, shape, NELEM(shape), NULL) &&
             cfp_private(reference, 0xbd88, &region, 1, NULL) && cfp_private(reference, 0xbdb8, &region, 1, NULL);
        ok = cfp_private(reference, 0xb920, &region, 1, NULL) && ok;
    }
    else if (ok) {
        _Alignas(16) Rect rectangle;
        const uint32 bounds = US_TO_SYN68K(&rectangle);
        ok = cfp_get(control, &record) && cfp_move(bounds, record + 8, sizeof rectangle) &&
             cfp_private(reference, 0xb998, &bounds, 1, NULL) && cfp_private(reference, 0xb9c8, &bounds, 1, NULL);
    }
    const uint32 restore = CL(old_port);
    return cfp_private(reference, 0xbbf0, &restore, 1, NULL) && ok;
}

static int controls_companion_visibility(const char* name, uint32 offset, bool show, bool set,
                                         ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0];
    const uint32 update = set ? call->words[2] : 1u;
    if (set)
        show = (Byte)call->words[1] != 0;
    uint32 auxiliary, record, node;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (set)
        call->words[0] = auxiliary ? noErr : (uint32)paramErr;
    if (!auxiliary)
        return 1;
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;
    if (node) {
        const uint32 arguments[] = {node, update};
        return cfp_private(&reference, show ? 0x7d00 : 0x7b2c, arguments, NELEM(arguments), NULL);
    }

    Byte* visible = ROMlib_carbon_guest_memory(record + 0x10, 1, 1);
    if (!visible)
        return 0;
    if (set) {
        *visible = show ? 0xff : 0;
        if (!(Byte)update)
            return 1;
        const uint32 draw[] = {control, 0, 0};
        return show ? cfp_private(&reference, 0xbbc0, draw, NELEM(draw), NULL)
                    : controls_companion_erase_control(&reference, control, record);
    }
    if ((*visible != 0) == show)
        return 1;
    if (show) {
        *visible = 0xff;
        return controls_companion_classic_draw(&reference, control);
    }
    if (!controls_companion_erase_control(&reference, control, record) || !cfp_get(control, &record))
        return 0;
    visible = ROMlib_carbon_guest_memory(record + 0x10, 1, 1);
    if (!visible)
        return 0;
    *visible = 0;
    return 1;
}

static int carbon_ctl___SetControlVisibility(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_visibility("__SetControlVisibility", 0x1f0c, false, true, call);
}

static int carbon_ctl___ShowControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_visibility("__ShowControl", 0x211c, true, false, call);
}

static int carbon_ctl___HideControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_visibility("__HideControl", 0x21e8, false, false, call);
}

static int controls_companion_origins(uint32 control, uint32* record, uint16* top, uint16* left)
{
    return cfp_get(control, record) && toolbox_utils_read_half(*record + 8, top) &&
           toolbox_utils_read_half(*record + 0xa, left);
}

static int controls_companion_geometry(const char* name, uint32 offset, bool resize, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0];
    const int32 horizontal = (int16)call->words[1], vertical = (int16)call->words[2];
    uint32 auxiliary, record, node = 0;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    if (!resize && !controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;

    uint32 redraw;
    if (node) {
        if (!cfp_private(&reference, 0x7b14, &node, 1, &redraw))
            return 0;
    }
    else {
        Byte visible;
        if (!cfp_get(control, &record) || !toolbox_utils_read_byte(record + 0x10, &visible))
            return 0;
        redraw = visible;
    }

    const uint32 visibility[] = {node, 1};
    if ((Byte)redraw && !(node ? cfp_private(&reference, 0x7b2c, visibility, NELEM(visibility), NULL)
                               : cfp_private(&reference, 0xc2c8, &control, 1, NULL)))
        return 0;

    uint16 top, left;
    int ok = controls_companion_origins(control, &record, &top, &left);
    if (ok && resize) {
        ok = toolbox_utils_write_half(record + 0xe, (uint16)(left + horizontal)) &&
             toolbox_utils_write_half(record + 0xc, (uint16)(top + vertical));
    }
    else if (ok) {
        const uint32 dx = (uint32)(horizontal - (int16)left), dy = (uint32)(vertical - (int16)top);
        const uint32 move[] = {node, dx, dy, 0}, offset_rect[] = {record + 8, dx, dy};
        ok = node ? cfp_private(&reference, 0x7fa4, move, NELEM(move), NULL)
                  : cfp_private(&reference, 0xc2b0, offset_rect, NELEM(offset_rect), NULL);
    }
    const int restored = !(Byte)redraw || (node ? cfp_private(&reference, 0x7d00, visibility, NELEM(visibility), NULL)
                                                : cfp_private(&reference, 0xbf08, &control, 1, NULL));
    return restored && ok;
}

static int carbon_ctl___MoveControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_geometry("__MoveControl", 0x2320, false, call);
}

static int carbon_ctl___SizeControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_geometry("__SizeControl", 0x242c, true, call);
}

static int carbon_ctl___HiliteControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__HiliteControl", 0x24bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0];
    const int16 part = (int16)call->words[1];
    uint32 auxiliary, record, node;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    if (!controls_companion_tree_lookup(&reference, control, &record, &node))
        return 0;

    Byte previous;
    if (!toolbox_utils_read_byte(record + 0x11, &previous))
        return 0;
    if (node) {
        const uint32 hilite_part[] = {node, (uint32)(int32)part, 1}, activate[] = {node, 1};
        if (part == 0xfe || part == 0xff)
            return cfp_private(&reference, 0x8220, hilite_part, NELEM(hilite_part), NULL);
        if (!part && previous >= 0xfe)
            return cfp_private(&reference, 0x8404, activate, NELEM(activate), NULL);
        return cfp_private(&reference, 0x74a4, hilite_part, 2, NULL);
    }

    if (previous == (Byte)part)
        return 1;
    Byte* highlight = ROMlib_carbon_guest_memory(record + 0x11, 1, 1);
    if (!highlight)
        return 0;
    *highlight = (Byte)part;
    _Alignas(16) Byte glyph_state[2];
    const uint32 state = US_TO_SYN68K(glyph_state);
    if (!cfp_private(&reference, 0xbe78, &state, 1, NULL))
        return 0;
    Byte visible;
    const uint32 draw[] = {control, 0, part ? (uint32)(int32)part : previous};
    const int drawn = cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x10, &visible) &&
                      (!visible || cfp_private(&reference, 0x304, draw, NELEM(draw), NULL));
    return cfp_private(&reference, 0xbe90, &state, 1, NULL) && drawn;
}

static int controls_companion_embed(const char* name, uint32 offset, bool automatic, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], parent = call->words[1];
    uint32 child_auxiliary, parent_auxiliary = 0, window, record;
    call->words[0] = (uint32)paramErr;
    if (!controls_companion_aux(&reference, control, &child_auxiliary))
        return 0;
    if (!child_auxiliary)
        return 1;
    if (automatic) {
        if (!cfp_private(&reference, 0xba88, &parent, 1, &parent_auxiliary))
            return 0;
        if (!(Byte)parent_auxiliary)
            return 1;
        window = parent;
    }
    else {
        uint32 parent_record, parent_window;
        if (!controls_companion_aux(&reference, parent, &parent_auxiliary))
            return 0;
        if (!parent_auxiliary)
            return 1;
        if (!cfp_get(control, &record) || !cfp_get(record + 4, &window) || !cfp_get(parent, &parent_record) ||
            !cfp_get(parent_record + 4, &parent_window))
            return 0;
        if (parent_window != window)
            return 1;
    }

    _Alignas(16) uint32 root;
    const uint32 tree[] = {window, US_TO_SYN68K(&root)};
    uint32 found;
    if (!cfp_private(&reference, 0x6740, tree, NELEM(tree), &found))
        return 0;
    if (!(Byte)found) {
        call->words[0] = (uint32)-0x777a;
        return 1;
    }

    uint32 child_node;
    if (!controls_companion_tree_lookup(&reference, control, &record, &child_node))
        return 0;
    call->words[0] = noErr;
    if (automatic) {
        if (!child_node)
            return 1;
        uint32 owner;
        if (!cfp_get(record + 4, &owner))
            return 0;
        const uint32 embed[] = {child_node, owner};
        return cfp_private(&reference, 0x872c, embed, NELEM(embed), NULL);
    }
    uint32 parent_node = 0;
    if (child_node && !controls_companion_tree_lookup(&reference, parent, &record, &parent_node))
        return 0;
    if (!child_node || !parent_node) {
        call->words[0] = (uint32)-0x7778;
        return 1;
    }
    const uint32 embed[] = {child_node, parent_node};
    return cfp_private(&reference, 0x87c8, embed, NELEM(embed), &call->words[0]);
}

static int carbon_ctl___EmbedControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_embed("__EmbedControl", 0x668, false, call);
}

static int carbon_ctl___AutoEmbedControl(ROMlib_carbon_ppc_frame* call)
{
    return controls_companion_embed("__AutoEmbedControl", 0x744, true, call);
}

static int carbon_ctl___HandleControlClick(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__HandleControlClick", 0xbac, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], point = call->words[1], modifiers = call->words[2], action = call->words[3];
    uint32 auxiliary, record, window;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    call->words[0] = 0;
    if (!auxiliary)
        return 1;

    _Alignas(16) uint32 previous_port;
    const uint32 saved_port = US_TO_SYN68K(&previous_port);
    if (!cfp_get(control, &record) || !cfp_get(record + 4, &window) ||
        !cfp_private(&reference, 0xb7d0, &saved_port, 1, NULL) || !cfp_private(&reference, 0xbbf0, &window, 1, NULL))
        return 0;

    uint32 custom_action = action, uses_click;
    const uint32 query[] = {control, 0x20};
    int ok = (action != UINT32_MAX || (cfp_get(control, &record) && cfp_get(record + 0x20, &custom_action))) &&
             cfp_private(&reference, 0xbba8, query, NELEM(query), &uses_click);
    if (ok && (Byte)uses_click) {
        _Alignas(16)
            uint16 click[] = {CW(point >> 16), CW(point), CW(modifiers), CW(custom_action >> 16), CW(custom_action)};
        const uint32 message[] = {control, 0xf, US_TO_SYN68K(click)};
        ok = cfp_private(&reference, 0xbbc0, message, NELEM(message), &call->words[0]);
    }
    else if (ok) {
        const uint32 track[] = {control, point, action};
        ok = cfp_private(&reference, 0xc448, track, NELEM(track), &call->words[0]);
    }
    const uint32 restore = CL(previous_port);
    return cfp_private(&reference, 0xbbf0, &restore, 1, NULL) && ok;
}

static int carbon_ctl_GetControlByID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("GetControlByID", 0x2de4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 window = call->words[0], identifier = call->words[1], output = call->words[2];
    uint32 valid;
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid || !identifier || !output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }

    uint32 signature, id, control;
    if (!cfp_write(output, 0) || !cfp_get(identifier, &signature) || !cfp_get(identifier + 4, &id) ||
        !cfp_get(window + 0x8c, &control))
        return 0;
    while (control) {
        uint32 auxiliary, record;
        if (!controls_companion_aux(&reference, control, &auxiliary))
            return 0;
        if (auxiliary) {
            uint32 stored_signature, stored_id;
            if (!cfp_get(auxiliary + 0x38, &stored_signature) || !cfp_get(auxiliary + 0x3c, &stored_id))
                return 0;
            if (stored_signature == signature && stored_id == id) {
                call->words[0] = noErr;
                return cfp_write(output, control);
            }
        }
        if (!cfp_get(control, &record) || !cfp_get(record, &control))
            return 0;
    }
    call->words[0] = (uint32)-0x7778;
    return 1;
}

static int carbon_ctl___SetControlTitle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__SetControlTitle", 0x3fac, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 control = call->words[0], title = call->words[1];
    uint32 auxiliary, record;
    if (!controls_companion_aux(&reference, control, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;

    Byte visible, length = 0;
    _Alignas(256) Byte copy[256] = {0};
    const uint32 copy_address = US_TO_SYN68K(copy);
    if (!cfp_get(control, &record) || !toolbox_utils_read_byte(record + 0x10, &visible) ||
        (title && (!toolbox_utils_read_byte(title, &length) || !cfp_move(copy_address, title, length + 1u))))
        return 0;
    if (visible && !cfp_private(&reference, 0xc2c8, &control, 1, NULL))
        return 0;

    Byte previous;
    int ok = cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x28, &previous);
    if (ok && title && length != previous) {
        const uint32 size[] = {control, 0x29 + length};
        uint32 error;
        ok = cfp_private(&reference, 0xbad0, size, NELEM(size), NULL) &&
             cfp_private(&reference, 0xbab8, NULL, 0, &error) && cfp_get(control, &record);
        if (ok && (int16)error) {
            length = MIN(previous, length);
            copy[0] = length;
        }
    }
    if (ok)
        ok = cfp_move(record + 0x28, copy_address, length + 1u);
    const int restored = !visible || cfp_private(&reference, 0xbf08, &control, 1, NULL);
    return restored && ok;
}

static int carbon_ctl___GetNewControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__GetNewControl", 0x570c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 id = call->words[0], window = call->words[1];
    const uint32 resource[] = {0x434e544c, id};
    uint32 handle;
    if (!cfp_private(&reference, 0xbb00, resource, NELEM(resource), &handle))
        return 0;
    call->words[0] = 0;
    if (!handle)
        return 1;
    if (!cfp_private(&reference, 0xbd58, &handle, 1, NULL))
        return 0;

    uint32 data, refcon;
    uint16 value, maximum, minimum, proc;
    Byte visible;
    int ok = cfp_get(handle, &data) && toolbox_utils_read_half(data + 8, &value) &&
             toolbox_utils_read_byte(data + 0xa, &visible) && toolbox_utils_read_half(data + 0xc, &maximum) &&
             toolbox_utils_read_half(data + 0xe, &minimum) && toolbox_utils_read_half(data + 0x10, &proc) &&
             cfp_get(data + 0x12, &refcon);
    uint32 control = 0;
    if (ok) {
        const uint32 create[] = {window,
                                 data,
                                 data + 0x16,
                                 0,
                                 (uint32)(int32)(int16)value,
                                 (uint32)(int32)(int16)minimum,
                                 (uint32)(int32)(int16)maximum,
                                 (uint32)(int32)(int16)proc,
                                 refcon};
        ok = cfp_private(&reference, 0xbea8, create, NELEM(create), &control);
    }
    const int unlocked = cfp_private(&reference, 0xbec0, &handle, 1, NULL);
    if (!cfp_private(&reference, 0xbed8, &handle, 1, NULL) || !unlocked || !ok)
        return 0;

    const uint32 color_resource[] = {0x63637462, id};
    uint32 color_table;
    if (!cfp_private(&reference, 0xbb00, color_resource, NELEM(color_resource), &color_table))
        return 0;
    call->words[0] = control;
    if (!control)
        return 1;
    const uint32 color_args[] = {control, color_table};
    return (!color_table || cfp_private(&reference, 0xbef0, color_args, NELEM(color_args), NULL)) &&
           (!visible || cfp_private(&reference, 0xbf08, &control, 1, NULL));
}

static int controls_companion_call_definition(const ROMlib_carbon_reference* reference, uint32 control,
                                              uint32 definition, uint32 message, uint32 parameter, uint32* response)
{
    uint32 variant, entry;
    if (!cfp_private(reference, 0xbd28, &control, 1, &variant) || !cfp_get(definition, &entry))
        return 0;
    if (!entry) {
        if (!cfp_private(reference, 0xbb18, &definition, 1, NULL) || !cfp_get(definition, &entry))
            return 0;
        if (!entry)
            return 1;
        if (!cfp_private(reference, 0xbb30, &definition, 1, NULL))
            return 0;
    }

    uint32 state;
    if (!cfp_private(reference, 0xbd40, &definition, 1, &state) ||
        !cfp_private(reference, 0xbd58, &definition, 1, NULL))
        return 0;
    uint16 marker;
    bool called = cfp_get(definition, &entry) && toolbox_utils_read_half(entry, &marker);
    if (called) {
        const uint32 procedure_args[] = {(uint32)(int32)(int16)variant, control, message, parameter};
        const uint32 mixed_mode[] = {entry, 0x3bb0, procedure_args[0], control, message, parameter};
        const uint32 legacy[] = {
            US_TO_SYN68K(reference->toc) + 0x694, 0xeef0, procedure_args[0], control, message, parameter};
        called = marker == 0xaafe ? cfp_private(reference, 0xb728, mixed_mode, NELEM(mixed_mode), response)
                                  : cfp_private(reference, 0xb728, legacy, NELEM(legacy), response);
    }
    const uint32 restore[] = {definition, state};
    return cfp_private(reference, 0xbd70, restore, NELEM(restore), NULL) && called;
}

static int carbon_controls___SendControlMessage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__SendControlMessage", 0x304, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], parameter = call->words[2];
    int16 message = (int16)call->words[1];
    call->words[0] = 0;

    uint32 valid, record, definition;
    if (!cfp_private(&reference, 0x2c84, &control, 1, &valid))
        return 0;
    if (!(Byte)valid)
        return 1;
    if (!cfp_get(control, &record) || !cfp_get(record + 0x18, &definition))
        return 0;
    if (!definition)
        return 1;

    _Alignas(4) uint32 port = 0;
    const uint32 save = US_TO_SYN68K(&port);
    if (!cfp_private(&reference, 0xb7d0, &save, 1, NULL))
        return 0;

    bool called = true;
    if (message == 0x7f)
        message = 0;
    else if (message != 0x17 && message != 0x1e) {
        uint32 owner;
        called = cfp_get(control, &record) && cfp_get(record + 4, &owner) &&
                 cfp_private(&reference, 0xbbf0, &owner, 1, NULL);
    }
    if (called)
        called = controls_companion_call_definition(&reference, control, definition, (uint32)(int32)message, parameter,
                                                    &call->words[0]);
    const uint32 saved = CL(port);
    return cfp_private(&reference, 0xbbf0, &saved, 1, NULL) && called;
}

static int carbon_controls___CreateRootControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__CreateRootControl", 0x4ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], output = call->words[1];
    uint32 valid;
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid || !output) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }

    _Alignas(4) uint32 root = 0;
    const uint32 lookup[] = {window, US_TO_SYN68K(&root)};
    uint32 found, children;
    if (!cfp_private(&reference, 0x6740, lookup, NELEM(lookup), &found))
        return 0;
    if ((Byte)found) {
        call->words[0] = (uint32)-0x777b;
        return 1;
    }
    if (!cfp_get(window + 0x8c, &children))
        return 0;
    if (children) {
        call->words[0] = (uint32)-0x777d;
        return 1;
    }

    const uint32 toc = US_TO_SYN68K(reference.toc);
    _Alignas(4) Rect bounds;
    if (!cfp_move(US_TO_SYN68K(&bounds), toc + 0x6b4, sizeof bounds))
        return 0;
    const uint32 create[] = {window, US_TO_SYN68K(&bounds), toc + 0x2e8, 1, 0x82, 0, 0, 0x100, 0};
    uint32 control;
    if (!cfp_private(&reference, 0xbea8, create, NELEM(create), &control))
        return 0;
    if (!control)
        return cfp_private(&reference, 0xbab8, NULL, 0, &call->words[0]);

    const uint32 attach[] = {window, control};
    uint32 status;
    const bool attached = cfp_private(&reference, 0x649c, attach, NELEM(attach), &status);
    if ((!attached || (int16)status) && !cfp_private(&reference, 0xbf38, &control, 1, NULL))
        return 0;
    if (!attached)
        return 0;
    call->words[0] = (int16)status ? status : 0;
    return (int16)status || cfp_write(output, control);
}

static int carbon_controls___DragControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__DragControl", 0x4240, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0];
    if (!control)
        return 1;
    const uint32 lookup[] = {control, 0};
    uint32 auxiliary;
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    return toolbox_utils_write_half(0xa44, 0) && cfp_private(&reference, 0x40b0, call->words, 5, NULL);
}

static int controls_companion_drag_features(const ROMlib_carbon_reference* reference, uint32 control, uint32 auxiliary,
                                            bool* supported, uint32* status)
{
    Byte enable;
    if (!toolbox_utils_read_byte(auxiliary + 0x36, &enable))
        return 0;
    *supported = false;
    *status = noErr;
    if (!enable)
        return 1;

    _Alignas(4) uint32 features = 0;
    const uint32 query[] = {control, US_TO_SYN68K(&features)};
    if (!cfp_private(reference, 0xbd10, query, NELEM(query), status))
        return 0;
    *status = (uint32)(int32)(int16)*status;
    *supported = !*status && (CL(features) & 0x1000);
    return 1;
}

static int carbon_controls_HandleControlDragTracking(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("HandleControlDragTracking", 0xaf20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], drag = call->words[2], accepted = call->words[3];
    const int16 tracking = (int16)call->words[1];
    const uint32 lookup[] = {control, 0};
    uint32 auxiliary;
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (!auxiliary || tracking < 2 || tracking > 4) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    Byte* result = accepted ? ROMlib_carbon_guest_memory(accepted, 1, 1) : NULL;
    if (accepted && !result)
        return 0;
    if (result)
        *result = 0;

    bool supported;
    if (!controls_companion_drag_features(&reference, control, auxiliary, &supported, &call->words[0]))
        return 0;
    if (!supported)
        return 1;
    const unsigned messages[] = {0x26, 0x28, 0x27};
    const uint32 send[] = {control, messages[tracking - 2], drag};
    uint32 response;
    if (!cfp_private(&reference, 0xbbc0, send, NELEM(send), &response))
        return 0;
    if (result)
        *result = (Byte)response;
    return 1;
}

static int carbon_controls_HandleControlDragReceive(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("HandleControlDragReceive", 0xb040, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], drag = call->words[1];
    const uint32 lookup[] = {control, 0};
    uint32 auxiliary;
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (!auxiliary) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    bool supported;
    if (!controls_companion_drag_features(&reference, control, auxiliary, &supported, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    if (!supported) {
        call->words[0] = (uint32)-0x741;
        return 1;
    }
    const uint32 send[] = {control, 0x29, drag};
    return cfp_private(&reference, 0xbbc0, send, NELEM(send), &call->words[0]);
}

static ControlHandle controls_companion_classic_owner(uint32 address)
{
    ControlHandle control = ROMlib_carbon_try_guest_memory(address, sizeof *control, 0);
    if (!ROMlib_live_control_aux(control))
        return NULL;
    const ROMlib_aux_control_data* extra = ROMlib_control_hierarchy_storage(control);
    return extra && !extra->saved_range ? control : NULL;
}

static int carbon_controls___DisposeControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__DisposeControl", 0x5cfc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0];
    if (!control)
        return 1;

    ControlHandle classic = controls_companion_classic_owner(control);
    if (classic) {
        C_DisposeControl(classic);
        return 1;
    }

    const uint32 lookup[] = {control, 0};
    uint32 auxiliary;
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;

    uint32 record, window, valid;
    if (!cfp_get(control, &record) || !cfp_get(record + 4, &window) ||
        !cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid)
        return 1;

    _Alignas(4) uint32 root = 0;
    const uint32 search[] = {window, control, US_TO_SYN68K(&root)};
    uint32 found;
    if (!cfp_private(&reference, 0x6c40, search, NELEM(search), &found))
        return 0;
    if ((Byte)found) {
        const uint32 target = CL(root);
        return cfp_private(&reference, 0x662c, &target, 1, NULL);
    }
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    return !auxiliary || cfp_private(&reference, 0x5ee8, &control, 1, NULL);
}

static int controls_companion_dump_tree(const ROMlib_carbon_reference* reference, uint32 control, uint32 file,
                                        uint32 indentation, unsigned depth)
{
    if (depth >= 64)
        return cfp_failure("Control hierarchy depth exceeds the debug output limit");
    const uint32 print[] = {control, file};
    if (!cfp_private(reference, 0x9cf4, print, NELEM(print), NULL))
        return 0;

    uint32 record, child;
    if (!cfp_get(control, &record) || !cfp_get(record + 0x20, &child))
        return 0;
    if (!child)
        return 1;
    uint16 level;
    if (!toolbox_utils_read_half(indentation, &level) || !toolbox_utils_write_half(indentation, level + 1))
        return 0;
    bool printed = true;
    unsigned siblings = 0;
    while (printed && child) {
        if (++siblings > UINT16_MAX) {
            printed = cfp_failure("Control hierarchy debug output encountered a sibling cycle");
            break;
        }
        printed = controls_companion_dump_tree(reference, child, file, indentation, depth + 1) &&
                  cfp_get(child, &record) && cfp_get(record + 0x18, &child);
    }
    return toolbox_utils_write_half(indentation, level) && printed;
}

static int carbon_controls___DumpControlHierarchy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__DumpControlHierarchy", 0xa48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0], path = call->words[1];
    call->words[0] = (uint32)paramErr;
    uint32 valid;
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!window || !(Byte)valid || !path)
        return 1;

    const uint32 create[] = {path, 0x43574945, 0x54455854, UINT32_MAX};
    _Alignas(4) uint16 refnum = 0;
    const uint32 open[] = {path, 0, US_TO_SYN68K(&refnum)};
    uint32 status;
    if (!cfp_private(&reference, 0xc310, &path, 1, NULL) ||
        !cfp_private(&reference, 0xc328, create, NELEM(create), NULL) ||
        !cfp_private(&reference, 0xc340, open, NELEM(open), &status))
        return 0;
    call->words[0] = status;
    if ((int16)status)
        return 1;

    const uint32 fd = (uint32)(int32)(int16)CW(refnum);
    const uint32 capacity = 1000;
    uint32 buffer;
    if (!cfp_private(&reference, 0xc358, &capacity, 1, &buffer))
        return 0;
    if (!buffer) {
        const bool recorded = cfp_private(&reference, 0xbab8, NULL, 0, &call->words[0]);
        return cfp_private(&reference, 0xc400, &fd, 1, NULL) && recorded;
    }

    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 heading[] = {buffer, toc + 0x738, window}, write[] = {buffer, fd, 0};
    bool printed = cfp_private(&reference, 0xc370, heading, NELEM(heading), NULL) &&
                   cfp_private(&reference, 0x9f9c, write, NELEM(write), NULL);

    _Alignas(4) uint32 root = 0;
    const uint32 lookup[] = {window, US_TO_SYN68K(&root)};
    uint32 found;
    if (printed)
        printed = cfp_private(&reference, 0x6740, lookup, NELEM(lookup), &found);
    if (printed) {
        const uint32 message[] = {toc + ((Byte)found ? 0x756 : 0x776), fd, 0};
        printed = cfp_private(&reference, 0x9f9c, message, NELEM(message), NULL);
        if (printed && (Byte)found) {
            uint32 record, control;
            printed = cfp_get(CL(root), &record) && cfp_get(record + 4, &control) &&
                      controls_companion_dump_tree(&reference, control, fd, toc + 0x2f0, 0);
        }
    }
    const bool released = cfp_private(&reference, 0xc3e8, &buffer, 1, NULL);
    return cfp_private(&reference, 0xc400, &fd, 1, NULL) && released && printed;
}

static int controls_companion_new_control_record(const ROMlib_carbon_reference* reference, uint32 control,
                                                 uint32 definition, uint32 parent, uint32 auxiliary,
                                                 const uint32* parameters, uint32 refcon)
{
    const uint32 size = 0x16;
    uint32 link, node, first, front, record;
    if (!cfp_get(control, &record) || !cfp_write(record + 0x18, definition) ||
        !cfp_private(reference, 0xbb78, &size, 1, &link))
        return 0;
    if (!link)
        return 1;

    const uint32 window = parameters[0], variant = (parameters[7] & 15) << 24;
    if (!cfp_get(link, &node) || !cfp_get(parent + 0x8c, &first) || !cfp_write(node + 4, control) ||
        !cfp_write(node + 8, cfp_toc(reference, 0xfd0)) || !cfp_write(node + 0xe, variant) ||
        !cfp_write(auxiliary + 8, link) || !cfp_write(node, first) || !cfp_write(parent + 0x8c, link) ||
        !cfp_get(0xa90, &front) || (front == parent && !cfp_write(0xcd4, link)))
        return 0;

    if (!cfp_get(window + 0x8c, &first) || !cfp_write(record, first) || !cfp_write(window + 0x8c, control) ||
        !cfp_write(record + 0x1c, 0) || !cfp_write(record + 0x20, 0) || !cfp_write(record + 0x24, refcon))
        return 0;
    for (unsigned i = 0; i < 3; ++i) {
        uint32 previous;
        if (!cfp_get(auxiliary + 0x18 + i * 4, &previous))
            return 0;
        const uint16 narrow = (uint16)(previous & 0x7fff) | (uint16)(previous >> 16 & 0x8000);
        if (narrow != (uint16)parameters[4 + i] &&
            !cfp_write(auxiliary + 0x18 + i * 4, (uint32)(int32)(int16)parameters[4 + i]))
            return 0;
    }
    return 1;
}

static int controls_companion_finish_control(const ROMlib_carbon_reference* reference, uint32 control, uint32 window,
                                             uint32 auxiliary, bool visible)
{
    _Alignas(4) uint32 root = 0, node = 0;
    const uint32 find[] = {window, US_TO_SYN68K(&root)};
    uint32 status;
    if (!cfp_private(reference, 0xbb90, find, NELEM(find), &status))
        return 0;
    const uint32 select[] = {window, control, US_TO_SYN68K(&node)};
    if (!(int16)status && !cfp_private(reference, 0x6518, select, NELEM(select), NULL))
        return 0;

    const uint32 init[] = {control, 3, 0};
    if (!cfp_import(reference, 0x304, "ControlsLib", "__SendControlMessage", init, NELEM(init), NULL))
        return 0;
    Byte* features = ROMlib_carbon_guest_memory(auxiliary + 0x28, 2, 1);
    if (!features || !cfp_write(auxiliary + 0x2a, 0))
        return 0;
    features[1] = 0;
    const uint32 get_features[] = {control, 0x1b, 0};
    if (!cfp_private(reference, 0xbbc0, get_features, NELEM(get_features), &status))
        return 0;
    features[0] = status == 0x206f6b20;

    if (!cfp_private(reference, 0xbb90, find, NELEM(find), &status))
        return 0;
    const uint32 subtree = CL(node);
    if (!(int16)status && !cfp_private(reference, 0x65a8, &subtree, 1, NULL))
        return 0;
    const uint32 register_control[] = {auxiliary, window};
    if (!cfp_private(reference, 0xb29c, register_control, NELEM(register_control), NULL))
        return 0;

    if (!visible)
        return 1;
    _Alignas(4) Byte glyph_state[64];
    const uint32 saved = US_TO_SYN68K(glyph_state);
    if (!cfp_private(reference, 0xbe78, &saved, 1, NULL))
        return 0;
    uint32 record;
    Byte shown;
    const uint32 draw[] = {control, 0, 0};
    const bool drawn =
        cfp_get(control, &record) && toolbox_utils_read_byte(record + 0x10, &shown) &&
        (!shown || cfp_import(reference, 0x304, "ControlsLib", "__SendControlMessage", draw, NELEM(draw), NULL));
    return cfp_private(reference, 0xbe90, &saved, 1, NULL) && drawn;
}

static int carbon_controls___NewControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__NewControl", 0x5800, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 window = args[0], title = args[2];
    uint32 refcon, parent, valid;
    if (!ROMlib_carbon_frame_word(call, 8, &refcon) || !cfp_private(&reference, 0xba70, &window, 1, &parent))
        return 0;
    if (!window) {
        call->words[0] = 0;
        return 1;
    }
    if (!cfp_private(&reference, 0xba88, &window, 1, &valid))
        return 0;
    if (!(Byte)valid) {
        call->words[0] = 0;
        return 1;
    }

    Byte length = 0;
    if (title && !toolbox_utils_read_byte(title, &length))
        return 0;

    /* An application window can have a native ROMAW owner before the saved
       Process Manager installs an application Control Manager hash table. In
       that case use ROMAW's normal records and auxiliary handle ownership. */
    if (GetZone() != SystemZone()) {
        uint32 process, context = 0, table = 0;
        if (!cfp_get(0x2b6, &process) || (process && !cfp_get(process + 0x2a4, &context)) ||
            (process && context && !cfp_get(context + 0xc, &table)))
            return 0;
        if (!table) {
            WindowPtr owner = ROMlib_carbon_guest_memory(window, sizeof *owner, 1);
            Rect* bounds = ROMlib_carbon_guest_memory(args[1], sizeof *bounds, 0);
            StringPtr label = title ? ROMlib_carbon_guest_memory(title, (uint32)length + 1, 0) : NULL;
            if (!owner || !bounds || (title && !label))
                return 0;
            ControlHandle classic = C_NewControl(owner, bounds, label, (Byte)args[3], (int16)args[4], (int16)args[5],
                                                 (int16)args[6], (int16)args[7], (int32)refcon);
            call->words[0] = US_TO_SYN68K_CHECK0(classic);
            return 1;
        }
    }
    const uint32 size = 0x29 + length;
    uint32 control, error;
    if (!cfp_private(&reference, 0xbaa0, &size, 1, &control) || !cfp_private(&reference, 0xbab8, NULL, 0, &error))
        return 0;
    if ((int16)error || !control) {
        call->words[0] = 0;
        return 1;
    }

    uint32 record;
    bool prepared =
        cfp_get(control, &record) && cfp_write(record + 4, window) && cfp_move(record + 8, args[1], sizeof(Rect)) &&
        toolbox_utils_write_half(record + 0x10, (Byte)args[3] ? 0xff00 : 0) &&
        toolbox_utils_write_half(record + 0x12, args[4]) && toolbox_utils_write_half(record + 0x14, args[5]) &&
        toolbox_utils_write_half(record + 0x16, args[6]);
    if (prepared)
        prepared = title ? cfp_move(record + 0x28, title, (uint32)length + 1) : cfp_clear(record + 0x28, 1);

    uint32 cdef[] = {0x43444546, (uint16)args[7] >> 4}, definition = 0, master, status = 0;
    if (prepared)
        prepared = cfp_private(&reference, 0xbb00, cdef, NELEM(cdef), &definition);
    if (prepared && !definition) {
        cdef[1] = 0;
        prepared = cfp_private(&reference, 0xbb00, cdef, NELEM(cdef), &definition);
    }
    _Alignas(4) uint32 auxiliary = 0;
    const uint32 metadata[] = {control, US_TO_SYN68K(&auxiliary)};
    if (prepared && definition) {
        prepared = cfp_get(definition, &master) && (master || cfp_private(&reference, 0xbb18, &definition, 1, NULL)) &&
                   cfp_private(&reference, 0xbb30, &definition, 1, NULL) &&
                   cfp_private(&reference, 0, metadata, NELEM(metadata), &status);
    }
    if (!prepared || !definition || status) {
        call->words[0] = 0;
        return cfp_private(&reference, 0xb710, &control, 1, NULL) && prepared;
    }

    if (!cfp_write(CL(auxiliary) + 0xc, window) ||
        !controls_companion_new_control_record(&reference, control, definition, parent, CL(auxiliary), args, refcon))
        return 0;
    uint32 link;
    if (!cfp_get(CL(auxiliary) + 8, &link))
        return 0;
    if (!link) {
        call->words[0] = 0;
        return cfp_private(&reference, 0xd0, &control, 1, NULL) && cfp_private(&reference, 0xb710, &control, 1, NULL);
    }
    if (!controls_companion_finish_control(&reference, control, window, CL(auxiliary), (Byte)args[3]))
        return 0;
    call->words[0] = control;
    return 1;
}

static int controls_companion_track_sound(const ROMlib_carbon_reference* reference, uint32 control, int16 part,
                                          uint16 transition)
{
    _Alignas(4) uint32 sound[2] = {CL(((uint32)(uint16)part << 16) | transition), 0};
    const uint32 args[] = {control, 0x22, US_TO_SYN68K(sound)};
    uint32 status;
    if (!cfp_private(reference, 0xbbc0, args, NELEM(args), &status))
        return 0;
    if (status || !sound[1])
        return 1;
    const uint32 play[] = {CL(sound[1]), control};
    return cfp_private(reference, (uint16)CL(sound[0]) == 5 ? 0xc070 : 0xc088, play, NELEM(play), NULL);
}

static int controls_companion_track_yield(const ROMlib_carbon_reference* reference, uint32 timing, uint32 glyph,
                                          uint32 action, uint32 control, int16 part)
{
    uint32 ticks;
    if (!cfp_private(reference, 0xc010, NULL, 0, &ticks) || !cfp_write(timing + 8, ticks) ||
        !cfp_private(reference, 0xbe90, &glyph, 1, NULL))
        return 0;
    const uint32 invoke[] = {action, 0x2c0, control, (uint32)(int32)part};
    _Alignas(4) uint32 ignored_glyph = 0;
    const uint32 restore = US_TO_SYN68K(&ignored_glyph);
    const bool called = cfp_private(reference, 0xb728, invoke, NELEM(invoke), NULL);
    if (!cfp_private(reference, 0xbe78, &restore, 1, NULL) || !called)
        return 0;
    if (part < 20 || part > 23)
        return 1;

    uint32 beginning;
    if (!cfp_get(timing + 4, &beginning))
        return 0;
    const uint32 elapsed = ticks - beginning + 4;
    const uint32 deadline = ticks + (elapsed ? 48 / elapsed : 0);
    for (;;) {
        if (!cfp_private(reference, 0xc010, NULL, 0, &ticks))
            return 0;
        if (ticks >= deadline)
            return 1;
        uint32 down;
        if (!cfp_private(reference, 0xc058, NULL, 0, &down))
            return 0;
        if (!(Byte)down)
            return 1;
        if (!cfp_private(reference, 0xc178, NULL, 0, NULL))
            return 0;
    }
}

static int controls_companion_track_standard(const ROMlib_carbon_reference* reference, uint32 control, uint32 initial,
                                             uint32 action, uint32 timing, uint32 glyph, uint32* result)
{
    const uint32 features[] = {control, 0x2000};
    uint32 sounds;
    if (!cfp_private(reference, 0xbba8, features, NELEM(features), &sounds))
        return 0;

    _Alignas(4) uint32 point = CL(initial);
    const uint32 current_point = US_TO_SYN68K(&point);
    int16 part = 0, last = 0, hit = 0;
    bool began = false;
    uint32 down = 0;
    do {
        uint32 tested;
        const uint32 test[] = {control, CL(point)};
        if (!cfp_private(reference, 0xc028, test, NELEM(test), &tested))
            return 0;
        if (!part)
            part = (int16)tested;
        if (part >= 0x80) {
            const uint32 drag[] = {control, initial, action, glyph, sounds};
            if (!cfp_private(reference, 0x5098, drag, NELEM(drag), result))
                return 0;
        }
        else {
            hit = (int16)tested == part ? part : 0;
            if ((Byte)sounds && ((began && hit != last) || (!began && part))) {
                if (!controls_companion_track_sound(reference, control, part, began ? (hit ? 2 : 3) : 1))
                    return 0;
                began = true;
            }
            const uint32 highlight_arguments[] = {control, (uint32)(int32)hit};
            if (!cfp_private(reference, 0xc040, highlight_arguments, NELEM(highlight_arguments), NULL))
                return 0;
            if (action == UINT32_MAX) {
                const uint32 repeat[] = {control, 8, (uint32)(int32)hit};
                if (!cfp_private(reference, 0xbbc0, repeat, NELEM(repeat), NULL))
                    return 0;
            }
            else if (action && !controls_companion_track_yield(reference, timing, glyph, action, control, hit))
                return 0;
            *result = (uint32)(int32)hit;
        }
        if (!cfp_private(reference, 0xc0a0, &current_point, 1, NULL) || !cfp_private(reference, 0xc178, NULL, 0, NULL))
            return 0;
        last = hit;
        if (part < 0x80 && !cfp_private(reference, 0xc238, NULL, 0, &down))
            return 0;
    } while (part < 0x80 && (Byte)down);

    if (part >= 0x80)
        return 1;
    const uint32 unhilite[] = {control, 0};
    return cfp_private(reference, 0xc040, unhilite, NELEM(unhilite), NULL) &&
           (!began || hit != part || controls_companion_track_sound(reference, control, part, 4));
}

static int controls_companion_toggle_after_tracking(const ROMlib_carbon_reference* reference, uint32 control,
                                                    uint32 part)
{
    if (!(int16)part)
        return 1;
    _Alignas(4) uint32 features = 0;
    const uint32 args[] = {control, US_TO_SYN68K(&features)};
    uint32 status;
    if (!cfp_private(reference, 0xbd10, args, NELEM(args), &status))
        return 0;
    if ((int16)status || !(CL(features) & 0x4000))
        return 1;

    uint32 auxiliary, previous = 0;
    const uint32 lookup[] = {control, 0};
    if (!cfp_private(reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (auxiliary && (!cfp_private(reference, 0x3098, &auxiliary, 1, NULL) || !cfp_get(auxiliary + 0x18, &previous)))
        return 0;
    const uint32 set[] = {control, previous != 1};
    return cfp_private(reference, 0xc268, set, NELEM(set), NULL);
}

static int carbon_controls___TrackControl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = controls_companion_reference("__TrackControl", 0x42c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 control = call->words[0], initial = call->words[1];
    uint32 action = call->words[2];
    call->words[0] = 0;
    if (!control)
        return 1;

    ControlHandle classic = controls_companion_classic_owner(control);
    if (classic) {
        Point point = {.v = CW(initial >> 16), .h = CW(initial)};
        ProcPtr callback = action == UINT32_MAX ? (ProcPtr)-1 : (ProcPtr)SYN68K_TO_US_CHECK0(action);
        call->words[0] = (int32)C_TrackControl(classic, point, callback);
        return 1;
    }

    const uint32 lookup[] = {control, 0};
    uint32 auxiliary;
    if (!cfp_private(&reference, 0x158, lookup, NELEM(lookup), &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;

    _Alignas(4) uint32 local_timing[4] = {0}, saved_port = 0, glyph_state = 0;
    const uint32 port_output = US_TO_SYN68K(&saved_port), glyph = US_TO_SYN68K(&glyph_state);
    uint32 process, timing, ticks, record, port;
    if (!cfp_get(0x2b6, &process) || !cfp_get(process + 0x14c, &timing))
        return 0;
    if (!timing)
        timing = US_TO_SYN68K(local_timing);
    if (!cfp_private(&reference, 0xc010, NULL, 0, &ticks) || !cfp_write(timing + 4, ticks) ||
        !cfp_private(&reference, 0xb7d0, &port_output, 1, NULL) || !cfp_get(control, &record) ||
        !cfp_get(record + 4, &port) || !cfp_private(&reference, 0xbbf0, &port, 1, NULL))
        return 0;

    bool normalized = cfp_private(&reference, 0xbe78, &glyph, 1, NULL);
    bool tracked = normalized;
    if (tracked && action == UINT32_MAX)
        tracked = cfp_get(control, &record) && cfp_get(record + 0x20, &action);
    const uint32 features[] = {control, 0x20};
    uint32 own_tracking;
    if (tracked)
        tracked = cfp_private(&reference, 0xbba8, features, NELEM(features), &own_tracking);
    if (tracked && (Byte)own_tracking) {
        _Alignas(4) Byte tracking[10] = {0};
        const uint32 point = CL(initial), callback = CL(action == UINT32_MAX ? 0 : action);
        memcpy(tracking, &point, 4);
        memcpy(tracking + 6, &callback, 4);
        const uint32 track[] = {control, 0xf, US_TO_SYN68K(tracking)};
        tracked = cfp_private(&reference, 0xbbc0, track, NELEM(track), &call->words[0]);
    }
    else if (tracked)
        tracked =
            controls_companion_track_standard(&reference, control, initial, action, timing, glyph, &call->words[0]);
    if (tracked)
        tracked = cfp_private(&reference, 0xc250, NULL, 0, NULL) &&
                  controls_companion_toggle_after_tracking(&reference, control, call->words[0]);

    const bool restored = !normalized || cfp_private(&reference, 0xbe90, &glyph, 1, NULL);
    const uint32 restore_port = CL(saved_port);
    return cfp_private(&reference, 0xbbf0, &restore_port, 1, NULL) && restored && tracked;
}

#endif
