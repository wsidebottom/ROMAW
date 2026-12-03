/*+===================================================================
  File:      speech_recognizer.h

  Summary:   Implements recognizer grammar ownership and speech synthesis.

  Classes:   None.

  Functions: Static SpeechRecognitionLib recognizer and synthesis exports.

  Origin:    SpeechRecognition.h from Universal Interfaces 3.4.2 and
             ROMAW's Speech Manager services.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SPEECH_RECOGNIZER_H
#define ROMAW_CARBON_SPEECH_RECOGNIZER_H

enum {
    sr_bad_recognizer = -5104,
    sr_no_feedback = -5110,
    sr_no_model = -5117,
    sr_new_channel = 0x0418000c,
    sr_speak_text = 0x0624000c,
    sr_stop_speech = 0x022c000c,
    sr_get_speech_info = 0x0658000c,
};

static OSErr sr_synthesis_service(uint32_t selector, const uint32_t* arguments)
{
    uint32_t status;
    return ROMlib_speech_service(selector, arguments, &status) ? (int16_t)status : sr_unsupported;
}

static int carbon_SRNewRecognizer(ROMlib_carbon_ppc_frame* call)
{
    const sr_object* system = sr_find(call->words[0]);
    if (!system)
        return sr_saved("SRNewRecognizer", call, sr_bad_system);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    font_store32(output, 0);
    if (system->kind != sr_system)
        return font_result(call, sr_bad_system);
    if (call->words[2] && call->words[2] != TICK("dklv") && call->words[2] != TICK("ca22"))
        return font_result(call, paramErr);

    sr_object* recognizer;
    const OSErr status = sr_new(system->token, sr_recognizer, 0, 0, &recognizer);
    if (!status) {
        recognizer->feedback_mode = system->feedback_mode;
        recognizer->notification_mask = 2; /* kSRNotifyRecognitionDone */
        recognizer->search_status = 1;     /* kSRIdleRecognizer */
        recognizer->sound_source = call->words[2];
        font_store32(output, recognizer->token);
    }
    return font_result(call, status);
}

static int carbon_SRSetLanguageModel(ROMlib_carbon_ppc_frame* call)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRSetLanguageModel", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    sr_object* model = sr_find(call->words[1]);
    if (call->words[1] && (!model || model->kind != sr_model || model->system != recognizer->system))
        return font_result(call, sr_no_model);
    if (model && model->references == UINT32_MAX)
        return font_result(call, memFullErr);
    if (model && !recognizer->items) {
        recognizer->items = malloc(sizeof *recognizer->items);
        if (!recognizer->items)
            return font_result(call, memFullErr);
    }

    if (model)
        ++model->references;
    if (recognizer->count)
        --recognizer->items[0]->references;
    recognizer->count = model != NULL;
    if (model)
        recognizer->items[0] = model;
    sr_collect();
    return font_result(call, noErr);
}

static int carbon_SRGetLanguageModel(ROMlib_carbon_ppc_frame* call)
{
    const sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRGetLanguageModel", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    font_store32(output, 0);
    if (!recognizer->count)
        return font_result(call, sr_no_model);
    sr_object* model = recognizer->items[0];
    if (model->references == UINT32_MAX)
        return font_result(call, memFullErr);
    ++model->references;
    font_store32(output, model->token);
    return font_result(call, noErr);
}

static int carbon_SRSpeakText(ROMlib_carbon_ppc_frame* call)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRSpeakText", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    const uint32_t text = call->words[1], length = call->words[2];
    if ((int32_t)length < 0 || (length && (!text || !ROMlib_carbon_try_guest_memory(text, length, 0))))
        return font_result(call, paramErr);
    if (!length)
        return font_result(call, noErr);

    if (!recognizer->speech_channel) {
        _Alignas(8) uint32_t channel = 0;
        const uint32_t args[] = {0, US_TO_SYN68K(&channel)};
        const OSErr status = sr_synthesis_service(sr_new_channel, args);
        if (status)
            return font_result(call, status);
        recognizer->speech_channel = CL(channel);
    }
    const uint32_t args[] = {recognizer->speech_channel, text, length};
    return font_result(call, sr_synthesis_service(sr_speak_text, args));
}

static OSErr sr_paint_feedback(sr_object* recognizer, const Byte* text, uint32_t length, bool recognized)
{
    HIDDEN_GrafPtr previous;
    C_GetPort(&previous);
    if (!sr_feedback_window_exists(recognizer->feedback_window)) {
        Str255 title = {18, 'S', 'p', 'e', 'e', 'c', 'h', ' ', 'R', 'e', 'c', 'o', 'g', 'n', 'i', 't', 'i', 'o', 'n'};
        Rect feedback_bounds = {CW(54), CW(32), CW(112), CW(392)};
        recognizer->feedback_window = C_NewWindow(NULL, &feedback_bounds, title, TRUE, noGrowDocProc, (WindowPtr)-1, FALSE, 0);
        if (!recognizer->feedback_window) {
            C_SetPort(HIDDEN_NATIVE(previous));
            return memFullErr;
        }
    }
    WindowPtr window = recognizer->feedback_window;
    C_ShowWindow(window);
    C_SetPort(window);
    Rect content = {0, 0, CW(58), CW(360)};
    C_EraseRect(&content);
    C_TextFace(recognized ? bold : 0);
    const uint32_t visible = length < 144 ? length : 144;
    for (uint32_t line = 0; line < visible; line += 48) {
        C_MoveTo(8, 16 + 15 * (line / 48));
        C_DrawText((Ptr)(text + line), 0, visible - line < 48 ? visible - line : 48);
    }
    C_SetPort(HIDDEN_NATIVE(previous));
    return noErr;
}

static int sr_draw_feedback(ROMlib_carbon_ppc_frame* call, const char* name, bool recognized, bool speak)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved(name, call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    if (recognizer->feedback_mode != 1)
        return font_result(call, sr_no_feedback);
    const uint32_t length = call->words[2], address = call->words[1];
    const Byte* text = length && address ? ROMlib_carbon_try_guest_memory(address, length, 0) : NULL;
    if (length > INT32_MAX || (length && !text))
        return font_result(call, paramErr);

    const OSErr status = sr_paint_feedback(recognizer, text, length, recognized);
    if (!status && speak)
        return carbon_SRSpeakText(call);
    return font_result(call, status);
}

static int carbon_SRDrawText(ROMlib_carbon_ppc_frame* call)
{
    return sr_draw_feedback(call, "SRDrawText", false, false);
}

static int carbon_SRDrawRecognizedText(ROMlib_carbon_ppc_frame* call)
{
    return sr_draw_feedback(call, "SRDrawRecognizedText", true, false);
}

static int carbon_SRSpeakAndDrawText(ROMlib_carbon_ppc_frame* call)
{
    return sr_draw_feedback(call, "SRSpeakAndDrawText", false, true);
}

static int sr_process_feedback(ROMlib_carbon_ppc_frame* call, const char* name, bool beginning)
{
    sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved(name, call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    if (recognizer->feedback_mode != 1)
        return font_result(call, sr_no_feedback);
    static const Byte processing[] = "Processing";
    static const Byte failed[] = "Command not recognized";
    if (call->words[1])
        return font_result(call, sr_paint_feedback(recognizer, failed, sizeof failed - 1, true));
    if (beginning)
        return font_result(call, sr_paint_feedback(recognizer, processing, sizeof processing - 1, false));
    if (sr_feedback_window_exists(recognizer->feedback_window))
        C_HideWindow(recognizer->feedback_window);
    return font_result(call, noErr);
}

static int carbon_SRProcessBegin(ROMlib_carbon_ppc_frame* call)
{
    return sr_process_feedback(call, "SRProcessBegin", true);
}

static int carbon_SRProcessEnd(ROMlib_carbon_ppc_frame* call)
{
    return sr_process_feedback(call, "SRProcessEnd", false);
}

static int carbon_SRStopSpeech(ROMlib_carbon_ppc_frame* call)
{
    const sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRStopSpeech", call, sr_bad_recognizer);
    if (recognizer->kind != sr_recognizer)
        return font_result(call, sr_bad_recognizer);
    const uint32_t args[] = {recognizer->speech_channel};
    return font_result(call, args[0] ? sr_synthesis_service(sr_stop_speech, args) : noErr);
}

static int carbon_SRSpeechBusy(ROMlib_carbon_ppc_frame* call)
{
    const sr_object* recognizer = sr_find(call->words[0]);
    if (!recognizer)
        return sr_saved("SRSpeechBusy", call, 0);
    if (recognizer->kind != sr_recognizer || !recognizer->speech_channel)
        return font_result(call, 0);
    _Alignas(8) Byte status[8] = {0};
    const uint32_t args[] = {recognizer->speech_channel, TICK("stat"), US_TO_SYN68K(status)};
    return font_result(call, !sr_synthesis_service(sr_get_speech_info, args) && status[0] != 0);
}

#include "speech_listening.h"

static int carbon_SRIdle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    ROMlib_speech_poll();
#if defined(CYGWIN32) && defined(SYN68K)
    sr_poll_listening(false);
#endif
    if (ROMlib_carbon_load_reference("SpeechRecognitionLib", "SRIdle", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, noErr);
}

#endif
