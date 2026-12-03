/*+===================================================================
  File:      component_resource_list.h

  Summary:   Collects public resources from matching registered components.

  Classes:   None.

  Functions: Static Component Manager public-resource adapter.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_COMPONENT_RESOURCE_LIST_H
#define ROMAW_CARBON_COMPONENT_RESOURCE_LIST_H

static int carbon_GetComponentPublicResourceList(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t type = call->words[0], description = call->words[3], output = call->words[6];
    if (!type || !output || !ROMlib_carbon_try_guest_memory(output, 4, 1) ||
        (description && !ROMlib_carbon_try_guest_memory(description, 20, 0)))
        return font_result(call, paramErr);

    ROMlib_carbon_reference create, append, dispose, original;
    if (call->words[2] || !ROMlib_carbon_load_reference("QuickTimeLib", "QTNewAtomContainer", &create) ||
        !ROMlib_carbon_load_reference("QuickTimeLib", "QTInsertChildren", &append) ||
        !ROMlib_carbon_load_reference("QuickTimeLib", "QTDisposeAtomContainer", &dispose)) {
        if (ROMlib_carbon_load_reference("InterfaceLib", "GetComponentPublicResourceList", &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        return font_result(call, -4);
    }

    Ptr scratch = NewPtrClear(8);
    if (!scratch)
        return font_result(call, memFullErr);
    const uint32_t container_output = US_TO_SYN68K(scratch);
    const uint32_t resource_output = container_output + 4;
    uint32_t error = 0;
    int dispatched = ROMlib_carbon_invoke_callback(create.function, &container_output, 1, &error);
    const uint32_t container = font_read32((Byte*)scratch);
    OSErr status = (int16_t)error;
    if (dispatched && !status && !container)
        status = memFullErr;
    uint32_t component = 0;

    while (dispatched && !status) {
        ROMlib_carbon_ppc_frame request = *call;
        request.words[0] = component;
        request.words[1] = description;
        dispatched = carbon_component_FindNextComponent(&request);
        component = request.words[0];
        if (!dispatched || !component)
            break;

        font_store32((Byte*)scratch + 4, 0);
        request.words[0] = component;
        request.words[1] = type;
        request.words[2] = (uint16_t)call->words[1];
        request.words[3] = resource_output;
        dispatched = carbon_component_GetComponentPublicResource(&request);
        status = (int16_t)request.words[0];
        const uint32_t callback = call->words[4];
        if (dispatched && status == resNotFound && callback) {
            request = *call;
            request.words[0] = component;
            request.words[1] = type;
            request.words[2] = (uint16_t)call->words[1];
            request.words[3] = call->words[5];
            request.words[4] = resource_output;
            request.words[5] = callback;
            dispatched = carbon_InvokeGetMissingComponentResourceUPP(&request);
            status = (int16_t)request.words[0];
        }
        const uint32_t resource = font_read32((Byte*)scratch + 4);
        if (dispatched && !status && resource) {
            const uint32_t args[] = {container, 0, resource};
            dispatched = ROMlib_carbon_invoke_callback(append.function, args, NELEM(args), &error);
            status = (int16_t)error;
        }
        if (resource && ROMlib_carbon_try_guest_memory(resource, 4, 0))
            DisposHandle((Handle)SYN68K_TO_US(resource));
        if (status == resNotFound)
            status = noErr;
    }

    DisposPtr(scratch);
    if (dispatched && !status && cfp_write(output, container))
        return font_result(call, noErr);
    if (container)
        ROMlib_carbon_invoke_callback(dispose.function, &container, 1, &error);
    return dispatched && font_result(call, status ? status : paramErr);
}

#endif
