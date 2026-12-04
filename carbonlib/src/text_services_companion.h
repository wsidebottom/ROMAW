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

static int carbon_text_services___GetDefaultInputMethodInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetDefaultInputMethodInfo", 0xb4b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, globals, handle, table;
    uint16 count;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_get(globals + 0x74, &handle) || !handle || !cfp_get(handle, &table) || !table ||
        !toolbox_utils_read_half(table + 2, &count))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 result[2] = {0, 0};
    const uint32 script = (uint16)call->words[0];
    for (unsigned index = 0; index < count; ++index) {
        const uint32 slot = table + 4 + index * 12;
        const Byte* record = ROMlib_carbon_try_guest_memory(slot, 12, 0);
        if (!record)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (record[0] && (((uint32)record[2] << 8) | record[3]) == script) {
            // A populated record can still lack a default input method.
            if (record[4] || record[5] || record[6] || record[7])
                memcpy(result, record + 4, sizeof(result));
            break;
        }
    }
    void* component = ROMlib_carbon_guest_memory(call->words[1], sizeof(uint32), 1);
    void* instance = ROMlib_carbon_guest_memory(call->words[2], sizeof(uint32), 1);
    if (!component || !instance)
        return 0;
    memcpy(component, result, sizeof(uint32));
    memcpy(instance, result + 1, sizeof(uint32));
    call->words[0] = result[0] != 0;
    return 1;
}

static int text_services_companion_enter_float_layer(const ROMlib_carbon_reference* reference, uint32* error,
                                                     uint32* previous)
{
    _Alignas(8) uint32 layer = 0;
    const uint32 address = US_TO_SYN68K(&layer);
    if (!cfp_private(reference, 0x16968, &address, 1, error))
        return 0;
    if (*error)
        return 1;
    const uint32 layer_word = CL(layer);
    return cfp_private(reference, 0x16998, &layer_word, 1, previous);
}

static int carbon_text_services___CloseServiceWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__CloseServiceWindow", 0xb7ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0];
    uint16 kind = 0;
    if (window && !toolbox_utils_read_half(window + 0x6c, &kind))
        return 0;
    if (kind != 6 && kind != 7) {
        call->words[0] = (int32)paramErr;
        return 1;
    }
    uint32 error, previous;
    if (!text_services_companion_enter_float_layer(&reference, &error, &previous))
        return 0;
    if (!error) {
        const int closed = cfp_private(&reference, 0x169e0, &window, 1, NULL);
        const int restored = cfp_private(&reference, 0x169c8, &previous, 1, NULL);
        if (!closed || !restored)
            return 0;
    }
    call->words[0] = error;
    return 1;
}

static int carbon_text_services___GetFrontServiceWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetFrontServiceWindow", 0xb854, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!cfp_write(output, 0))
        return 0;
    uint32 error, previous;
    if (!text_services_companion_enter_float_layer(&reference, &error, &previous))
        return 0;
    if (!error) {
        uint32 window;
        const int found = cfp_private(&reference, 0x169f8, NULL, 0, &window);
        const int restored = cfp_private(&reference, 0x169c8, &previous, 1, NULL);
        if (!found || !restored || !cfp_write(output, window))
            return 0;
    }
    call->words[0] = error;
    return 1;
}

static int carbon_text_services___FindServiceWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__FindServiceWindow", 0xb8c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 arguments[] = {call->words[0], call->words[1]};
    uint32 window_list;
    if (!cfp_get(0xa1c, &window_list) || !cfp_write(arguments[1], 0))
        return 0;
    uint32 part = 0;
    if (window_list) {
        uint32 error, previous;
        if (!text_services_companion_enter_float_layer(&reference, &error, &previous))
            return 0;
        if (!error) {
            uint32 flags;
            const int saved = cfp_private(&reference, 0x167a0, &window_list, 1, &flags);
            const int found = saved && cfp_private(&reference, 0x16a28, arguments, NELEM(arguments), &part);
            int restored_flags = 0;
            if (saved) {
                const uint32 restore[] = {window_list, flags};
                restored_flags = cfp_private(&reference, 0x167b8, restore, NELEM(restore), NULL);
            }
            const int restored_layer = cfp_private(&reference, 0x169c8, &previous, 1, NULL);
            if (!found || !restored_flags || !restored_layer)
                return 0;
        }
    }
    call->words[0] = part;
    return 1;
}

static int text_services_companion_new_service_window(ROMlib_carbon_ppc_frame* call, const char* name, uint32 code,
                                                      uint32 constructor)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference(name, code, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 output_address;
    if (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &output_address))
        return 0;
    void* output = ROMlib_carbon_guest_memory(output_address, sizeof(uint32), 1);
    if (!output)
        return 0;

    _Alignas(8) uint32 layer = 0;
    const uint32 layer_address = US_TO_SYN68K(&layer);
    uint32 error;
    if (!cfp_private(&reference, 0x16968, &layer_address, 1, &error))
        return 0;
    uint32 window = 0;
    if (!error) {
        uint32 system_zone, previous_zone;
        if (!cfp_private(&reference, 0x16980, NULL, 0, &system_zone) ||
            !cfp_private(&reference, 0x82b8, &system_zone, 1, &previous_zone))
            return 0;

        const uint32 raw_layer = CL(layer);
        uint32 previous_layer;
        const int layer_swapped = cfp_private(&reference, 0x16998, &raw_layer, 1, &previous_layer);
        int created = 0;
        int restored_layer = 0;
        if (layer_swapped) {
            uint32 arguments[NELEM(call->words)];
            memcpy(arguments, call->words, sizeof(arguments));
            arguments[3] = (Byte)arguments[3];
            arguments[4] = (int32)(int16)arguments[4];
            arguments[6] = (Byte)arguments[6];
            created = cfp_private(&reference, constructor, arguments, NELEM(arguments), &window);
            if (created && window) {
                const bool input_window = arguments[7] == 2;
                const uint16 kind = CW(input_window ? 6 : 7);
                void* kind_word = ROMlib_carbon_guest_memory(window + 0x6c, sizeof(kind), 1);
                created = kind_word && cfp_write(window + 0x98, input_window ? 0 : arguments[7]);
                if (created)
                    memcpy(kind_word, &kind, sizeof(kind));
            }
            else if (created) {
                created = cfp_private(&reference, 0x165d8, NULL, 0, &error);
            }
            restored_layer = cfp_private(&reference, 0x169c8, &previous_layer, 1, NULL);
        }
        const int restored_zone = cfp_private(&reference, 0x82b8, &previous_zone, 1, NULL);
        if (!created || !restored_layer || !restored_zone)
            return 0;
    }
    const uint32 raw_window = CL(window);
    memcpy(output, &raw_window, sizeof(raw_window));
    call->words[0] = error;
    return 1;
}

static int carbon_text_services___NewServiceWindow(ROMlib_carbon_ppc_frame* call)
{
    return text_services_companion_new_service_window(call, "__NewServiceWindow", 0xb584, 0x169b0);
}

static int carbon_text_services___NewCServiceWindow(ROMlib_carbon_ppc_frame* call)
{
    return text_services_companion_new_service_window(call, "__NewCServiceWindow", 0xb698, 0x16a40);
}

static int text_services_result(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static int carbon_text_services_TSMRegisterSMNotification(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = text_services_companion_reference("TSMRegisterSMNotification", 0xa9a4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    return cfp_write(US_TO_SYN68K(ref.toc) + 0x220, call->words[0]);
}

static int text_services_suspend_script(const ROMlib_carbon_reference* ref, uint32* document)
{
    uint32 saved = 0, suspended;
    const uint32 output = US_TO_SYN68K(&saved);
    if (!cfp_private(ref, 0x9de4, &output, 1, &suspended))
        return 0;
    *document = suspended ? CL(saved) : 0;
    return 1;
}

static int text_services_restore_script(uint32 document)
{
    uint32 record;
    return !document || (cfp_get(document, &record) && record && toolbox_utils_write_half(record + 0x18, UINT16_MAX));
}

static int carbon_text_services___SetDefaultInputMethod(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = text_services_companion_reference("__SetDefaultInputMethod", 0xa480, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 method[] = {call->words[0], call->words[1], 0};
    uint32 document, status;
    if (!text_services_suspend_script(&ref, &document))
        return 0;
    const bool changed = cfp_private(&ref, 0xa0b8, method, NELEM(method), &status);
    if (!text_services_restore_script(document) || !changed)
        return 0;
    if (!status) {
        uint16 script;
        uint32 active;
        if (!toolbox_utils_read_half(method[1], &script))
            return 0;
        const uint32 script_code = (int16)script;
        if (!cfp_private(&ref, 0x676c, &script_code, 1, &active) ||
            (active && !cfp_private(&ref, 0x9c70, &script_code, 1, NULL)))
            return 0;
    }
    return text_services_result(call, status);
}

static int carbon_text_services___SetTextServiceLanguage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = text_services_companion_reference("__SetTextServiceLanguage", 0xabf8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 selection = call->words[0];
    if (!selection || !ROMlib_carbon_guest_memory(selection, 4, 0))
        return text_services_result(call, paramErr);
    uint32 globals = 0;
    uint16 old_script = 0, script;
    uint32 process, services, document, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &services))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const uint32 prepare_args[] = {US_TO_SYN68K(&globals), US_TO_SYN68K(&old_script), services};
    if (!cfp_private(&ref, 0xa9b0, prepare_args, NELEM(prepare_args), NULL) ||
        !text_services_suspend_script(&ref, &document))
        return 0;
    const bool changed = cfp_private(&ref, 0x9e4c, &selection, 1, &status);
    if (!text_services_restore_script(document) || !changed || !toolbox_utils_read_half(selection, &script))
        return 0;

    const uint32 script_code = (int16)script;
    if (!status) {
        uint32 active;
        if (!cfp_private(&ref, 0x676c, &script_code, 1, &active) ||
            (active && !cfp_private(&ref, 0xab74, NULL, 0, NULL)))
            return 0;
    }
    if (script != CW(old_script)) {
        Byte* cursor_flags = ROMlib_carbon_guest_memory(CL(globals) + 0x5e, 1, 1);
        if (!cursor_flags)
            return 0;
        *cursor_flags &= (Byte)~3;
    }
    return text_services_result(call, status);
}

static int carbon_text_services___GetDefaultInputMethod(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = text_services_companion_reference("__GetDefaultInputMethod", 0xa524, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], language = call->words[1];
    if (!output || !language || !ROMlib_carbon_guest_memory(output, 4, 1))
        return text_services_result(call, paramErr);
    uint32 invalid;
    uint16 script;
    if (!cfp_private(&ref, 0x6d60, &language, 1, &invalid))
        return 0;
    if (invalid)
        return text_services_result(call, paramErr);
    if (!toolbox_utils_read_half(language, &script))
        return 0;
    const uint32 script_code = (int16)script;
    uint32 cached, component;
    if (!cfp_private(&ref, 0x569c, &script_code, 1, &cached))
        return 0;
    if (cached)
        return cfp_private(&ref, 0x59e4, &script_code, 1, &component) && cfp_write(output, component) &&
               text_services_result(call, noErr);

    _Alignas(8) uint32 description[5] = {0};
    const uint32 address = US_TO_SYN68K(description);
    const uint32 lookup[] = {address, language};
    uint32 missing;
    if (!cfp_private(&ref, 0x93cc, lookup, NELEM(lookup), &missing))
        return 0;
    const uint32 find[] = {0, address};
    if (!missing) {
        if (description[0] == CL(TICK("????")) && description[1] == CL(TICK("????")))
            return cfp_write(output, 0) && text_services_result(call, -2524);
        description[4] = CL(0x7fff);
        if (!cfp_private(&ref, 0x16818, find, NELEM(find), &component) || !cfp_write(output, component))
            return 0;
        if (component) {
            const uint32 cache[] = {script_code, component};
            return cfp_private(&ref, 0x5984, cache, NELEM(cache), NULL) && cfp_private(&ref, 0x5ad4, NULL, 0, NULL) &&
                   text_services_result(call, noErr);
        }
    }

    uint32 flags;
    if (!cfp_private(&ref, 0x959c, &language, 1, &flags))
        return 0;
    description[0] = CL(TICK("tsvc"));
    description[1] = CL(TICK("inpm"));
    description[2] = 0;
    description[3] = CL(flags);
    description[4] = CL(0x7fff);
    if (!cfp_private(&ref, 0x16818, find, NELEM(find), &component) || !cfp_write(output, component))
        return 0;
    if (!component)
        return text_services_result(call, -2501);
    const uint32 install[] = {component, language};
    return cfp_private(&ref, 0x98e0, install, NELEM(install), &call->words[0]);
}

static int carbon_text_services___TSMSetCursor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = text_services_companion_reference("__TSMSetCursor", 0x47a4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 point = call->words[0];
    uint32 process, globals, handle, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_private(&ref, 0x7090, &point, 1, NULL) || !cfp_get(globals + 0x10, &handle) ||
        !cfp_private(&ref, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status || !handle)
        return text_services_result(call, 0);

    uint32 record;
    Byte active;
    uint16 script;
    if (!cfp_get(handle, &record) || !record || !toolbox_utils_read_byte(record + 0x12, &active) ||
        !toolbox_utils_read_half(globals + 6, &script))
        return 0;
    if (!active)
        return text_services_result(call, 0);
    const uint32 owner[] = {(int16)script, record + 0xa};
    if (!cfp_private(&ref, 0x88d4, owner, NELEM(owner), &status))
        return 0;
    if (status) {
        const uint32 service[] = {(int16)script, record};
        uint32 component;
        if (!cfp_private(&ref, 0x5fe8, service, NELEM(service), &component))
            return 0;
        if (component) {
            Byte* flags = ROMlib_carbon_guest_memory(globals + 0x5e, 1, 1);
            if (!flags || !cfp_private(&ref, 0x16758, NULL, 0, NULL))
                return 0;
            *flags &= (Byte)~1;
            const uint32 cursor[] = {component, point};
            const bool dispatched = cfp_private(&ref, 0x167d0, cursor, NELEM(cursor), &status);
            if (dispatched)
                *flags = (*flags & (Byte)~1) | (status != 0);
            if (!cfp_private(&ref, 0x16788, NULL, 0, NULL) || !dispatched)
                return 0;
            if (status)
                return text_services_result(call, 1);
        }
    }
    uint32 old_state;
    if (!cfp_private(&ref, 0x167a0, &handle, 1, &old_state) || !cfp_private(&ref, 0x16698, &handle, 1, NULL))
        return 0;
    uint32 list;
    uint16 count;
    bool completed =
        cfp_get(handle, &record) && record && cfp_get(record + 6, &list) && toolbox_utils_read_half(record + 4, &count);
    status = 0;
    for (int i = 0; completed && list && !status && i < (int16)count; ++i) {
        uint32 cursor[] = {0, point};
        completed = cfp_get(list + 8, &cursor[0]) && cfp_private(&ref, 0x167d0, cursor, NELEM(cursor), &status) &&
                    (status || cfp_get(list, &list));
    }
    const uint32 restore[] = {handle, old_state};
    const bool restored = cfp_private(&ref, 0x167b8, restore, NELEM(restore), NULL);
    return completed && restored && text_services_result(call, status != 0);
}

static int text_services_validate_document(const ROMlib_carbon_reference* reference, uint32 handle, uint32* record,
                                           uint32* status)
{
    if (!cfp_private(reference, 0x7090, NULL, 0, NULL) || !cfp_private(reference, 0x6fb4, &handle, 1, status))
        return 0;
    return *status || cfp_get(handle, record);
}

static int text_services_current_process(const ROMlib_carbon_reference* reference, uint32 process, uint32* status)
{
    return cfp_import(reference, 0x16650, "InterfaceLib", "GetCurrentProcess", &process, 1, status);
}

static int carbon_text_services___FixTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__FixTSMDocument", 0x4780, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0];
    uint32 process, globals, record, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !text_services_validate_document(&reference, handle, &record, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    uint32 active_handle;
    bool from_input_window = false;
    if (!cfp_get(globals + 0x10, &active_handle))
        return 0;
    if (active_handle) {
        _Alignas(8) uint32 owner[2] = {0}, current[2] = {0};
        _Alignas(64) Byte process_info[0x3c] = {0};
        const uint32 info = US_TO_SYN68K(process_info);
        uint32 active_record;
        if (!text_services_current_process(&reference, US_TO_SYN68K(current), &status))
            return 0;
        if (status)
            return text_services_result(call, (int32)status);
        if (!cfp_get(active_handle, &active_record) || !cfp_write(info, sizeof(process_info)) ||
            !cfp_move(US_TO_SYN68K(owner), active_record + 0xa, sizeof(owner)))
            return 0;
        const uint32 query[] = {US_TO_SYN68K(owner), info};
        uint32 signature, high, low;
        if (!cfp_import(&reference, 0x16a70, "InterfaceLib", "GetProcessInformation", query, NELEM(query), &status) ||
            !cfp_get(info + 0x14, &signature) || !cfp_get(record + 0xa, &high) || !cfp_get(record + 0xe, &low))
            return 0;
        from_input_window = signature == TICK("reno") && high == CL(current[0]) && low == CL(current[1]);
    }

    Byte active;
    uint16 script;
    if (!toolbox_utils_read_byte(record + 0x12, &active) || !toolbox_utils_read_half(globals + 6, &script))
        return 0;
    if (!active)
        return text_services_result(call, -0x9cb);
    const uint32 check[] = {(uint32)(int32)(int16)script, record + 0xa};
    uint32 service;
    if (!cfp_private(&reference, 0x88d4, check, NELEM(check), &service))
        return 0;
    if (!service)
        return text_services_result(call, (int32)status);

    const uint32 find[] = {check[0], record};
    if (!cfp_private(&reference, 0x5fe8, find, NELEM(find), &service))
        return 0;
    if (!service)
        return text_services_result(call, -0x9cc);
    if (!from_input_window) {
        uint32 owned;
        if (!cfp_private(&reference, 0x6090, find, NELEM(find), &owned))
            return 0;
        if (!owned)
            return text_services_result(call, -0x9d2);
    }

    if (!cfp_private(&reference, 0x16758, NULL, 0, NULL))
        return 0;
    const bool fixed = cfp_import(&reference, 0x16ab8, "InterfaceLib", "FixTextService", &service, 1, &status);
    return cfp_private(&reference, 0x16788, NULL, 0, NULL) && fixed && text_services_result(call, (int16)status);
}

static int text_services_dispose_document_handles(const ROMlib_carbon_reference* reference, const uint32 handles[3])
{
    bool disposed = true;
    for (unsigned index = 0; index < 3; ++index) {
        if (handles[index] &&
            !cfp_import(reference, 0x168f0, "InterfaceLib", "DisposeHandle", &handles[index], 1, NULL))
            disposed = false;
    }
    return disposed;
}

static int text_services_new_document(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                      bool input_window)
{
    const uint32 interfaces = call->words[1], output = call->words[2], auxiliary = call->words[3];
    if ((int16)call->words[0] != 1)
        return text_services_result(call, -0x9d6);
    uint32 interface_type;
    if (!cfp_get(interfaces, &interface_type))
        return 0;
    if (interface_type != TICK("tsvc") && interface_type != TICK("tmTE") && interface_type != TICK("udoc"))
        return text_services_result(call, -0x9d6);
    const bool has_auxiliary = interface_type == TICK("tmTE");
    /* The input-window entry supplies no auxiliary output slot. */
    if (!output || (has_auxiliary && (input_window || !auxiliary)))
        return text_services_result(call, paramErr);

    uint32 process, globals;
    uint16 script;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !toolbox_utils_read_half(globals + 6, &script))
        return 0;

    _Alignas(8) uint32 owner[2] = {0};
    uint32 status = 0;
    if (input_window) {
        uint16 serial;
        if (!toolbox_utils_read_half(globals + 0x54, &serial))
            return 0;
        owner[0] = owner[1] = CL((uint32)serial << 16);
    }
    else if (!text_services_current_process(reference, US_TO_SYN68K(owner), &status))
        return 0;

    uint32 handles[3] = {0};
    const uint32 sizes[] = {0x94, 0x18, 0x14};
    if (!cfp_import(reference, 0x16a58, "InterfaceLib", "NewHandleClear", &sizes[0], 1, &handles[0]))
        return 0;
    if (!handles[0])
        return text_services_result(call, memFullErr);

    bool ready = cfp_import(reference, 0x16a58, "InterfaceLib", "NewHandleClear", &sizes[1], 1, &handles[1]);
    if (ready && handles[1] && has_auxiliary)
        ready = cfp_import(reference, 0x165f0, "InterfaceLib", "NewHandleSysClear", &sizes[2], 1, &handles[2]);
    if (!ready || !handles[1] || (has_auxiliary && !handles[2])) {
        const bool cleared = !has_auxiliary || (cfp_write(output, 0) && cfp_write(auxiliary, 0));
        return text_services_dispose_document_handles(reference, handles) && ready && cleared &&
               text_services_result(call, memFullErr);
    }

    uint32 record, inline_record;
    ready = cfp_get(handles[0], &record) && cfp_get(handles[1], &inline_record) && cfp_write(record, TICK("TDOC")) &&
            cfp_move(record + 0xa, US_TO_SYN68K(owner), sizeof(owner)) && cfp_write(record + 0x14, handles[2]) &&
            toolbox_utils_write_half(record + 0x18, input_window ? UINT16_MAX : script) &&
            toolbox_utils_write_half(record + 0x5e, 1) && cfp_write(record + 0x60, interface_type) &&
            cfp_write(record + 0x64, handles[1]) && toolbox_utils_write_half(inline_record + 2, 1) &&
            toolbox_utils_write_half(inline_record + 6, UINT16_MAX) && cfp_write(record + 0x70, (uint32)-1000) &&
            cfp_write(record + 0x78, (uint32)-1000) && cfp_write(record + 0x84, 0x20);
    const uint32 register_document[] = {handles[0], US_TO_SYN68K(owner)};
    if (!ready || !cfp_private(reference, 0x674, register_document, NELEM(register_document), &status)) {
        text_services_dispose_document_handles(reference, handles);
        return 0;
    }
    if (status) {
        if (!text_services_dispose_document_handles(reference, handles) || !cfp_write(output, 0))
            return 0;
        return text_services_result(call, (int32)status);
    }

    if (!cfp_write(output, handles[0]) || (has_auxiliary && !cfp_write(auxiliary, handles[2])))
        return 0;
    uint32 supported;
    const uint32 connect[] = {handles[0], 0};
    const uint32 active_script = (uint32)(int32)(int16)script;
    if (!cfp_private(reference, 0x676c, &active_script, 1, &supported) ||
        (supported && !cfp_private(reference, 0x861c, connect, NELEM(connect), &status)))
        return 0;
    if (!status && !input_window) {
        _Alignas(64) Byte process_info[0x3c] = {0};
        const uint32 info = US_TO_SYN68K(process_info);
        const uint32 query[] = {record + 0xa, info};
        uint32 process_status, signature, type;
        if (!cfp_write(info, sizeof(process_info)) ||
            !cfp_import(reference, 0x16a70, "InterfaceLib", "GetProcessInformation", query, NELEM(query),
                        &process_status))
            return 0;
        if (!process_status) {
            if (!cfp_get(info + 0x14, &signature) || !cfp_get(info + 0x10, &type))
                return 0;
            if ((signature == TICK("reno") || (signature == TICK("MACS") && type == TICK("FNDR"))) &&
                !toolbox_utils_write_half(record + 0x18, UINT16_MAX))
                return 0;
        }
    }
    return text_services_result(call, (int32)status);
}

static int carbon_text_services___NewTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__NewTSMDocument", 0x1608, call, &reference);
    return disposition == 1 ? text_services_new_document(&reference, call, false) : disposition == 2;
}

static int carbon_text_services___NewTSMDocument4SWM(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__NewTSMDocument4SWM", 0x15d8, call, &reference);
    return disposition == 1 ? text_services_new_document(&reference, call, true) : disposition == 2;
}

static int text_services_dispose_component_menu(const ROMlib_carbon_reference* reference, uint32 node)
{
    uint32 resource;
    if (!cfp_get(node + 0x12, &resource))
        return 0;
    if (!resource)
        return 1;

    uint32 data;
    uint16 id;
    Byte opened;
    if (!cfp_get(resource, &data) || !toolbox_utils_read_half(data, &id) ||
        !toolbox_utils_read_byte(node + 0x11, &opened))
        return 0;
    if (id == (uint16)-0x4074)
        return 1;
    const uint32 menu_id = (uint32)(int32)(int16)id;
    if (opened) {
        Byte* flag = ROMlib_carbon_guest_memory(node + 0x11, 1, 1);
        if (!flag || !cfp_private(reference, 0x7228, &menu_id, 1, NULL))
            return 0;
        *flag = 0;
        if (!cfp_get(node + 0x12, &resource))
            return 0;
    }
    return cfp_import(reference, 0x168f0, "InterfaceLib", "DisposeHandle", &resource, 1, NULL) &&
           cfp_write(node + 0x12, 0);
}

static int text_services_close_document_services(const ROMlib_carbon_reference* reference, uint32 record)
{
    uint32 node;
    uint16 count;
    if (!cfp_get(record + 6, &node) || !toolbox_utils_read_half(record + 4, &count))
        return 0;
    for (int index = 0; node && index < (int16)count; ++index) {
        uint32 instance, next;
        if (!cfp_get(node + 8, &instance) || !cfp_get(node, &next))
            return 0;
        if (!text_services_dispose_component_menu(reference, node))
            return 0;
        if (!cfp_import(reference, 0x16890, "InterfaceLib", "CloseComponent", &instance, 1, NULL))
            return 0;
        node = next;
    }
    return 1;
}

static int text_services_release_document_contents(const ROMlib_carbon_reference* reference, uint32 handle)
{
    uint32 record, entry, type, interface_type;
    _Alignas(4) uint32 iterator = 0;
    if (!cfp_get(handle, &record))
        return 0;
    const uint32 insert[] = {record, US_TO_SYN68K(&iterator)};
    if (!cfp_private(reference, 0x5bec, insert, NELEM(insert), NULL) ||
        !cfp_private(reference, 0x5c4c, &insert[1], 1, &entry))
        return 0;
    while (entry) {
        uint16 script;
        if (!toolbox_utils_read_half(entry + 2, &script))
            return 0;
        const uint32 close[] = {handle, (uint32)(int32)(int16)script, 0};
        if (!cfp_private(reference, 0x7ac4, close, NELEM(close), NULL) ||
            !cfp_private(reference, 0x5c4c, &insert[1], 1, &entry))
            return 0;
    }
    if (!cfp_private(reference, 0x5ccc, insert, NELEM(insert), NULL) || !cfp_get(record + 0x84, &type))
        return 0;
    if (type != 0x20) {
        const uint32 reader = record + 0x8c, writer = record + 0x90;
        uint32 left, right;
        if (!cfp_get(reader, &left) || !cfp_get(writer, &right) ||
            (left &&
             !cfp_import(reference, 0x16a88, "UnicodeConverter", "DisposeTextToUnicodeInfo", &reader, 1, NULL)) ||
            (right &&
             !cfp_import(reference, 0x16aa0, "UnicodeConverter", "DisposeUnicodeToTextInfo", &writer, 1, NULL)))
            return 0;
    }
    if (!cfp_get(record + 0x60, &interface_type))
        return 0;
    if (interface_type == TICK("tmTE")) {
        uint32 auxiliary;
        if (!cfp_get(record + 0x14, &auxiliary) ||
            !cfp_import(reference, 0x168f0, "InterfaceLib", "DisposeHandle", &auxiliary, 1, NULL))
            return 0;
    }
    return text_services_close_document_services(reference, record);
}

static int carbon_text_services___DeleteTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__DeleteTSMDocument", 0x1ce4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0];
    uint32 process, globals, current, record, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_get(globals + 0xa, &current))
        return 0;
    /* The active input window can outlive its document through a system-heap copy. */
    if (handle && current == handle)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (!text_services_validate_document(&reference, handle, &record, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);
    if (!cfp_private(&reference, 0x1634, &handle, 1, NULL) ||
        !cfp_import(&reference, 0x16698, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;
    const bool cleared = text_services_release_document_contents(&reference, handle);
    const bool unlocked = cfp_import(&reference, 0x16728, "InterfaceLib", "HUnlock", &handle, 1, NULL);
    if (!cleared || !unlocked)
        return 0;

    _Alignas(4) uint16 remaining = 0;
    _Alignas(4) uint32 process_entry = 0;
    const uint32 unregister[] = {handle, US_TO_SYN68K(&remaining), US_TO_SYN68K(&process_entry)};
    uint32 handles[] = {handle, 0, 0};
    if (!cfp_private(&reference, 0x798, unregister, NELEM(unregister), &status) || !cfp_get(handle, &record) ||
        !cfp_get(record + 0x64, &handles[1]) || !text_services_dispose_document_handles(&reference, handles))
        return 0;
    if (status || CW(remaining))
        return text_services_result(call, (int32)status);

    const uint32 process_record = CL(process_entry);
    Byte previous, using_window;
    if (!toolbox_utils_read_byte(process_record + 0xa, &using_window))
        return 0;
    if (using_window)
        return text_services_result(call, noErr);
    if (!toolbox_utils_read_byte(process_record + 8, &previous))
        return 0;
    Byte* flags = ROMlib_carbon_guest_memory(process_record + 8, 4, 1);
    if (!flags)
        return 0;
    flags[3] = previous;
    const uint32 activate[] = {0, 1};
    if (!cfp_private(&reference, 0x16530, activate, NELEM(activate), &status))
        return 0;
    flags[2] = !status;
    if (status)
        flags[0] = previous;
    return text_services_result(call, (int32)status);
}

static int text_services_route_event(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                     uint32 globals, uint32 handle, uint32 owner, bool input_window, bool registered,
                                     bool redirected)
{
    uint16 script, language;
    if (!toolbox_utils_read_half(globals + 6, &script) || !toolbox_utils_read_half(globals + 8, &language))
        return 0;
    uint32 handled;
    const uint32 event[] = {call->words[0],
                            (uint32)(int32)(int16)script,
                            (uint32)(int32)(int16)language,
                            handle,
                            owner,
                            0,
                            input_window,
                            registered,
                            redirected,
                            0,
                            0};
    return cfp_private(reference, 0x3428, event, NELEM(event), &handled) && text_services_result(call, (int32)handled);
}

static int text_services_event_owner_registered(const ROMlib_carbon_reference* reference, uint32 owner,
                                                bool* registered)
{
    _Alignas(4) uint32 record = 0;
    uint32 status;
    const uint32 lookup[] = {owner, US_TO_SYN68K(&record)};
    if (!cfp_private(reference, 0xc94, lookup, NELEM(lookup), &status))
        return 0;
    *registered = status == 0;
    return 1;
}

static int carbon_text_services___TSMEventFromSWM(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__TSMEventFromSWM", 0x3fb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 process, globals, handle, status;
    _Alignas(8) uint32 owner[2] = {0};
    const uint32 owner_address = US_TO_SYN68K(owner);
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_move(owner_address, globals + 0x1c, sizeof(owner)) || !cfp_private(&reference, 0x7090, NULL, 0, NULL) ||
        !cfp_get(globals + 0x10, &handle) || !cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, 0);

    uint32 record;
    bool local, registered = false;
    if (!cfp_get(handle, &record) || !text_services_companion_local_document(record, globals, &local) ||
        (!local && !text_services_event_owner_registered(&reference, record + 0xa, &registered)))
        return 0;
    return text_services_route_event(&reference, call, globals, handle, owner_address, true, registered, false);
}

static int carbon_text_services___TSMEvent(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__TSMEvent", 0x41dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 process, globals;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_private(&reference, 0x7090, NULL, 0, NULL))
        return 0;
    Byte* state = ROMlib_carbon_guest_memory(globals + 0x5e, 1, 1);
    if (!state)
        return 0;
    *state &= (Byte)~0x10;

    _Alignas(8) uint32 owner[2] = {0};
    const uint32 owner_address = US_TO_SYN68K(owner);
    uint32 status, active, handle;
    if (!text_services_current_process(&reference, owner_address, &status))
        return 0;
    if (status)
        return text_services_result(call, 0);
    if (!cfp_get(globals + 0x10, &active) || !cfp_get(globals + 0x14, &handle))
        return 0;

    bool redirected = false;
    if (active) {
        uint32 record;
        if (!cfp_get(active, &record))
            return 0;
        if (record) {
            uint32 high, low;
            bool local;
            if (!text_services_companion_local_document(record, globals, &local) || !cfp_get(record + 0xa, &high) ||
                !cfp_get(record + 0xe, &low))
                return 0;
            if (!local && (high != CL(owner[0]) || low != CL(owner[1]))) {
                owner[0] = CL(high);
                owner[1] = CL(low);
                handle = active;
                redirected = true;
            }
        }
    }

    bool registered;
    if (!text_services_event_owner_registered(&reference, owner_address, &registered) ||
        !cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, 0);
    return text_services_route_event(&reference, call, globals, handle, owner_address, false, registered, redirected);
}

static int text_services_enumerate_components(const ROMlib_carbon_reference* reference, uint32 type, uint32 list,
                                              uint32 name, uint16* count, uint32* status)
{
    _Alignas(32) uint32 search[5] = {CL(type)}, info[5] = {0};
    const uint32 description = US_TO_SYN68K(search);
    uint32 total;
    if (!cfp_import(reference, 0x16800, "InterfaceLib", "CountComponents", &description, 1, &total))
        return 0;
    if ((int32)total <= 0)
        return 1;
    uint32 find[] = {0, description}, component;
    if (!cfp_import(reference, 0x16818, "InterfaceLib", "FindNextComponent", find, NELEM(find), &component))
        return 0;
    if (!component) {
        *status = (uint32)-0x9ce;
        return 1;
    }

    for (uint32 index = 0; component && index < total; ++index) {
        uint32 component_status;
        const uint32 query[] = {component, US_TO_SYN68K(info), name, 0, 0};
        if (!cfp_import(reference, 0x16830, "InterfaceLib", "GetComponentInfo", query, NELEM(query), &component_status))
            return 0;
        if (!component_status) {
            if (*count == INT16_MAX) {
                *status = (uint32)(int32)memFullErr;
                return 1;
            }
            const uint32 expand[] = {list, *count};
            if (!cfp_private(reference, 0x71c0, expand, NELEM(expand), status))
                return 0;
            if (*status)
                return 1;
            uint32 data, text;
            if (!cfp_get(list, &data) || !cfp_get(name, &text))
                return 0;
            const uint32 entry = data + 2 + (uint32)*count * 260;
            if (!cfp_write(entry, component) || !cfp_move(entry + 4, text, 0x100) ||
                !toolbox_utils_write_half(data, ++*count))
                return 0;
        }
        find[0] = component;
        if (!cfp_import(reference, 0x16818, "InterfaceLib", "FindNextComponent", find, NELEM(find), &component))
            return 0;
    }
    return 1;
}

static int carbon_text_services___GetServiceList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__GetServiceList", 0x4994, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const int16 types = call->words[0];
    const uint32 interfaces = call->words[1], output = call->words[2], seed_output = call->words[3];
    if (!types || !output || !seed_output)
        return text_services_result(call, paramErr);
    for (int index = 0; index < types; ++index) {
        uint32 type;
        if (!cfp_get(interfaces + 4 * index, &type))
            return 0;
        if (type != TICK("tsvc") && type != TICK("utsv"))
            return text_services_result(call, -0x9d6);
    }

    uint32 list, contents;
    if (!cfp_get(output, &list))
        return 0;
    if (!list) {
        const uint32 bytes = 0x106;
        if (!cfp_import(&reference, 0x167e8, "InterfaceLib", "NewHandle", &bytes, 1, &list) || !cfp_write(output, list))
            return 0;
        if (!list)
            return text_services_result(call, memFullErr);
    }
    if (!cfp_get(list, &contents) || !toolbox_utils_write_half(contents, 0))
        return 0;

    const uint32 name_size = 0x100;
    uint32 name;
    if (!cfp_import(&reference, 0x167e8, "InterfaceLib", "NewHandle", &name_size, 1, &name))
        return 0;
    if (!name)
        return text_services_result(call, memFullErr);
    uint16 count = 0;
    uint32 status = 0;
    bool enumerated = true;
    for (int index = 0; enumerated && !status && index < types; ++index) {
        uint32 type;
        enumerated = cfp_get(interfaces + index * 4, &type) &&
                     text_services_enumerate_components(&reference, type, list, name, &count, &status);
    }
    if (!cfp_import(&reference, 0x168f0, "InterfaceLib", "DisposeHandle", &name, 1, NULL) || !enumerated)
        return 0;
    if (status)
        return text_services_result(call, (int32)status);
    uint32 seed;
    return cfp_import(&reference, 0x16860, "InterfaceLib", "GetComponentListModSeed", NULL, 0, &seed) &&
           cfp_write(seed_output, seed) && text_services_result(call, noErr);
}

static int text_services_find_open_component(uint32 record, uint32 component, uint32* existing)
{
    uint32 node;
    uint16 count;
    *existing = 0;
    if (!toolbox_utils_read_half(record + 4, &count) || !cfp_get(record + 6, &node))
        return 0;
    for (int index = 0; node && index < (int16)count; ++index) {
        uint32 candidate;
        if (!cfp_get(node + 4, &candidate))
            return 0;
        if (candidate == component)
            return cfp_get(node + 8, existing);
        if (!cfp_get(node, &node))
            return 0;
    }
    return 1;
}

static int text_services_install_component(const ROMlib_carbon_reference* reference, uint32 handle, uint32 component,
                                           uint32 instance, uint32 description, uint32* status)
{
    _Alignas(4) uint32 menu = 0, script = 0, features = 0;
    const uint32 inspect[] = {instance, description, US_TO_SYN68K(&features), US_TO_SYN68K(&script)};
    if (!cfp_private(reference, 0x7e70, inspect, NELEM(inspect), status))
        return 0;
    if (*status)
        return 1;

    const uint32 size = 0x16;
    uint32 node, flags, menu_status;
    if (!cfp_import(reference, 0x168a8, "InterfaceLib", "NewPtr", &size, 1, &node))
        return 0;
    if (!node) {
        *status = (uint32)(int32)memFullErr;
        return 1;
    }

    Byte* state = ROMlib_carbon_guest_memory(node + 0x10, 2, 1);
    const uint32 get_menu[] = {instance, US_TO_SYN68K(&menu)};
    if (!state || !cfp_get(description + 0xc, &flags) || !cfp_write(node + 4, component) ||
        !cfp_write(node + 8, instance) || !cfp_write(node + 0xc, CL(script)) || !cfp_write(node + 0x12, 0) ||
        !cfp_import(reference, 0x168c0, "InterfaceLib", "GetTextServiceMenu", get_menu, NELEM(get_menu),
                    &menu_status)) {
        cfp_import(reference, 0x16638, "InterfaceLib", "DisposePtr", &node, 1, NULL);
        return 0;
    }
    state[0] = (flags & 0xf) != 0;
    state[1] = 0;
    if (!menu_status) {
        const uint32 insert[] = {CL(menu), 0};
        if (!cfp_write(node + 0x12, insert[0]) ||
            (insert[0] && (!cfp_import(reference, 0x166f8, "InterfaceLib", "InsertMenu", insert, NELEM(insert), NULL) ||
                           !cfp_import(reference, 0x16710, "InterfaceLib", "DrawMenuBar", NULL, 0, NULL)))) {
            cfp_import(reference, 0x16638, "InterfaceLib", "DisposePtr", &node, 1, NULL);
            return 0;
        }
        state[1] = insert[0] != 0;
    }

    uint32 record;
    if (!cfp_get(handle, &record))
        return 0;
    const uint32 link[] = {record, node};
    const uint32 configure[] = {instance, component, US_TO_SYN68K(&script), CL(features), handle};
    return cfp_private(reference, 0x7170, link, NELEM(link), NULL) &&
           cfp_private(reference, 0x64a8, configure, NELEM(configure), NULL);
}

static int carbon_text_services___OpenTextService(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__OpenTextService", 0x4c58, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0], component = call->words[1], output = call->words[2];
    if (!output)
        return text_services_result(call, paramErr);
    uint32 status;
    if (!cfp_write(output, 0) || !cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    uint32 record, instance;
    if (!cfp_get(handle, &record) || !text_services_find_open_component(record, component, &instance))
        return 0;
    const bool existing = instance != 0;
    if (!existing) {
        _Alignas(32) uint32 description[5] = {0};
        const uint32 query[] = {component, US_TO_SYN68K(description), 0, 0, 0};
        if (!cfp_import(&reference, 0x16830, "InterfaceLib", "GetComponentInfo", query, NELEM(query), &status))
            return 0;
        if (status)
            return text_services_result(call, (int32)status);
        if (!cfp_import(&reference, 0x16878, "InterfaceLib", "OpenComponent", &component, 1, &instance))
            return 0;
        if (!instance)
            return text_services_result(call, -0x9cd);

        const bool installed =
            text_services_install_component(&reference, handle, component, instance, query[1], &status);
        if (!installed || status) {
            return cfp_import(&reference, 0x16890, "InterfaceLib", "CloseComponent", &instance, 1, NULL) && installed &&
                   text_services_result(call, (int32)status);
        }
    }
    return cfp_write(output, instance) &&
           cfp_import(&reference, 0x168d8, "InterfaceLib", "InitiateTextService", &instance, 1, NULL) &&
           cfp_import(&reference, 0x166e0, "InterfaceLib", "ActivateTextService", &instance, 1, &status) &&
           text_services_result(call, existing ? -0x9d3 : (int16)status);
}

static int text_services_menu_dispatch(const ROMlib_carbon_reference* reference, uint32 handle, int16 menu_id,
                                       uint32 item, uint32* handled)
{
    uint32 old_state;
    if (!cfp_import(reference, 0x167a0, "InterfaceLib", "HGetState", &handle, 1, &old_state) ||
        !cfp_import(reference, 0x16698, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;

    uint32 record, node;
    uint16 count;
    bool success =
        cfp_get(handle, &record) && toolbox_utils_read_half(record + 4, &count) && cfp_get(record + 6, &node);
    for (int index = 0; success && node && !*handled && index < (int16)count; ++index) {
        uint32 menu;
        if (!cfp_get(node + 0x12, &menu)) {
            success = false;
            break;
        }
        if (menu) {
            uint32 data;
            uint16 id;
            success = cfp_get(menu, &data) && toolbox_utils_read_half(data, &id);
            if (success && (int16)id == menu_id) {
                uint32 instance;
                success = cfp_get(node + 8, &instance);
                if (success) {
                    const uint32 selection[] = {instance, menu, item};
                    success = cfp_import(reference, 0x16770, "InterfaceLib", "TextServiceMenuSelect", selection,
                                         NELEM(selection), handled);
                }
            }
        }
        if (success && !*handled)
            success = cfp_get(node, &node) && toolbox_utils_read_half(record + 4, &count);
    }

    const uint32 restore[] = {handle, old_state};
    return cfp_import(reference, 0x167b8, "InterfaceLib", "HSetState", restore, NELEM(restore), NULL) && success;
}

static int carbon_text_services___TSMMenuSelect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__TSMMenuSelect", 0x4370, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 process, globals, handle, status, record;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_private(&reference, 0x7090, NULL, 0, NULL) || !cfp_get(globals + 0x10, &handle) ||
        !cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, 0);
    Byte active;
    if (!cfp_get(handle, &record) || !toolbox_utils_read_byte(record + 0x12, &active))
        return 0;
    if (!active)
        return text_services_result(call, 0);

    uint16 script;
    uint32 supported, handled = 0;
    if (!toolbox_utils_read_half(globals + 6, &script))
        return 0;
    const uint32 check[] = {(uint32)(int32)(int16)script, record + 0xa};
    if (!cfp_private(&reference, 0x88d4, check, NELEM(check), &supported))
        return 0;

    const int16 menu_id = call->words[0] >> 16;
    const uint32 item = (uint32)(int32)(int16)call->words[0];
    if (supported) {
        const uint32 find[] = {check[0], record};
        uint32 service;
        if (!cfp_private(&reference, 0x5fe8, find, NELEM(find), &service))
            return 0;
        if (service) {
            uint32 menu;
            if (!cfp_private(&reference, 0x6138, find, NELEM(find), &menu))
                return 0;
            if (menu_id == -0x4074) {
                if (!cfp_private(&reference, 0x16758, NULL, 0, NULL))
                    return 0;
                const uint32 selection[] = {service, menu, item};
                const bool selected = cfp_import(&reference, 0x16770, "InterfaceLib", "TextServiceMenuSelect",
                                                 selection, NELEM(selection), &handled);
                if (!cfp_private(&reference, 0x16788, NULL, 0, NULL) || !selected)
                    return 0;
                if (handled)
                    return text_services_result(call, 1);
            }
        }
    }
    return text_services_menu_dispatch(&reference, handle, menu_id, item, &handled) &&
           text_services_result(call, handled != 0);
}

static int text_services_unlink_component(const ROMlib_carbon_reference* reference, uint32 handle, uint32 instance,
                                          uint32* status)
{
    uint32 record, node;
    uint16 count;
    if (!cfp_get(handle, &record) || !toolbox_utils_read_half(record + 4, &count) || !cfp_get(record + 6, &node))
        return 0;
    uint32 link = record + 6;
    for (unsigned index = 0; node && index < count; ++index) {
        uint32 candidate, next;
        if (!cfp_get(node + 8, &candidate) || !cfp_get(node, &next))
            return 0;
        if (candidate == instance) {
            return cfp_write(link, next) && text_services_dispose_component_menu(reference, node) &&
                   toolbox_utils_write_half(record + 4, count - 1) &&
                   cfp_import(reference, 0x16638, "InterfaceLib", "DisposePtr", &node, 1, NULL);
        }
        link = node;
        node = next;
    }
    *status = (uint32)-0x9cc;
    return 1;
}

static int carbon_text_services___CloseTextService(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__CloseTextService", 0x4f28, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0], instance = call->words[1];
    uint32 status;
    if (!cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);
    if (!cfp_import(&reference, 0x16698, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;

    const bool removed = text_services_unlink_component(&reference, handle, instance, &status);
    if (!cfp_import(&reference, 0x16728, "InterfaceLib", "HUnlock", &handle, 1, NULL) || !removed)
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    return cfp_import(&reference, 0x16908, "InterfaceLib", "DeactivateTextService", &instance, 1, NULL) &&
           cfp_private(&reference, 0xd954, &instance, 1, NULL) && cfp_private(&reference, 0x6558, &instance, 1, NULL) &&
           cfp_import(&reference, 0x16890, "InterfaceLib", "CloseComponent", &instance, 1, &status) &&
           text_services_result(call, (int32)status);
}

static int text_services_suspend_components(const ROMlib_carbon_reference* reference, uint32 record, Byte* open_count,
                                            uint32* status)
{
    uint32 node;
    uint16 count;
    const bool active = open_count != NULL;
    if (active) {
        if (!toolbox_utils_read_half(record + 4, &count) || !cfp_get(record + 6, &node))
            return 0;
    }
    else {
        _Alignas(4) uint32 cursor = 0;
        const uint32 iterator = US_TO_SYN68K(&cursor);
        const uint32 begin[] = {record, iterator};
        if (!cfp_private(reference, 0x5bec, begin, NELEM(begin), NULL) ||
            !cfp_private(reference, 0x5c4c, &iterator, 1, &node))
            return 0;
        bool ok = true;
        while (ok && node) {
            uint32 instance, service_status;
            Byte* state = ROMlib_carbon_guest_memory(node + 0x11, 1, 1);
            ok = state && cfp_get(node + 8, &instance);
            if (ok && instance && *state) {
                ok = cfp_import(reference, 0x16908, "InterfaceLib", "DeactivateTextService", &instance, 1,
                                &service_status);
                if (ok && !(int16)service_status)
                    *state = 0;
            }
            if (ok)
                ok = cfp_private(reference, 0x5c4c, &iterator, 1, &node);
        }
        const bool finished = cfp_private(reference, 0x5ccc, begin, NELEM(begin), NULL);
        return ok && finished && cfp_private(reference, 0x6680, &record, 1, NULL);
    }

    for (int index = 0; node && index < (int16)count; ++index) {
        uint32 instance, menu;
        if (!cfp_get(node + 8, &instance) ||
            !cfp_import(reference, 0x16908, "InterfaceLib", "DeactivateTextService", &instance, 1, status))
            return 0;
        if (*status) {
            *status = (uint32)(int32)(int16)*status;
            return 1;
        }
        --*open_count;
        if (!cfp_get(node + 0x12, &menu))
            return 0;
        if (menu) {
            Byte* state = ROMlib_carbon_guest_memory(node + 0x11, 1, 1);
            if (!state)
                return 0;
            if (*state) {
                uint32 data;
                uint16 id;
                if (!cfp_get(menu, &data) || !toolbox_utils_read_half(data, &id))
                    return 0;
                if ((int16)id != -0x4074) {
                    const uint32 identifier = (uint32)(int32)(int16)id;
                    if (!cfp_private(reference, 0x7228, &identifier, 1, NULL))
                        return 0;
                    *state = 0;
                }
            }
        }
        if (!cfp_get(node, &node) || !toolbox_utils_read_half(record + 4, &count))
            return 0;
    }
    return 1;
}

static int text_services_finish_deactivation(const ROMlib_carbon_reference* reference, uint32 globals, uint32 handle,
                                             uint32 record, uint32 script, uint32* status)
{
    Byte* active = ROMlib_carbon_guest_memory(record + 0x12, 1, 1);
    Byte* open_count = ROMlib_carbon_guest_memory(globals + 0x18, 1, 1);
    uint32 document, current;
    if (!active || !open_count)
        return 0;
    *active = 0;
    if (!cfp_get(globals + 0x14, &document) || (document == handle && !cfp_write(globals + 0x14, 0)) ||
        !cfp_get(globals + 0x10, &current))
        return 0;
    if (current) {
        if (current != handle) {
            uint32 input_record;
            bool local;
            if (!cfp_get(current, &input_record) ||
                !text_services_companion_local_document(input_record, globals, &local))
                return 0;
            if (local) {
                const uint32 deactivate[] = {current, script, 0}, close = 0;
                if (!cfp_private(reference, 0x67b8, deactivate, NELEM(deactivate), status))
                    return 0;
                if (!*status &&
                    (!cfp_private(reference, 0x95b0, &close, 1, NULL) || !cfp_get(current, &input_record) ||
                     !toolbox_utils_write_half(input_record + 0x18, UINT16_MAX) || !cfp_write(globals + 0xa, current) ||
                     !toolbox_utils_write_half(globals + 0xe, (uint16)script)))
                    return 0;
            }
        }
        *open_count = 0;
        return cfp_write(globals + 0x10, 0);
    }
    return 1;
}

static int carbon_text_services___DeactivateTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__DeactivateTSMDocument", 0x1d08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    uint32 process, globals, record, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !text_services_validate_document(&reference, handle, &record, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    uint16 script_value;
    uint32 old_state;
    const uint32 finish_script = (uint32)-22;
    if (!toolbox_utils_read_half(globals + 6, &script_value) ||
        !cfp_import(&reference, 0x167a0, "InterfaceLib", "HGetState", &handle, 1, &old_state) ||
        !cfp_private(&reference, 0x6a0c, &handle, 1, NULL) || !cfp_private(&reference, 0x6ba4, &handle, 1, NULL) ||
        !cfp_import(&reference, 0x166c8, "InterfaceLib", "KeyScript", &finish_script, 1, NULL))
        return 0;
    const uint32 script = (uint32)(int32)(int16)script_value;
    Byte active;
    if (!cfp_get(handle, &record) || !toolbox_utils_read_byte(record + 0x12, &active))
        return 0;

    Byte* open_count = ROMlib_carbon_guest_memory(globals + 0x18, 1, 1);
    if (!open_count)
        return 0;
    if (active) {
        uint32 supported;
        const uint32 query[] = {script, record + 0xa}, suspend[] = {handle, script, 0};
        if (!cfp_private(&reference, 0x88d4, query, NELEM(query), &supported))
            return 0;
        if (supported) {
            if (!cfp_private(&reference, 0x7880, suspend, NELEM(suspend), NULL))
                return 0;
            --*open_count;
        }
    }

    if (!cfp_import(&reference, 0x16698, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;
    bool ok = cfp_get(handle, &record) &&
              text_services_suspend_components(&reference, record, active ? open_count : NULL, &status);
    if (ok && active && !status)
        ok = text_services_finish_deactivation(&reference, globals, handle, record, script, &status);
    const uint32 restore[] = {handle, old_state};
    return cfp_import(&reference, 0x167b8, "InterfaceLib", "HSetState", restore, NELEM(restore), NULL) && ok &&
           text_services_result(call, active ? (int32)status : -0x9cb);
}

static int carbon_text_services___UseInputWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__UseInputWindow", 0xace8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    const Byte use_window = call->words[1];
    if (!handle)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (handle == UINT32_MAX)
        return text_services_result(call, paramErr);

    uint32 process, globals, current, active, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !cfp_get(globals + 0x10, &current) || !cfp_get(globals + 0x14, &active) ||
        !cfp_import(&reference, 0x167a0, "InterfaceLib", "HGetState", &current, 1, &status))
        return 0;
    if ((int32)status >= -0x75 && (int32)status <= -0x6c)
        current = 0;
    if (current && active == handle && !use_window)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!current && !cfp_write(globals + 0x10, 0))
        return 0;
    if (!cfp_private(&reference, 0x6fb4, &handle, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    uint32 record;
    uint16 script_value;
    if (!cfp_get(handle, &record) || !toolbox_utils_read_half(globals + 6, &script_value))
        return 0;
    const uint32 script = (uint32)(int32)(int16)script_value;
    Byte* mode = ROMlib_carbon_guest_memory(record + 0x13, 1, 1);
    if (!mode)
        return 0;
    if (*mode != use_window) {
        *mode = use_window;
        if (!cfp_private(&reference, 0xa30, &handle, 1, NULL))
            return 0;
        if (use_window) {
            const uint32 refresh[] = {handle, script, active == handle};
            if (!cfp_private(&reference, 0x67b8, refresh, NELEM(refresh), NULL))
                return 0;
        }
        if (!use_window || active == handle) {
            const uint32 activate[] = {script, 0, active};
            if (!cfp_private(&reference, 0x81dc, activate, NELEM(activate), NULL))
                return 0;
        }
    }

    if (!cfp_get(globals + 0x10, &current))
        return 0;
    const uint32 sync[] = {current, script};
    return cfp_private(&reference, 0x8008, sync, NELEM(sync), NULL) && text_services_result(call, noErr);
}

static int text_services_system_client(const ROMlib_carbon_reference* reference, uint32 serial, uint32* status)
{
    return cfp_import(reference, 0x16a10, "PrivateInterfaceLib", "GetSystemClientProcess", &serial, 1, status);
}

static int carbon_text_services___InitTSMAwareApplication(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__InitTSMAwareApplication", 0x5b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 process, globals;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals))
        return 0;
    Byte* initialized = ROMlib_carbon_guest_memory(globals + 0x19, 1, 1);
    if (!initialized)
        return 0;
    if (!*initialized) {
        uint16 running;
        if (!toolbox_utils_read_half(process + 0x128, &running))
            return 0;
        if (!running)
            return text_services_result(call, -0x9c6);
        *initialized = 1;
    }

    _Alignas(8) uint32 serial[2] = {0};
    const uint32 address = US_TO_SYN68K(serial);
    uint32 status, entry;
    if (!text_services_system_client(&reference, address, &status))
        return 0;
    if (status)
        return text_services_result(call, -0x9c6);
    if (!text_services_companion_process_entry(globals, CL(serial[0]), CL(serial[1]), &entry))
        return 0;
    if (entry)
        return text_services_result(call, -0x9c7);

    _Alignas(4) uint32 new_entry = 0;
    const uint32 target = US_TO_SYN68K(&new_entry);
    if (!cfp_private(&reference, 0x374, &target, 1, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    entry = CL(new_entry);
    uint32 list;
    if (!entry || !cfp_move(entry, address, sizeof(serial)) || !toolbox_utils_write_half(entry + 8, 0) ||
        !cfp_get(entry + 0xc, &list))
        return 0;
    if (!list) {
        const uint32 bytes = 8;
        if (!cfp_import(&reference, 0x165c0, "InterfaceLib", "NewPtrSysClear", &bytes, 1, &list) ||
            !cfp_write(entry + 0xc, list))
            return 0;
        if (!list)
            return text_services_result(call, memFullErr);
        if (!toolbox_utils_write_half(list + 2, 1))
            return 0;
    }
    const uint32 notify[] = {address, 1};
    return toolbox_utils_write_half(list, 0) &&
           cfp_import(&reference, 0x16b00, "PrivateInterfaceLib", "InlineAware", notify, NELEM(notify), NULL) &&
           text_services_result(call, noErr);
}

static int text_services_remove_process_documents(const ROMlib_carbon_reference* reference, uint32 globals,
                                                  uint32 entry)
{
    uint32 list;
    if (!cfp_get(entry + 0xc, &list))
        return 0;
    if (!list)
        return 1;
    uint16 used, capacity;
    if (!toolbox_utils_read_half(list, &used) || !toolbox_utils_read_half(list + 2, &capacity))
        return 0;
    if ((int16)used > 0) {
        for (int index = 0; index < (int16)capacity; ++index) {
            const uint32 slot = list + 4 + 4 * index;
            uint32 handle;
            if (!cfp_get(slot, &handle))
                return 0;
            if (!handle)
                continue;
            if (!cfp_private(reference, 0x7a08, &handle, 1, NULL) || !cfp_write(slot, 0))
                return 0;
            const uint32 references[] = {globals + 0xa, globals + 0x10, globals + 0x14};
            for (unsigned field = 0; field < NELEM(references); ++field) {
                uint32 current;
                if (!cfp_get(references[field], &current) || (current == handle && !cfp_write(references[field], 0)))
                    return 0;
            }
            if (!toolbox_utils_read_half(list + 2, &capacity))
                return 0;
        }
        if (!toolbox_utils_write_half(list, 0))
            return 0;
    }
    return cfp_import(reference, 0x16638, "InterfaceLib", "DisposePtr", &list, 1, NULL) && cfp_write(entry + 0xc, 0);
}

static int carbon_text_services___CloseTSMAwareApplication(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__CloseTSMAwareApplication", 0xc40, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    _Alignas(8) uint32 serial[2] = {0};
    uint32 status;
    if (!text_services_system_client(&reference, US_TO_SYN68K(serial), &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    uint32 process, globals, entry;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !text_services_companion_process_entry(globals, CL(serial[0]), CL(serial[1]), &entry))
        return 0;
    if (!entry)
        return text_services_result(call, -0x9c8);
    if (!text_services_remove_process_documents(&reference, globals, entry))
        return 0;
    uint32 table;
    uint16 count;
    if (!cfp_write(entry + 8, 0) || !cfp_get(globals + 2, &table) || !toolbox_utils_read_half(table, &count) ||
        !toolbox_utils_write_half(table, count - 1))
        return 0;
    const uint32 notify[] = {entry, 0};
    return cfp_import(&reference, 0x16b00, "PrivateInterfaceLib", "InlineAware", notify, NELEM(notify), NULL) &&
           cfp_clear(entry, 8) && text_services_result(call, noErr);
}

static int carbon_text_services___InformTSM(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__InformTSM", 0x1194, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 message = (uint32)(int32)(int16)call->words[0];
    uint32 active = 0;
    if (message == 4) {
        uint32 suspended;
        if (!cfp_private(&reference, 0xea0, &message, 1, &suspended))
            return 0;
        if (suspended) {
            uint32 process, globals;
            if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
                !cfp_get(globals + 0x10, &active) || (active && !cfp_write(globals + 0x10, 0)))
                return 0;
        }
    }
    const uint32 notify[] = {message, call->words[1]};
    uint32 status;
    const bool notified = cfp_private(&reference, 0x10fc, notify, NELEM(notify), &status);
    if (active) {
        uint32 process, globals;
        if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
            !cfp_write(globals + 0x10, active) || !cfp_write(globals + 0x14, active))
            return 0;
    }
    return notified && text_services_result(call, (int32)status);
}

static int text_services_client_serial(uint32 globals, const uint32 sender[2], uint32 receiver[2])
{
    memcpy(receiver, sender, 2 * sizeof(*sender));
    if (!globals)
        return 1;
    uint32 active, record;
    if (!cfp_get(globals + 0x10, &active))
        return 0;
    if (!active)
        return 1;
    if (!cfp_get(active, &record))
        return 0;
    if (!record)
        return 1;
    bool local;
    if (!text_services_companion_local_document(record, globals, &local))
        return 0;
    if (!local)
        return cfp_move(US_TO_SYN68K(receiver), record + 0xa, 2 * sizeof(*sender));
    return 1;
}

static int text_services_add_event_client(const ROMlib_carbon_reference* reference, uint32 event, uint32 service,
                                          uint32 client, uint32* status)
{
    _Alignas(4) uint32 document = 0, refcon = 0;
    const uint32 query[] = {service, client, US_TO_SYN68K(&document)};
    if (!cfp_private(reference, 0x5220, query, NELEM(query), status))
        return 0;
    if (*status)
        return 1;

    uint32 record, type;
    if (!cfp_get(CL(document), &record) || !cfp_get(record + 0x60, &type))
        return 0;
    if (type == TICK("tmTE")) {
        _Alignas(4) uint32 event_type = CL(type);
        const uint32 attributes[] = {event, TICK("evcl"), TICK("type"), US_TO_SYN68K(&event_type), 4};
        if (!cfp_import(reference, 0x16938, "InterfaceLib", "AEPutAttributePtr", attributes, NELEM(attributes), status))
            return 0;
        if (*status)
            return 1;
    }

    const uint32 get_refcon[] = {service, client, US_TO_SYN68K(&refcon)};
    uint32 refcon_status;
    if (!cfp_private(reference, 0x50a4, get_refcon, NELEM(get_refcon), &refcon_status))
        return 0;
    const uint32 param[] = {event, TICK("refc"), TICK("long"), US_TO_SYN68K(&refcon), 4};
    return refcon_status || cfp_import(reference, 0x16950, "InterfaceLib", "AEPutParamPtr", param, NELEM(param), NULL);
}

static int carbon_text_services___SendAEToClient(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__SendAEToClient", 0x5388, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 event = call->words[0], reply = call->words[1], mode = call->words[2] | 0x1000;
    _Alignas(8) uint32 sender[2] = {0}, receiver[2] = {0};
    uint32 process, globals, status;
    if (!text_services_companion_process(&process) || !cfp_get(process + 0x64, &globals) ||
        !text_services_current_process(&reference, US_TO_SYN68K(sender), &status))
        return 0;
    if (status)
        return text_services_result(call, -0x9d7);

    _Alignas(4) uint32 service = 0, type = 0, size = 0;
    const uint32 parameter[] = {event, TICK("srvi"),       TICK("cmpi"), US_TO_SYN68K(&type), US_TO_SYN68K(&service),
                                4,     US_TO_SYN68K(&size)};
    if (!cfp_import(&reference, 0x16920, "InterfaceLib", "AEGetParamPtr", parameter, NELEM(parameter), &status))
        return 0;
    bool other_component = false;
    if (!status) {
        _Alignas(32) uint32 description[5] = {0};
        const uint32 inspect[] = {CL(service), US_TO_SYN68K(description), 0, 0, 0};
        if (!cfp_import(&reference, 0x16830, "InterfaceLib", "GetComponentInfo", inspect, NELEM(inspect), &status))
            return 0;
        other_component = !status && CL(description[1]) != TICK("inpm");
    }

    const uint32 check[] = {event, CL(service)};
    if (!cfp_private(&reference, 0xc6c4, check, NELEM(check), &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);

    _Alignas(4) uint32 client = 0;
    if (!text_services_client_serial(globals, sender, receiver))
        return 0;
    const uint32 find[] = {US_TO_SYN68K(receiver), US_TO_SYN68K(&client)};
    if (!cfp_private(&reference, 0xd2c, find, NELEM(find), &status))
        return 0;
    const bool registered = !status;
    if ((registered || other_component) && CL(service)) {
        if (!text_services_add_event_client(&reference, event, CL(service), CL(client), &status))
            return 0;
        if (status)
            return text_services_result(call, (int32)status);
    }

    _Alignas(32) Byte packet[26] = {0};
    const uint32 packet_address = US_TO_SYN68K(packet);
    const uint32 deliver[] = {packet_address, other_component, registered};
    if (!cfp_write(packet_address, call->words[6]) || !cfp_write(packet_address + 4, call->words[5]) ||
        !cfp_write(packet_address + 8, call->words[4]) ||
        !toolbox_utils_write_half(packet_address + 0xc, (uint16)call->words[3]) ||
        !cfp_write(packet_address + 0xe, mode) || !cfp_write(packet_address + 0x12, reply) ||
        !cfp_write(packet_address + 0x16, event) || !cfp_private(&reference, 0x30c0, deliver, NELEM(deliver), &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);
    const uint32 send[] = {event, reply, CL(service)};
    return cfp_private(&reference, 0xd3fc, send, NELEM(send), &status) && text_services_result(call, (int32)status);
}

static int text_services_activate_components(const ROMlib_carbon_reference* reference, uint32 record, Byte* open_count,
                                             uint32* status)
{
    uint32 node;
    uint16 count;
    if (!toolbox_utils_read_half(record + 4, &count) || !cfp_get(record + 6, &node))
        return 0;
    for (int index = 0; node && index < (int16)count; ++index) {
        uint32 instance, menu;
        if (!cfp_get(node + 8, &instance) ||
            !cfp_import(reference, 0x166e0, "InterfaceLib", "ActivateTextService", &instance, 1, status))
            return 0;
        if (*status) {
            *status = (uint32)(int32)(int16)*status;
            return 1;
        }
        ++*open_count;
        if (!cfp_get(node + 0x12, &menu))
            return 0;
        if (menu) {
            const uint32 insert[] = {menu, 0};
            Byte* installed = ROMlib_carbon_guest_memory(node + 0x11, 1, 1);
            if (!installed ||
                !cfp_import(reference, 0x166f8, "InterfaceLib", "InsertMenu", insert, NELEM(insert), NULL) ||
                !cfp_import(reference, 0x16710, "InterfaceLib", "DrawMenuBar", NULL, 0, NULL))
                return 0;
            *installed = 1;
        }
        if (!cfp_get(node, &node) || !toolbox_utils_read_half(record + 4, &count))
            return 0;
    }
    return 1;
}

static int text_services_activate_script(const ROMlib_carbon_reference* reference, uint32 record, uint32* script)
{
    uint16 preferred;
    if (!toolbox_utils_read_half(record + 0x18, &preferred))
        return 0;
    if (preferred == UINT16_MAX || preferred == (uint16)*script)
        return 1;

    const uint32 options = 0x1e, current_script = 0x16;
    uint32 flags, accepted;
    if (!cfp_import(reference, 0x166b0, "InterfaceLib", "GetScriptManagerVariable", &options, 1, &flags))
        return 0;
    if (flags & 0x08000000)
        return toolbox_utils_write_half(record + 0x18, (uint16)*script) &&
               cfp_import(reference, 0x166c8, "InterfaceLib", "KeyScript", script, 1, NULL);

    *script = (uint32)(int32)(int16)preferred;
    if (!cfp_import(reference, 0x166c8, "InterfaceLib", "KeyScript", script, 1, NULL) ||
        !cfp_import(reference, 0x166b0, "InterfaceLib", "GetScriptManagerVariable", &current_script, 1, &accepted))
        return 0;
    accepted = (uint32)(int32)(int16)accepted;
    if (accepted == *script)
        return 1;
    *script = accepted;
    return toolbox_utils_write_half(record + 0x18, (uint16)*script) &&
           cfp_import(reference, 0x166c8, "InterfaceLib", "KeyScript", script, 1, NULL);
}

static int text_services_install_active_document(const ROMlib_carbon_reference* reference, uint32 globals,
                                                 uint32 handle, uint32 record, uint32 script, Byte* open_count,
                                                 uint32* status)
{
    Byte* active = ROMlib_carbon_guest_memory(record + 0x12, 1, 1);
    if (!active || !cfp_write(globals + 0x10, handle) || !cfp_write(globals + 0x14, handle))
        return 0;
    *active = 1;
    const uint32 check[] = {script, record + 0xa};
    uint32 supported;
    if (!cfp_private(reference, 0xa30, &handle, 1, NULL) ||
        !cfp_private(reference, 0x88d4, check, NELEM(check), &supported))
        return 0;
    if (supported) {
        if (!cfp_private(reference, 0x8724, &handle, 1, status))
            return 0;
        if (*status)
            return 1;
        ++*open_count;
    }
    else {
        const uint32 parked[] = {cfp_read(globals + 0xa), cfp_read(globals + 6) >> 16};
        if (parked[0] && !cfp_private(reference, 0x7354, parked, NELEM(parked), NULL))
            return 0;
    }
    const uint32 notify[] = {script, 0, handle};
    return cfp_private(reference, 0x81dc, notify, NELEM(notify), NULL);
}

static int carbon_text_services___ActivateTSMDocument(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_services_companion_reference("__ActivateTSMDocument", 0x1f3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 handle = call->words[0];
    uint32 process, globals, record, status;
    if (!text_services_companion_process(&process) || !text_services_companion_globals(process, &globals) ||
        !text_services_validate_document(&reference, handle, &record, &status))
        return 0;
    if (status)
        return text_services_result(call, (int32)status);
    Byte active;
    if (!toolbox_utils_read_byte(record + 0x12, &active))
        return 0;
    if (active)
        return text_services_result(call, noErr);

    uint32 previous;
    bool local;
    if (!cfp_get(globals + 0x10, &previous) || !text_services_companion_local_document(record, globals, &local))
        return 0;
    /* The saved transition also coordinates existing documents and the system input window. */
    if (previous || local)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 owner_high, owner_low, entry;
    Byte input_window, automatically_using_window;
    if (!cfp_get(record + 0xa, &owner_high) || !cfp_get(record + 0xe, &owner_low) ||
        !text_services_companion_process_entry(globals, owner_high, owner_low, &entry))
        return 0;
    if (entry) {
        if (!toolbox_utils_read_byte(entry + 8, &input_window) ||
            !toolbox_utils_read_byte(entry + 0xa, &automatically_using_window))
            return 0;
        if (input_window && automatically_using_window)
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }

    _Alignas(8) uint32 serial[2] = {0}, front[2] = {0};
    _Alignas(4) uint32 client = 0;
    const uint32 caller = US_TO_SYN68K(serial), front_output = US_TO_SYN68K(front);
    if (!text_services_current_process(&reference, caller, &status))
        return 0;
    if (status)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 lookup[] = {caller, US_TO_SYN68K(&client)};
    if (!cfp_import(&reference, 0x16668, "InterfaceLib", "GetFrontProcess", &front_output, 1, NULL) ||
        !cfp_private(&reference, 0x1e28, &caller, 1, NULL) ||
        !cfp_private(&reference, 0xc94, lookup, NELEM(lookup), &status))
        return 0;
    if (status || !CL(client))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    _Alignas(4) uint32 previous_script;
    uint16 previous_value;
    if (!cfp_get(globals + 6, &previous_script) || !toolbox_utils_read_half(globals + 6, &previous_value))
        return 0;
    uint32 script = (uint32)(int32)(int16)previous_value;
    previous_script = CL(previous_script);
    if (!cfp_import(&reference, 0x16698, "InterfaceLib", "HLock", &handle, 1, NULL))
        return 0;
    Byte* open_count = ROMlib_carbon_guest_memory(globals + 0x18, 1, 1);
    bool ok = open_count && cfp_get(handle, &record) && text_services_activate_script(&reference, record, &script) &&
              text_services_activate_components(&reference, record, open_count, &status);
    if (ok) {
        Byte* state = ROMlib_carbon_guest_memory(CL(client) + 8, 4, 1);
        if (state && state[2]) {
            state[2] = 0;
            state[0] = state[3];
        }
        ok = state && (status || text_services_install_active_document(&reference, globals, handle, record, script,
                                                                       open_count, &status));
    }

    const bool unlocked = cfp_import(&reference, 0x16728, "InterfaceLib", "HUnlock", &handle, 1, NULL);
    const uint32 hide[] = {US_TO_SYN68K(&previous_script), handle};
    const uint32 sync[] = {cfp_read(globals + 0x10), script};
    return ok && unlocked && cfp_private(&reference, 0x1d2c, hide, NELEM(hide), NULL) &&
           cfp_private(&reference, 0x8008, sync, NELEM(sync), NULL) && text_services_result(call, (int32)status);
}

#endif
