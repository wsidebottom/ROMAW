/*+===================================================================
  File:      companion_vectors.h

  Summary:   Native companion wrappers for patchable Toolbox vectors.

  Origin:    Mac OS 9 Private InterfaceLib, DisplayLib, and PCCardLib.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_COMPANION_VECTORS_H
#define ROMAW_CARBON_COMPANION_VECTORS_H

enum {
    companion_vector_size_PrivateInterfaceLib = 0x4db4,
    companion_vector_toc_PrivateInterfaceLib = 0x24,
    companion_vector_size_DisplayLib = 0x1234,
    companion_vector_toc_DisplayLib = 4,
    companion_vector_size_PCCardLib = 0x7b0,
    companion_vector_toc_PCCardLib = 4,
    companion_vector_size_InterfaceLib = 0xbd64,
    companion_vector_toc_InterfaceLib = 0x1ac,
    companion_vector_size_CursorDevicesLib = 0x414,
    companion_vector_toc_CursorDevicesLib = 4,
    companion_vector_size_QuickdrawLib = 0x294,
    companion_vector_toc_QuickdrawLib = 4,
};

static bool companion_vector_is_installed(uint32_t vector)
{
    uint32_t handler, unimplemented;
    return cfp_get(vector, &handler) && handler && cfp_get(0x107c, &unimplemented) && handler != unimplemented;
}

/* Call the current Toolbox vector. An unrecognized PEF build or absent trap
   handler leaves the original fragment in charge of the call. */
#define CARBON_COMPANION_VECTOR(library, name, offset, vector, info, selector, result_type)             \
    static int carbon_companion_vector_##name(ROMlib_carbon_ppc_frame* call)                             \
    {                                                                                                   \
        ROMlib_carbon_reference saved;                                                                   \
        const bool installed = companion_vector_is_installed(vector);                                    \
        if (ROMlib_carbon_probe_reference(#library, #name, &saved) &&                                    \
            (!installed || saved.code_offset != offset || saved.code_size != companion_vector_size_##library || \
             saved.toc_offset != companion_vector_toc_##library))                                       \
            return ROMlib_carbon_invoke_frame(saved.function, call);                                     \
        uint32_t result;                                                                                 \
        if (!installed || !ROMlib_carbon_call_toolbox_vector(vector, info, selector, call, &result))       \
            return 0;                                                                                    \
        call->words[0] = (result_type)result;                                                             \
        return 1;                                                                                        \
    }
#include "companion_vector_entries.h"
#undef CARBON_COMPANION_VECTOR

#endif
