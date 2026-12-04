/*+===================================================================
  File:      text_services_companion.h

  Summary:   Native queries of the System 9 Text Services process state.

  Classes:   None.

  Functions: Private TextServices PowerPC frame handlers.

  Origin:    System 9 TextServices fragment and Text Services Manager interfaces.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TEXT_SERVICES_COMPANION_H
#define ROMAW_CARBON_TEXT_SERVICES_COMPANION_H

static int text_services_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                             ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("TextServices", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x179d0 && reference->toc &&
        reference->toc_offset == 0x3d0 && reference->toc_size == 0x380)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int text_services_companion_process(uint32* process)
{
    return cfp_get(0x2b6, process) && *process;
}

static int text_services_companion_globals(uint32 process, uint32* globals)
{
    return cfp_get(process + 0x64, globals) && *globals;
}

static int text_services_companion_process_entry(uint32 globals, uint32 high, uint32 low, uint32* entry)
{
    *entry = 0;
    if (!high && !low)
        return 1;
    uint32 table;
    if (!cfp_get(globals + 2, &table))
        return 0;
    if (!table)
        return 1;
    uint16 allocated, count;
    if (!toolbox_utils_read_half(table, &allocated) || !toolbox_utils_read_half(table + 2, &count))
        return 0;
    if (!allocated)
        return 1;
    for (unsigned index = 0; index < count; ++index) {
        const uint32 address = table + 4 + index * 16;
        uint32 candidate_high, candidate_low;
        if (!cfp_get(address, &candidate_high) || !cfp_get(address + 4, &candidate_low))
            return 0;
        if (candidate_high == high && candidate_low == low) {
            *entry = address;
            return 1;
        }
    }
    return 1;
}

static int text_services_companion_local_document(uint32 record, uint32 globals, bool* local)
{
    uint32 doc_high, doc_low, process_high, process_low;
    if (!cfp_get(record + 0xa, &doc_high) || !cfp_get(record + 0xe, &doc_low) ||
        !cfp_get(globals + 0x1c, &process_high) || !cfp_get(globals + 0x20, &process_low))
        return 0;
    *local = doc_high == process_high && doc_low == process_low;
    return 1;
}

static int carbon_text_services___GetTextServiceLanguage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetTextServiceLanguage", 0xacc8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, globals, script_and_language;
    const uint32 output = call->words[0];
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_get(globals + 6, &script_and_language) || !cfp_write(output, script_and_language))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_text_services___IsProcessTSMAware(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__IsProcessTSMAware", 0xb034, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process;
    uint16 running;
    if (!text_services_companion_process(&process) || !toolbox_utils_read_half(process + 0x128, &running))
        return 0;
    uint32 entry = 0;
    if (running) {
        uint32 globals, high, low;
        if (!text_services_companion_globals(process, &globals) || !cfp_get(call->words[0], &high) ||
            !cfp_get(call->words[0] + 4, &low) || !text_services_companion_process_entry(globals, high, low, &entry))
            return 0;
    }
    call->words[0] = entry != 0;
    return 1;
}

static int carbon_text_services___GetAppActiveTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetAppActiveTSMDocument", 0xb080, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, globals, active;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_get(globals + 0x10, &active))
        return 0;
    uint32 document = active;
    if (active) {
        uint32 record;
        bool local;
        if (!cfp_get(active, &record) || !record || !text_services_companion_local_document(record, globals, &local))
            return 0;
        if (local) {
            if (!cfp_get(globals + 0x14, &document))
                return 0;
            if (document) {
                if (!cfp_get(document, &record) || !record ||
                    !text_services_companion_local_document(record, globals, &local))
                    return 0;
                if (local)
                    document = 0;
            }
        }
    }
    call->words[0] = document;
    return 1;
}

static int carbon_text_services___GetUseInputWindowState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetUseInputWindowState", 0xb134, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process;
    uint16 running;
    if (!text_services_companion_process(&process) || !toolbox_utils_read_half(process + 0x128, &running))
        return 0;

    Byte use_window = 1;
    if (running) {
        uint32 globals;
        if (!text_services_companion_globals(process, &globals))
            return 0;
        if (call->words[0]) {
            uint32 record;
            bool local;
            if (!cfp_get(call->words[0], &record) || !record ||
                !text_services_companion_local_document(record, globals, &local) ||
                (!local && !toolbox_utils_read_byte(record + 0x13, &use_window)))
                return 0;
        }
        else {
            _Alignas(4) uint32 serial[2] = {0};
            Byte input_window;
            const uint32 args[] = {US_TO_SYN68K(serial), US_TO_SYN68K(&input_window)};
            uint32 status;
            if (!cfp_private(&reference, 0x16650, args, 1, NULL) ||
                !cfp_private(&reference, 0xe28, args, NELEM(args), &status))
                return 0;
            if (!status)
                use_window = input_window;
        }
    }
    call->words[0] = use_window;
    return 1;
}

static int carbon_text_services___IsCurrentTSMDocumentUnicode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        text_services_companion_reference("__IsCurrentTSMDocumentUnicode", 0xb530, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 document = 0, status;
    const uint32 argument = US_TO_SYN68K(&document);
    if (!cfp_private(&reference, 0xb204, &argument, 1, &status))
        return 0;
    call->words[0] = 0;
    if (status || !document)
        return 1;

    uint32 record;
    uint16 count;
    if (!cfp_get(CL(document), &record) || !record || !toolbox_utils_read_half(record + 0x5e, &count))
        return 0;
    for (int index = 0; index < (int16_t)count; ++index) {
        uint32 type;
        if (!cfp_get(record + 0x60 + index * sizeof(uint32), &type))
            return 0;
        if (type == TICK("udoc")) {
            call->words[0] = 1;
            break;
        }
    }
    return 1;
}

static int text_services_companion_dead_key_state(ROMlib_carbon_ppc_frame* call, bool write)
{
    ROMlib_carbon_reference reference;
    const char* name = write ? "__SetUCHRDeadKeyState" : "__GetUCHRDeadKeyState";
    const int disposition = text_services_companion_reference(name, write ? 0xb3c8 : 0xb2ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 state = call->words[0];
    uint32 document = 0, status;
    const uint32 argument = US_TO_SYN68K(&document);
    if (!cfp_private(&reference, 0xb204, &argument, 1, &status))
        return 0;
    call->words[0] = write ? status : 0;
    if (status)
        return 1;

    uint32 handle = CL(document);
    if (!handle) {
        uint32 process, globals, process_entry = 0;
        if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals))
            return 0;
        const uint32 args[] = {globals + 0x1c, US_TO_SYN68K(&process_entry)};
        if (!cfp_private(&reference, 0xdbc, args, NELEM(args), &status))
            return 0;
        if (status || !process_entry) {
            call->words[0] = write ? status : 0;
            return 1;
        }
        uint32 document_list;
        if (!cfp_get(CL(process_entry) + 0xc, &document_list))
            return 0;
        if (!document_list)
            return 1;
        if (!cfp_get(document_list + 4, &handle))
            return 0;
        if (!handle)
            return 1;
    }

    uint32 record;
    if (!cfp_get(handle, &record) || !record)
        return 0;
    if (write) {
        call->words[0] = handle;
        return cfp_write(record + 0x7c, state);
    }
    return cfp_get(record + 0x7c, &call->words[0]);
}

static int carbon_text_services___GetUCHRDeadKeyState(ROMlib_carbon_ppc_frame* call)
{
    return text_services_companion_dead_key_state(call, false);
}

static int carbon_text_services___SetUCHRDeadKeyState(ROMlib_carbon_ppc_frame* call)
{
    return text_services_companion_dead_key_state(call, true);
}

#endif
