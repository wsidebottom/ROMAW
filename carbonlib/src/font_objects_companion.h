/*+===================================================================
  File:      font_objects_companion.h

  Summary:   Queries for System 9 FontObjects metrics and layout flags.

  Classes:   None.

  Functions: Private FontObjects PowerPC frame handlers.

  Origin:    System 9 FontObjects transition vectors and font metrics records.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_FONT_OBJECTS_COMPANION_H
#define ROMAW_CARBON_FONT_OBJECTS_COMPANION_H

static int font_objects_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                            ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("FontObjects", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x19db0 && reference->toc &&
        reference->toc_offset == 0x3cc && reference->toc_size == 0x77c)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int font_objects_companion_specs(const ROMlib_carbon_reference* reference, uint32 object, uint32 destination,
                                        uint32* status)
{
    uint16 cached;
    if (!toolbox_utils_read_half(object + 0x12, &cached))
        return 0;
    if (!cached) {
        const uint32 arguments[] = {object, destination};
        return cfp_private(reference, 0x1e4, arguments, NELEM(arguments), status);
    }
    const unsigned size = 10;
    const void* source = ROMlib_carbon_guest_memory(object + 0xc, size, 0);
    void* output = ROMlib_carbon_guest_memory(destination, size, 1);
    if (!source || !output)
        return 0;
    memmove(output, source, size);
    *status = noErr;
    return 1;
}

static int carbon_font_objects_FOGetFontSpecs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_objects_companion_reference("FOGetFontSpecs", 0x1b4, call, &reference);
    return disposition == 1 ? font_objects_companion_specs(&reference, call->words[0], call->words[1], &call->words[0])
                            : disposition == 2;
}

static int carbon_font_objects_FOGetLayoutFlags(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_objects_companion_reference("FOGetLayoutFlags", 0x2614, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(4) uint32 specs[3] = {0};
    uint32 status;
    if (!font_objects_companion_specs(&reference, call->words[0], US_TO_SYN68K(specs), &status))
        return 0;
    call->words[0] = status ? 0 : CL(specs[0]);
    return 1;
}

#endif
