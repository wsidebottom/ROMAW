/*+===================================================================
  File:      quicktime_traps.h

  Summary:   Native dispatch of QuickTime and Image Compression trap entries.

  Origin:    QuickTime PowerPlug from the Macintosh On RISC SDK and
             Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_TRAPS_H
#define ROMAW_CARBON_QUICKTIME_TRAPS_H

/* MatrixRecord uses 16.16 for the affine coefficients and 2.30 for
   the right-hand projective column, including its bottom-right unit. */
static int quicktime_matrix_operation(uint32_t selector, const ROMlib_carbon_ppc_frame* call, uint32_t* result)
{
    static const uint32_t identity[9] = {CLC(0x10000), 0, 0, 0, CLC(0x10000), 0, 0, 0, CLC(0x40000000)};
    const size_t size = sizeof identity;
    switch (selector) {
    case 0x15: {
        void* matrix = ROMlib_carbon_try_guest_memory(call->words[0], size, 1);
        if (!matrix)
            return 0;
        memcpy(matrix, identity, size);
        *result = 0;
        return 1;
    }
    case 0x20:
    case 0x21: {
        const void* source = ROMlib_carbon_try_guest_memory(call->words[0], size, 0);
        void* other = ROMlib_carbon_try_guest_memory(call->words[1], size, selector == 0x20);
        if (!source || !other)
            return 0;
        if (selector == 0x20) {
            memmove(other, source, size);
            *result = 0;
        } else
            *result = memcmp(source, other, size) == 0;
        return 1;
    }
    default:
        return 0;
    }
}

static int quicktime_trap_result(const char* name, uint16_t trap_word, uint32_t info, uint32_t selector,
                                ROMlib_carbon_ppc_frame* call, uint32_t* result)
{
    if (ROMlib_carbon_quicktime_vector_available(trap_word, selector)) {
        const uint32_t address = 0xe00 + 4 * (trap_word & 0x3ff);
        return ROMlib_carbon_call_toolbox_vector(address, info, selector, call, result);
    }
    if (trap_word == 0xabc2 && quicktime_matrix_operation(selector, call, result))
        return 1;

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


static int quicktime_packed_trap(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t selector,
                                 uint64_t layout, uint32_t unsigned_words)
{
    if (ROMlib_carbon_quicktime_vector_available(0xaaa3, selector))
        return ROMlib_carbon_call_quicktime_packed(selector, layout, unsigned_words, call, &call->words[0]);
    ROMlib_carbon_reference reference;
    if (ROMlib_carbon_load_reference("QuickTimeLib", name, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return ROMlib_carbon_report_failure("QuickTime image-compression selector has no installed trap or PEF implementation");
}

#define CARBON_QUICKTIME_WIDE(name, offset, index, selector, layout, unsigned_words)                           \
    static int carbon_quicktime_trap_##name(ROMlib_carbon_ppc_frame* call)                                      \
    {                                                                                                          \
        return quicktime_packed_trap(call, #name, selector, layout, unsigned_words);                           \
    }
#include "quicktime_wide_entries.h"
#undef CARBON_QUICKTIME_WIDE

#endif
