/*+===================================================================
  File:      events_companion.h

  Summary:   System 9 EventsLib function-key and application hot-key operations.

  Classes:   None.

  Functions: Private EventsLib PowerPC frame handlers.

  Origin:    System 9 EventsLib fragment and classic Macintosh Event Manager.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_EVENTS_COMPANION_H
#define ROMAW_CARBON_EVENTS_COMPANION_H

static int events_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                      ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("EventsLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x1c78 && reference->toc &&
        reference->toc_offset == 0 && reference->toc_size == 0x430)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int events_companion_function_key(uint32 address, int* function_key)
{
    uint16 modifiers;
    uint32 message;
    if (!toolbox_utils_read_half(address + 0xe, &modifiers) || !cfp_get(address + 2, &message))
        return 0;
    const Byte character = message, key = message >> 8;
    *function_key =
        (modifiers & 0xb00) == 0x300 && character >= '0' && character <= '9' && key < 0x3f ? character - '0' : -1;
    return 1;
}

static int carbon_events_IsFKEYEvent(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("IsFKEYEvent", 0xa7c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int function_key;
    if (!events_companion_function_key(call->words[0], &function_key))
        return 0;
    call->words[0] = function_key >= 0;
    return 1;
}

static int carbon_events_ExecuteFKEY(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("ExecuteFKEY", 0xac8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int function_key;
    if (!events_companion_function_key(call->words[0], &function_key))
        return 0;
    if (function_key < 0)
        return 1;
    Handle routine = C_GetResource(TICK("FKEY"), function_key);
    Byte allow_resource;
    if (!toolbox_utils_read_byte(0x2f8, &allow_resource))
        return 0;
    if (allow_resource && routine && STARH(routine)) {
        HLock(routine);
        const uint32 args[] = {US_TO_SYN68K(STARH(routine)), 0};
        const int invoked = cfp_private(&reference, 0x16c0, args, NELEM(args), NULL);
        HUnlock(routine);
        return invoked;
    }
    if (function_key > 2)
        return 1;
    uint32 system_handler;
    if (!cfp_get(0x7dc, &system_handler))
        return 0;
    if (!system_handler)
        return 1;
    const uint32 args[] = {system_handler, 0xa3002, function_key ? function_key : 3, 1};
    return cfp_private(&reference, 0x16c0, args, NELEM(args), NULL);
}

static uint32 events_companion_hot_key(const ROMlib_carbon_reference* reference, uint32 kind)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (kind == TICK("napp"))
        return toc + 0x1e8;
    if (kind == TICK("papp"))
        return toc + 0x1f0;
    return 0;
}

static int carbon_events_GetHotKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("GetHotKey", 0xbdc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 record = events_companion_hot_key(&reference, call->words[0]);
    if (!record || (!call->words[1] && !call->words[3])) {
        call->words[0] = (int32_t)paramErr;
        return 1;
    }
    for (unsigned index = 0; index < 3; ++index) {
        const uint32 output = call->words[index + 1];
        uint16 value;
        if (output &&
            (!toolbox_utils_read_half(record + index * 2, &value) || !toolbox_utils_write_half(output, value)))
            return 0;
    }
    call->words[0] = noErr;
    return 1;
}

static int events_companion_save_hot_key(const ROMlib_carbon_reference* reference, uint32 kind, uint32 record)
{
    _Alignas(4) uint32 preferences = 0;
    const uint32 argument = US_TO_SYN68K(&preferences);
    uint32 status;
    if (!cfp_private(reference, 0x1314, &argument, 1, &status))
        return 0;
    if (status)
        return 1;
    const uint32 arguments[] = {CL(preferences), TICK("hotk"), kind, 8, record};
    return cfp_private(reference, 0x1c48, arguments, NELEM(arguments), NULL);
}

static int carbon_events_SetHotKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("SetHotKey", 0xc6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 kind = call->words[0], record = events_companion_hot_key(&reference, kind);
    const uint16 character = call->words[1], key = call->words[2], modifiers = call->words[3] & 0x1b00;
    if (!record || (!character && !key)) {
        call->words[0] = (int32_t)paramErr;
        return 1;
    }
    _Alignas(4) uint16 uppercase = CW(character);
    const uint32 arguments[] = {US_TO_SYN68K(&uppercase), 2, UINT32_MAX};
    if (!cfp_private(&reference, 0x1c60, arguments, NELEM(arguments), NULL) ||
        !toolbox_utils_write_half(record, CW(uppercase)) || !toolbox_utils_write_half(record + 2, key) ||
        !toolbox_utils_write_half(record + 4, modifiers) || !events_companion_save_hot_key(&reference, kind, record))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_events_SetHotKeyEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("SetHotKeyEnabled", 0xd34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 kind = call->words[0], record = events_companion_hot_key(&reference, kind);
    if (!record) {
        call->words[0] = (int32_t)paramErr;
        return 1;
    }
    Byte* enabled = ROMlib_carbon_guest_memory(record + 6, 1, 1);
    if (!enabled)
        return 0;
    *enabled = (Byte)call->words[1];
    if (!events_companion_save_hot_key(&reference, kind, record))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_events_IsHotKeyEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = events_companion_reference("IsHotKeyEnabled", 0xdb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 record = events_companion_hot_key(&reference, call->words[0]);
    Byte enabled = 0;
    if (record && !toolbox_utils_read_byte(record + 6, &enabled))
        return 0;
    call->words[0] = enabled;
    return 1;
}

#endif
