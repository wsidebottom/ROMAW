/*+===================================================================
  File:      reference_returns.h

  Summary:   Preserves the exact return behavior of unsupported CarbonLib APIs.

  Classes:   None.

  Functions: Private PPC frame adapters for reference return-only bodies.

  Origin:    CarbonLib 1.4 and System 9.2.1 companion PEF exports.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_REFERENCE_RETURNS_H
#define ROMAW_CARBON_REFERENCE_RETURNS_H

static int carbon_reference_return(ROMlib_carbon_ppc_frame* call, const char* library, const char* name,
                                    uint32_t first, uint32_t result)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_probe_reference(library, name, &original)) {
        uint32_t entry;
        memcpy(&entry, original.function, sizeof entry);
        const size_t length = first == UINT32_C(0x4e800020) ? 4 : 8;
        const void* source = ROMlib_carbon_try_guest_memory(CL(entry), length, 0);
        uint32_t opcodes[2];
        if (source)
            memcpy(opcodes, source, length);
        if (!source || CL(opcodes[0]) != first || (length == 8 && CL(opcodes[1]) != UINT32_C(0x4e800020))) {
            return ROMlib_carbon_load_reference(library, name, &original) &&
                   ROMlib_carbon_invoke_frame(original.function, call);
        }
    }
    if (first != UINT32_C(0x4e800020))
        call->words[0] = result;
    return 1;
}

static int carbon_reference_code_matches(const ROMlib_carbon_reference* original, uint32_t offset,
                                         const uint32_t* expected, size_t count)
{
    const size_t length = count * sizeof *expected;
    if (offset < original->code_offset || offset > original->code_size ||
        length > original->code_size - offset)
        return 0;

    uint32_t entry;
    memcpy(&entry, original->function, sizeof entry);
    const uint32_t displacement = offset - original->code_offset;
    if (CL(entry) > UINT32_MAX - displacement)
        return 0;
    const unsigned char* source = ROMlib_carbon_try_guest_memory(CL(entry) + displacement, length, 0);
    if (!source)
        return 0;
    for (size_t i = 0; i < count; ++i) {
        uint32_t instruction;
        memcpy(&instruction, source + i * sizeof instruction, sizeof instruction);
        if (CL(instruction) != expected[i])
            return 0;
    }
    return 1;
}

static int carbon_balloon_help(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t offset,
                               uint32_t target, const uint32_t* wrapper, size_t count)
{
    static const uint32_t empty_callee[] = {0x38600000, 0x4e800020};
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_probe_reference("CarbonLib", name, &original) &&
        (original.code_offset != offset || !carbon_reference_code_matches(&original, offset, wrapper, count) ||
         !carbon_reference_code_matches(&original, target, empty_callee, 2))) {
        return ROMlib_carbon_load_reference("CarbonLib", name, &original) &&
               ROMlib_carbon_invoke_frame(original.function, call);
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_reference_HMSetMenuHelpFromBalloonRsrc(ROMlib_carbon_ppc_frame* call)
{
    static const uint32_t wrapper[] = {
        0x7c0802a6, 0x90010008, 0x9421ffc0, 0x7c840734, 0x48001a99,
        0x60000000, 0x38210040, 0x80010008, 0x7c0803a6, 0x4e800020,
    };
    return carbon_balloon_help(call, "HMSetMenuHelpFromBalloonRsrc", 0x62d48, 0x647f0, wrapper,
                               sizeof wrapper / sizeof wrapper[0]);
}

static int carbon_reference_HMSetDialogHelpFromBalloonRsrc(ROMlib_carbon_ppc_frame* call)
{
    static const uint32_t wrapper[] = {
        0x7c0802a6, 0x90010008, 0x9421ffc0, 0x7c840734, 0x7ca50734, 0x48001a65,
        0x60000000, 0x38210040, 0x80010008, 0x7c0803a6, 0x4e800020,
    };
    return carbon_balloon_help(call, "HMSetDialogHelpFromBalloonRsrc", 0x62d70, 0x647e8, wrapper,
                               sizeof wrapper / sizeof wrapper[0]);
}

#define CARBON_REFERENCE_VOID(name, library)                                             \
    static int carbon_reference_##name(ROMlib_carbon_ppc_frame* call)                    \
    {                                                                                    \
        return carbon_reference_return(call, library, #name, UINT32_C(0x4e800020), 0);    \
    }

#define CARBON_REFERENCE_CONSTANT(name, library, result)                                 \
    static int carbon_reference_##name(ROMlib_carbon_ppc_frame* call)                    \
    {                                                                                    \
        const uint32_t opcode = UINT32_C(0x38600000) | (uint16_t)(result);                 \
        return carbon_reference_return(call, library, #name, opcode, (uint32_t)(result)); \
    }

CARBON_REFERENCE_VOID(BringProcessWindowsToFront, "WindowsLib")
CARBON_REFERENCE_CONSTANT(CreateThemeDrawingContextForPort, "CarbonLib", -4)
CARBON_REFERENCE_VOID(DisableWindowBuffering, "WindowsLib")
CARBON_REFERENCE_CONSTANT(DisposeThemeDrawingContext, "CarbonLib", -4)
CARBON_REFERENCE_VOID(EnableWindowBuffering, "WindowsLib")
CARBON_REFERENCE_CONSTANT(GetWindowTransform, "CarbonLib", -4)
CARBON_REFERENCE_VOID(HideProcessWindows, "WindowsLib")
CARBON_REFERENCE_CONSTANT(IsWindowBufferingEnabled, "WindowsLib", 0)
CARBON_REFERENCE_CONSTANT(PMPrepareAppKitPageSetupDialog, "CarbonLib", -30873)
CARBON_REFERENCE_CONSTANT(PMPrepareAppKitPrintDialog, "CarbonLib", -30873)
CARBON_REFERENCE_CONSTANT(PMSessionCreatePrinterList, "CarbonLib", -30873)
CARBON_REFERENCE_CONSTANT(PMSessionSetCurrentPrinter, "CarbonLib", -30873)
CARBON_REFERENCE_CONSTANT(PMSessionUseSheets, "CarbonLib", -30873)
CARBON_REFERENCE_CONSTANT(PMThreadGetID, "CarbonLib", 0)
CARBON_REFERENCE_CONSTANT(SetThemeSoundVolume, "AppearanceLib", 0)
CARBON_REFERENCE_CONSTANT(SetWindowTransform, "CarbonLib", -4)
CARBON_REFERENCE_VOID(ShowProcessWindows, "WindowsLib")
CARBON_REFERENCE_CONSTANT(TSMSetInlineInputRegion, "CarbonLib", 0)
CARBON_REFERENCE_CONSTANT(UpdateOldTicket, "CarbonLib", -9581)
CARBON_REFERENCE_CONSTANT(_EraseMenuBackground, "CarbonLib", 0)

#undef CARBON_REFERENCE_VOID
#undef CARBON_REFERENCE_CONSTANT
#endif
