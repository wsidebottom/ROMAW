/*+===================================================================
  File:      quicktime_traps.h

  Summary:   Native dispatch of QuickTime and Image Compression trap entries.

  Origin:    QuickTime PowerPlug from the Macintosh On RISC SDK and
             Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_TRAPS_H
#define ROMAW_CARBON_QUICKTIME_TRAPS_H

static int quicktime_trap_result(const char* name, uint16_t trap_word, uint32_t info, uint32_t selector,
                                ROMlib_carbon_ppc_frame* call, uint32_t* result)
{
    if (ROMlib_carbon_quicktime_vector_available(trap_word, selector)) {
        const uint32_t address = 0xe00 + 4 * (trap_word & 0x3ff);
        return ROMlib_carbon_call_toolbox_vector(address, info, selector, call, result);
    }

    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_load_reference("QuickTimeLib", name, &saved))
        return ROMlib_carbon_report_failure("QuickTime selector has no installed trap or PEF implementation");
    if (!ROMlib_carbon_invoke_frame(saved.function, call))
        return 0;
    *result = call->words[0];
    return 1;
}

#define CARBON_QUICKTIME_TRAP(name, offset, index, trap_word, info, selector, result_type) \
    static int carbon_quicktime_trap_##name(ROMlib_carbon_ppc_frame* call)                 \
    {                                                                                    \
        uint32_t result;                                                                  \
        if (!quicktime_trap_result(#name, trap_word, info, selector, call, &result))        \
            return 0;                                                                     \
        call->words[0] = (result_type)result;                                              \
        return 1;                                                                         \
    }
#include "quicktime_trap_entries.h"
#undef CARBON_QUICKTIME_TRAP

#endif
