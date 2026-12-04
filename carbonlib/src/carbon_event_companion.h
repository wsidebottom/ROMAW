/*+===================================================================
  File:      carbon_event_companion.h

  Summary:   CarbonEventLib saved trap_entry installation and event retrieval.

  Origin:    CarbonLib 1.4 CarbonEventLib companion fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_EVENT_COMPANION_H
#define ROMAW_CARBON_EVENT_COMPANION_H

static int carbon_event_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                            ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("CarbonEventLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x9f4 && reference->toc &&
        reference->toc_offset == 0xac && reference->toc_size == 0x234)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_event_companion_PatchEventRoutines(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_event_companion_reference("PatchEventRoutines", 0x13c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[0], toc = US_TO_SYN68K(reference.toc);
    /* The saved import binder locates the CarbonLib descriptors before the
       68k trap_entry vectors are changed. */
    if (!cfp_private(&reference, 0, &zone, 1, NULL))
        return 0;

    typedef struct {
        uint16 trap_entry;
        Byte is_toolbox;
        int16 replacement;
        int16 target;
        bool indirect_replacement;
        bool indirect_target;
    } EventTrap;

    static const EventTrap traps[] = {
        {0xa860, 1, -0x38, -0x74, true, true}, {0xa970, 1, 0xbc, 4, false, false},
        {0xa031, 0, -0x44, 0xc, true, false},  {0xa971, 1, 0xfc, 0x60, false, true},
        {0xa030, 0, -0x48, 0x14, true, false}, {0xa032, 0, 0x13c, 0x1c, false, false},
        {0xa977, 1, -0x50, 0x64, true, true},  {0xa973, 1, 0x17c, 0x68, false, true},
    };
    for (unsigned i = 0; i < NELEM(traps); ++i) {
        const uint32 args[] = {traps[i].trap_entry, traps[i].is_toolbox};
        uint32 original;
        if (!cfp_import(&reference, 0x908, "InterfaceLib", "NGetTrapAddress", args, NELEM(args), &original) ||
            !cfp_write(toc + 0x7c + 4 * i, original))
            return 0;
    }
    for (unsigned i = 0; i < NELEM(traps); ++i) {
        const EventTrap* trap_entry = &traps[i];
        uint32 replacement = toc + trap_entry->replacement, target = toc + trap_entry->target;
        if ((trap_entry->indirect_replacement && !cfp_get(replacement, &replacement)) || !replacement ||
            (trap_entry->indirect_target && !cfp_get(target, &target)) || !target ||
            (trap_entry->target == -0x74 && (!cfp_get(target, &target) || !target)) ||
            !cfp_write(replacement + 0x14, target))
            return 0;
        const uint32 args[] = {replacement, trap_entry->trap_entry, trap_entry->is_toolbox};
        if (!cfp_import(&reference, 0x920, "InterfaceLib", "NSetTrapAddress", args, NELEM(args), NULL))
            return 0;
    }
    return 1;
}

static int carbon_event_saved_call(const ROMlib_carbon_reference* reference, uint32 counter, uint32 vector,
                                   const uint32* args, unsigned count, bool os_trap, uint32* result)
{
    uint32 nesting;
    if (!vector || !counter || !cfp_get(counter, &nesting) || !cfp_write(counter, nesting + 1))
        return 0;
    const bool invoked = cfp_private(reference, os_trap ? 0x950 : 0x938, args, count, result);
    return cfp_get(counter, &nesting) && cfp_write(counter, nesting - 1) && invoked;
}

static int carbon_event_saved_get(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, int16 counter_offset,
                                  int16 slot_offset, uint32 trap_entry)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_event_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 counter, slot, vector;
    if (!cfp_get(toc + counter_offset, &counter) || !cfp_get(toc + slot_offset, &slot) || !slot ||
        !cfp_get(slot, &vector))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 args[] = {vector, trap_entry ? 0x02623022 : 0x390, (uint16)call->words[0], call->words[1], 0};
    unsigned count = 4;
    if (trap_entry) {
        args[2] = trap_entry;
        args[3] = (uint16)call->words[0];
        args[4] = call->words[1];
        count = 5;
    }
    uint32 result;
    if (!carbon_event_saved_call(&reference, counter, vector, args, count, trap_entry != 0, &result))
        return 0;
    call->words[0] = (Byte)(result + (trap_entry != 0));
    return 1;
}

static int carbon_event_companion_RealGetOSEvent(ROMlib_carbon_ppc_frame* call)
{
    return carbon_event_saved_get(call, "RealGetOSEvent", 0x374, -0x14, -0x2c, 0xa031);
}

static int carbon_event_companion_RealGNE(ROMlib_carbon_ppc_frame* call)
{
    return carbon_event_saved_get(call, "RealGNE", 0x4ac, -0xc, -0x30, 0);
}

static int carbon_event_companion_RealEventAvail(ROMlib_carbon_ppc_frame* call)
{
    return carbon_event_saved_get(call, "RealEventAvail", 0x510, -8, -0x28, 0);
}

static int carbon_event_companion_RealOSEventAvail(ROMlib_carbon_ppc_frame* call)
{
    return carbon_event_saved_get(call, "RealOSEventAvail", 0x574, -4, -0x24, 0xa030);
}

static int carbon_event_companion_RealWNE(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon_event_companion_reference("RealWNE", 0x3e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc), event = call->words[1];
    uint32 slot, vector;
    if (!cfp_get(toc - 0x34, &slot) || !slot || !cfp_get(slot, &vector) || !event)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 args[] = {vector, 0x3f90, (uint16)call->words[0], event, call->words[2], call->words[3]};
    uint32 result;
    uint16 kind;
    if (!carbon_event_saved_call(&reference, toc + 0x220, vector, args, NELEM(args), false, &result) ||
        !toolbox_utils_read_half(event, &kind))
        return 0;
    if (kind == 15) {
        _Alignas(16) Byte saved_event[16] = {0};
        const uint32 saved_address = US_TO_SYN68K(saved_event);
        uint32 counter, original;
        if (!cfp_get(toc - 0x14, &counter) || !cfp_get(toc + 0x84, &original))
            return 0;
        const uint32 modifiers[] = {original, 0x02623022, 0xa031, 0, saved_address};
        if (!carbon_event_saved_call(&reference, counter, original, modifiers, NELEM(modifiers), true, NULL) ||
            !cfp_move(event + 0xe, saved_address + 0xe, 2))
            return 0;
    }
    call->words[0] = (Byte)result;
    return 1;
}

#endif
