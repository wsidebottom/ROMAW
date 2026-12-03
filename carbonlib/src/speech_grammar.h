/*+===================================================================
  File:      speech_grammar.h

  Summary:   Implements Speech Recognition systems and grammar objects.

  Classes:   None.

  Functions: Static SpeechRecognitionLib export implementations.

  Origin:    SpeechRecognition.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SPEECH_GRAMMAR_H
#define ROMAW_CARBON_SPEECH_GRAMMAR_H

#include "rsys/speech.h"
#include "rsys/host_speech.h"

enum {
    sr_system = 1,
    sr_recognizer = 2,
    sr_result = 3,
    sr_model = 0x6c6d6f62,
    sr_path = 0x70617468,
    sr_phrase = 0x70687261,
    sr_word = 0x776f7264,
    sr_bad_system = -5109,
    sr_no_items = -5122,
    sr_no_item = -5123,
    sr_released = -5125,
    sr_cycle = -5129,
    sr_cant_add = -5131,
    sr_unsupported = -5199,
};

typedef struct sr_object {
    struct sr_object* next;
    uint32_t token, system, kind, references;
    uint32_t length, refcon;
    uint32_t speech_channel;
    uint32_t notification_mask;
    uint32_t notification_callback, notification_refcon;
    uint32_t search_status;
    uint32_t sound_source, audio_spec;
    bool discarding_utterance, cancel_pending;
    host_speech_recognition* listening;
    WindowPtr feedback_window;
    uint16_t feedback_mode;
    Byte enabled, optional, repeatable, rejectable;
    uint32_t rejection;
    bool marked;
    uint32_t archive_id;
    Byte* text;
    struct sr_object** items;
    size_t count;
} sr_object;

static sr_object* sr_objects;
static uint32_t sr_serial = 0xec000000;

static sr_object* sr_find(uint32_t value)
{
    for (sr_object* object = sr_objects; object; object = object->next)
        if (object->token == value)
            return object;
    return NULL;
}

static int sr_saved(const char* name, ROMlib_carbon_ppc_frame* call, OSErr status)
{
    ROMlib_carbon_reference original;
    if ((call->words[0] >> 24) != 0xec && ROMlib_carbon_load_reference("SpeechRecognitionLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, status);
}

static bool sr_feedback_window_exists(WindowPtr candidate)
{
    if (!candidate)
        return false;
    for (WindowPeek window = MR(WindowList); window; window = WINDOW_NEXT_WINDOW(window))
        if ((WindowPtr)window == candidate)
            return true;
    return false;
}

static void sr_free(sr_object* object)
{
#if defined(CYGWIN32) && defined(SYN68K)
    host_recognition_close(object->listening);
#endif
    if (object->speech_channel) {
        const uint32_t arguments[] = {object->speech_channel};
        uint32_t ignored;
        ROMlib_speech_service(0x021c000c, arguments, &ignored); /* DisposeSpeechChannel */
    }
    if (sr_feedback_window_exists(object->feedback_window))
        C_DisposeWindow(object->feedback_window);
    free(object->items);
    free(object->text);
    free(object);
}

static void sr_collect(void)
{
    bool removed;
    do {
        removed = false;
        for (sr_object** link = &sr_objects; *link;) {
            sr_object* object = *link;
            if (object->references) {
                link = &object->next;
                continue;
            }
            for (size_t i = 0; i < object->count; ++i)
                --object->items[i]->references;
            *link = object->next;
            sr_free(object);
            removed = true;
        }
    } while (removed);
}

static OSErr sr_assign_text(sr_object* object, const Byte* input, uint32_t length)
{
    if ((int32_t)length < 0 || (length && !input))
        return paramErr;
    Byte* copy = length ? malloc(length) : NULL;
    if (length && !copy)
        return memFullErr;
    if (length)
        memcpy(copy, input, length);
    free(object->text);
    object->text = copy;
    object->length = length;
    return noErr;
}

static OSErr sr_set_text(sr_object* object, uint32_t address, uint32_t length)
{
    return sr_assign_text(object, length ? ROMlib_carbon_guest_memory(address, length, 0) : NULL, length);
}

static OSErr sr_new_from_bytes(uint32_t system, uint32_t kind, const Byte* input, uint32_t length, sr_object** result)
{
    sr_object* object = sr_serial < 0xecffffff ? calloc(1, sizeof *object) : NULL;
    if (!object)
        return memFullErr;
    const OSErr status = sr_assign_text(object, input, length);
    if (status) {
        sr_free(object);
        return status;
    }
    object->token = ++sr_serial;
    object->system = system ? system : object->token;
    object->kind = kind;
    object->references = 1;
    object->enabled = true;
    object->rejection = 50;
    object->next = sr_objects;
    sr_objects = object;
    *result = object;
    return noErr;
}

static OSErr sr_new(uint32_t system, uint32_t kind, uint32_t address, uint32_t length, sr_object** result)
{
    return sr_new_from_bytes(system, kind, length ? ROMlib_carbon_guest_memory(address, length, 0) : NULL, length,
                             result);
}

static int carbon_SROpenRecognitionSystem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("SpeechRecognitionLib", "SROpenRecognitionSystem", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    Byte* result = font_output(call->words[0], 4);
    if (!result)
        return font_result(call, paramErr);
    font_store32(result, 0);
    if (call->words[1])
        return font_result(call, sr_bad_system);
    sr_object* object;
    const OSErr status = sr_new(0, sr_system, 0, 0, &object);
    if (!status)
        font_store32(result, object->token);
    return font_result(call, status);
}

static int carbon_SRCloseRecognitionSystem(ROMlib_carbon_ppc_frame* call)
{
    sr_object* system = sr_find(call->words[0]);
    if (!system)
        return sr_saved("SRCloseRecognitionSystem", call, sr_bad_system);
    if (system->kind != sr_system)
        return font_result(call, sr_bad_system);
    const uint32_t identity = system->token;
    for (sr_object** link = &sr_objects; *link;) {
        sr_object* object = *link;
        if (object->system == identity) {
            *link = object->next;
            sr_free(object);
        }
        else
            link = &object->next;
    }
    return font_result(call, noErr);
}

static int sr_create(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t kind)
{
    const sr_object* system = sr_find(call->words[0]);
    if (!system)
        return sr_saved(name, call, sr_bad_system);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    font_store32(output, 0);
    if (system->kind != sr_system)
        return font_result(call, sr_bad_system);
    sr_object* object;
    const OSErr status =
        sr_new(system->token, kind, kind == sr_path ? 0 : call->words[2], kind == sr_path ? 0 : call->words[3], &object);
    if (!status)
        font_store32(output, object->token);
    return font_result(call, status);
}

#define SR_CREATE(name, kind)                                              \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                 \
    {                                                                      \
        return sr_create(call, #name, kind);                                \
    }

SR_CREATE(SRNewLanguageModel, sr_model)
SR_CREATE(SRNewPath, sr_path)
SR_CREATE(SRNewPhrase, sr_phrase)
SR_CREATE(SRNewWord, sr_word)

#undef SR_CREATE

static int carbon_SRGetReference(ROMlib_carbon_ppc_frame* call)
{
    sr_object* object = sr_find(call->words[0]);
    if (!object)
        return sr_saved("SRGetReference", call, sr_released);
    Byte* output = font_output(call->words[1], 4);
    if (!output || object->references == UINT32_MAX)
        return font_result(call, paramErr);
    ++object->references;
    font_store32(output, object->token);
    return font_result(call, noErr);
}

static int carbon_SRReleaseObject(ROMlib_carbon_ppc_frame* call)
{
    sr_object* object = sr_find(call->words[0]);
    if (!object)
        return sr_saved("SRReleaseObject", call, sr_released);
    if (object->kind == sr_system && object->references == 1)
        return carbon_SRCloseRecognitionSystem(call);
    --object->references;
    sr_collect();
    return font_result(call, noErr);
}

static bool sr_container(const sr_object* object)
{
    return object->kind == sr_model || object->kind == sr_path || object->kind == sr_phrase;
}

static bool sr_contains(sr_object* root, const sr_object* sought)
{
    for (sr_object* object = sr_objects; object; object = object->next)
        object->marked = false;
    root->marked = true;
    bool changed;
    do {
        changed = false;
        for (sr_object* object = sr_objects; object; object = object->next) {
            if (!object->marked)
                continue;
            if (object == sought)
                return true;
            for (size_t i = 0; i < object->count; ++i)
                if (!object->items[i]->marked) {
                    object->items[i]->marked = true;
                    changed = true;
                }
        }
    } while (changed);
    return false;
}

static OSErr sr_install_item(sr_object* base, sr_object* item, size_t index, bool append)
{
    if (!sr_container(base) || !item || item->system != base->system || (item->kind == sr_system || item->kind == sr_recognizer || item->kind == sr_result) ||
        (base->kind == sr_phrase && item->kind != sr_word))
        return sr_cant_add;
    if (sr_contains(item, base))
        return sr_cycle;
    if (item->references == UINT32_MAX)
        return memFullErr;
    if (append) {
        if (base->count >= INT32_MAX / sizeof *base->items)
            return memFullErr;
        sr_object** items = realloc(base->items, (base->count + 1) * sizeof *items);
        if (!items)
            return memFullErr;
        base->items = items;
        ++base->count;
    }
    ++item->references;
    if (!append)
        --base->items[index]->references;
    base->items[index] = item;
    sr_collect();
    return noErr;
}

static void sr_remove_item(sr_object* base, size_t index)
{
    --base->items[index]->references;
    --base->count;
    memmove(base->items + index, base->items + index + 1, (base->count - index) * sizeof *base->items);
    sr_collect();
}

enum sr_edit {
    sr_add_object, sr_add_text, sr_remove_object, sr_empty, sr_change,
    sr_count, sr_get_index, sr_set_index, sr_remove_index,
};

static int sr_edit_object(ROMlib_carbon_ppc_frame* call, const char* name, enum sr_edit operation)
{
    sr_object* base = sr_find(call->words[0]);
    if (!base)
        return sr_saved(name, call, sr_released);
    const uint32_t first = call->words[1], second = call->words[2];
    if (operation == sr_change)
        return font_result(call, base->kind == sr_system || base->kind == sr_recognizer ? paramErr : sr_set_text(base, first, second));
    if (!sr_container(base))
        return font_result(call, sr_no_items);

    OSErr status = noErr;
    switch (operation) {
    case sr_add_object:
        status = sr_install_item(base, sr_find(first), base->count, true);
        break;
    case sr_add_text: {
        sr_object* item;
        status = sr_new(base->system, base->kind == sr_phrase ? sr_word : sr_phrase, first, second, &item);
        if (!status) {
            item->refcon = call->words[3];
            status = sr_install_item(base, item, base->count, true);
            --item->references;
            sr_collect();
        }
        break;
    }
    case sr_remove_object: {
        size_t index = 0;
        while (index < base->count && base->items[index]->token != first)
            ++index;
        if (index < base->count)
            sr_remove_item(base, index);
        else
            status = sr_no_item;
        break;
    }
    case sr_empty:
        for (size_t i = 0; i < base->count; ++i)
            --base->items[i]->references;
        free(base->items);
        base->items = NULL;
        base->count = 0;
        sr_collect();
        break;
    case sr_count:
    case sr_get_index: {
        Byte* output = font_output(first, 4);
        if (!output)
            status = paramErr;
        else if (operation == sr_count)
            font_store32(output, base->count);
        else if (second >= base->count)
            status = sr_no_item;
        else if (base->items[second]->references == UINT32_MAX)
            status = memFullErr;
        else {
            ++base->items[second]->references;
            font_store32(output, base->items[second]->token);
        }
        break;
    }
    case sr_set_index:
        status = second < base->count ? sr_install_item(base, sr_find(first), second, false) : sr_no_item;
        break;
    case sr_remove_index:
        if (first < base->count)
            sr_remove_item(base, first);
        else
            status = sr_no_item;
        break;
    default:
        break;
    }
    return font_result(call, status);
}

#define SR_EDIT(name, operation)                                           \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                 \
    {                                                                      \
        return sr_edit_object(call, #name, operation);                      \
    }

SR_EDIT(SRAddLanguageObject, sr_add_object)
SR_EDIT(SRAddText, sr_add_text)
SR_EDIT(SRRemoveLanguageObject, sr_remove_object)
SR_EDIT(SREmptyLanguageObject, sr_empty)
SR_EDIT(SRChangeLanguageObject, sr_change)
SR_EDIT(SRCountItems, sr_count)
SR_EDIT(SRGetIndexedItem, sr_get_index)
SR_EDIT(SRSetIndexedItem, sr_set_index)
SR_EDIT(SRRemoveIndexedItem, sr_remove_index)

#undef SR_EDIT

static int sr_recognizer_notification_property(sr_object* object, ROMlib_carbon_ppc_frame* call, bool set)
{
    enum { buffer_too_small = -5108, cant_set_property = -5111, parameter_out_of_range = -5106 };
    const uint32_t selector = call->words[1], address = call->words[2];
    const uint32_t size = selector == TICK("call") ? 8 : selector == TICK("volu") ? 2 : 4;
    if (selector == TICK("aurd") && object->sound_source != TICK("ca22"))
        return font_result(call, sr_unsupported);
    if (set) {
        if (selector == TICK("stat") || selector == TICK("volu"))
            return font_result(call, cant_set_property);
        if (selector == TICK("call") && !address) {
            object->notification_callback = object->notification_refcon = 0;
            return font_result(call, noErr);
        }
        const Byte* input = address && call->words[3] == size ?
            ROMlib_carbon_try_guest_memory(address, size, 0) : NULL;
        if (!input)
            return font_result(call, paramErr);
        const uint32_t value = font_read32(input);
        if (selector == TICK("noti")) {
            if (value & ~UINT32_C(3))
                return font_result(call, parameter_out_of_range);
            object->notification_mask = value;
        }
        else if (selector == TICK("aurd")) {
            if (object->listening)
                return font_result(call, -5113);
            if (value && !ROMlib_carbon_try_guest_memory(value, sizeof(FSSpec), 0))
                return font_result(call, paramErr);
            object->audio_spec = value;
        }
        else {
            object->notification_callback = value;
            object->notification_refcon = font_read32(input + 4);
        }
        return font_result(call, noErr);
    }

    Byte* length = font_output(call->words[3], 4);
    if (!length)
        return font_result(call, paramErr);
    const uint32_t capacity = font_read32(length);
    font_store32(length, size);
    if (!address)
        return font_result(call, noErr);
    if (capacity < size)
        return font_result(call, buffer_too_small);
    Byte* output = font_output(address, size);
    if (!output)
        return font_result(call, paramErr);
    if (selector == TICK("call")) {
        font_store32(output, object->notification_callback);
        font_store32(output + 4, object->notification_refcon);
    }
    else if (selector == TICK("volu")) {
#if defined(CYGWIN32) && defined(SYN68K)
        font_store16(output, host_recognition_input_volume(object->listening));
#else
        font_store16(output, 0);
#endif
    }
    else
        font_store32(output, selector == TICK("noti") ? object->notification_mask :
                             selector == TICK("aurd") ? object->audio_spec : object->search_status);
    return font_result(call, noErr);
}

static int sr_property(ROMlib_carbon_ppc_frame* call, bool set)
{
    sr_object* object = sr_find(call->words[0]);
    if (!object)
        return sr_saved(set ? "SRSetProperty" : "SRGetProperty", call, sr_released);
    const uint32_t selector = call->words[1], address = call->words[2];
    if (object->kind == sr_system) {
        if (selector != TICK("fbwn"))
            return font_result(call, sr_unsupported);
        if (set) {
            const Byte* input = address && call->words[3] == 2 ?
                ROMlib_carbon_try_guest_memory(address, 2, 0) : NULL;
            if (!input || font_read16(input) > 2)
                return font_result(call, paramErr);
            object->feedback_mode = font_read16(input);
            return font_result(call, noErr);
        }
        Byte* length = font_output(call->words[3], 4);
        if (!length)
            return font_result(call, paramErr);
        const uint32_t capacity = font_read32(length);
        font_store32(length, 2);
        if (address) {
            Byte* output = capacity >= 2 ? font_output(address, 2) : NULL;
            if (!output)
                return font_result(call, paramErr);
            font_store16(output, object->feedback_mode);
        }
        return font_result(call, noErr);
    }
    if (object->kind == sr_recognizer && (selector == TICK("noti") || selector == TICK("call") ||
                                         selector == TICK("stat") || selector == TICK("aurd") || selector == TICK("volu")))
        return sr_recognizer_notification_property(object, call, set);
    const bool spelling = selector == TICK("spel") || (object->kind == sr_result && selector == TICK("TEXT"));
    if (set && spelling)
        return font_result(call, object->kind == sr_result ? -5111 : sr_set_text(object, address, call->words[3]));
    Byte* flag = NULL;
    uint32_t* number = NULL;
    if (selector == TICK("enbl"))
        flag = &object->enabled;
    else if (selector == TICK("optl"))
        flag = &object->optional;
    else if (selector == TICK("rptb"))
        flag = &object->repeatable;
    else if (selector == TICK("rjbl"))
        flag = &object->rejectable;
    else if (selector == TICK("refc"))
        number = &object->refcon;
    else if (selector == TICK("rjct"))
        number = &object->rejection;
    else if (selector == TICK("lmtp") && !set)
        number = &object->kind;
    else if (!spelling)
        return font_result(call, sr_unsupported);

    const uint32_t size = spelling ? object->length : flag ? 1 : 4;
    if (set) {
        const Byte* bytes = ROMlib_carbon_guest_memory(address, size, 0);
        if (!bytes || call->words[3] != size)
            return font_result(call, paramErr);
        if (flag)
            *flag = *bytes != 0;
        else {
            const uint32_t value = font_read32(bytes);
            if (number == &object->rejection && value > 100)
                return font_result(call, paramErr);
            *number = value;
        }
        return font_result(call, noErr);
    }

    Byte* length = font_output(call->words[3], 4);
    if (!length)
        return font_result(call, paramErr);
    const uint32_t capacity = font_read32(length);
    font_store32(length, size);
    if (!address)
        return font_result(call, noErr);
    if (capacity < size)
        return font_result(call, paramErr);
    Byte* output = size ? font_output(address, size) : NULL;
    if (size && !output)
        return font_result(call, paramErr);
    if (spelling) {
        if (size)
            memcpy(output, object->text, size);
    }
    else if (flag)
        *output = *flag;
    else
        font_store32(output, *number);
    return font_result(call, noErr);
}

static int carbon_SRGetProperty(ROMlib_carbon_ppc_frame* call)
{
    return sr_property(call, false);
}

static int carbon_SRSetProperty(ROMlib_carbon_ppc_frame* call)
{
    return sr_property(call, true);
}

#endif
