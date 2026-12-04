/*+===================================================================
  File:      resources_companion.h

  Summary:   System 9 Resources entry adapters and native map operations.

  Classes:   None.

  Functions: Private Resources PowerPC frame handlers.

  Origin:    System 9 Resources fragment, shared ROMAW Resource Manager,
             and the Universal Interfaces Resource Manager declarations.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_RESOURCES_COMPANION_H
#define ROMAW_CARBON_RESOURCES_COMPANION_H

#include "rsys/file.h"
#include "rsys/system_resources.h"

static int resources_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                         ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Resources", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xbbc0 && reference->toc &&
        reference->toc_offset == 0x170 && reference->toc_size == 0x548)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

struct resources_companion_registers {
    uint32 d1;
    uint32 d2;
    uint32 a1;
};

static struct resources_companion_registers resources_companion_registers(void)
{
    return (struct resources_companion_registers){EM_D1, EM_D2, EM_A1};
}

static int resources_companion_restore_registers(struct resources_companion_registers registers)
{
    EM_D1 = registers.d1;
    EM_D2 = registers.d2;
    EM_A1 = registers.a1;
    cpu_state.ccc = cpu_state.ccv = 0;
    cpu_state.ccnz = registers.a1 != 0;
    cpu_state.ccn = (int32_t)registers.a1 < 0;
    return 1;
}

static int resources_companion_complete(struct resources_companion_registers registers)
{
    EM_D0 = (int32_t)(int16_t)CW(ResErr);
    resources_companion_restore_registers(registers);
    return cfp_clear(0xb9e, 1) && cfp_clear(0xb9a, 1);
}

static StringPtr resources_companion_name(uint32 address)
{
    Byte length;
    if (!address || !toolbox_utils_read_byte(address, &length))
        return NULL;
    return ROMlib_carbon_guest_memory(address, length + 1u, 0);
}

static Handle resources_companion_handle(uint32 address)
{
    return address ? ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_Ptr), 0) : NULL;
}

static int resources_companion_map_link(uint32 head, int16_t refnum, uint32* link, uint32* map, uint32* header)
{
    *link = head;
    *header = 0;
    for (unsigned count = 0; count < UINT16_MAX; ++count) {
        if (!cfp_get(*link, map))
            return 0;
        if (!*map)
            return 1;
        uint16 number;
        if (!cfp_get(*map, header) || !*header || !toolbox_utils_read_half(*header + 0x14, &number))
            return 0;
        if ((int16_t)number == refnum)
            return 1;
        *link = *header + 0x10;
    }
    return cfp_failure("Cyclic Resource Manager search path");
}

static int resources_companion_chain(const ROMlib_carbon_reference* reference, int16_t refnum, bool restore,
                                     ROMlib_carbon_ppc_frame* call)
{
    uint32 reference_detached;
    if (!cfp_get(US_TO_SYN68K(reference->toc) + 0x31c, &reference_detached))
        return 0;
    if (reference_detached)
        return ROMlib_carbon_invoke_frame(reference->function, call);

    const INTEGER saved_current = CurMap;
    OSErr status;
    if (!restore)
        status = ROMlib_detach_resource_file(refnum);
    else if (ROMlib_rntohandl(refnum, NULL))
        status = resFNotFound;
    else {
        status = ROMlib_insert_resource_file(refnum, 4);
        CurMap = saved_current;
    }
    call->words[0] = (int32_t)status;
    return 1;
}

static int carbon_resources___UseResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__UseResFile", 0x614, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_UseResFile((int16_t)call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___UpdateResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__UpdateResFile", 0x3fbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_UpdateResFile((int16_t)call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___CloseResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__CloseResFile", 0x4440, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_CloseResFile((int16_t)call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___CountResources(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__CountResources", 0x49c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_CountResources(call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___Count1Resources(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Count1Resources", 0xc94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_Count1Resources(call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___UniqueID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__UniqueID", 0x6278, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_UniqueID(call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___Unique1ID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Unique1ID", 0x6314, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_Unique1ID(call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___CountTypes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__CountTypes", 0x4d14, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_CountTypes();
    return resources_companion_complete(saved);
}

static int carbon_resources___Count1Types(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Count1Types", 0x4e10, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_Count1Types();
    return resources_companion_complete(saved);
}

static int carbon_resources___GetIndResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetIndResource", 0x2f8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_GetIndResource(call->words[0], (int16_t)call->words[1]);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___Get1IndResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Get1IndResource", 0x21fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_Get1IndResource(call->words[0], (int16_t)call->words[1]);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___Get1Resource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Get1Resource", 0x4740, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_Get1Resource(call->words[0], (int16_t)call->words[1]);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___GetResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetResource", 0x44d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t id = call->words[1];
    /* PDEF 0..7 can ask Printing Manager to open the current printer's
       resource file. The real fragment owns that driver interaction. */
    if (call->words[0] == UINT32_C(0x50444546) && id >= 0 && id <= 7)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_GetResource(call->words[0], id);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___RGetResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__RGetResource", 0x4668, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_GetResource(call->words[0], (int16_t)call->words[1]);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___GetNamedResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetNamedResource", 0x47e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[1]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_GetNamedResource(call->words[0], name);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___Get1NamedResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Get1NamedResource", 0x4920, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[1]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle resource = C_Get1NamedResource(call->words[0], name);
    call->words[0] = US_TO_SYN68K_CHECK0(resource);
    return resources_companion_complete(saved);
}

static int carbon_resources___GetIndType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetIndType", 0x4fe4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ResType* output = ROMlib_carbon_guest_memory(call->words[0], sizeof *output, 1);
    if (!output)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_GetIndType(output, (int16_t)call->words[1]);
    return resources_companion_complete(saved);
}

static int carbon_resources___Get1IndType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__Get1IndType", 0x5080, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    ResType* output = ROMlib_carbon_guest_memory(call->words[0], sizeof *output, 1);
    if (!output)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_Get1IndType(output, (int16_t)call->words[1]);
    return resources_companion_complete(saved);
}

static int carbon_resources___DetachResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__DetachResource", 0x548c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_DetachResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___LoadResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__LoadResource", 0x5a3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_LoadResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___ReleaseResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__ReleaseResource", 0x5da4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_ReleaseResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___WriteResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__WriteResource", 0x73e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_WriteResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___ChangedResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__ChangedResource", 0x8120, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_ChangedResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___RemoveResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__RemoveResource", 0x8d08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_RmveResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___GetResAttrs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetResAttrs", 0x55b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_GetResAttrs(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___HomeResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__HomeResFile", 0x5bac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_HomeResFile(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___SizeResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SizeResource", 0x609c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_SizeResource(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___MaxSizeResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__MaxSizeResource", 0x86cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_MaxSizeRsrc(resources_companion_handle(call->words[0]));
    return resources_companion_complete(saved);
}

static int carbon_resources___GetNextFond(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetNextFond", 0x91a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    Handle next = C_GetNextFOND(resources_companion_handle(call->words[0]));
    call->words[0] = US_TO_SYN68K_CHECK0(next);
    return resources_companion_complete(saved);
}

static int carbon_resources___RsrcMapEntry(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__RsrcMapEntry", 0x63b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    const int32_t offset = C_RsrcMapEntry(resources_companion_handle(call->words[0]));
    call->words[0] = ResErr == noErr ? (uint32)offset : UINT32_MAX;
    return resources_companion_complete(saved);
}

static int carbon_resources___GetResFileAttrs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetResFileAttrs", 0x51a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_GetResFileAttrs((int16_t)call->words[0]);
    return resources_companion_complete(saved);
}

static int carbon_resources___SetResFileAttrs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetResFileAttrs", 0x52c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_SetResFileAttrs((int16_t)call->words[0], (int16_t)call->words[1]);
    return resources_companion_complete(saved);
}

static int carbon_resources___SetResAttrs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetResAttrs", 0x5880, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_SetResAttrs(resources_companion_handle(call->words[0]), (int16_t)call->words[1]);
    return resources_companion_complete(saved);
}

static int carbon_resources___SetResourceSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetResourceSize", 0xa9f8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_SetResourceSize(resources_companion_handle(call->words[0]), (int32_t)call->words[1]);
    return resources_companion_complete(saved);
}

static int carbon_resources___ReadPartialResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__ReadPartialResource", 0x5ee0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32_t count = call->words[3];
    Ptr buffer = count > 0 ? ROMlib_carbon_guest_memory(call->words[2], count, 1) : NULL;
    if (count > 0 && !buffer)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_ReadPartialResource(resources_companion_handle(call->words[0]), (int32_t)call->words[1], buffer, count);
    return resources_companion_complete(saved);
}

static int carbon_resources___WritePartialResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__WritePartialResource", 0x8778, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32_t count = call->words[3];
    Ptr buffer = count > 0 ? ROMlib_carbon_guest_memory(call->words[2], count, 0) : NULL;
    if (count > 0 && !buffer)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_WritePartialResource(resources_companion_handle(call->words[0]), (int32_t)call->words[1], buffer, count);
    return resources_companion_complete(saved);
}

static int carbon_resources___GetResInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetResInfo", 0x2558, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 id_address = call->words[1], type_address = call->words[2], name_address = call->words[3];
    _Alignas(8) INTEGER id = 0;
    _Alignas(8) ResType type = 0;
    Str255 name = {0};
    const struct resources_companion_registers saved = resources_companion_registers();
    C_GetResInfo(resources_companion_handle(call->words[0]), &id, &type, name);
    const bool has_result = ResErr == noErr;
    if (!resources_companion_complete(saved))
        return 0;
    if (!has_result)
        return 1;
    return (!id_address || toolbox_utils_write_half(id_address, CW(id))) &&
           (!type_address || cfp_write(type_address, CL(type))) &&
           (!name_address || cfp_move(name_address, US_TO_SYN68K(name), name[0] + 1));
}

static int carbon_resources___OpenResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__OpenResFile", 0x6e28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[0]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_OpenResFile(name);
    return resources_companion_complete(saved);
}

static int carbon_resources___OpenRFPerm(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__OpenRFPerm", 0x6f34, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[0]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = (int32_t)C_OpenRFPerm(name, (int16_t)call->words[1], (Byte)call->words[2]);
    return resources_companion_complete(saved);
}

static int carbon_resources___HOpenResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__HOpenResFile", 0x6fe4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[2]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] =
        (int32_t)C_HOpenResFile((int16_t)call->words[0], (int32_t)call->words[1], name, (int8_t)call->words[3]);
    return resources_companion_complete(saved);
}

static int carbon_resources___CreateResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__CreateResFile", 0x7258, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[0]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_CreateResFile(name);
    return resources_companion_complete(saved);
}

static int carbon_resources___HCreateResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__HCreateResFile", 0x72f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[2]);
    if (!name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_HCreateResFile((int16_t)call->words[0], (int32_t)call->words[1], name);
    return resources_companion_complete(saved);
}

static int carbon_resources___AddResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__AddResource", 0x7cb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[3]);
    if (call->words[3] && !name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    Str255 empty = {0};
    C_AddResource(resources_companion_handle(call->words[0]), call->words[1], (int16_t)call->words[2],
                  name ? name : empty);
    return resources_companion_complete(saved);
}

static int carbon_resources___SetResInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetResInfo", 0x8560, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    StringPtr name = resources_companion_name(call->words[2]);
    if (call->words[2] && !name)
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    C_SetResInfo(resources_companion_handle(call->words[0]), (int16_t)call->words[1], name);
    return resources_companion_complete(saved);
}

static int carbon_resources___CurResFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__CurResFile", 0x4ae0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint16 value;
    if (!cfp_clear(0xb9e, 1) || !cfp_clear(0xb9a, 1) || !toolbox_utils_read_half(0xa5a, &value))
        return 0;
    call->words[0] = (int32_t)(int16_t)value;
    return 1;
}

static int carbon_resources___ResError(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__ResError", 0x8d98, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint16 value;
    if (!cfp_clear(0xb9e, 1) || !cfp_clear(0xb9a, 1) || !toolbox_utils_read_half(0xa60, &value))
        return 0;
    call->words[0] = (int32_t)(int16_t)value;
    return 1;
}

static int carbon_resources___SetResLoad(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetResLoad", 0x8764, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* enabled = ROMlib_carbon_guest_memory(0xa5e, 1, 1);
    if (!enabled)
        return 0;
    *enabled = (Byte)call->words[0];
    return 1;
}

static int carbon_resources___GetMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetMap", 0x4a64, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t refnum = call->words[0];
    uint16 system;
    if (!toolbox_utils_read_half(0xa58, &system))
        return 0;
    uint32 link, map, header;
    if (!resources_companion_map_link(0xa50, refnum ? refnum : (int16_t)system, &link, &map, &header))
        return 0;
    if (!map && !toolbox_utils_write_half(0xa60, resFNotFound))
        return 0;
    uint16 error;
    if (!toolbox_utils_read_half(0xa60, &error))
        return 0;
    const uint32 register_args[] = {0, (int32_t)(int16_t)error};
    if (!cfp_private(&reference, 0xb654, register_args, NELEM(register_args), NULL))
        return 0;
    call->words[0] = map;
    return 1;
}

static int carbon_resources_RMRemoveResFileFromSearchPath(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("RMRemoveResFileFromSearchPath", 0xaf9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return resources_companion_chain(&reference, call->words[0], false, call);
}

static int carbon_resources_RMAddResFileToSearchPath(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("RMAddResFileToSearchPath", 0xb03c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return resources_companion_chain(&reference, call->words[0], true, call);
}

struct resources_companion_open_file {
    int16_t reference;
    int16_t permission;
    Byte in_chain;
    OSErr error;
};

static int resources_companion_output_half(uint32 output, uint16 value)
{
    return !output || toolbox_utils_write_half(output, value);
}

static int resources_companion_match_file(const FSSpec* path, struct resources_companion_open_file* result)
{
    result->reference = -1;
    result->permission = 0;
    result->in_chain = 0;
    FSSpec normalized;
    result->error = FSMakeFSSpec(CW(path->vRefNum), CL(path->parID), (StringPtr)path->name, &normalized);
    if (result->error)
        return 1;
    INTEGER reference;
    if (!ROMlib_resource_file_already_open(&normalized, &result->in_chain, &reference)) {
        result->error = eofErr;
        return 1;
    }
    result->reference = CW(reference);
    OSErr error;
    const fcbrec* fcb = PRNTOFPERR(result->reference, &error);
    if (error)
        return 0;
    result->permission = fcb->fcflags & fcwriteperm ? fsRdWrPerm : fsRdPerm;
    return 1;
}

static int resources_companion_write_match(const struct resources_companion_open_file* result, uint32 chain,
                                           uint32 reference, uint32 permission)
{
    Byte* in_chain = chain ? ROMlib_carbon_guest_memory(chain, 1, 1) : NULL;
    if (chain && !in_chain)
        return 0;
    if (in_chain)
        *in_chain = result->in_chain;
    return resources_companion_output_half(reference, result->reference) &&
           resources_companion_output_half(permission, result->permission);
}

static int resources_companion_attribute_byte(uint32 map, Byte** attributes)
{
    uint32 record;
    *attributes = NULL;
    if (!map)
        return 1;
    if (!cfp_get(map, &record))
        return 0;
    if (record)
        *attributes = ROMlib_carbon_guest_memory(record + 0x17, 1, 1);
    return *attributes != NULL;
}

static int carbon_resources___GetOverrideMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetOverrideMap", 0xec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 current = call->words[0];
    const struct resources_companion_registers saved = resources_companion_registers();
    uint32 map, first = 0;
    if (!cfp_get(0xa50, &map))
        return 0;
    for (unsigned count = 0; map && count < UINT16_MAX; ++count) {
        if (map == current) {
            call->words[0] = first ? first : map;
            ResErr = CWC(noErr);
            return resources_companion_restore_registers(saved);
        }
        const uint32 candidate = map;
        uint32 header;
        Byte attributes;
        if (!cfp_get(map, &header) || !toolbox_utils_read_byte(header + 0x17, &attributes) ||
            !cfp_get(header + 0x10, &map))
            return 0;
        if (!(attributes & 2))
            first = 0;
        else if (!first)
            first = candidate;
    }
    call->words[0] = 0;
    ResErr = CWC(resFNotFound);
    return resources_companion_restore_registers(saved);
}

static int carbon_resources___SetScanOverride(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetScanOverride", 0x8dac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const struct resources_companion_registers saved = resources_companion_registers();
    uint32 process;
    if (!cfp_get(0x2b6, &process) || !process || !toolbox_utils_write_half(process + 0x1da, (Byte)call->words[0]))
        return 0;
    ResErr = CWC(noErr);
    return resources_companion_restore_registers(saved);
}

static int carbon_resources___GetOverrideAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetOverrideAttributes", 0x8ec4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* attributes;
    if (!resources_companion_attribute_byte(call->words[0], &attributes))
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    call->words[0] = attributes ? *attributes & 0x3e : 0;
    ROMlib_setreserr(attributes ? noErr : nilHandleErr);
    return resources_companion_complete(saved);
}

static int carbon_resources___SetOverrideAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__SetOverrideAttributes", 0x8fe0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* attributes;
    if (!resources_companion_attribute_byte(call->words[0], &attributes))
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    if (attributes) {
        *attributes = (*attributes & 1) | (Byte)call->words[1];
        ROMlib_invalar();
    }
    ROMlib_setreserr(attributes ? noErr : nilHandleErr);
    return resources_companion_complete(saved);
}

static int carbon_resources___InsertOverrideMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__InsertOverrideMap", 0x9450, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 inserted = call->words[0], before = call->words[1];
    uint32 first, second;
    uint16 resource, target;
    if (!inserted || !before)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_get(inserted, &first) || !cfp_get(before, &second) || !toolbox_utils_read_half(first + 0x14, &resource) ||
        !toolbox_utils_read_half(second + 0x14, &target))
        return 0;
    const struct resources_companion_registers saved = resources_companion_registers();
    ROMlib_setreserr(ROMlib_insert_override_file(resource, target));
    return resources_companion_complete(saved);
}

static int carbon_resources___GetResFileRefNum(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__GetResFileRefNum", 0xb30c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* arguments = call->words;
    const struct resources_companion_registers saved = resources_companion_registers();
    StringPtr name = resources_companion_name(arguments[2]);
    if (!name || !name[0] || name[0] > sizeof(((FSSpec*)0)->name) - 1) {
        ROMlib_setreserr(paramErr);
        return resources_companion_complete(saved);
    }
    FSSpec path = {.vRefNum = CW(arguments[0]), .parID = CL(arguments[1])};
    memcpy(path.name, name, name[0] + 1);
    struct resources_companion_open_file result;
    if (!resources_companion_match_file(&path, &result))
        return 0;
    ROMlib_setreserr(result.error);
    return resources_companion_complete(saved) &&
           resources_companion_write_match(&result, arguments[4], arguments[3], arguments[5]);
}

static int carbon_resources___FSpGetResFileRefNum(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__FSpGetResFileRefNum", 0xb3b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* arguments = call->words;
    const struct resources_companion_registers saved = resources_companion_registers();
    const FSSpec* path = arguments[0] ? ROMlib_carbon_guest_memory(arguments[0], sizeof *path, 0) : NULL;
    if (!path || path->name[0] >= sizeof path->name) {
        ROMlib_setreserr(paramErr);
        return resources_companion_complete(saved);
    }
    struct resources_companion_open_file result;
    if (!resources_companion_match_file(path, &result))
        return 0;
    ROMlib_setreserr(result.error);
    return resources_companion_complete(saved) &&
           resources_companion_write_match(&result, arguments[2], arguments[1], arguments[3]);
}

static int carbon_resources___FSpResourceFileAlreadyOpen(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__FSpResourceFileAlreadyOpen", 0xb440, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 spec = call->words[0], chain = call->words[1], refnum = call->words[2];
    const struct resources_companion_registers saved = resources_companion_registers();
    const FSSpec* path = spec ? ROMlib_carbon_guest_memory(spec, sizeof *path, 0) : NULL;
    call->words[0] = 0;
    if (!path || path->name[0] >= sizeof path->name) {
        ROMlib_setreserr(paramErr);
        return resources_companion_complete(saved);
    }
    struct resources_companion_open_file result;
    if (!resources_companion_match_file(path, &result))
        return 0;
    ROMlib_setreserr(result.error);
    call->words[0] = !result.error && result.reference != -1;
    return resources_companion_complete(saved) &&
           resources_companion_write_match(&result, chain, result.error ? 0 : refnum, 0);
}

static int carbon_resources___IsThisASystemResourceMap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__IsThisASystemResourceMap", 0xe28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 map = call->words[0];
    OSErr error = map ? noErr : resFNotFound;
    uint32 rom_map;
    if (!cfp_get(0xb06, &rom_map))
        return 0;
    bool system_map = map && map == rom_map;
    if (map && !system_map) {
        uint32 header;
        uint16 refnum;
        if (!cfp_get(map, &header) || !header || !toolbox_utils_read_half(header + 0x14, &refnum))
            return 0;
        OSErr fcb_error;
        const fcbrec* file = PRNTOFPERR((int16_t)refnum, &fcb_error);
        system_map = !fcb_error && CL(file->fdfnum) == 1;
    }
    ResErr = CW(error);
    EM_D0 = error;
    cpu_state.ccc = cpu_state.ccv = 0;
    cpu_state.ccnz = error != 0;
    cpu_state.ccn = error < 0;
    call->words[0] = system_map;
    return 1;
}

static OSErr resources_companion_read_fork(resmaphand map, const resref* entry, uint32 buffer, uint32 size_address)
{
    const INTEGER refnum = Hx(map, resfn);
    const uint32 resource_offset = ((uint32)entry->doff[0] << 16) | ((uint32)entry->doff[1] << 8) | entry->doff[2];
    const uint32 data_offset = Hx(map, rh.rdatoff);
    if (data_offset > INT32_MAX - resource_offset - sizeof(uint32))
        return inputOutOfBounds;

    LONGINT file_position;
    OSErr error = GetFPos(refnum, &file_position);
    if (error)
        return error;
    error = SetFPos(refnum, fsFromStart, data_offset + resource_offset);
    uint32 disk_size = 0;
    LONGINT count = sizeof disk_size;
    if (!error)
        error = FSRead(refnum, &count, (Ptr)&disk_size);
    if (!error && ResLoad == 1) {
        const uint32 size = CL(disk_size);
        uint32 capacity = size;
        if (buffer && size_address && !cfp_get(size_address, &capacity))
            error = paramErr;
        if (!error && buffer) {
            const uint32 bytes = MIN(size, capacity);
            if (bytes > INT32_MAX)
                error = inputOutOfBounds;
            else if (bytes) {
                Ptr data = ROMlib_carbon_guest_memory(buffer, bytes, 1);
                count = bytes;
                error = data ? FSRead(refnum, &count, data) : paramErr;
            }
        }
        if (!error && size_address && capacity >= size && !cfp_write(size_address, size))
            error = paramErr;
    }
    const OSErr restored = SetFPos(refnum, fsFromStart, file_position);
    return error ? error : restored;
}

static int carbon_resources___ReadResourceInto(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = resources_companion_reference("__ReadResourceInto", 0xaec0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    enum { buffersTooSmall = -210 };

    const ResType type = call->words[0];
    const int16_t id = call->words[1];
    const uint32 buffer = call->words[2], size_address = call->words[3];
    if (!type || !id) {
        call->words[0] = (int32_t)paramErr;
        return 1;
    }

    uint32 process;
    uint16 scan_overrides;
    if (!cfp_get(0x2b6, &process) || (process && !toolbox_utils_read_half(process + 0x1da, &scan_overrides)))
        return 0;
    if (process && scan_overrides)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const struct resources_companion_registers saved = resources_companion_registers();
    resmaphand map;
    resref* entry;
    OSErr error = ROMlib_typidtop(type, id, &map, &entry);
    if (!error) {
        const Handle resource = PPR(entry->rhand);
        if (!resource || !STARH(resource))
            error = resources_companion_read_fork(map, entry, buffer, size_address);
        else {
            const uint32 size = GetHandleSize(resource);
            uint32 capacity = size;
            if (buffer && size_address && !cfp_get(size_address, &capacity))
                return 0;
            const uint32 bytes = MIN(size, capacity);
            if (buffer && bytes) {
                Ptr data = ROMlib_carbon_guest_memory(buffer, bytes, 1);
                if (!data)
                    return 0;
                memmove(data, STARH(resource), bytes);
            }
            if (capacity < size)
                error = buffersTooSmall;
            else if (size_address && !cfp_write(size_address, size))
                return 0;
        }
    }
    ROMlib_setreserr(error);
    call->words[0] = (int32_t)error;
    return resources_companion_complete(saved);
}

#endif
