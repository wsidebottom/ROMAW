/*+===================================================================
  File:      private_low_memory.h

  Summary:   Native Private InterfaceLib low-memory accessors.

  Origin:    System 9 'fovr' 6 PPC accessors.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_PRIVATE_LOW_MEMORY_H
#define ROMAW_CARBON_PRIVATE_LOW_MEMORY_H

typedef enum {
    private_load_byte,
    private_load_signed_byte,
    private_load_word,
    private_load_signed_word,
    private_load_long,
    private_store_byte,
    private_store_word,
    private_store_long,
} private_low_memory_kind;

static int private_low_memory_scalar(uint32_t address, private_low_memory_kind kind, bool indexed,
                                     ROMlib_carbon_ppc_frame* call)
{
    const bool write = kind >= private_store_byte;
    const unsigned width = kind == private_load_byte || kind == private_load_signed_byte || kind == private_store_byte
                               ? 1
                               : (kind == private_load_long || kind == private_store_long ? 4 : 2);
    if (indexed) {
        const int16_t index = (int16_t)call->words[write ? 1 : 0];
        address += (uint32_t)((int32_t)index * (int32_t)width);
    }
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
        if (kind == private_load_signed_word)
            result = (uint32_t)(int32_t)(int16_t)result;
        else if (kind == private_load_signed_byte)
            result = (uint32_t)(int32_t)(int8_t)result;
        call->words[0] = result;
    }
    return 1;
}

typedef enum {
    private_read_forward,
    private_read_backward,
    private_write_forward,
    private_write_backward,
    private_write_block_move,
    private_write_block_move_data,
} private_low_memory_copy;

static int private_low_memory_record(uint32_t address, uint32_t size, private_low_memory_copy kind,
                                     ROMlib_carbon_ppc_frame* call)
{
    const uint32_t buffer = call->words[0];
    if (kind == private_write_block_move || kind == private_write_block_move_data) {
        ROMlib_carbon_ppc_frame transfer = *call;
        transfer.words[1] = address;
        transfer.words[2] = size;
        return kind == private_write_block_move ? carbon_vector_BlockMove(&transfer)
                                                : carbon_vector_BlockMoveData(&transfer);
    }

    const bool write = kind == private_write_forward || kind == private_write_backward;
    const Byte* source = ROMlib_carbon_guest_memory(write ? buffer : address, size, 0);
    Byte* destination = ROMlib_carbon_guest_memory(write ? address : buffer, size, 1);
    if (!source || !destination)
        return 0;

    /* The reference copies longwords and a possible two-byte tail. The
       direction preserves the read/write order when guest records overlap. */
    if (kind == private_read_backward || kind == private_write_backward) {
        const unsigned tail = size % 4;
        if (tail)
            memmove(destination + size - tail, source + size - tail, tail);
        for (uint32_t end = size - tail; end; end -= 4)
            memmove(destination + end - 4, source + end - 4, 4);
    }
    else {
        const uint32_t aligned_size = size & ~UINT32_C(3);
        for (uint32_t position = 0; position < aligned_size; position += 4)
            memmove(destination + position, source + position, 4);
        if (size != aligned_size)
            memmove(destination + aligned_size, source + aligned_size, size - aligned_size);
    }
    return 1;
}

static int private_low_memory_pointer(uint32_t address, ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = address;
    return 1;
}

#define PRIVATE_LOW_MEMORY_HANDLER(name, offset, action)                                            \
    static int carbon_private_low_memory_##name(ROMlib_carbon_ppc_frame* call)                      \
    {                                                                                               \
        ROMlib_carbon_reference saved;                                                              \
        if (ROMlib_carbon_probe_reference("PrivateInterfaceLib", #name, &saved) &&                  \
            (saved.code_offset != offset || saved.code_size != 0x4db4 || saved.toc_offset != 0x24)) \
            return ROMlib_carbon_invoke_frame(saved.function, call);                                \
        return action;                                                                              \
    }
#define PRIVATE_LOW_MEMORY(name, offset, address, kind) \
    PRIVATE_LOW_MEMORY_HANDLER(name, offset, private_low_memory_scalar(address, kind, false, call))
#define PRIVATE_LOW_MEMORY_INDEXED(name, offset, address, kind) \
    PRIVATE_LOW_MEMORY_HANDLER(name, offset, private_low_memory_scalar(address, kind, true, call))
#define PRIVATE_LOW_MEMORY_ADDRESS(name, offset, address) \
    PRIVATE_LOW_MEMORY_HANDLER(name, offset, private_low_memory_pointer(address, call))
#define PRIVATE_LOW_MEMORY_RECORD(name, offset, address, size, kind) \
    PRIVATE_LOW_MEMORY_HANDLER(name, offset, private_low_memory_record(address, size, kind, call))
#include "private_low_memory_entries.h"
#undef PRIVATE_LOW_MEMORY_RECORD
#undef PRIVATE_LOW_MEMORY_ADDRESS
#undef PRIVATE_LOW_MEMORY_INDEXED
#undef PRIVATE_LOW_MEMORY
#undef PRIVATE_LOW_MEMORY_HANDLER

#endif
