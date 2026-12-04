/*+===================================================================
  File:      telephone_companion.h

  Summary:   Native TelephoneLib parameter dispatch.

  Origin:    Mac OS 9 TelephoneLib and Universal Interfaces Telephones.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TELEPHONE_COMPANION_H
#define ROMAW_CARBON_TELEPHONE_COMPANION_H

typedef struct {
    uint8_t argument, offset, size;
} telephone_argument;

typedef enum {
    telephone_void = 0x133002,
    telephone_byte = 0x133012,
    telephone_error = 0x133022,
    telephone_long = 0x133032,
} telephone_result_kind;

static int telephone_dispatch(const char* name, uint32_t offset, uint16_t selector, telephone_result_kind kind,
                              const telephone_argument* fields, size_t count, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (ROMlib_carbon_probe_reference("TelephoneLib", name, &reference) &&
        (reference.code_offset != offset || reference.code_size != 0x16cc || !reference.toc ||
         reference.toc_offset != 0x468 || reference.toc_size != 0xc))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint16_t trap_word = 0xa08b;
    const uint32_t vector = 0x400 + 4 * (trap_word & 0xff);
    uint32_t handler, unimplemented;
    if (!cfp_get(vector, &handler) || !handler || !cfp_get(0x107c, &unimplemented) || handler == unimplemented)
        return 0;

    _Alignas(4) Byte block[0x30] = {0};
    block[0] = selector >> 8;
    block[1] = selector;
    for (size_t index = 0; index < count; ++index) {
        const telephone_argument field = fields[index];
        const uint32_t value = call->words[field.argument];
        for (unsigned byte = 0; byte < field.size; ++byte)
            block[field.offset + byte] = value >> (8 * (field.size - byte - 1));
    }

    const ROMlib_carbon_ppc_frame arguments = {.words = {US_TO_SYN68K(block)}};
    uint32_t value;
    if (!ROMlib_carbon_call_register_vector(vector, kind, trap_word, 0, &arguments, &value))
        return 0;
    if (kind == telephone_error)
        call->words[0] = (int32_t)(int16_t)value;
    else if (kind == telephone_byte)
        call->words[0] = (uint8_t)value;
    else if (kind == telephone_long)
        call->words[0] = value;
    return 1;
}

#define TEL_FIELD(argument, offset, width) {argument, offset, width}
#define CARBON_TEL(name, offset, selector, kind, ...)                                                  \
    static int carbon_telephone_##name(ROMlib_carbon_ppc_frame* call)                                  \
    {                                                                                                  \
        static const telephone_argument fields[] = {{0, 0, 0}, __VA_ARGS__};                           \
        return telephone_dispatch(#name, offset, selector, kind, fields + 1, NELEM(fields) - 1, call); \
    }
#include "telephone_entries.h"
#undef CARBON_TEL
#undef TEL_FIELD

#endif
