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

#endif
