/* Sound Input Manager recording dialog and in-memory sound resource. */
#ifndef ROMAW_CARBON_SOUND_RECORDING_H
#define ROMAW_CARBON_SOUND_RECORDING_H

enum { recorder_record = 1, recorder_stop, recorder_pause, recorder_play,
       recorder_save, recorder_cancel, recorder_status };

typedef struct {
    uint32_t reference, value, rate, compression;
    uint16_t channels, bits, level;
    uint32_t total_ms, elapsed_ms;
    EventRecord event;
    INTEGER item;
    Byte block[38];
} carbon_recording;

static int carbon_recording_call(enum sound_input_operation operation, uint32_t a, uint32_t b, uint32_t c)
{
    ROMlib_carbon_ppc_frame args = {0};
    args.words[0] = a;
    args.words[1] = b;
    args.words[2] = c;
    return ROMlib_carbon_sound_input(&args, operation) ? (int32_t)args.words[0] : -4;
}

static DialogPtr carbon_recording_dialog(uint32_t corner)
{
    static const struct {
        int16_t left, top, right, bottom;
        Byte type;
        const char* title;
    } controls[] = {
        {12, 62, 70, 84, 4, "Record"}, {76, 62, 134, 84, 4, "Stop"},
        {140, 62, 206, 84, 4, "Pause"}, {212, 62, 270, 84, 4, "Play"},
        {208, 98, 270, 120, 4, "Save"}, {136, 98, 202, 120, 4, "Cancel"},
        {12, 20, 270, 45, 136, "Ready to record"},
    };
    Byte data[256] = {0};
    data[1] = NELEM(controls) - 1;
    Byte* next = data + 2;
    for (unsigned i = 0; i < NELEM(controls); ++i) {
        const unsigned length = strlen(controls[i].title);
        Rect bounds;
        SetRect(&bounds, controls[i].left, controls[i].top, controls[i].right, controls[i].bottom);
        memcpy(next + 4, &bounds, sizeof bounds);
        next[12] = controls[i].type;
        next[13] = length;
        memcpy(next + 14, controls[i].title, length);
        next += 14 + ((length + 1) & ~1u);
    }
    Handle items = NewHandle(next - data);
    if (!items)
        return NULL;
    memcpy(STARH(items), data, next - data);
    const int left = corner == UINT32_MAX ? 100 : (int16_t)corner;
    const int top = corner == UINT32_MAX ? 100 : (int16_t)(corner >> 16);
    Rect bounds;
    SetRect(&bounds, left, top, left + 282, top + 132);
    static const Byte title[] = {12, 'R', 'e', 'c', 'o', 'r', 'd', ' ', 'S', 'o', 'u', 'n', 'd'};
    DialogPtr dialog = NewDialog(NULL, &bounds, (StringPtr)title, TRUE, dBoxProc, (WindowPtr)-1, FALSE, 0, items);
    if (!dialog)
        DisposHandle(items);
    return dialog;
}

static Handle carbon_recording_item(DialogPtr dialog, INTEGER number)
{
    INTEGER type;
    HIDDEN_Handle item;
    Rect bounds;
    GetDItem(dialog, number, &type, &item, &bounds);
    return MR(HIDDEN_RAW(item));
}

static void carbon_recording_controls(DialogPtr dialog, int recording, int paused, uint32_t captured)
{
    HiliteControl((ControlHandle)carbon_recording_item(dialog, recorder_record), recording ? 255 : 0);
    HiliteControl((ControlHandle)carbon_recording_item(dialog, recorder_stop), recording ? 0 : 255);
    ControlHandle pause = (ControlHandle)carbon_recording_item(dialog, recorder_pause);
    HiliteControl(pause, recording ? 0 : 255);
    SetCTitle(pause, (StringPtr)(paused ? "\006Resume" : "\005Pause"));
    HiliteControl((ControlHandle)carbon_recording_item(dialog, recorder_play), !recording && captured ? 0 : 255);
    HiliteControl((ControlHandle)carbon_recording_item(dialog, recorder_save), !recording && captured ? 0 : 255);
}

static void carbon_recording_meter(DialogPtr dialog, carbon_recording* recorder, uint32_t reference, bool paused)
{
    ROMlib_carbon_ppc_frame args = {0};
    args.words[0] = reference;
    args.words[2] = US_TO_SYN68K(&recorder->level);
    args.words[5] = US_TO_SYN68K(&recorder->total_ms);
    args.words[6] = US_TO_SYN68K(&recorder->elapsed_ms);
    if (!ROMlib_carbon_sound_input(&args, input_status) || args.words[0])
        return;
    const uint32_t total = CL(recorder->total_ms), elapsed = CL(recorder->elapsed_ms);
    const unsigned remaining = elapsed < total ? (total - elapsed) / 1000 : 0;
    const unsigned level = MIN(255, (unsigned)CW(recorder->level)) * 100 / 255;
    Str255 label;
    const int length = snprintf((char*)label + 1, sizeof label - 1, "%s   %u s remaining   Level %u%%",
                                paused ? "Paused" : "Recording", remaining, level);
    if (length > 0 && length < (int)sizeof label) {
        label[0] = length;
        SetIText(carbon_recording_item(dialog, recorder_status), label);
    }
}

static int carbon_recording_build_sound(const carbon_recording* recorder, const Byte* samples, uint32_t count,
                                       Handle* output)
{
    Handle sound = NewHandle(count + 84);
    if (!sound)
        return memFullErr;
    INTEGER header = 0;
    const OSErr status = SetupSndHeader(sound, CW(recorder->channels), CL(recorder->rate), CW(recorder->bits),
                                        CL(recorder->compression), 60, count, &header);
    if (status) {
        DisposHandle(sound);
        return status;
    }
    memcpy((Byte*)STARH(sound) + CW(header), samples, count);
    SetHandleSize(sound, CW(header) + count);
    if (MemError()) {
        const OSErr error = MemError();
        DisposHandle(sound);
        return error;
    }
    *output = sound;
    return noErr;
}

static int carbon_recording_result(ROMlib_carbon_ppc_frame* call, int status)
{
    call->words[0] = status;
    return 1;
}

static int carbon_SndRecord(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t quality = call->words[2];
    if (quality != TICK("good") && quality != TICK("betr") && quality != TICK("best"))
        return carbon_recording_result(call, -232);
    uint32_t* output = ROMlib_carbon_try_guest_memory(call->words[3], sizeof *output, 1);
    if (!output)
        return carbon_recording_result(call, paramErr);
    Handle provided = *output ? (Handle)SYN68K_TO_US(CL(*output)) : NULL;

    carbon_recording* recorder = (carbon_recording*)NewPtrClear(sizeof *recorder);
    if (!recorder)
        return carbon_recording_result(call, memFullErr);
    int status = carbon_recording_call(input_open, 0, 1, US_TO_SYN68K(&recorder->reference));
    if (status) {
        DisposPtr((Ptr)recorder);
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_probe_reference("InterfaceLib", "SndRecord", &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        return carbon_recording_result(call, status);
    }
    const uint32_t reference = CL(recorder->reference);
    recorder->value = CL(quality);
    status = carbon_recording_call(input_set, reference, TICK("qual"), US_TO_SYN68K(&recorder->value));
    if (!status)
        status = carbon_recording_call(input_get, reference, TICK("srat"), US_TO_SYN68K(&recorder->rate));
    if (!status)
        status = carbon_recording_call(input_get, reference, TICK("chan"), US_TO_SYN68K(&recorder->channels));
    if (!status)
        status = carbon_recording_call(input_get, reference, TICK("ssiz"), US_TO_SYN68K(&recorder->bits));
    if (!status)
        status = carbon_recording_call(input_get, reference, TICK("comp"), US_TO_SYN68K(&recorder->compression));

    const Size available = provided ? GetHandleSize(provided) : MaxBlock() - 32768;
    const Size capacity = available > 84 ? MIN(available - 84, 64 * 1024 * 1024) : 0;
    Byte* samples = !status && capacity ? (Byte*)NewPtr(capacity) : NULL;
    HIDDEN_GrafPtr saved_port;
    GetPort(&saved_port);
    DialogPtr dialog = samples ? carbon_recording_dialog(call->words[1]) : NULL;
    if (!status && !dialog)
        status = memFullErr;
    Handle result = NULL;
    uint32_t captured = 0;
    bool active = false, paused = false;
    uint32_t last_meter = 0;
    if (dialog) {
        SetPort((GrafPtr)dialog);
        carbon_recording_controls(dialog, 0, 0, 0);
    }
    while (!status && !result) {
        ROMlib_carbon_sound_input_poll();
        if (active) {
            int16_t state;
            memcpy(&state, recorder->block + 32, sizeof state);
            if ((int16_t)CW(state) <= 0) {
                uint32_t bytes;
                memcpy(&bytes, recorder->block + 4, sizeof bytes);
                active = paused = false;
                captured = CL(bytes);
                carbon_recording_controls(dialog, 0, 0, captured);
                SetIText(carbon_recording_item(dialog, recorder_status),
                         (StringPtr)(captured ? "\016Ready for Play" : "\017Nothing recorded"));
            }
            else {
                const uint32_t now = TickCount();
                if (now - last_meter >= 6) {
                    carbon_recording_meter(dialog, recorder, reference, paused);
                    last_meter = now;
                }
            }
        }
        if (!C_GetNextEvent(everyEvent, &recorder->event))
            Delay(1, NULL);
        recorder->item = 0;
        if (call->words[0]) {
            ROMlib_carbon_ppc_frame callback = {0};
            callback.words[0] = US_TO_SYN68K(dialog);
            callback.words[1] = US_TO_SYN68K(&recorder->event);
            callback.words[2] = US_TO_SYN68K(&recorder->item);
            uint32_t handled;
            if (!ROMlib_carbon_invoke_pascal(call->words[0], 0xfd0, &callback, &handled)) {
                status = paramErr;
                break;
            }
            if (!handled)
                recorder->item = 0;
        }
        if (!recorder->item && CW(recorder->event.what) == keyDown && (CL(recorder->event.message) & 0xff) == 27)
            recorder->item = CWC(recorder_cancel);
        if (!recorder->item && IsDialogEvent(&recorder->event)) {
            HIDDEN_DialogPtr selected;
            DialogSelect(&recorder->event, &selected, &recorder->item);
        }
        switch (CW(recorder->item)) {
        case recorder_record:
            if (!active) {
                memset(recorder->block, 0, sizeof recorder->block);
                memcpy(recorder->block, &recorder->reference, 4);
                uint32_t value = CL(capacity);
                memcpy(recorder->block + 12, &value, 4);
                value = CL(US_TO_SYN68K(samples));
                memcpy(recorder->block + 16, &value, 4);
                recorder->level = CWC(1);
                carbon_recording_call(input_set, reference, TICK("lmet"), US_TO_SYN68K(&recorder->level));
                status = carbon_recording_call(input_record, US_TO_SYN68K(recorder->block), 1, 0);
                active = !status;
                captured = 0;
                if (active)
                    carbon_recording_controls(dialog, 1, 0, 0);
            }
            break;
        case recorder_stop:
            if (active)
                status = carbon_recording_call(input_stop, reference, 0, 0);
            break;
        case recorder_pause:
            if (active) {
                status = carbon_recording_call(paused ? input_resume : input_pause, reference, 0, 0);
                if (!status) {
                    paused = !paused;
                    carbon_recording_controls(dialog, 1, paused, 0);
                }
            }
            break;
        case recorder_play:
            if (!active && captured) {
                Handle preview;
                status = carbon_recording_build_sound(recorder, samples, captured, &preview);
                if (!status) {
                    status = SndPlay(NULL, preview, FALSE);
                    DisposHandle(preview);
                }
            }
            break;
        case recorder_save:
            if (!active && captured)
                status = carbon_recording_build_sound(recorder, samples, captured, &result);
            break;
        case recorder_cancel:
            status = -128;
            break;
        }
    }
    const int stopped = active ? carbon_recording_call(input_stop, reference, 0, 0) : noErr;
    const int closed = carbon_recording_call(input_close, reference, 0, 0);
    if (dialog)
        DisposDialog(dialog);
    SetPort(MR(HIDDEN_RAW(saved_port)));
    if (!stopped || !closed) {
        if (samples)
            DisposPtr((Ptr)samples);
        DisposPtr((Ptr)recorder);
    }
    if (!status && result && provided) {
        const Size length = GetHandleSize(result);
        if (GetHandleSize(provided) < length)
            status = memFullErr;
        else
            memcpy(STARH(provided), STARH(result), length);
        DisposHandle(result);
    }
    else if (!status && result)
        *output = CL(US_TO_SYN68K(result));
    return carbon_recording_result(call, status);
}

#endif
