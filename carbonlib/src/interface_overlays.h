/*+===================================================================
  File:      interface_overlays.h

  Summary:   Native InterfaceLib low-memory and register-based trap wrappers.

  Origin:    Mac OS 9 InterfaceLib fovr 50 and PrivateInterfaceLib fovr 6.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_INTERFACE_OVERLAYS_H
#define ROMAW_CARBON_INTERFACE_OVERLAYS_H

typedef enum {
    interface_load_byte = private_load_byte,
    interface_load_word = private_load_word,
    interface_load_signed_word = private_load_signed_word,
    interface_load_long = private_load_long,
    interface_store_byte = private_store_byte,
    interface_store_word = private_store_word,
    interface_store_long = private_store_long,
    interface_copy_long = private_store_long + 1,
    interface_cursor_read,
    interface_cursor_write,
} interface_transfer;

static int interface_low_memory_access(ROMlib_carbon_ppc_frame* call, uint32_t address, interface_transfer transfer)
{
    switch (transfer) {
        case interface_copy_long:
            return private_low_memory_record(address, 4, private_read_forward, call);
        case interface_cursor_read:
            return private_low_memory_record(address, 0x44, private_read_backward, call);
        case interface_cursor_write:
            return private_low_memory_record(address, 0x44, private_write_backward, call);
        default:
            return private_low_memory_scalar(address, (private_low_memory_kind)transfer, false, call);
    }
}

static int interface_call_register_vector(ROMlib_carbon_ppc_frame* call, uint32_t vector, uint32_t info,
                                          uint16_t trap_word, unsigned position, uint32_t selector, uint32_t* result)
{
    if (!position)
        return ROMlib_carbon_call_register_vector(vector, info, trap_word, 0, call, result);
    ROMlib_carbon_ppc_frame arguments = *call;
    memcpy(arguments.words + 1, call->words, (NELEM(arguments.words) - 1) * sizeof arguments.words[0]);
    arguments.words[0] = selector;
    return ROMlib_carbon_call_register_vector(vector, info, trap_word, position, &arguments, result);
}

#define CARBON_COMPANION_OS_VECTOR(library, name, offset, vector, info, trap_word, position, selector, result_type) \
    static int carbon_os_companion_##name(ROMlib_carbon_ppc_frame* call)                                      \
    {                                                                                                        \
        ROMlib_carbon_reference saved;                                                                        \
        const bool installed = companion_vector_is_installed(vector);                                         \
        if (ROMlib_carbon_probe_reference(#library, #name, &saved) &&                                         \
            (!installed || saved.code_offset != offset || saved.code_size != companion_vector_size_##library || \
             saved.toc_offset != companion_vector_toc_##library))                                            \
            return ROMlib_carbon_invoke_frame(saved.function, call);                                         \
        uint32_t result;                                                                                      \
        if (!installed || !interface_call_register_vector(call, vector, info, trap_word, position, selector, &result)) \
            return 0;                                                                                         \
        call->words[0] = (result_type)result;                                                                  \
        return 1;                                                                                             \
    }

#define CARBON_INTERFACE_LOW_MEMORY(name, offset, address, transfer)                                          \
    static int carbon_interface_memory_##name(ROMlib_carbon_ppc_frame* call)                                  \
    {                                                                                                        \
        ROMlib_carbon_reference saved;                                                                        \
        if (ROMlib_carbon_probe_reference("InterfaceLib", #name, &saved) &&                                   \
            (saved.code_offset != offset || saved.code_size != companion_vector_size_InterfaceLib ||          \
             saved.toc_offset != companion_vector_toc_InterfaceLib))                                         \
            return ROMlib_carbon_invoke_frame(saved.function, call);                                         \
        return interface_low_memory_access(call, address, transfer);                                         \
    }

#include "interface_overlay_entries.h"
#undef CARBON_INTERFACE_LOW_MEMORY
#undef CARBON_COMPANION_OS_VECTOR

#endif
