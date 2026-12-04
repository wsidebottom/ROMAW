/*+===================================================================
  File:      cf_batch.c

  Summary:   Native collection/value control flow shares the original initialized runtime. These helpers never fabricate
             classes, allocator contexts or cached globals.

  Classes:   None.

  Functions: cfp_call, cfp_callback, cfp_clear, cfp_collection, cfp_encode_pascal, cfp_failure, cfp_get, cfp_get_port, cfp_handle_data, cfp_import, cfp_move, cfp_native_frame, cfp_private, cfp_read, cfp_reference,
             cfp_set_port, cfp_toc, cfp_write

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Native collection/value control flow shares the original initialized runtime.
   These helpers never fabricate classes, allocator contexts or cached globals. */
#include "cf_batch.h"
#include "rsys/mman_private.h"
#include "rsys/stubify.h"

int cfp_is_reference_14(const ROMlib_carbon_reference* reference, uint32 offset)
{
    return reference->code_offset == offset && reference->code_size == 0x5dee0 && !reference->toc_offset &&
           reference->toc && reference->toc_size == 0x72a8;
}

int cfp_reference(const char* name, uint32 offset, const uint32* arguments, unsigned count,
                  ROMlib_carbon_reference* reference, uint32* result)
{
    if (!ROMlib_carbon_reference_function("CoreFoundationLib", name, reference))
        return 0;
    if (cfp_is_reference_14(reference, offset))
        return 1;
    uint32 value = 0;
    if (ROMlib_carbon_invoke_callback(reference->function, arguments, count, &value) && result)
        *result = value;
    return 0;
}

static int cfp_try_scalar_query(const ROMlib_carbon_reference* reference, uint32 object, uint32* result)
{
    if (!object || object > UINT32_MAX - 24 || !cfp_is_reference_14(reference, reference->code_offset))
        return 0;

    unsigned field;
    switch (reference->code_offset) {
    case 0x1bd6c: /* CFArrayGetCount */
    case 0x1e590: /* CFDataGetLength */
        field = 8;
        break;
    case 0x1e598: /* CFDataGetBytePtr */
    case 0x1e5a0: /* CFDataGetMutableBytePtr */
        field = 20;
        break;
    case 0x53394: /* CFGetTypeID */
        field = 4;
        break;
    case 0x53844: /* CFGetAllocator */
        return ROMlib_carbon_cf_try_get_allocator(reference, object, result);
    default:
        return 0;
    }
    const void* memory = ROMlib_carbon_try_guest_memory(object + field, 4, 0);
    if (!memory)
        return 0;
    uint32 value;
    memcpy(&value, memory, sizeof value);
    value = CL(value);
    *result = field == 4 ? (value >> 8) & 0xff : value;
    return 1;
}

int cfp_call(const char* name, const uint32* arguments, unsigned count, uint32* result)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_reference_function("CoreFoundationLib", name, &reference))
        return 0;
    if (arguments) {
        const int read = ROMlib_carbon_cf_try_string_read(&reference, arguments, count, result);
        if (read)
            return read > 0;
        if (ROMlib_cfstring_try_create(&reference, arguments, count, result))
            return 1;
        const int array = ROMlib_cfarray_try_call(&reference, arguments, count, result);
        if (array)
            return array > 0;
        const int dictionary = ROMlib_cfc_try_dictionary_call(&reference, arguments, count, result);
        if (dictionary)
            return dictionary > 0;
    }
    if (count == 1 && arguments) {
        if (result && cfp_try_scalar_query(&reference, arguments[0], result))
            return 1;
        if (!strcmp(name, "CFRetain") && ROMlib_carbon_cf_try_inline_retain(&reference, arguments[0])) {
            if (result)
                *result = arguments[0];
            return 1;
        }
        if (!result && !strcmp(name, "CFRelease")) {
            const int released = ROMlib_carbon_cf_try_release(&reference, arguments[0]);
            if (released)
                return released > 0;
        }
    }
    else if (arguments) {
        if (ROMlib_cfc_try_runtime_allocation(&reference, arguments, count, result))
            return 1;
        const int allocated = ROMlib_carbon_cf_try_system_allocation(&reference, arguments, count, result);
        if (allocated)
            return allocated > 0;
    }
    return ROMlib_carbon_invoke_callback(reference.function, arguments, count, result);
}

int cfp_is_original_callback(const ROMlib_carbon_reference* reference, uint32 procedure, uint32 descriptor,
                             uint32 worker)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (procedure != toc + descriptor)
        return 0;
    const uint32 entry = cfp_read(US_TO_SYN68K(reference->function));
    return cfp_read(procedure) == entry - reference->code_offset + worker && cfp_read(procedure + 4) == toc;
}

int cfp_private(const ROMlib_carbon_reference* reference, uint32 offset, const uint32* arguments, unsigned count,
                uint32* result)
{
    uint32 entry;
    memcpy(&entry, reference->function, 4);
    _Alignas(16) uint32 vector[2] = {CL(CL(entry) - reference->code_offset + offset), CL(US_TO_SYN68K(reference->toc))};
    return ROMlib_carbon_invoke_callback(vector, arguments, count, result);
}

int cfp_native_frame(ROMlib_carbon_frame_entry entry, const uint32_t* args, unsigned count, uint32_t* result)
{
    ROMlib_carbon_ppc_frame request = {0};
    if (count > NELEM(request.words))
        return 0;
    if (count)
        memcpy(request.words, args, count * sizeof *args);
    if (!entry(&request))
        return 0;
    if (result)
        *result = request.words[0];
    return 1;
}

int cfp_import(const ROMlib_carbon_reference* ref, uint32 offset, const char* library,
               const char* name, const uint32* arguments, unsigned count, uint32* result)
{
    const ROMlib_carbon_export* entry = ROMlib_carbon_find_library_export(library, name, 2);
    if (!entry || entry->signature != ROMLIB_CARBON_PPC_FRAME)
        return cfp_private(ref, offset, arguments, count, result);
    /* A native entry may delegate to a saved frame on some inputs. Give it
       a real PowerPC call boundary, including space for spilled arguments. */
    uint32_t callback;
    if (!ROMlib_carbon_native_ppc_callback(name, (ROMlib_carbon_frame_entry)entry->function, &callback))
        return cfp_private(ref, offset, arguments, count, result);
    return cfp_callback(callback, arguments, count, result);
}

int cfp_encode_pascal(const ROMlib_carbon_reference* ref, uint32_t string, Byte text[256], uint32_t* encoding)
{
    _Alignas(8) uint32_t length = 0, script_encoding = CL(UINT32_MAX);
    text[0] = 0;
    const uint32_t args[] = {string, US_TO_SYN68K(text + 1), 255, US_TO_SYN68K(&length),
                             US_TO_SYN68K(&script_encoding)};
    uint32_t status;
    if (!cfp_private(ref, 0xb4380, args, NELEM(args), &status))
        return 0;
    if (!status)
        text[0] = CL(length);
    *encoding = CL(script_encoding);
    return 1;
}

int cfp_collection(const ROMlib_carbon_reference* reference, uint32 offset,
                   enum carbon_collection_operation operation, const uint32* arguments, unsigned count,
                   uint32* result)
{
    ROMlib_carbon_ppc_frame entry = {0};
    if (count > NELEM(entry.words))
        return 0;
    if (operation != collection_new && (!count || !ROMlib_carbon_collection_compatible(arguments[0])))
        return cfp_private(reference, offset, arguments, count, result);
    if (count)
        memcpy(entry.words, arguments, count * sizeof *arguments);
    if (!ROMlib_carbon_collection(operation, &entry))
        return 0;
    if (result)
        *result = entry.words[0];
    return 1;
}

int cfp_get_port(const ROMlib_carbon_reference* reference, uint32 output)
{
    enum { get_port_vector = 0x0fd0, get_port_slot = (get_port_vector - 0xe00) / 4 };
    uint32 procedure;
    if (!cfp_get(get_port_vector, &procedure))
        return 0;
    if (procedure != (uint32)(uintptr_t)toolstuff[get_port_slot].orig)
        return cfp_private(reference, 0xb12f0, &output, 1, NULL);
    HIDDEN_GrafPtr* port = ROMlib_carbon_guest_memory(output, sizeof *port, 1);
    if (!port)
        return 0;
    C_GetPort(port);
    return 1;
}

int cfp_set_port(const ROMlib_carbon_reference* reference, uint32 address)
{
    enum { set_port_vector = 0x0fcc, set_port_slot = (set_port_vector - 0xe00) / 4 };
    uint32 procedure;
    if (!cfp_get(set_port_vector, &procedure))
        return 0;
    if (procedure != (uint32)(uintptr_t)toolstuff[set_port_slot].orig)
        return cfp_private(reference, 0xb12d8, &address, 1, NULL);
    C_SetPort(SYN68K_TO_US_CHECK0(address));
    return 1;
}

uint32 cfp_read(uint32 address)
{
    uint32 value = 0;
    cfp_get(address, &value);
    return value;
}

int cfp_get(uint32 address, uint32* value)
{
    const void* memory = ROMlib_carbon_guest_memory(address, 4, 0);
    if (!memory)
        return 0;
    uint32 encoded;
    memcpy(&encoded, memory, 4);
    *value = CL(encoded);
    return 1;
}

int cfp_write(uint32 address, uint32 value)
{
    void* memory = ROMlib_carbon_guest_memory(address, 4, 1);
    value = CL(value);
    if (!memory)
        return 0;
    memcpy(memory, &value, 4);
    return 1;
}

uint32 cfp_toc(const ROMlib_carbon_reference* reference, unsigned offset)
{
    return cfp_read(US_TO_SYN68K(reference->toc) + offset);
}

void* cfp_handle_data(uint32 handle, uint32* extent, int write_access)
{
    const void* master = handle ? ROMlib_carbon_try_guest_memory(handle, 4, 0) : NULL;
    if (!master)
        return NULL;
    uint32 encoded;
    memcpy(&encoded, master, sizeof encoded);
    const uint32 data = CL(encoded);
    const block_header_t* block =
        data >= HEADER_SIZE ? ROMlib_carbon_try_guest_memory(data - HEADER_SIZE, HEADER_SIZE, 0) : NULL;
    if (!block || USE(block) != REL || PSIZE(block) < HEADER_SIZE + SIZEC(block) || LSIZE(block) > INT32_MAX)
        return NULL;
    *extent = LSIZE(block);
    return ROMlib_carbon_try_guest_memory(data, *extent, write_access);
}

int cfp_move(uint32 destination, uint32 source, uint32 length)
{
    if (!length)
        return 1;
    const void* input = ROMlib_carbon_guest_memory(source, length, 0);
    void* output = ROMlib_carbon_guest_memory(destination, length, 1);
    if (!input || !output)
        return 0;
    memmove(output, input, length);
    return 1;
}

int cfp_clear(uint32 destination, uint32 length)
{
    if (!length)
        return 1;
    void* memory = ROMlib_carbon_guest_memory(destination, length, 1);
    if (!memory)
        return 0;
    memset(memory, 0, length);
    return 1;
}

int cfp_failure(const char* message)
{
    return ROMlib_carbon_report_failure(message);
}

int cfp_callback(uint32 procedure, const uint32* arguments, unsigned count, uint32* result)
{
    return ROMlib_carbon_invoke_callback(SYN68K_TO_US_CHECK0(procedure), arguments, count, result);
}
