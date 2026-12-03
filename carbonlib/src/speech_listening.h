/*+===================================================================
  File:      speech_listening.h

  Summary:   Speech Recognition language-model search and notification.

  Classes:   None.

  Functions: Private SpeechRecognitionLib listening and polling adapters.

  Origin:    Universal Interfaces 3.4.2 SpeechRecognition.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SPEECH_LISTENING_H
#define ROMAW_CARBON_SPEECH_LISTENING_H

#include "rsys/aiff.h"

enum {
    sr_idle_search = 1, sr_searching = 2, sr_waiting_for_client = 4,
    sr_notify_begin = 1, sr_notify_done = 2,
    sr_already_listening = -5114, sr_not_listening = -5115, sr_model_mismatch = -5116,
    sr_no_pending_utterance = -5118, sr_canceled = -5119, sr_no_recognition = -5120,
    sr_source_disconnected = -5132,
};

#if defined(CYGWIN32) && defined(SYN68K)

static int sr_read_audio(void* context, uint32_t offset, void* buffer, uint32_t length)
{
    const INTEGER file = *(const INTEGER*)context;
    LONGINT count = length;
    return !SetFPos(file, fsFromStart, offset) && !FSRead(file, &count, buffer) && count == (LONGINT)length;
}

static OSErr sr_recorded_audio(uint32_t address, int16_t** pcm, size_t* samples)
{
    const FSSpec* requested = address ? ROMlib_carbon_try_guest_memory(address, sizeof(FSSpec), 0) : NULL;
    if (!requested)
        return sr_source_disconnected;
    FSSpec spec = *requested;
    INTEGER ref;
    OSErr status = C_FSpOpenDF(&spec, fsRdPerm, &ref);
    if (status)
        return status;
    INTEGER file = CW(ref);
    LONGINT length = 0;
    aiff_info info;
    status = GetEOF(file, &length);
    if (!status && (length < 0 || aiff_parse(sr_read_audio, &file, length, &info) ||
                    info.channels != 1 || info.bits != 16 || info.rate != (22050u << 16) ||
                    info.compression || !info.frames))
        status = sr_source_disconnected;
    int16_t* data = NULL;
    if (!status) {
        data = malloc(info.input_size);
        if (!data)
            status = memFullErr;
        else if (!sr_read_audio(&file, info.offset, data, info.input_size))
            status = ioErr;
    }
    const OSErr close_status = FSClose(file);
    if (!status)
        status = close_status;
    if (status) {
        free(data);
        return status;
    }
    if (!info.little_endian)
        for (uint32_t i = 0; i < info.frames; ++i)
            data[i] = (int16_t)CW(data[i]);
    *pcm = data;
    *samples = info.frames;
    return noErr;
}

typedef struct sr_host_rule {
    struct sr_host_rule* next;
    uint32_t token;
    void* state;
} sr_host_rule;

static void* sr_compile_rule(host_speech_recognition* engine, const sr_object* object, unsigned depth,
                             sr_host_rule** rules)
{
    if (depth >= 64)
        return NULL;
    for (const sr_host_rule* rule = *rules; rule; rule = rule->next)
        if (rule->token == object->token)
            return rule->state;
    sr_host_rule* current = malloc(sizeof *current);
    if (!current)
        return NULL;
    *current = (sr_host_rule){*rules, object->token, host_recognition_rule(engine, object->token, !depth)};
    *rules = current;
    void* first = current->state;
    if (!first)
        return NULL;

    if (object->kind == sr_model) {
        bool alternatives = false;
        for (size_t i = 0; i < object->count; ++i) {
            if (!object->items[i]->enabled)
                continue;
            void* choice = sr_compile_rule(engine, object->items[i], depth + 1, rules);
            if (!choice || !host_recognition_link(engine, first, NULL, choice))
                return NULL;
            alternatives = true;
        }
        return alternatives ? first : NULL;
    }

    void* state = first;
    unsigned phrases = 0;
    for (size_t i = 0; i < object->count; ++i)
        phrases += object->items[i]->enabled != 0;
    if (object->length) {
        void* next = phrases ? host_recognition_state(engine, first) : NULL;
        if ((phrases && !next) ||
            !host_recognition_word(engine, state, next, (const char*)object->text, object->length))
            return NULL;
        state = next;
    }
    else if (!phrases)
        return NULL;
    for (size_t i = 0; i < object->count; ++i) {
        const sr_object* item = object->items[i];
        if (!item->enabled)
            continue;
        void* next = --phrases ? host_recognition_state(engine, first) : NULL;
        void* rule = sr_compile_rule(engine, item, depth + 1, rules);
        if ((phrases && !next) || !rule || !host_recognition_link(engine, state, next, rule) ||
            (item->optional && !host_recognition_word(engine, state, next, NULL, 0)) ||
            (item->repeatable && !host_recognition_link(engine, state, state, rule)))
            return NULL;
        state = next;
    }
    return first;
}

static OSErr sr_start_engine(sr_object* recognizer)
{
    int16_t* pcm = NULL;
    size_t samples = 0;
    if (recognizer->sound_source == TICK("ca22")) {
        const OSErr status = sr_recorded_audio(recognizer->audio_spec, &pcm, &samples);
        if (status)
            return status;
    }
    host_speech_recognition* engine = host_recognition_open(pcm, samples);
    free(pcm);
    if (!engine)
        return sr_source_disconnected;
    sr_host_rule* rules = NULL;
    const sr_object* model = recognizer->items[0];
    const bool compiled = model->enabled && sr_compile_rule(engine, model, 0, &rules) != NULL;
    while (rules) {
        sr_host_rule* previous = rules;
        rules = rules->next;
        free(previous);
    }
    if (!compiled || !host_recognition_start(engine, model->token)) {
        host_recognition_close(engine);
        return sr_model_mismatch;
    }
    recognizer->listening = engine;
    recognizer->search_status = sr_idle_search;
    recognizer->discarding_utterance = recognizer->cancel_pending = false;
    return noErr;
}

static bool sr_notify(sr_object* recognizer, uint32_t what, uint32_t result, OSErr status, uint32_t background_vector)
{
    if (!(recognizer->notification_mask & what))
        return false;
    if (recognizer->notification_callback) {
        _Alignas(16) uint32_t args[] = {CL(what), CL(result), CL(recognizer->token),
                                      CL((uint32_t)(uint16_t)status << 16), CL(recognizer->notification_refcon)};
        const uint32_t argument = US_TO_SYN68K(args);
        uint32_t ignored;
        if (background_vector)
            return ROMlib_carbon_invoke_callback(SYN68K_TO_US(background_vector), &argument, 1, &ignored);
        ROMlib_carbon_ppc_frame call = {.words = {argument}};
        return ROMlib_carbon_invoke_pascal(recognizer->notification_callback, 0xc0, &call, &ignored);
    }

    ProcessSerialNumber process;
    AppleEvent target = {0}, event = {0}, reply = {0};
    uint32_t token = CL(recognizer->token), result_token = CL(result);
    INTEGER error = CW(status);
    OSErr sent = C_GetCurrentProcess(&process);
    if (!sent)
        sent = C_AECreateDesc(typeProcessSerialNumber, (Ptr)&process, sizeof process, &target);
    if (!sent)
        sent = C_AECreateAppleEvent(TICK("sprc"), what == sr_notify_begin ? TICK("srbd") : TICK("srsd"),
                                    &target, -1, 0, &event);
    if (!sent)
        sent = C_AEPutKeyPtr(&event, TICK("krec"), TICK("trec"), (Ptr)&token, sizeof token);
    if (!sent && what == sr_notify_done)
        sent = C_AEPutKeyPtr(&event, TICK("ksst"), TICK("shor"), (Ptr)&error, sizeof error);
    if (!sent && result)
        sent = C_AEPutKeyPtr(&event, TICK("kspr"), TICK("tspr"), (Ptr)&result_token, sizeof result_token);
    if (!sent)
        sent = C_AESend(&event, &reply, kAENoReply, 0, -1, NULL, NULL);
    C_AEDisposeDesc(&reply);
    C_AEDisposeDesc(&event);
    C_AEDisposeDesc(&target);
    return !sent;
}

static void sr_poll_recognizer(sr_object* recognizer, bool background)
{
    if (!recognizer->listening || recognizer->search_status == sr_waiting_for_client)
        return;
    uint32_t background_vector = 0;
    if (background && recognizer->notification_callback) {
        background_vector = ROMlib_carbon_ppc_callback_vector(recognizer->notification_callback);
        /* A 68K descriptor still needs the ordinary Mixed Mode bridge, so
           leave its pending events for the client's next SRIdle call. */
        if (!background_vector)
            return;
    }
    if (recognizer->cancel_pending) {
        recognizer->cancel_pending = false;
        sr_notify(recognizer, sr_notify_done, 0, sr_canceled, background_vector);
        return;
    }
    char* text;
    size_t length;
    const host_recognition_event event = host_recognition_next(recognizer->listening, &text, &length);
    switch (event) {
    case host_recognition_begin:
        if (!recognizer->discarding_utterance) {
            const bool gated = (recognizer->notification_mask & sr_notify_begin) != 0;
            recognizer->search_status = gated ? sr_waiting_for_client : sr_searching;
            const uint32_t token = recognizer->token;
            if (gated && !sr_notify(recognizer, sr_notify_begin, 0, noErr, background_vector)) {
                sr_object* current = sr_find(token);
                if (current && current->search_status == sr_waiting_for_client)
                    current->search_status = sr_searching;
            }
        }
        break;
    case host_recognition_match:
    case host_recognition_rejected: {
        const bool discarded = recognizer->discarding_utterance;
        recognizer->discarding_utterance = false;
        recognizer->search_status = sr_idle_search;
        if (discarded || !(recognizer->notification_mask & sr_notify_done))
            break;
        sr_object* result = NULL;
        const OSErr status = event == host_recognition_match && length <= INT32_MAX ?
            sr_new_from_bytes(recognizer->system, sr_result, (const Byte*)text, (uint32_t)length, &result) :
            sr_no_recognition;
        const uint32_t token = result ? result->token : 0;
        if (!sr_notify(recognizer, sr_notify_done, token, status, background_vector)) {
            result = sr_find(token);
            if (result) {
                --result->references;
                sr_collect();
            }
        }
        break;
    }
    case host_recognition_end:
    case host_recognition_failed:
        host_recognition_close(recognizer->listening);
        recognizer->listening = NULL;
        recognizer->search_status = sr_idle_search;
        if (event == host_recognition_failed)
            sr_notify(recognizer, sr_notify_done, 0, sr_source_disconnected, background_vector);
        break;
    default:
        break;
    }
    free(text);
}

static void sr_poll_listening(bool background)
{
    static bool polling;
    if (polling)
        return;
    polling = true;
    /* A notification can dispose this recognizer or its entire system.
       Walk by token so no iterator dereferences a released speech object. */
    uint32_t before = sr_serial + 1;
    for (;;) {
        sr_object* item = sr_objects;
        while (item && (item->token >= before || !item->listening))
            item = item->next;
        if (!item)
            break;
        before = item->token;
        sr_poll_recognizer(item, background);
    }
    polling = false;
}

#endif

void ROMlib_carbon_poll_speech_recognizers(void)
{
#if defined(CYGWIN32) && defined(SYN68K)
    sr_poll_listening(true);
#endif
}

void ROMlib_carbon_speech_stop_recognizers(void)
{
#if defined(CYGWIN32) && defined(SYN68K)
    for (sr_object* object = sr_objects; object; object = object->next) {
        if (!object->listening)
            continue;
        host_recognition_close(object->listening);
        object->listening = NULL;
        object->search_status = sr_idle_search;
        object->discarding_utterance = object->cancel_pending = false;
    }
#endif
}

static int carbon_SRStartListening(ROMlib_carbon_ppc_frame* call)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRStartListening", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    if (recognizer->listening)
        return font_result(call, sr_already_listening);
    if (!recognizer->count)
        return font_result(call, sr_no_model);
#if defined(CYGWIN32) && defined(SYN68K)
    return font_result(call, sr_start_engine(recognizer));
#else
    return font_result(call, sr_source_disconnected);
#endif
}

static int carbon_SRStopListening(ROMlib_carbon_ppc_frame* call)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRStopListening", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    if (!recognizer->listening)
        return font_result(call, sr_not_listening);
#if defined(CYGWIN32) && defined(SYN68K)
    host_recognition_close(recognizer->listening);
    recognizer->listening = NULL;
    recognizer->search_status = sr_idle_search;
    recognizer->discarding_utterance = recognizer->cancel_pending = false;
#endif
    return font_result(call, noErr);
}

static int sr_finish_search_notification(ROMlib_carbon_ppc_frame* call, bool cancel)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved(cancel ? "SRCancelRecognition" : "SRContinueRecognition", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    if (recognizer->search_status != sr_waiting_for_client &&
        (!cancel || recognizer->search_status != sr_searching))
        return font_result(call, sr_no_pending_utterance);
    recognizer->search_status = cancel ? sr_idle_search : sr_searching;
    recognizer->discarding_utterance = recognizer->cancel_pending = cancel;
    return font_result(call, noErr);
}

static int carbon_SRCancelRecognition(ROMlib_carbon_ppc_frame* call)
{
    return sr_finish_search_notification(call, true);
}

static int carbon_SRContinueRecognition(ROMlib_carbon_ppc_frame* call)
{
    return sr_finish_search_notification(call, false);
}

#endif
