/*+===================================================================
  File:      dialogs_companion.h

  Summary:   Native System 9 MacDialogsLib companion entry bodies.

  Classes:   None.

  Functions: Private MacDialogsLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 MacDialogsLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DIALOGS_COMPANION_H
#define ROMAW_CARBON_DIALOGS_COMPANION_H

static int dialogs_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MacDialogsLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0xe068 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0x1024)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_dialogs_GetPreferredSystemAlertStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dialogs_companion_reference("GetPreferredSystemAlertStyle", 0x10b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 style;
    if (!cfp_get(toc + 0x4d4, &style) || !cfp_write(call->words[0], style))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_dialogs_SetPreferredSystemAlertStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dialogs_companion_reference("SetPreferredSystemAlertStyle", 0x10e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc), style = call->words[0];
    uint32 preference, status = 0;
    if (!cfp_get(toc + 0x4cc, &preference))
        return 0;
    if (preference == UINT32_MAX) {
        _Alignas(4) uint32 result = 0;
        const uint32 create[] = {19, toc + 0x4d0, 0x74626f78, toc + 0x1000, US_TO_SYN68K(&result)};
        if (!cfp_private(&reference, 0xdd84, create, NELEM(create), &status))
            return 0;
        if (!status) {
            preference = CL(result);
            if (!cfp_write(toc + 0x4cc, preference))
                return 0;
        }
    }
    _Alignas(4) uint32 encoded = CL(style);
    const uint32 set[] = {preference, 0x64736173, 0, 4, US_TO_SYN68K(&encoded)};
    if ((!status && !cfp_private(&reference, 0xdd9c, set, NELEM(set), NULL)) || !cfp_write(toc + 0x4d4, style))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_dialogs_RemoveSystemAlert(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dialogs_companion_reference("RemoveSystemAlert", 0x1aac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 dialog = call->words[0];
    call->words[0] = (uint32)paramErr;
    if (!dialog)
        return 1;
    _Alignas(4) uint32 result = 0;
    const uint32 lookup[] = {dialog, 0x64736170, 4, 0, US_TO_SYN68K(&result)};
    uint32 status;
    if (!cfp_private(&reference, 0xc74c, lookup, NELEM(lookup), &status))
        return 0;
    if (status)
        return 1;

    const uint32 record = CL(result);
    uint32 callback;
    if (!cfp_get(record + 0x1c, &callback))
        return 0;
    if (callback) {
        uint32 context;
        if (!cfp_get(record + 0x20, &context))
            return 0;
        const uint32 notify[] = {callback, 0xfc0, 0x636c6f73, 0, context}; /* 'clos' */
        if (!cfp_private(&reference, 0xce3c, notify, NELEM(notify), NULL))
            return 0;
    }
    if (!cfp_private(&reference, 0x19c8, &record, 1, NULL))
        return 0;
    const uint32 slots[] = {record + 0x38, record + 0x34};
    for (unsigned index = 0; index < NELEM(slots); ++index) {
        uint32 pointer;
        if (!cfp_get(slots[index], &pointer) || (pointer && !cfp_private(&reference, 0xdde4, &slots[index], 1, NULL)))
            return 0;
    }
    const uint32 result_slot = US_TO_SYN68K(&result);
    if (!cfp_private(&reference, 0xdde4, &result_slot, 1, NULL) || !cfp_private(&reference, 0xd6c4, &dialog, 1, NULL))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_dialogs_AppendDialogItemList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = dialogs_companion_reference("AppendDialogItemList", 0x594c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 trap_word = 0xaa68;
    uint32 procedure;
    if (!cfp_private(&reference, 0xe03c, &trap_word, 1, &procedure))
        return 0;
    const uint32 invoke[] = {procedure,
                             0x2ba8,
                             0x412,
                             call->words[0],
                             (uint32)(int32)(int16)call->words[1],
                             (uint32)(int32)(int16)call->words[2]};
    if (!cfp_private(&reference, 0xce3c, invoke, NELEM(invoke), &call->words[0]))
        return 0;
    call->words[0] = (uint32)(int32)(int16)call->words[0];
    return 1;
}

#endif
