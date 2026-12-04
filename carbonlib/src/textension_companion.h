/*+===================================================================
  File:      textension_companion.h

  Summary:   Native Classic and Carbon Textension operations.

  Classes:   None.

  Functions: Private Textension PowerPC frame handlers.

  Origin:    System 9 Textension and CarbonLib Textension_CL fragments.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TEXTENSION_COMPANION_H
#define ROMAW_CARBON_TEXTENSION_COMPANION_H

static int textension_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                          ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Textension", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x5e630 && reference->toc &&
        reference->toc_offset == 0xaf0 && reference->toc_size == 0x57b8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static uint32 textension_companion_toc(const ROMlib_carbon_reference* reference)
{
    return US_TO_SYN68K(reference->toc);
}

static int textension_companion_result(ROMlib_carbon_ppc_frame* call, uint32 value)
{
    call->words[0] = value;
    return 1;
}

static int textension_companion_document(uint32 object, uint32* document)
{
    return cfp_get(object + 2, document) && *document;
}

static int textension_companion_selection(uint32 object, uint32* editor, uint32 range[2])
{
    uint32 document;
    return textension_companion_document(object, &document) && cfp_get(document + 0x22, editor) && *editor &&
           cfp_get(*editor + 0x48, &range[0]) && cfp_get(*editor + 0x4e, &range[1]);
}

static int carbon_textension_TXNIsObjectAttachedToWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNIsObjectAttachedToWindow", 0x1263c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 window = 0;
    if (call->words[0] && !cfp_get(call->words[0] + 0xa, &window))
        return 0;
    return textension_companion_result(call, window != 0);
}

static int carbon_textension_TXNDataSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDataSize", 0x160b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, 0);
    uint32 document, location;
    return textension_companion_document(call->words[0], &document) && cfp_get(document + 0xc, &location) &&
           cfp_get(location + 6, &call->words[0]);
}

static int carbon_textension_TXNGetLineCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetLineCount", 0x19188, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, layout, line_index;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x26, &layout) ||
        !cfp_get(layout + 0x2a, &line_index) || !cfp_write(call->words[1], line_index + 1))
        return 0;
    return textension_companion_result(call, noErr);
}

static int carbon_textension_TXNGetChangeCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetChangeCount", 0x13844, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, 0);
    uint32 edits;
    if (!cfp_get(object + 0xf6, &edits))
        return 0;
    if (edits)
        return textension_companion_result(call, edits);

    Byte count_editing;
    if (!toolbox_utils_read_byte(object + 0xa3, &count_editing))
        return 0;
    if (count_editing) {
        uint32 document, pending_start;
        if (!textension_companion_document(object, &document) || !cfp_get(document + 0x3a, &pending_start))
            return 0;
        edits = (int32)pending_start >= 0;
    }
    return textension_companion_result(call, edits);
}

static int carbon_textension_TXNIsSelectionEmpty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNIsSelectionEmpty", 0x13da8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, true);
    uint32 editor, range[2];
    if (!textension_companion_selection(call->words[0], &editor, range))
        return 0;
    return textension_companion_result(call, range[0] == range[1]);
}

static int carbon_textension_TXNGetSelection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetSelection", 0x126ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 editor, range[2], data_type;
    if (!textension_companion_selection(object, &editor, range) || !cfp_get(object + 0xaa, &data_type))
        return 0;
    if (data_type == 2) {
        const uint32 toc = textension_companion_toc(&reference);
        uint32 offsets_flag;
        Byte on;
        if (!cfp_get(toc - 0x268, &offsets_flag) || !toolbox_utils_read_byte(offsets_flag, &on))
            return 0;
        if (!on) {
            // This earlier Textension passes sorted Unicode positions to its byte-offset conversion.
            const bool reversed = range[0] > range[1];
            _Alignas(8) uint32 source[] = {CL(range[reversed]), CL(range[!reversed])};
            _Alignas(8) uint32 result[] = {source[0], source[1]};
            uint32 converter;
            if (!cfp_get(toc - 0x214, &converter))
                return 0;
            const uint32 arguments[] = {converter, object, US_TO_SYN68K(source), US_TO_SYN68K(result)};
            if (!cfp_private(&reference, 0x51aa8, arguments, NELEM(arguments), NULL))
                return 0;
            range[0] = CL(result[reversed]);
            range[1] = CL(result[!reversed]);
        }
    }
    return (!call->words[1] || cfp_write(call->words[1], range[0])) &&
           (!call->words[2] || cfp_write(call->words[2], range[1]));
}

static int carbon_textension_TXNGetViewRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetViewRect", 0x16084, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return 1;
    uint32 document, view, source;
    Byte view_has_rect, screen_layout;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x1e, &view) ||
        !toolbox_utils_read_byte(view + 0x35, &view_has_rect) ||
        !toolbox_utils_read_byte(textension_companion_toc(&reference) + 0x49ec, &screen_layout))
        return 0;
    if (view_has_rect && !screen_layout) {
        source = view + 0x36;
    }
    else {
        uint32 view_port, port, visible_region;
        if (!cfp_get(view + 0xe, &view_port) || !cfp_private(&reference, 0x20d60, &view_port, 1, &port) ||
            !cfp_get(port + 0x1c, &visible_region) || !cfp_get(visible_region, &source))
            return 0;
        source += 2;
    }
    const void* rect = ROMlib_carbon_guest_memory(source, sizeof(Rect), 0);
    void* output = ROMlib_carbon_guest_memory(call->words[1], sizeof(Rect), 1);
    if (!rect || !output)
        return 0;
    memmove(output, rect, sizeof(Rect));
    return 1;
}

static int carbon_textension_TXNGetSleepTicks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetSleepTicks", 0x134a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, INT32_MAX);
    uint32 editor, range[2];
    if (!textension_companion_selection(call->words[0], &editor, range))
        return 0;
    if (range[0] == range[1])
        return cfp_get(textension_companion_toc(&reference) + 0x56dc, &call->words[0]);
    return cfp_private(&reference, 0x43c28, &editor, 1, &call->words[0]);
}

static int carbon_textension_TXNVersionInformation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNVersionInformation", 0x18e3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 flags = call->words[0];
    if (flags) {
        if (!cfp_write(flags, 0))
            return 0;
        _Alignas(8) uint32 atsu_version = 0;
        const uint32 arguments[] = {TICK("uisv"), US_TO_SYN68K(&atsu_version)};
        uint32 status;
        if (!cfp_private(&reference, 0x5bc94, arguments, NELEM(arguments), &status))
            return 0;
        if (!status && (int32)CL(atsu_version) >= 0x30000 && !cfp_write(flags, 1))
            return 0;
    }
    return textension_companion_result(call, 0x10000);
}

static int carbon_textension_TXNGetFontMenuHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetFontMenuHandle", 0x19094, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 menu_object = call->words[0], output = call->words[1];
    if (!menu_object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 menu;
    if (output && (!cfp_get(menu_object + 2, &menu) || !cfp_write(output, menu)))
        return 0;
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNGetFontDefaults(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetFontDefaults", 0x18cb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, fonts, count;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x14, &fonts) || !fonts ||
        !cfp_get(fonts + 6, &count) || !cfp_write(call->words[1], count))
        return 0;
    if (count && call->words[2]) {
        uint32 handle, data;
        if (count > UINT32_MAX / 14 || !cfp_get(fonts + 0xc, &handle) || !cfp_get(handle, &data))
            return 0;
        const size_t bytes = (size_t)count * 14;
        const void* defaults = ROMlib_carbon_guest_memory(data, bytes, 0);
        void* output = ROMlib_carbon_guest_memory(call->words[2], bytes, 1);
        if (!defaults || !output)
            return 0;
        memmove(output, defaults, bytes);
    }
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNGetDataFilter(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetDataFilter", 0x49cb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], filter_out = call->words[1], context_out = call->words[2];
    if (!object || !filter_out || !context_out)
        return textension_companion_result(call, (int32)paramErr);
    uint32 filter, context;
    if (!cfp_get(object + 0x120, &context) || !cfp_write(context_out, context) || !cfp_get(object + 0x11c, &filter) ||
        !cfp_write(filter_out, filter))
        return 0;
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNSetDataFilter(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetDataFilter", 0x49c30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], filter = call->words[1], context = call->words[2];
    if (!object || (filter && !context))
        return textension_companion_result(call, (int32)paramErr);
    Byte enabled;
    if (!toolbox_utils_read_byte(textension_companion_toc(&reference) + 0x3f58, &enabled))
        return 0;
    uint32 document;
    if (enabled && !textension_companion_document(object, &document))
        return 0;
    if (!cfp_write(object + 0x11c, filter) || !cfp_write(object + 0x120, filter ? context : 0))
        return 0;
    if (enabled && !cfp_write(document + 0x60, filter ? object : 0))
        return 0;
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int textension_companion_virtual(uint32 object, unsigned slot, const uint32* arguments, unsigned count,
                                        uint32* result)
{
    uint32 vtable, callback;
    return cfp_get(object, &vtable) && vtable && cfp_get(vtable + slot, &callback) && callback &&
           cfp_callback(callback, arguments, count, result);
}

static int textension_companion_pending_edit(uint32 object, uint32* document, bool* pending)
{
    uint32 start;
    if (!textension_companion_document(object, document) || !cfp_get(*document + 0x3a, &start))
        return 0;
    *pending = (int32)start >= 0;
    return 1;
}

static bool textension_companion_history_action(uint32 record, bool undo, uint32* action)
{
    uint16 kind;
    if (!toolbox_utils_read_half(record + 0xa, &kind))
        return false;
    switch (kind) {
    case 1:
        *action = 0;
        break;
    case 2:
        *action = 1;
        break;
    case 4:
        *action = 2;
        break;
    case 8:
        *action = 3;
        break;
    case 0x10: {
        uint32 attribute;
        if (!cfp_get(record + 0x1e, &attribute))
            return false;
        switch (attribute) {
        case 0x666f6e74: /* font */
            *action = 4;
            break;
        case 0x6b6c6f72: /* klor */
            *action = 5;
            break;
        case 0x73697a65: /* size */
            *action = 6;
            break;
        case 0x66616365: /* face */
            *action = 7;
            break;
        case 0x61746665: /* atfe */
            *action = 13;
            break;
        case 0x61747661: /* atva */
            *action = 14;
            break;
        default:
            *action = 0x400;
            break;
        }
        break;
    }
    case 0x80:
        *action = 12;
        break;
    case 0x100:
        *action = 0;
        break;
    case 0x200: {
        Byte phase, alignment;
        if (!toolbox_utils_read_byte(record + 0xd, &phase) ||
            !toolbox_utils_read_byte(record + (phase == 2 && undo ? 0xe : 0x22), &alignment))
            return false;
        switch (alignment) {
        case 2:
            *action = 10;
            break;
        case 4:
            *action = 9;
            break;
        case 8:
        case 16:
            *action = 0x400;
            break;
        default:
            *action = 8;
            break;
        }
        break;
    }
    case 0x1389: {
        Byte forward;
        if (!toolbox_utils_read_byte(record + 0x62, &forward))
            return false;
        *action = 11 + (forward != 0);
        break;
    }
    default:
        *action = 0x400;
        break;
    }
    return true;
}

static int textension_companion_can_history(ROMlib_carbon_ppc_frame* call, bool undo)
{
    const char* name = undo ? "TXNCanUndo" : "TXNCanRedo";
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference(name, undo ? 0x135e0 : 0x13638, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (output && !cfp_write(output, 0x400))
        return 0;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, false);
    uint32 document;
    bool pending;
    if (undo) {
        if (!textension_companion_pending_edit(object, &document, &pending))
            return 0;
        if (pending)
            return textension_companion_result(call, true);
    }
    uint32 record;
    if (!cfp_get(object + 0x118, &record))
        return 0;
    if (!record)
        return textension_companion_result(call, false);
    Byte active, phase;
    if (!toolbox_utils_read_byte(record + 0xc, &active) || !toolbox_utils_read_byte(record + 0xd, &phase))
        return 0;
    if (!active)
        return textension_companion_result(call, false);
    if (undo ? phase != 1 : phase == 1) {
        if (!cfp_get(record + (undo ? 0x10 : 0x14), &record))
            return 0;
        if (!record)
            return textension_companion_result(call, false);
    }
    else if (!undo && phase != 2) {
        // Experimental undo records may encode additional history phases.
        return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    uint32 action;
    if (output && (!textension_companion_history_action(record, undo, &action) || !cfp_write(output, action)))
        return 0;
    return textension_companion_result(call, true);
}

static int carbon_textension_TXNCanUndo(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_can_history(call, true);
}

static int carbon_textension_TXNCanRedo(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_can_history(call, false);
}

static int textension_companion_apply_history(ROMlib_carbon_ppc_frame* call, bool undo)
{
    const char* name = undo ? "TXNUndo" : "TXNRedo";
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference(name, undo ? 0x13690 : 0x136c0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    Byte count_editing;
    if (!toolbox_utils_read_byte(object + 0xa3, &count_editing))
        return 0;
    if (count_editing) {
        uint32 document;
        bool pending;
        if (!textension_companion_pending_edit(object, &document, &pending))
            return 0;
        if (pending && !cfp_private(&reference, 0x44c74, &document, 1, NULL))
            return 0;
    }
    uint32 record;
    if (!cfp_get(object + 0x118, &record))
        return 0;
    if (!record)
        return 1;
    Byte phase;
    if (!toolbox_utils_read_byte(record + 0xd, &phase))
        return 0;
    if (undo != (phase == 1)) {
        if (!cfp_get(record + (undo ? 0x10 : 0x14), &record))
            return 0;
        if (!record)
            return 1;
        if (!cfp_write(object + 0x118, record))
            return 0;
    }
    return cfp_private(&reference, 0x1b368, &object, 1, NULL);
}

static int carbon_textension_TXNUndo(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_apply_history(call, true);
}

static int carbon_textension_TXNRedo(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_apply_history(call, false);
}

static int carbon_textension_TXNEmptyUndoStack(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNEmptyUndoStack", 0x19200, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 record;
    if (!cfp_get(object + 0x118, &record))
        return 0;
    if (!record)
        return 1;

    const uint32 initial_record = record;
    uint32 previous;
    for (;;) {
        if (!cfp_get(record + 0x10, &previous))
            return 0;
        if (!previous)
            break;
        uint32 forward;
        if (previous == record || previous == initial_record || !cfp_get(previous + 0x14, &forward) ||
            forward != record)
            return ROMlib_carbon_report_failure("Inconsistent Textension undo history");
        record = previous;
    }
    if (!cfp_write(object + 0x118, record))
        return 0;
    while (record) {
        uint32 next;
        if (!cfp_get(record + 0x14, &next))
            return 0;
        if (next) {
            uint32 previous_record;
            if (next == record || !cfp_get(next + 0x10, &previous_record) || previous_record != record)
                return ROMlib_carbon_report_failure("Inconsistent Textension undo history");
        }
        if (!textension_companion_virtual(record, 0, &record, 1, NULL) ||
            !cfp_private(&reference, 0x39fc4, &record, 1, NULL))
            return 0;
        if ((next && !cfp_write(next + 0x10, 0)) || !cfp_write(object + 0x118, next))
            return 0;
        record = next;
    }
    return toolbox_utils_write_half(object + 0xa8, 0);
}

static int carbon_textension_TXNSelectAll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSelectAll", 0x132dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return 1;
    uint32 document, storage, length;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0xc, &storage) ||
        !cfp_get(storage + 6, &length))
        return 0;
    _Alignas(8) Byte selection[12] = {0};
    const uint32 encoded_length = CL(length);
    memcpy(selection + 6, &encoded_length, sizeof(encoded_length));
    selection[0xa] = 1;
    const uint32 arguments[] = {document, US_TO_SYN68K(selection), 1, 1};
    return textension_companion_virtual(document, 0x2c, arguments, NELEM(arguments), NULL);
}

static int textension_companion_force_update(const ROMlib_carbon_reference* reference, uint32 object, uint32 document)
{
    uint32 layout;
    Byte horizontal, vertical, grow_box, corner;
    if (!cfp_get(document + 0x1e, &layout) || !toolbox_utils_read_byte(object + 8, &horizontal) ||
        !toolbox_utils_read_byte(object + 7, &vertical) || !toolbox_utils_read_byte(object + 0x9f, &corner) ||
        !toolbox_utils_read_byte(object + 6, &grow_box))
        return 0;
    _Alignas(8) Rect bounds;
    const uint32 view[] = {layout, US_TO_SYN68K(&bounds)};
    if (!cfp_private(reference, 0x21dac, view, NELEM(view), NULL))
        return 0;
    if (horizontal || corner)
        bounds.bottom = CW((int16)((uint16)CW(bounds.bottom) + 15));
    if (vertical || corner)
        bounds.right = CW((int16)((uint16)CW(bounds.right) + 15));
    if (!grow_box)
        return 1;

    _Alignas(8) uint32 saved_port = 0;
    const uint32 port_address = US_TO_SYN68K(&saved_port);
    uint32 port;
    if (!cfp_private(reference, 0x5be74, &port_address, 1, NULL) ||
        !cfp_private(reference, 0x20d60, &document, 1, &port) || !cfp_private(reference, 0x5bd6c, &port, 1, NULL))
        return 0;
    const int invalidated = cfp_private(reference, 0x5c324, view + 1, 1, NULL);
    const uint32 previous = CL(saved_port);
    return cfp_private(reference, 0x5bd6c, &previous, 1, NULL) && invalidated;
}

static int carbon_textension_TXNForceUpdate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNForceUpdate", 0x13474, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 document;
    return !call->words[0] || (textension_companion_document(call->words[0], &document) &&
                               textension_companion_force_update(&reference, call->words[0], document));
}

static int carbon_textension_TXNSetBackground(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetBackground", 0x18d30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], background = call->words[1];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    Byte read_only;
    if (!toolbox_utils_read_byte(object + 0xa0, &read_only))
        return 0;
    if (read_only)
        return textension_companion_result(call, (uint32)-0x1482);
    uint32 document, layout;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout))
        return 0;
    if (!layout)
        return textension_companion_result(call, noErr);
    uint32 kind;
    if (!cfp_get(background, &kind))
        return 0;
    if (kind != 1)
        return textension_companion_result(call, (int32)paramErr);

    const void* color = ROMlib_carbon_guest_memory(background + 4, sizeof(RGBColor), 0);
    void* destination = ROMlib_carbon_guest_memory(layout + 0x1e, sizeof(RGBColor), 1);
    const uint32 dirty = textension_companion_toc(&reference) + 0x3148;
    uint16 flags;
    if (!color || !destination || !toolbox_utils_read_half(dirty, &flags))
        return 0;
    memmove(destination, color, sizeof(RGBColor));
    if (!cfp_write(layout + 0x1a, 1) || !toolbox_utils_write_half(dirty, flags | 0x80) ||
        !textension_companion_force_update(&reference, object, document))
        return 0;
    return textension_companion_result(call, noErr);
}

static int carbon_textension_TXNFocus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNFocus", 0x13308, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 window;
    if (!cfp_get(object + 0xa, &window))
        return 0;
    if (!window)
        return 1;
    uint32 document;
    if (!textension_companion_document(object, &document))
        return 0;
    const Byte focus = (Byte)call->words[1];
    const uint32 arguments[] = {document, focus, 1};
    if (!textension_companion_virtual(document, 0x28, arguments, NELEM(arguments), NULL))
        return 0;
    Byte* previous = ROMlib_carbon_guest_memory(object + 0x9d, 1, 1);
    if (!previous)
        return 0;
    if (*previous == focus)
        return 1;
    *previous = focus;
    Byte active;
    if (!toolbox_utils_read_byte(object + 0xa6, &active))
        return 0;
    const uint32 display[] = {object, active};
    return cfp_private(&reference, 0x1df80, display, NELEM(display), NULL);
}

static int carbon_textension_TXNActivate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNActivate", 0x18df8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    const Byte active = (Byte)call->words[2];
    Byte* state = ROMlib_carbon_guest_memory(object + 0xa6, 1, 1);
    if (!state)
        return 0;
    *state = active;
    const uint32 display[] = {object, active};
    if (!cfp_private(&reference, 0x1df80, display, NELEM(display), NULL))
        return 0;
    if (!active) {
        uint32 document, editor;
        if (!textension_companion_document(object, &document) || !cfp_get(document + 0x22, &editor))
            return 0;
        const uint32 caret[] = {editor, 0, 1};
        if (!cfp_private(&reference, 0x43830, caret, NELEM(caret), NULL))
            return 0;
    }
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int textension_companion_shared_scrap(const ROMlib_carbon_reference* reference, bool check, uint32* scrap)
{
    const uint32 toc = textension_companion_toc(reference);
    uint32 slot = toc + 0x3ab4;
    if (!check && !cfp_get(toc - 0x198, &slot))
        return 0;
    if (!cfp_get(slot, scrap))
        return 0;
    if (*scrap)
        return 1;

    const uint32 size = 0x2a;
    if (!cfp_private(reference, 0x39f6c, &size, 1, scrap))
        return 0;
    if (!*scrap)
        return 1;
    if (!cfp_write(*scrap, toc + 0x4564))
        return 0;
    if (!check && !cfp_write(slot, *scrap))
        return 0;

    Byte unicode;
    if (!toolbox_utils_read_byte(toc + 0x39b8, &unicode))
        return 0;
    const uint32 arguments[] = {*scrap, 1, 0, 1, unicode ? TICK("utxt") : TICK("TEXT"), 0};
    if (!cfp_private(reference, 0x8e60, arguments, NELEM(arguments), NULL) ||
        !toolbox_utils_write_half(*scrap + 0x22, UINT16_MAX) || !toolbox_utils_write_half(*scrap + 0x24, UINT16_MAX) ||
        !toolbox_utils_write_half(*scrap + 0x28, UINT16_MAX))
        return 0;
    if (check)
        return cfp_write(slot, *scrap);
    return cfp_get(slot, scrap);
}

static int textension_companion_scrap_generation(const ROMlib_carbon_reference* reference, uint16* generation)
{
    uint32 info;
    return cfp_private(reference, 0x5c984, NULL, 0, &info) && info && toolbox_utils_read_half(info + 8, generation);
}

static int carbon_textension_TXNIsScrapPastable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNIsScrapPastable", 0x148f8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 scrap;
    if (!textension_companion_shared_scrap(&reference, true, &scrap))
        return 0;
    if (!scrap)
        return textension_companion_result(call, false);
    uint16 generation, observed, local, cached;
    if (!textension_companion_scrap_generation(&reference, &generation) ||
        !toolbox_utils_read_half(scrap + 0x22, &observed) || !toolbox_utils_read_half(scrap + 0x24, &local))
        return 0;
    if ((int16)observed >= (int16)generation && generation == local) {
        uint32 data;
        if (!cfp_get(scrap + 0xa, &data))
            return 0;
        return textension_companion_result(call, data != 0);
    }

    if (!textension_companion_scrap_generation(&reference, &generation) ||
        !toolbox_utils_read_half(scrap + 0x28, &cached))
        return 0;
    Byte* pastable = ROMlib_carbon_guest_memory(scrap + 0x26, 1, 1);
    if (!pastable)
        return 0;
    if (generation != cached) {
        if (!toolbox_utils_write_half(scrap + 0x28, generation))
            return 0;
        const uint32 flavor[] = {scrap, TICK("TEXT")};
        uint32 status;
        if (!textension_companion_virtual(scrap, 0x20, flavor, NELEM(flavor), &status))
            return 0;
        if (status) {
            _Alignas(8) uint32 converted = 0;
            const uint32 arguments[] = {scrap, US_TO_SYN68K(&converted)};
            if (!cfp_private(&reference, 0xc9cc, arguments, NELEM(arguments), &status))
                return 0;
        }
        *pastable = status == 0;
    }
    return textension_companion_result(call, *pastable);
}

static int textension_companion_convert_scrap(ROMlib_carbon_ppc_frame* call, bool publish)
{
    const char* name = publish ? "TXNConvertToPublicScrap" : "TXNConvertFromPublicScrap";
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference(name, publish ? 0x1491c : 0x14968, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 scrap;
    if (!textension_companion_shared_scrap(&reference, false, &scrap))
        return 0;
    if (!scrap)
        return textension_companion_result(call, (int32)memFullErr);
    _Alignas(8) uint32 conversion = 0;
    const uint32 arguments[] = {scrap, US_TO_SYN68K(&conversion)};
    uint32 status;
    if (!textension_companion_virtual(scrap, publish ? 0x14 : 0x18, arguments, NELEM(arguments), &status))
        return 0;
    return status ? textension_companion_result(call, status)
                  : cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNConvertToPublicScrap(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_convert_scrap(call, true);
}

static int carbon_textension_TXNConvertFromPublicScrap(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_convert_scrap(call, false);
}

static int carbon_textension_TXNGetReferencedData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetReferencedData", 0x18eb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], mode = call->words[2], output = call->words[3];
    if (!object || !output || mode >= 3)
        return textension_companion_result(call, (int32)paramErr);
    uint32 identifier, status;
    if (!cfp_get(object + 0x124, &identifier))
        return 0;
    if (identifier != call->words[1])
        return textension_companion_result(call, (int32)paramErr);

    if (!mode) {
        const uint32 arguments[] = {object, output};
        if (!cfp_private(&reference, 0x201b8, arguments, NELEM(arguments), &status))
            return 0;
    }
    else {
        uint32 data_type;
        if (!cfp_get(object + 0xaa, &data_type))
            return 0;
        if (mode == 1) {
            uint32 scrap;
            if (!textension_companion_shared_scrap(&reference, false, &scrap))
                return 0;
            if (!scrap)
                return textension_companion_result(call, (int32)memFullErr);
            _Alignas(8) uint32 conversion = 0;
            const uint32 refresh[] = {scrap, US_TO_SYN68K(&conversion)};
            const uint32 arguments[] = {scrap, output, data_type};
            if (!textension_companion_virtual(scrap, 0x18, refresh, NELEM(refresh), NULL) ||
                !textension_companion_virtual(scrap, 0x1c, arguments, NELEM(arguments), &status))
                return 0;
        }
        else {
            uint32 conversion;
            if (!cfp_get(object + 0x130, &conversion))
                return 0;
            if (!conversion)
                return textension_companion_result(call, (int32)memFullErr);
            const uint32 arguments[] = {conversion, output, data_type};
            if (!cfp_private(&reference, 0xc2b4, arguments, NELEM(arguments), &status))
                return 0;
        }
    }
    return status ? textension_companion_result(call, status)
                  : cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static void textension_companion_selection_record(Byte range[12], uint32 start, uint32 end, Byte start_bias,
                                                  Byte end_bias)
{
    const uint32 encoded_start = CL(start), encoded_end = CL(end);
    memcpy(range, &encoded_start, sizeof(encoded_start));
    memcpy(range + 6, &encoded_end, sizeof(encoded_end));
    range[4] = start_bias;
    range[10] = end_bias;
}

static int carbon_textension_TXNSetSelection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetSelection", 0x12804, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], end_sentinel = INT32_MAX;
    uint32 start = call->words[1], end = call->words[2];
    if (!object || end < start)
        return textension_companion_result(call, (int32)paramErr);

    uint32 document, text, limit, layout, editor, type;
    Byte affinity, notify;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0xc, &text) ||
        !cfp_get(text + 6, &limit) || !cfp_get(document + 0x1e, &layout) || !cfp_get(document + 0x22, &editor) ||
        !toolbox_utils_read_byte(layout + 0x2e, &affinity) || !toolbox_utils_read_byte(document + 0x39, &notify) ||
        !cfp_get(object + 0xaa, &type))
        return 0;
    Byte old_range[12];
    const void* selection = ROMlib_carbon_guest_memory(editor + 0x48, sizeof(old_range), 0);
    if (!selection)
        return 0;
    memcpy(old_range, selection, sizeof(old_range));
    if (start == end_sentinel)
        start = limit;
    if (end == end_sentinel)
        end = limit;

    uint32 flags;
    Byte direct;
    const uint32 toc = textension_companion_toc(&reference);
    if (type == 2 && start != UINT32_MAX && (start || end)) {
        if (!cfp_get(toc - 0x268, &flags) || !toolbox_utils_read_byte(flags, &direct))
            return 0;
        if (!direct) {
            _Alignas(8) uint32 unicode[] = {CL(start * 2), CL(end == end_sentinel ? end : end * 2)};
            _Alignas(8) uint32 converted[] = {CL(start), CL(end)};
            uint32 converter;
            if (!cfp_get(toc - 0x214, &converter))
                return 0;
            const uint32 arguments[] = {converter, object, US_TO_SYN68K(unicode), US_TO_SYN68K(converted)};
            if (!cfp_private(&reference, 0x51e1c, arguments, NELEM(arguments), NULL))
                return 0;
            start = CL(converted[0]);
            end = CL(converted[1]);
        }
    }
    if (start > limit && start != end_sentinel)
        start = limit;
    if (end > limit && end != end_sentinel)
        end = limit;

    _Alignas(8) Byte range[12];
    memcpy(range, old_range, sizeof(range));
    textension_companion_selection_record(range, start, end, affinity == 0xff, affinity == 0);
    const bool changed = memcmp(range, old_range, 5) != 0 || memcmp(range + 6, old_range + 6, 5) != 0;
    const uint32 arguments[] = {document, US_TO_SYN68K(range), changed, notify};
    if (!textension_companion_virtual(document, 0x2c, arguments, NELEM(arguments), NULL))
        return 0;
    return textension_companion_result(call, noErr);
}

static int textension_companion_scroll_selection(const ROMlib_carbon_reference* reference, uint32 object, Byte reveal,
                                                 Byte draw)
{
    uint32 document, layout;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout))
        return 0;
    _Alignas(8) Rect current, scrolled;
    const uint32 view[] = {layout, US_TO_SYN68K(&current)};
    const uint32 arguments[] = {layout, view[1], US_TO_SYN68K(&scrolled), reveal, draw, 0};
    uint32 unchanged;
    if (!cfp_private(reference, 0x21dac, view, NELEM(view), NULL) ||
        !cfp_private(reference, 0x23440, arguments, NELEM(arguments), &unchanged))
        return 0;
    if (unchanged)
        return 1;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout))
        return 0;
    const uint32 new_view[] = {layout, arguments[2]};
    const uint32 update[] = {object, 0, 0};
    return cfp_private(reference, 0x22f04, new_view, NELEM(new_view), NULL) &&
           cfp_private(reference, 0x19e0c, update, NELEM(update), NULL);
}

static int carbon_textension_TXNShowSelection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNShowSelection", 0x13d70, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return !call->words[0] ||
           textension_companion_scroll_selection(&reference, call->words[0], 1, (Byte)call->words[1]);
}

static int carbon_textension_TXNAttachObjectToWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNAttachObjectToWindow", 0x125f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], window = call->words[1];
    if (!object || !window)
        return textension_companion_result(call, (int32)paramErr);
    const Byte owns_window = (Byte)call->words[2];
    const Byte* scrollers = ROMlib_carbon_guest_memory(object + 7, 2, 0);
    if (!scrollers)
        return 0;
    if (scrollers[0] || scrollers[1])
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 flag_address, document, layout;
    Byte direct, affinity;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout) ||
        !cfp_get(textension_companion_toc(&reference) - 0x268, &flag_address) ||
        !toolbox_utils_read_byte(flag_address, &direct) || !toolbox_utils_read_byte(layout + 0x2e, &affinity))
        return 0;
    if (!direct && affinity == 0xff)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    Byte* own = ROMlib_carbon_guest_memory(object + 6, 1, 1);
    if (!own || !cfp_write(object + 0xa, window))
        return 0;
    *own = owns_window;
    const uint32 attach[] = {document, window, owns_window};
    if (!textension_companion_virtual(document, 4, attach, NELEM(attach), NULL) ||
        !textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout))
        return 0;
    Byte* view_owner = ROMlib_carbon_guest_memory(layout + 0x3f, 1, 1);
    if (!view_owner)
        return 0;
    *view_owner = owns_window;
    if (!cfp_private(&reference, 0x19e98, &object, 1, NULL) || !cfp_private(&reference, 0x1a0c0, &object, 1, NULL))
        return 0;
    return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNResizeFrame(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNResizeFrame", 0x126b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    const int16 width = (int16)call->words[1], height = (int16)call->words[2];
    uint32 document, layout, layout_frame;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout) ||
        !cfp_get(layout + 0xa, &layout_frame))
        return 0;
    _Alignas(8) Byte operation[16] = {0, 0, 0x7f, 0xff, 0xff, 0xff};
    _Alignas(8) uint32 extent[2] = {0, CL((int32)width)};
    const uint32 scratch = US_TO_SYN68K(operation);
    const uint32 resize[] = {layout_frame, US_TO_SYN68K(extent), scratch, call->words[3]};
    if (!cfp_private(&reference, 0x34b14, &scratch, 1, NULL) ||
        !textension_companion_virtual(layout_frame, 0x10, resize, NELEM(resize), NULL) ||
        !textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout))
        return 0;

    _Alignas(8) Rect bounds;
    const uint32 view[] = {layout, US_TO_SYN68K(&bounds)};
    if (!cfp_private(&reference, 0x21dac, view, NELEM(view), NULL))
        return 0;
    Byte horizontal, vertical, corner;
    if (!toolbox_utils_read_byte(object + 8, &horizontal) || !toolbox_utils_read_byte(object + 7, &vertical) ||
        !toolbox_utils_read_byte(object + 0x9f, &corner))
        return 0;
    bounds.bottom = CW((uint16)(height - (horizontal || corner ? 15 : 0)));
    bounds.right = CW((uint16)(width - (vertical || corner ? 15 : 0)));
    if (!cfp_private(&reference, 0x24068, view, NELEM(view), NULL))
        return 0;
    void* frame_rect = ROMlib_carbon_guest_memory(object + 0xe, sizeof(bounds), 1);
    if (!frame_rect)
        return 0;
    memcpy(frame_rect, &bounds, sizeof(bounds));
    if (!textension_companion_document(object, &document))
        return 0;
    const uint32 notify[] = {document, scratch};
    uint32 flags;
    if (!textension_companion_virtual(document, 0x18, notify, NELEM(notify), &flags))
        return 0;
    if ((flags & 0x28) && !textension_companion_force_update(&reference, object, document))
        return 0;
    const uint32 scrollbars[] = {object, 1, 0};
    return !(flags & 0x10) || cfp_private(&reference, 0x19e0c, scrollbars, NELEM(scrollbars), NULL);
}

static int carbon_textension_TXNSetFrameBounds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetFrameBounds", 0x12a18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 document, layout, layout_frame;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout) ||
        !cfp_get(layout + 0xa, &layout_frame) || !cfp_write(layout_frame + 0x28, call->words[2]) ||
        !cfp_write(layout_frame + 0x24, call->words[1]))
        return 0;
    if (!cfp_private(&reference, 0x1d94c, call->words, 6, NULL))
        return 0;
    const uint32 scrollbars[] = {object, 1, 1};
    if (!cfp_private(&reference, 0x19e0c, scrollbars, NELEM(scrollbars), NULL) ||
        !textension_companion_force_update(&reference, object, document))
        return 0;

    _Alignas(8) uint32 first = 0, last = 0;
    const uint32 save[] = {object, US_TO_SYN68K(&first), US_TO_SYN68K(&last)};
    const uint32 reset[] = {object, 0, 0};
    if (!cfp_private(&reference, 0x5bae4, save, NELEM(save), NULL) ||
        !cfp_private(&reference, 0x5bafc, reset, NELEM(reset), NULL))
        return 0;
    const int shown = textension_companion_scroll_selection(&reference, object, 0, 1);
    const uint32 restore[] = {object, CL(first), CL(last)};
    return cfp_private(&reference, 0x5bafc, restore, NELEM(restore), NULL) && shown;
}

static int carbon_textension_TXNGetLineMetrics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetLineMetrics", 0x191bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 feature;
    Byte enabled;
    if (!cfp_get(textension_companion_toc(&reference) - 0x268, &feature) || !toolbox_utils_read_byte(feature, &enabled))
        return 0;
    if (!enabled)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, view, view_document, lines, index, text;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x1e, &view) ||
        !cfp_get(view + 0xe, &view_document) || !cfp_get(view_document + 0x26, &lines) ||
        !cfp_get(lines + 0x2a, &index) || !cfp_get(view_document + 0xc, &text))
        return 0;
    const uint32 line = call->words[1];
    if (line >= index + 1)
        return textension_companion_result(call, (int32)paramErr);
    const uint32 lock[] = {text, 0};
    if (!cfp_private(&reference, 0x33c00, lock, NELEM(lock), NULL))
        return 0;
    const uint32 select[] = {view, line};
    int success = cfp_private(&reference, 0x21e40, select, NELEM(select), NULL);
    uint32 metrics, length;
    if (success) {
        success = cfp_get(view + 0x16, &metrics);
        const uint32 measure[] = {metrics, line, line, 1};
        success = success && cfp_private(&reference, 0x3c624, measure, NELEM(measure), &length) &&
                  cfp_write(call->words[3], length << 16);
    }
    uint32 style;
    if (success) {
        success = cfp_get(view + 0x30, &style);
        const uint32 arguments[] = {style, call->words[2]};
        success = success && cfp_private(&reference, 0x2ac84, arguments, NELEM(arguments), NULL);
    }
    const int unlock = cfp_private(&reference, 0x33c84, &text, 1, NULL);
    return success && unlock && textension_companion_result(call, noErr);
}

static int textension_companion_remove_history(const ROMlib_carbon_reference* reference, uint32 object, uint32 record)
{
    uint32 previous;
    uint16 depth;
    if (!cfp_get(record + 0x10, &previous) || !toolbox_utils_read_half(object + 0xa8, &depth))
        return 0;
    if (!cfp_write(object + 0x118, previous) || (previous && !cfp_write(previous + 0x14, 0)))
        return 0;
    return textension_companion_virtual(record, 0, &record, 1, NULL) &&
           cfp_private(reference, 0x39fc4, &record, 1, NULL) && toolbox_utils_write_half(object + 0xa8, depth - 1);
}

static int textension_companion_clipboard_edit(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                               uint32 operation)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);

    uint32 status = 0;
    if (operation == 4) {
        const uint32 dispatch[] = {object, 4, 0, 0, 0, 0, UINT32_MAX, UINT32_MAX, 0};
        uint32 handled;
        if (!cfp_private(&reference, 0x1abf8, dispatch, NELEM(dispatch), &handled))
            return 0;
        if (handled)
            return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
    }
    uint32 document;
    Byte locked, document_locked;
    if (!toolbox_utils_read_byte(object + 0xa0, &locked) || !textension_companion_document(object, &document) ||
        !toolbox_utils_read_byte(document + 0x37, &document_locked))
        return 0;
    if (locked || document_locked)
        return cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);

    const uint32 size = 0x5e;
    uint32 record;
    _Alignas(8) Byte recreate = 0;
    if (!cfp_private(&reference, 0x39f6c, &size, 1, &record))
        return 0;
    if (record) {
        const uint32 link[] = {object, record};
        uint32 edit[] = {record, document, operation, US_TO_SYN68K(&recreate), 0};
        if (!cfp_private(&reference, 0x47b08, &record, 1, NULL) ||
            !cfp_private(&reference, 0x1af40, link, NELEM(link), NULL) ||
            !cfp_private(&reference, 0x47b60, edit, NELEM(edit), &status))
            return 0;
        if (!status && recreate) {
            if (!cfp_private(&reference, 0x1b1cc, link, NELEM(link), NULL) ||
                !textension_companion_document(object, &edit[1]) ||
                !cfp_private(&reference, 0x47b60, edit, NELEM(edit), &status))
                return 0;
        }
    }
    if (status || recreate) {
        uint32 top;
        if (!cfp_get(object + 0x118, &top) || (top && !textension_companion_remove_history(&reference, object, top)))
            return 0;
        if (!status)
            status = (int32)memFullErr;
    }
    else if (operation != 4) {
        if (!cfp_private(&reference, 0x1b368, &object, 1, &status))
            return 0;
        if (!status) {
            uint32 top;
            if (!cfp_get(object + 0x118, &top))
                return 0;
            if (top) {
                Byte active;
                if (!toolbox_utils_read_byte(top + 0xc, &active) ||
                    (!active && !textension_companion_remove_history(&reference, object, top)))
                    return 0;
            }
        }
    }
    return status ? textension_companion_result(call, status)
                  : cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNCut(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_clipboard_edit(call, "TXNCut", 0x136f0, 2);
}

static int carbon_textension_TXNPaste(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_clipboard_edit(call, "TXNPaste", 0x13794, 4);
}

static int carbon_textension_TXNClear(ROMlib_carbon_ppc_frame* call)
{
    return textension_companion_clipboard_edit(call, "TXNClear", 0x137ec, 8);
}

static int carbon_textension_TXNCopy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNCopy", 0x13748, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, view, restrictions, locked = 0;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &view) ||
        !cfp_get(view + 0x30, &restrictions) || (restrictions && !cfp_get(restrictions + 0xa, &locked)))
        return 0;
    if (locked)
        return textension_companion_result(call, (uint32)-0x55fe);
    uint32 editor, range[2], scrap;
    if (!textension_companion_selection(object, &editor, range) ||
        !textension_companion_shared_scrap(&reference, false, &scrap))
        return 0;
    if (!scrap)
        return textension_companion_result(call, (int32)memFullErr);
    uint32 runs, formats, text;
    if (!cfp_get(document + 0x10, &runs) || !cfp_get(document + 0x2e, &formats) || !cfp_get(document + 0xc, &text))
        return 0;
    const uint32 copy[] = {scrap, range[0], range[1] - range[0], runs, formats, text, 7};
    uint32 status;
    if (!textension_companion_virtual(scrap, 4, copy, NELEM(copy), &status))
        return 0;
    return status ? textension_companion_result(call, status)
                  : cfp_get(textension_companion_toc(&reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNDeleteObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDeleteObject", 0x12670, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    Byte* flags = ROMlib_carbon_guest_memory(object + 7, 2, 0);
    if (!flags)
        return 0;
    if (flags[0] || flags[1])
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 document;
    const uint32 auxiliary = object + 0xe8, drag_state = object + 0xbc;
    if (!cfp_get(object + 2, &document) || !cfp_private(&reference, 0x48b08, &auxiliary, 1, NULL))
        return 0;
    if (document) {
        if (!textension_companion_virtual(document, 0, &document, 1, NULL) ||
            !cfp_private(&reference, 0x39fc4, &document, 1, NULL) || !cfp_write(object + 2, 0))
            return 0;
    }
    if (!cfp_private(&reference, 0x2feb0, &drag_state, 1, NULL))
        return 0;

    // The undo nodes belong to this object. Release each node before the wrapper.
    uint32 history;
    if (!cfp_get(object + 0x118, &history))
        return 0;
    if (history && !cfp_private(&reference, 0x1f528, &object, 1, NULL))
        return 0;
    const uint32 clear = object + 0xf6;
    Byte* focus = ROMlib_carbon_guest_memory(object + 0x9d, 1, 1);
    if (!focus || !cfp_write(clear, 0))
        return 0;
    *focus = 0;
    return cfp_private(&reference, 0x39fc4, &object, 1, NULL);
}

static int textension_companion_status(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                       uint32 status)
{
    return status ? textension_companion_result(call, status)
                  : cfp_get(textension_companion_toc(reference) + 0x39b4, &call->words[0]);
}

static int carbon_textension_TXNNewFontMenuObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNNewFontMenuObject", 0x18fac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = textension_companion_toc(&reference);
    uint32 feature;
    Byte unicode;
    const uint32 menu = call->words[0], output = call->words[3];
    if (!cfp_get(toc - 0x268, &feature) || !toolbox_utils_read_byte(feature, &unicode))
        return 0;
    if (unicode || !menu)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_write(output, 0))
        return 0;
    const uint32 size = 0x16;
    uint32 object;
    if (!cfp_private(&reference, 0x39f6c, &size, 1, &object))
        return 0;
    if (!object)
        return textension_companion_result(call, (int32)memFullErr);
    const uint16 encoded_id = CW((uint16)call->words[1]), first_submenu = CW((uint16)call->words[2]);
    const uint32 encoded_menu = CL(menu);
    Byte* bytes = ROMlib_carbon_guest_memory(object + 2, size - 2, 1);
    if (!bytes)
        return 0;
    memset(bytes, 0, size - 2);
    memcpy(bytes, &encoded_menu, sizeof(encoded_menu));
    memcpy(bytes + 4, &encoded_id, sizeof(encoded_id));
    memcpy(bytes + 8, &first_submenu, sizeof(first_submenu));
    memcpy(bytes + 10, &first_submenu, sizeof(first_submenu));
    const uint32 arguments[] = {menu, TICK("FONT")};
    if (!cfp_private(&reference, 0x5c63c, arguments, NELEM(arguments), NULL) || !cfp_write(output, object))
        return 0;
    return textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNDisposeFontMenuObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDisposeFontMenuObject", 0x19040, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);

    uint16 first, last;
    if (!toolbox_utils_read_half(object + 0xa, &first))
        return 0;
    for (int index = (int16)first;; ++index) {
        if (!toolbox_utils_read_half(object + 0xc, &last))
            return 0;
        if (index > (int16)last)
            break;
        const uint32 id = index;
        uint32 menu;
        if (!cfp_private(&reference, 0x5c654, &id, 1, &menu) || !cfp_private(&reference, 0x5c66c, &id, 1, NULL) ||
            (menu && !cfp_private(&reference, 0x5c684, &menu, 1, NULL)))
            return 0;
    }
    return cfp_private(&reference, 0x39fc4, &object, 1, NULL) && textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNDoFontMenuSelection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDoFontMenuSelection", 0x190d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 document = call->words[0], menu_object = call->words[1];
    if (!document || !menu_object)
        return textension_companion_result(call, (int32)paramErr);
    const int16 selected = (int16)call->words[2], item = (int16)call->words[3];
    uint16 id, first, last;
    if (!toolbox_utils_read_half(menu_object + 6, &id) || !toolbox_utils_read_half(menu_object + 0xa, &first) ||
        !toolbox_utils_read_half(menu_object + 0xc, &last))
        return 0;
    if (item <= 0 || (selected != (int16)id && (selected < (int16)first || selected > (int16)last)))
        return textension_companion_status(call, &reference, 0);

    Byte unicode;
    if (!toolbox_utils_read_byte(menu_object + 0x14, &unicode))
        return 0;
    if (unicode)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(8) uint16 family = 0;
    if (selected == (int16)id) {
        uint32 menu;
        if (!cfp_get(menu_object + 2, &menu))
            return 0;
        if (menu) {
            _Alignas(8) Str255 text = {0};
            const uint32 get_label[] = {menu, (int32)item, US_TO_SYN68K(text)};
            const uint32 get_family[] = {get_label[2], US_TO_SYN68K(&family)};
            if (!cfp_private(&reference, 0x5c18c, get_label, NELEM(get_label), NULL) ||
                !cfp_private(&reference, 0x5bed4, get_family, NELEM(get_family), NULL))
                return 0;
        }
    }
    _Alignas(8) uint32 attribute[] = {CL(TICK("font")), CL(2), CL((int32)(int16)CW(family))};
    const uint32 apply[] = {document, 1, US_TO_SYN68K(attribute), UINT32_MAX, UINT32_MAX};
    uint32 status;
    if (!cfp_private(&reference, 0x5bb2c, apply, NELEM(apply), &status))
        return 0;
    const uint32 mark[] = {menu_object, (int32)selected, (int32)item};
    if (!(int16)status && !cfp_private(&reference, 0x54518, mark, NELEM(mark), NULL))
        return 0;
    return textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNPrepareFontMenu(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNPrepareFontMenu", 0x19140, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 document = call->words[0], menu_object = call->words[1];
    if (!menu_object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 menu;
    Byte unicode;
    if (!cfp_get(menu_object + 2, &menu) || !toolbox_utils_read_byte(menu_object + 0x14, &unicode))
        return 0;
    if (unicode && document)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32 enable[] = {menu, 0};
    if (!cfp_private(&reference, document ? 0x5c6b4 : 0x5c69c, enable, NELEM(enable), NULL))
        return 0;
    if (document) {
        _Alignas(8) Str255 text = {0};
        _Alignas(8) uint32 attribute[] = {CL(TICK("fntn")), CL(sizeof(text)), CL(US_TO_SYN68K(text))};
        _Alignas(8) uint32 uniform = 0;
        const uint32 query[] = {document, US_TO_SYN68K(&uniform), 1, US_TO_SYN68K(attribute)};
        uint32 status;
        if (!cfp_private(&reference, 0x5bb14, query, NELEM(query), &status))
            return 0;
        if (!status && uniform) {
            _Alignas(8) uint16 selection[2] = {0, 0};
            if (!toolbox_utils_read_half(menu_object + 6, &selection[0]))
                return 0;
            selection[0] = CW(selection[0]);
            const uint32 arguments[] = {
                menu_object, menu, 1, query[3], US_TO_SYN68K(selection), US_TO_SYN68K(selection + 1)};
            if (!cfp_private(&reference, 0x548b4, arguments, NELEM(arguments), NULL))
                return 0;
            const uint32 mark[] = {menu_object, (int32)(int16)CW(selection[0]), (int32)(int16)CW(selection[1])};
            if (!cfp_private(&reference, 0x54518, mark, NELEM(mark), NULL))
                return 0;
        }
        else if (!cfp_private(&reference, 0x5480c, &menu_object, 1, NULL))
            return 0;
    }
    return textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNPageSetup(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNPageSetup", 0x13bf4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    const uint32 settings = object + 0xe8;
    uint32 status;
    if (!cfp_private(&reference, 0x48b38, &settings, 1, &status))
        return 0;
    if (!status) {
        uint32 graphics;
        if (!cfp_private(&reference, 0x5bde4, NULL, 0, &graphics))
            return 0;
        const uint32 cursor = graphics + 0x5e;
        uint32 print_record, confirmed;
        if (!cfp_private(&reference, 0x5bdfc, &cursor, 1, NULL) || !cfp_get(settings, &print_record) ||
            !cfp_private(&reference, 0x5cdec, &print_record, 1, &confirmed))
            return 0;
        if (!confirmed)
            status = (uint32)-128;
    }
    Byte* open = ROMlib_carbon_guest_memory(settings + 9, 1, 1);
    if (!open)
        return 0;
    if (*open) {
        if (!cfp_private(&reference, 0x5c8f4, NULL, 0, NULL))
            return 0;
        *open = 0;
    }
    if (!status) {
        uint32 record, page;
        if (!cfp_get(settings, &record) || !cfp_get(record, &page))
            return 0;
        const Byte* page_rect = ROMlib_carbon_guest_memory(page + 8, 8, 0);
        void* dimensions = ROMlib_carbon_guest_memory(settings + 0xa, 4, 1);
        if (!page_rect || !dimensions)
            return 0;
        int16 coordinates[4];
        memcpy(coordinates, page_rect, sizeof(coordinates));
        const int16 size[] = {CW(CW(coordinates[3]) - CW(coordinates[1])), CW(CW(coordinates[2]) - CW(coordinates[0]))};
        memcpy(dimensions, size, sizeof(size));
        const uint32 pagination[] = {object, 1, UINT32_MAX};
        if (!cfp_private(&reference, 0x1a4a4, pagination, NELEM(pagination), NULL))
            return 0;
    }
    return textension_companion_status(call, &reference, status);
}

static int carbon_textension_TXNPrint(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNPrint", 0x13c3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, editor;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x22, &editor))
        return 0;
    Byte* mode = ROMlib_carbon_guest_memory(editor + 0x1c, 1, 1);
    if (!mode)
        return 0;
    *mode = 0xff;
    const uint32 settings = object + 0xe8;
    uint32 status;
    const int printed = cfp_private(&reference, 0x49434, &settings, 1, &status);
    if (!printed) {
        *mode = 1;
        return 0;
    }
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x22, &editor))
        return 0;
    mode = ROMlib_carbon_guest_memory(editor + 0x1c, 1, 1);
    if (!mode)
        return 0;
    *mode = 1;
    return textension_companion_status(call, &reference, status);
}

static int textension_companion_draw_scrollbar(const ROMlib_carbon_reference* reference, uint32 object, unsigned flag,
                                               unsigned offset)
{
    Byte visible;
    if (!toolbox_utils_read_byte(object + flag, &visible))
        return 0;
    if (!visible)
        return 1;
    uint32 port, control, saved;
    const uint32 output = US_TO_SYN68K(&saved);
    if (!cfp_get(object + offset, &port) || !cfp_get(object + offset + 4, &control) ||
        !cfp_private(reference, 0x5be74, &output, 1, NULL) || !cfp_private(reference, 0x5bd6c, &port, 1, NULL))
        return 0;
    const int drawn = cfp_private(reference, 0x5c054, &control, 1, NULL);
    const uint32 restore = CL(saved);
    return cfp_private(reference, 0x5bd6c, &restore, 1, NULL) && drawn;
}

static int carbon_textension_TXNUpdate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNUpdate", 0x13338, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 window, document;
    Byte owns_window;
    if (!cfp_get(object + 0xa, &window) || !textension_companion_document(object, &document) ||
        !toolbox_utils_read_byte(object + 6, &owns_window))
        return 0;
    if (!window)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_private(&reference, 0x5bd6c, &window, 1, NULL) ||
        (owns_window && !cfp_private(&reference, 0x5c00c, &window, 1, NULL)))
        return 0;
    const uint32 bounds = window + 0x10;
    const uint32 draw[] = {document, bounds, 4};
    const int updated = cfp_private(&reference, 0x5c024, &bounds, 1, NULL) &&
                        textension_companion_virtual(document, 0x1c, draw, NELEM(draw), NULL) &&
                        cfp_private(&reference, 0x1da38, &object, 1, NULL) &&
                        cfp_private(&reference, 0x5c03c, &window, 1, NULL) &&
                        textension_companion_draw_scrollbar(&reference, object, 7, 0x20) &&
                        textension_companion_draw_scrollbar(&reference, object, 8, 0x40);
    return (!owns_window || cfp_private(&reference, 0x5c06c, &window, 1, NULL)) && updated;
}

static int carbon_textension_TXNDraw(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDraw", 0x13364, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], world = call->words[1];
    uint32 window;
    if (!object)
        return 1;
    if (!cfp_private(&reference, 0x19344, &object, 1, &window))
        return 0;
    if (!window)
        return 1;
    _Alignas(8) Rect bounds;
    _Alignas(8) RGBColor color;
    uint32 document, saved;
    const uint32 bounds_arguments[] = {object, US_TO_SYN68K(&bounds)};
    const uint32 color_address = US_TO_SYN68K(&color);
    const uint32 port_address = US_TO_SYN68K(&saved);
    const uint32 set_world[] = {world, 0};
    if ((!world && !cfp_private(&reference, 0x5bea4, &color_address, 1, NULL)) ||
        !cfp_private(&reference, 0x193cc, bounds_arguments, NELEM(bounds_arguments), NULL) ||
        !textension_companion_document(object, &document) ||
        (world && (!cfp_private(&reference, 0x5be74, &port_address, 1, NULL) ||
                   !cfp_private(&reference, 0x5be8c, set_world, NELEM(set_world), NULL))))
        return 0;
    const uint32 draw[] = {document, bounds_arguments[1], world ? 0x10 : 4};
    const int drawn = textension_companion_virtual(document, 0x1c, draw, NELEM(draw), NULL);
    if (world) {
        const uint32 restore = CL(saved);
        return cfp_private(&reference, 0x5bd6c, &restore, 1, NULL) && drawn;
    }
    return cfp_private(&reference, 0x5bebc, &color_address, 1, NULL) && drawn &&
           cfp_private(&reference, 0x1a0c0, &object, 1, NULL);
}

static int carbon_textension_TXNIdle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNIdle", 0x134e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    uint32 document;
    if (object && (!textension_companion_document(object, &document) ||
                   !textension_companion_virtual(document, 0x30, &document, 1, NULL)))
        return 0;
    _Alignas(8) EventRecord event;
    const uint32 arguments[] = {0, US_TO_SYN68K(&event)};
    Byte tsm_enabled;
    if (!cfp_private(&reference, 0x5bc7c, arguments, NELEM(arguments), NULL) ||
        !toolbox_utils_read_byte(textension_companion_toc(&reference) + 0x3f58, &tsm_enabled))
        return 0;
    if (!tsm_enabled)
        return 1;
    uint32 handled;
    if (!cfp_private(&reference, 0x44ca8, &arguments[1], 1, &handled))
        return 0;
    const uint32 activate[] = {object, 1};
    return !handled || !object || cfp_private(&reference, 0x1d1c8, activate, NELEM(activate), NULL);
}

static int carbon_textension_TXNGrowWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGrowWindow", 0x1357c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], event = call->words[1];
    if (!object || !event)
        return 1;
    uint32 window, point, size;
    if (!cfp_get(object + 0xa, &window) || !cfp_get(event + 0xa, &point))
        return 0;
    _Alignas(8) Rect limits = {CW(64), CW(64), CW(32000), CW(32000)};
    const uint32 track[] = {window, point, US_TO_SYN68K(&limits)};
    if (!cfp_private(&reference, 0x5c3b4, track, NELEM(track), &size))
        return 0;
    if (!size)
        return 1;
    const uint32 resize[] = {window, (int16)size, (int16)(size >> 16), 1};
    const uint32 invalidate[] = {object, 0, 1};
    return cfp_private(&reference, 0x1de34, invalidate, NELEM(invalidate), NULL) &&
           cfp_private(&reference, 0x5c3cc, resize, NELEM(resize), NULL) &&
           cfp_private(&reference, 0x1de34, invalidate, NELEM(invalidate), NULL) &&
           cfp_private(&reference, 0x19e98, &object, 1, NULL);
}

static int carbon_textension_TXNZoomWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNZoomWindow", 0x135b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 window;
    Byte visible;
    if (!cfp_get(object + 0xa, &window) || !toolbox_utils_read_byte(window + 0x6e, &visible))
        return 0;
    const uint32 bounds = window + 0x10;
    const uint32 zoom[] = {window, (int16)call->words[1], 1};
    return (!visible || cfp_private(&reference, 0x5c024, &bounds, 1, NULL)) &&
           cfp_private(&reference, 0x5c3e4, zoom, NELEM(zoom), NULL) &&
           cfp_private(&reference, 0x19e98, &object, 1, NULL);
}

static int carbon_textension_TXNEchoMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNEchoMode", 0x18f24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document;
    Byte* echo_disabled = ROMlib_carbon_guest_memory(object + 0xc4, 1, 1);
    if (!echo_disabled || !textension_companion_document(object, &document))
        return 0;
    const uint32 update[] = {document, (uint16)call->words[1], call->words[2], (Byte)call->words[3]};
    if (!cfp_private(&reference, 0x27870, update, NELEM(update), NULL))
        return 0;
    *echo_disabled = !update[3];
    return cfp_private(&reference, 0x5bacc, &object, 1, NULL) && textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNTSMCheck(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNTSMCheck", 0x11dd0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], event = call->words[1];
    uint32 message, filter, enabled_address;
    uint16 modifiers;
    Byte enabled;
    if (!event)
        return textension_companion_result(call, false);
    if (!cfp_get(event + 2, &message) || !cfp_private(&reference, 0x11d20, &event, 1, &filter))
        return 0;
    if (filter) {
        const void* modifier_field = ROMlib_carbon_guest_memory(event + 14, sizeof(modifiers), 0);
        if (!modifier_field)
            return 0;
        memcpy(&modifiers, modifier_field, sizeof(modifiers));
        modifiers = CW(modifiers);
        const Byte key = message;
        if ((key >= 0x1c && key <= 0x1f) || key == 1 || key == 4 || key == 11 || key == 12 || (modifiers & 0x100))
            return textension_companion_result(call, false);
    }
    if (!cfp_get(textension_companion_toc(&reference) - 0x26c, &enabled_address) ||
        !toolbox_utils_read_byte(enabled_address, &enabled))
        return 0;
    uint32 handled = 0;
    if (enabled && !cfp_private(&reference, 0x44ca8, &event, 1, &handled))
        return 0;
    const uint32 activate[] = {object, 1};
    if (handled && object && !cfp_private(&reference, 0x1d1c8, activate, NELEM(activate), NULL))
        return 0;
    return textension_companion_result(call, handled != 0);
}

static int carbon_textension_TXNSave(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSave", 0x13878, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], format = call->words[2];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    if (!cfp_write(object + 0xaa, call->words[3]))
        return 0;
    if ((format == 0x7374796c || format == 0x4d505352) && !cfp_write(object + 0xae, format))
        return 0;
    if (call->words[4]) {
        const uint32 copy[] = {call->words[4], object + 0x56, 0x46};
        if (!cfp_private(&reference, 0x5bd24, copy, NELEM(copy), NULL))
            return 0;
    }
    uint32 status;
    const uint32 save[] = {object, call->words[1], (int16)call->words[5], (int16)call->words[6]};
    if (!cfp_private(&reference, 0x1e6e0, save, NELEM(save), &status))
        return 0;
    return textension_companion_status(call, &reference, status == UINT32_MAX ? (uint32)-0x55f4 : status);
}

static int carbon_textension_TXNRevert(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNRevert", 0x13930, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    Byte locked;
    if (!toolbox_utils_read_byte(object + 0xa0, &locked))
        return 0;
    if (locked)
        return textension_companion_result(call, (uint32)-0x1482);
    uint32 status, global_error;
    if (!cfp_private(&reference, 0x1e7b8, &object, 1, &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);
    const uint32 refresh[] = {object, 1, 1};
    return cfp_private(&reference, 0x1a350, &object, 1, NULL) &&
           cfp_private(&reference, 0x1b2a8, refresh, NELEM(refresh), NULL) &&
           cfp_get(textension_companion_toc(&reference) - 0x25c, &global_error) &&
           cfp_get(global_error, &call->words[0]);
}

static int textension_companion_resolve_range(const ROMlib_carbon_reference* reference, uint32 object, uint32 range[2])
{
    uint32 raw[] = {CL(range[0]), CL(range[1])};
    const uint32 arguments[] = {object, US_TO_SYN68K(raw), US_TO_SYN68K(raw + 1)};
    if (!cfp_private(reference, 0x160d8, arguments, NELEM(arguments), NULL))
        return 0;
    range[0] = CL(raw[0]);
    range[1] = CL(raw[1]);
    return 1;
}

static int carbon_textension_TXNCountRunsInRange(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNCountRunsInRange", 0x18014, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[3];
    uint32 range[] = {call->words[1], call->words[2]};
    if (!object || !output || (range[0] != UINT32_MAX && range[0] > range[1]))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, runs, count = 0;
    if (!textension_companion_resolve_range(&reference, object, range) ||
        !textension_companion_document(object, &document) || !cfp_get(document + 0x10, &runs) || !cfp_write(output, 0))
        return 0;
    if (runs) {
        const uint32 first[] = {runs, range[0], 0};
        const uint32 last[] = {runs, range[1] == range[0] + 1 ? range[0] : range[1], 0x01000000};
        uint32 first_index, last_index;
        if (!cfp_private(&reference, 0x37944, first, NELEM(first), &first_index) ||
            !cfp_private(&reference, 0x37944, last, NELEM(last), &last_index))
            return 0;
        count = last_index - first_index + 1;
    }
    return cfp_write(output, count) && textension_companion_result(call, noErr);
}

static int carbon_textension_TXNGetIndexedRunInfoFromRange(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetIndexedRunInfoFromRange", 0x1877c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[6];
    uint32 range[] = {call->words[2], call->words[3]};
    if (!object || (range[0] != UINT32_MAX && range[0] > range[1]))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, result_range[3], style, type;
    if (!textension_companion_resolve_range(&reference, object, range) ||
        !textension_companion_document(object, &document))
        return 0;
    const uint32 lookup[] = {document, range[0], range[1], call->words[1], US_TO_SYN68K(result_range)};
    if (!cfp_private(&reference, 0x1858c, lookup, NELEM(lookup), &style))
        return 0;
    if (!style)
        return textension_companion_result(call, (uint32)-0x55fb);
    const uint32 write_range[] = {object, lookup[4], call->words[4], call->words[5]};
    if (!cfp_private(&reference, 0x186c8, write_range, NELEM(write_range), NULL) ||
        !textension_companion_virtual(style, 0xc4, &style, 1, &type) || !cfp_write(output, type))
        return 0;
    uint32 attribute_list;
    if (!ROMlib_carbon_frame_word(call, 8, &attribute_list))
        return 0;
    const uint32 attributes[] = {style, call->words[7], attribute_list, type};
    return cfp_private(&reference, 0x18174, attributes, NELEM(attributes), &call->words[0]);
}

static int carbon_textension_TXNGetDataEncoded(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetDataEncoded", 0x497a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[3];
    if (!object || !output)
        return textension_companion_result(call, (int32)paramErr);
    if (call->words[4] == 0x75747874) {
        uint32 enable_address;
        Byte legacy;
        if (!cfp_get(textension_companion_toc(&reference) - 0x268, &enable_address) ||
            !toolbox_utils_read_byte(enable_address, &legacy))
            return 0;
        if (!legacy)
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    uint32 range[] = {call->words[1], call->words[2]}, status;
    if (!cfp_write(output, 0) || !textension_companion_resolve_range(&reference, object, range))
        return 0;
    const uint32 get[] = {object, range[0], range[1], output};
    return cfp_private(&reference, 0x5bb5c, get, NELEM(get), &status) &&
           textension_companion_status(call, &reference, (int32)(int16)status);
}

static int carbon_textension_TXNKeyDown(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNKeyDown", 0x12b10, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], event = call->words[1];
    if (!object || !event)
        return 1;
    uint32 feature, message;
    Byte classic;
    if (!cfp_get(textension_companion_toc(&reference) - 0x268, &feature) ||
        !toolbox_utils_read_byte(feature, &classic) || !cfp_get(event + 2, &message))
        return 0;
    const uint32 handle[] = {object, event};
    if (!classic)
        return cfp_private(&reference, 0x1d558, handle, NELEM(handle), NULL);
    uint32 handled, document;
    if (!cfp_private(&reference, 0x5bab4, handle, NELEM(handle), &handled))
        return 0;
    if (handled)
        return 1;
    _Alignas(8) Byte key_record[72] = {0};
    const uint32 key_address = US_TO_SYN68K(key_record);
    if (!textension_companion_document(object, &document))
        return 0;
    const uint32 translate[] = {document, event, 0, key_address};
    if (!textension_companion_virtual(document, 0x20, translate, NELEM(translate), NULL))
        return 0;
    const Byte key = message;
    if (!cfp_get(event + 2, &message))
        return 0;
    uint16 modifiers;
    memcpy(&modifiers, key_record + 0x44, sizeof(modifiers));
    if ((Byte)message == 9 || ((key >= 0x20 || key == 13) && !(CW(modifiers) & 0x800)))
        key_record[0x12] = key;
    const uint32 insert[] = {object, key_address, event};
    return cfp_private(&reference, 0x1d290, insert, NELEM(insert), NULL);
}

static int carbon_textension_TXNClick(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNClick", 0x132a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], event = call->words[1];
    if (!object || !event)
        return 1;
    uint32 point, document, view, saved_port, window, inside;
    Rect bounds;
    if (!cfp_get(event + 0xa, &point) || !textension_companion_document(object, &document) ||
        !cfp_get(document + 0x1e, &view) || !cfp_get(object + 0xa, &window))
        return 0;
    uint32 local = CL(point);
    const uint32 local_address = US_TO_SYN68K(&local);
    const uint32 rectangle[] = {view, US_TO_SYN68K(&bounds)};
    const uint32 port_output = US_TO_SYN68K(&saved_port);
    if (!cfp_private(&reference, 0x5c384, &local_address, 1, NULL) ||
        !cfp_private(&reference, 0x21dac, rectangle, NELEM(rectangle), NULL) ||
        !cfp_private(&reference, 0x5be74, &port_output, 1, NULL))
        return 0;
    const uint32 test[] = {CL(local), rectangle[1]};
    if (window && !cfp_private(&reference, 0x5bd6c, &window, 1, NULL))
        return 0;
    const uint32 restore = CL(saved_port);
    if (!cfp_private(&reference, 0x5c354, test, NELEM(test), &inside)) {
        cfp_private(&reference, 0x5bd6c, &restore, 1, NULL);
        return 0;
    }
    if (!inside)
        return cfp_private(&reference, 0x5bd6c, &restore, 1, NULL) &&
               ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(8) Byte changed = 0;
    uint32 dragged;
    const uint32 begin[] = {object + 0xbc, event, US_TO_SYN68K(&changed)};
    int handled = cfp_private(&reference, 0x2f4d8, begin, NELEM(begin), &dragged);
    if (handled && changed) {
        uint32 previous, changes;
        const uint32 invalidate[] = {object, 0, 1};
        handled = cfp_get(object + 0x118, &previous) &&
                  (!previous || textension_companion_remove_history(&reference, object, previous)) &&
                  cfp_get(object + 0xf6, &changes) && cfp_write(object + 0xf6, changes + 1) &&
                  cfp_private(&reference, 0x19e0c, invalidate, NELEM(invalidate), NULL);
    }
    if (handled && !dragged) {
        _Alignas(8) Byte flags[2] = {0};
        const uint32 select[] = {document, event, US_TO_SYN68K(flags), textension_companion_toc(&reference) + 0x1180,
                                 object};
        handled = textension_companion_virtual(document, 0x38, select, NELEM(select), NULL);
    }
    return cfp_private(&reference, 0x5bd6c, &restore, 1, NULL) && handled;
}

static int carbon_textension_TXNAdjustCursor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNAdjustCursor", 0x13078, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], region = call->words[1], toc = textension_companion_toc(&reference);
    if (!object || !region)
        return 1;
    uint32 data, window, front, floating_windows;
    Byte owns_window;
    if (!cfp_get(region, &data) || !cfp_get(object + 0xa, &window) || !cfp_get(toc - 0x3dc, &floating_windows) ||
        !toolbox_utils_read_byte(object + 6, &owns_window))
        return 0;
    if (!data)
        return 1;
    if (!cfp_private(&reference, floating_windows ? 0x5bd54 : 0x5bd3c, NULL, 0, &front))
        return 0;
    if (front != window || !window)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_private(&reference, 0x5bd6c, &window, 1, NULL))
        return 0;
    Point mouse;
    const uint32 mouse_address = US_TO_SYN68K(&mouse);
    if (!cfp_private(&reference, 0x5bd84, &mouse_address, 1, NULL))
        return 0;
    uint32 empty = 0;
    if (owns_window) {
        uint32 update;
        if (!cfp_get(window + 0x76, &update) || !cfp_private(&reference, 0x5bd9c, &update, 1, &empty))
            return 0;
    }
    uint32 custom = 0;
    const uint32 adjust[] = {object, ((uint32)(uint16)CW(mouse.v) << 16) | (uint16)CW(mouse.h)};
    if (!empty && !cfp_private(&reference, 0x1ea14, adjust, NELEM(adjust), &custom))
        return 0;
    if (custom) {
        if (!cfp_private(&reference, 0x5bdb4, &mouse_address, 1, NULL))
            return 0;
        const int16 x = CW(mouse.h), y = CW(mouse.v);
        const uint32 area[] = {region, (int16)(x - 1), (int16)(y - 1), (int16)(x + 1), (int16)(y + 1)};
        return cfp_private(&reference, 0x5bdcc, area, NELEM(area), NULL);
    }
    uint32 graphics;
    if (!cfp_private(&reference, 0x5bde4, NULL, 0, &graphics))
        return 0;
    const uint32 arrow = graphics + 0x5e;
    const uint32 area[] = {region, (int32)-32000, (int32)-32000, 32000, 32000};
    if (!cfp_private(&reference, 0x5bdfc, &arrow, 1, NULL) ||
        !cfp_private(&reference, 0x5bdcc, area, NELEM(area), NULL))
        return 0;
    uint32 document, view, clip;
    Rect bounds;
    const uint32 corner[] = {US_TO_SYN68K(&bounds), US_TO_SYN68K(&bounds) + 4};
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &view))
        return 0;
    const uint32 rectangle[] = {view, corner[0]};
    if (!cfp_private(&reference, 0x21dac, rectangle, NELEM(rectangle), NULL) ||
        !cfp_private(&reference, 0x5bdb4, &corner[0], 1, NULL) ||
        !cfp_private(&reference, 0x5bdb4, &corner[1], 1, NULL) || !cfp_private(&reference, 0x215a4, NULL, 0, &clip) ||
        !clip)
        return 0;
    const uint32 clip_rect[] = {clip, corner[0]};
    const uint32 difference[] = {region, clip, region};
    const int updated = cfp_private(&reference, 0x5be2c, clip_rect, NELEM(clip_rect), NULL) &&
                        cfp_private(&reference, 0x5be44, difference, NELEM(difference), NULL);
    return cfp_private(&reference, 0x5be5c, &clip, 1, NULL) && updated;
}

static int carbon_textension_TXNGetData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetData", 0x1620c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], output = call->words[3];
    uint32 range[] = {call->words[1], call->words[2]};
    if (!object || !output || (range[0] != UINT32_MAX && range[1] < range[0]))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, text, length, feature, format;
    Byte wide;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0xc, &text) ||
        !cfp_get(text + 6, &length) || !cfp_get(object + 0xaa, &format) ||
        !cfp_get(textension_companion_toc(&reference) - 0x268, &feature) || !toolbox_utils_read_byte(feature, &wide))
        return 0;
    if (range[0] == 0x7fffffff || range[1] == 0x7fffffff || (wide == 0 && format == 2))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!textension_companion_resolve_range(&reference, object, range) || !cfp_write(output, 0))
        return 0;
    if (range[1] > length)
        range[1] = length;
    if (range[0] > range[1])
        return textension_companion_result(call, (uint32)-0x55f3);
    uint32 handle = 0, bytes = 0, status = 0;
    int success = 1;
    for (uint32 position = range[0];;) {
        uint32 raw_count = 0, run, plain = 0;
        const uint32 lookup[] = {document, position, US_TO_SYN68K(&raw_count)};
        if (!cfp_private(&reference, 0x20f54, lookup, NELEM(lookup), &run) ||
            (run && !textension_companion_virtual(run, 0x5c, &run, 1, &plain))) {
            success = 0;
            break;
        }
        uint32 count = CL(raw_count);
        const uint32 remaining = range[1] - position;
        if (!plain) {
            if (handle || count < remaining)
                status = (uint32)-0x55f3;
            else if (run) {
                const uint32 copy[] = {run, output};
                success = textension_companion_virtual(run, 0xcc, copy, NELEM(copy), &status);
            }
            break;
        }
        if (count > remaining)
            count = remaining;
        if (!count && remaining) {
            status = (uint32)-0x55f3;
            break;
        }
        const uint32 extra = wide ? count * 2 : count;
        if (!handle) {
            uint16 error = 0;
            const uint32 allocate[] = {extra, 0, US_TO_SYN68K(&error)};
            success = cfp_private(&reference, 0x39210, allocate, NELEM(allocate), &handle);
            status = (int32)(int16)CW(error);
        }
        else {
            const uint32 resize[] = {handle, bytes + extra};
            success = cfp_private(&reference, 0x5bf04, resize, NELEM(resize), NULL) &&
                      cfp_private(&reference, 0x5bf1c, NULL, 0, &status);
        }
        if (!success || status || !handle)
            break;
        uint32 source, destination;
        const uint32 locate[] = {text, position};
        if (!cfp_private(&reference, 0x33be8, locate, NELEM(locate), &source) || !cfp_get(handle, &destination)) {
            success = 0;
            break;
        }
        const uint32 move[] = {source, destination + bytes, extra};
        if (!cfp_private(&reference, 0x5bd24, move, NELEM(move), NULL)) {
            success = 0;
            break;
        }
        bytes += extra;
        if (count == remaining)
            break;
        position += count;
    }
    if (handle && (!success || status))
        success = cfp_private(&reference, 0x5bf34, &handle, 1, NULL) && success;
    else if (handle)
        success = cfp_write(output, handle);
    return success && textension_companion_status(call, &reference, (int32)(int16)status);
}

static int carbon_textension_TXNSetDataFromFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetDataFromFile", 0x139d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], format = call->words[2];
    uint32 first = call->words[4], last = call->words[5];
    if (!object || first > last ||
        (format != T('t', 'x', 't', 'n') && format != T('T', 'E', 'X', 'T') && format != T('u', 't', 'x', 't') &&
         format != T('P', 'I', 'C', 'T') && format != T('M', 'o', 'o', 'V') && format != T('s', 'f', 'i', 'l') &&
         format != T('A', 'I', 'F', 'F')))
        return textension_companion_result(call, (int32)paramErr);
    Byte locked;
    if (!toolbox_utils_read_byte(object + 0xa0, &locked))
        return 0;
    if (locked == 1)
        return textension_companion_result(call, (uint32)-0x1482);
    const int16 file = call->words[1];
    _Alignas(8) FCBPBRec block = {0};
    _Alignas(8) Str255 filename = {0};
    _Alignas(8) FSSpec spec = {0};
    const uint32 filename_address = CL(US_TO_SYN68K(filename));
    memcpy((Byte*)&block + offsetof(FCBPBRec, ioNamePtr), &filename_address, sizeof(filename_address));
    block.ioRefNum = CW(file);
    const uint32 block_address = US_TO_SYN68K(&block);
    uint32 status;
    if (!cfp_private(&reference, 0x5bf4c, &block_address, 1, &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);
    if (filename[0] >= sizeof(spec.name))
        return textension_companion_result(call, (int32)bdNamErr);
    memcpy(spec.name, filename, filename[0] + 1);
    spec.vRefNum = block.ioFCBVRefNum;
    spec.parID = block.ioFCBParID;

    const uint32 toc = textension_companion_toc(&reference);
    uint32 offset_mode, unicode_flag;
    Byte native_offsets;
    if (!cfp_get(object + 0xaa, &offset_mode) || !cfp_get(toc - 0x268, &unicode_flag) ||
        !toolbox_utils_read_byte(unicode_flag, &native_offsets))
        return 0;
    const bool use_selection = first == UINT32_MAX;
    if (offset_mode == 2 && !native_offsets && !use_selection && (first || last)) {
        uint32 converter;
        _Alignas(8) uint32 input[] = {CL(first), CL(last)}, output[] = {CL(first), CL(last)};
        if (!cfp_get(toc - 0x214, &converter))
            return 0;
        const uint32 translate[] = {converter, object, US_TO_SYN68K(input), US_TO_SYN68K(output)};
        if (!cfp_private(&reference, 0x51e1c, translate, NELEM(translate), NULL))
            return 0;
        first = CL(output[0]);
        last = CL(output[1]);
    }
    _Alignas(8) Byte range[12] = {0};
    textension_companion_selection_record(range, first, last, 0, 1);
    if (use_selection) {
        uint32 document, editor;
        if (!textension_companion_document(object, &document) || !cfp_get(document + 0x22, &editor))
            return 0;
        const uint32 selection[] = {editor, US_TO_SYN68K(range)};
        if (!cfp_private(&reference, 0x430d8, selection, NELEM(selection), NULL))
            return 0;
    }
    uint32 words[3];
    memcpy(words, range, sizeof(words));
    const uint32 insert[] = {object,       US_TO_SYN68K(&spec), file, format,        CL(words[0]),
                             CL(words[1]), CL(words[2]),        0,    call->words[3]};
    return cfp_private(&reference, 0x1b9a4, insert, NELEM(insert), &call->words[0]);
}

static int carbon_textension_TXNGetContinuousTypeAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetContinuousTypeAttributes", 0x14820, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], update_flags = call->words[1];
    if (!object || !update_flags)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, style, text_style;
    if (!textension_companion_document(object, &document) || !cfp_private(&reference, 0x29f44, &document, 1, &style) ||
        !cfp_write(update_flags, 0))
        return 0;
    if (!style)
        return textension_companion_result(call, noErr);
    if (!textension_companion_virtual(style, 0x5c, &style, 1, &text_style))
        return 0;
    if (text_style) {
        uint32 editor;
        _Alignas(8) Byte range[12];
        if (!cfp_get(document + 0x22, &editor))
            return 0;
        const uint32 selection[] = {editor, US_TO_SYN68K(range)};
        if (!cfp_private(&reference, 0x430d8, selection, NELEM(selection), NULL))
            return 0;
        uint32 start, end;
        memcpy(&start, range, sizeof(start));
        memcpy(&end, range + 6, sizeof(end));
        const uint32 update[] = {style, call->words[2], call->words[3], update_flags, CL(start), CL(end), object};
        if (!cfp_private(&reference, 0x143d4, update, NELEM(update), NULL))
            return 0;
    }
    return textension_companion_result(call, noErr);
}

static int carbon_textension_TXNPsuedoUnicodeKeyDown(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNPsuedoUnicodeKeyDown", 0x12c80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], supplied_event = call->words[1], text_address = call->words[2];
    const uint32 size = call->words[3], toc = textension_companion_toc(&reference);
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 feature, document;
    Byte unicode;
    if (!cfp_get(toc - 0x268, &feature) || !toolbox_utils_read_byte(feature, &unicode) ||
        !textension_companion_document(object, &document))
        return 0;
    if (unicode != 1)
        return textension_companion_result(call, (int32)paramErr);
    _Alignas(8) EventRecord event = {0};
    const uint32 event_address = US_TO_SYN68K(&event);
    if (supplied_event) {
        const void* source = ROMlib_carbon_guest_memory(supplied_event, sizeof(event), 0);
        if (!source)
            return textension_companion_result(call, (int32)paramErr);
        memcpy(&event, source, sizeof(event));
    }
    else {
        const void* source = ROMlib_carbon_guest_memory(text_address, 2, 0);
        if (!source || size < 2)
            return textension_companion_result(call, (int32)paramErr);
        const uint32 fetch[] = {0, event_address};
        if (!cfp_private(&reference, 0x5bc7c, fetch, NELEM(fetch), NULL))
            return 0;
        uint16 character;
        memcpy(&character, source, sizeof(character));
        event.what = CW(keyDown);
        event.message = CL((uint32)CW(character));
    }
    const Byte character = CL(event.message);
    uint32 filter;
    if (!cfp_private(&reference, 0x11d20, &event_address, 1, &filter))
        return 0;
    if (filter && ((character >= 0x1c && character <= 0x1f) || character == 1 || character == 4 || character == 11 ||
                   character == 12 || (CW(event.modifiers) & 0x100))) {
        const uint32 dispatch[] = {object, event_address};
        return cfp_private(&reference, 0x5ba9c, dispatch, NELEM(dispatch), NULL) &&
               textension_companion_result(call, noErr);
    }
    _Alignas(8) Byte key[0x50] = {0};
    const uint32 key_address = US_TO_SYN68K(key);
    const uint32 translate[] = {document, event_address, 0, key_address};
    if (!textension_companion_virtual(document, 0x20, translate, NELEM(translate), NULL))
        return 0;
    uint16 flags;
    memcpy(&flags, key + 0x44, sizeof(flags));
    flags = CW(flags);
    if (flags & 0x800) {
        uint32 enable_address;
        Byte tsm;
        if (!cfp_get(toc - 0x26c, &enable_address) || !toolbox_utils_read_byte(enable_address, &tsm))
            return 0;
        if (tsm) {
            uint32 raw_start = 0, raw_end = 0, provisional;
            const uint32 query[] = {document, US_TO_SYN68K(&raw_start), US_TO_SYN68K(&raw_end)};
            if (!cfp_private(&reference, 0x44d74, query, NELEM(query), &provisional))
                return 0;
            if (provisional) {
                _Alignas(8) uint32 input[] = {0, CL(text_address), CL(size / 2), 0};
                _Alignas(8) Byte description[32] = {0};
                const uint32 convert[] = {US_TO_SYN68K(description), US_TO_SYN68K(input)};
                const uint32 insert[] = {document, CL(raw_start), CL(raw_start), convert[0], 0};
                return cfp_private(&reference, 0x2a844, convert, NELEM(convert), NULL) &&
                       cfp_private(&reference, 0x1f528, &object, 1, NULL) &&
                       cfp_private(&reference, 0x45080, insert, NELEM(insert), &call->words[0]);
            }
        }
    }
    if (flags) {
        if (size > 0x32)
            return textension_companion_result(call, noErr);
        if (character < 32 && character != 9 && character != 13)
            key[0x12] = character;
        else {
            const uint32 required = character == 127 ? 3 : size;
            const Byte* text = required ? ROMlib_carbon_guest_memory(text_address, required, 0) : NULL;
            if (required && !text)
                return textension_companion_result(call, (int32)paramErr);
            if (character == 127)
                key[0x12] = text[2];
            else {
                uint16 units;
                memcpy(&units, key + 0x10, sizeof(units));
                if ((int16)CW(units) < 2) {
                    units = CW((uint16)(size / 2));
                    memcpy(key + 0x10, &units, sizeof(units));
                    if (size)
                        memcpy(key + 0x12, text, size);
                }
                else {
                    const unsigned previous = CW(units) * 2;
                    if (previous > 0x32)
                        return textension_companion_result(call, (int32)paramErr);
                    const bool line_end = size >= 4 && text[2] == 0 && (text[3] == 10 || text[3] == 13);
                    if (line_end && size <= previous) {
                        const Byte* full_text = ROMlib_carbon_guest_memory(text_address, size + 2, 0);
                        if (!full_text)
                            return textension_companion_result(call, (int32)paramErr);
                        const unsigned tail = previous - size;
                        memmove(key + 0x10 + size, key + 0x13, tail);
                        memcpy(key + 0x12, full_text, 2);
                        memcpy(key + 0x12 + tail, full_text + 4, size - 2);
                    }
                    else {
                        memmove(key + 0x14, key + 0x13, previous - 2);
                        if (size)
                            memcpy(key + 0x12, text, size);
                    }
                }
            }
        }
        flags = CW((uint16)(flags | 0x10));
        memcpy(key + 0x44, &flags, sizeof(flags));
    }
    const uint32 edit[] = {object, key_address, event_address};
    return cfp_private(&reference, 0x1d290, edit, NELEM(edit), NULL) && textension_companion_result(call, noErr);
}

static int carbon_textension_TXNDragTracker(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDragTracker", 0x18d84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 context = call->words[0] + 0xbc;
    if (!call->words[0])
        return textension_companion_result(call, (int32)paramErr);
    const uint32 track[] = {context, (uint16)call->words[2], call->words[4], (Byte)call->words[5]};
    return textension_companion_virtual(context, 4, track, NELEM(track), &call->words[0]);
}

static int carbon_textension_TXNDragReceiver(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNDragReceiver", 0x18dc0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 context = call->words[0] + 0xbc, window = call->words[2], drag = call->words[3];
    if (!call->words[0])
        return textension_companion_result(call, (int32)paramErr);
    uint32 status, attributes = 0;
    const uint32 receive[] = {context, drag, (Byte)call->words[4]};
    if (!textension_companion_virtual(context, 8, receive, NELEM(receive), &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);
    const uint32 query[] = {drag, US_TO_SYN68K(&attributes)};
    if (!cfp_private(&reference, 0x5c5f4, query, NELEM(query), NULL))
        return 0;
    if (CL(attributes) & 4) {
        uint32 front;
        if (!cfp_private(&reference, 0x5bd3c, NULL, 0, &front) ||
            (window != front && !cfp_private(&reference, 0x5c60c, &window, 1, NULL)))
            return 0;
    }
    return textension_companion_result(call, noErr);
}

static int carbon_textension_TXNSetData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetData", 0x1665c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], format = call->words[1], source = call->words[2], size = call->words[3];
    uint32 first = call->words[4], last = call->words[5];
    if (!object || (last < first && first != UINT32_MAX))
        return textension_companion_result(call, (int32)paramErr);
    Byte locked, unicode;
    const uint32 toc = textension_companion_toc(&reference);
    if (!toolbox_utils_read_byte(object + 0xa0, &locked) || !toolbox_utils_read_byte(toc + 0x39b8, &unicode))
        return 0;
    if (locked == 1)
        return textension_companion_result(call, (uint32)-0x1482);
    if (first == last && !size)
        return textension_companion_result(call, noErr);
    const bool inserting = source && size;
    const uint32 plain_format = unicode ? T('u', 't', 'x', 't') : T('T', 'E', 'X', 'T');
    if (inserting && format != plain_format)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (inserting && !ROMlib_carbon_guest_memory(source, size, 0))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, text, length, editor;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0xc, &text) ||
        !cfp_get(text + 6, &length) || !cfp_get(document + 0x22, &editor))
        return 0;
    if (!inserting && !length)
        return textension_companion_status(call, &reference, 0);
    if (first == 0x7fffffff)
        first = length;
    if (last == 0x7fffffff)
        last = length;
    uint32 offset_mode;
    if (!cfp_get(object + 0xaa, &offset_mode))
        return 0;
    if (!inserting && !unicode && offset_mode == 2 && first != UINT32_MAX && (first || last)) {
        _Alignas(8) const uint32 input[] = {CL(first * 2), CL(last * 2)};
        _Alignas(8) uint32 output[] = {CL(first), CL(last)};
        const uint32 translate[] = {toc + 0x5688, object, US_TO_SYN68K(input), US_TO_SYN68K(output)};
        if (!cfp_private(&reference, 0x51e1c, translate, NELEM(translate), NULL))
            return 0;
        first = CL(output[0]);
        last = CL(output[1]);
    }
    _Alignas(8) Byte selected[12], range[14] = {0}, override[32] = {0}, stream[32] = {0};
    const uint32 read[] = {editor, US_TO_SYN68K(selected)};
    if (!cfp_private(&reference, 0x430d8, read, NELEM(read), NULL))
        return 0;
    uint32 selection_start, selection_end;
    memcpy(&selection_start, selected, 4);
    memcpy(&selection_end, selected + 6, 4);
    uint32 override_address = 0;
    if (first != UINT32_MAX) {
        if (!inserting) {
            if (last > length)
                last = length;
            if (first > last)
                first = last;
        }
        if (first != CL(selection_start) || last != CL(selection_end)) {
            uint32 start = CL(first), end = CL(last);
            memcpy(range + 6, &start, 4);
            memcpy(range + 10, &end, 4);
            const uint32 parameter[] = {US_TO_SYN68K(override), 0, US_TO_SYN68K(range), sizeof(range), 0x80000000};
            if (!cfp_private(&reference, 0x33140, parameter, NELEM(parameter), NULL))
                return 0;
            override_address = parameter[0];
        }
    }
    const uint32 stream_address = US_TO_SYN68K(stream);
    if (inserting) {
        _Alignas(8) uint32 input[] = {0, CL(source), CL(unicode ? size / 2 : size), 0};
        const uint32 convert[] = {stream_address, US_TO_SYN68K(input)};
        if (!cfp_private(&reference, 0x2a844, convert, NELEM(convert), NULL))
            return 0;
    }
    else {
        stream[0x1d] = 1;
        stream[0x1e] = 1;
    }
    uint32 status;
    const uint32 edit[] = {object, override_address, stream_address};
    if (!cfp_private(&reference, 0x165b4, edit, NELEM(edit), &status))
        return 0;
    if ((int16)status)
        return textension_companion_result(call, (int32)(int16)status);
    uint32 changes;
    uint16 flags;
    const void* raw_flags = ROMlib_carbon_guest_memory(toc + 0x3148, sizeof(flags), 0);
    if (!raw_flags || !cfp_get(object + 0xf6, &changes) || !cfp_write(object + 0xf6, changes + 1))
        return 0;
    memcpy(&flags, raw_flags, sizeof(flags));
    const uint32 refresh[] = {object, 0, 1};
    return (!(CW(flags) & 0x10) || cfp_private(&reference, 0x19e0c, refresh, NELEM(refresh), NULL)) &&
           (!(CW(flags) & 0x40) || cfp_private(&reference, 0x1b2a8, refresh, NELEM(refresh), NULL)) &&
           textension_companion_status(call, &reference, 0);
}

static int textension_companion_run_encoding(const ROMlib_carbon_reference* reference, uint32 run, Byte unicode,
                                             uint32* encoding, uint32* status)
{
    *status = 0;
    if (unicode) {
        const uint32 create[] = {0x103, 0, 0};
        return cfp_private(reference, 0x5bf7c, create, NELEM(create), encoding);
    }
    _Alignas(8) Byte font_name[256] = {0};
    uint16 family = 0;
    uint32 family_found, script, raw_encoding = 0;
    const uint32 family_lookup[] = {run, T('f', 'o', 'n', 't'), US_TO_SYN68K(&family)};
    if (!cfp_private(reference, 0x327f4, family_lookup, NELEM(family_lookup), &family_found))
        return 0;
    const uint32 font_lookup[] = {(int16)CW(family), US_TO_SYN68K(font_name)};
    if ((family_found && !cfp_private(reference, 0x5bf94, font_lookup, NELEM(font_lookup), NULL)) ||
        !textension_companion_virtual(run, 0x74, &run, 1, &script))
        return 0;
    const uint32 upgrade[] = {script, (uint32)-128, (uint32)-128, font_lookup[1], US_TO_SYN68K(&raw_encoding)};
    if (!cfp_private(reference, 0x5bfac, upgrade, NELEM(upgrade), status))
        return 0;
    *encoding = CL(raw_encoding);
    return 1;
}

static int carbon_textension_TXNFind(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNFind", 0x179a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], query = call->words[1], type = call->words[2], options = call->words[3];
    const uint32 text_type = T('T', 'E', 'X', 'T'), picture_type = T('P', 'I', 'C', 'T');
    const uint32 movie_type = T('m', 'o', 'o', 'v'), sound_type = T('s', 'n', 'd', ' ');
    if (!object || call->words[4] >= call->words[5] || (type == text_type && !query) ||
        (type != text_type && type != picture_type && type != movie_type && type != sound_type))
        return textension_companion_result(call, (int32)paramErr);
    if (call->words[6])
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 first_result, last_result, pattern[3] = {0};
    if (!ROMlib_carbon_frame_word(call, 8, &first_result) || !ROMlib_carbon_frame_word(call, 9, &last_result))
        return 0;
    if (!first_result || !last_result)
        return textension_companion_result(call, (int32)paramErr);
    if (type == text_type) {
        for (unsigned index = 0; index < NELEM(pattern); ++index)
            if (!cfp_get(query + index * 4, &pattern[index]))
                return 0;
    }
    uint32 range[] = {call->words[4], call->words[5]};
    uint32 document, storage, length, flag_address;
    Byte unicode;
    if (!textension_companion_resolve_range(&reference, object, range) ||
        !textension_companion_document(object, &document) || !cfp_get(document + 0xc, &storage) ||
        !cfp_get(storage + 6, &length) || !cfp_get(textension_companion_toc(&reference) - 0x268, &flag_address) ||
        !toolbox_utils_read_byte(flag_address, &unicode) || !cfp_write(first_result, UINT32_MAX) ||
        !cfp_write(last_result, UINT32_MAX))
        return 0;

    const uint32 end = range[1] < length ? range[1] : length;
    uint32 position = range[0], status = (uint32)-0x55f8;
    while (position < end) {
        uint32 first = position, count = 0, encoding = 0;
        bool more = false;
        while (position < end) {
            uint32 raw_count = 0, run, text;
            const uint32 lookup[] = {document, position, US_TO_SYN68K(&raw_count)};
            if (!cfp_private(&reference, 0x20f54, lookup, NELEM(lookup), &run))
                return 0;
            uint32 available = CL(raw_count);
            if (!run || !available) {
                position = end;
                break;
            }
            if (available > end - position)
                available = end - position;
            if (!textension_companion_virtual(run, 0x5c, &run, 1, &text))
                return 0;
            bool match = false;
            if (text && type == text_type) {
                uint32 run_encoding = 0, lookup_status;
                if (!textension_companion_run_encoding(&reference, run, unicode, &run_encoding, &lookup_status))
                    return 0;
                if (lookup_status)
                    return textension_companion_result(call, lookup_status);
                match = run_encoding == pattern[2];
                if (match)
                    encoding = run_encoding;
            }
            else if (!text && type != text_type) {
                uint32 run_type;
                if (!textension_companion_virtual(run, 0x14, &run, 1, &run_type))
                    return 0;
                match = (type == picture_type && (run_type == picture_type || run_type == T('p', 'i', 'c', 't'))) ||
                        (type == movie_type && run_type == movie_type) ||
                        (type == sound_type && run_type == T('A', 'I', 'F', 'F'));
                if (match)
                    return cfp_write(first_result, position) && cfp_write(last_result, position + 1) &&
                           textension_companion_result(call, noErr);
            }
            if (!match && count) {
                more = true;
                break;
            }
            position += available;
            if (match)
                count = position - first;
            else
                first = position;
        }
        if (!count)
            break;
        uint32 data;
        Byte matched = 0;
        const uint32 locate[] = {storage, first};
        if (!cfp_private(&reference, 0x33be8, locate, NELEM(locate), &data))
            return 0;
        const uint32 search[] = {pattern[0],
                                 pattern[1],
                                 pattern[2],
                                 type,
                                 data,
                                 encoding,
                                 first,
                                 count,
                                 first_result,
                                 last_result,
                                 US_TO_SYN68K(&matched),
                                 document,
                                 options};
        if (!cfp_private(&reference, unicode ? 0x17244 : 0x17484, search, NELEM(search), &status))
            return 0;
        if (!status || !more)
            break;
    }
    return textension_companion_result(call, status);
}

static int textension_companion_control_value(const ROMlib_carbon_reference* reference, uint32 object, uint32 document,
                                              uint32 tag, uint32 output, uint32* status)
{
    uint32 value = 0, state;
    Byte byte;
    *status = 0;
    switch (tag) {
    case T('l', 'n', 'd', 'r'):
        if (document) {
            if (!cfp_get(document + 0x1e, &state) || !toolbox_utils_read_byte(state + 0x2e, &byte))
                return 0;
            value = (int32)(int8)byte;
        }
        else if (!cfp_private(reference, 0x5bd0c, NULL, 0, &value))
            return 0;
        if (value == UINT32_MAX)
            value = 1;
        break;
    case T('j', 'u', 's', 't'):
        if (document) {
            uint32 paragraph, style;
            if (!cfp_get(document + 0x2e, &paragraph))
                return 0;
            const uint32 lookup[] = {paragraph, 0, 0};
            if (!textension_companion_virtual(paragraph, 0xc, lookup, NELEM(lookup), &style))
                return 0;
            if (style) {
                uint32 found;
                _Alignas(8) Byte justification = 0;
                const uint32 read[] = {style, tag, US_TO_SYN68K(&justification)};
                if (!cfp_private(reference, 0x327f4, read, NELEM(read), &found))
                    return 0;
                if (found) {
                    value = (int32)(int8)justification;
                    break;
                }
            }
        }
        const void* raw = ROMlib_carbon_guest_memory(0xbac, 2, 0);
        uint16 direction;
        if (!raw)
            return 0;
        memcpy(&direction, raw, sizeof(direction));
        value = (int32)(int16)CW(direction);
        break;
    case T('i', 'o', 'p', 'v'):
        if (!toolbox_utils_read_byte(object + 0xa0, &byte))
            return 0;
        value = byte;
        break;
    case T('n', 'u', 'i', 'o'):
        if (!cfp_private(reference, 0x1af34, &object, 1, &value))
            return 0;
        break;
    case T('s', 'l', 's', 't'):
        if (document) {
            if (!cfp_get(document + 0x22, &state) || !toolbox_utils_read_byte(state + 0x1c, &byte))
                return 0;
            value = (int8)byte > 0;
        }
        break;
    case T('i', 'n', 's', 't'):
        if (document && !textension_companion_virtual(document, 0x54, &document, 1, &value))
            return 0;
        break;
    case T('w', 'w', 'r', 's'):
        if (document) {
            if (!cfp_get(document + 0x26, &state) || !toolbox_utils_read_byte(state + 0x1e, &byte))
                return 0;
            value = byte;
        }
        break;
    case T('k', 'b', 's', 'y'):
        if (document && !toolbox_utils_read_byte(document + 0x39, &byte))
            return 0;
        value = !document || !byte;
        break;
    case T('a', 'u', 'i', 'n'):
        if (document) {
            if (!toolbox_utils_read_byte(document + 0x38, &byte))
                return 0;
            value = byte;
        }
        break;
    case T('t', 'a', 'b', 's'): {
        const uint32 tab[] = {object, output};
        return cfp_private(reference, 0x15b80, tab, NELEM(tab), status);
    }
    case T('r', 'f', 'c', 'n'):
    case T('v', 'i', 's', 'b'):
        if (!document) {
            *status = (uint32)(int32)paramErr;
            return 1;
        }
        if (tag == T('r', 'f', 'c', 'n')) {
            if (!cfp_get(object + 0x134, &value))
                return 0;
        }
        else if (!cfp_private(reference, 0x8198, &document, 1, &value))
            return 0;
        break;
    case T('m', 'a', 'r', 'g'): {
        uint32 target, layout, layout_frame;
        if (!document || !cfp_get(output, &target) || !cfp_get(document + 0x1e, &layout) ||
            !cfp_get(layout + 0xa, &layout_frame)) {
            *status = (uint32)(int32)paramErr;
            return 1;
        }
        void* margins = ROMlib_carbon_guest_memory(target, 8, 1);
        if (!margins) {
            *status = (uint32)(int32)paramErr;
            return 1;
        }
        _Alignas(8) uint16 bounds[4];
        const uint32 get[] = {layout_frame, US_TO_SYN68K(bounds), 1};
        if (!textension_companion_virtual(layout_frame, 0x1c, get, NELEM(get), NULL))
            return 0;
        memcpy(margins, bounds, sizeof(bounds));
        return 1;
    }
    default: {
        const uint32 get[] = {object, tag, output};
        return cfp_private(reference, 0x159e0, get, NELEM(get), status);
    }
    }
    return cfp_write(output, value);
}

static int carbon_textension_TXNGetTXNObjectControls(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNGetTXNObjectControls", 0x15c40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], count = call->words[1], tags = call->words[2], values = call->words[3];
    if (!tags || !values || count > UINT32_MAX / 4 ||
        (count &&
         (!ROMlib_carbon_guest_memory(tags, count * 4, 0) || !ROMlib_carbon_guest_memory(values, count * 4, 1))))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document = 0;
    if (object && !textension_companion_document(object, &document))
        return 0;
    for (uint32 index = 0; index < count; ++index) {
        uint32 tag, status;
        if (!cfp_get(tags + 4 * index, &tag) ||
            !textension_companion_control_value(&reference, object, document, tag, values + 4 * index, &status))
            return 0;
        if (status)
            return textension_companion_result(call, status);
    }
    uint32 global_error;
    return cfp_get(textension_companion_toc(&reference) - 0x25c, &global_error) &&
           cfp_get(global_error, &call->words[0]);
}

static void textension_companion_discard_object(const ROMlib_carbon_reference* reference, uint32 object)
{
    cfp_private(reference, 0x1ff50, &object, 1, NULL);
    cfp_private(reference, 0x39fc4, &object, 1, NULL);
}

static int carbon_textension_TXNNewObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNNewObject", 0x12338, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 frame_output, refcon;
    if (!ROMlib_carbon_frame_word(call, 8, &frame_output) || !ROMlib_carbon_frame_word(call, 9, &refcon))
        return 0;

    const uint32 output = call->words[7], options = call->words[3], window = call->words[1];
    uint32 global_error, status;
    const uint32 toc = textension_companion_toc(&reference);
    if (!cfp_get(toc - 0x25c, &global_error) || !cfp_get(global_error, &status) ||
        (status != (uint32)-108 && !cfp_write(global_error, 0)))
        return 0;
    if (!output)
        return textension_companion_result(call, (int32)paramErr);
    if (!cfp_write(output, 0))
        return 0;
    if (options & 0x10) {
        uint32 feature;
        Byte unicode;
        if (!cfp_get(toc - 0x268, &feature) || !toolbox_utils_read_byte(feature, &unicode))
            return 0;
        if (unicode)
            return textension_companion_result(call, (uint32)-0x55fd);
    }
    const uint32 format = call->words[5] == T('T', 'E', 'X', 'T') ? call->words[5] : T('t', 'x', 't', 'n');
    const uint32 bounds_address = call->words[2] ? call->words[2] : window + 0x10;
    const void* requested =
        (call->words[2] || window) ? ROMlib_carbon_guest_memory(bounds_address, sizeof(Rect), 0) : NULL;
    if (!requested)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    _Alignas(8) Rect bounds;
    memcpy(&bounds, requested, sizeof(bounds));

    uint32 object;
    const uint32 bytes = 0x138;
    if (!cfp_private(&reference, 0x39f6c, &bytes, 1, &object))
        return 0;
    if (!object)
        return textension_companion_result(call, (int32)memFullErr);
    const uint32 vertical = object + 0x16, horizontal = object + 0x36, drag = object + 0xbc, print = object + 0xe8;
    if (!cfp_private(&reference, 0x20b14, &vertical, 1, NULL) ||
        !cfp_private(&reference, 0x20b14, &horizontal, 1, NULL) || !cfp_private(&reference, 0x20644, &drag, 1, NULL) ||
        !cfp_private(&reference, 0x48ad4, &print, 1, NULL)) {
        cfp_private(&reference, 0x39fc4, &object, 1, NULL);
        return 0;
    }
    const unsigned zero_fields[] = {0xf6, 0x11c, 0x120, 0x124, 0x128, 0x12c};
    for (unsigned index = 0; index < NELEM(zero_fields); ++index) {
        if (!cfp_write(object + zero_fields[index], 0)) {
            cfp_private(&reference, 0x39fc4, &object, 1, NULL);
            return 0;
        }
    }
    const uint32 construct[] = {object,         (options >> 1) & 1, 0,      options,        window,
                                call->words[2], call->words[4],     format, call->words[0], call->words[6]};
    if (!cfp_private(&reference, 0x1c164, construct, NELEM(construct), &status) || !cfp_write(object + 0x134, refcon)) {
        textension_companion_discard_object(&reference, object);
        return 0;
    }
    if (status) {
        textension_companion_discard_object(&reference, object);
        return textension_companion_result(call, status);
    }
    if (options & 9)
        bounds.right = CW((int16)CW(bounds.right) - 15);
    if (options & 5)
        bounds.bottom = CW((int16)CW(bounds.bottom) - 15);

    uint32 document, layout, layout_frame;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x1e, &layout) ||
        !cfp_get(layout + 0xa, &layout_frame)) {
        textension_companion_discard_object(&reference, object);
        return 0;
    }
    _Alignas(8) Byte frame_storage[0x118] = {0};
    const uint32 initial_frame = CL((uint32)-2);
    memcpy(frame_storage + 0x110, &initial_frame, sizeof(initial_frame));
    const uint32 bounds_pointer = US_TO_SYN68K(&bounds), geometry = US_TO_SYN68K(frame_storage);
    const uint32 layout_bounds[] = {layout, bounds_pointer};
    const uint32 frame_bounds[] = {layout_frame, bounds_pointer, geometry};
    if (!cfp_private(&reference, 0x24068, layout_bounds, NELEM(layout_bounds), NULL) ||
        !textension_companion_virtual(layout_frame, 0x34, frame_bounds, NELEM(frame_bounds), NULL)) {
        textension_companion_discard_object(&reference, object);
        return 0;
    }
    if (frame_output) {
        uint32 frame_id;
        if (!cfp_private(&reference, 0x34ac4, &geometry, 1, &frame_id) || !cfp_write(frame_output, frame_id)) {
            textension_companion_discard_object(&reference, object);
            return 0;
        }
    }
    const uint32 select[] = {object, !(options & 0x400)};
    return cfp_write(output, object) && cfp_private(&reference, 0x1fea0, select, NELEM(select), NULL) &&
           cfp_get(global_error, &call->words[0]);
}

static int textension_companion_control_status(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                               uint32 status)
{
    if (status)
        return textension_companion_result(call, status);
    uint32 global_error;
    return cfp_get(textension_companion_toc(reference) - 0x25c, &global_error) &&
           cfp_get(global_error, &call->words[0]);
}

static int textension_companion_set_tab(const ROMlib_carbon_reference* reference, uint32 object, uint32 tab_address,
                                        uint32* status)
{
    _Alignas(8) Byte default_tab[4] = {0};
    if (tab_address == UINT32_MAX) {
        const void* interval = ROMlib_carbon_guest_memory(textension_companion_toc(reference) + 0x49f4, 2, 0);
        if (!interval)
            return 0;
        memcpy(default_tab, interval, 2);
        tab_address = US_TO_SYN68K(default_tab);
    }
    const uint32 set[] = {object, tab_address};
    return cfp_private(reference, 0x15204, set, NELEM(set), status);
}

static int textension_companion_reset_controls(const ROMlib_carbon_reference* reference, uint32 object, uint32 document,
                                               uint32* status)
{
    uint32 direction, selection;
    if (!cfp_private(reference, 0x5bd0c, NULL, 0, &direction) || !cfp_get(document + 0x22, &selection))
        return 0;
    const uint32 set_direction[] = {object, direction}, reset[] = {object, 0}, document_reset[] = {document, 0};
    Byte* single_line = ROMlib_carbon_guest_memory(selection + 0x1c, 1, 1);
    if (!single_line || !cfp_private(reference, 0x14de8, set_direction, NELEM(set_direction), NULL) ||
        !cfp_private(reference, 0x14e98, reset, NELEM(reset), status) ||
        !cfp_private(reference, 0x1c154, reset, NELEM(reset), NULL))
        return 0;
    *single_line = 1;
    if (!textension_companion_virtual(document, 0x50, document_reset, NELEM(document_reset), NULL) ||
        !cfp_private(reference, 0x1a590, reset, NELEM(reset), NULL) ||
        !cfp_private(reference, 0x845c, document_reset, NELEM(document_reset), NULL))
        return 0;
    uint32 line_layout, layout, layout_frame;
    Byte wrap, *automatic = ROMlib_carbon_guest_memory(document + 0x38, 1, 1);
    if (!automatic || !cfp_get(document + 0x26, &line_layout) || !toolbox_utils_read_byte(line_layout + 0x1e, &wrap) ||
        !cfp_get(document + 0x1e, &layout) || !cfp_get(layout + 0xa, &layout_frame))
        return 0;
    if (wrap == 1)
        *automatic = 0;

    uint32 tab_status;
    if (!textension_companion_set_tab(reference, object, UINT32_MAX, &tab_status) ||
        !cfp_private(reference, 0x20448, reset, NELEM(reset), NULL) ||
        !cfp_private(reference, 0x20504, reset, NELEM(reset), NULL))
        return 0;
    _Alignas(8) Byte scratch[16] = {0};
    _Alignas(8) Rect rect;
    const void* original = ROMlib_carbon_guest_memory(textension_companion_toc(reference) + 0x3a10, sizeof(rect), 0);
    if (!original)
        return 0;
    memcpy(&rect, original, sizeof(rect));
    const uint32 update[] = {object, US_TO_SYN68K(scratch)};
    const uint32 limits[] = {layout_frame, US_TO_SYN68K(&rect), update[1]};
    return cfp_private(reference, 0x34b14, &update[1], 1, NULL) &&
           textension_companion_virtual(layout_frame, 0x18, limits, NELEM(limits), NULL) &&
           cfp_private(reference, 0x11aac, update, NELEM(update), NULL);
}

static int textension_companion_set_control(const ROMlib_carbon_reference* reference, uint32 object, uint32 document,
                                            Byte locked, uint32 tag, uint32 value, uint32* status)
{
    *status = 0;
    const uint32 arguments[] = {object, value == UINT32_MAX ? 0 : value};
    switch (tag) {
    case T('l', 'n', 'd', 'r'): {
        if (locked) {
            *status = (uint32)-0x1482;
            return 1;
        }
        uint32 direction = value;
        if (value == UINT32_MAX && !cfp_private(reference, 0x5bd0c, NULL, 0, &direction))
            return 0;
        const uint32 set[] = {object, direction};
        return cfp_private(reference, 0x14de8, set, NELEM(set), status);
    }
    case T('j', 'u', 's', 't'):
        if (locked) {
            *status = (uint32)-0x1482;
            return 1;
        }
        return cfp_private(reference, 0x14e98, arguments, NELEM(arguments), status);
    case T('n', 'u', 'i', 'o'):
        return cfp_private(reference, 0x20124, arguments, NELEM(arguments), NULL);
    case T('i', 'o', 'p', 'v'):
        return cfp_private(reference, 0x1c154, arguments, NELEM(arguments), NULL);
    case T('s', 'l', 's', 't'): {
        uint32 selection;
        if (!cfp_get(document + 0x22, &selection))
            return 0;
        Byte* flag = ROMlib_carbon_guest_memory(selection + 0x1c, 1, 1);
        if (!flag)
            return 0;
        *flag = (Byte)value || value == UINT32_MAX ? 1 : 0xff;
        return 1;
    }
    case T('i', 'n', 's', 't'): {
        const uint32 set[] = {document, arguments[1]};
        return textension_companion_virtual(document, 0x50, set, NELEM(set), status);
    }
    case T('w', 'w', 'r', 's'):
        return cfp_private(reference, 0x1a590, arguments, NELEM(arguments), NULL);
    case T('k', 'b', 's', 'y'): {
        const uint32 set[] = {document, value == 0};
        return cfp_private(reference, 0x845c, set, NELEM(set), NULL);
    }
    case T('a', 'u', 'i', 'n'):
        return cfp_private(reference, 0x151c8, arguments, NELEM(arguments), status);
    case T('t', 'a', 'b', 's'):
        return textension_companion_set_tab(reference, object, value, status);
    case T('r', 'f', 'c', 'n'):
        return cfp_write(object + 0x134, value);
    case T('m', 'a', 'r', 'g'): {
        const uint32 set[] = {object, value};
        return cfp_private(reference, 0x15324, set, NELEM(set), NULL);
    }
    case T('v', 'i', 's', 'b'): {
        const uint32 set[] = {document, (Byte)value};
        return cfp_private(reference, 0x8150, set, NELEM(set), NULL);
    }
    default:
        if (locked) {
            *status = (uint32)-0x1482;
            return 1;
        }
        const uint32 set[] = {object, tag, value};
        return cfp_private(reference, 0x1506c, set, NELEM(set), status);
    }
}

static int carbon_textension_TXNSetTXNObjectControls(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetTXNObjectControls", 0x15400, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], count = call->words[2], tags = call->words[3], values = call->words[4];
    const Byte reset = call->words[1];
    if (!object || !tags || !values ||
        (!reset && (count > UINT32_MAX / 4 || (count && (!ROMlib_carbon_guest_memory(tags, count * 4, 0) ||
                                                         !ROMlib_carbon_guest_memory(values, count * 4, 0))))))
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, status = 0;
    Byte locked;
    if (!textension_companion_document(object, &document) || !toolbox_utils_read_byte(object + 0xa0, &locked))
        return 0;
    if (reset) {
        if (locked)
            return textension_companion_result(call, (uint32)-0x1482);
        if (!textension_companion_reset_controls(&reference, object, document, &status))
            return 0;
    }
    else {
        for (uint32 index = 0; index < count; ++index) {
            uint32 tag, value;
            if (!cfp_get(tags + index * 4, &tag) || !cfp_get(values + index * 4, &value) ||
                !textension_companion_set_control(&reference, object, document, locked, tag, value, &status))
                return 0;
            if (status)
                break;
        }
    }
    return textension_companion_control_status(call, &reference, status);
}

static int textension_companion_font_script(const ROMlib_carbon_reference* reference, uint32 settings, uint32 script,
                                            Byte definition[14])
{
    const uint32 load[] = {settings, (int16)script, US_TO_SYN68K(definition)};
    return cfp_private(reference, 0x55094, load, NELEM(load), NULL);
}

static int textension_companion_font_default_attribute(const ROMlib_carbon_reference* reference, uint32 object,
                                                       uint32 range, uint32 tag, uint32 raw, unsigned width)
{
    _Alignas(8) Byte attribute[0x20] = {0};
    _Alignas(8) Byte value[4];
    if (width == 2) {
        const uint16 narrow = CW((uint16)raw);
        memcpy(value, &narrow, sizeof(narrow));
    }
    else {
        const uint32 wide = CL(raw);
        memcpy(value, &wide, sizeof(wide));
    }
    uint32 document;
    const uint32 pack[] = {US_TO_SYN68K(attribute), tag, US_TO_SYN68K(value), width, 0};
    if (!cfp_private(reference, 0x33140, pack, NELEM(pack), NULL) || !textension_companion_document(object, &document))
        return 0;
    const uint32 apply[] = {document, range, pack[0], 0};
    return textension_companion_virtual(document, 0x40, apply, NELEM(apply), NULL);
}

static int textension_companion_apply_font(const ROMlib_carbon_reference* reference, uint32 object, uint32 settings,
                                           uint32 script, uint32 range, const Byte previous[14])
{
    _Alignas(8) Byte current[14] = {0};
    if (!textension_companion_font_script(reference, settings, script, current))
        return 0;
    const uint32 source[] = {settings, (int16)script};
    uint32 family;
    if (!previous) {
        if (!cfp_private(reference, 0x54fb8, source, NELEM(source), &family))
            return 0;
    }
    else {
        memcpy(&family, current, sizeof(family));
        family = CL(family);
    }
    if ((!previous || memcmp(previous, current, 4)) &&
        !textension_companion_font_default_attribute(reference, object, range, T('f', 'o', 'n', 't'), family, 2))
        return 0;
    if (!previous || memcmp(previous + 4, current + 4, 4)) {
        uint32 point_size;
        if (!cfp_private(reference, 0x55018, source, NELEM(source), &point_size) ||
            !textension_companion_font_default_attribute(reference, object, range, T('s', 'i', 'z', 'e'), point_size,
                                                         2))
            return 0;
    }
    return (previous && previous[12] == current[12]) ||
           textension_companion_font_default_attribute(reference, object, range, T('f', 'a', 'c', 'e'), current[12], 4);
}

static int carbon_textension_TXNSetFontDefaults(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetFontDefaults", 0x18890, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], count = call->words[1], records = call->words[2];
    if (!object || !records || count > INT16_MAX || (count && !ROMlib_carbon_guest_memory(records, 14 * count, 0)))
        return textension_companion_result(call, (int32)paramErr);
    Byte locked;
    if (!toolbox_utils_read_byte(object + 0xa0, &locked))
        return 0;
    if (locked)
        return textension_companion_result(call, (uint32)-0x1482);
    uint32 document, settings;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x14, &settings))
        return 0;
    if (!settings)
        return textension_companion_status(call, &reference, 0);
    const uint32 selector = 0x16;
    _Alignas(8) Byte previous[14] = {0};
    uint32 script, status;
    const uint32 install[] = {settings, records, count};
    if (!cfp_private(&reference, 0x5bc64, &selector, 1, &script) ||
        !textension_companion_font_script(&reference, settings, script, previous) ||
        !cfp_private(&reference, 0x55114, install, NELEM(install), &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);

    uint32 size;
    if (!cfp_private(&reference, 0x5bb44, &object, 1, &size))
        return 0;
    _Alignas(8) Byte range[12] = {0};
    textension_companion_selection_record(range, 0, 0x7fffffff, 0, 0);
    const uint32 range_address = US_TO_SYN68K(range);
    if (!size) {
        return cfp_private(&reference, 0x5bc64, &selector, 1, &script) &&
               textension_companion_apply_font(&reference, object, settings, script, range_address, previous) &&
               textension_companion_status(call, &reference, 0);
    }

    uint32 editor;
    Byte keyboard;
    _Alignas(8) Byte selection[12];
    if (!cfp_get(document + 0x22, &editor) || !toolbox_utils_read_byte(document + 0x39, &keyboard))
        return 0;
    const uint32 save[] = {editor, US_TO_SYN68K(selection)}, inhibit[] = {document, 0};
    if (!cfp_private(&reference, 0x430d8, save, NELEM(save), NULL) ||
        !cfp_private(&reference, 0x845c, inhibit, NELEM(inhibit), NULL))
        return 0;
    int applied = 1;
    for (uint32 index = 0; index < count && applied; ++index) {
        uint32 record_script;
        applied = cfp_get(records + index * 14 + 8, &record_script) &&
                  textension_companion_apply_font(&reference, object, settings, record_script, range_address, NULL);
    }
    if (!textension_companion_document(object, &document))
        return 0;
    const uint32 restore_selection[] = {document, save[1], 1, 1}, restore_keyboard[] = {document, keyboard};
    const int restored =
        textension_companion_virtual(document, 0x2c, restore_selection, NELEM(restore_selection), NULL);
    return cfp_private(&reference, 0x845c, restore_keyboard, NELEM(restore_keyboard), NULL) && applied && restored &&
           textension_companion_status(call, &reference, 0);
}

static int carbon_textension_TXNSetTypeAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNSetTypeAttributes", 0x149b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], count = call->words[1], records = call->words[2];
    if (!object || !count || !records || count > UINT32_MAX / 12 || !ROMlib_carbon_guest_memory(records, count * 12, 0))
        return textension_companion_result(call, (int32)paramErr);
    Byte locked;
    if (!toolbox_utils_read_byte(object + 0xa0, &locked))
        return 0;
    if (locked)
        return textension_companion_result(call, (uint32)-0x1482);

    uint32 document, unicode_flag;
    Byte unicode;
    const uint32 toc = textension_companion_toc(&reference);
    if (!textension_companion_document(object, &document) || !cfp_get(toc - 0x268, &unicode_flag) ||
        !toolbox_utils_read_byte(unicode_flag, &unicode))
        return 0;
    uint32 first = call->words[3], last = call->words[4], flags = 0;
    if (first != UINT32_MAX) {
        uint32 mode;
        if (!cfp_get(object + 0xaa, &mode))
            return 0;
        if (last == 0x7fffffff) {
            uint32 storage;
            if (!cfp_get(document + 0xc, &storage) || !cfp_get(storage + 6, &last))
                return 0;
        }
        if (!unicode && mode == 2 && (first || last)) {
            uint32 converter;
            _Alignas(8) uint32 input[] = {CL(first * 2), CL(last * 2)}, output[] = {CL(first), CL(last)};
            if (!cfp_get(toc - 0x214, &converter))
                return 0;
            const uint32 translate[] = {converter, object, US_TO_SYN68K(input), US_TO_SYN68K(output)};
            if (!cfp_private(&reference, 0x51e1c, translate, NELEM(translate), NULL))
                return 0;
            first = CL(output[0]);
            last = CL(output[1]);
        }
        flags = 0x80000000;
    }
    else if (unicode) {
        uint32 editor;
        _Alignas(8) Byte selection[12];
        if (!cfp_get(document + 0x22, &editor))
            return 0;
        const uint32 read[] = {editor, US_TO_SYN68K(selection)};
        if (!cfp_private(&reference, 0x430d8, read, NELEM(read), NULL))
            return 0;
        memcpy(&first, selection, 4);
        memcpy(&last, selection + 6, 4);
        first = CL(first);
        last = CL(last);
    }
    _Alignas(8) Byte range[14] = {0};
    const uint32 begin = CL(first), end = CL(last);
    memcpy(range + 6, &begin, 4);
    memcpy(range + 10, &end, 4);

    uint32 status = 0;
    const uint32 font_id = T('f', 'o', 'n', 't'), font_size = T('s', 'i', 'z', 'e');
    for (uint32 index = 0; index < count; ++index) {
        uint32 tag, size, value, attribute_flags = flags;
        const uint32 record = records + index * 12;
        if (!cfp_get(record, &tag) || !cfp_get(record + 4, &size) || !cfp_get(record + 8, &value))
            return 0;
        if (tag == T('f', 'n', 't', 'n') && size >= 5) {
            uint16 family = 0;
            const Byte* name = ROMlib_carbon_guest_memory(value, 1, 0);
            if (!name || !ROMlib_carbon_guest_memory(value, *name + 1, 0))
                return textension_companion_result(call, (int32)paramErr);
            const uint32 lookup[] = {value, US_TO_SYN68K(&family)};
            if (!cfp_private(&reference, 0x5bed4, lookup, NELEM(lookup), NULL))
                return 0;
            value = CW(family);
            tag = font_id;
        }

        if (tag == font_id || tag == font_size) {
            if (tag == font_size) {
                if (value == 0x80000000 || value == 1) {
                    flags |= 2;
                    attribute_flags = flags;
                    value = value == 1 ? 1 : UINT16_MAX;
                }
                else
                    value = (value + 0x8000) >> 16;
            }
            const uint16 small = CW((uint16)value);
            memcpy(range, &small, sizeof(small));
        }
        else if (tag == T('k', 'l', 'o', 'r')) {
            const void* color = ROMlib_carbon_guest_memory(value, 6, 0);
            if (!color)
                return textension_companion_result(call, (int32)paramErr);
            memcpy(range, color, 6);
            attribute_flags |= 0x40;
        }
        else {
            if (tag == T('f', 'a', 'c', 'e'))
                attribute_flags |= 4;
            else if (!unicode) {
                status = (uint32)(int32)paramErr;
                continue;
            }
            const uint32 big_endian = CL(value);
            memcpy(range, &big_endian, sizeof(big_endian));
        }
        _Alignas(8) Byte attribute[32] = {0};
        const uint32 pack[] = {US_TO_SYN68K(attribute), tag, US_TO_SYN68K(range), sizeof(range), attribute_flags};
        const uint32 apply[] = {object, 0x10, pack[0], 0, 0};
        if (!cfp_private(&reference, 0x33140, pack, NELEM(pack), NULL) ||
            !cfp_private(&reference, 0x1b4d8, apply, NELEM(apply), &status))
            return 0;
    }
    return textension_companion_status(call, &reference, status);
}

static int textension_companion_initialize_memory(const ROMlib_carbon_reference* reference, uint32 options,
                                                  uint32 unicode_flag, uint32* status)
{
    const uint32 toc = textension_companion_toc(reference);
    Byte* enabled = ROMlib_carbon_guest_memory(unicode_flag, 1, 1);
    if (!enabled)
        return 0;
    uint32 version = 0, gestalt_error;
    const uint32 query[] = {T('u', 'i', 's', 'v'), US_TO_SYN68K(&version)};
    if (!cfp_private(reference, 0x5bc94, query, NELEM(query), &gestalt_error))
        return 0;
    if (!gestalt_error && (int32)CL(version) >= 0x30000 && !(options & 8))
        *enabled = 1;

    if (!(options & 0x10)) {
        const uint32 state = toc + 0x5770;
        return cfp_private(reference, 0x55308, &state, 1, NULL) && cfp_write(state + 0x10, toc + 0x14e8) &&
               cfp_write(state + 0x14, toc + 0x14f0);
    }
    const uint32 mode = *enabled ? 0xc0000 : 0x40000;
    if (!cfp_private(reference, 0x55b3c, &mode, 1, status))
        return 0;
    if (*status) {
        *status = (int32)(int16)*status;
        return 1;
    }
    Byte* owns_memory = ROMlib_carbon_guest_memory(toc + 0x2780, 1, 1);
    if (!owns_memory)
        return 0;
    *owns_memory = 1;
    if (!*enabled)
        return 1;

    uint32 controls, setting_address, memory_setting = 0, create_status;
    if (!cfp_get(toc - 0x244, &controls) || !cfp_get(toc - 0x24c, &setting_address))
        return 0;
    _Alignas(8) uint32 record[] = {CL(controls), CL(toc + 0x14d8), CL(toc + 0x14e0)};
    const uint32 allocate[] = {3, US_TO_SYN68K(record), setting_address};
    if (!cfp_private(reference, 0x5bcac, allocate, NELEM(allocate), &create_status) ||
        !cfp_get(setting_address, &memory_setting))
        return 0;
    if (!create_status && !cfp_private(reference, 0x5bcc4, &memory_setting, 1, &create_status))
        return 0;
    if (create_status) {
        if ((memory_setting && !cfp_private(reference, 0x5bcdc, &memory_setting, 1, NULL)) ||
            !cfp_private(reference, 0x55c10, NULL, 0, NULL))
            return 0;
        *owns_memory = 0;
    }
    return 1;
}

static int textension_companion_initialize_style(const ROMlib_carbon_reference* reference, uint32 options,
                                                 const Byte defaults[14])
{
    uint32 provider, style;
    const uint32 toc = textension_companion_toc(reference);
    if (options & 1) {
        _Alignas(8) Byte scratch[16] = {0};
        if (!cfp_get(toc + 0x194c, &provider))
            return 0;
        const uint32 setup[] = {provider, US_TO_SYN68K(scratch)};
        if (!cfp_private(reference, 0xb28, setup, NELEM(setup), NULL))
            return 0;
    }
    if ((options & 2) && (!cfp_get(toc + 0x1d28, &provider) || !cfp_private(reference, 0x14c8, &provider, 1, NULL)))
        return 0;
    if (!cfp_private(reference, 0x11b30, &options, 1, NULL) || !cfp_private(reference, 0x7acc, NULL, 0, &style) ||
        !style)
        return 0;

    _Alignas(8) uint16 family, size;
    _Alignas(8) uint32 face = CL((uint32)defaults[12]);
    _Alignas(8) Byte color[6];
    memcpy(&family, defaults + 2, 2);
    memcpy(&size, defaults + 4, 2);
    const void* initial_color = ROMlib_carbon_guest_memory(toc + 0x39c0, sizeof(color), 0);
    if (!initial_color)
        return 0;
    memcpy(color, initial_color, sizeof(color));
    const uint32 fields[][3] = {{style, T('f', 'o', 'n', 't'), US_TO_SYN68K(&family)},
                                {style, T('s', 'i', 'z', 'e'), US_TO_SYN68K(&size)},
                                {style, T('f', 'a', 'c', 'e'), US_TO_SYN68K(&face)},
                                {style, T('k', 'l', 'o', 'r'), US_TO_SYN68K(color)}};
    for (unsigned index = 0; index < NELEM(fields); ++index)
        if (!textension_companion_virtual(style, 0x2c, fields[index], NELEM(fields[index]), NULL))
            return 0;
    Byte* ready = ROMlib_carbon_guest_memory(toc + 0x39ac, 1, 1);
    uint32 allocator;
    if (!ready || !cfp_write(toc + 0x3ab0, style))
        return 0;
    *ready = 1;
    return cfp_private(reference, 0x39104, NULL, 0, &allocator) && cfp_write(toc + 0x39b0, allocator);
}

static int carbon_textension_TXNInitTextension(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_companion_reference("TXNInitTextension", 0x11f30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 records = call->words[0], count = call->words[1], options = call->words[2];
    if (count > UINT32_MAX / 14 || (records && count && !ROMlib_carbon_guest_memory(records, count * 14, 0)))
        return textension_companion_result(call, (int32)paramErr);

    const uint32 toc = textension_companion_toc(&reference);
    uint32 initialization_flag, unicode_flag, status = 0;
    if (!cfp_get(toc - 0x258, &initialization_flag) || !cfp_get(toc - 0x268, &unicode_flag))
        return 0;
    Byte* uninitialized = ROMlib_carbon_guest_memory(initialization_flag, 1, 1);
    if (!uninitialized)
        return 0;
    if (!*uninitialized)
        return textension_companion_result(call, (uint32)-0x55fc);
    if (!textension_companion_initialize_memory(&reference, options, unicode_flag, &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);

    *uninitialized = 0;
    const uint32 settings_size = 0x1c;
    uint32 settings;
    if (!cfp_private(&reference, 0x54cac, NULL, 0, NULL) ||
        !cfp_private(&reference, 0x39f6c, &settings_size, 1, &settings))
        return 0;
    if (!settings)
        return textension_companion_result(call, (int32)memFullErr);
    if (!cfp_private(&reference, 0x54bb8, &settings, 1, NULL) || !cfp_write(toc + 0x5628, settings) ||
        !cfp_private(&reference, 0x54d30, &settings, 1, NULL))
        return 0;
    _Alignas(8) uint16 raw_script = CW(UINT16_MAX);
    if (records && count) {
        uint32 encoding;
        const uint32 install[] = {settings, records, count};
        if (!cfp_private(&reference, 0x55114, install, NELEM(install), NULL) || !cfp_get(records + 8, &encoding))
            return 0;
        const uint32 decode[] = {encoding, US_TO_SYN68K(&raw_script), 0, 0};
        if (!cfp_private(&reference, 0x5bcf4, decode, NELEM(decode), NULL))
            return 0;
    }
    _Alignas(8) Byte defaults[14] = {0};
    Byte unicode;
    if (!textension_companion_font_script(&reference, settings, CW(raw_script), defaults) ||
        !toolbox_utils_read_byte(unicode_flag, &unicode))
        return 0;
    const uint32 engine = 2;
    if (!cfp_private(&reference, unicode ? 0x4a830 : 0x8518, &engine, 1, &status))
        return 0;
    if (status)
        return textension_companion_result(call, status);
    if (options & 0x20) {
        uint32 tsm_enabled;
        Byte enabled;
        if (!cfp_get(toc - 0x26c, &tsm_enabled) || !toolbox_utils_read_byte(tsm_enabled, &enabled))
            return 0;
        if (enabled) {
            uint32 inline_input;
            if (!cfp_get(toc - 0x264, &inline_input))
                return 0;
            Byte* flag = ROMlib_carbon_guest_memory(inline_input, 1, 1);
            if (!flag)
                return 0;
            *flag = 1;
        }
    }
    const uint32 scratch_size = 0x2a;
    uint32 scratch;
    if (!cfp_private(&reference, 0x39f6c, &scratch_size, 1, &scratch))
        return 0;
    if (!scratch)
        return textension_companion_result(call, (int32)memFullErr);
    const uint32 configure[] = {scratch, 0, 1};
    if (!cfp_private(&reference, 0x325c, &scratch, 1, NULL) ||
        !cfp_private(&reference, 0xc46c, configure, NELEM(configure), NULL) ||
        !cfp_private(&reference, 0x7a04, &scratch, 1, NULL) ||
        !textension_companion_initialize_style(&reference, options, defaults))
        return 0;
    return textension_companion_control_status(call, &reference, 0);
}

static int carbon_textension_TXNTerminateTextension(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    /* In this System fragment the public terminator leaves the process-wide state installed. */
    return textension_companion_reference("TXNTerminateTextension", 0x12334, call, &reference) != 0;
}

static int textension_carbon_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("Textension_CL", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x6e21c && reference->toc &&
        reference->toc_offset == 0xd10 && reference->toc_size == 0x69f0)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int textension_carbon_selection(uint32 object, uint32* editor, uint32 range[2])
{
    uint32 document;
    return textension_companion_document(object, &document) && cfp_get(document + 0x24, editor) && *editor &&
           cfp_get(*editor + 0x48, &range[0]) && cfp_get(*editor + 0x4e, &range[1]);
}

static int textension_carbon_data_size(uint32 document, uint32* size)
{
    uint32 data;
    return cfp_get(document + 0xc, &data) && data && cfp_get(data + 6, size);
}

static int textension_carbon_unicode_offsets(const ROMlib_carbon_reference* reference, Byte* enabled)
{
    uint32 flag;
    return cfp_get(textension_companion_toc(reference) - 0x37c, &flag) && toolbox_utils_read_byte(flag, enabled);
}

static int textension_carbon_write_byte(uint32 address, Byte value)
{
    Byte* memory = ROMlib_carbon_guest_memory(address, 1, 1);
    if (!memory)
        return 0;
    *memory = value;
    return 1;
}

static int textension_carbon_pending_edit(uint32 object, uint32* document, bool* pending)
{
    uint32 start;
    if (!textension_companion_document(object, document) || !cfp_get(*document + 0x56, &start))
        return 0;
    *pending = (int32)start >= 0;
    return 1;
}

static int textension_carbon_action_counts(ROMlib_carbon_ppc_frame* call, bool clear)
{
    const uint32 object = call->words[0], mask = call->words[1], output = call->words[2];
    if (!object || !mask || (!clear && !output))
        return textension_companion_result(call, (int32)paramErr);
    static const uint16 offsets[] = {0xfa, 0xfe, 0x106, 0x10a, 0x102, 0x10e};
    uint32 total = 0;
    for (unsigned index = 0; index < NELEM(offsets); ++index) {
        if (!(mask & (index < 4 ? 1 : 2)))
            continue;
        const uint32 field = object + offsets[index];
        if (clear) {
            if (!cfp_write(field, 0))
                return 0;
        }
        else {
            uint32 count;
            if (!cfp_get(field, &count))
                return 0;
            total += count;
        }
    }
    return (clear || cfp_write(output, total)) && textension_companion_result(call, noErr);
}

static int textension_carbon_can_undo(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                      bool undo)
{
    const uint32 object = call->words[0], output = call->words[1];
    if (output && !cfp_write(output, 0x400))
        return 0;
    if (!object)
        return textension_companion_result(call, false);
    if (undo) {
        uint32 document;
        bool pending;
        if (!textension_carbon_pending_edit(object, &document, &pending))
            return 0;
        if (pending)
            return textension_companion_result(call, true);
    }
    uint32 record;
    Byte active, direction;
    if (!cfp_get(object + 0x130, &record))
        return 0;
    if (!record)
        return textension_companion_result(call, false);
    if (!toolbox_utils_read_byte(record + 0xc, &active) || !toolbox_utils_read_byte(record + 0xd, &direction))
        return 0;
    if (!active)
        return textension_companion_result(call, false);
    uint32 alternate = 0;
    if ((!undo || direction != 1) && !cfp_get(record + (undo ? 0x10 : 0x14), &alternate))
        return 0;
    const bool available = direction == 1 || alternate;
    if (available && output) {
        const uint32 selected = direction == (undo ? 1 : 2) ? record : alternate;
        uint32 action;
        const uint32 args[] = {object, selected, undo};
        if (selected && (!cfp_private(reference, 0x229e8, args, NELEM(args), &action) || !cfp_write(output, action)))
            return 0;
    }
    return textension_companion_result(call, available);
}

static int carbon_textension_cl_TXNIsObjectAttachedToWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNIsObjectAttachedToWindow", 0x141a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 window = 0;
    if (call->words[0] && !cfp_get(call->words[0] + 0xa, &window))
        return 0;
    return textension_companion_result(call, window != 0);
}

static int carbon_textension_cl_TXNIsObjectAttachedToSpecificWindow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        textension_carbon_reference("TXNIsObjectAttachedToSpecificWindow", 0x6aca0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 document, view, window;
    Byte attached;
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x20, &view) ||
        !toolbox_utils_read_byte(view + 0x3f, &attached) || !cfp_get(call->words[0] + 0xa, &window))
        return 0;
    return textension_carbon_write_byte(call->words[2], attached && window == call->words[1]) &&
           textension_companion_result(call, noErr);
}

static int carbon_textension_cl_TXNDataSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNDataSize", 0x18d04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, 0);
    uint32 document, size;
    Byte unicode_offsets;
    if (!textension_companion_document(call->words[0], &document) || !textension_carbon_data_size(document, &size) ||
        !textension_carbon_unicode_offsets(&reference, &unicode_offsets))
        return 0;
    return textension_companion_result(call, unicode_offsets ? size * 2 : size);
}

static int carbon_textension_cl_TXNCountLinesToPrint(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNCountLinesToPrint", 0x1b10c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 lines;
    return cfp_get(call->words[0], &lines) && cfp_get(lines + 6, &call->words[0]);
}

static int carbon_textension_cl_TXNGetLineCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetLineCount", 0x16078, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0] || !call->words[1])
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, layout, last_line;
    return textension_companion_document(call->words[0], &document) && cfp_get(document + 0x28, &layout) &&
           cfp_get(layout + 0x2a, &last_line) && cfp_write(call->words[1], last_line + 1) &&
           textension_companion_result(call, noErr);
}

static int carbon_textension_cl_TXNGetChangeCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetChangeCount", 0x15fb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, 0);
    uint32 edits;
    if (!cfp_get(call->words[0] + 0xf6, &edits))
        return 0;
    if (!edits) {
        Byte count_editing;
        if (!toolbox_utils_read_byte(call->words[0] + 0xa3, &count_editing))
            return 0;
        if (count_editing) {
            uint32 document;
            bool pending;
            if (!textension_carbon_pending_edit(call->words[0], &document, &pending))
                return 0;
            edits = pending;
        }
    }
    return textension_companion_result(call, edits);
}

static int carbon_textension_cl_TXNGetActionChangeCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetActionChangeCount", 0x15fe8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return textension_carbon_action_counts(call, false);
}

static int carbon_textension_cl_TXNClearActionChangeCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNClearActionChangeCount", 0x4edb8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return textension_carbon_action_counts(call, true);
}

static int carbon_textension_cl_TXNIsSelectionEmpty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNIsSelectionEmpty", 0x161fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, true);
    uint32 editor, range[2];
    return textension_carbon_selection(call->words[0], &editor, range) &&
           textension_companion_result(call, range[0] == range[1]);
}

static int carbon_textension_cl_TXNGetSelection(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetSelection", 0x160ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 editor, range[2], data_type;
    if (!textension_carbon_selection(object, &editor, range) || !cfp_get(object + 0xaa, &data_type))
        return 0;
    if (data_type == 2) {
        Byte unicode_offsets;
        if (!textension_carbon_unicode_offsets(&reference, &unicode_offsets))
            return 0;
        if (!unicode_offsets) {
            const bool reversed = range[0] > range[1];
            _Alignas(8) uint32 input[] = {CL(range[reversed]), CL(range[!reversed])};
            _Alignas(8) uint32 output[] = {CL(range[0]), CL(range[1])};
            uint32 converter;
            if (!cfp_get(textension_companion_toc(&reference) - 0x350, &converter))
                return 0;
            const uint32 args[] = {converter, object, US_TO_SYN68K(input), US_TO_SYN68K(output)};
            if (!cfp_private(&reference, 0x58224, args, NELEM(args), NULL))
                return 0;
            range[0] = CL(output[reversed]);
            range[1] = CL(output[!reversed]);
        }
    }
    return (!call->words[1] || cfp_write(call->words[1], range[0])) &&
           (!call->words[2] || cfp_write(call->words[2], range[1]));
}

static int carbon_textension_cl_TXNGetSleepTicks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetSleepTicks", 0x16038, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[0])
        return textension_companion_result(call, UINT32_MAX);
    uint32 editor, range[2];
    if (!textension_carbon_selection(call->words[0], &editor, range))
        return 0;
    if (range[0] == range[1])
        return cfp_get(textension_companion_toc(&reference) + 0x62c4, &call->words[0]);
    uint32 layout, caret;
    if (!cfp_get(editor + 6, &layout))
        return 0;
    const uint32 find[] = {layout, 0};
    if (!cfp_private(&reference, 0x2c140, find, NELEM(find), &caret))
        return 0;
    return caret ? textension_companion_virtual(caret, 0xb4, &caret, 1, &call->words[0])
                 : textension_companion_result(call, UINT32_MAX);
}

static int carbon_textension_cl_TXNGetViewRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetViewRect", 0x18c04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return !call->words[0] || !call->words[1] || cfp_move(call->words[1], call->words[0] + 0xe, sizeof(Rect));
}

static int carbon_textension_cl_TXNVersionInformation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNVersionInformation", 0x13a1c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return (!call->words[0] || cfp_write(call->words[0], 1)) && textension_companion_result(call, 0x1318000);
}

static int carbon_textension_cl_TXNGetFontMenuHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetFontMenuHandle", 0x1af94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 menu_object = call->words[0], output = call->words[1];
    if (!menu_object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 menu;
    return (!output || (cfp_get(menu_object + 2, &menu) && cfp_write(output, menu))) &&
           cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

static int carbon_textension_cl_TXNGetDataFilter(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetDataFilter", 0x4f634, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], filter_out = call->words[1], context_out = call->words[2];
    if (!object || !filter_out || !context_out)
        return textension_companion_result(call, (int32)paramErr);
    uint32 filter, context;
    return cfp_get(object + 0x134, &filter) && cfp_get(object + 0x138, &context) && cfp_write(context_out, context) &&
           cfp_write(filter_out, filter) && cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

static int carbon_textension_cl_TXNSetDataFilter(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNSetDataFilter", 0x4f5b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], filter = call->words[1], context = call->words[2];
    if (!object || (filter && !context))
        return textension_companion_result(call, (int32)paramErr);
    Byte enabled;
    if (!toolbox_utils_read_byte(textension_companion_toc(&reference) + 0x42e8, &enabled))
        return 0;
    uint32 document;
    if (enabled && !textension_companion_document(object, &document))
        return 0;
    return cfp_write(object + 0x134, filter) && cfp_write(object + 0x138, filter ? context : 0) &&
           (!enabled || cfp_write(document + 0x7c, filter ? object : 0)) &&
           cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

static int carbon_textension_cl_TXNCanUndo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNCanUndo", 0x14db0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return textension_carbon_can_undo(&reference, call, true);
}

static int carbon_textension_cl_TXNCanRedo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNCanRedo", 0x14e08, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return textension_carbon_can_undo(&reference, call, false);
}

static int carbon_textension_cl_TXNEmptyUndoStack(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNEmptyUndoStack", 0x1b1b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 record;
    if (!cfp_get(object + 0x130, &record))
        return 0;
    if (!record)
        return 1;

    uint32 next;
    for (unsigned count = 0;; ++count) {
        if (count == 0x10000 || !cfp_get(record + 0x10, &next))
            return 0;
        if (!next)
            break;
        record = next;
    }
    for (unsigned count = 0; record; ++count) {
        if (count == 0x10000 || !cfp_get(record + 0x14, &next) ||
            !textension_companion_virtual(record, 0, &record, 1, NULL) ||
            !cfp_private(&reference, 0x3e218, &record, 1, NULL))
            return 0;
        record = next;
        if (record && !cfp_write(record + 0x10, 0))
            return 0;
    }
    return toolbox_utils_write_half(object + 0xa8, 0) && cfp_write(object + 0x130, 0);
}

static int carbon_textension_cl_TXNSelectAll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNSelectAll", 0x15014, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return 1;
    uint32 document, length;
    if (!textension_companion_document(object, &document) || !textension_carbon_data_size(document, &length))
        return 0;
    _Alignas(4) Byte range[12] = {0};
    const uint32 guest_range = US_TO_SYN68K(range);
    const uint32 select[] = {document, guest_range, 1, 1};
    range[10] = 1;
    return cfp_write(guest_range + 6, length) &&
           textension_companion_virtual(document, 0x2c, select, NELEM(select), NULL);
}

static int carbon_textension_cl_TXNActivate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNActivate", 0x14654, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], activate = (Byte)call->words[2];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    const uint32 active[] = {object, activate};
    if (!textension_carbon_write_byte(object + 0xa5, activate) ||
        !cfp_private(&reference, 0x20e74, active, NELEM(active), NULL))
        return 0;
    if (!activate) {
        uint32 document, editor;
        if (!textension_companion_document(object, &document) || !cfp_get(document + 0x24, &editor))
            return 0;
        const uint32 args[] = {editor, 0, 1};
        if (!cfp_private(&reference, 0x47e00, args, NELEM(args), NULL))
            return 0;
    }
    return cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

static int carbon_textension_cl_TXNSetBackground(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNSetBackground", 0x1ac84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], background = call->words[1];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    Byte read_only;
    if (!toolbox_utils_read_byte(object + 0xa0, &read_only))
        return 0;
    if (read_only)
        return textension_companion_result(call, (int32)-5250);
    uint32 document, view, kind;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x20, &view))
        return 0;
    if (!view)
        return textension_companion_result(call, noErr);
    if (!cfp_get(background, &kind))
        return 0;
    if (kind != 1)
        return textension_companion_result(call, (int32)paramErr);
    const uint32 view_flags = textension_companion_toc(&reference) + 0x34a0;
    uint16 flags;
    return toolbox_utils_read_half(view_flags, &flags) && cfp_move(view + 0x1e, background + 4, 6) &&
           cfp_write(view + 0x1a, 1) && toolbox_utils_write_half(view_flags, flags | 0x80) &&
           cfp_private(&reference, 0x1cdf8, &object, 1, NULL) && textension_companion_result(call, noErr);
}

static int carbon_textension_cl_TXNSetViewRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNSetViewRect", 0x18c38, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], rect = call->words[1];
    if (!object || !rect)
        return 1;
    uint32 document, view;
    uint32 previous[2] = {0};
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x20, &view) ||
        !cfp_private(&reference, 0x279e0, (uint32[]){view, rect}, 2, NULL) ||
        !cfp_private(&reference, 0x6b2c8, (uint32[]){object, US_TO_SYN68K(previous), US_TO_SYN68K(previous + 1)}, 3,
                     NULL))
        return 0;
    Byte mode;
    if (!toolbox_utils_read_byte(view + 0x2e, &mode))
        return 0;
    const uint32 origin = mode == 0xff ? INT32_MAX : 0;
    const uint32 move[] = {object, origin, origin};
    const bool moved = cfp_private(&reference, 0x6b2f8, move, 3, NULL) &&
                       cfp_private(&reference, 0x1de58, (uint32[]){object, 0, 1}, 3, NULL);
    const uint32 restore[] = {object, CL(previous[0]), CL(previous[1])};
    return cfp_private(&reference, 0x6b2f8, restore, 3, NULL) && moved;
}

static int textension_carbon_force_update(const ROMlib_carbon_reference* reference, uint32 object)
{
    uint32 document, view;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x20, &view))
        return 0;
    _Alignas(8) Rect rect;
    const uint32 bounds[] = {view, US_TO_SYN68K(&rect)};
    if (!cfp_private(reference, 0x254d8, bounds, NELEM(bounds), NULL))
        return 0;
    Byte use_port, horizontal, vertical, grow_box;
    if (!toolbox_utils_read_byte(object + 6, &use_port) || !toolbox_utils_read_byte(object + 7, &horizontal) ||
        !toolbox_utils_read_byte(object + 8, &vertical) || !toolbox_utils_read_byte(object + 0x9f, &grow_box))
        return 0;
    if (vertical || grow_box)
        rect.bottom = CW(CW(rect.bottom) + 15);
    if (horizontal || grow_box)
        rect.right = CW(CW(rect.right) + 15);
    if (!use_port)
        return 1;
    uint32 previous = 0, port;
    const uint32 save = US_TO_SYN68K(&previous);
    if (!cfp_private(reference, 0x24420, &document, 1, &port) || !cfp_private(reference, 0x6b4d8, &save, 1, NULL) ||
        !cfp_private(reference, 0x6b4f0, &port, 1, NULL))
        return 0;
    const bool invalidated = cfp_private(reference, 0x6b9a0, &bounds[1], 1, NULL);
    previous = CL(previous);
    return cfp_private(reference, 0x6b4f0, &previous, 1, NULL) && invalidated;
}

static int carbon_textension_cl_TXNForceUpdate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNForceUpdate", 0x14a28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return !call->words[0] || textension_carbon_force_update(&reference, call->words[0]);
}

static int carbon_textension_cl_TXNFocus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNFocus", 0x14958, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], focused = (Byte)call->words[1];
    if (!object)
        return 1;
    uint32 window;
    if (!cfp_get(object + 0xa, &window))
        return 0;
    if (!window)
        return 1;
    uint32 document;
    if (!textension_companion_document(object, &document))
        return 0;
    const uint32 args[] = {document, focused, 1};
    Byte previous;
    if (!textension_companion_virtual(document, 0x28, args, NELEM(args), NULL) ||
        !toolbox_utils_read_byte(object + 0x9d, &previous))
        return 0;
    if (previous == focused)
        return 1;
    const uint32 changed[] = {object, focused};
    if (!textension_carbon_write_byte(object + 0x9d, focused) ||
        !cfp_private(&reference, 0x20e74, changed, NELEM(changed), NULL))
        return 0;
    if (focused)
        return cfp_private(&reference, 0x21148, &object, 1, NULL);
    uint32 timer;
    return cfp_get(object + 0x154, &timer) &&
           (!timer || (cfp_private(&reference, 0x6b958, &timer, 1, NULL) && cfp_write(object + 0x154, 0)));
}

static int carbon_textension_cl_TXNGetFontDefaults(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetFontDefaults", 0x1ac04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], count_out = call->words[1], data_out = call->words[2];
    if (!object || !count_out)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, fonts, count;
    if (!textension_companion_document(object, &document) || !cfp_get(document + 0x14, &fonts) ||
        !cfp_get(fonts + 6, &count) || !cfp_write(count_out, count))
        return 0;
    if (count && data_out) {
        uint32 source;
        const uint32 args[] = {fonts, 0};
        if (count > UINT32_MAX / 14 || !cfp_private(&reference, 0x37c3c, args, NELEM(args), &source) ||
            !cfp_move(data_out, source, count * 14))
            return 0;
    }
    return cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

static int carbon_textension_cl_TXNGetLineMetrics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNGetLineMetrics", 0x1ad5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte unicode_offsets;
    if (!textension_carbon_unicode_offsets(&reference, &unicode_offsets))
        return 0;
    if (!unicode_offsets || !call->words[0] || !call->words[2] || !call->words[3])
        return textension_companion_result(call, (int32)paramErr);
    uint32 document, view, layout, last_line, text, height_table, metrics;
    const uint32 line = call->words[1];
    if (!textension_companion_document(call->words[0], &document) || !cfp_get(document + 0x20, &view) ||
        !cfp_get(document + 0x28, &layout) || !cfp_get(layout + 0x2a, &last_line))
        return 0;
    if (line >= last_line + 1)
        return textension_companion_result(call, (int32)paramErr);
    if (!cfp_get(document + 0xc, &text))
        return 0;
    const uint32 lock[] = {text, 0}, refresh[] = {view, line};
    if (!cfp_private(&reference, 0x37c7c, lock, NELEM(lock), NULL))
        return 0;
    uint32 height = 0;
    const bool refreshed = cfp_private(&reference, 0x2556c, refresh, NELEM(refresh), NULL) &&
                           cfp_get(view + 0x16, &height_table) && cfp_get(view + 0x30, &metrics);
    const uint32 measure[] = {refreshed ? height_table : 0, line, line, 1};
    const uint32 output[] = {refreshed ? metrics : 0, call->words[2]};
    const bool measured = refreshed && cfp_private(&reference, 0x409dc, measure, NELEM(measure), &height) &&
                          cfp_write(call->words[3], height << 16) &&
                          cfp_private(&reference, 0x2eaec, output, NELEM(output), NULL);
    return cfp_private(&reference, 0x37cf4, &text, 1, NULL) && measured && textension_companion_result(call, noErr);
}

static int carbon_textension_cl_TXNIsTyping(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNIsTyping", 0x1b184, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, false);
    uint32 history;
    if (!cfp_get(object + 0x130, &history))
        return 0;
    if (!history)
        return textension_companion_result(call, true);
    uint32 editor, selection[2], document;
    bool pending;
    _Alignas(8) Byte history_selection[12] = {0};
    const uint32 output[] = {history, US_TO_SYN68K(history_selection)};
    const uint32 script_query = 0x16;
    uint32 script;
    if (!textension_carbon_selection(object, &editor, selection) ||
        !textension_companion_virtual(history, 0x18, output, NELEM(output), NULL) ||
        !cfp_private(&reference, 0x6b478, &script_query, 1, &script) ||
        !textension_carbon_pending_edit(object, &document, &pending))
        return 0;
    if (pending)
        return textension_companion_result(call, false);
    if (script == 1 || script == 2 || script == 3 || script == 0x19)
        return textension_companion_result(call, true);
    uint32 history_end;
    if (!cfp_get(US_TO_SYN68K(history_selection) + 6, &history_end))
        return 0;
    return textension_companion_result(call, selection[0] != selection[1] || selection[1] != history_end);
}

static int carbon_textension_cl_TXNEchoMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = textension_carbon_reference("TXNEchoMode", 0x1acd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0];
    if (!object)
        return textension_companion_result(call, (int32)paramErr);
    uint32 document;
    if (!textension_companion_document(object, &document))
        return 0;
    const Byte enabled = (Byte)call->words[3];
    const uint32 args[] = {document, (uint16)call->words[1], call->words[2], enabled};
    return cfp_private(&reference, 0x2b254, args, NELEM(args), NULL) &&
           textension_carbon_write_byte(object + 0xc4, !enabled) &&
           cfp_private(&reference, 0x6b250, &object, 1, NULL) &&
           cfp_get(textension_companion_toc(&reference) + 0x3d2c, &call->words[0]);
}

#endif
