/*+===================================================================
  File:      private_low_memory.h

  Summary:   Native Private InterfaceLib scalar low-memory access.

  Origin:    System 9 'fovr' 6 PPC accessors.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_PRIVATE_LOW_MEMORY_H
#define ROMAW_CARBON_PRIVATE_LOW_MEMORY_H

typedef enum {
    private_load_byte,
    private_load_word,
    private_load_signed_word,
    private_load_long,
    private_store_byte,
    private_store_word,
    private_store_long,
} private_low_memory_kind;

static int private_low_memory_access(const char* name, uint32_t offset, uint32_t address, private_low_memory_kind kind,
                                     ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_probe_reference("PrivateInterfaceLib", name, &saved) &&
        (saved.code_offset != offset || saved.code_size != 0x4db4))
        return ROMlib_carbon_invoke_frame(saved.function, call);

    const bool write = kind >= private_store_byte;
    const unsigned width = kind == private_load_byte || kind == private_store_byte
                               ? 1
                               : (kind == private_load_long || kind == private_store_long ? 4 : 2);
    Byte* memory = ROMlib_carbon_guest_memory(address, width, write);
    if (!memory)
        return 0;

    if (write) {
        for (unsigned i = 0; i < width; ++i)
            memory[i] = call->words[0] >> (8 * (width - 1 - i));
    }
    else {
        uint32_t result = 0;
        for (unsigned i = 0; i < width; ++i)
            result = (result << 8) | memory[i];
        call->words[0] = kind == private_load_signed_word ? (uint32_t)(int32_t)(int16_t)result : result;
    }
    return 1;
}

#define PRIVATE_LOW_MEMORY(name, offset, address, kind)                        \
    static int carbon_private_low_memory_##name(ROMlib_carbon_ppc_frame* call) \
    {                                                                          \
        return private_low_memory_access(#name, offset, address, kind, call);  \
    }
#include "private_low_memory_entries.h"
#undef PRIVATE_LOW_MEMORY

#endif
