/*+===================================================================
  File:      exports.c

  Summary:   Implements exports support for carbonlib package support.

  Classes:   None.

  Functions: ROMlib_carbon_cf_collection_callbacks, ROMlib_carbon_data_exports, ROMlib_carbon_exports, ROMlib_carbon_find_export,
             ROMlib_carbon_find_library_export

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

#include "internal.h"
#include "carbon_threads.h"
#include "application_access.h"
#include "multiprocessing_memory.h"
#include "multiprocessing_sync.h"
#include "atsu_entries.h"
#include "textension.h"
#include "type_selection.h"
#include "reference_returns.h"
#include "osa_storage.h"
#include "script_utilities.h"
#include "html_rendering.h"
#include "debug_entries.h"
#include "finder/image_volumes.h"
#include "rsys/ptocflags.h"
#include "rsys/pstuff.h"
#include "rsys/picture.h"
#include "rsys/resource.h"
#include "rsys/vdriver.h"
#include <stdlib.h>
#include <string.h>

#define CARBON_TEXTENSION(name, operation)                       \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)      \
    {                                                            \
        return ROMlib_carbon_textension(#name, operation, call); \
    }
CARBON_TEXTENSION(TXNVersionInformation, txn_version)
CARBON_TEXTENSION(TXNDataSize, txn_data_size)
CARBON_TEXTENSION(TXNGetSelection, txn_selection)
CARBON_TEXTENSION(TXNIsSelectionEmpty, txn_selection_empty)
CARBON_TEXTENSION(TXNGetViewRect, txn_view_rect)
CARBON_TEXTENSION(TXNGetLineCount, txn_line_count)
CARBON_TEXTENSION(TXNIsObjectAttachedToWindow, txn_window_attached)
CARBON_TEXTENSION(TXNIsObjectAttachedToSpecificWindow, txn_specific_window_attached)
CARBON_TEXTENSION(TXNGetChangeCount, txn_change_count)
CARBON_TEXTENSION(TXNGetActionChangeCount, txn_action_count)
CARBON_TEXTENSION(TXNClearActionChangeCount, txn_clear_action_count)
CARBON_TEXTENSION(TXNGetDataFilter, txn_get_data_filter)
CARBON_TEXTENSION(TXNSetDataFilter, txn_set_data_filter)
CARBON_TEXTENSION(TXNGetSleepTicks, txn_sleep_ticks)
CARBON_TEXTENSION(TXNSetSelection, txn_set_selection)
CARBON_TEXTENSION(TXNCanUndo, txn_can_undo)
CARBON_TEXTENSION(TXNCanRedo, txn_can_redo)
CARBON_TEXTENSION(TXNIsTyping, txn_is_typing)
CARBON_TEXTENSION(TXNGetFontDefaults, txn_font_defaults)
CARBON_TEXTENSION(TXNSetFontDefaults, txn_set_font_defaults)
CARBON_TEXTENSION(TXNGetFontMenuHandle, txn_font_menu)
CARBON_TEXTENSION(TXNNewFontMenuObject, txn_new_font_menu)
CARBON_TEXTENSION(TXNDisposeFontMenuObject, txn_dispose_font_menu)
CARBON_TEXTENSION(TXNPrepareFontMenu, txn_prepare_font_menu)
CARBON_TEXTENSION(TXNDoFontMenuSelection, txn_do_font_menu_selection)
CARBON_TEXTENSION(TXNSelectAll, txn_select_all)
CARBON_TEXTENSION(TXNEmptyUndoStack, txn_empty_undo_stack)
CARBON_TEXTENSION(TXNForceUpdate, txn_force_update)
CARBON_TEXTENSION(TXNSetBackground, txn_set_background)
CARBON_TEXTENSION(TXNDraw, txn_draw)
CARBON_TEXTENSION(TXNFocus, txn_focus)
CARBON_TEXTENSION(TXNEchoMode, txn_echo_mode)
CARBON_TEXTENSION(TXNUndo, txn_undo)
CARBON_TEXTENSION(TXNRedo, txn_redo)
CARBON_TEXTENSION(TXNShowSelection, txn_show_selection)
CARBON_TEXTENSION(TXNSetViewRect, txn_set_view_rect)
CARBON_TEXTENSION(TXNOffsetToPoint, txn_offset_to_point)
CARBON_TEXTENSION(TXNPointToOffset, txn_point_to_offset)
CARBON_TEXTENSION(TXNCountRunsInRange, txn_count_runs)
CARBON_TEXTENSION(TXNGetIndexedRunInfoFromRange, txn_indexed_run)
CARBON_TEXTENSION(TXNGetData, txn_get_data)
CARBON_TEXTENSION(TXNActivate, txn_activate)
CARBON_TEXTENSION(TXNCountElements, txn_count_elements)
CARBON_TEXTENSION(TXNInitTextension, txn_initialize)
CARBON_TEXTENSION(TXNTerminateTextension, txn_terminate)
CARBON_TEXTENSION(TXNNewObject, txn_new_object)
CARBON_TEXTENSION(TXNFind, txn_find)
CARBON_TEXTENSION(TXNIsScrapPastable, txn_scrap_pastable)
CARBON_TEXTENSION(TXNConvertToPublicScrap, txn_scrap_to_public)
CARBON_TEXTENSION(TXNConvertFromPublicScrap, txn_scrap_from_public)
CARBON_TEXTENSION(TXNFindElementByIndex, txn_find_element)
CARBON_TEXTENSION(TXNUpdate, txn_update)
CARBON_TEXTENSION(TXNResizeFrame, txn_resize_frame)
CARBON_TEXTENSION(TXNZoomWindow, txn_zoom_window)
CARBON_TEXTENSION(TXNSetFrameBounds, txn_frame_bounds)
CARBON_TEXTENSION(TXNAdjustCursor, txn_adjust_cursor)
CARBON_TEXTENSION(TXNClear, txn_clear)
CARBON_TEXTENSION(TXNCut, txn_cut)
CARBON_TEXTENSION(TXNCopy, txn_copy)
CARBON_TEXTENSION(TXNPaste, txn_paste)
CARBON_TEXTENSION(TXNGrowWindow, txn_grow_window)
CARBON_TEXTENSION(TXNAttachObjectToWindow, txn_attach_window)
CARBON_TEXTENSION(TXNGetLineMetrics, txn_get_line_metrics)
CARBON_TEXTENSION(TXNGetReferencedData, txn_get_referenced_data)
CARBON_TEXTENSION(TXNCountLinesToPrint, txn_count_lines_to_print)
CARBON_TEXTENSION(TXNDrawInRectangle, txn_draw_in_rectangle)
CARBON_TEXTENSION(TXNClick, txn_click)
CARBON_TEXTENSION(TXNDeleteObject, txn_delete_object)
CARBON_TEXTENSION(TXNDragTracker, txn_drag_tracker)
CARBON_TEXTENSION(TXNDragReceiver, txn_drag_receiver)
CARBON_TEXTENSION(TXNIdle, txn_idle)
CARBON_TEXTENSION(TXNKeyDown, txn_key_event)
CARBON_TEXTENSION(TXNPsuedoUnicodeKeyDown, txn_unicode_key_event)
CARBON_TEXTENSION(TXNRevert, txn_revert)
CARBON_TEXTENSION(TXNPageSetup, txn_page_setup)
CARBON_TEXTENSION(TXNPrint, txn_print)
CARBON_TEXTENSION(TXNGetDataEncoded, txn_get_data_encoded)
CARBON_TEXTENSION(TXNGetContinuousTypeAttributes, txn_get_continuous_attributes)
CARBON_TEXTENSION(TXNSetTypeAttributes, txn_set_type_attributes)
CARBON_TEXTENSION(TXNSetDataFromFile, txn_set_data_from_file)
CARBON_TEXTENSION(TXNSetData, txn_set_data)
CARBON_TEXTENSION(TXNSave, txn_save)
CARBON_TEXTENSION(TXNGetTXNObjectControls, txn_get_controls)
CARBON_TEXTENSION(TXNDrawUnicodeTextBox, txn_draw_unicode_text_box)
CARBON_TEXTENSION(TXNDrawCFStringTextBox, txn_draw_cf_text_box)
CARBON_TEXTENSION(TXNSetTXNObjectControls, txn_set_controls)
CARBON_TEXTENSION(TXNBeginPrinting, txn_begin_print)
CARBON_TEXTENSION(TXNEndPrinting, txn_end_print)
CARBON_TEXTENSION(TXNPrintPage, txn_print_page)
#undef CARBON_TEXTENSION

#include "carbon_event_entries.h"
#include "drag_handlers.h"
#define CARBON_SCRAP_EXPORTS
#include "carbon_scrap.h"
#undef CARBON_SCRAP_EXPORTS
#define CARBON_TEXT_CONVERSION_EXPORTS
#include "text_conversion.h"
#undef CARBON_TEXT_CONVERSION_EXPORTS
#include "unicode_keyboard.h"
#define CARBON_TEC_EXPORTS
#include "encoding_converter.h"
#undef CARBON_TEC_EXPORTS
#include "cf_batch.h"
#include "toolbox_utilities.h"
#include "controls_companion.h"
#include "windows_companion.h"
#include "lists_companion.h"
#include "stdlib_companion.h"

static int carbon_xcat_info(ROMlib_carbon_ppc_frame* call, bool asynchronous)
{
    uint32_t vector;
    if (!cfp_get(0x0580, &vector))
        return 0;
    /* ProDOS extended catalog information is supplied by a filesystem extension. */
    if (!vector || vector == (uint32_t)(uintptr_t)osstuff[0x60].orig) {
        const char* name = asynchronous ? "PBGetXCatInfoAsync" : "PBGetXCatInfoSync";
        ROMlib_carbon_reference saved;
        if (ROMlib_carbon_load_reference("InterfaceLib", name, &saved))
            return ROMlib_carbon_invoke_frame(saved.function, call);
    }
    const ROMlib_carbon_ppc_frame arguments = {.words = {0x3a, call->words[0]}};
    uint32_t result;
    if (!ROMlib_carbon_call_register_vector(0x0580, 0x2671822, asynchronous ? 0xa660 : 0xa260, 1,
                                            &arguments, &result))
        return 0;
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_PBGetXCatInfoSync(ROMlib_carbon_ppc_frame* call)
{
    return carbon_xcat_info(call, false);
}

static int carbon_PBGetXCatInfoAsync(ROMlib_carbon_ppc_frame* call)
{
    return carbon_xcat_info(call, true);
}

static int carbon_SCSIAction(ROMlib_carbon_ppc_frame* call)
{
    const ROMlib_carbon_ppc_frame arguments = {.words = {1, call->words[0]}};
    uint32_t result;
    if (!ROMlib_carbon_call_register_vector(0x0624, 0x2671822, 0xa089, 1, &arguments, &result))
        return 0;
    call->words[0] = (int32_t)(int16_t)result;
    return 1;
}

static int carbon_TextServiceEventRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "TextServiceEventRef", &ref))
        return 0;
    if (ref.code_offset != 0x67fbc || ref.code_size != 0xb8fb4 || !ref.toc || ref.toc_offset != 0x2f78 ||
        ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t document = call->words[0], event = call->words[1];
    uint32_t active, mode;
    if (!cfp_private(&ref, 0x677fc, &document, 1, &active))
        return 0;
    if (!active) {
        call->words[0] = 0;
        return 1;
    }
    if (!cfp_get(active + 0x0e, &mode))
        return 0;

    enum { event_parameter_missing = -9870 };
    _Alignas(16) uint32_t unicode = 0, text = 0, characters = 0, bytes = 0;
    _Alignas(16) Byte classic[16] = {0};
    const uint32_t get_unicode[] = {event, US_TO_SYN68K(&unicode), US_TO_SYN68K(&characters)};
    const uint32_t get_text[] = {event, US_TO_SYN68K(&text), US_TO_SYN68K(&bytes)};
    uint32_t status = 0, handled = 0, first_byte = 0;
    int ok = 1;
    if (mode == 1) {
        ok = cfp_private(&ref, 0x679a0, get_text, NELEM(get_text), &status);
        if (ok && (int32_t)status == event_parameter_missing) {
            ok = cfp_private(&ref, 0x67860, get_unicode, NELEM(get_unicode), &status);
            if (ok && !status) {
                const uint32_t convert[] = {get_text[1], get_text[2], CL(unicode), CL(characters) * 2};
                ok = cfp_private(&ref, 0x67e24, convert, NELEM(convert), &status);
            }
        }
        if (status || CL(bytes) != 1)
            goto done;
    }
    else {
        ok = cfp_private(&ref, 0x67860, get_unicode, NELEM(get_unicode), &status);
        if (!ok || (status && (int32_t)status != event_parameter_missing))
            goto done;
        const bool needs_unicode = (int32_t)status == event_parameter_missing;
        ok = cfp_private(&ref, 0x679a0, get_text, NELEM(get_text), &status);
        if (!ok)
            goto done;
        if (needs_unicode) {
            if (status)
                goto done;
            const Byte* key = ROMlib_carbon_try_guest_memory(CL(text), 1, 0);
            if (!key) {
                ok = 0;
                goto done;
            }
            first_byte = *key;
            const uint32_t convert[] = {get_unicode[1], get_unicode[2], CL(text), CL(bytes)};
            ok = cfp_private(&ref, 0x67adc, convert, NELEM(convert), &status);
            if (!ok || status)
                goto done;
        }
        else if ((int32_t)status == event_parameter_missing || !CL(bytes) || !CL(text)) {
            const uint32_t convert[] = {get_text[1], get_text[2], CL(unicode), CL(characters) * 2};
            ok = cfp_private(&ref, 0x67e24, convert, NELEM(convert), &status);
            if (!ok || status)
                goto done;
        }
        if (needs_unicode)
            goto deliver;
    }

    if (ok) {
        const Byte* key = ROMlib_carbon_try_guest_memory(CL(text), 1, 0);
        if (!key) {
            ok = 0;
            goto done;
        }
        first_byte = *key;
    }
deliver:
    if (ok) {
        const uint32_t record = US_TO_SYN68K(classic);
        const uint32_t synthesize[] = {event, record, first_byte};
        uint32_t converted;
        ok = cfp_private(&ref, 0x67ce8, synthesize, NELEM(synthesize), &converted);
        if (ok && (mode == 1 ? converted == 1 : converted != 0)) {
            const uint32_t args[] = {document, 1, record, CL(unicode), CL(characters)};
            ok = cfp_private(&ref, mode == 1 ? 0xb52b0 : 0xb52c8, args, mode == 1 ? 3 : 5, &handled);
        }
    }
done:;
    const uint32_t unicode_buffer = CL(unicode), text_buffer = CL(text);
    const int freed_unicode = !unicode_buffer || cfp_private(&ref, 0xb21a8, &unicode_buffer, 1, NULL);
    const int freed_text = !text_buffer || cfp_private(&ref, 0xb21a8, &text_buffer, 1, NULL);
    call->words[0] = handled;
    return ok && freed_unicode && freed_text;
}

static int carbon_GetTextServiceMenu(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "GetTextServiceMenu", &ref))
        return 0;
    if (ref.code_offset != 0xa6b0c || ref.code_size != 0xb8fb4 || !ref.toc || ref.toc_offset != 0x2f78 ||
        ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t dispatch_slot = cfp_toc(&ref, (uint32_t)-0x44c);
    uint32_t dispatch;
    if (!dispatch_slot || !cfp_get(dispatch_slot, &dispatch) || !dispatch)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    _Alignas(16) uint32_t parameters[] = {CL(0x00040007), CL(call->words[1]), CL(call->words[0])};
    const uint32_t args[] = {dispatch, 0xf0, US_TO_SYN68K(parameters)};
    return cfp_private(&ref, 0xb5670, args, NELEM(args), &call->words[0]);
}

static int carbon_tsm_dead_key_state(ROMlib_carbon_ppc_frame* call, bool write)
{
    ROMlib_carbon_reference ref;
    const char* name = write ? "TSMSetDeadKeyState" : "TSMGetDeadKeyState";
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (ref.code_offset != (write ? 0x75160 : 0x750b0) || ref.code_size != 0xb8fb4 || !ref.toc ||
        ref.toc_offset != 0x2f78 || ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32_t uses_adb, previous = 0;
    const uint32_t state = call->words[0];
    if (!cfp_private(&ref, 0x74e90, NULL, 0, &uses_adb))
        return 0;
    if (uses_adb) {
        _Alignas(16) Byte device[10] = {0};
        uint32_t address, error, data;
        if (!cfp_private(&ref, 0xb1080, NULL, 0, &address))
            return 0;
        const uint32_t args[] = {US_TO_SYN68K(device), (int32_t)(int8_t)address};
        if (!cfp_private(&ref, 0xb6d20, args, NELEM(args), &error))
            return 0;
        memcpy(&data, device + 6, sizeof data);
        data = CL(data);
        if (!error && data &&
            (!cfp_get(data + 0x18, &previous) || (write && !cfp_write(data + 0x18, state))))
            return 0;
    }
    else if (!cfp_private(&ref, 0xb5010, NULL, 0, &previous) ||
             (write && !cfp_private(&ref, 0xb5028, &state, 1, NULL)))
        return 0;
    call->words[0] = previous;
    return 1;
}

static int carbon_TSMGetDeadKeyState(ROMlib_carbon_ppc_frame* call)
{
    return carbon_tsm_dead_key_state(call, false);
}

static int carbon_TSMSetDeadKeyState(ROMlib_carbon_ppc_frame* call)
{
    return carbon_tsm_dead_key_state(call, true);
}

#include "tsm_dialog.h"
#include "cfc_cohort.h"
#include "classic_utilities.h"
#include "collection_entries.h"
#include "color_sync.h"
#include "component_messages.h"
#include "control_access.h"
#include "avl_tree.h"
#include "data_browser.h"
#include "cfw_internal.h"
#include "cfx_entries.h"
#include "romaw_services.h"
#include "file_manager_entries.h"
#include "fs_ref_entries.h"
#include "geometry.h"
#include "international_utilities.h"
#include "launch_services.h"
#include "math_decimal_entries.h"
#include "math_entries.h"
#include "math_wide_entries.h"
#include "menu_access.h"
#include "help_access.h"
#include "window_property_entries.h"

static int carbon_screen_updates(ROMlib_carbon_ppc_frame* call, const char* name, int enable)
{
#if defined(SDL)
    if (ROMlib_sdl_guest_screen_updates(enable)) {
        call->words[0] = noErr;
        return 1;
    }
#endif
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("CarbonLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    call->words[0] = -4;
    return 1;
}

static int carbon_DisableScreenUpdates(ROMlib_carbon_ppc_frame* call)
{
    return carbon_screen_updates(call, "DisableScreenUpdates", 0);
}

static int carbon_EnableScreenUpdates(ROMlib_carbon_ppc_frame* call)
{
    return carbon_screen_updates(call, "EnableScreenUpdates", 1);
}


#define AE_STREAM_WRAPPER(name, operation)                                  \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                 \
    {                                                                       \
        return ROMlib_carbon_ae_stream(ae_stream_##operation, #name, call); \
    }
AE_STREAM_WRAPPER(AEStreamOpen, open)
AE_STREAM_WRAPPER(AEStreamClose, close)
AE_STREAM_WRAPPER(AEStreamWriteData, write_data)
AE_STREAM_WRAPPER(AEStreamWriteKey, write_key)
AE_STREAM_WRAPPER(AEStreamOpenDesc, open_desc)
AE_STREAM_WRAPPER(AEStreamOpenKeyDesc, open_key_desc)
AE_STREAM_WRAPPER(AEStreamCloseDesc, close_desc)
AE_STREAM_WRAPPER(AEStreamOpenRecord, open_record)
AE_STREAM_WRAPPER(AEStreamSetRecordType, record_type)
AE_STREAM_WRAPPER(AEStreamCloseRecord, close_record)
AE_STREAM_WRAPPER(AEStreamOpenList, open_list)
AE_STREAM_WRAPPER(AEStreamCloseList, close_list)
AE_STREAM_WRAPPER(AEStreamWriteDesc, write_desc)
AE_STREAM_WRAPPER(AEStreamWriteKeyDesc, write_key_desc)
AE_STREAM_WRAPPER(AEStreamWriteAEDesc, write_aedesc)
AE_STREAM_WRAPPER(AEStreamOpenEvent, open_event)
AE_STREAM_WRAPPER(AEStreamCreateEvent, create_event)
AE_STREAM_WRAPPER(AEStreamOptionalParam, optional_param)
#undef AE_STREAM_WRAPPER

#define AE_BUILD_WRAPPER(name, kind, indirect)                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)         \
    {                                                               \
        return ROMlib_carbon_ae_build(#name, kind, indirect, call); \
    }
AE_BUILD_WRAPPER(AEBuildDesc, 0, 0)
AE_BUILD_WRAPPER(vAEBuildDesc, 0, 1)
AE_BUILD_WRAPPER(AEBuildParameters, 1, 0)
AE_BUILD_WRAPPER(vAEBuildParameters, 1, 1)
AE_BUILD_WRAPPER(AEBuildAppleEvent, 2, 0)
AE_BUILD_WRAPPER(vAEBuildAppleEvent, 2, 1)
#undef AE_BUILD_WRAPPER

#include "toolbox_vectors.h"
#include "rsys/component.h"

static int carbon_GetCompressionName(ROMlib_carbon_ppc_frame* call)
{
    Str255 name;
    if (ROMlib_component_copy_name(TICK("sdec"), call->words[0], 0, name))
        return carbon_vector_GetCompressionName(call);

    const size_t length = (size_t)name[0] + 1;
    void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], length, 1) : NULL;
    if (output)
        memcpy(output, name, length);
    call->words[0] = output ? noErr : paramErr;
    return 1;
}

#include "appearance_state.h"
#include "locale_access.h"
#include "unicode_breaks.h"
#include "unicode_collators.h"
#include "theme_cursor.h"
#include "theme_font.h"
#include "theme_text.h"

#define NQD_TRAP(name, trap, info, selector, result_type)                                   \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                       \
        uint32_t result;                                                                    \
        if (!ROMlib_carbon_call_original_toolbox_trap(trap, info, selector, call, &result)) \
            return 0;                                                                       \
        call->words[0] = (result_type)result;                                               \
        return 1;                                                                           \
    }
#define NQD_TOOLBOX(name, trap, info, result_type, offset) NQD_TRAP(name, trap, info, 0, result_type)
#define NQD_OFFSCREEN(name, info, selector, result_type, offset) NQD_TRAP(name, 0x31d, info, selector, result_type)
#define NQD_NATIVE(name, handler, offset)
#include "nqd_entries.h"
#undef NQD_OFFSCREEN
#undef NQD_TOOLBOX
#undef NQD_NATIVE
#undef NQD_TRAP

#define CARBON_REGION_BITS(name, offset)                       \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)    \
    {                                                          \
        return ROMlib_carbon_region_bits(#name, offset, call); \
    }
CARBON_REGION_BITS(QDSaveRegionBits, 0x71834)
CARBON_REGION_BITS(QDRestoreRegionBits, 0x71940)
CARBON_REGION_BITS(QDDisposeRegionBits, 0x71908)
#undef CARBON_REGION_BITS

#include "font_access.h"
#include "font_sync.h"
#include "DeviceMgr.h"
#include "rsys/device.h"
#include "sound_input.h"
#include "sound_converter.h"
#include "SoundMgr.h"

static int carbon_sound_info(ROMlib_carbon_ppc_frame* call, const char* name, int (*invoke)(ROMlib_carbon_ppc_frame*),
                             bool device_api)
{
    const ROMlib_carbon_ppc_frame arguments = *call;
    const bool handled = invoke(call);
    const int32_t status = (int32_t)call->words[0];
    if (!handled || status == ROMLIB_SOUND_REFERENCE_REQUIRED || (device_api && status == ROMLIB_SOUND_UNKNOWN_INFO)) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("SoundLib", name, &reference)) {
            *call = arguments;
            return ROMlib_carbon_invoke_frame(reference.function, call);
        }
    }
    return handled;
}

#define CARBON_SOUND_INFO(name, device_api)                                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                      \
    {                                                                            \
        return carbon_sound_info(call, #name, carbon_vector_##name, device_api); \
    }

CARBON_SOUND_INFO(SndGetInfo, false)
CARBON_SOUND_INFO(SndSetInfo, false)
CARBON_SOUND_INFO(GetSoundOutputInfo, true)
CARBON_SOUND_INFO(SetSoundOutputInfo, true)

#undef CARBON_SOUND_INFO

static int sound_manager_output_info(ROMlib_carbon_ppc_frame* call, int (*invoke)(ROMlib_carbon_ppc_frame*))
{
    ROMlib_carbon_ppc_frame output = *call;
    output.words[0] = 0; /* Default output device. */
    output.words[1] = call->words[0];
    output.words[2] = call->words[1];
    const int handled = invoke(&output);
    if (handled)
        call->words[0] = output.words[0];
    return handled;
}

static int native_SoundManagerGetInfo(ROMlib_carbon_ppc_frame* call)
{
    return sound_manager_output_info(call, carbon_vector_GetSoundOutputInfo);
}

static int native_SoundManagerSetInfo(ROMlib_carbon_ppc_frame* call)
{
    return sound_manager_output_info(call, carbon_vector_SetSoundOutputInfo);
}

static int carbon_SoundManagerGetInfo(ROMlib_carbon_ppc_frame* call)
{
    return carbon_sound_info(call, "SoundManagerGetInfo", native_SoundManagerGetInfo, true);
}

static int carbon_SoundManagerSetInfo(ROMlib_carbon_ppc_frame* call)
{
    return carbon_sound_info(call, "SoundManagerSetInfo", native_SoundManagerSetInfo, true);
}

/* Classic CarbonLib draws directly into QuickDraw port storage. */
static int carbon_unbuffered_port_query(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = 0;
    return 1;
}

static int carbon_QDFlushPortBuffer(ROMlib_carbon_ppc_frame* call)
{
    (void)call;
    return 1;
}

static int carbon_QDSetDirtyRegion(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = (uint32_t)-4;
    return 1;
}


enum { number_format_out_of_sync = 2, number_format_spurious_chars = 3, number_format_nan = 9 };

static int carbon_number_format_fallback(ROMlib_carbon_ppc_frame* call, const char* entry)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("InterfaceLib", entry, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    call->words[0] = number_format_out_of_sync;
    return 1;
}

static bool carbon_two_digit_number_format(const ROMlib_carbon_ppc_frame* call)
{
    const NumFormatStringRec* format = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 46, 0) : NULL;
    if (!format || !ROMlib_script_two_digit_format(format))
        return false;
    if (!call->words[2])
        return true;
    const NumberParts* parts = ROMlib_carbon_try_guest_memory(call->words[2], sizeof *parts, 0);
    return parts && !parts->altNumTable.size;
}

enum { two_digit_sections = 3, two_digit_max_text = 17 };

static unsigned carbon_number_format_token(uint16_t token, Byte* output)
{
    if (token > UINT8_MAX) {
        output[0] = token >> 8;
        output[1] = token;
        return 2;
    }
    output[0] = token;
    return 1;
}

static bool carbon_two_digit_format_text(uint32_t address, Byte output[two_digit_max_text], uint16_t ranges[6])
{
    uint16_t zero = '0', separator = ';';
    if (address) {
        const NumberParts* parts = ROMlib_carbon_try_guest_memory(address, sizeof *parts, 0);
        if (!parts || CW(parts->version) != 1 || parts->altNumTable.size)
            return false;
        // NumberParts.data starts at tokLeftQuote (1).
        zero = CW(parts->data[5].b);
        separator = CW(parts->data[11].b);
        if (!zero || !separator || zero == separator)
            return false;
    }
    unsigned length = 1;
    for (unsigned i = 0; i < two_digit_sections; ++i) {
        if (i)
            length += carbon_number_format_token(separator, output + length);
        const unsigned start = length;
        length += carbon_number_format_token(zero, output + length);
        length += carbon_number_format_token(zero, output + length);
        ranges[i * 2] = CW((uint16_t)start);
        ranges[i * 2 + 1] = CW((uint16_t)(length - start));
    }
    output[0] = length - 1;
    return true;
}

static int carbon_StringToFormatRec(ROMlib_carbon_ppc_frame* call)
{
    Byte text[two_digit_max_text];
    uint16_t ranges[6];
    const Byte* source = ROMlib_carbon_try_guest_memory(call->words[0], 1, 0);
    NumFormatStringRec* format = ROMlib_carbon_try_guest_memory(call->words[2], 46, 1);
    if (!source || !format || !carbon_two_digit_format_text(call->words[1], text, ranges))
        return carbon_number_format_fallback(call, "StringToFormatRec");

    const unsigned length = source[0];
    if (length <= text[0] && ROMlib_carbon_try_guest_memory(call->words[0], length + 1, 0)) {
        for (unsigned i = 0; i < two_digit_sections; ++i) {
            const unsigned end = CW(ranges[i * 2]) + CW(ranges[i * 2 + 1]) - 1;
            if (length == end && !memcmp(source + 1, text + 1, length)) {
                ROMlib_script_store_two_digit_format(format);
                call->words[0] = noErr;
                return 1;
            }
        }
    }
    return carbon_number_format_fallback(call, "StringToFormatRec");
}

static int carbon_FormatRecToString(ROMlib_carbon_ppc_frame* call)
{
    const NumFormatStringRec* format = ROMlib_carbon_try_guest_memory(call->words[0], 46, 0);
    Byte text[two_digit_max_text];
    uint16_t ranges[6];
    if (!format || !ROMlib_script_two_digit_format(format) ||
        !carbon_two_digit_format_text(call->words[1], text, ranges))
        return carbon_number_format_fallback(call, "FormatRecToString");

    Byte* output = ROMlib_carbon_try_guest_memory(call->words[2], text[0] + 1, 1);
    Byte* positions = ROMlib_carbon_try_guest_memory(call->words[3], sizeof ranges, 1);
    if (!output || !positions)
        return carbon_number_format_fallback(call, "FormatRecToString");
    memcpy(output, text, text[0] + 1);
    memcpy(positions, ranges, sizeof ranges);
    call->words[0] = noErr;
    return 1;
}

static int carbon_ExtendedToString(ROMlib_carbon_ppc_frame* call)
{
    const Extended80* number = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *number, 0) : NULL;
    Byte* output = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], 3, 1) : NULL;
    if (number && output && carbon_two_digit_number_format(call) &&
        ROMlib_script_format_two_digit_number(number, output)) {
        call->words[0] = noErr;
        return 1;
    }
    return carbon_number_format_fallback(call, "ExtendedToString");
}

static int carbon_StringToExtended(ROMlib_carbon_ppc_frame* call)
{
    const Byte* input = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 1, 0) : NULL;
    Extended80* output = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], sizeof *output, 1) : NULL;
    if (!input || !output || !carbon_two_digit_number_format(call))
        return carbon_number_format_fallback(call, "StringToExtended");
    if (input[0] != 2 || !ROMlib_carbon_try_guest_memory(call->words[0], 3, 0)) {
        call->words[0] = input[0] > 2 ? number_format_spurious_chars : number_format_nan;
        return 1;
    }
    if (input[1] < '0' || input[1] > '9' || input[2] < '0' || input[2] > '9') {
        call->words[0] = number_format_nan;
        return 1;
    }
    ROMlib_script_store_small_integer((input[1] - '0') * 10 + input[2] - '0', output);
    call->words[0] = noErr;
    return 1;
}


typedef struct PACKED {
    uint32_t source_profile;
    RGBColor rgb;
    uint16_t spare_component;
    uint32_t destination_profile, flags;
    uint16_t placement;
    Point origin;
    uint32_t picker, event_proc, color_proc, refcon;
    Byte prompt[256];
    uint16_t menu_items[6];
    Byte chosen, reserved;
} carbon_color_picker_info;

_Static_assert(sizeof(carbon_color_picker_info) == 312, "classic Color Picker parameter record");
_Static_assert(offsetof(carbon_color_picker_info, chosen) == 310, "classic Color Picker chosen byte");

static int carbon_pick_color(ROMlib_carbon_ppc_frame* call, bool newer)
{
    const uint32_t address = call->words[0];
    carbon_color_picker_info* info = address ? ROMlib_carbon_try_guest_memory(address, sizeof *info, 1) : NULL;
    if (!info || (newer && info->reserved)) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }

    /* The host dialog provides centered RGB selection for the default picker. */
    bool custom_menu = false;
    for (unsigned i = 0; i < sizeof info->menu_items / sizeof *info->menu_items; ++i)
        custom_menu |= info->menu_items[i] != 0;
    if (info->source_profile || info->destination_profile || (CL(info->flags) & ~UINT32_C(3)) ||
        CW(info->placement) != 2 || info->picker || info->event_proc || info->color_proc || custom_menu) {
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_load_reference("ColorPickerLib", newer ? "NPickColor" : "PickColor", &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        call->words[0] = (uint32_t)-4;
        return 1;
    }
    const RGBColor input = info->rgb;
    RGBColor output;
    const int result = ROMlib_choose_rgb_color(info->prompt, &input, &output);
    if (result == 1)
        info->rgb = output;
    info->chosen = result == 1;
    call->words[0] = result < 0 ? (uint32_t)-4 : noErr;
    return 1;
}

static int carbon_PickColor(ROMlib_carbon_ppc_frame* call)
{
    return carbon_pick_color(call, false);
}

static int carbon_NPickColor(ROMlib_carbon_ppc_frame* call)
{
    return carbon_pick_color(call, true);
}


static int carbon_StopSpeechAt(ROMlib_carbon_ppc_frame* call)
{
    switch (call->words[1]) {
    case 0: /* kImmediate */
        return carbon_vector_StopSpeech(call);
    case 1: /* kEndOfWord */
    case 2: { /* kEndOfSentence */
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("SpeechLib", "StopSpeechAt", &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        break;
    }
    }
    call->words[0] = (uint32_t)paramErr;
    return 1;
}

int ROMlib_carbon_toolbox_class(const char* name, uint32_t offset, ROMlib_carbon_ppc_frame* call);

static int carbon_RegisterToolboxObjectClass(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_toolbox_class("RegisterToolboxObjectClass", 0x4f834, call);
}

static int carbon_UnregisterToolboxObjectClass(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_toolbox_class("UnregisterToolboxObjectClass", 0x4fa88, call);
}

static int carbon_ConvertBundlePreLocator(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t locator = call->words[0];
    if (!locator || !ROMlib_carbon_try_guest_memory(locator, 16, true)) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "ConvertBundlePreLocator", &ref))
        return 0;
    if (ref.code_offset != 0x613e8 || ref.code_size != 0xb8fb4 || ref.toc_offset != 0x2f78 ||
        ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32_t type, bundle;
    if (!cfp_get(locator, &type))
        return 0;
    if (type != 6) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    if (!cfp_private(&ref, 0xb5508, NULL, 0, &bundle) || !cfp_write(locator + 4, bundle) ||
        !cfp_write(locator, 5))
        return 0;
    call->words[0] = noErr;
    return 1;
}

int ROMlib_carbon_hot_key(const char* name, uint32_t offset, ROMlib_carbon_ppc_frame* call);

static int carbon_RegisterEventHotKey(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_hot_key("RegisterEventHotKey", 0x402a8, call);
}

static int carbon_UnregisterEventHotKey(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_hot_key("UnregisterEventHotKey", 0x4046c, call);
}

static int carbon_TransliterateText(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t source = call->words[0], destination = call->words[1];
    const uint16_t target = call->words[2];
    const uint32_t mask = call->words[3];
    int16_t script = (int16_t)call->words[4];
    if (script == smSystemScript)
        script = (int16_t)C_GetEnvirons(smSysScript);
    if (script != smRoman ||
        (target & ~(smTransNative | smTransLower | smTransUpper)) ||
        mask != (uint32_t)smMaskAll) {
        ROMlib_carbon_reference ref;
        if (ROMlib_carbon_probe_reference("CarbonLib", "TransliterateText", &ref) && ref.function)
            return ROMlib_carbon_invoke_frame(ref.function, call);
        call->words[0] = (uint32_t)-4;
        return 1;
    }

    const Handle input = source ? ROMlib_carbon_try_guest_memory(source, 4, false) : NULL;
    const Handle output = destination ? ROMlib_carbon_try_guest_memory(destination, 4, false) : NULL;
    uint32_t input_data, output_data;
    if (!input || !output || !cfp_get(source, &input_data) || !cfp_get(destination, &output_data)) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    const Size length = GetHandleSize(input);
    if (length < 0 || GetHandleSize(output) < length ||
        (length && (!input_data || !output_data || !ROMlib_carbon_try_guest_memory(input_data, length, false) ||
                    !ROMlib_carbon_try_guest_memory(output_data, length, true)))) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    if (!length) {
        call->words[0] = (target & smTransLower) && (target & smTransUpper) ? UINT32_MAX : noErr;
        return 1;
    }
    return carbon_vector_TransliterateText(call);
}

#include "power_manager.h"
#include "code_fragments.h"
#include "navigation.h"
#include "navigation_preview.h"
#include "network_location.h"
#include "image_capture.h"
#include "speech_grammar.h"
#include "speech_grammar_archive.h"
#include "speech_recognizer.h"
#include "find_by_content.h"
#include "dictionary_registry.h"
#include "dictionary_access.h"
#include "dictionary_records.h"
#include "language_analysis.h"
#include "language_morphemes.h"
#include "url_access.h"
#include "upp_entries.h"
#include "color_pictures.h"
static bool translation_get_desktop_types(int16_t volume, uint32_t creator, uint32_t types[64], size_t* length)
{
    struct {
        DTPBRec desktop;
        uint32_t data[64];
    } *work = (void*)NewPtrSysClear(sizeof *work);
    if (!work)
        return false;

    work->desktop.ioVRefNum = CW(volume);
    ROMlib_carbon_ppc_frame request = {.words = {US_TO_SYN68K(&work->desktop)}};
    if (!carbon_file_PBDTGetPath(&request) || (int16_t)request.words[0])
        goto done;

    PP_ASSIGN(work->desktop.ioDTBuffer, &work->data[0]);
    work->desktop.ioDTReqCount = CL(sizeof work->data);
    work->desktop.ioFileCreator = CL(creator);
    work->desktop.ioFileType = CL(TICK("paul"));
    work->desktop.ioIconType = -1;
    request.words[0] = US_TO_SYN68K(&work->desktop);
    if (!carbon_file_PBDTGetIconSync(&request) || (int16_t)request.words[0])
        goto done;

    const uint32_t copied = CL(work->desktop.ioDTActCount);
    if (copied && copied <= sizeof work->data && copied % sizeof *types == 0) {
        for (size_t index = 0; index < copied / sizeof *types; ++index) {
            if (!work->data[index]) {
                *length = (index + 1) * sizeof *types;
                memcpy(types, work->data, *length);
                break;
            }
        }
    }

done:
    DisposPtr((Ptr)work);
    return *length != 0;
}

static size_t translation_lookup_desktop_types(int16_t hint, uint32_t creator, uint32_t types[64])
{
    size_t length = 0;
    if ((hint != -1 && translation_get_desktop_types(hint, creator, types, &length)) ||
        translation_get_desktop_types(-1, creator, types, &length))
        return length;

    union {
        ParamBlockRec parameters;
        HParamBlockRec volume;
    } query = {0};
    for (int index = 1; index <= INT16_MAX; ++index) {
        query.volume.volumeParam.ioVolIndex = CW(index);
        if (PBGetVInfo(&query.parameters, FALSE))
            break;
        const int16_t volume = CW(query.volume.volumeParam.ioVRefNum);
        if (volume != hint && volume != -1 && translation_get_desktop_types(volume, creator, types, &length))
            break;
    }
    return length;
}

static int carbon_GetFileTypesThatAppCanNativelyOpen(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t output_address = call->words[2];
    if (output_address) {
        _Alignas(16) uint32_t types[64];
        const size_t length = translation_lookup_desktop_types((int16_t)call->words[0], call->words[1], types);
        if (length) {
            void* output = ROMlib_carbon_try_guest_memory(output_address, length, true);
            if (!output)
                return 0;
            memcpy(output, types, length);
            call->words[0] = noErr;
            return 1;
        }
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "GetFileTypesThatAppCanNativelyOpen", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

typedef struct {
    const Byte* data;
    uint32_t count, stride;
} translation_type_entries;

typedef struct {
    const Byte* cursor;
    size_t remaining;
    uint32_t groups;
} translation_component_list;

static bool translation_open_component_list(Handle handle, translation_component_list* list)
{
    const Size size = GetHandleSize(handle);
    const Byte* bytes = (const Byte*)STARH(handle);
    if (size < 8 || !bytes)
        return false;
    memcpy(&list->groups, bytes + 4, sizeof list->groups);
    list->groups = CL(list->groups);
    list->remaining = size - 8;
    list->cursor = bytes + 8;
    return list->groups <= list->remaining / 16;
}

static bool translation_list_entries(translation_component_list* list, translation_type_entries* entries,
                                     uint32_t minimum_stride)
{
    uint32_t header[2];
    if (list->remaining < sizeof header)
        return false;
    memcpy(header, list->cursor, sizeof header);
    entries->count = CL(header[0]);
    entries->stride = CL(header[1]);
    if (entries->count &&
        (entries->stride < minimum_stride || entries->count > (list->remaining - sizeof header) / entries->stride))
        return false;

    const size_t bytes = entries->count * (size_t)entries->stride;
    entries->data = list->cursor + sizeof header;
    list->cursor = entries->data + bytes;
    list->remaining -= sizeof header + bytes;
    return true;
}

typedef bool (*translation_list_visitor)(Handle list, uint32_t component, uint32_t instance, void* context);

static bool translation_visit_lists(uint32_t capability, int16_t selector, translation_list_visitor visit,
                                    void* context, const bool* finished)
{
    uint32_t* description = (uint32_t*)NewPtrSysClear(5 * sizeof(uint32_t));
    if (!description)
        return false;

    description[0] = CL(TICK("xlat"));
    description[3] = description[4] = CL(capability);
    uint32_t find[2] = {0, US_TO_SYN68K(description)};
    uint32_t seed, component;
    ROMlib_component_service(6, NULL, &seed);
    bool found = false;
    bool valid = true;
    while ((valid = ROMlib_component_service(4, find, &component)) && component) {
        uint32_t instance;
        find[0] = component;
        if (!ROMlib_component_service(7, &component, &instance) || !instance) {
            valid = false;
            break;
        }

        Handle list = NewHandleClear(8);
        valid = false;
        if (list) {
            ROMlib_carbon_ppc_frame request = {.words = {instance, US_TO_SYN68K(list)}};
            found = true;
            valid = carbon_component_message(&request, selector, 4) && !request.words[0] &&
                    visit(list, component, instance, context);
            DisposHandle(list);
        }

        uint32_t ignored, current_seed;
        ROMlib_component_service(8, &instance, &ignored);
        ROMlib_component_service(6, NULL, &current_seed);
        if (finished && *finished)
            break;
        if (!valid || current_seed != seed) {
            valid = false;
            break;
        }
    }
    DisposPtr((Ptr)description);
    return found && valid;
}

typedef struct {
    const uint32_t* original;
    uint32_t* extended;
    size_t original_count, capacity, count;
    bool finished;
} translation_type_list;

static bool translation_extend_from_component(Handle list, uint32_t component, uint32_t instance, void* context)
{
    (void)component;
    (void)instance;
    translation_type_list* types = context;
    translation_component_list groups;
    if (!translation_open_component_list(list, &groups))
        return false;
    for (uint32_t group = 0; group < groups.groups; ++group) {
        translation_type_entries source, target;
        if (!translation_list_entries(&groups, &source, 20) || !translation_list_entries(&groups, &target, 20))
            return false;

        bool matches = false;
        for (uint32_t i = 0; i < target.count && !matches; ++i) {
            uint32_t type;
            memcpy(&type, target.data + (size_t)i * target.stride, sizeof type);
            for (size_t index = 0; index < types->original_count; ++index) {
                if (types->original[index] == type) {
                    matches = true;
                    break;
                }
            }
        }
        if (!matches)
            continue;
        for (uint32_t i = 0; i < source.count && types->count < types->capacity; ++i) {
            uint32_t type;
            memcpy(&type, source.data + (size_t)i * source.stride, sizeof type);
            size_t index = 0;
            while (index < types->count && types->extended[index] != type)
                ++index;
            if (index == types->count)
                types->extended[types->count++] = type;
        }
    }
    types->finished = types->count == types->capacity;
    return true;
}

static int carbon_ExtendFileTypeList(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const int16_t original_count = args[1];
    int16_t* count_field = args[3] ? ROMlib_carbon_try_guest_memory(args[3], sizeof *count_field, true) : NULL;
    int16_t capacity = 0;
    if (count_field)
        memcpy(&capacity, count_field, sizeof capacity);
    capacity = CW(capacity);

    if (count_field && original_count > 0 && capacity > 0 && args[0] && args[2]) {
        const size_t original_bytes = (size_t)original_count * sizeof(uint32_t);
        const size_t output_bytes = (size_t)capacity * sizeof(uint32_t);
        const void* input = ROMlib_carbon_try_guest_memory(args[0], original_bytes, false);
        void* output = ROMlib_carbon_try_guest_memory(args[2], output_bytes, true);
        uint32_t* snapshot = input && output ? malloc(original_bytes + output_bytes) : NULL;
        if (snapshot) {
            translation_type_list types = {.original = snapshot,
                                           .extended = snapshot + original_count,
                                           .original_count = original_count,
                                           .capacity = capacity};
            memcpy(snapshot, input, original_bytes);
            if (translation_visit_lists(1, 0, translation_extend_from_component, &types, &types.finished)) {
                output = ROMlib_carbon_try_guest_memory(args[2], output_bytes, true);
                count_field = ROMlib_carbon_try_guest_memory(args[3], sizeof *count_field, true);
                if (output && count_field) {
                    const int16_t encoded = CW((int16_t)types.count);
                    memcpy(output, types.extended, types.count * sizeof *types.extended);
                    memcpy(count_field, &encoded, sizeof encoded);
                    free(snapshot);
                    call->words[0] = noErr;
                    return 1;
                }
            }
        }
        free(snapshot);
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "ExtendFileTypeList", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

typedef struct {
    uint32_t component_signature, system_info;
    uint32_t source[5], target[5];
} translation_file_path;

typedef struct {
    uint32_t source_file, target_type;
    translation_file_path* paths;
    size_t count, capacity;
    const uint32_t* preferred_types;
    size_t best_preference;
    bool finished;
} translation_path_query;

static void translation_add_path(translation_path_query* query, const translation_file_path* path)
{
    if (!query->preferred_types) {
        if (!query->target_type || path->target[0] == query->target_type)
            query->paths[query->count++] = *path;
        return;
    }

    if (CL(path->target[2]) & ~UINT32_C(1))
        return;
    for (size_t index = 0; index < query->best_preference; ++index) {
        if (path->target[0] == query->preferred_types[index]) {
            *query->paths = *path;
            query->best_preference = index;
            query->count = 1;
            break;
        }
    }
}

static bool translation_paths_from_component(Handle handle, uint32_t component, uint32_t instance, void* context)
{
    translation_path_query* query = context;
    uint32_t* scratch = (uint32_t*)NewPtrSysClear(6 * sizeof *scratch);
    if (!scratch)
        return false;
    uint32_t arguments[5] = {component, US_TO_SYN68K(scratch)};
    uint32_t status;
    if (!ROMlib_component_service(5, arguments, &status) || status) {
        DisposPtr((Ptr)scratch);
        return false;
    }
    const uint32_t signature = scratch[2];
    uint32_t source_type = 0;
    if (query->source_file) {
        ROMlib_carbon_ppc_frame identify = {.words = {instance, query->source_file, US_TO_SYN68K(&scratch[5])}};
        if (!carbon_component_message(&identify, 1, 4 | (4 << 3))) {
            DisposPtr((Ptr)scratch);
            return false;
        }
        source_type = identify.words[0] ? 0 : scratch[5];
    }
    DisposPtr((Ptr)scratch);
    if (!signature || (query->source_file && !source_type))
        return true;

    translation_component_list list;
    if (!translation_open_component_list(handle, &list))
        return false;
    for (uint32_t group = 0; group < list.groups; ++group) {
        translation_type_entries sources, targets;
        if (!translation_list_entries(&list, &sources, 20) || !translation_list_entries(&list, &targets, 20))
            return false;

        for (uint32_t i = 0; i < sources.count && (query->preferred_types || query->count < query->capacity); ++i) {
            translation_file_path path = {.component_signature = signature};
            memcpy(path.source, sources.data + (size_t)i * sources.stride, sizeof path.source);
            if (source_type && path.source[0] != source_type)
                continue;
            for (uint32_t j = 0; j < targets.count && (query->preferred_types || query->count < query->capacity); ++j) {
                memcpy(path.target, targets.data + (size_t)j * targets.stride, sizeof path.target);
                translation_add_path(query, &path);
            }
        }
    }
    query->finished = query->preferred_types ? query->best_preference == 0 : query->count == query->capacity;
    return true;
}

static int carbon_GetFileTranslationPaths(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const uint16_t capacity = args[2];
    const size_t bytes = (size_t)capacity * sizeof(translation_file_path);
    if (capacity && capacity <= INT16_MAX && args[3] &&
        ROMlib_carbon_try_guest_memory(args[3], bytes, true) &&
        (!args[0] || ROMlib_carbon_try_guest_memory(args[0], sizeof(FSSpec), false))) {
        translation_path_query query = {.source_file = args[0],
                                        .target_type = CL(args[1]),
                                        .paths = malloc(bytes),
                                        .capacity = capacity};
        if (query.paths) {
            if (translation_visit_lists(1, 0, translation_paths_from_component, &query, &query.finished) && query.count) {
                const size_t written = query.count * sizeof(*query.paths);
                void* output = ROMlib_carbon_try_guest_memory(args[3], written, true);
                if (output) {
                    memcpy(output, query.paths, written);
                    free(query.paths);
                    call->words[0] = query.count;
                    return 1;
                }
            }
            free(query.paths);
        }
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "GetFileTranslationPaths", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static bool translation_request_scrap(const ROMlib_carbon_ppc_frame* call, uint32_t format, Handle data, OSErr* status)
{
    ROMlib_carbon_ppc_frame request = {.words = {format, US_TO_SYN68K(data), call->words[1]}};
    uint32_t result;
    if (!ROMlib_carbon_invoke_pascal(call->words[0], 0xfe0, &request, &result))
        return false;
    *status = (OSErr)result;
    return true;
}

static bool translation_has_scrap_format(Handle list, uint32_t format)
{
    const Size size = GetHandleSize(list);
    const Byte* bytes = (const Byte*)STARH(list);
    if (size <= 0 || size % (2 * sizeof(uint32_t)) || !bytes)
        return false;
    for (size_t offset = 0; offset < (size_t)size; offset += 2 * sizeof(uint32_t)) {
        uint32_t entry;
        memcpy(&entry, bytes + offset, sizeof entry);
        if (entry == CL(format))
            return true;
    }
    return false;
}

static OSErr translation_commit_scrap(Handle work, uint32_t destination)
{
    const Size length = GetHandleSize(work);
    Handle output = ROMlib_carbon_try_guest_memory(destination, sizeof *output, true);
    if (!output || !HandleZone(output) || length < 0)
        return paramErr;
    if (!length) {
        SetHandleSize(output, 0);
        return MemError();
    }
    HLock(work);
    return PtrToXHand((Ptr)STARH(work), output, length);
}

typedef struct {
    const ROMlib_carbon_ppc_frame* call;
    Handle formats;
    bool finished;
    OSErr status;
} translation_scrap_query;

static OSErr translation_convert_scrap(translation_scrap_query* query, uint32_t instance, const uint32_t source[2],
                                       const uint32_t target[2])
{
    Handle input = NewHandle(0);
    Handle output = input ? NewHandle(0) : NULL;
    OSErr status = memFullErr;
    if (output) {
        if (!translation_request_scrap(query->call, CL(source[0]), input, &status))
            status = paramErr;
        if (!status) {
            const Size length = GetHandleSize(input);
            if (length < 0)
                status = paramErr;
            else {
                HLock(input);
                const uint32_t input_address = length ? US_TO_SYN68K(STARH(input)) : 0;
                /* Component parameters are in Pascal stack order, after the size and selector. */
                const uint32_t parameters[] = {
                    CLC(0x0020000c), target[1], target[0], CL(US_TO_SYN68K(output)), source[1], source[0],
                    CL((uint32_t)length), CL(input_address), CL(US_TO_SYN68K(input)),
                };
                status = (OSErr)ROMlib_component_call(instance, parameters);
                if (!status)
                    status = translation_commit_scrap(output, query->call->words[3]);
            }
        }
        DisposHandle(output);
    }
    if (input)
        DisposHandle(input);
    return status;
}

static bool translation_scrap_from_component(Handle handle, uint32_t component, uint32_t instance, void* context)
{
    (void)component;
    translation_scrap_query* query = context;
    const uint32_t requested = CL(query->call->words[2]);
    translation_component_list list;
    if (!translation_open_component_list(handle, &list))
        return false;
    for (uint32_t group = 0; group < list.groups; ++group) {
        translation_type_entries sources, targets;
        if (!translation_list_entries(&list, &sources, 8) || !translation_list_entries(&list, &targets, 8))
            return false;
        for (uint32_t j = 0; j < targets.count; ++j) {
            uint32_t target[2];
            memcpy(target, targets.data + (size_t)j * targets.stride, sizeof target);
            if (target[0] != requested)
                continue;
            for (uint32_t i = 0; i < sources.count; ++i) {
                uint32_t source[2];
                memcpy(source, sources.data + (size_t)i * sources.stride, sizeof source);
                if (translation_has_scrap_format(query->formats, CL(source[0]))) {
                    query->status = translation_convert_scrap(query, instance, source, target);
                    query->finished = true;
                    return true;
                }
            }
        }
    }
    return true;
}

static int carbon_TranslateScrap(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    Handle output = args[3] ? ROMlib_carbon_try_guest_memory(args[3], sizeof *output, true) : NULL;
    if (args[0] && args[2] && output && HandleZone(output)) {
        Handle work = NewHandle(0);
        if (work) {
            OSErr status;
            const bool queried = translation_request_scrap(call, TICK("fmts"), work, &status);
            if (queried && !status && translation_has_scrap_format(work, args[2])) {
                SetHandleSize(work, 0);
                status = MemError();
                if (!status && !translation_request_scrap(call, args[2], work, &status))
                    status = paramErr;
                if (!status)
                    status = translation_commit_scrap(work, args[3]);
                DisposHandle(work);
                call->words[0] = (int32_t)status;
                return 1;
            }
            if (queried && !status) {
                translation_scrap_query query = {.call = call, .formats = work};
                if (translation_visit_lists(2, 10, translation_scrap_from_component, &query, &query.finished) &&
                    query.finished) {
                    DisposHandle(work);
                    call->words[0] = (int32_t)query.status;
                    return 1;
                }
            }
            DisposHandle(work);
            if (queried && status) {
                call->words[0] = (int32_t)status;
                return 1;
            }
        }
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "TranslateScrap", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static OSErr translation_create_output(FSSpec* output, const translation_file_path* path, bool* created)
{
    HParamBlockRec request = {0};
    request.fileParam.ioVRefNum = output->vRefNum;
    request.fileParam.ioDirID = output->parID;
    PP_ASSIGN(request.fileParam.ioNamePtr, (StringPtr)output->name);
    OSErr status = PBHCreate(&request, FALSE);
    if (status)
        return status;
    *created = true;

    const uint32_t creator = CL(path->target[4]), type = CL(path->target[3]);
    if (CL(path->target[2]) & 1) { /* taDstDocNeedsResourceFork */
        C_FSpCreateResFile(output, creator, type, smSystemScript);
        status = C_ResError();
    }
    FInfo info;
    if (!status)
        status = C_FSpGetFInfo(output, &info);
    if (!status) {
        info.fdCreator = path->target[4];
        info.fdType = path->target[3];
        status = C_FSpSetFInfo(output, &info);
    }
    return status;
}

static int carbon_TranslateFile(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const FSSpec* source = args[0] ? ROMlib_carbon_try_guest_memory(args[0], sizeof *source, false) : NULL;
    const FSSpec* target = args[1] ? ROMlib_carbon_try_guest_memory(args[1], sizeof *target, false) : NULL;
    const void* path_data = args[2] ? ROMlib_carbon_try_guest_memory(args[2], sizeof(translation_file_path), false) : NULL;
    translation_file_path path;
    if (source && target && path_data && source->name[0] && source->name[0] < sizeof source->name &&
        target->name[0] && target->name[0] < sizeof target->name) {
        memcpy(&path, path_data, sizeof path);
        if (path.component_signature && !path.system_info && !(CL(path.target[2]) & ~UINT32_C(1))) {
            struct {
                uint32_t description[5];
                FSSpec source, target;
            } *work = (void*)NewPtrSysClear(sizeof *work);
            if (work) {
                work->source = *source;
                work->target = *target;
                work->description[0] = CL(TICK("xlat"));
                work->description[2] = path.component_signature;
                work->description[3] = work->description[4] = CL(1);
                uint32_t find[2] = {0, US_TO_SYN68K(work->description)}, component, instance;
                if (ROMlib_component_service(4, find, &component) && component &&
                    ROMlib_component_service(7, &component, &instance) && instance) {
                    FSSpec destination = work->target;
                    FInfo source_info;
                    OSErr status = C_FSpGetFInfo(&work->source, &source_info);
                    bool created = false;
                    if (!status)
                        status = translation_create_output(&work->target, &path, &created);
                    if (!status) {
                        ROMlib_carbon_ppc_frame request = {
                            .words = {instance, US_TO_SYN68K(work), US_TO_SYN68K(&work->source), CL(path.source[0]),
                                      CL(path.source[1]), US_TO_SYN68K(&work->target), CL(path.target[0]),
                                      CL(path.target[1])},
                        };
                        const unsigned layout = 4 | (4 << 3) | (4 << 6) | (4 << 9) | (4 << 12) | (4 << 15) | (4 << 18);
                        status = carbon_component_message(&request, 2, layout) ? (OSErr)request.words[0] : paramErr;
                    }

                    uint32_t ignored;
                    ROMlib_component_service(8, &instance, &ignored);
                    if (status && created)
                        C_FSpDelete(&destination);
                    DisposPtr((Ptr)work);
                    call->words[0] = (int32_t)status;
                    return 1;
                }
                DisposPtr((Ptr)work);
            }
        }
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "TranslateFile", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static int carbon_GetTranslationExtensionName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t spec = call->words[0], destination = call->words[1];
    uint32_t signature;
    Str255 name;
    /* FileTranslationSpec identifies an xlat component by its manufacturer. */
    if (spec && destination && cfp_get(spec, &signature) && signature &&
        !ROMlib_component_copy_name(TICK("xlat"), 0, signature, name) && name[0] <= 31) {
        const size_t length = name[0] + 1;
        void* output = ROMlib_carbon_try_guest_memory(destination, length, true);
        if (output) {
            memcpy(output, name, length);
            call->words[0] = noErr;
            return 1;
        }
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "GetTranslationExtensionName", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static int carbon_GetDocumentKindString(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    struct {
        DTPBRec desktop;
        Str255 name;
    } *work = (void*)NewPtrSysClear(sizeof *work);
    if (work) {
        work->desktop.ioVRefNum = CW((int16_t)args[0]);
        ROMlib_carbon_ppc_frame request = {.words = {US_TO_SYN68K(&work->desktop)}};
        if (carbon_file_PBDTGetPath(&request) && !(int16_t)request.words[0]) {
            const int16_t volume = CW(work->desktop.ioVRefNum);
            PP_ASSIGN(work->desktop.ioNamePtr, (StringPtr)work->name);
            work->desktop.ioFileCreator = CL(args[2]);
            for (uint32_t index = 1; index <= UINT16_MAX; ++index) {
                work->desktop.ioIndex = CW((uint16_t)index);
                request.words[0] = US_TO_SYN68K(&work->desktop);
                if (!carbon_file_PBDTGetAPPLSync(&request) || (int16_t)request.words[0])
                    break;

                const unsigned length = work->name[0];
                if (!length || length > 31)
                    continue;
                FSSpec application = {.vRefNum = CW(volume), .parID = work->desktop.ioAPPLParID};
                memcpy(application.name, work->name, length + 1);
                FInfo info;
                if (C_FSpGetFInfo(&application, &info) || CL(info.fdCreator) != args[2] ||
                    (CL(info.fdType) != TICK("APPL") && CL(info.fdType) != TICK("FNDR")))
                    continue;

                char name[32], owner[256], kind[256];
                memcpy(name, work->name + 1, length);
                name[length] = 0;
                ROMlib_finder_document_kind(NULL, volume, CL(application.parID), name, args[1], args[2], owner, kind);
                const size_t size = strlen(kind);
                if (size && size <= 63) {
                    Byte* output = args[3] ? ROMlib_carbon_try_guest_memory(args[3], size + 1, true) : NULL;
                    if (output) {
                        output[0] = size;
                        memcpy(output + 1, kind, size);
                        DisposPtr((Ptr)work);
                        call->words[0] = noErr;
                        return 1;
                    }
                    break;
                }
            }
        }
        DisposPtr((Ptr)work);
    }

    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("Translation", "GetDocumentKindString", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static int carbon_CanDocBeOpened(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const FSSpec* document = args[0] ? ROMlib_carbon_try_guest_memory(args[0], sizeof *document, false) : NULL;
    void* method_output = args[5] ? ROMlib_carbon_try_guest_memory(args[5], sizeof(uint16_t), true) : NULL;
    void* spec_output =
        args[6] ? ROMlib_carbon_try_guest_memory(args[6], sizeof(translation_file_path), true) : NULL;
    FInfo info;
    translation_file_path path;
    uint16_t method = 0;
    bool classified = false;
    if (document && method_output && spec_output) {
        FSSpec file = *document;
        if (!C_FSpGetFInfo(&file, &info)) {
            uint32_t types[64];
            const size_t limit = args[3] ? 64 :
                translation_lookup_desktop_types((int16_t)args[1], args[2], types) / sizeof *types;
            size_t count = 0;
            for (; count < limit; ++count) {
                if (args[3]) {
                    uint32_t allowed;
                    if (args[3] > UINT32_MAX - count * 4 || !cfp_get(args[3] + count * 4, &allowed))
                        break;
                    types[count] = CL(allowed);
                }
                if (!types[count] || types[count] == info.fdType) {
                    if (types[count])
                        method = 1; /* domNative */
                    classified = true;
                    break;
                }
                if (types[count] == CL(TICK("****")))
                    method = 3; /* domWildcard */
                if (count == 63)
                    classified = true;
            }

            if (!method && classified && count && !(uint8_t)args[4]) {
                const uint32_t preferred = CL(ROMlib_win_translation_preference(args[2], CL(info.fdType),
                                                                                CL(info.fdCreator), 0));
                for (size_t index = 1; preferred && index < count; ++index)
                    if (types[index] == preferred) {
                        memmove(types + 1, types, index * sizeof *types);
                        types[0] = preferred;
                        break;
                    }
                translation_path_query query = {.source_file = args[0],
                                                .paths = &path,
                                                .capacity = 1,
                                                .preferred_types = types,
                                                .best_preference = count};
                if (translation_visit_lists(1, 0, translation_paths_from_component, &query, &query.finished) && query.count)
                    method = 2; /* domTranslateFirst */
            }
        }
    }

    if (method != 1 && method != 2) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("Translation", "CanDocBeOpened", &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!classified)
            return 0;
    }

    if (method != 2) {
        path = (translation_file_path){.component_signature = CL(TICK("bltn")),
                                       .source = {info.fdType, 0, 0, info.fdType, info.fdCreator},
                                       .target = {info.fdType, 0, CL(2)}};
    }
    method_output = ROMlib_carbon_try_guest_memory(args[5], sizeof(uint16_t), true);
    spec_output = ROMlib_carbon_try_guest_memory(args[6], sizeof path, true);
    if (!method_output || !spec_output)
        return 0;
    const uint16_t method_be = CW(method);
    memcpy(spec_output, &path, sizeof path);
    memcpy(method_output, &method_be, sizeof method_be);
    call->words[0] = method ? noErr : (uint32_t)-3032; /* noPrefAppErr */
    return 1;
}

static int carbon_GetPathFromTranslationDialog(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const FSSpec* document = args[0] ? ROMlib_carbon_try_guest_memory(args[0], sizeof *document, false) : NULL;
    const FSSpec* application = args[1] ? ROMlib_carbon_try_guest_memory(args[1], sizeof *application, false) : NULL;
    if (!document || !application || !args[2] ||
        !ROMlib_carbon_try_guest_memory(args[3], 2, true) ||
        !ROMlib_carbon_try_guest_memory(args[4], sizeof(translation_file_path), true)) {
        call->words[0] = paramErr;
        return 1;
    }
    FSSpec file = *document, app = *application;
    FInfo file_info, app_info;
    OSErr status = C_FSpGetFInfo(&file, &file_info);
    if (!status)
        status = C_FSpGetFInfo(&app, &app_info);
    if (status) {
        call->words[0] = status;
        return 1;
    }

    translation_file_path paths[32];
    uint32 types[NELEM(paths)], providers[NELEM(paths)];
    unsigned count = 0;
    uint16_t method = 2;
    for (unsigned index = 0; index < 64 && count < NELEM(paths); ++index) {
        uint32_t type;
        if (args[2] > UINT32_MAX - index * 4 || !cfp_get(args[2] + index * 4, &type)) {
            call->words[0] = paramErr;
            return 1;
        }
        if (!type)
            break;
        if (CL(type) == file_info.fdType) {
            ROMlib_carbon_ppc_frame direct = {.words = {args[0], CW(app.vRefNum), CL(app_info.fdCreator),
                                                       args[2], 1, args[3], args[4]}};
            if (!carbon_CanDocBeOpened(&direct))
                return 0;
            call->words[0] = direct.words[0];
            return 1;
        }

        translation_file_path path;
        const uint32_t allowed = CL(type);
        translation_path_query query = {.source_file = args[0],
                                        .paths = &path,
                                        .capacity = 1,
                                        .preferred_types = &allowed,
                                        .best_preference = 1};
        bool duplicate = false;
        for (unsigned known = 0; known < count; ++known)
            duplicate |= types[known] == type;
        if (!duplicate && translation_visit_lists(1, 0, translation_paths_from_component, &query, &query.finished) &&
            query.count) {
            paths[count] = path;
            types[count] = type;
            providers[count++] = CL(path.component_signature);
        }
    }

    const int selection = count ? ROMlib_win_choose_translation(types, providers, count) : -2;
    if (selection == -1) {
        call->words[0] = userCanceledErr;
        return 1;
    }
    if (selection < 0) {
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_load_reference("Translation", "GetPathFromTranslationDialog", &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        call->words[0] = -3032;
        return 1;
    }
    void* method_output = ROMlib_carbon_try_guest_memory(args[3], sizeof method, true);
    void* spec_output = ROMlib_carbon_try_guest_memory(args[4], sizeof paths[0], true);
    if (!method_output || !spec_output)
        return 0;
    method = CW(method);
    memcpy(method_output, &method, sizeof method);
    memcpy(spec_output, &paths[selection], sizeof paths[0]);
    ROMlib_win_translation_preference(CL(app_info.fdCreator), CL(file_info.fdType), CL(file_info.fdCreator),
                                      CL(paths[selection].target[0]));
    call->words[0] = noErr;
    return 1;
}

typedef struct {
    Byte reference[80];
    struct {
        uint16_t length;
        uint16_t characters[255];
    } name;
} carbon_user_folder;

static carbon_user_folder* carbon_find_user_folder(void)
{
    carbon_user_folder* folder = (void*)NewPtrSysClear(sizeof *folder);
    if (!folder)
        return NULL;
    ROMlib_carbon_ppc_frame request = {
        .words = {(uint32_t)-32763, TICK("cusr"), 0, US_TO_SYN68K(folder->reference)}, /* kUserDomain */
    };
    if (carbon_fs_FSFindFolder(&request) && !(int16_t)request.words[0])
        return folder;
    DisposPtr((Ptr)folder);
    return NULL;
}

static uint32_t carbon_user_folder_name(carbon_user_folder* folder)
{
    ROMlib_carbon_ppc_frame request = {
        .words = {US_TO_SYN68K(folder->reference), 0, 0, US_TO_SYN68K(&folder->name), 0, 0},
    };
    if (!carbon_fs_FSGetCatalogInfo(&request) || (int16_t)request.words[0])
        return 0;
    const uint16_t length = CW(folder->name.length);
    return length && length <= 255
               ? ROMlib_cfstring_characters(0, US_TO_SYN68K(&folder->name.characters[0]), length)
               : 0;
}

static int carbon_CFGetUserName(ROMlib_carbon_ppc_frame* call)
{
    carbon_user_folder* folder = carbon_find_user_folder();
    if (folder) {
        const uint32_t name = carbon_user_folder_name(folder);
        DisposPtr((Ptr)folder);
        if (name) {
            call->words[0] = name;
            return 1;
        }
    }
    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("CoreFoundationLib", "CFGetUserName", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static int carbon_CFCopyHomeDirectoryURLForUser(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t user = call->words[0];
    carbon_user_folder* folder = carbon_find_user_folder();
    if (folder) {
        bool matches = !user;
        if (user) {
            const uint32_t name = carbon_user_folder_name(folder);
            if (name) {
                matches = ROMlib_cfvalue_equal(user, name);
                ROMlib_carbon_cf_release(SYN68K_TO_US(name));
            }
        }
        void* url = matches ? ROMlib_carbon_cf_url_from_fsref(0, folder->reference) : NULL;
        DisposPtr((Ptr)folder);
        if (url) {
            call->words[0] = US_TO_SYN68K(url);
            return 1;
        }
    }
    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("CoreFoundationLib", "CFCopyHomeDirectoryURLForUser", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

#include "color_profiles.h"
#include "color_image_profiles.h"
#include "contextual_menu.h"
#include "keychain_item.h"
#include "keychain_store.h"
#include "keychain_search.h"
#include "keychain_write.h"
#include "keychain_password.h"
#include "keychain_create.h"
#include "apple_help.h"
#include "component_resource_list.h"
#include "color_worlds.h"
#include "color_profile_search.h"
#include "color_profile_defaults.h"
#include "color_workflows.h"
#include "TextEdit.h"
#include "rsys/tesave.h"

#define CARBON_EVENT_TRACE(name, offset)                                                   \
    static int carbon_trace_##name(ROMlib_carbon_ppc_frame* call)                           \
    {                                                                                     \
        return ROMlib_carbon_event_trace(#name, offset, call);                             \
    }

CARBON_EVENT_TRACE(_SetEventTraceEnabled, 0x408ec)
CARBON_EVENT_TRACE(_TraceEvent, 0x40af0)
CARBON_EVENT_TRACE(_TraceEventByName, 0x40b08)
CARBON_EVENT_TRACE(OpenEventLog, 0x40ba8)
CARBON_EVENT_TRACE(CloseEventLog, 0x40bdc)

#undef CARBON_EVENT_TRACE

static int carbon_ShowSheetWindow(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_show_hide_sheet_window(call, true);
}

static int carbon_HideSheetWindow(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_show_hide_sheet_window(call, false);
}

#define CARBON_SOUND_INPUT(name, operation)                 \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)  \
    {                                                       \
        return ROMlib_carbon_sound_input(call, operation);  \
    }

CARBON_SOUND_INPUT(SPBVersion, input_version)
CARBON_SOUND_INPUT(SPBGetIndexedDevice, input_index)
CARBON_SOUND_INPUT(SPBOpenDevice, input_open)
CARBON_SOUND_INPUT(SPBCloseDevice, input_close)
CARBON_SOUND_INPUT(SPBGetDeviceInfo, input_get)
CARBON_SOUND_INPUT(SPBSetDeviceInfo, input_set)
CARBON_SOUND_INPUT(SPBRecord, input_record)
CARBON_SOUND_INPUT(SPBStopRecording, input_stop)
CARBON_SOUND_INPUT(SPBPauseRecording, input_pause)
CARBON_SOUND_INPUT(SPBResumeRecording, input_resume)
CARBON_SOUND_INPUT(SPBGetRecordingStatus, input_status)
CARBON_SOUND_INPUT(SPBMillisecondsToBytes, input_to_bytes)
CARBON_SOUND_INPUT(SPBBytesToMilliseconds, input_to_ms)

#undef CARBON_SOUND_INPUT

int ROMlib_carbon_sound_driver_is_open(int16_t ref)
{
    const DCtlHandle driver = GetDCtlEntry(ref);
    return driver && STARH(driver) && (HxX(driver, dCtlFlags) & CWC(DRIVEROPENBIT));
}

int ROMlib_carbon_sound_driver_info(int16_t ref, uint32_t selector, uint32_t address, unsigned size, int setting)
{
    enum { sound_info_code = 2, inline_capacity = 18 };
    if (!ROMlib_carbon_sound_driver_is_open(ref))
        return -229; /* siInvalidDeviceRefNum */
    if (!address || (setting && (!size || size > inline_capacity)))
        return paramErr;
    Byte* buffer = ROMlib_carbon_try_guest_memory(address, setting ? size : 1, !setting);
    if (!buffer)
        return paramErr;
    ParmBlkPtr pb = (ParmBlkPtr)NewPtrClear(sizeof *pb);
    if (!pb)
        return memFullErr;

    pb->cntrlParam.ioCRefNum = CW(ref);
    pb->cntrlParam.csCode = CWC(sound_info_code);
    Byte* parameters = (Byte*)pb->cntrlParam.csParam;
    const uint32_t wire_selector = CL(selector);
    memcpy(parameters, &wire_selector, sizeof wire_selector);
    if (setting)
        memcpy(parameters + 4, buffer, size);
    else {
        const uint32_t output = CL(address);
        memcpy(parameters + 4, &output, sizeof output);
    }
    OSErr status = setting ? PBControl(pb, FALSE) : PBStatus(pb, FALSE);
    if (!status && !setting) {
        uint32_t length;
        memcpy(&length, parameters, sizeof length);
        length = CL(length);
        if (length) {
            buffer = length <= inline_capacity ? ROMlib_carbon_try_guest_memory(address, length, 1) : NULL;
            if (buffer)
                memcpy(buffer, parameters + 4, length);
            else
                status = paramErr;
        }
    }
    DisposPtr((Ptr)pb);
    return status;
}

int ROMlib_carbon_sound_driver_format(int16_t ref, uint32_t* rate, uint32_t* channels, uint32_t* bits)
{
    Ptr scratch = NewPtr(4);
    if (!scratch)
        return memFullErr;
    const uint32_t address = US_TO_SYN68K(scratch);
    const uint32_t selectors[] = {TICK("srat"), TICK("chan"), TICK("ssiz")};
    uint32_t* outputs[] = {rate, channels, bits};
    OSErr status = noErr;
    for (unsigned i = 0; i < NELEM(selectors); ++i) {
        memset(scratch, 0, 4);
        status = ROMlib_carbon_sound_driver_info(ref, selectors[i], address, 0, 0);
        if (status)
            break;
        if (i == 0) {
            uint32_t value;
            memcpy(&value, scratch, sizeof value);
            *outputs[i] = CL(value);
        }
        else {
            uint16_t value;
            memcpy(&value, scratch, sizeof value);
            *outputs[i] = CW(value);
        }
    }
    DisposPtr(scratch);
    return status;
}

int ROMlib_carbon_sound_driver_submit(int16_t ref, uint32_t spb, uint32_t buffer, uint32_t length,
                                      int asynchronous, uint32_t* request)
{
    *request = 0;
    if (!ROMlib_carbon_sound_driver_is_open(ref))
        return -229; /* siInvalidDeviceRefNum */
    ParmBlkPtr pb = (ParmBlkPtr)NewPtrClear(sizeof *pb);
    if (!pb)
        return memFullErr;
    pb->ioParam.ioRefNum = CW(ref);
    pb->ioParam.ioMisc = CL(spb);
    HIDDEN_RAW_SET(pb->ioParam.ioBuffer, (Ptr)(uintptr_t)CL(buffer));
    pb->ioParam.ioReqCount = CL(length);
    pb->ioParam.ioResult = CWC(1);
    *request = US_TO_SYN68K(pb);
    // A signed-in Driver Manager device completes asynchronous Prime through JIODone.
    const OSErr status = ROMlib_dispatch(pb, asynchronous != 0, Prime, aRdCmd);
    if (status < 0 && CW(pb->ioParam.ioResult) > 0)
        pb->ioParam.ioResult = CW(status);
    return status;
}

int ROMlib_carbon_sound_driver_progress(uint32_t request, uint32_t* actual, int release)
{
    *actual = 0;
    ParmBlkPtr pb = ROMlib_carbon_try_guest_memory(request, sizeof *pb, 0);
    if (!pb)
        return paramErr;
    const int32_t count = CL(pb->ioParam.ioActCount);
    const uint32_t limit = CL(pb->ioParam.ioReqCount);
    int status = (int16_t)CW(pb->ioParam.ioResult);
    if (count < 0 || (uint32_t)count > limit)
        status = -230; /* siDeviceCantMeetRequest */
    else
        *actual = count;
    if (release)
        DisposPtr((Ptr)pb);
    return status;
}

int ROMlib_carbon_sound_driver_action(int16_t ref, int stop, int paused)
{
    if (!ROMlib_carbon_sound_driver_is_open(ref))
        return -229;
    ParmBlkPtr pb = (ParmBlkPtr)NewPtrClear(sizeof *pb);
    if (!pb)
        return memFullErr;
    pb->cntrlParam.ioCRefNum = CW(ref);
    OSErr status;
    if (!stop) {
        pb->cntrlParam.csCode = CWC(2);
        const uint32_t wire_selector = CLC(TICK("paus"));
        const uint16_t wire_pause = CW((uint16_t)paused);
        Byte* parameters = (Byte*)pb->cntrlParam.csParam;
        memcpy(parameters, &wire_selector, sizeof wire_selector);
        memcpy(parameters + 4, &wire_pause, sizeof wire_pause);
        status = PBControl(pb, FALSE);
    }
    else
        status = PBKillIO(pb, FALSE);
    DisposPtr((Ptr)pb);
    return status;
}

void ROMlib_carbon_sound_driver_done(uint32_t request, int16_t status)
{
    if (!ROMlib_carbon_sound_owns_driver_request(request))
        return;
    ParmBlkPtr pb = ROMlib_carbon_try_guest_memory(request, sizeof *pb, 1);
    if (pb && (CW(pb->ioParam.ioTrap) & asyncTrpBit))
        pb->ioParam.ioResult = CW(status);
}

static int carbon_SPBSignInDevice(ROMlib_carbon_ppc_frame* call)
{
    if (ROMlib_carbon_sound_driver_is_open((int16_t)call->words[0]))
        return ROMlib_carbon_sound_input(call, input_sign_in);
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_probe_reference("InterfaceLib", "SPBSignInDevice", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    call->words[0] = (uint32_t)-221;
    return 1;
}

static int carbon_SPBSignOutDevice(ROMlib_carbon_ppc_frame* call)
{
    const ROMlib_carbon_ppc_frame arguments = *call;
    if (!ROMlib_carbon_sound_input(call, input_sign_out))
        return 0;
    ROMlib_carbon_reference original;
    if ((int32_t)call->words[0] == -221 && ROMlib_carbon_probe_reference("InterfaceLib", "SPBSignOutDevice", &original)) {
        *call = arguments;
        return ROMlib_carbon_invoke_frame(original.function, call);
    }
    return 1;
}

/* PPC CFM passes a hidden output pointer for a Point result. The 68K
   Toolbox vector returns the same value as a packed longword. */
static int carbon_point_result(ROMlib_carbon_ppc_frame* call, uint32_t vector, uint32_t info, uint32_t selector)
{
    void* output = call->words[0] ? ROMlib_carbon_guest_memory(call->words[0], sizeof(uint32_t), 1) : NULL;
    if (!output)
        return 0;
    ROMlib_carbon_ppc_frame arguments = {0};
    arguments.words[0] = call->words[1];
    arguments.words[1] = call->words[2];
    uint32_t point;
    if (!ROMlib_carbon_call_toolbox_vector(vector, info, selector, &arguments, &point))
        return 0;
    point = CL(point);
    memcpy(output, &point, sizeof point);
    return 1;
}

static int carbon_LLastClick(ROMlib_carbon_ppc_frame* call)
{
    return carbon_point_result(call, 0x159c, 0x3be, 0x40);
}

static int carbon_TEGetPoint(ROMlib_carbon_ppc_frame* call)
{
    return carbon_point_result(call, 0x0ef4, 0xebe, 0x08);
}

static ControlHandle carbon_native_custom_control(uint32 address)
{
    ControlHandle control = address ? ROMlib_carbon_try_guest_memory(address, sizeof *control, 0) : NULL;
    if (!ROMlib_live_control_aux(control))
        return NULL;
    const ROMlib_aux_control_data* extra = ROMlib_control_hierarchy_storage(control);
    return extra && extra->custom_definition ? control : NULL;
}

static int carbon_GetControlReference(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = carbon_native_custom_control(call->words[0]);
    if (!control)
        return carbon_vector_GetControlReference(call);
    call->words[0] = CL(HxX(control, contrlRfCon));
    return 1;
}

static int carbon_SetControlReference(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = carbon_native_custom_control(call->words[0]);
    if (!control)
        return carbon_vector_SetControlReference(call);
    HxX(control, contrlRfCon) = CL(call->words[1]);
    return 1;
}

static int carbon_GetControlTitle(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = carbon_native_custom_control(call->words[0]);
    if (!control)
        return carbon_vector_GetControlTitle(call);
    const Size length = CTL_TITLE(control)[0] + 1;
    void* output = ROMlib_carbon_try_guest_memory(call->words[1], length, 1);
    if (call->words[1] && output)
        memmove(output, CTL_TITLE(control), length);
    return 1;
}

static int carbon_SetControlTitle(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = carbon_native_custom_control(call->words[0]);
    if (!control)
        return carbon_vector_SetControlTitle(call);
    const uint32 address = call->words[1];
    const Byte* length = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    const Size size = length ? *length + 1 : 0;
    const void* title = size ? ROMlib_carbon_try_guest_memory(address, size, 0) : NULL;
    if (title) {
        Str255 copy;
        memcpy(copy, title, size);
        C_SetCTitle(control, copy);
    }
    return 1;
}

static int carbon_dispose_saved_control(ControlHandle control, void* opaque)
{
    ROMlib_carbon_ppc_frame saved_call = *(const ROMlib_carbon_ppc_frame*)opaque;
    saved_call.words[0] = US_TO_SYN68K(control);
    return carbon_vector_DisposeControl(&saved_call);
}

static int carbon_DisposeControl(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = call->words[0]
                                ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *control, 0)
                                : NULL;
    if (ROMlib_live_control_aux(control)) {
        const ROMlib_aux_control_data* extra = ROMlib_control_hierarchy_storage(control);
        if (extra && (extra->custom_definition || extra->saved_range || extra->parent || extra->first_child ||
                      ROMlib_native_control_kind(control) == ROMlib_root_control_proc))
            return ROMlib_dispose_control_hierarchy(control, carbon_dispose_saved_control, call);
    }
    return carbon_vector_DisposeControl(call);
}

static int carbon_SetControlSupervisor(ROMlib_carbon_ppc_frame* call)
{
    ControlHandle control = call->words[0]
                                ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *control, 0)
                                : NULL;
    HIDDEN_ControlHandle root;
    if (!ROMlib_live_control_aux(control) || ROMlib_get_root_control(CTL_OWNER(control), &root))
        return carbon_vector_SetControlSupervisor(call);

    ControlHandle supervisor = call->words[1]
                                   ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *supervisor, 0)
                                   : NULL;
    const OSErr status = call->words[1] && !supervisor ? paramErr : ROMlib_set_control_supervisor(control, supervisor);
    call->words[0] = (int32_t)status;
    return 1;
}

#include "sound_recording.h"

static int carbon_text_edit(ROMlib_carbon_ppc_frame* call, const char* name, unsigned handle_argument, uint32_t vector,
                            uint32_t info, uint32_t selector)
{
    enum { text_services_flag = 0x80 };

    const uint32_t handle = call->words[handle_argument];
    uint32_t record = 0, private_handle = 0, private_record = 0, flags = 0;
    if (handle &&
        (!cfp_get(handle, &record) || (record && !cfp_get(record + offsetof(TERec, recalBack), &private_handle)) ||
         (private_handle && !cfp_get(private_handle, &private_record)) ||
         (private_record && !cfp_get(private_record + offsetof(tehidden, flags), &flags))))
        return 0;

    if ((flags & text_services_flag) || (selector == 0x0e && (int16_t)call->words[0] != teFAutoScroll)) {
        ROMlib_carbon_reference saved;
        if (ROMlib_carbon_probe_reference("CarbonLib", name, &saved))
            return ROMlib_carbon_invoke_frame(saved.function, call);
    }

    uint32_t result;
    if (!ROMlib_carbon_call_toolbox_vector(vector, info, selector, call, &result))
        return 0;
    call->words[0] = selector ? (uint32_t)(int32_t)(int16_t)result : result;
    return 1;
}

#define CARBON_TEXT_EDIT(name, handle_argument, vector, info, selector)                \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                            \
    {                                                                                  \
        return carbon_text_edit(call, #name, handle_argument, vector, info, selector); \
    }

CARBON_TEXT_EDIT(TEActivate, 0, 0x1560, 0xc0, 0)
CARBON_TEXT_EDIT(TEDeactivate, 0, 0x1564, 0xc0, 0)
CARBON_TEXT_EDIT(TEDispose, 0, 0x1534, 0xc0, 0)
CARBON_TEXT_EDIT(TEIdle, 0, 0x1568, 0xc0, 0)
CARBON_TEXT_EDIT(TEClick, 2, 0x1550, 0xdc0, 0)
CARBON_TEXT_EDIT(TEKey, 1, 0x1570, 0x380, 0)
CARBON_TEXT_EDIT(TEFeatureFlag, 2, 0x0ef4, 0x3aae, 0x0e)

#undef CARBON_TEXT_EDIT

static int carbon_TECustomHook(ROMlib_carbon_ppc_frame* call)
{
    const int16_t selector = call->words[0];
    size_t slot;
    switch (selector) {
    case 0: slot = offsetof(tehidden, EOLHook); break;
    case 1: slot = offsetof(tehidden, DRAWHook); break;
    case 2: slot = offsetof(tehidden, WIDTHHook); break;
    case 3: slot = offsetof(tehidden, HITTESTHook); break;
    case 6: slot = offsetof(tehidden, nwidth_hook); break;
    case 7: slot = offsetof(tehidden, text_width_hook); break;
    default: slot = SIZE_MAX; break;
    }

    const uint32_t owner = call->words[2];
    uint32_t record, handle, data, callback;
    if (slot != SIZE_MAX && owner && call->words[1] &&
        cfp_get(owner, &record) && record && ROMlib_carbon_try_guest_memory(record, sizeof(TERec) - sizeof(((TERec*)0)->lineStarts), 0) &&
        cfp_get(record + offsetof(TERec, recalBack), &handle) && handle && cfp_get(handle, &data) && data &&
        cfp_get(call->words[1], &callback)) {
        const tehidden* state = ROMlib_carbon_try_guest_memory(data, sizeof *state, 0);
        if (state && CL(state->owner_handle) == owner && !(CL(state->flags) & 0x80)) {
            uint32_t previous;
            return cfp_get(data + slot, &previous) && cfp_write(call->words[1], previous) &&
                   cfp_write(data + slot, callback);
        }
    }

    ROMlib_carbon_reference original;
    return ROMlib_carbon_load_reference("InterfaceLib", "TECustomHook", &original) &&
           ROMlib_carbon_invoke_frame(original.function, call);
}

static int carbon_TESetClickLoop(ROMlib_carbon_ppc_frame* call)
{
    uint32_t record;
    if (!call->words[1] || !cfp_get(call->words[1], &record) || !record ||
        !ROMlib_carbon_guest_memory(record, offsetof(TERec, clikLoop) + sizeof(uint32_t), 1))
        return 0;
    return cfp_write(record + offsetof(TERec, clikLoop), call->words[0]);
}

static int carbon_picture_utility(ROMlib_carbon_ppc_frame* call, ROMlib_carbon_ppc_frame arguments, const char* name,
                                  int (*invoke)(ROMlib_carbon_ppc_frame*), bool uses_token)
{
    if (!invoke(call))
        return 0;
    const int32_t status = (int32_t)call->words[0];
    if ((!uses_token && status == ROMLIB_PICT_REFERENCE_REQUIRED) ||
        (uses_token && arguments.words[0] && status == ROMLIB_PICT_ID_ERR)) {
        ROMlib_carbon_reference reference;
        if (ROMlib_carbon_load_reference("InterfaceLib", name, &reference)) {
            *call = arguments;
            return ROMlib_carbon_invoke_frame(reference.function, call);
        }
    }
    return 1;
}

#define CARBON_PICTURE_UTILITY(name, uses_token)                                             \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                  \
    {                                                                                        \
        return carbon_picture_utility(call, *call, #name, carbon_vector_##name, uses_token); \
    }

CARBON_PICTURE_UTILITY(GetPictInfo, false)
CARBON_PICTURE_UTILITY(GetPixMapInfo, false)
CARBON_PICTURE_UTILITY(NewPictInfo, false)
CARBON_PICTURE_UTILITY(RecordPictInfo, true)
CARBON_PICTURE_UTILITY(RecordPixMapInfo, true)
CARBON_PICTURE_UTILITY(RetrievePictInfo, true)
CARBON_PICTURE_UTILITY(DisposePictInfo, true)

#undef CARBON_PICTURE_UTILITY

static int dispose_carbon_window(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t window = call->words[0];
    if (!carbon_vector_DisposeWindow(call))
        return 0;
    if (window)
        ROMlib_carbon_drag_forget_window(window);
    return 1;
}

static int carbon_DisposeWindow(ROMlib_carbon_ppc_frame* call)
{
    uint32_t owners, status;
    if (!ROMlib_carbon_window_owners(call->words[0], -1, &owners, &status))
        return 0;
    if ((int32_t)status == -5600)
        return dispose_carbon_window(call);
    if (status)
        return ROMlib_carbon_report_failure("Could not release Carbon window owner");
    return owners || dispose_carbon_window(call);
}

static int carbon_window_lifetime(ROMlib_carbon_ppc_frame* call, int change, const char* name, uint32_t offset)
{
    ROMlib_carbon_reference saved;
    if (ROMlib_carbon_probe_reference("CarbonLib", name, &saved) &&
        (saved.code_offset != offset || saved.code_size != 0xb8fb4 || saved.toc_offset != 0x2f78 ||
         saved.toc_size != 0x10f0c))
        return ROMlib_carbon_invoke_frame(saved.function, call);
    uint32_t owners, status;
    if (!ROMlib_carbon_window_owners(call->words[0], change, &owners, &status))
        return 0;
    if (change < 0 && !status && !owners && !dispose_carbon_window(call))
        return 0;
    call->words[0] = change ? status : status ? 0 : owners;
    return 1;
}

static int carbon_GetWindowRetainCount(ROMlib_carbon_ppc_frame* call)
{
    return carbon_window_lifetime(call, 0, "GetWindowRetainCount", 0x13584);
}

static int carbon_RetainWindow(ROMlib_carbon_ppc_frame* call)
{
    return carbon_window_lifetime(call, 1, "RetainWindow", 0x135b8);
}

static int carbon_CloneWindow(ROMlib_carbon_ppc_frame* call)
{
    return carbon_window_lifetime(call, 1, "CloneWindow", 0x13448);
}

static int carbon_ReleaseWindow(ROMlib_carbon_ppc_frame* call)
{
    return carbon_window_lifetime(call, -1, "ReleaseWindow", 0x135dc);
}

static int carbon_GetWindowUnicodeTitle(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_window_unicode_title(window_unicode_get, call);
}

static int carbon_SetWindowUnicodeTitle(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_window_unicode_title(window_unicode_set, call);
}

static int carbon_WindowHasUnicodeTitle(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_window_unicode_title(window_unicode_has, call);
}

static int carbon_SetWTitle(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t window = call->words[0];
    return carbon_vector_SetWTitle(call) && ROMlib_carbon_clear_window_title(window);
}

/* ROMAW exposes one PowerPC processor. MPLibrary reports one installed
   and one scheduled processor even when its nanokernel is unavailable. */
static uint32_t carbon_mp_processor_count(void)
{
    return 1;
}

static int carbon_MPIsFullyInitialized(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_reference_function("CarbonLib", "_MPIsFullyInitialized", &saved))
        return 0;
    if (saved.code_offset != 0x6388 || saved.code_size != 0xb8fb4 || !saved.toc ||
        saved.toc_offset != 0x2f78 || saved.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(saved.function, call);

    const uint32_t toc = US_TO_SYN68K(saved.toc);
    uint8_t* initialized = ROMlib_carbon_guest_memory(toc + 0x6b94, 1, 1);
    if (!initialized)
        return 0;
    if (!*initialized) {
        uint32_t names, status;
        if (!cfp_get(toc - 0x218, &names))
            return 0;
        _Alignas(16) uint32_t connection = 0;
        const uint32_t load[] = {names + 0x46c, TICK("pwpc"), 3, US_TO_SYN68K(&connection), 0};
        if (!cfp_private(&saved, 0xb5568, load, NELEM(load), &status)) /* GetSharedLibrary */
            return 0;
        if (!status) {
            _Alignas(16) uint32_t initialization_entry = 0;
            const uint32_t find[] = {CL(connection), names + 0x477, US_TO_SYN68K(&initialization_entry), 0};
            if (!cfp_private(&saved, 0xb6030, find, NELEM(find), &status)) /* FindSymbol */
                return 0;
            if (!status) {
                uint32_t ready;
                if (!cfp_callback(CL(initialization_entry), NULL, 0, &ready))
                    return 0;
                *initialized = (uint8_t)ready;
                if (ready) {
                    const uint32_t id = CL(connection);
                    if (!cfp_private(&saved, 0x5ebc, &id, 1, NULL))
                        return 0;
                }
            }
        }
    }
    call->words[0] = *initialized;
    return 1;
}

static int carbon_MPLibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_reference_function("CarbonLib", "_MPLibraryVersion", &saved))
        return 0;
    if (saved.code_offset != 0x643c || saved.code_size != 0xb8fb4 || !saved.toc ||
        saved.toc_offset != 0x2f78 || saved.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(saved.function, call);

    const uint32_t toc = US_TO_SYN68K(saved.toc);
    uint32_t entry;
    if (!cfp_get(toc + 0x6c74, &entry))
        return 0;
    /* The initial handler clears the version tuple. A loaded MP library may replace the handler. */
    if (entry != toc + (0x3350 - 0x2f78))
        return ROMlib_carbon_invoke_frame(saved.function, call);

    void* outputs[4];
    for (unsigned i = 0; i < NELEM(outputs); ++i) {
        outputs[i] = call->words[i + 1] ? ROMlib_carbon_try_guest_memory(call->words[i + 1], 4, 1) : NULL;
        if (!outputs[i])
            return ROMlib_carbon_invoke_frame(saved.function, call);
    }
    for (unsigned i = 0; i < NELEM(outputs); ++i)
        memset(outputs[i], 0, 4);
    return 1;
}

static int carbon_MPLibraryIsCompatible(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_reference_function("CarbonLib", "_MPLibraryIsCompatible", &saved))
        return 0;
    if (saved.code_offset != 0x6468 || saved.code_size != 0xb8fb4 || !saved.toc ||
        saved.toc_offset != 0x2f78 || saved.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(saved.function, call);

    const uint32_t toc = US_TO_SYN68K(saved.toc);
    uint32_t entry;
    if (!cfp_get(toc + 0x6c78, &entry))
        return 0;
    if (entry == toc + (0x3358 - 0x2f78)) {
        call->words[0] = 0;
        return 1;
    }

    ROMlib_carbon_reference kernel;
    if (!ROMlib_carbon_probe_reference("MPLibrary", "_MPLibraryIsCompatible", &kernel) ||
        kernel.code_size != 0x7044 || kernel.code_offset != 0x2adc || entry != US_TO_SYN68K(kernel.function))
        return ROMlib_carbon_invoke_frame(saved.function, call);

    /* System 9.2.1 MPLibrary compares the unsigned major and minor values only. */
    const uint32_t major = call->words[1], minor = call->words[2];
    call->words[0] = major < 2 || (major == 2 && minor < 2);
    return 1;
}

static int carbon_NewFeaturesDialog(ROMlib_carbon_ppc_frame* call)
{
    uint32_t items_address, flags;
    if (!call->stack || call->stack > UINT32_MAX - 0x3f ||
        !cfp_get(call->stack + 0x38, &items_address) || !cfp_get(call->stack + 0x3c, &flags))
        return 0;

    if (flags & ~ROMLIB_DIALOG_FEATURE_MASK) {
        ROMlib_carbon_reference ref;
        return ROMlib_carbon_load_reference("AppearanceLib", "NewFeaturesDialog", &ref) &&
               ROMlib_carbon_invoke_frame(ref.function, call);
    }
    const uint32_t* words = call->words;
    Rect* bounds = words[1] ? ROMlib_carbon_try_guest_memory(words[1], sizeof *bounds, 0) : NULL;
    Ptr storage = words[0] ? ROMlib_carbon_try_guest_memory(words[0], sizeof(DialogRecord), 1) : NULL;
    Byte* title = words[2] ? ROMlib_carbon_try_guest_memory(words[2], 1, 0) : NULL;
    Handle items = items_address ? ROMlib_carbon_try_guest_memory(items_address, sizeof *items, 1) : NULL;
    if (!bounds || (words[0] && !storage) || (words[2] && !title) ||
        (items_address && (!items || !STARH(items)))) {
        call->words[0] = 0;
        return 1;
    }
    if (title) {
        title = ROMlib_carbon_try_guest_memory(words[2], title[0] + 1, 0);
        if (!title) {
            call->words[0] = 0;
            return 1;
        }
    }

    // Keep the dialog hidden until its background and optional root are configured.
    const WindowPtr behind = words[5] == UINT32_MAX ? (WindowPtr)-1 :
                             words[5] ? ROMlib_carbon_try_guest_memory(words[5], sizeof(WindowRecord), 0) : NULL;
    if (words[5] && !behind) {
        call->words[0] = 0;
        return 1;
    }
    DialogPtr dialog = ROMlib_new_features_dialog(storage, bounds, title, (uint8_t)words[3], (int16_t)words[4],
                                                  behind, (uint8_t)words[6], (int32_t)words[7], items, flags);
    call->words[0] = dialog ? US_TO_SYN68K(dialog) : 0;
    return 1;
}

static int about_dialog_items(const ROMlib_carbon_reference* ref, uint32_t dialog, uint32_t strings,
                              const uint32_t icons[2], Byte title[256])
{
    const uint32_t default_item[] = {dialog, 1};
    if (!cfp_private(ref, 0xd5a4, default_item, NELEM(default_item), NULL))
        return 0;
    unsigned string_index = 2;
    for (unsigned item = 2; item <= 6; ++item) {
        _Alignas(8) uint32_t control = 0;
        const uint32_t find[] = {dialog, item, US_TO_SYN68K(&control)};
        if (!cfp_private(ref, 0xdafc, find, NELEM(find), NULL))
            return 0;
        if (item == 2 || item == 5) {
            _Alignas(8) uint16_t resource = CW((uint16_t)icons[item == 5]);
            const uint32_t data[] = {CL(control), 0, item == 2 ? TICK("ires") : TICK("tres"),
                                     sizeof resource, US_TO_SYN68K(&resource)};
            if (!cfp_private(ref, 0xc914, data, NELEM(data), NULL))
                return 0;
        }
        else {
            const uint32_t string[] = {US_TO_SYN68K(title), strings, string_index++};
            const uint32_t text[] = {CL(control), US_TO_SYN68K(title)};
            if (!cfp_private(ref, 0xdcac, string, NELEM(string), NULL) ||
                !cfp_private(ref, 0xdcc4, text, NELEM(text), NULL))
                return 0;
        }
    }
    return 1;
}

static int carbon_StandardInternalAboutBox(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_load_reference("MacDialogsLib", "StandardInternalAboutBox", &ref))
        return 0;
    if (ref.code_offset != 0x43cc || ref.code_size != 57448 || !ref.toc || ref.toc_offset)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    _Alignas(8) Byte dialog_template[0x130] = {0}, title[256] = {0};
    uint32_t front, status, floating;
    const uint32_t load[] = {(uint32_t)(int32_t)-20701, US_TO_SYN68K(dialog_template)};
    if (!cfp_private(&ref, 0xc9bc, NULL, 0, &front) || !cfp_private(&ref, 0x8774, load, NELEM(load), &status))
        return 0;
    if ((int16_t)status) {
        call->words[0] = (uint32_t)(int32_t)(int16_t)status;
        return 1;
    }

    const uint32_t flush[] = {0x1ff, 0};
    if (!cfp_private(&ref, 0xd58c, flush, NELEM(flush), NULL) ||
        !cfp_private(&ref, 0xd55c, NULL, 0, &floating))
        return 0;
    if ((uint8_t)floating && !cfp_private(&ref, 0xd574, NULL, 0, NULL))
        return 0;

    const uint32_t strings = (uint32_t)(int32_t)(int16_t)call->words[0];
    const uint32_t string[] = {US_TO_SYN68K(title), strings, 1};
    uint16_t proc;
    memcpy(&proc, dialog_template + 8, sizeof proc);
    uint32_t open[] = {0, US_TO_SYN68K(dialog_template), US_TO_SYN68K(title), 0, (uint32_t)(int32_t)(int16_t)CW(proc),
                       UINT32_MAX, 0, 0, 0, 0, 0, 0, 0, 1, 0};
    const unsigned template_offsets[] = {0x0c, 0x11a, 0x11e, 0x122, 0x126, 0x16, 0x12};
    const unsigned argument_slots[] = {7, 8, 9, 10, 11, 12, 14};
    for (unsigned i = 0; i < NELEM(template_offsets); ++i) {
        uint32_t word;
        memcpy(&word, dialog_template + template_offsets[i], sizeof word);
        open[argument_slots[i]] = CL(word);
    }
    uint32_t dialog = 0;
    int ok = cfp_private(&ref, 0xdcac, string, NELEM(string), NULL) &&
             cfp_private(&ref, 0x9540, open, NELEM(open), &dialog);
    status = dialog ? noErr : memFullErr;
    if (ok && dialog) {
        _Alignas(8) uint32_t port = 0;
        _Alignas(8) Rect origin;
        uint32_t transition[] = {dialog, 1, 1, 0};
        uint16_t position;
        memcpy(&position, dialog_template + 0x12, sizeof position);
        if (front && (CW(position) == 0xb00a || CW(position) == 0x700a)) {
            uint32_t region, size;
            if (cfp_get(front + 0x72, &region)) {
                const Byte* data = cfp_handle_data(region, &size, 0);
                if (data && size >= sizeof origin + 2) {
                    memcpy(&origin, data + 2, sizeof origin);
                    transition[3] = US_TO_SYN68K(&origin);
                }
            }
        }
        const uint32_t saved_port = US_TO_SYN68K(&port);
        ok = about_dialog_items(&ref, dialog, strings, call->words + 1, title) &&
             cfp_private(&ref, 0xdcdc, transition, NELEM(transition), NULL) &&
             cfp_private(&ref, 0xc6ec, &saved_port, 1, NULL);
        const bool port_saved = ok;
        if (ok && cfp_private(&ref, 0xc704, &dialog, 1, NULL)) {
            _Alignas(8) uint16_t hit = 0;
            const uint32_t modal[] = {call->words[3], US_TO_SYN68K(&hit)};
            do {
                ok = cfp_private(&ref, 0xd6ac, modal, NELEM(modal), NULL);
            } while (ok && CW(hit) != 1);
            transition[2] = 2;
            ok = cfp_private(&ref, 0xdcdc, transition, NELEM(transition), NULL) && ok;
        }
        else
            ok = 0;
        ok = cfp_private(&ref, 0xd6c4, &dialog, 1, NULL) && ok;
        if (port_saved) {
            const uint32_t restored = CL(port);
            ok = cfp_private(&ref, 0xc704, &restored, 1, NULL) && ok;
        }
    }
    if ((uint8_t)floating)
        ok = cfp_private(&ref, 0xd6dc, NULL, 0, NULL) && ok;
    call->words[0] = status;
    return ok;
}

static int carbon_InstallExceptionHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (ROMlib_carbon_install_exception_handler(call))
        return 1;
    return ROMlib_carbon_load_reference("InterfaceLib", "InstallExceptionHandler", &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static int carbon_speech_with_fallback(ROMlib_carbon_ppc_frame* call, const char* name, ROMlib_carbon_frame_entry invoke)
{
    ROMlib_carbon_ppc_frame original_call = *call;
    if (!invoke(call))
        return 0;
    const int16_t status = (int16_t)call->words[0];
    if (status != -248 && status != -3000)
        return 1;
    /* An installed guest SpeechDispatch patch owns its result. The saved
       library can still handle voices the stock host dispatcher cannot. */
    uint32_t vector;
    ROMlib_carbon_reference original;
    if (cfp_get(0x0e00, &vector) && vector == (uint32_t)(uintptr_t)toolstuff[0].orig &&
        ROMlib_carbon_load_reference("SpeechLib", name, &original)) {
        *call = original_call;
        return ROMlib_carbon_invoke_frame(original.function, call);
    }
    return 1;
}

static int carbon_TextToPhonemes(ROMlib_carbon_ppc_frame* call)
{
    return carbon_speech_with_fallback(call, "TextToPhonemes", carbon_vector_TextToPhonemes);
}

static int carbon_UseDictionary(ROMlib_carbon_ppc_frame* call)
{
    return carbon_speech_with_fallback(call, "UseDictionary", carbon_vector_UseDictionary);
}

static int carbon_DTInstall(ROMlib_carbon_ppc_frame* call)
{
    if (ROMlib_carbon_install_deferred_task(call))
        return 1;
    ROMlib_carbon_reference ref;
    return ROMlib_carbon_load_reference("InterfaceLib", "DTInstall", &ref) &&
           ROMlib_carbon_invoke_frame(ref.function, call);
}

static int carbon_PopupButtonCDEF(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_load_reference("CarbonLib", "PopupButtonCDEF", &ref))
        return 0;
    if (ref.code_offset != 0x39630 || ref.code_size != 0xb8fb4 || !ref.toc ||
        ref.toc_offset != 0x2f78 || ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const int16_t variant = call->words[0], message = call->words[2];
    if (message == 19 || message == 27) {
        call->words[0] = message == 27 ? TICK(" ok ") : variant & 16 ? 0x2240 : 0x2260;
        return 1;
    }

    const uint32_t address = call->words[1];
    ControlHandle control = address ? ROMlib_carbon_try_guest_memory(address, sizeof *control, 0) : NULL;
    if (!control || !STARH(control)) {
        call->words[0] = paramErr;
        return 1;
    }
    Handle definition = CTL_DEFPROC(control);
    if (!definition || (ctlfuncp)STARH(definition) != P_cdef1008)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    switch (message) {
    case initCntl:
    case drawCntl:
    case calcCRgns:
    case calcCntlRgn:
    case dispCntl:
        call->words[0] = C_cdef1008(variant, control, message, call->words[3]);
        return 1;
    case testCntl: {
        popup_data_handle data = (popup_data_handle)CTL_DATA(control);
        MenuHandle menu = data && STARH(data) ? POPUP_MENU(data) : NULL;
        call->words[0] = menu && CountMItems(menu) && C_cdef1008(variant, control, message, call->words[3]);
        return 1;
    }
    default:
        return ROMlib_carbon_invoke_frame(ref.function, call);
    }
}

static int carbon_ShrinkToFitEditFieldCDEF(ROMlib_carbon_ppc_frame* call)
{
    const int16_t message = call->words[2];
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_load_reference("CarbonLib", "ShrinkToFitEditFieldCDEF", &ref))
        return 0;
    if (ref.code_offset != 0x36b1c || ref.code_size != 0xb8fb4 || !ref.toc ||
        ref.toc_offset != 0x2f78 || ref.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    if (message == 19) {
        call->words[0] = 0x1037c;
        return 1;
    }

    uint32_t worker;
    bool returns_result = false;
    switch (message) {
    case 0: worker = 0x3561c; break;
    case 3: worker = 0x358b4; break;
    case 4: worker = 0x35b34; break;
    case 14: worker = 0x36a08; returns_result = true; break;
    case 16: worker = 0x361e8; returns_result = true; break;
    case 20: worker = 0x366bc; returns_result = true; break;
    case 21: worker = 0x363cc; returns_result = true; break;
    default: return ROMlib_carbon_invoke_frame(ref.function, call);
    }

    const uint32_t control = call->words[1];
    uint32_t record, private_handle;
    if (!control || !cfp_get(control, &record) || !record || record > UINT32_MAX - 0x1c ||
        !cfp_get(record + 0x1c, &private_handle)) {
        call->words[0] = paramErr;
        return 1;
    }
    if (message != 3 && !private_handle)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    // The private workers share the control handle, message, parameter and private data handle.
    _Alignas(16) uint32_t context[5] = {CL(control), CL((uint32_t)(uint16_t)message << 16),
                                       CL(call->words[3]), CL(private_handle), 0};
    const uint32_t args[] = {US_TO_SYN68K(context), (uint32_t)(int32_t)(int16_t)call->words[0]};
    uint32_t result;
    if ((message != 3 && !cfp_private(&ref, 0x3516c, args, 1, NULL)) ||
        !cfp_private(&ref, worker, args, message == 3 ? 2 : 1, &result))
        return 0;
    call->words[0] = returns_result ? result : 0;
    return 1;
}

static int carbon_StandardGlyphs(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t stream = call->words[0], size = call->words[1];
    const Byte* header = size >= 0x34 ? ROMlib_carbon_try_guest_memory(stream, size, 0) : NULL;
    if (!stream || !header) {
        call->words[0] = paramErr;
        return 1;
    }

    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_load_reference("QuickDrawText", "StandardGlyphs", &ref) &&
        !ROMlib_carbon_load_reference("FontManager", "StandardGlyphs", &ref))
        return 0;
    if (ref.code_offset != 0x2aacc || ref.code_size != 182992 || !ref.toc || ref.toc_offset != 0x878)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t toc = US_TO_SYN68K(ref.toc);
    uint32_t scratch_slot, client, scratch;
    if (!cfp_get(toc - 0x30, &scratch_slot) || !cfp_get(toc - 0x2c, &client) || !cfp_get(scratch_slot, &scratch))
        return 0;
    if (!scratch) {
        const uint32_t initialize[] = {client, toc + 0x1c98, TICK("UIS ")};
        const uint32_t allocate[] = {client, 0};
        if (!cfp_private(&ref, 0x2bea4, initialize, NELEM(initialize), NULL) ||
            !cfp_private(&ref, 0x2bebc, allocate, NELEM(allocate), &scratch) || !cfp_write(scratch_slot, scratch))
            return 0;
        if (!scratch) {
            call->words[0] = -108;
            return 1;
        }
    }

    // ATSStreaming fills in the glyph records and releases its allocations through this record.
    _Alignas(16) uint32_t glyphs[21] = {[2] = CLC(0x1c), [5] = CLC(0x20000)};
    _Alignas(8) Byte origin[8];
    memcpy(origin, header + 0x14, sizeof origin);
    uint32_t mode;
    memcpy(&mode, header + 0x30, sizeof mode);
    const uint32_t glyph_address = US_TO_SYN68K(glyphs);
    const uint32_t unpack[] = {stream, scratch, 0, glyph_address};
    uint32_t status;
    int handled = cfp_private(&ref, 0x2bed4, unpack, NELEM(unpack), &status);
    if (handled && !status) {
        const uint32_t render[] = {glyph_address, 0, CL(glyphs[0]), CL(mode), US_TO_SYN68K(origin)};
        handled = cfp_private(&ref, 0x26c18, render, NELEM(render), &status);
    }
    const int freed = cfp_private(&ref, 0x2beec, &glyph_address, 1, NULL);
    if (handled && freed)
        call->words[0] = status;
    return handled && freed;
}

static uint32_t carbon_GZSaveHnd(void)
{
    return cfp_read(0x328);
}

static int16_t carbon_GetDefFontSize(void)
{
    const int16_t size = ROMlib_carbon_LMGetSysFontSize();
    return size ? size : 12;
}

static uint32_t carbon_SetA5(uint32_t value)
{
    const uint32_t previous = EM_A5;
    EM_A5 = value;
    return previous;
}

static uint32_t carbon_SetCurrentA5(void)
{
    return carbon_SetA5(CL((uint32_t)(uintptr_t)CurrentA5));
}

static int carbon_InsertOverrideFile(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = ROMlib_insert_override_file((int16)call->words[0], (int16)call->words[1]);
    return 1;
}

static int carbon_InsertSystemOverrideFile(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = ROMlib_insert_override_file((int16)call->words[0], CW(SysMap));
    return 1;
}

static int carbon_MPDataToCode(ROMlib_carbon_ppc_frame* call)
{
    return ROMlib_carbon_call_romaw_service("MakeDataExecutable", call);
}

#define CARBON_PRINT(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_entries.h"
#undef CARBON_PRINT
#define CARBON_PRINT_SESSION(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_session_entries.h"
#undef CARBON_PRINT_SESSION
#define CARBON_PRINT_DIALOG(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_dialog_entries.h"
#undef CARBON_PRINT_DIALOG
#define CARBON_PRINT_STAGED_DIALOG(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_staged_dialog_entries.h"
#undef CARBON_PRINT_STAGED_DIALOG
#define CARBON_PRINT_PRINTER(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#define CARBON_PRINT_DEFAULT_PRINTER(name, ...) CARBON_PRINT_PRINTER(name)
#include "printing_printer_entries.h"
#undef CARBON_PRINT_DEFAULT_PRINTER
#undef CARBON_PRINT_PRINTER
#define CARBON_PRINT_LEGACY(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_legacy_entries.h"
#undef CARBON_PRINT_LEGACY
#define CARBON_PRINT_VALUE(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#include "printing_value_entries.h"
#undef CARBON_PRINT_VALUE
#define CARBON_PRINT_LIFECYCLE(name, ...) int ROMlib_carbon_##name(ROMlib_carbon_ppc_frame* call);
#define CARBON_PRINT_FORMAT(name, ...) CARBON_PRINT_LIFECYCLE(name)
#include "printing_lifecycle_entries.h"
#undef CARBON_PRINT_FORMAT
#undef CARBON_PRINT_LIFECYCLE
int ROMlib_carbon_PMBegin(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMEnd(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMCreateSession(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMBeginDocument(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMEndDocument(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMBeginPage(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMEndPage(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMSessionSetPSInjectionData(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMDebugAssert(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMDebugComment(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMDebugBreak(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMLogInit(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMLogAdd(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMDebugWriteCFDataToFile(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_KeyIsInternal(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMGetGrafPtr(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMIsPostScriptDriver(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMSessionMakeOldPrintRecord(ROMlib_carbon_ppc_frame* call);
int ROMlib_carbon_PMSessionConvertOldPrintRecord(ROMlib_carbon_ppc_frame* call);

#define PTR1(result) ((result) | (UINT64_C(5) << 3))
#define PTR2(result) (PTR1(result) | (UINT64_C(5) << 6))

#define CARBON_DATA(name, index, library, high, low) {name, library, index, {high, low}, ROMLIB_CARBON_DATA_WORDS, 0}
#define CARBON_CALLBACK_DATA(name, index, library, kind, reference_data_offset) \
    {name, library, index, {0, 0}, kind, reference_data_offset}

#define CARBON_SYSTEM_ALLOCATOR_DATA(name, index, library, reference_data_offset) \
    {name, library, index, {0, 0}, ROMLIB_CARBON_DATA_SYSTEM_ALLOCATOR, reference_data_offset}
#define CARBON_CF_SINGLETON(name, index, slot) \
    {name, "CoreFoundationLib", index, {0, 0}, ROMLIB_CARBON_DATA_CF_SHARED, slot},

#define CARBON_LOCAL_DATA(name, offset, kind) {name, "CarbonLib", offset, {0, 0}, kind, offset}

static const ROMlib_carbon_data_export data_exports[] = {
    CARBON_LOCAL_DATA("pmLogControls", 0xe910, ROMLIB_CARBON_DATA_PM_LOG_CONTROLS),
    CARBON_LOCAL_DATA("_rttivtbl__7PMMutex", 0xe940, ROMLIB_CARBON_DATA_PM_MUTEX_TABLE),
    CARBON_SYSTEM_ALLOCATOR_DATA("kCFAllocatorSystemDefault", 0x15d, "CoreFoundationLib", 0x3164),
    CARBON_DATA("kCFAbsoluteTimeIntervalSince1970", 0xc9, "CoreFoundationLib", 0x41cd27e4, 0x40000000),
    CARBON_DATA("kCFAbsoluteTimeIntervalSince1904", 0x12d, "CoreFoundationLib", 0x41e6ceaf, 0x20000000),
    CARBON_DATA("pi", 0x835, "MathLib", 0x400921fb, 0x54442d18),
    CARBON_DATA("_FE_DFL_ENV", 0x8a8, "MathLib", 0x00000000, 0x00000000),
    CARBON_CALLBACK_DATA("kCFTypeArrayCallBacks", 0xe3, "CoreFoundationLib", ROMLIB_CARBON_DATA_TYPE_CALLBACKS, 0x3234),
    CARBON_CALLBACK_DATA("kCFTypeDictionaryValueCallBacks", 0x118, "CoreFoundationLib",
                         ROMLIB_CARBON_DATA_TYPE_CALLBACKS, 0x33f0),
    CARBON_CALLBACK_DATA("kCFTypeDictionaryKeyCallBacks", 0x156, "CoreFoundationLib",
                         ROMLIB_CARBON_DATA_TYPE_HASH_CALLBACKS, 0x33c0),
    CARBON_CALLBACK_DATA("kCFTypeSetCallBacks", 0xbb, "CoreFoundationLib", ROMLIB_CARBON_DATA_TYPE_HASH_CALLBACKS,
                         0x3318),
    CARBON_CALLBACK_DATA("kCFTypeBagCallBacks", 0x1de, "CoreFoundationLib", ROMLIB_CARBON_DATA_TYPE_HASH_CALLBACKS,
                         0x336c),
    CARBON_CALLBACK_DATA("kCFCopyStringDictionaryKeyCallBacks", 0x151, "CoreFoundationLib",
                         ROMLIB_CARBON_DATA_STRING_HASH_CALLBACKS, 0x33d8),
    CARBON_CALLBACK_DATA("kCFCopyStringSetCallBacks", 0x1c4, "CoreFoundationLib",
                         ROMLIB_CARBON_DATA_STRING_HASH_CALLBACKS, 0x3330),
    CARBON_CALLBACK_DATA("kCFCopyStringBagCallBacks", 0x50, "CoreFoundationLib",
                         ROMLIB_CARBON_DATA_STRING_HASH_CALLBACKS, 0x3384),
    CARBON_CF_SINGLETON("kCFAllocatorDefault", 0xd6, 0x3160) CARBON_CF_SINGLETON("kCFAllocatorMalloc", 0x39, 0x3168)
        CARBON_CF_SINGLETON("kCFAllocatorNull", 0x14c, 0x316c) CARBON_CF_SINGLETON(
            "kCFAllocatorUseContext", 0x104, 0x3170) CARBON_CF_SINGLETON("kCFBooleanTrue", 0x133, 0x356c)
            CARBON_CF_SINGLETON("kCFBooleanFalse", 0x188, 0x3570) CARBON_CF_SINGLETON("kCFNumberNaN", 0x78, 0x3598)
                CARBON_CF_SINGLETON("kCFNumberNegativeInfinity", 0x141, 0x359c)
                    CARBON_CF_SINGLETON("kCFNumberPositiveInfinity", 0x93, 0x35a0)
#define CARBON_CF_KEY(name, index, slot, literal) CARBON_CF_SINGLETON(name, index, slot)
#define CARBON_CF_KEY_ALIAS(name, index, slot, target) CARBON_CF_KEY(name, index, slot, "")
#define CARBON_CF_LOCAL_KEY(slot, literal)
#include "cf_key_entries.h"
#undef CARBON_CF_KEY
#undef CARBON_CF_KEY_ALIAS
#undef CARBON_CF_LOCAL_KEY
};

#undef CARBON_DATA
#undef CARBON_CALLBACK_DATA
#undef CARBON_SYSTEM_ALLOCATOR_DATA
#undef CARBON_CF_SINGLETON

const ROMlib_carbon_data_export* ROMlib_carbon_data_exports(size_t* count)
{
    if (count)
        *count = sizeof data_exports / sizeof *data_exports;
    return data_exports;
}

static void* cf_collection_retain(uint32_t allocator, void* value)
{
    (void)allocator;
    return ROMlib_carbon_cf_retain(value);
}

static void cf_collection_release(uint32_t allocator, void* value)
{
    (void)allocator;
    ROMlib_carbon_cf_release(value);
}

const ROMlib_carbon_export* ROMlib_carbon_cf_collection_callbacks(void)
{
    static const ROMlib_carbon_export callbacks[ROMLIB_CARBON_CF_CALLBACK_COUNT] = {
        [ROMLIB_CARBON_CF_RETAIN] =
            {
                .name = "retain",
                .function = cf_collection_retain,
                .signature = 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6),
            },
        [ROMLIB_CARBON_CF_RELEASE] =
            {
                .name = "release",
                .function = cf_collection_release,
                .signature = (UINT64_C(5) << 3) | (UINT64_C(4) << 6),
            },
        [ROMLIB_CARBON_CF_DESCRIBE] =
            {
                .name = "describe",
                .function = ROMlib_cfvalue_description,
                .signature = 4 | (UINT64_C(4) << 3),
            },
        [ROMLIB_CARBON_CF_EQUAL] =
            {
                .name = "equal",
                .function = ROMlib_cfvalue_equal,
                .signature = 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
            },
        [ROMLIB_CARBON_CF_HASH] =
            {
                .name = "hash",
                .function = ROMlib_cfvalue_hash,
                .signature = 4 | (UINT64_C(4) << 3),
            },
        [ROMLIB_CARBON_CF_COPY_STRING] =
            {
                .name = "copyString",
                .function = ROMlib_carbon_cf_string_copy,
                .signature = 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6),
            },
    };
    return callbacks;
}

static int carbon_CreateCustomList(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    uint32_t horizontal_scroll, output_address;
    if (!ROMlib_carbon_frame_word(call, 8, &horizontal_scroll) || !ROMlib_carbon_frame_word(call, 9, &output_address))
        return 0;
    if (!args[0] || !args[1] || !args[3] || !output_address) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference saved;
    if (!ROMlib_carbon_reference_function("CarbonLib", "CreateCustomList", &saved))
        return 0;
    if (saved.code_offset != 0x60118 || saved.code_size != 0xb8fb4 || !saved.toc ||
        saved.toc_offset != 0x2f78 || saved.toc_size != 0x10f0c)
        return ROMlib_carbon_invoke_frame(saved.function, call);

    uint32_t kind;
    if (!cfp_get(args[3], &kind) || !cfp_write(output_address, 0))
        return 0;
    uint32_t definition;
    switch (kind) {
    case 0: {
        uint32_t callback;
        if (!cfp_get(args[3] + 4, &callback))
            return 0;
        if (!callback) {
            call->words[0] = (uint32_t)paramErr;
            return 1;
        }
        const uint32_t registration[] = {callback, 0, 0};
        if (!cfp_private(&saved, 0x55f14, registration, NELEM(registration), NULL))
            return 0;
        definition = 127;
        break;
    }
    case 1:
        definition = 0;
        break;
    case 2:
        definition = 19;
        break;
    default:
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    const uint32_t create[] = {
        args[0], args[1], args[2], definition, args[4], (uint8_t)args[5], (uint8_t)args[6],
        (uint8_t)args[7], (uint8_t)horizontal_scroll
    };
    uint32_t list;
    if (!cfp_private(&saved, 0xb6528, create, NELEM(create), &list) || !cfp_write(output_address, list))
        return 0;
    call->words[0] = list ? noErr : (uint32_t)memFullErr;
    return 1;
}

static int carbon_GetFinderAddress(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t output = call->words[0];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 8, 1)) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    _Alignas(16) uint32_t serial[2] = {0};
    _Alignas(16) uint32_t info[15] = {0};
    const uint32_t serial_address = US_TO_SYN68K(serial);
    const uint32_t info_address = US_TO_SYN68K(info);
    for (;;) {
        ROMlib_carbon_ppc_frame process = {.words = {serial_address}, .stack = call->stack};
        if (!carbon_vector_GetNextProcess(&process))
            return 0;
        if ((int32_t)process.words[0]) {
            call->words[0] = process.words[0];
            return 1;
        }
        memset(info, 0, sizeof info);
        info[0] = CL(sizeof info);
        process.words[0] = serial_address;
        process.words[1] = info_address;
        if (!carbon_vector_GetProcessInformation(&process))
            return 0;
        if (!(int32_t)process.words[0] && CL(info[5]) == TICK("MACS")) {
            call->words[0] = TICK("psn ");
            call->words[1] = serial_address;
            call->words[2] = sizeof serial;
            call->words[3] = output;
            return carbon_vector_AECreateDesc(call);
        }
    }
}

static int nib_profile(const ROMlib_carbon_reference* ref, uint32_t offset)
{
    return ref->code_offset == offset && ref->code_size == 0xb8fb4 && ref->toc && ref->toc_offset == 0x2f78 &&
           ref->toc_size == 0x10f0c;
}

static int carbon_CreateNibReferenceWithCFBundle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "CreateNibReferenceWithCFBundle", &ref))
        return 0;
    if (!nib_profile(&ref, 0xa1130))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!call->words[0] || !call->words[1]) {
        call->words[0] = (uint32_t)-10960; /* kIBNibNotFound */
        return 1;
    }
    uint32_t strings, extension, url;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0x58, &strings))
        return 0;
    const uint32_t extension_text = strings + 12;
    if (!cfp_private(&ref, 0xb6228, &extension_text, 1, &extension)) /* __CFStringMakeConstantString */
        return 0;
    const uint32_t resource[] = {call->words[0], call->words[1], extension, 0};
    if (!cfp_call("CFBundleCopyResourceURL", resource, NELEM(resource), &url))
        return 0;
    if (!url) {
        call->words[0] = (uint32_t)-10960; /* kIBNibNotFound */
        return 1;
    }
    const uint32_t create[] = {url, call->words[2], 0};
    uint32_t status;
    const int created = cfp_private(&ref, 0xb5100, create, NELEM(create), &status);
    if (!cfp_call("CFRelease", &url, 1, NULL) || !created)
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_CreateNibReference(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "CreateNibReference", &ref))
        return 0;
    if (!nib_profile(&ref, 0xa11ec))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    uint32_t bundle;
    if (!cfp_call("CFBundleGetMainBundle", NULL, 0, &bundle))
        return 0;
    call->words[2] = call->words[1];
    call->words[1] = call->words[0];
    call->words[0] = bundle;
    return carbon_CreateNibReferenceWithCFBundle(call);
}

static int carbon_DisposeNibReference(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t nib = call->words[0];
    if (!nib)
        return 1;
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "DisposeNibReference", &ref))
        return 0;
    if (!nib_profile(&ref, 0xa1238))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32_t url, archive, destructor = 0;
    if (!cfp_get(nib, &url) || !cfp_get(nib + 4, &archive))
        return 0;
    if (archive) {
        uint32_t methods;
        if (!cfp_get(archive, &methods) || !cfp_get(methods + 8, &destructor))
            return 0;
    }
    if (url && !cfp_call("CFRelease", &url, 1, NULL))
        return 0;
    const int disposed = !archive || cfp_callback(destructor, &archive, 1, NULL);
    return cfp_private(&ref, 0x9b768, &nib, 1, NULL) && disposed;
}

static int nib_create_object(ROMlib_carbon_ppc_frame* call, bool menu)
{
    const char* name = menu ? "CreateMenuFromNib" : "CreateWindowFromNib";
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!nib_profile(&ref, menu ? 0xa19b4 : 0xa1654))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const uint32_t nib = call->words[0], output = call->words[2];
    if (!output) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }
    if (!cfp_write(output, 0))
        return 0;
    if (!nib) {
        call->words[0] = (uint32_t)paramErr;
        return 1;
    }

    uint32_t status, archive;
    if (!cfp_private(&ref, 0xa129c, &nib, 1, &status) || !cfp_get(nib + 4, &archive))
        return 0;
    if (archive) {
        const uint32_t lookup[] = {archive, call->words[1]};
        uint32_t object;
        if (!cfp_private(&ref, 0x9fa18, lookup, NELEM(lookup), &object))
            return 0;
        if (!object) {
            status = (uint32_t)-10962;
        }
        else {
            uint32_t methods, query, kind;
            if (!cfp_get(object, &methods) || !cfp_get(methods + 16, &query) ||
                !cfp_callback(query, &object, 1, &kind))
                return 0;
            if (kind != (uint32_t)menu) {
                status = (uint32_t)-10961;
            }
            else {
                uint32_t created;
                if (!cfp_private(&ref, menu ? 0x9eee0 : 0xa2a24, &object, 1, &created) ||
                    !cfp_write(output, created))
                    return 0;
            }
        }
    }
    call->words[0] = status;
    return 1;
}

static int carbon_CreateWindowFromNib(ROMlib_carbon_ppc_frame* call)
{
    return nib_create_object(call, false);
}

static int carbon_CreateMenuFromNib(ROMlib_carbon_ppc_frame* call)
{
    return nib_create_object(call, true);
}

static int nib_menu_bar(ROMlib_carbon_ppc_frame* call, bool install)
{
    const char* name = install ? "SetMenuBarFromNib" : "CreateMenuBarFromNib";
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!nib_profile(&ref, install ? 0xa1718 : 0xa1848))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t nib = call->words[0], output = call->words[2];
    if (!install && output && !cfp_write(output, 0))
        return 0;
    uint32_t status = (uint32_t)paramErr;
    if (!nib || (!install && !output)) {
        call->words[0] = status;
        return 1;
    }
    uint32_t archive;
    if (!cfp_private(&ref, 0xa129c, &nib, 1, &status) || !cfp_get(nib + 4, &archive))
        return 0;
    call->words[0] = status;
    if (!archive)
        return 1;
    const uint32_t lookup[] = {archive, call->words[1]};
    uint32_t object;
    if (!cfp_private(&ref, 0x9fa18, lookup, NELEM(lookup), &object))
        return 0;
    if (!object) {
        call->words[0] = (uint32_t)-10962;
        return 1;
    }
    uint32_t methods, query, kind;
    if (!cfp_get(object, &methods) || !cfp_get(methods + 16, &query) || !cfp_callback(query, &object, 1, &kind))
        return 0;
    if (kind != 1) {
        call->words[0] = (uint32_t)-10961;
        return 1;
    }

    uint32_t previous = 0, count;
    if (!install && !cfp_private(&ref, 0xb2598, NULL, 0, &previous))
        return 0;
    int ok = cfp_private(&ref, 0xb25f8, NULL, 0, NULL) &&
             cfp_private(&ref, 0x9f0e0, &object, 1, &count);
    for (int32_t index = 0; ok && index < (int32_t)count; ++index) {
        const uint32_t child[] = {object, (uint32_t)index};
        uint32_t item, definition, menu = 0;
        ok = cfp_private(&ref, 0x9f0a4, child, NELEM(child), &item) && cfp_get(item + 20, &definition);
        if (ok && definition)
            ok = cfp_private(&ref, 0x9eee0, &definition, 1, &menu);
        if (ok && menu) {
            const uint32_t insert[] = {menu, 0};
            ok = cfp_private(&ref, 0xb25c8, insert, NELEM(insert), NULL) &&
                 cfp_private(&ref, 0xb37f8, &menu, 1, NULL);
        }
    }
    if (install)
        return ok && cfp_private(&ref, 0xb2580, NULL, 0, NULL);

    uint32_t bar;
    if (ok)
        ok = cfp_private(&ref, 0xb2598, NULL, 0, &bar) && cfp_write(output, bar);
    if (previous) {
        if (!cfp_private(&ref, 0xb25b0, &previous, 1, NULL))
            ok = 0;
        if (!cfp_private(&ref, 0xb31f8, &previous, 1, NULL))
            ok = 0;
    }
    return ok;
}

static int carbon_CreateMenuBarFromNib(ROMlib_carbon_ppc_frame* call)
{
    return nib_menu_bar(call, false);
}

static int carbon_SetMenuBarFromNib(ROMlib_carbon_ppc_frame* call)
{
    return nib_menu_bar(call, true);
}

static const ROMlib_carbon_export exports[] = {
    {"BringProcessWindowsToFront", carbon_reference_BringProcessWindowsToFront, ROMLIB_CARBON_PPC_FRAME, 0xac3, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"CreateThemeDrawingContextForPort", carbon_reference_CreateThemeDrawingContextForPort, ROMLIB_CARBON_PPC_FRAME, 0x540b4, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"DisableWindowBuffering", carbon_reference_DisableWindowBuffering, ROMLIB_CARBON_PPC_FRAME, 0xada, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"DisposeThemeDrawingContext", carbon_reference_DisposeThemeDrawingContext, ROMLIB_CARBON_PPC_FRAME, 0x540bc, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"EnableWindowBuffering", carbon_reference_EnableWindowBuffering, ROMLIB_CARBON_PPC_FRAME, 0xacf, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"GetWindowTransform", carbon_reference_GetWindowTransform, ROMLIB_CARBON_PPC_FRAME, 0x1456c, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"HMSetDialogHelpFromBalloonRsrc", carbon_reference_HMSetDialogHelpFromBalloonRsrc, ROMLIB_CARBON_PPC_FRAME, 0x62d70, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"HMSetMenuHelpFromBalloonRsrc", carbon_reference_HMSetMenuHelpFromBalloonRsrc, ROMLIB_CARBON_PPC_FRAME, 0x62d48, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"HideProcessWindows", carbon_reference_HideProcessWindows, ROMLIB_CARBON_PPC_FRAME, 0xac5, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"IsWindowBufferingEnabled", carbon_reference_IsWindowBufferingEnabled, ROMLIB_CARBON_PPC_FRAME, 0xaf9, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMPrepareAppKitPageSetupDialog", carbon_reference_PMPrepareAppKitPageSetupDialog, ROMLIB_CARBON_PPC_FRAME, 0x9541c, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMPrepareAppKitPrintDialog", carbon_reference_PMPrepareAppKitPrintDialog, ROMLIB_CARBON_PPC_FRAME, 0x95424, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMSessionCreatePrinterList", carbon_reference_PMSessionCreatePrinterList, ROMLIB_CARBON_PPC_FRAME, 0x93f34, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMSessionSetCurrentPrinter", carbon_reference_PMSessionSetCurrentPrinter, ROMLIB_CARBON_PPC_FRAME, 0x93f3c, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMSessionUseSheets", carbon_reference_PMSessionUseSheets, ROMLIB_CARBON_PPC_FRAME, 0x946b0, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"PMThreadGetID", carbon_reference_PMThreadGetID, ROMLIB_CARBON_PPC_FRAME, 0x9731c, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"SetThemeSoundVolume", carbon_reference_SetThemeSoundVolume, ROMLIB_CARBON_PPC_FRAME, 0xa8a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"SetWindowTransform", carbon_reference_SetWindowTransform, ROMLIB_CARBON_PPC_FRAME, 0x14564, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"ShowProcessWindows", carbon_reference_ShowProcessWindows, ROMLIB_CARBON_PPC_FRAME, 0xad7, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"TSMSetInlineInputRegion", carbon_reference_TSMSetInlineInputRegion, ROMLIB_CARBON_PPC_FRAME, 0x681e0, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"UpdateOldTicket", carbon_reference_UpdateOldTicket, ROMLIB_CARBON_PPC_FRAME, 0x7f4dc, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"_EraseMenuBackground", carbon_reference__EraseMenuBackground, ROMLIB_CARBON_PPC_FRAME, 0x70ed8, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"MPAllocate", carbon_MPAllocate, ROMLIB_CARBON_PPC_FRAME, 0x5c60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPAllocateAligned", carbon_MPAllocateAligned, ROMLIB_CARBON_PPC_FRAME, 0x54a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPFree", carbon_MPFree, ROMLIB_CARBON_PPC_FRAME, 0x54d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPGetAllocatedBlockSize", carbon_MPGetAllocatedBlockSize, ROMLIB_CARBON_PPC_FRAME, 0x54fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LSGetApplicationForInfo", carbon_LSGetApplicationForInfo, ROMLIB_CARBON_PPC_FRAME, 0xffffffff, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_EXTENSION},
    {"GetControl32BitValue", carbon_GetControl32BitValue, ROMLIB_CARBON_PPC_FRAME, 0x377, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterEventHotKey", carbon_RegisterEventHotKey, ROMLIB_CARBON_PPC_FRAME, 0x402a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnregisterEventHotKey", carbon_UnregisterEventHotKey, ROMLIB_CARBON_PPC_FRAME, 0x4046c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterToolboxObjectClass", carbon_RegisterToolboxObjectClass, ROMLIB_CARBON_PPC_FRAME, 0x4f834, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UnregisterToolboxObjectClass", carbon_UnregisterToolboxObjectClass, ROMLIB_CARBON_PPC_FRAME, 0x4fa88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ConvertBundlePreLocator", carbon_ConvertBundlePreLocator, ROMLIB_CARBON_PPC_FRAME, 0x613e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RegisterControlDefinition", carbon_RegisterControlDefinition, ROMLIB_CARBON_PPC_FRAME, 0x6c1d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterSystemControlDefinition", carbon_RegisterSystemControlDefinition, ROMLIB_CARBON_PPC_FRAME, 0x6c2a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateCustomControl", carbon_CreateCustomControl, ROMLIB_CARBON_PPC_FRAME, 0x69598, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetControlSupervisor", carbon_SetControlSupervisor, ROMLIB_CARBON_PPC_FRAME, 0x227, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlClick", carbon_vector_HandleControlClick, ROMLIB_CARBON_PPC_FRAME, 0x264, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlKey", carbon_vector_HandleControlKey, ROMLIB_CARBON_PPC_FRAME, 0x24c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDisclosureTriangleLastValue", carbon_SetDisclosureTriangleLastValue, ROMLIB_CARBON_PPC_FRAME, 0x260,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetTabEnabled", carbon_SetTabEnabled, ROMLIB_CARBON_PPC_FRAME, 0x23c, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetTabContentRect", carbon_GetTabContentRect, ROMLIB_CARBON_PPC_FRAME, 0x269, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetBevelButtonMenuHandle", carbon_GetBevelButtonMenuHandle, ROMLIB_CARBON_PPC_FRAME, 0x26a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateListBoxControl", carbon_CreateListBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6b984, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateTabsControl", carbon_CreateTabsControl, ROMLIB_CARBON_PPC_FRAME, 0x6ac2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateEditTextControl", carbon_CreateEditTextControl, ROMLIB_CARBON_PPC_FRAME, 0x6b4b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateStaticTextControl", carbon_CreateStaticTextControl, ROMLIB_CARBON_PPC_FRAME, 0x6b5d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateDisclosureTriangleControl", carbon_CreateDisclosureTriangleControl, ROMLIB_CARBON_PPC_FRAME, 0x6a8a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateCheckGroupBoxControl", carbon_CreateCheckGroupBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6af58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateBevelButtonControl", carbon_CreateBevelButtonControl, ROMLIB_CARBON_PPC_FRAME, 0x6a668, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePopupGroupBoxControl", carbon_CreatePopupGroupBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6b058, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePushButtonWithIconControl", carbon_CreatePushButtonWithIconControl, ROMLIB_CARBON_PPC_FRAME, 0x6bb9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePopupButtonControl", carbon_CreatePopupButtonControl, ROMLIB_CARBON_PPC_FRAME, 0x6bf7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePictureControl", carbon_CreatePictureControl, ROMLIB_CARBON_PPC_FRAME, 0x6b6d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateIconControl", carbon_CreateIconControl, ROMLIB_CARBON_PPC_FRAME, 0x6b7f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateProgressBarControl", carbon_CreateProgressBarControl, ROMLIB_CARBON_PPC_FRAME, 0x6a9b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateLittleArrowsControl", carbon_CreateLittleArrowsControl, ROMLIB_CARBON_PPC_FRAME, 0x6aaa8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateSliderControl", carbon_CreateSliderControl, ROMLIB_CARBON_PPC_FRAME, 0x6a764, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateScrollBarControl", carbon_CreateScrollBarControl, ROMLIB_CARBON_PPC_FRAME, 0x6be54, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateImageWellControl", carbon_CreateImageWellControl, ROMLIB_CARBON_PPC_FRAME, 0x6b15c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateScrollingTextBoxControl", carbon_CreateScrollingTextBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6c0f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateChasingArrowsControl", carbon_CreateChasingArrowsControl, ROMLIB_CARBON_PPC_FRAME, 0x6ab8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateSeparatorControl", carbon_CreateSeparatorControl, ROMLIB_CARBON_PPC_FRAME, 0x6ade8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateGroupBoxControl", carbon_CreateGroupBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6ae88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePopupArrowControl", carbon_CreatePopupArrowControl, ROMLIB_CARBON_PPC_FRAME, 0x6b210, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePlacardControl", carbon_CreatePlacardControl, ROMLIB_CARBON_PPC_FRAME, 0x6b2cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateClockControl", carbon_CreateClockControl, ROMLIB_CARBON_PPC_FRAME, 0x6b36c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateUserPaneControl", carbon_CreateUserPaneControl, ROMLIB_CARBON_PPC_FRAME, 0x6b414, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateWindowHeaderControl", carbon_CreateWindowHeaderControl, ROMLIB_CARBON_PPC_FRAME, 0x6b8d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreatePushButtonControl", carbon_CreatePushButtonControl, ROMLIB_CARBON_PPC_FRAME, 0x6bad8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateRadioButtonControl", carbon_CreateRadioButtonControl, ROMLIB_CARBON_PPC_FRAME, 0x6bca4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateCheckBoxControl", carbon_CreateCheckBoxControl, ROMLIB_CARBON_PPC_FRAME, 0x6bd7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateRadioGroupControl", carbon_CreateRadioGroupControl, ROMLIB_CARBON_PPC_FRAME, 0x6c054, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControl32BitValue", carbon_SetControl32BitValue, ROMLIB_CARBON_PPC_FRAME, 0x374, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControl32BitMinimum", carbon_GetControl32BitMinimum, ROMLIB_CARBON_PPC_FRAME, 0x36e, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControl32BitMinimum", carbon_SetControl32BitMinimum, ROMLIB_CARBON_PPC_FRAME, 0x370, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControl32BitMaximum", carbon_GetControl32BitMaximum, ROMLIB_CARBON_PPC_FRAME, 0x372, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControl32BitMaximum", carbon_SetControl32BitMaximum, ROMLIB_CARBON_PPC_FRAME, 0x373, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlViewSize", carbon_GetControlViewSize, ROMLIB_CARBON_PPC_FRAME, 0x378, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlViewSize", carbon_SetControlViewSize, ROMLIB_CARBON_PPC_FRAME, 0x375, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlClickActivation", carbon_GetControlClickActivation, ROMLIB_CARBON_PPC_FRAME, 0x371, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlSetCursor", carbon_HandleControlSetCursor, ROMLIB_CARBON_PPC_FRAME, 0x36d, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlContextualMenuClick", carbon_HandleControlContextualMenuClick, ROMLIB_CARBON_PPC_FRAME, 0x6a09c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetStorageType", carbon_OSAGetStorageType, ROMLIB_CARBON_PPC_FRAME, 0x2d0, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAAddStorageType", carbon_OSAAddStorageType, ROMLIB_CARBON_PPC_FRAME, 0x2d6, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSARemoveStorageType", carbon_OSARemoveStorageType, ROMLIB_CARBON_PPC_FRAME, 0x2cf, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSALoad", carbon_component_OSALoad, ROMLIB_CARBON_PPC_FRAME, 0x2b9, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAStore", carbon_component_OSAStore, ROMLIB_CARBON_PPC_FRAME, 0x2c1, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAExecute", carbon_component_OSAExecute, ROMLIB_CARBON_PPC_FRAME, 0x2b8, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSADisplay", carbon_component_OSADisplay, ROMLIB_CARBON_PPC_FRAME, 0x29d, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAScriptError", carbon_component_OSAScriptError, ROMLIB_CARBON_PPC_FRAME, 0x2d8, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSADispose", carbon_component_OSADispose, ROMLIB_CARBON_PPC_FRAME, 0x2aa, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetScriptInfo", carbon_component_OSASetScriptInfo, ROMLIB_CARBON_PPC_FRAME, 0x2c4, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetScriptInfo", carbon_component_OSAGetScriptInfo, ROMLIB_CARBON_PPC_FRAME, 0x2c2, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetActiveProc", carbon_component_OSASetActiveProc, ROMLIB_CARBON_PPC_FRAME, 0x2a6, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetActiveProc", carbon_component_OSAGetActiveProc, ROMLIB_CARBON_PPC_FRAME, 0x29c, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAScriptingComponentName", carbon_component_OSAScriptingComponentName, ROMLIB_CARBON_PPC_FRAME, 0x2c8,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSACompile", carbon_component_OSACompile, ROMLIB_CARBON_PPC_FRAME, 0x2be, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSACopyID", carbon_component_OSACopyID, ROMLIB_CARBON_PPC_FRAME, 0x2ce, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetSource", carbon_component_OSAGetSource, ROMLIB_CARBON_PPC_FRAME, 0x2a2, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSACoerceFromDesc", carbon_component_OSACoerceFromDesc, ROMLIB_CARBON_PPC_FRAME, 0x2c3, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSACoerceToDesc", carbon_component_OSACoerceToDesc, ROMLIB_CARBON_PPC_FRAME, 0x2ab, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetSendProc", carbon_component_OSASetSendProc, ROMLIB_CARBON_PPC_FRAME, 0x2cc, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetSendProc", carbon_component_OSAGetSendProc, ROMLIB_CARBON_PPC_FRAME, 0x2c9, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetCreateProc", carbon_component_OSASetCreateProc, ROMLIB_CARBON_PPC_FRAME, 0x2a8, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetCreateProc", carbon_component_OSAGetCreateProc, ROMLIB_CARBON_PPC_FRAME, 0x29b, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetDefaultTarget", carbon_component_OSASetDefaultTarget, ROMLIB_CARBON_PPC_FRAME, 0x298, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAStartRecording", carbon_component_OSAStartRecording, ROMLIB_CARBON_PPC_FRAME, 0x2cb, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAStopRecording", carbon_component_OSAStopRecording, ROMLIB_CARBON_PPC_FRAME, 0x2cd, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSALoadExecute", carbon_component_OSALoadExecute, ROMLIB_CARBON_PPC_FRAME, 0x2dc, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSACompileExecute", carbon_component_OSACompileExecute, ROMLIB_CARBON_PPC_FRAME, 0x2a9, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSADoScript", carbon_component_OSADoScript, ROMLIB_CARBON_PPC_FRAME, 0x2da, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetCurrentDialect", carbon_component_OSASetCurrentDialect, ROMLIB_CARBON_PPC_FRAME, 0x2bc, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetCurrentDialect", carbon_component_OSAGetCurrentDialect, ROMLIB_CARBON_PPC_FRAME, 0x2b0, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAAvailableDialects", carbon_component_OSAAvailableDialects, ROMLIB_CARBON_PPC_FRAME, 0x2b4, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetDialectInfo", carbon_component_OSAGetDialectInfo, ROMLIB_CARBON_PPC_FRAME, 0x2db, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAAvailableDialectCodeList", carbon_component_OSAAvailableDialectCodeList, ROMLIB_CARBON_PPC_FRAME, 0x2a5,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSASetResumeDispatchProc", carbon_component_OSASetResumeDispatchProc, ROMLIB_CARBON_PPC_FRAME, 0x2c7,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetResumeDispatchProc", carbon_component_OSAGetResumeDispatchProc, ROMLIB_CARBON_PPC_FRAME, 0x2dd,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAExecuteEvent", carbon_component_OSAExecuteEvent, ROMLIB_CARBON_PPC_FRAME, 0x295, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSADoEvent", carbon_component_OSADoEvent, ROMLIB_CARBON_PPC_FRAME, 0x2b1, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAMakeContext", carbon_component_OSAMakeContext, ROMLIB_CARBON_PPC_FRAME, 0x2ac, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerCreateSession", carbon_component_OSADebuggerCreateSession, ROMLIB_CARBON_PPC_FRAME, 0x2bf,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetSessionState", carbon_component_OSADebuggerGetSessionState, ROMLIB_CARBON_PPC_FRAME, 0x2bb,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerSessionStep", carbon_component_OSADebuggerSessionStep, ROMLIB_CARBON_PPC_FRAME, 0x2a4,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerDisposeSession", carbon_component_OSADebuggerDisposeSession, ROMLIB_CARBON_PPC_FRAME, 0x2c6,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetStatementRanges", carbon_component_OSADebuggerGetStatementRanges, ROMLIB_CARBON_PPC_FRAME, 0x2de,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetBreakpoint", carbon_component_OSADebuggerGetBreakpoint, ROMLIB_CARBON_PPC_FRAME, 0x2d1,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerSetBreakpoint", carbon_component_OSADebuggerSetBreakpoint, ROMLIB_CARBON_PPC_FRAME, 0x2d7,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetDefaultBreakpoint", carbon_component_OSADebuggerGetDefaultBreakpoint, ROMLIB_CARBON_PPC_FRAME,
     0x2d3, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetCurrentCallFrame", carbon_component_OSADebuggerGetCurrentCallFrame, ROMLIB_CARBON_PPC_FRAME, 0x2a3,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetCallFrameState", carbon_component_OSADebuggerGetCallFrameState, ROMLIB_CARBON_PPC_FRAME, 0x296,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetVariable", carbon_component_OSADebuggerGetVariable, ROMLIB_CARBON_PPC_FRAME, 0x2e0,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerSetVariable", carbon_component_OSADebuggerSetVariable, ROMLIB_CARBON_PPC_FRAME, 0x2d9,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerGetPreviousCallFrame", carbon_component_OSADebuggerGetPreviousCallFrame, ROMLIB_CARBON_PPC_FRAME,
     0x2df, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSADebuggerDisposeCallFrame", carbon_component_OSADebuggerDisposeCallFrame, ROMLIB_CARBON_PPC_FRAME, 0x2a1,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertRGBToHSV", carbon_CMConvertRGBToHSV, ROMLIB_CARBON_PPC_FRAME, 0x2e9, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertHSVToRGB", carbon_CMConvertHSVToRGB, ROMLIB_CARBON_PPC_FRAME, 0x320, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertRGBToHLS", carbon_CMConvertRGBToHLS, ROMLIB_CARBON_PPC_FRAME, 0x2e2, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertHLSToRGB", carbon_CMConvertHLSToRGB, ROMLIB_CARBON_PPC_FRAME, 0x332, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertXYZToLab", carbon_CMConvertXYZToLab, ROMLIB_CARBON_PPC_FRAME, 0x2ff, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertLabToXYZ", carbon_CMConvertLabToXYZ, ROMLIB_CARBON_PPC_FRAME, 0x30a, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertXYZToLuv", carbon_CMConvertXYZToLuv, ROMLIB_CARBON_PPC_FRAME, 0x310, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertLuvToXYZ", carbon_CMConvertLuvToXYZ, ROMLIB_CARBON_PPC_FRAME, 0x33a, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetColorSyncVersion", carbon_CMGetColorSyncVersion, ROMLIB_CARBON_PPC_FRAME, 0x2e5, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetColorSyncFolderSpec", carbon_CMGetColorSyncFolderSpec, ROMLIB_CARBON_PPC_FRAME, 0x2fe, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMCloneProfileRef", carbon_CMCloneProfileRef, ROMLIB_CARBON_PPC_FRAME, 0x318, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileRefCount", carbon_CMGetProfileRefCount, ROMLIB_CARBON_PPC_FRAME, 0x2f2, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMProfileModified", carbon_CMProfileModified, ROMLIB_CARBON_PPC_FRAME, 0x2f7, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileHeader", carbon_CMGetProfileHeader, ROMLIB_CARBON_PPC_FRAME, 0x33d, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMCountProfileElements", carbon_CMCountProfileElements, ROMLIB_CARBON_PPC_FRAME, 0x33b, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMProfileElementExists", carbon_CMProfileElementExists, ROMLIB_CARBON_PPC_FRAME, 0x2fa, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetIndProfileElementInfo", carbon_CMGetIndProfileElementInfo, ROMLIB_CARBON_PPC_FRAME, 0x2f1, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileElement", carbon_CMGetProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x330, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetIndProfileElement", carbon_CMGetIndProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x328, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPartialProfileElement", carbon_CMGetPartialProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x314, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMCloseProfile", carbon_CMCloseProfile, ROMLIB_CARBON_PPC_FRAME, 0x309, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileLocation", carbon_CMGetProfileLocation, ROMLIB_CARBON_PPC_FRAME, 0x324, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"NCMGetProfileLocation", carbon_NCMGetProfileLocation, ROMLIB_CARBON_PPC_FRAME, 0x2f3, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileHeader", carbon_CMSetProfileHeader, ROMLIB_CARBON_PPC_FRAME, 0x32f, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMRemoveProfileElement", carbon_CMRemoveProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x311, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileElementReference", carbon_CMSetProfileElementReference, ROMLIB_CARBON_PPC_FRAME, 0x2f0, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileElement", carbon_CMSetProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x301, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetPartialProfileElement", carbon_CMSetPartialProfileElement, ROMLIB_CARBON_PPC_FRAME, 0x315, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileElementSize", carbon_CMSetProfileElementSize, ROMLIB_CARBON_PPC_FRAME, 0x300, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMUpdateProfile", carbon_CMUpdateProfile, ROMLIB_CARBON_PPC_FRAME, 0x32d, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMInitWorkflows", carbon_CMInitWorkflows, ROMLIB_CARBON_PPC_FRAME, 0xa22, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMTermWorkflows", carbon_CMTermWorkflows, ROMLIB_CARBON_PPC_FRAME, 0xa1d, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMSaveWorkflows", carbon_CMSaveWorkflows, ROMLIB_CARBON_PPC_FRAME, 0xa1b, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMRevertWorkflows", carbon_CMRevertWorkflows, ROMLIB_CARBON_PPC_FRAME, 0xa1e, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMCountWorkflows", carbon_CMCountWorkflows, ROMLIB_CARBON_PPC_FRAME, 0xa1c, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetIndWorkflow", carbon_CMGetIndWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa28, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetWorkflowName", carbon_CMGetWorkflowName, ROMLIB_CARBON_PPC_FRAME, 0xa20, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetWorkflowDesc", carbon_CMGetWorkflowDesc, ROMLIB_CARBON_PPC_FRAME, 0xa21, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetWorkflowName", carbon_CMSetWorkflowName, ROMLIB_CARBON_PPC_FRAME, 0xa2d, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetWorkflowDesc", carbon_CMSetWorkflowDesc, ROMLIB_CARBON_PPC_FRAME, 0xa1f, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetWorkflowDates", carbon_CMGetWorkflowDates, ROMLIB_CARBON_PPC_FRAME, 0xa23, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMWorkflowIsActive", carbon_CMWorkflowIsActive, ROMLIB_CARBON_PPC_FRAME, 0xa2b, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMWorkflowIsModified", carbon_CMWorkflowIsModified, ROMLIB_CARBON_PPC_FRAME, 0xa2a, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMActivateWorkflow", carbon_CMActivateWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa35, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMActivateCurrentWorkflow", carbon_CMActivateCurrentWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa27, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetDefaultProfileBySpace", carbon_CMGetDefaultProfileBySpace, ROMLIB_CARBON_PPC_FRAME, 0x2f5, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetDefaultProfileByUse", carbon_CMGetDefaultProfileByUse, ROMLIB_CARBON_PPC_FRAME, 0x321, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileByAVID", carbon_CMSetProfileByAVID, ROMLIB_CARBON_PPC_FRAME, 0x306, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetSystemProfileAVID", carbon_CMGetSystemProfileAVID, ROMLIB_CARBON_PPC_FRAME, 0xa2f, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetSystemProfileAVID", carbon_CMSetSystemProfileAVID, ROMLIB_CARBON_PPC_FRAME, 0xa2e, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMNewDisplayProfile", carbon_CMNewDisplayProfile, ROMLIB_CARBON_PPC_FRAME, 0xa33, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMLaunchControlPanel", carbon_CMLaunchControlPanel, ROMLIB_CARBON_PPC_FRAME, 0x2ec, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetGammaByAVID", carbon_CMGetGammaByAVID, ROMLIB_CARBON_PPC_FRAME, 0x2e8, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMSetGammaByAVID", carbon_CMSetGammaByAVID, ROMLIB_CARBON_PPC_FRAME, 0x2ed, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileByAVID", carbon_CMGetProfileByAVID, ROMLIB_CARBON_PPC_FRAME, 0x326, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetSystemProfile", carbon_CMGetSystemProfile, ROMLIB_CARBON_PPC_FRAME, 0x2f8, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetSystemProfilePriv", carbon_CMGetSystemProfilePriv, ROMLIB_CARBON_PPC_FRAME, 0xa31, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetDefaultProfileBySpace", carbon_CMSetDefaultProfileBySpace, ROMLIB_CARBON_PPC_FRAME, 0x2f4, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetDefaultProfileByUse", carbon_CMSetDefaultProfileByUse, ROMLIB_CARBON_PPC_FRAME, 0x33e, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetSystemProfile", carbon_CMSetSystemProfile, ROMLIB_CARBON_PPC_FRAME, 0x2ea, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"NCMSetSystemProfile", carbon_NCMSetSystemProfile, ROMLIB_CARBON_PPC_FRAME, 0x335, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMNewProfileSearch", carbon_CMNewProfileSearch, ROMLIB_CARBON_PPC_FRAME, 0x33c, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMUpdateProfileSearch", carbon_CMUpdateProfileSearch, ROMLIB_CARBON_PPC_FRAME, 0x30c, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMDisposeProfileSearch", carbon_CMDisposeProfileSearch, ROMLIB_CARBON_PPC_FRAME, 0x2eb, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSearchGetIndProfileFileSpec", carbon_CMSearchGetIndProfileFileSpec, ROMLIB_CARBON_PPC_FRAME, 0x333, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSearchGetIndProfile", carbon_CMSearchGetIndProfile, ROMLIB_CARBON_PPC_FRAME, 0x331, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMValidateProfile", carbon_CMValidateProfile, ROMLIB_CARBON_PPC_FRAME, 0x30f, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetPreferredCMMGlobal", carbon_CMSetPreferredCMMGlobal, ROMLIB_CARBON_PPC_FRAME, 0xa25, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CWMatchPixMap", carbon_CWMatchPixMap, ROMLIB_CARBON_PPC_FRAME, 0x32a, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWCheckBitmap", carbon_CWCheckBitmap, ROMLIB_CARBON_PPC_FRAME, 0x337, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWCheckColors", carbon_CWCheckColors, ROMLIB_CARBON_PPC_FRAME, 0x302, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"NCMDrawMatchedPicture", carbon_NCMDrawMatchedPicture, ROMLIB_CARBON_PPC_FRAME, 0x339, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"NCMBeginMatching", carbon_NCMBeginMatching, ROMLIB_CARBON_PPC_FRAME, 0x2fc, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMEndMatching", carbon_CMEndMatching, ROMLIB_CARBON_PPC_FRAME, 0x312, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"NCMUseProfileComment", carbon_NCMUseProfileComment, ROMLIB_CARBON_PPC_FRAME, 0x31b, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMEnableMatchingComment", carbon_CMEnableMatchingComment, ROMLIB_CARBON_PPC_FRAME, 0x30d, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"NCWNewColorWorld", carbon_NCWNewColorWorld, ROMLIB_CARBON_PPC_FRAME, 0x2f9, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWDisposeColorWorld", carbon_CWDisposeColorWorld, ROMLIB_CARBON_PPC_FRAME, 0x2f6, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CWMatchColors", carbon_CWMatchColors, ROMLIB_CARBON_PPC_FRAME, 0x31d, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWMatchBitmap", carbon_CWMatchBitmap, ROMLIB_CARBON_PPC_FRAME, 0x31a, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWCheckPixMap", carbon_CWCheckPixMap, ROMLIB_CARBON_PPC_FRAME, 0x2e1, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CWConcatColorWorld", carbon_CWConcatColorWorld, ROMLIB_CARBON_PPC_FRAME, 0x323, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"NCWConcatColorWorld", carbon_NCWConcatColorWorld, ROMLIB_CARBON_PPC_FRAME, 0x2e6, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CWNewLinkProfile", carbon_CWNewLinkProfile, ROMLIB_CARBON_PPC_FRAME, 0x334, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"NCWNewLinkProfile", carbon_NCWNewLinkProfile, ROMLIB_CARBON_PPC_FRAME, 0x338, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMIterateCMMInfo", carbon_CMIterateCMMInfo, ROMLIB_CARBON_PPC_FRAME, 0x32e, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMIterateColorSyncFolder", carbon_CMIterateColorSyncFolder, ROMLIB_CARBON_PPC_FRAME, 0x304, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPS2ColorSpace", carbon_CMGetPS2ColorSpace, ROMLIB_CARBON_PPC_FRAME, 0x2e7, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPS2ColorRenderingIntent", carbon_CMGetPS2ColorRenderingIntent, ROMLIB_CARBON_PPC_FRAME, 0x325, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPS2ColorRendering", carbon_CMGetPS2ColorRendering, ROMLIB_CARBON_PPC_FRAME, 0x32b, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPS2ColorRenderingVMSize", carbon_CMGetPS2ColorRenderingVMSize, ROMLIB_CARBON_PPC_FRAME, 0x316, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetCWInfo", carbon_CMGetCWInfo, ROMLIB_CARBON_PPC_FRAME, 0x336, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMProfileIdentifierListSearch", carbon_CMProfileIdentifierListSearch, ROMLIB_CARBON_PPC_FRAME, 0x32c, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMProfileIdentifierFolderSearch", carbon_CMProfileIdentifierFolderSearch, ROMLIB_CARBON_PPC_FRAME, 0x307,
     "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMCreateProfileIdentifier", carbon_CMCreateProfileIdentifier, ROMLIB_CARBON_PPC_FRAME, 0x30b, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPreferredCMM", carbon_CMGetPreferredCMM, ROMLIB_CARBON_PPC_FRAME, 0x2e4, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetWorkflowEntry", carbon_CMGetWorkflowEntry, ROMLIB_CARBON_PPC_FRAME, 0xa34, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetWorkflowEntry", carbon_CMSetWorkflowEntry, ROMLIB_CARBON_PPC_FRAME, 0xa26, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMImportWorkflow", carbon_CMImportWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa32, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMExportWorkflow", carbon_CMExportWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa2c, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMCopyWorkflow", carbon_CMCopyWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa30, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMDeleteWorkflow", carbon_CMDeleteWorkflow, ROMLIB_CARBON_PPC_FRAME, 0xa29, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetPreferredCMMGlobal", carbon_CMGetPreferredCMMGlobal, ROMLIB_CARBON_PPC_FRAME, 0xa24, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMOpenProfile", carbon_CMOpenProfile, ROMLIB_CARBON_PPC_FRAME, 0x329, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMNewProfile", carbon_CMNewProfile, ROMLIB_CARBON_PPC_FRAME, 0x327, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMCopyProfile", carbon_CMCopyProfile, ROMLIB_CARBON_PPC_FRAME, 0x2fb, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"CMFlattenProfile", carbon_CMFlattenProfile, ROMLIB_CARBON_PPC_FRAME, 0x313, "ColorSync", ROMLIB_CARBON_PPC_ONLY},
    {"NCMUnflattenProfile", carbon_NCMUnflattenProfile, ROMLIB_CARBON_PPC_FRAME, 0x303, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetProfileDescriptions", carbon_CMGetProfileDescriptions, ROMLIB_CARBON_PPC_FRAME, 0x308, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetScriptProfileDescription", carbon_CMGetScriptProfileDescription, ROMLIB_CARBON_PPC_FRAME, 0x2e3, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetProfileDescriptions", carbon_CMSetProfileDescriptions, ROMLIB_CARBON_PPC_FRAME, 0x2ee, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetNamedColorInfo", carbon_CMGetNamedColorInfo, ROMLIB_CARBON_PPC_FRAME, 0x305, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetNamedColorValue", carbon_CMGetNamedColorValue, ROMLIB_CARBON_PPC_FRAME, 0x31c, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetIndNamedColorValue", carbon_CMGetIndNamedColorValue, ROMLIB_CARBON_PPC_FRAME, 0x31e, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetNamedColorIndex", carbon_CMGetNamedColorIndex, ROMLIB_CARBON_PPC_FRAME, 0x31f, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetNamedColorName", carbon_CMGetNamedColorName, ROMLIB_CARBON_PPC_FRAME, 0x322, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertRGBToGray", carbon_CMConvertRGBToGray, ROMLIB_CARBON_PPC_FRAME, 0x319, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertXYZToFixedXYZ", carbon_CMConvertXYZToFixedXYZ, ROMLIB_CARBON_PPC_FRAME, 0x2ef, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertFixedXYZToXYZ", carbon_CMConvertFixedXYZToXYZ, ROMLIB_CARBON_PPC_FRAME, 0x317, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertXYZToYxy", carbon_CMConvertXYZToYxy, ROMLIB_CARBON_PPC_FRAME, 0x30e, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMConvertYxyToXYZ", carbon_CMConvertYxyToXYZ, ROMLIB_CARBON_PPC_FRAME, 0x2fd, "ColorSync",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASInit", carbon_component_ASInit, ROMLIB_CARBON_PPC_FRAME, 0x2d4, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"ASSetSourceStyles", carbon_component_ASSetSourceStyles, ROMLIB_CARBON_PPC_FRAME, 0x297, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASGetSourceStyles", carbon_component_ASGetSourceStyles, ROMLIB_CARBON_PPC_FRAME, 0x299, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASGetSourceStyleNames", carbon_component_ASGetSourceStyleNames, ROMLIB_CARBON_PPC_FRAME, 0x2ba, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetDefaultScriptingComponent", carbon_component_OSAGetDefaultScriptingComponent, ROMLIB_CARBON_PPC_FRAME,
     0x2b5, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSASetDefaultScriptingComponent", carbon_component_OSASetDefaultScriptingComponent, ROMLIB_CARBON_PPC_FRAME,
     0x2b3, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetScriptingComponent", carbon_component_OSAGetScriptingComponent, ROMLIB_CARBON_PPC_FRAME, 0x2ae,
     "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetScriptingComponentFromStored", carbon_component_OSAGetScriptingComponentFromStored, ROMLIB_CARBON_PPC_FRAME,
     0x29f, "AppleScriptLib", ROMLIB_CARBON_PPC_ONLY},
    {"OSAGenericToRealID", carbon_component_OSAGenericToRealID, ROMLIB_CARBON_PPC_FRAME, 0x2d5, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSARealToGenericID", carbon_component_OSARealToGenericID, ROMLIB_CARBON_PPC_FRAME, 0x2b2, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetProperty", carbon_component_OSASetProperty, ROMLIB_CARBON_PPC_FRAME, 0x2b7, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetProperty", carbon_component_OSAGetProperty, ROMLIB_CARBON_PPC_FRAME, 0x2b6, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetPropertyNames", carbon_component_OSAGetPropertyNames, ROMLIB_CARBON_PPC_FRAME, 0x2bd, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSASetHandler", carbon_component_OSASetHandler, ROMLIB_CARBON_PPC_FRAME, 0x2af, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetHandler", carbon_component_OSAGetHandler, ROMLIB_CARBON_PPC_FRAME, 0x2ad, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetHandlerNames", carbon_component_OSAGetHandlerNames, ROMLIB_CARBON_PPC_FRAME, 0x2d2, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetAppTerminology", carbon_component_OSAGetAppTerminology, ROMLIB_CARBON_PPC_FRAME, 0x29e, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OSAGetSysTerminology", carbon_component_OSAGetSysTerminology, ROMLIB_CARBON_PPC_FRAME, 0x2a7, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASSetProperty", carbon_component_ASSetProperty, ROMLIB_CARBON_PPC_FRAME, 0x2a0, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASGetProperty", carbon_component_ASGetProperty, ROMLIB_CARBON_PPC_FRAME, 0x29a, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASSetHandler", carbon_component_ASSetHandler, ROMLIB_CARBON_PPC_FRAME, 0x2c5, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASGetHandler", carbon_component_ASGetHandler, ROMLIB_CARBON_PPC_FRAME, 0x2ca, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ASGetAppTerminology", carbon_component_ASGetAppTerminology, ROMLIB_CARBON_PPC_FRAME, 0x2c0, "AppleScriptLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentInitOutputDevice", carbon_component_SoundComponentInitOutputDevice, ROMLIB_CARBON_PPC_FRAME, 0x93c,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentSetSource", carbon_component_SoundComponentSetSource, ROMLIB_CARBON_PPC_FRAME, 0x922, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentGetSource", carbon_component_SoundComponentGetSource, ROMLIB_CARBON_PPC_FRAME, 0x925, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentGetSourceData", carbon_component_SoundComponentGetSourceData, ROMLIB_CARBON_PPC_FRAME, 0x934,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentSetOutput", carbon_component_SoundComponentSetOutput, ROMLIB_CARBON_PPC_FRAME, 0x943, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentAddSource", carbon_component_SoundComponentAddSource, ROMLIB_CARBON_PPC_FRAME, 0x924, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentRemoveSource", carbon_component_SoundComponentRemoveSource, ROMLIB_CARBON_PPC_FRAME, 0x932,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentGetInfo", carbon_component_SoundComponentGetInfo, ROMLIB_CARBON_PPC_FRAME, 0x92b, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentSetInfo", carbon_component_SoundComponentSetInfo, ROMLIB_CARBON_PPC_FRAME, 0x92d, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentStartSource", carbon_component_SoundComponentStartSource, ROMLIB_CARBON_PPC_FRAME, 0x92a,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentStopSource", carbon_component_SoundComponentStopSource, ROMLIB_CARBON_PPC_FRAME, 0x92e, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentPauseSource", carbon_component_SoundComponentPauseSource, ROMLIB_CARBON_PPC_FRAME, 0x929,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundComponentPlaySourceBuffer", carbon_component_SoundComponentPlaySourceBuffer, ROMLIB_CARBON_PPC_FRAME, 0x931,
     "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetScriptLanguageSupport", carbon_component_GetScriptLanguageSupport, ROMLIB_CARBON_PPC_FRAME, 0xa69b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InitiateTextService", carbon_component_InitiateTextService, ROMLIB_CARBON_PPC_FRAME, 0xa69fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TerminateTextService", carbon_component_TerminateTextService, ROMLIB_CARBON_PPC_FRAME, 0xa6a40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ActivateTextService", carbon_component_ActivateTextService, ROMLIB_CARBON_PPC_FRAME, 0xa6a84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DeactivateTextService", carbon_component_DeactivateTextService, ROMLIB_CARBON_PPC_FRAME, 0xa6ac8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FixTextService", carbon_component_FixTextService, ROMLIB_CARBON_PPC_FRAME, 0xa6c00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HidePaletteWindows", carbon_component_HidePaletteWindows, ROMLIB_CARBON_PPC_FRAME, 0xa6c44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextServiceProperty", carbon_component_GetTextServiceProperty, ROMLIB_CARBON_PPC_FRAME, 0xa6c88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetTextServiceProperty", carbon_component_SetTextServiceProperty, ROMLIB_CARBON_PPC_FRAME, 0xa6cd8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserActiveItems", carbon_GetDataBrowserActiveItems, ROMLIB_CARBON_PPC_FRAME, 0xb55, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserCallbacks", carbon_GetDataBrowserCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb27, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserColumnViewDisplayType", carbon_GetDataBrowserColumnViewDisplayType, ROMLIB_CARBON_PPC_FRAME, 0xb56,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserColumnViewPath", carbon_GetDataBrowserColumnViewPath, ROMLIB_CARBON_PPC_FRAME, 0xb63,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserColumnViewPathLength", carbon_GetDataBrowserColumnViewPathLength, ROMLIB_CARBON_PPC_FRAME, 0xb46,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserCustomCallbacks", carbon_GetDataBrowserCustomCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb57,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserEditItem", carbon_GetDataBrowserEditItem, ROMLIB_CARBON_PPC_FRAME, 0xb18, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserEditText", carbon_GetDataBrowserEditText, ROMLIB_CARBON_PPC_FRAME, 0xb47, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserHasScrollBars", carbon_GetDataBrowserHasScrollBars, ROMLIB_CARBON_PPC_FRAME, 0xb4f,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemCount", carbon_GetDataBrowserItemCount, ROMLIB_CARBON_PPC_FRAME, 0xb2c, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemPartBounds", carbon_GetDataBrowserItemPartBounds, ROMLIB_CARBON_PPC_FRAME, 0xb2f,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemState", carbon_GetDataBrowserItemState, ROMLIB_CARBON_PPC_FRAME, 0xb41, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItems", carbon_GetDataBrowserItems, ROMLIB_CARBON_PPC_FRAME, 0xb1d, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserListViewDisclosureColumn", carbon_GetDataBrowserListViewDisclosureColumn, ROMLIB_CARBON_PPC_FRAME,
     0xb60, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserListViewHeaderBtnHeight", carbon_GetDataBrowserListViewHeaderBtnHeight, ROMLIB_CARBON_PPC_FRAME,
     0xb2a, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserListViewUsePlainBackground", carbon_GetDataBrowserListViewUsePlainBackground,
     ROMLIB_CARBON_PPC_FRAME, 0xb5b, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserPropertyFlags", carbon_GetDataBrowserPropertyFlags, ROMLIB_CARBON_PPC_FRAME, 0xb32,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserScrollBarInset", carbon_GetDataBrowserScrollBarInset, ROMLIB_CARBON_PPC_FRAME, 0xb37,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserScrollPosition", carbon_GetDataBrowserScrollPosition, ROMLIB_CARBON_PPC_FRAME, 0xb70,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserSelectionAnchor", carbon_GetDataBrowserSelectionAnchor, ROMLIB_CARBON_PPC_FRAME, 0xb64,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserSelectionFlags", carbon_GetDataBrowserSelectionFlags, ROMLIB_CARBON_PPC_FRAME, 0xb36,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserSortOrder", carbon_GetDataBrowserSortOrder, ROMLIB_CARBON_PPC_FRAME, 0xb34, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserSortProperty", carbon_GetDataBrowserSortProperty, ROMLIB_CARBON_PPC_FRAME, 0xb65, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewColumnCount", carbon_GetDataBrowserTableViewColumnCount, ROMLIB_CARBON_PPC_FRAME, 0xb0e,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewColumnPosition", carbon_GetDataBrowserTableViewColumnPosition, ROMLIB_CARBON_PPC_FRAME,
     0xb20, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewColumnProperty", carbon_GetDataBrowserTableViewColumnProperty, ROMLIB_CARBON_PPC_FRAME,
     0xb38, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewColumnWidth", carbon_GetDataBrowserTableViewColumnWidth, ROMLIB_CARBON_PPC_FRAME, 0xb62,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewGeometry", carbon_GetDataBrowserTableViewGeometry, ROMLIB_CARBON_PPC_FRAME, 0xb39,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewHiliteStyle", carbon_GetDataBrowserTableViewHiliteStyle, ROMLIB_CARBON_PPC_FRAME, 0xb43,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewItemID", carbon_GetDataBrowserTableViewItemID, ROMLIB_CARBON_PPC_FRAME, 0xb69,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewItemRow", carbon_GetDataBrowserTableViewItemRow, ROMLIB_CARBON_PPC_FRAME, 0xb66,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewItemRowHeight", carbon_GetDataBrowserTableViewItemRowHeight, ROMLIB_CARBON_PPC_FRAME,
     0xb22, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewNamedColumnWidth", carbon_GetDataBrowserTableViewNamedColumnWidth, ROMLIB_CARBON_PPC_FRAME,
     0xb08, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTableViewRowHeight", carbon_GetDataBrowserTableViewRowHeight, ROMLIB_CARBON_PPC_FRAME, 0xb30,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserTarget", carbon_GetDataBrowserTarget, ROMLIB_CARBON_PPC_FRAME, 0xb28, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserUserState", carbon_GetDataBrowserUserState, ROMLIB_CARBON_PPC_FRAME, 0xb5f, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserViewStyle", carbon_GetDataBrowserViewStyle, ROMLIB_CARBON_PPC_FRAME, 0xb10, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserActiveItems", carbon_SetDataBrowserActiveItems, ROMLIB_CARBON_PPC_FRAME, 0xb19, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserCallbacks", carbon_SetDataBrowserCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb67, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserColumnViewDisplayType", carbon_SetDataBrowserColumnViewDisplayType, ROMLIB_CARBON_PPC_FRAME, 0xb09,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserColumnViewPath", carbon_SetDataBrowserColumnViewPath, ROMLIB_CARBON_PPC_FRAME, 0xb4c,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserCustomCallbacks", carbon_SetDataBrowserCustomCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb5c,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserEditItem", carbon_SetDataBrowserEditItem, ROMLIB_CARBON_PPC_FRAME, 0xb2e, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserEditText", carbon_SetDataBrowserEditText, ROMLIB_CARBON_PPC_FRAME, 0xb5a, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserHasScrollBars", carbon_SetDataBrowserHasScrollBars, ROMLIB_CARBON_PPC_FRAME, 0xb59,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserListViewDisclosureColumn", carbon_SetDataBrowserListViewDisclosureColumn, ROMLIB_CARBON_PPC_FRAME,
     0xb51, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserListViewHeaderBtnHeight", carbon_SetDataBrowserListViewHeaderBtnHeight, ROMLIB_CARBON_PPC_FRAME,
     0xb6b, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserListViewUsePlainBackground", carbon_SetDataBrowserListViewUsePlainBackground,
     ROMLIB_CARBON_PPC_FRAME, 0xb1a, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserPropertyFlags", carbon_SetDataBrowserPropertyFlags, ROMLIB_CARBON_PPC_FRAME, 0xb0d,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserScrollBarInset", carbon_SetDataBrowserScrollBarInset, ROMLIB_CARBON_PPC_FRAME, 0xb4b,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserScrollPosition", carbon_SetDataBrowserScrollPosition, ROMLIB_CARBON_PPC_FRAME, 0xb4d,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserSelectedItems", carbon_SetDataBrowserSelectedItems, ROMLIB_CARBON_PPC_FRAME, 0xb29,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserSelectionFlags", carbon_SetDataBrowserSelectionFlags, ROMLIB_CARBON_PPC_FRAME, 0xb35,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserSortOrder", carbon_SetDataBrowserSortOrder, ROMLIB_CARBON_PPC_FRAME, 0xb45, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserSortProperty", carbon_SetDataBrowserSortProperty, ROMLIB_CARBON_PPC_FRAME, 0xb6a, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewColumnPosition", carbon_SetDataBrowserTableViewColumnPosition, ROMLIB_CARBON_PPC_FRAME,
     0xb50, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewColumnWidth", carbon_SetDataBrowserTableViewColumnWidth, ROMLIB_CARBON_PPC_FRAME, 0xb6d,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewGeometry", carbon_SetDataBrowserTableViewGeometry, ROMLIB_CARBON_PPC_FRAME, 0xb75,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewHiliteStyle", carbon_SetDataBrowserTableViewHiliteStyle, ROMLIB_CARBON_PPC_FRAME, 0xb33,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewItemRow", carbon_SetDataBrowserTableViewItemRow, ROMLIB_CARBON_PPC_FRAME, 0xb54,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewItemRowHeight", carbon_SetDataBrowserTableViewItemRowHeight, ROMLIB_CARBON_PPC_FRAME,
     0xb25, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewNamedColumnWidth", carbon_SetDataBrowserTableViewNamedColumnWidth, ROMLIB_CARBON_PPC_FRAME,
     0xb23, "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTableViewRowHeight", carbon_SetDataBrowserTableViewRowHeight, ROMLIB_CARBON_PPC_FRAME, 0xb71,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserTarget", carbon_SetDataBrowserTarget, ROMLIB_CARBON_PPC_FRAME, 0xb3f, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserUserState", carbon_SetDataBrowserUserState, ROMLIB_CARBON_PPC_FRAME, 0xb42, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserViewStyle", carbon_SetDataBrowserViewStyle, ROMLIB_CARBON_PPC_FRAME, 0xb73, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddDataBrowserItems", carbon_AddDataBrowserItems, ROMLIB_CARBON_PPC_FRAME, 0xb4e, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddDataBrowserListViewColumn", carbon_AddDataBrowserListViewColumn, ROMLIB_CARBON_PPC_FRAME, 0xb17,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"AutoSizeDataBrowserListViewColumns", carbon_AutoSizeDataBrowserListViewColumns, ROMLIB_CARBON_PPC_FRAME, 0xb2d,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"CloseDataBrowserContainer", carbon_CloseDataBrowserContainer, ROMLIB_CARBON_PPC_FRAME, 0xb11, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EnableDataBrowserEditCommand", carbon_EnableDataBrowserEditCommand, ROMLIB_CARBON_PPC_FRAME, 0xb4a,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"ExecuteDataBrowserEditCommand", carbon_ExecuteDataBrowserEditCommand, ROMLIB_CARBON_PPC_FRAME, 0xb0f,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"ForEachDataBrowserItem", carbon_ForEachDataBrowserItem, ROMLIB_CARBON_PPC_FRAME, 0xb5d, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsDataBrowserItemSelected", carbon_IsDataBrowserItemSelected, ROMLIB_CARBON_PPC_FRAME, 0xb74, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MoveDataBrowserSelectionAnchor", carbon_MoveDataBrowserSelectionAnchor, ROMLIB_CARBON_PPC_FRAME, 0xb3e,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"OpenDataBrowserContainer", carbon_OpenDataBrowserContainer, ROMLIB_CARBON_PPC_FRAME, 0xb68, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveDataBrowserItems", carbon_RemoveDataBrowserItems, ROMLIB_CARBON_PPC_FRAME, 0xb1c, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveDataBrowserTableViewColumn", carbon_RemoveDataBrowserTableViewColumn, ROMLIB_CARBON_PPC_FRAME, 0xb0c,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"RevealDataBrowserItem", carbon_RevealDataBrowserItem, ROMLIB_CARBON_PPC_FRAME, 0xb07, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SendControlMessage", carbon_SendControlMessage, ROMLIB_CARBON_PPC_FRAME, 0x26e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SortDataBrowserContainer", carbon_SortDataBrowserContainer, ROMLIB_CARBON_PPC_FRAME, 0xb61, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UpdateDataBrowserItems", carbon_UpdateDataBrowserItems, ROMLIB_CARBON_PPC_FRAME, 0xb3d, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataBooleanValue", carbon_GetDataBrowserItemDataBooleanValue, ROMLIB_CARBON_PPC_FRAME, 0xb0b,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataButtonValue", carbon_GetDataBrowserItemDataButtonValue, ROMLIB_CARBON_PPC_FRAME, 0xb1b,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataDateTime", carbon_GetDataBrowserItemDataDateTime, ROMLIB_CARBON_PPC_FRAME, 0xb14,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataDrawState", carbon_GetDataBrowserItemDataDrawState, ROMLIB_CARBON_PPC_FRAME, 0xb40,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataIconTransform", carbon_GetDataBrowserItemDataIconTransform, ROMLIB_CARBON_PPC_FRAME, 0xb76,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataLongDateTime", carbon_GetDataBrowserItemDataLongDateTime, ROMLIB_CARBON_PPC_FRAME, 0xb52,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataMaximum", carbon_GetDataBrowserItemDataMaximum, ROMLIB_CARBON_PPC_FRAME, 0xb15,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"CreateDataBrowserControl", carbon_CreateDataBrowserControl, ROMLIB_CARBON_PPC_FRAME, 0xb49, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataMenuRef", carbon_SetDataBrowserItemDataMenuRef, ROMLIB_CARBON_PPC_FRAME, 0xb1e,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataMenuRef", carbon_GetDataBrowserItemDataMenuRef, ROMLIB_CARBON_PPC_FRAME, 0xb6c,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataMinimum", carbon_GetDataBrowserItemDataMinimum, ROMLIB_CARBON_PPC_FRAME, 0xb1f,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataProperty", carbon_GetDataBrowserItemDataProperty, ROMLIB_CARBON_PPC_FRAME, 0xb21,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataRGBColor", carbon_GetDataBrowserItemDataRGBColor, ROMLIB_CARBON_PPC_FRAME, 0xb2b,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataText", carbon_GetDataBrowserItemDataText, ROMLIB_CARBON_PPC_FRAME, 0xb6e, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataType", carbon_GetDataBrowserItemDataType, ROMLIB_CARBON_PPC_FRAME, 0xb16, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDataBrowserItemDataValue", carbon_GetDataBrowserItemDataValue, ROMLIB_CARBON_PPC_FRAME, 0xb58,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"InitDataBrowserCallbacks", carbon_InitDataBrowserCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb5e, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InitDataBrowserCustomCallbacks", carbon_InitDataBrowserCustomCallbacks, ROMLIB_CARBON_PPC_FRAME, 0xb24,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataBooleanValue", carbon_SetDataBrowserItemDataBooleanValue, ROMLIB_CARBON_PPC_FRAME, 0xb48,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataButtonValue", carbon_SetDataBrowserItemDataButtonValue, ROMLIB_CARBON_PPC_FRAME, 0xb44,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataDateTime", carbon_SetDataBrowserItemDataDateTime, ROMLIB_CARBON_PPC_FRAME, 0xb3a,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataDrawState", carbon_SetDataBrowserItemDataDrawState, ROMLIB_CARBON_PPC_FRAME, 0xb3c,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataIcon", carbon_SetDataBrowserItemDataIcon, ROMLIB_CARBON_PPC_FRAME, 0xb12, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataIconTransform", carbon_SetDataBrowserItemDataIconTransform, ROMLIB_CARBON_PPC_FRAME, 0xb53,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataItemID", carbon_SetDataBrowserItemDataItemID, ROMLIB_CARBON_PPC_FRAME, 0xb72,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataLongDateTime", carbon_SetDataBrowserItemDataLongDateTime, ROMLIB_CARBON_PPC_FRAME, 0xb26,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataMaximum", carbon_SetDataBrowserItemDataMaximum, ROMLIB_CARBON_PPC_FRAME, 0xb3b,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataMinimum", carbon_SetDataBrowserItemDataMinimum, ROMLIB_CARBON_PPC_FRAME, 0xb31,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataRGBColor", carbon_SetDataBrowserItemDataRGBColor, ROMLIB_CARBON_PPC_FRAME, 0xb0a,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataText", carbon_SetDataBrowserItemDataText, ROMLIB_CARBON_PPC_FRAME, 0xb13, "DataBrowserLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDataBrowserItemDataValue", carbon_SetDataBrowserItemDataValue, ROMLIB_CARBON_PPC_FRAME, 0xb6f,
     "DataBrowserLib", ROMLIB_CARBON_PPC_ONLY},
    {"PostEvent", carbon_romaw_PostEvent, ROMLIB_CARBON_PPC_FRAME, 0x740, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextServiceEventRef", carbon_TextServiceEventRef, ROMLIB_CARBON_PPC_FRAME, 0x67fbc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetTextServiceMenu", carbon_GetTextServiceMenu, ROMLIB_CARBON_PPC_FRAME, 0xa6b0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TSMGetDeadKeyState", carbon_TSMGetDeadKeyState, ROMLIB_CARBON_PPC_FRAME, 0x750b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TSMSetDeadKeyState", carbon_TSMSetDeadKeyState, ROMLIB_CARBON_PPC_FRAME, 0x75160, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TSMGetActiveDocument", carbon_romaw_TSMGetActiveDocument, ROMLIB_CARBON_PPC_FRAME, 0x681e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UpperString", carbon_romaw_UpperString, ROMLIB_CARBON_PPC_FRAME, 0xa6e4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"upperstring", carbon_upperstring, ROMLIB_CARBON_PPC_FRAME, 0xa7090, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FlushEvents", carbon_romaw_FlushEvents, ROMLIB_CARBON_PPC_FRAME, 0x54e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AppendDITL", carbon_romaw_AppendDITL, ROMLIB_CARBON_PPC_FRAME, 0x4f1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountDITL", carbon_romaw_CountDITL, ROMLIB_CARBON_PPC_FRAME, 0x48c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ShortenDITL", carbon_romaw_ShortenDITL, ROMLIB_CARBON_PPC_FRAME, 0x69e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSysDirection", carbon_romaw_GetSysDirection, ROMLIB_CARBON_PPC_FRAME, 0x7dd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSysDirection", carbon_romaw_SetSysDirection, ROMLIB_CARBON_PPC_FRAME, 0x7d5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KeyTranslate", carbon_romaw_KeyTranslate, ROMLIB_CARBON_PPC_FRAME, 0x7d8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMBarHeight", carbon_romaw_GetMBarHeight, ROMLIB_CARBON_PPC_FRAME, 0x70c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetAppFont", carbon_romaw_GetAppFont, ROMLIB_CARBON_PPC_FRAME, 0x473, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TopMem", ROMlib_carbon_LMGetMemTop, 4, 0x6c1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GZSaveHnd", carbon_GZSaveHnd, 4, 0x714, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDefFontSize", carbon_GetDefFontSize, 2, 0x5a4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetA5", carbon_SetA5, 4 | (UINT64_C(4) << 3), 0x7d6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetCurrentA5", carbon_SetCurrentA5, 4, 0x68a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSysFont", carbon_romaw_GetSysFont, ROMLIB_CARBON_PPC_FRAME, 0x71f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndPattern", carbon_romaw_GetIndPattern, ROMLIB_CARBON_PPC_FRAME, 0x6ea, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MaxMem", carbon_romaw_MaxMem, ROMLIB_CARBON_PPC_FRAME, 0x5e8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetFrontProcess", carbon_romaw_GetFrontProcess, ROMLIB_CARBON_PPC_FRAME, 0x6f3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WakeUpProcess", carbon_romaw_WakeUpProcess, ROMLIB_CARBON_PPC_FRAME, 0x647, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HSetFInfo", carbon_romaw_HSetFInfo, ROMLIB_CARBON_PPC_FRAME, 0x77a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetScriptManagerVariable", carbon_romaw_SetScriptManagerVariable, ROMLIB_CARBON_PPC_FRAME, 0x4ce, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndGetInfo", carbon_SndGetInfo, ROMLIB_CARBON_PPC_FRAME, 0x939, "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"SndSetInfo", carbon_SndSetInfo, ROMLIB_CARBON_PPC_FRAME, 0x938, "SoundLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSoundOutputInfo", carbon_GetSoundOutputInfo, ROMLIB_CARBON_PPC_FRAME, 0x920, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSoundOutputInfo", carbon_SetSoundOutputInfo, ROMLIB_CARBON_PPC_FRAME, 0x927, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundManagerGetInfo", carbon_SoundManagerGetInfo, ROMLIB_CARBON_PPC_FRAME, 0x93e, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundManagerSetInfo", carbon_SoundManagerSetInfo, ROMLIB_CARBON_PPC_FRAME, 0x93d, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndSoundManagerVersion", carbon_romaw_SndSoundManagerVersion, ROMLIB_CARBON_PPC_FRAME, 0x78c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"StandardAlert", carbon_romaw_StandardAlert, ROMLIB_CARBON_PPC_FRAME, 0x245, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemModifiers", carbon_romaw_GetMenuItemModifiers, ROMLIB_CARBON_PPC_FRAME, 0x24e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemModifiers", carbon_romaw_SetMenuItemModifiers, ROMLIB_CARBON_PPC_FRAME, 0x5ee34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemKeyGlyph", carbon_romaw_SetMenuItemKeyGlyph, ROMLIB_CARBON_PPC_FRAME, 0x5f148, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemRefCon", carbon_romaw_SetMenuItemRefCon, ROMLIB_CARBON_PPC_FRAME, 0x5f970, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemRefCon", carbon_romaw_GetMenuItemRefCon, ROMLIB_CARBON_PPC_FRAME, 0x5fa5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsSystemMenu", carbon_romaw_IsSystemMenu, ROMLIB_CARBON_PPC_FRAME, 0xa68, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemKeyGlyph", carbon_romaw_GetMenuItemKeyGlyph, ROMLIB_CARBON_PPC_FRAME, 0x257, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MenuEvent", carbon_romaw_MenuEvent, ROMLIB_CARBON_PPC_FRAME, 0x292, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetControlFontStyle", carbon_romaw_SetControlFontStyle, ROMLIB_CARBON_PPC_FRAME, 0x293, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetImageWellContentInfo", carbon_romaw_SetImageWellContentInfo, ROMLIB_CARBON_PPC_FRAME, 0x239, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetImageWellContentInfo", carbon_romaw_GetImageWellContentInfo, ROMLIB_CARBON_PPC_FRAME, 0x28d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonContentInfo", carbon_romaw_SetBevelButtonContentInfo, ROMLIB_CARBON_PPC_FRAME, 0x22a,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetBevelButtonContentInfo", carbon_romaw_GetBevelButtonContentInfo, ROMLIB_CARBON_PPC_FRAME, 0x22b,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonMenuValue", carbon_romaw_SetBevelButtonMenuValue, ROMLIB_CARBON_PPC_FRAME, 0x275, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetBevelButtonMenuValue", carbon_romaw_GetBevelButtonMenuValue, ROMLIB_CARBON_PPC_FRAME, 0x274, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonGraphicAlignment", carbon_romaw_SetBevelButtonGraphicAlignment, ROMLIB_CARBON_PPC_FRAME, 0x27a,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonTextAlignment", carbon_romaw_SetBevelButtonTextAlignment, ROMLIB_CARBON_PPC_FRAME, 0x281,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonTextPlacement", carbon_romaw_SetBevelButtonTextPlacement, ROMLIB_CARBON_PPC_FRAME, 0x268,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetBevelButtonTransform", carbon_control_icon_transform, ROMLIB_CARBON_PPC_FRAME, 0x278, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetImageWellTransform", carbon_control_icon_transform, ROMLIB_CARBON_PPC_FRAME, 0x27e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DumpControlHierarchy", carbon_DumpControlHierarchy, ROMLIB_CARBON_PPC_FRAME, 0x279, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateRootControl", carbon_romaw_CreateRootControl, ROMLIB_CARBON_PPC_FRAME, 0x25d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetRootControl", carbon_romaw_GetRootControl, ROMLIB_CARBON_PPC_FRAME, 0x285, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EmbedControl", carbon_romaw_EmbedControl, ROMLIB_CARBON_PPC_FRAME, 0x250, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSuperControl", carbon_GetSuperControl, ROMLIB_CARBON_PPC_FRAME, 0x23e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountSubControls", carbon_CountSubControls, ROMLIB_CARBON_PPC_FRAME, 0x243, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedSubControl", carbon_GetIndexedSubControl, ROMLIB_CARBON_PPC_FRAME, 0x22f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetBestControlRect", carbon_GetBestControlRect, ROMLIB_CARBON_PPC_FRAME, 0x291, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlRegion", carbon_GetControlRegion, ROMLIB_CARBON_PPC_FRAME, 0x376, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AutoEmbedControl", carbon_romaw_AutoEmbedControl, ROMLIB_CARBON_PPC_FRAME, 0x288, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlVisibility", carbon_romaw_SetControlVisibility, ROMLIB_CARBON_PPC_FRAME, 0x25c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlColorProc", carbon_SetControlColorProc, ROMLIB_CARBON_PPC_FRAME, 0x36c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetUpControlTextColor", carbon_SetUpControlTextColor, ROMLIB_CARBON_PPC_FRAME, 0x36f, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetUpControlBackground", carbon_SetUpControlBackground, ROMLIB_CARBON_PPC_FRAME, 0x249, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FindControlUnderMouse", carbon_romaw_FindControlUnderMouse, ROMLIB_CARBON_PPC_FRAME, 0x23d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeMenuSeparator", carbon_romaw_DrawThemeMenuSeparator, ROMLIB_CARBON_PPC_FRAME, 0x23b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeMenuItem", carbon_DrawThemeMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x54a90, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeEditTextFrame", carbon_DrawThemeEditTextFrame, ROMLIB_CARBON_PPC_FRAME, 0x545bc, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeGenericWell", carbon_DrawThemeGenericWell, ROMLIB_CARBON_PPC_FRAME, 0x548d4, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemePen", carbon_SetThemePen, ROMLIB_CARBON_PPC_FRAME, 0x5528c, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeBackground", carbon_SetThemeBackground, ROMLIB_CARBON_PPC_FRAME, 0x55320, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemePrimaryGroup", carbon_DrawThemePrimaryGroup, ROMLIB_CARBON_PPC_FRAME, 0x546c4, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeSecondaryGroup", carbon_DrawThemeSecondaryGroup, ROMLIB_CARBON_PPC_FRAME, 0x54748, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeSeparator", carbon_DrawThemeSeparator, ROMLIB_CARBON_PPC_FRAME, 0x547cc, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ApplyThemeBackground", carbon_ApplyThemeBackground, ROMLIB_CARBON_PPC_FRAME, 0x551f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ApplyThemeBackground", appearance_ApplyThemeBackground, ROMLIB_CARBON_PPC_FRAME, 0x2d40, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemeTabPane", carbon_DrawThemeTabPane, ROMLIB_CARBON_PPC_FRAME, 0x54b44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTabPane", appearance_DrawThemeTabPane, ROMLIB_CARBON_PPC_FRAME, 0x3320, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeButtonBackgroundBounds", carbon_GetThemeButtonBackgroundBounds, ROMLIB_CARBON_PPC_FRAME, 0x289,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeButtonContentBounds", carbon_GetThemeButtonContentBounds, ROMLIB_CARBON_PPC_FRAME, 0x244, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeButtonRegion", carbon_GetThemeButtonRegion, ROMLIB_CARBON_PPC_FRAME, 0x280, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTabRegion", carbon_GetThemeTabRegion, ROMLIB_CARBON_PPC_FRAME, 0x287, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyThemeIdentifier", carbon_CopyThemeIdentifier, ROMLIB_CARBON_PPC_FRAME, 0x554e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeWindowRegion", carbon_GetThemeWindowRegion, ROMLIB_CARBON_PPC_FRAME, 0x54bc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeWindowRegionHit", carbon_GetThemeWindowRegionHit, ROMLIB_CARBON_PPC_FRAME, 0x54dc4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemePopupArrow", carbon_DrawThemePopupArrow, ROMLIB_CARBON_PPC_FRAME, 0x55024, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemePopupArrow", appearance_DrawThemePopupArrow, ROMLIB_CARBON_PPC_FRAME, 0x4358, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeMenuBarHeight", carbon_GetThemeMenuBarHeight, ROMLIB_CARBON_PPC_FRAME, 0x259, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowCollapsable", carbon_IsWindowCollapsable, ROMLIB_CARBON_PPC_FRAME, 0x24f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowCollapsed", carbon_IsWindowCollapsed, ROMLIB_CARBON_PPC_FRAME, 0x273, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CollapseWindow", carbon_CollapseWindow, ROMLIB_CARBON_PPC_FRAME, 0x25b, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CollapseAllWindows", carbon_CollapseAllWindows, ROMLIB_CARBON_PPC_FRAME, 0x247, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowFeatures", carbon_GetWindowFeatures, ROMLIB_CARBON_PPC_FRAME, 0x24a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeAccentColors", carbon_GetThemeAccentColors, ROMLIB_CARBON_PPC_FRAME, 0x286, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeFocusRegion", carbon_DrawThemeFocusRegion, ROMLIB_CARBON_PPC_FRAME, 0x251, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuTitleExtra", carbon_GetThemeMenuTitleExtra, ROMLIB_CARBON_PPC_FRAME, 0x28f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuBarShape", carbon_GetThemeMenuBarShape, ROMLIB_CARBON_PPC_FRAME, 0xa87, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuBackgroundRegion", carbon_GetThemeMenuBackgroundRegion, ROMLIB_CARBON_PPC_FRAME, 0x226,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTrackThumbRgn", carbon_GetThemeTrackThumbRgn, ROMLIB_CARBON_PPC_FRAME, 0x22d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HitTestThemeTrack", carbon_HitTestThemeTrack, ROMLIB_CARBON_PPC_FRAME, 0x26b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeProcessMenuHandle", carbon_DrawThemeProcessMenuHandle, ROMLIB_CARBON_PPC_FRAME, 0xa7c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisplayThemeCreditDialog", carbon_DisplayThemeCreditDialog, ROMLIB_CARBON_PPC_FRAME, 0xaa4, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IterateThemes", carbon_IterateThemes, ROMLIB_CARBON_PPC_FRAME, 0x283, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IterateThemeScenarios", carbon_IterateThemeScenarios, ROMLIB_CARBON_PPC_FRAME, 0xaa1, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeButton", carbon_DrawThemeButton, ROMLIB_CARBON_PPC_FRAME, 0x28a, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTab", carbon_DrawThemeTab, ROMLIB_CARBON_PPC_FRAME, 0x236, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTrackTickMarks", carbon_DrawThemeTrackTickMarks, ROMLIB_CARBON_PPC_FRAME, 0x256, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTrack", carbon_DrawThemeTrack, ROMLIB_CARBON_PPC_FRAME, 0x25a, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeScrollBarArrows", carbon_DrawThemeScrollBarArrows, ROMLIB_CARBON_PPC_FRAME, 0x254, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeMenuBarBackground", carbon_DrawThemeMenuBarBackground, ROMLIB_CARBON_PPC_FRAME, 0x54960, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeMenuTitle", carbon_DrawThemeMenuTitle, ROMLIB_CARBON_PPC_FRAME, 0x549ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeWindowFrame", carbon_DrawThemeWindowFrame, ROMLIB_CARBON_PPC_FRAME, 0x54c74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTitleBarWidget", carbon_DrawThemeTitleBarWidget, ROMLIB_CARBON_PPC_FRAME, 0x54d20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeChasingArrows", carbon_DrawThemeChasingArrows, ROMLIB_CARBON_PPC_FRAME, 0x54f88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeStandaloneGrowBox", carbon_DrawThemeStandaloneGrowBox, ROMLIB_CARBON_PPC_FRAME, 0x550c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeStandaloneNoGrowBox", carbon_DrawThemeStandaloneNoGrowBox, ROMLIB_CARBON_PPC_FRAME, 0x5515c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeMenuBackground", carbon_DrawThemeMenuBackground, ROMLIB_CARBON_PPC_FRAME, 0x262, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTickMark", carbon_DrawThemeTickMark, ROMLIB_CARBON_PPC_FRAME, 0x54f04, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTickMark", carbon_DrawThemeTickMark, ROMLIB_CARBON_PPC_FRAME, 0x3e78, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemeScrollBarDelimiters", carbon_DrawThemeScrollBarDelimiters, ROMLIB_CARBON_PPC_FRAME, 0x54e70, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeScrollBarDelimiters", appearance_DrawThemeScrollBarDelimiters, ROMLIB_CARBON_PPC_FRAME, 0xa538,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"IsThemeInColor", carbon_IsThemeInColor, ROMLIB_CARBON_PPC_FRAME, 0x270, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RegisterAppearanceClient", carbon_RegisterAppearanceClient, ROMLIB_CARBON_PPC_FRAME, 0x229, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"UnregisterAppearanceClient", carbon_UnregisterAppearanceClient, ROMLIB_CARBON_PPC_FRAME, 0x253, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"IsAppearanceClient", carbon_IsAppearanceClient, ROMLIB_CARBON_PPC_FRAME, 0x27c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeScrollBarThumbStyle", carbon_GetThemeScrollBarThumbStyle, ROMLIB_CARBON_PPC_FRAME, 0x290, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeScrollBarArrowStyle", carbon_GetThemeScrollBarArrowStyle, ROMLIB_CARBON_PPC_FRAME, 0x27d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeCheckBoxStyle", carbon_GetThemeCheckBoxStyle, ROMLIB_CARBON_PPC_FRAME, 0x258, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeSoundMask", carbon_GetThemeSoundMask, ROMLIB_CARBON_PPC_FRAME, 0xa86, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"AreThemeSoundsEnabled", carbon_AreThemeSoundsEnabled, ROMLIB_CARBON_PPC_FRAME, 0xa80, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeSoundPanningSpread", carbon_GetThemeSoundPanningSpread, ROMLIB_CARBON_PPC_FRAME, 0xa9a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeScrollBarThumbStyle", carbon_SetThemeScrollBarThumbStyle, ROMLIB_CARBON_PPC_FRAME, 0xa88, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeScrollBarArrowStyle", carbon_SetThemeScrollBarArrowStyle, ROMLIB_CARBON_PPC_FRAME, 0xaa0, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeCheckBoxStyle", carbon_SetThemeCheckBoxStyle, ROMLIB_CARBON_PPC_FRAME, 0xa83, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"RecordAnimationTimeout", carbon_RecordAnimationTimeout, ROMLIB_CARBON_PPC_FRAME, 0xa82, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeSoundPanningSpread", carbon_SetThemeSoundPanningSpread, ROMLIB_CARBON_PPC_FRAME, 0xa8c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemePlaylist", carbon_GetThemePlaylist, ROMLIB_CARBON_PPC_FRAME, 0xa9e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemePlaylist", carbon_SetThemePlaylist, ROMLIB_CARBON_PPC_FRAME, 0xaa3, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeSoundsEnabled", carbon_SetThemeSoundsEnabled, ROMLIB_CARBON_PPC_FRAME, 0xaa2, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeSoundMask", carbon_SetThemeSoundMask, ROMLIB_CARBON_PPC_FRAME, 0xa89, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"PlayThemeSound", carbon_PlayThemeSound, ROMLIB_CARBON_PPC_FRAME, 0x272, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"PlayThemeControlSound", carbon_PlayThemeControlSound, ROMLIB_CARBON_PPC_FRAME, 0xa9d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"BeginThemeDragSound", carbon_BeginThemeDragSound, ROMLIB_CARBON_PPC_FRAME, 0x22c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"BeginThemeDragIndicatorSound", carbon_BeginThemeDragIndicatorSound, ROMLIB_CARBON_PPC_FRAME, 0xa85,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"EndThemeDragSound", carbon_EndThemeDragSound, ROMLIB_CARBON_PPC_FRAME, 0x255, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"IsValidAppearanceFileType", carbon_IsValidAppearanceFileType, ROMLIB_CARBON_PPC_FRAME, 0x24d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetAppearance", carbon_GetAppearance, ROMLIB_CARBON_PPC_FRAME, 0xa9b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetAppearance", carbon_SetAppearance, ROMLIB_CARBON_PPC_FRAME, 0xaa5, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetTheme", carbon_GetTheme, ROMLIB_CARBON_PPC_FRAME, 0x263, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetTheme", carbon_SetTheme, ROMLIB_CARBON_PPC_FRAME, 0x225, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetUserScenarioFileName", carbon_GetUserScenarioFileName, ROMLIB_CARBON_PPC_FRAME, 0xa8b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SaveUserScenario", carbon_SaveUserScenario, ROMLIB_CARBON_PPC_FRAME, 0xa7d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DeleteUserScenario", carbon_DeleteUserScenario, ROMLIB_CARBON_PPC_FRAME, 0xa9f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScenario", carbon_GetScenario, ROMLIB_CARBON_PPC_FRAME, 0xa8f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetScenario", carbon_SetScenario, ROMLIB_CARBON_PPC_FRAME, 0xa8d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeTextColor", carbon_GetThemeTextColor, ROMLIB_CARBON_PPC_FRAME, 0x28b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeTextColorForWindow", carbon_SetThemeTextColorForWindow, ROMLIB_CARBON_PPC_FRAME, 0x28c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeBackgroundForWindow", carbon_SetThemeBackgroundForWindow, ROMLIB_CARBON_PPC_FRAME, 0xa7b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"CanThemeDrawOnAllMonitors", carbon_CanThemeDrawOnAllMonitors, ROMLIB_CARBON_PPC_FRAME, 0xa95, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"IsThemeCreditDialogAvailable", carbon_IsThemeCreditDialogAvailable, ROMLIB_CARBON_PPC_FRAME, 0xa7e,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetHighlightColor", carbon_SetHighlightColor, ROMLIB_CARBON_PPC_FRAME, 0xaa7, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"CountThemeVariants", carbon_CountThemeVariants, ROMLIB_CARBON_PPC_FRAME, 0xa97, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeMetric", carbon_GetThemeMetric, ROMLIB_CARBON_PPC_FRAME, 0x52e84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeListBoxFrame", carbon_DrawThemeListBoxFrame, ROMLIB_CARBON_PPC_FRAME, 0x54640, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeModelessDialogFrame", carbon_DrawThemeModelessDialogFrame, ROMLIB_CARBON_PPC_FRAME, 0x54850, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeListBoxFrame", carbon_DrawThemeListBoxFrame, ROMLIB_CARBON_PPC_FRAME, 0x38d78, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemeModelessDialogFrame", carbon_DrawThemeModelessDialogFrame, ROMLIB_CARBON_PPC_FRAME, 0x38cf8,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeStandaloneGrowBoxBounds", carbon_GetThemeStandaloneGrowBoxBounds, ROMLIB_CARBON_PPC_FRAME, 0x5437c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeStandaloneGrowBoxBounds", carbon_GetThemeStandaloneGrowBoxBounds, ROMLIB_CARBON_PPC_FRAME, 0x42a4,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeTrackBounds", carbon_GetThemeTrackBounds, ROMLIB_CARBON_PPC_FRAME, 0x25e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTrackDragRect", carbon_GetThemeTrackDragRect, ROMLIB_CARBON_PPC_FRAME, 0x237, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTrackThumbPositionFromOffset", carbon_GetThemeTrackThumbPositionFromOffset, ROMLIB_CARBON_PPC_FRAME,
     0x228, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTrackThumbPositionFromRegion", carbon_GetThemeTrackThumbPositionFromRegion, ROMLIB_CARBON_PPC_FRAME,
     0x242, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTrackLiveValue", carbon_GetThemeTrackLiveValue, ROMLIB_CARBON_PPC_FRAME, 0x26c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeScrollBarTrackRect", carbon_GetThemeScrollBarTrackRect, ROMLIB_CARBON_PPC_FRAME, 0x294, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HitTestThemeScrollBarArrows", carbon_HitTestThemeScrollBarArrows, ROMLIB_CARBON_PPC_FRAME, 0x26d, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuTitleOffset", carbon_GetThemeMenuTitleOffset, ROMLIB_CARBON_PPC_FRAME, 0xaa6, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMinimumDepth", appearance_GetThemeMinimumDepth, ROMLIB_CARBON_PPC_FRAME, 0x3284, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeRecommendedDepth", appearance_GetThemeRecommendedDepth, ROMLIB_CARBON_PPC_FRAME, 0x32b8, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeDrawingState", carbon_GetThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x540c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NormalizeThemeDrawingState", carbon_NormalizeThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x54190, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeDrawingState", carbon_SetThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x54220, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThemeDrawingState", carbon_DisposeThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x542dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeDrawingState", carbon_GetThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x13e9c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"NormalizeThemeDrawingState", carbon_NormalizeThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x13f24, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetThemeDrawingState", carbon_SetThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x13f50, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DisposeThemeDrawingState", carbon_DisposeThemeDrawingState, ROMLIB_CARBON_PPC_FRAME, 0x13fc4, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemeWindowHeader", carbon_DrawThemeWindowHeader, ROMLIB_CARBON_PPC_FRAME, 0x54430, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeWindowListViewHeader", carbon_DrawThemeWindowListViewHeader, ROMLIB_CARBON_PPC_FRAME, 0x544b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemePlacard", carbon_DrawThemePlacard, ROMLIB_CARBON_PPC_FRAME, 0x54538, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeWindowBackground", carbon_SetThemeWindowBackground, ROMLIB_CARBON_PPC_FRAME, 0x553b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeBrushAsColor", carbon_GetThemeBrushAsColor, ROMLIB_CARBON_PPC_FRAME, 0x55448, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeWindowHeader", carbon_DrawThemeWindowHeader, ROMLIB_CARBON_PPC_FRAME, 0x38c38, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemeWindowListViewHeader", carbon_DrawThemeWindowListViewHeader, ROMLIB_CARBON_PPC_FRAME, 0x38c78,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DrawThemePlacard", carbon_DrawThemePlacard, ROMLIB_CARBON_PPC_FRAME, 0x38cb8, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetThemeWindowBackground", carbon_SetThemeWindowBackground, ROMLIB_CARBON_PPC_FRAME, 0x38bf4, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeBrushAsColor", appearance_GetThemeBrushAsColor, ROMLIB_CARBON_PPC_FRAME, 0x2b88, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetThemeVariantList", carbon_GetThemeVariantList, ROMLIB_CARBON_PPC_FRAME, 0xa8e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"IterateThemeVariants", carbon_IterateThemeVariants, ROMLIB_CARBON_PPC_FRAME, 0xa9c, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetIndThemeVariant", carbon_GetIndThemeVariant, ROMLIB_CARBON_PPC_FRAME, 0xa7a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"GetThemeVariantByName", carbon_GetThemeVariantByName, ROMLIB_CARBON_PPC_FRAME, 0xa93, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"SetThemeTextColor", carbon_romaw_SetThemeTextColor, ROMLIB_CARBON_PPC_FRAME, 0x24b, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawControlInCurrentPort", carbon_romaw_DrawControlInCurrentPort, ROMLIB_CARBON_PPC_FRAME, 0x232, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeFocusRect", carbon_romaw_DrawThemeFocusRect, ROMLIB_CARBON_PPC_FRAME, 0x282, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuSeparatorHeight", carbon_romaw_GetThemeMenuSeparatorHeight, ROMLIB_CARBON_PPC_FRAME, 0x22e,
     "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeMenuItemExtra", carbon_romaw_GetThemeMenuItemExtra, ROMLIB_CARBON_PPC_FRAME, 0x235, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMCreateFontIterator", carbon_FMCreateFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x40a, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMResetFontIterator", carbon_FMResetFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x40e, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMDisposeFontIterator", carbon_FMDisposeFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x408, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetNextFont", carbon_FMGetNextFont, ROMLIB_CARBON_PPC_FRAME, 0x406, "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMActivateFonts", carbon_FMActivateFonts, ROMLIB_CARBON_PPC_FRAME, 0x403, "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMDeactivateFonts", carbon_FMDeactivateFonts, ROMLIB_CARBON_PPC_FRAME, 0x417, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetGeneration", carbon_FMGetGeneration, ROMLIB_CARBON_PPC_FRAME, 0x405, "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFamilyTextEncoding", carbon_FMGetFontFamilyTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x404, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFamilyGeneration", carbon_FMGetFontFamilyGeneration, ROMLIB_CARBON_PPC_FRAME, 0x409, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontContainer", carbon_FMGetFontContainer, ROMLIB_CARBON_PPC_FRAME, 0x413, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"AGComputeByteCapacity", carbon_AGComputeByteCapacity, ROMLIB_CARBON_PPC_FRAME, 0x44, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGComputeIncrementalCapacity", carbon_AGComputeIncrementalCapacity, ROMLIB_CARBON_PPC_FRAME, 0xb0, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGPrepare", carbon_AGPrepare, ROMLIB_CARBON_PPC_FRAME, 0x118, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGAddAttribute", carbon_AGAddAttribute, ROMLIB_CARBON_PPC_FRAME, 0x134, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGFindAttribute", carbon_AGFindAttribute, ROMLIB_CARBON_PPC_FRAME, 0x218, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGComputeChecksum", carbon_AGComputeChecksum, ROMLIB_CARBON_PPC_FRAME, 0x280, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGGetLength", carbon_AGGetLength, ROMLIB_CARBON_PPC_FRAME, 0x2ac, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGGetChecksum", carbon_AGGetChecksum, ROMLIB_CARBON_PPC_FRAME, 0x2b4, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGGetType", carbon_AGGetType, ROMLIB_CARBON_PPC_FRAME, 0x2bc, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountFontObjects", carbon_FOCountFontObjects, ROMLIB_CARBON_PPC_FRAME, 0x870, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontObject", carbon_FOGetFontObject, ROMLIB_CARBON_PPC_FRAME, 0x8cc, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindFontObjectFromID", carbon_FOFindFontObjectFromID, ROMLIB_CARBON_PPC_FRAME, 0x938, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontID", carbon_FOGetFontID, ROMLIB_CARBON_PPC_FRAME, 0x74, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFormat", carbon_FOGetFormat, ROMLIB_CARBON_PPC_FRAME, 0xf8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetDirectory", carbon_FOGetDirectory, ROMLIB_CARBON_PPC_FRAME, 0x7c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOReleaseDirectory", carbon_FOReleaseDirectory, ROMLIB_CARBON_PPC_FRAME, 0xb8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetTable", carbon_FOGetTable, ROMLIB_CARBON_PPC_FRAME, 0x684, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindTable", carbon_FOFindTable, ROMLIB_CARBON_PPC_FRAME, 0x658, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetTableParts", carbon_FOGetTableParts, ROMLIB_CARBON_PPC_FRAME, 0x524, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindTableParts", carbon_FOFindTableParts, ROMLIB_CARBON_PPC_FRAME, 0x5f8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOReleaseTable", carbon_FOReleaseTable, ROMLIB_CARBON_PPC_FRAME, 0x7a0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOReadTableBytes", carbon_FOReadTableBytes, ROMLIB_CARBON_PPC_FRAME, 0x6b0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyName", carbon_FOGetFontFamilyName, ROMLIB_CARBON_PPC_FRAME, 0x5b48, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyFromName", carbon_FOGetFontFamilyFromName, ROMLIB_CARBON_PPC_FRAME, 0x5adc, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyTextEncoding", carbon_FOGetFontFamilyTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x5c0c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFromFontFamilyInstance", carbon_FOGetFontFromFontFamilyInstance, ROMLIB_CARBON_PPC_FRAME, 0x5f70,
     "FontObjects", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyInstanceFromFont", carbon_FOGetFontFamilyInstanceFromFont, ROMLIB_CARBON_PPC_FRAME, 0x60f8,
     "FontObjects", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCreateFontIterator", carbon_FOCreateFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x547c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOResetFontIterator", carbon_FOResetFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x551c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FODisposeFontIterator", carbon_FODisposeFontIterator, ROMLIB_CARBON_PPC_FRAME, 0x54f0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetNextFont", carbon_FOGetNextFont, ROMLIB_CARBON_PPC_FRAME, 0x559c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCreateFontFamilyIterator", carbon_FOCreateFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x4ca0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOResetFontFamilyIterator", carbon_FOResetFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x50b4, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FODisposeFontFamilyIterator", carbon_FODisposeFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x4e20, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetNextFontFamily", carbon_FOGetNextFontFamily, ROMLIB_CARBON_PPC_FRAME, 0x4d14, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCreateFontFamilyInstanceIterator", carbon_FOCreateFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x56f8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOResetFontFamilyInstanceIterator", carbon_FOResetFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x5844, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FODisposeFontFamilyInstanceIterator", carbon_FODisposeFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x5818, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetNextFontFamilyInstance", carbon_FOGetNextFontFamilyInstance, ROMLIB_CARBON_PPC_FRAME, 0x5970, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountTables", carbon_FOCountTables, ROMLIB_CARBON_PPC_FRAME, 0x2dc, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontTableDirectory", carbon_FOGetFontTableDirectory, ROMLIB_CARBON_PPC_FRAME, 0x5cf0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontTable", carbon_FOGetFontTable, ROMLIB_CARBON_PPC_FRAME, 0x5dc0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetTableTag", carbon_FOGetTableTag, ROMLIB_CARBON_PPC_FRAME, 0x324, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindTableIndex", carbon_FOFindTableIndex, ROMLIB_CARBON_PPC_FRAME, 0x3b8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetName", carbon_FOGetName, ROMLIB_CARBON_PPC_FRAME, 0x1824, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindName", carbon_FOFindName, ROMLIB_CARBON_PPC_FRAME, 0x1644, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOMatchName", carbon_FOMatchName, ROMLIB_CARBON_PPC_FRAME, 0x19a8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountNames", carbon_FOCountNames, ROMLIB_CARBON_PPC_FRAME, 0x1590, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountVariations", carbon_FOCountVariations, ROMLIB_CARBON_PPC_FRAME, 0x25b8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountEncodings", carbon_FOCountEncodings, ROMLIB_CARBON_PPC_FRAME, 0x1b60, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindEncoding", carbon_FOFindEncoding, ROMLIB_CARBON_PPC_FRAME, 0x1e70, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetHighByteArrayForScript", carbon_GetHighByteArrayForScript, ROMLIB_CARBON_PPC_FRAME, 0x2704, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOApplyEncoding", carbon_FOApplyEncoding, ROMLIB_CARBON_PPC_FRAME, 0x2058, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetSpecialGlyphIDs", carbon_FOGetSpecialGlyphIDs, ROMLIB_CARBON_PPC_FRAME, 0x23d8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyCount", carbon_FOGetFontFamilyCount, ROMLIB_CARBON_PPC_FRAME, 0x4e4c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetEncoding", carbon_FOGetEncoding, ROMLIB_CARBON_PPC_FRAME, 0x1c14, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFontObjectFromRsrcKey", carbon_FOFontObjectFromRsrcKey, ROMLIB_CARBON_PPC_FRAME, 0xa5c8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetStorageReference", carbon_FOGetStorageReference, ROMLIB_CARBON_PPC_FRAME, 0xa760, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOActivateFonts", carbon_FOActivateFonts, ROMLIB_CARBON_PPC_FRAME, 0xa7b0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FODeactivateFonts", carbon_FODeactivateFonts, ROMLIB_CARBON_PPC_FRAME, 0xa858, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOActivateFontFile", carbon_FOActivateFontFile, ROMLIB_CARBON_PPC_FRAME, 0xa474, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FODeactivateFontFile", carbon_FODeactivateFontFile, ROMLIB_CARBON_PPC_FRAME, 0xa540, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FORegisterFontsInFile", carbon_FORegisterFontsInFile, ROMLIB_CARBON_PPC_FRAME, 0xa30c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOUnregisterFontsInFile", carbon_FOUnregisterFontsInFile, ROMLIB_CARBON_PPC_FRAME, 0xa3c8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOFindFontObjectsFromFile", carbon_FOFindFontObjectsFromFile, ROMLIB_CARBON_PPC_FRAME, 0xcec, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontContainer", carbon_FOGetFontContainer, ROMLIB_CARBON_PPC_FRAME, 0x4420, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetUnitsPerEm", carbon_FOGetUnitsPerEm, ROMLIB_CARBON_PPC_FRAME, 0x2650, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOCountGlyphs", carbon_FOCountGlyphs, ROMLIB_CARBON_PPC_FRAME, 0x268c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetMinRealFontSize", carbon_FOGetMinRealFontSize, ROMLIB_CARBON_PPC_FRAME, 0x26c8, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetGeneration", carbon_FOGetGeneration, ROMLIB_CARBON_PPC_FRAME, 0x48f0, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontGeneration", carbon_FOGetFontGeneration, ROMLIB_CARBON_PPC_FRAME, 0x456c, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FOGetFontFamilyGeneration", carbon_FOGetFontFamilyGeneration, ROMLIB_CARBON_PPC_FRAME, 0x42ec, "FontObjects",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGSetType", carbon_AGSetType, ROMLIB_CARBON_PPC_FRAME, 0x2c4, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGSetTag", carbon_AGSetTag, ROMLIB_CARBON_PPC_FRAME, 0x2ec, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGIdentical", carbon_AGIdentical, ROMLIB_CARBON_PPC_FRAME, 0x384, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGCongruent", carbon_AGCongruent, ROMLIB_CARBON_PPC_FRAME, 0x3cc, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGBeginIteration", carbon_AGBeginIteration, ROMLIB_CARBON_PPC_FRAME, 0x500, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AGNextAttribute", carbon_AGNextAttribute, ROMLIB_CARBON_PPC_FRAME, 0x528, "AttributeGroup",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"ICAObjectSendMessage", carbon_ICAObjectSendMessage, ROMLIB_CARBON_PPC_FRAME, 0x467, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICARegisterEventNotification", carbon_ICARegisterEventNotification, ROMLIB_CARBON_PPC_FRAME, 0x460,
     "ImageCaptureLib", ROMLIB_CARBON_PPC_ONLY},
    {"ICADownloadFile", carbon_ICADownloadFile, ROMLIB_CARBON_PPC_FRAME, 0x46d, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetDeviceList", carbon_ICAGetDeviceList, ROMLIB_CARBON_PPC_FRAME, 0x471, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICDNewObject", carbon_ICDNewObject, ROMLIB_CARBON_PPC_FRAME, 0x470, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICDDisposeObject", carbon_ICDDisposeObject, ROMLIB_CARBON_PPC_FRAME, 0x46e, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetChildCount", carbon_ICAGetChildCount, ROMLIB_CARBON_PPC_FRAME, 0x45b, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetNthChild", carbon_ICAGetNthChild, ROMLIB_CARBON_PPC_FRAME, 0x46f, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetObjectInfo", carbon_ICAGetObjectInfo, ROMLIB_CARBON_PPC_FRAME, 0x459, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetRootOfObject", carbon_ICAGetRootOfObject, ROMLIB_CARBON_PPC_FRAME, 0x469, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetParentOfObject", carbon_ICAGetParentOfObject, ROMLIB_CARBON_PPC_FRAME, 0x464, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetObjectRefCon", carbon_ICAGetObjectRefCon, ROMLIB_CARBON_PPC_FRAME, 0x468, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICASetObjectRefCon", carbon_ICASetObjectRefCon, ROMLIB_CARBON_PPC_FRAME, 0x462, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetPropertyRefCon", carbon_ICAGetPropertyRefCon, ROMLIB_CARBON_PPC_FRAME, 0x463, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICASetPropertyRefCon", carbon_ICASetPropertyRefCon, ROMLIB_CARBON_PPC_FRAME, 0x46a, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetPropertyByType", carbon_ICAGetPropertyByType, ROMLIB_CARBON_PPC_FRAME, 0x45c, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICASetPropertyData", carbon_ICASetPropertyData, ROMLIB_CARBON_PPC_FRAME, 0x465, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetPropertyData", carbon_ICAGetPropertyData, ROMLIB_CARBON_PPC_FRAME, 0x45e, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetParentOfProperty", carbon_ICAGetParentOfProperty, ROMLIB_CARBON_PPC_FRAME, 0x46c, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICDDisposeProperty", carbon_ICDDisposeProperty, ROMLIB_CARBON_PPC_FRAME, 0x466, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICDNewProperty", carbon_ICDNewProperty, ROMLIB_CARBON_PPC_FRAME, 0x45a, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetRootOfProperty", carbon_ICAGetRootOfProperty, ROMLIB_CARBON_PPC_FRAME, 0x45d, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetPropertyCount", carbon_ICAGetPropertyCount, ROMLIB_CARBON_PPC_FRAME, 0x45f, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetPropertyInfo", carbon_ICAGetPropertyInfo, ROMLIB_CARBON_PPC_FRAME, 0x461, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAGetNthProperty", carbon_ICAGetNthProperty, ROMLIB_CARBON_PPC_FRAME, 0x46b, "ImageCaptureLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRPutLanguageObjectIntoHandle", carbon_SRPutLanguageObjectIntoHandle, ROMLIB_CARBON_PPC_FRAME, 0x95f, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRPutLanguageObjectIntoDataFile", carbon_SRPutLanguageObjectIntoDataFile, ROMLIB_CARBON_PPC_FRAME, 0x981, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewLanguageObjectFromHandle", carbon_SRNewLanguageObjectFromHandle, ROMLIB_CARBON_PPC_FRAME, 0x966, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewLanguageObjectFromDataFile", carbon_SRNewLanguageObjectFromDataFile, ROMLIB_CARBON_PPC_FRAME, 0x974, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewRecognizer", carbon_SRNewRecognizer, ROMLIB_CARBON_PPC_FRAME, 0x96a, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSetLanguageModel", carbon_SRSetLanguageModel, ROMLIB_CARBON_PPC_FRAME, 0x96d, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRGetLanguageModel", carbon_SRGetLanguageModel, ROMLIB_CARBON_PPC_FRAME, 0x97f, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSpeakText", carbon_SRSpeakText, ROMLIB_CARBON_PPC_FRAME, 0x968, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRStopSpeech", carbon_SRStopSpeech, ROMLIB_CARBON_PPC_FRAME, 0x979, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSpeechBusy", carbon_SRSpeechBusy, ROMLIB_CARBON_PPC_FRAME, 0x96f, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRStartListening", carbon_SRStartListening, ROMLIB_CARBON_PPC_FRAME, 0x976, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRStopListening", carbon_SRStopListening, ROMLIB_CARBON_PPC_FRAME, 0x962, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRContinueRecognition", carbon_SRContinueRecognition, ROMLIB_CARBON_PPC_FRAME, 0x969, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRCancelRecognition", carbon_SRCancelRecognition, ROMLIB_CARBON_PPC_FRAME, 0x961, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRIdle", carbon_SRIdle, ROMLIB_CARBON_PPC_FRAME, 0x963, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SROpenRecognitionSystem", carbon_SROpenRecognitionSystem, ROMLIB_CARBON_PPC_FRAME, 0x982, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRCloseRecognitionSystem", carbon_SRCloseRecognitionSystem, ROMLIB_CARBON_PPC_FRAME, 0x95e, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewLanguageModel", carbon_SRNewLanguageModel, ROMLIB_CARBON_PPC_FRAME, 0x965, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewPath", carbon_SRNewPath, ROMLIB_CARBON_PPC_FRAME, 0x96b, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewPhrase", carbon_SRNewPhrase, ROMLIB_CARBON_PPC_FRAME, 0x983, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRNewWord", carbon_SRNewWord, ROMLIB_CARBON_PPC_FRAME, 0x96c, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRGetReference", carbon_SRGetReference, ROMLIB_CARBON_PPC_FRAME, 0x97b, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRReleaseObject", carbon_SRReleaseObject, ROMLIB_CARBON_PPC_FRAME, 0x97a, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRAddLanguageObject", carbon_SRAddLanguageObject, ROMLIB_CARBON_PPC_FRAME, 0x97d, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRAddText", carbon_SRAddText, ROMLIB_CARBON_PPC_FRAME, 0x967, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRRemoveLanguageObject", carbon_SRRemoveLanguageObject, ROMLIB_CARBON_PPC_FRAME, 0x972, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SREmptyLanguageObject", carbon_SREmptyLanguageObject, ROMLIB_CARBON_PPC_FRAME, 0x971, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRChangeLanguageObject", carbon_SRChangeLanguageObject, ROMLIB_CARBON_PPC_FRAME, 0x97c, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRCountItems", carbon_SRCountItems, ROMLIB_CARBON_PPC_FRAME, 0x975, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRGetIndexedItem", carbon_SRGetIndexedItem, ROMLIB_CARBON_PPC_FRAME, 0x96e, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSetIndexedItem", carbon_SRSetIndexedItem, ROMLIB_CARBON_PPC_FRAME, 0x964, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRRemoveIndexedItem", carbon_SRRemoveIndexedItem, ROMLIB_CARBON_PPC_FRAME, 0x980, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRGetProperty", carbon_SRGetProperty, ROMLIB_CARBON_PPC_FRAME, 0x984, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSetProperty", carbon_SRSetProperty, ROMLIB_CARBON_PPC_FRAME, 0x97e, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCCreateSearchSession", carbon_FBCCreateSearchSession, ROMLIB_CARBON_PPC_FRAME, 0x3fa, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCCloneSearchSession", carbon_FBCCloneSearchSession, ROMLIB_CARBON_PPC_FRAME, 0x3f5, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCDestroySearchSession", carbon_FBCDestroySearchSession, ROMLIB_CARBON_PPC_FRAME, 0x3fc, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCSetSessionVolumes", carbon_FBCSetSessionVolumes, ROMLIB_CARBON_PPC_FRAME, 0x3eb, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCAddAllVolumesToSession", carbon_FBCAddAllVolumesToSession, ROMLIB_CARBON_PPC_FRAME, 0x3f3, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCAddVolumeToSession", carbon_FBCAddVolumeToSession, ROMLIB_CARBON_PPC_FRAME, 0x3fb, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCRemoveVolumeFromSession", carbon_FBCRemoveVolumeFromSession, ROMLIB_CARBON_PPC_FRAME, 0x3f2, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetSessionVolumeCount", carbon_FBCGetSessionVolumeCount, ROMLIB_CARBON_PPC_FRAME, 0x3e8, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetSessionVolumes", carbon_FBCGetSessionVolumes, ROMLIB_CARBON_PPC_FRAME, 0x3f9, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCVolumeIsIndexed", carbon_FBCVolumeIsIndexed, ROMLIB_CARBON_PPC_FRAME, 0x3f7, "Find by Content", ROMLIB_CARBON_PPC_ONLY},
    {"FBCVolumeIndexPhysicalSize", carbon_FBCVolumeIndexPhysicalSize, ROMLIB_CARBON_PPC_FRAME, 0x3e7, "Find by Content", ROMLIB_CARBON_PPC_ONLY},
    {"FBCVolumeIndexTimeStamp", carbon_FBCVolumeIndexTimeStamp, ROMLIB_CARBON_PPC_FRAME, 0x3e9, "Find by Content", ROMLIB_CARBON_PPC_ONLY},
    {"FBCVolumeIsRemote", carbon_FBCVolumeIsRemote, ROMLIB_CARBON_PPC_FRAME, 0x3f0, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCSetCallback", carbon_FBCSetCallback, ROMLIB_CARBON_PPC_FRAME, 0x3f8, "Find by Content", ROMLIB_CARBON_PPC_ONLY},
    {"FBCSetHeapReservation", carbon_FBCSetHeapReservation, ROMLIB_CARBON_PPC_FRAME, 0x3ed, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCSummarize", carbon_FBCSummarize, ROMLIB_CARBON_PPC_FRAME, 0x3fe, "Find by Content", ROMLIB_CARBON_PPC_ONLY},
    {"FBCDoQuerySearch", carbon_FBCDoQuerySearch, ROMLIB_CARBON_PPC_FRAME, 0x3ea, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetHitCount", carbon_FBCGetHitCount, ROMLIB_CARBON_PPC_FRAME, 0x3f1, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetHitDocument", carbon_FBCGetHitDocument, ROMLIB_CARBON_PPC_FRAME, 0x3ee, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetHitScore", carbon_FBCGetHitScore, ROMLIB_CARBON_PPC_FRAME, 0x3ec, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCReleaseSessionHits", carbon_FBCReleaseSessionHits, ROMLIB_CARBON_PPC_FRAME, 0x3e5, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetMatchedWords", carbon_FBCGetMatchedWords, ROMLIB_CARBON_PPC_FRAME, 0x3fd, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCGetTopicWords", carbon_FBCGetTopicWords, ROMLIB_CARBON_PPC_FRAME, 0x3f6, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCDestroyWordList", carbon_FBCDestroyWordList, ROMLIB_CARBON_PPC_FRAME, 0x3f4, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCDoExampleSearch", carbon_FBCDoExampleSearch, ROMLIB_CARBON_PPC_FRAME, 0x3ef, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"FBCBlindExampleSearch", carbon_FBCBlindExampleSearch, ROMLIB_CARBON_PPC_FRAME, 0x3e6, "Find by Content",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMValidImage", carbon_CMValidImage, ROMLIB_CARBON_PPC_FRAME, 0x37d, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMMatchImage", carbon_CMMatchImage, ROMLIB_CARBON_PPC_FRAME, 0x37a, "CSScriptingLib", ROMLIB_CARBON_PPC_ONLY},
    {"CMProofImage", carbon_CMProofImage, ROMLIB_CARBON_PPC_FRAME, 0x37c, "CSScriptingLib", ROMLIB_CARBON_PPC_ONLY},
    {"CMLinkImage", carbon_CMLinkImage, ROMLIB_CARBON_PPC_FRAME, 0x382, "CSScriptingLib", ROMLIB_CARBON_PPC_ONLY},
    {"CMGetImageSpace", carbon_CMGetImageSpace, ROMLIB_CARBON_PPC_FRAME, 0x37e, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMCountImageProfiles", carbon_CMCountImageProfiles, ROMLIB_CARBON_PPC_FRAME, 0x37f, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMGetIndImageProfile", carbon_CMGetIndImageProfile, ROMLIB_CARBON_PPC_FRAME, 0x380, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMEmbedImage", carbon_CMEmbedImage, ROMLIB_CARBON_PPC_FRAME, 0x37b, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMUnembedImage", carbon_CMUnembedImage, ROMLIB_CARBON_PPC_FRAME, 0x379, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMSetIndImageProfile", carbon_CMSetIndImageProfile, ROMLIB_CARBON_PPC_FRAME, 0x381, "CSScriptingLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMLibraryVersion", carbon_DCMLibraryVersion, ROMLIB_CARBON_PPC_FRAME, 0x39a, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LALibraryVersion", carbon_LALibraryVersion, ROMLIB_CARBON_PPC_FRAME, 0x7e9, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InitContextualMenus", carbon_InitContextualMenus, ROMLIB_CARBON_PPC_FRAME, 0x369, "ContextualMenu",
     ROMLIB_CARBON_PPC_ONLY},
    {"ContextualMenuSelect", carbon_ContextualMenuSelect, ROMLIB_CARBON_PPC_FRAME, 0x36a, "ContextualMenu",
     ROMLIB_CARBON_PPC_ONLY},
    {"ProcessIsContextualMenuClient", carbon_ProcessIsContextualMenuClient, ROMLIB_CARBON_PPC_FRAME, 0x36b, "ContextualMenu",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCNewItem", carbon_KCNewItem, ROMLIB_CARBON_PPC_FRAME, 0x801, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCReleaseItem", carbon_KCReleaseItem, ROMLIB_CARBON_PPC_FRAME, 0x80d, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCSetData", carbon_KCSetData, ROMLIB_CARBON_PPC_FRAME, 0x813, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetData", carbon_KCGetData, ROMLIB_CARBON_PPC_FRAME, 0x815, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCSetAttribute", carbon_KCSetAttribute, ROMLIB_CARBON_PPC_FRAME, 0x81a, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetAttribute", carbon_KCGetAttribute, ROMLIB_CARBON_PPC_FRAME, 0x818, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddCallback", carbon_KCAddCallback, ROMLIB_CARBON_PPC_FRAME, 0x7fd, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCRemoveCallback", carbon_KCRemoveCallback, ROMLIB_CARBON_PPC_FRAME, 0x800, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCSetInteractionAllowed", carbon_KCSetInteractionAllowed, ROMLIB_CARBON_PPC_FRAME, 0x80b, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCIsInteractionAllowed", carbon_KCIsInteractionAllowed, ROMLIB_CARBON_PPC_FRAME, 0x7fc, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCMakeKCRefFromFSSpec", carbon_KCMakeKCRefFromFSSpec, ROMLIB_CARBON_PPC_FRAME, 0x80a, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCReleaseKeychain", carbon_KCReleaseKeychain, ROMLIB_CARBON_PPC_FRAME, 0x80c, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetKeychainName", carbon_KCGetKeychainName, ROMLIB_CARBON_PPC_FRAME, 0x7f4, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetStatus", carbon_KCGetStatus, ROMLIB_CARBON_PPC_FRAME, 0x814, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCChangeSettings", carbon_KCChangeSettings, ROMLIB_CARBON_PPC_FRAME, 0x817, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCLock", carbon_KCLock, ROMLIB_CARBON_PPC_FRAME, 0x81d, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCUnlock", carbon_KCUnlock, ROMLIB_CARBON_PPC_FRAME, 0x824, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCCountKeychains", carbon_KCCountKeychains, ROMLIB_CARBON_PPC_FRAME, 0x7fe, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetIndKeychain", carbon_KCGetIndKeychain, ROMLIB_CARBON_PPC_FRAME, 0x827, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetDefaultKeychain", carbon_KCGetDefaultKeychain, ROMLIB_CARBON_PPC_FRAME, 0x806, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCSetDefaultKeychain", carbon_KCSetDefaultKeychain, ROMLIB_CARBON_PPC_FRAME, 0x7ff, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcgetkeychainname", carbon_kcgetkeychainname, ROMLIB_CARBON_PPC_FRAME, 0x80e, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcunlock", carbon_kcunlock, ROMLIB_CARBON_PPC_FRAME, 0x825, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCMakeAliasFromKCRef", carbon_KCMakeAliasFromKCRef, ROMLIB_CARBON_PPC_FRAME, 0x7f8, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCMakeKCRefFromAlias", carbon_KCMakeKCRefFromAlias, ROMLIB_CARBON_PPC_FRAME, 0x7f5, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindFirstItem", carbon_KCFindFirstItem, ROMLIB_CARBON_PPC_FRAME, 0x81f, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindNextItem", carbon_KCFindNextItem, ROMLIB_CARBON_PPC_FRAME, 0x819, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCReleaseSearch", carbon_KCReleaseSearch, ROMLIB_CARBON_PPC_FRAME, 0x822, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetKeychain", carbon_KCGetKeychain, ROMLIB_CARBON_PPC_FRAME, 0x820, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddItem", carbon_KCAddItem, ROMLIB_CARBON_PPC_FRAME, 0x7f6, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCUpdateItem", carbon_KCUpdateItem, ROMLIB_CARBON_PPC_FRAME, 0x805, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCDeleteItem", carbon_KCDeleteItem, ROMLIB_CARBON_PPC_FRAME, 0x803, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCCopyItem", carbon_KCCopyItem, ROMLIB_CARBON_PPC_FRAME, 0x802, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddGenericPassword", carbon_KCAddGenericPassword, ROMLIB_CARBON_PPC_FRAME, 0x81b, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindGenericPassword", carbon_KCFindGenericPassword, ROMLIB_CARBON_PPC_FRAME, 0x816, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcaddgenericpassword", carbon_kcaddgenericpassword, ROMLIB_CARBON_PPC_FRAME, 0x826, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcfindgenericpassword", carbon_kcfindgenericpassword, ROMLIB_CARBON_PPC_FRAME, 0x823, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddAppleSharePassword", carbon_KCAddAppleSharePassword, ROMLIB_CARBON_PPC_FRAME, 0x7f9, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindAppleSharePassword", carbon_KCFindAppleSharePassword, ROMLIB_CARBON_PPC_FRAME, 0x811, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcaddapplesharepassword", carbon_kcaddapplesharepassword, ROMLIB_CARBON_PPC_FRAME, 0x80f, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcfindapplesharepassword", carbon_kcfindapplesharepassword, ROMLIB_CARBON_PPC_FRAME, 0x804, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddInternetPassword", carbon_KCAddInternetPassword, ROMLIB_CARBON_PPC_FRAME, 0x81c, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCAddInternetPasswordWithPath", carbon_KCAddInternetPasswordWithPath, ROMLIB_CARBON_PPC_FRAME, 0x809, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindInternetPassword", carbon_KCFindInternetPassword, ROMLIB_CARBON_PPC_FRAME, 0x7fb, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCFindInternetPasswordWithPath", carbon_KCFindInternetPasswordWithPath, ROMLIB_CARBON_PPC_FRAME, 0x807, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcaddinternetpassword", carbon_kcaddinternetpassword, ROMLIB_CARBON_PPC_FRAME, 0x7f7, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcaddinternetpasswordwithpath", carbon_kcaddinternetpasswordwithpath, ROMLIB_CARBON_PPC_FRAME, 0x808, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcfindinternetpassword", carbon_kcfindinternetpassword, ROMLIB_CARBON_PPC_FRAME, 0x810, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kcfindinternetpasswordwithpath", carbon_kcfindinternetpasswordwithpath, ROMLIB_CARBON_PPC_FRAME, 0x81e, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCCreateKeychain", carbon_KCCreateKeychain, ROMLIB_CARBON_PPC_FRAME, 0x821, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"kccreatekeychain", carbon_kccreatekeychain, ROMLIB_CARBON_PPC_FRAME, 0x812, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KCGetKeychainManagerVersion", carbon_KCGetKeychainManagerVersion, ROMLIB_CARBON_PPC_FRAME, 0x7fa, "KeychainLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMSetDictionaryProperty", carbon_DCMSetDictionaryProperty, ROMLIB_CARBON_PPC_FRAME, 0x3a5, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRDrawText", carbon_SRDrawText, ROMLIB_CARBON_PPC_FRAME, 0x960, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRDrawRecognizedText", carbon_SRDrawRecognizedText, ROMLIB_CARBON_PPC_FRAME, 0x977, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRSpeakAndDrawText", carbon_SRSpeakAndDrawText, ROMLIB_CARBON_PPC_FRAME, 0x978, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRProcessBegin", carbon_SRProcessBegin, ROMLIB_CARBON_PPC_FRAME, 0x973, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SRProcessEnd", carbon_SRProcessEnd, ROMLIB_CARBON_PPC_FRAME, 0x970, "SpeechRecognitionLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AHRegisterHelpBook", carbon_AHRegisterHelpBook, ROMLIB_CARBON_PPC_FRAME, 0xb7b, "AppleHelpLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AHGotoApplicationHelp", carbon_AHGotoApplicationHelp, ROMLIB_CARBON_PPC_FRAME, 0xb7c, "AppleHelpLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AHGotoMainTOC", carbon_AHGotoMainTOC, ROMLIB_CARBON_PPC_FRAME, 0xb7d, "AppleHelpLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AHLookupAnchor", carbon_AHLookupAnchor, ROMLIB_CARBON_PPC_FRAME, 0xb7a, "AppleHelpLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AHSearch", carbon_AHSearch, ROMLIB_CARBON_PPC_FRAME, 0xb79, "AppleHelpLib", ROMLIB_CARBON_PPC_ONLY},
    {"AHGotoPage", carbon_AHGotoPage, ROMLIB_CARBON_PPC_FRAME, 0xb78, "AppleHelpLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterGetInfo", carbon_SoundConverterGetInfo, ROMLIB_CARBON_PPC_FRAME, 0x926, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterSetInfo", carbon_SoundConverterSetInfo, ROMLIB_CARBON_PPC_FRAME, 0x928, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenMixerSoundComponent", carbon_OpenMixerSoundComponent, ROMLIB_CARBON_PPC_FRAME, 0x936, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CloseMixerSoundComponent", carbon_CloseMixerSoundComponent, ROMLIB_CARBON_PPC_FRAME, 0x92c, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentPublicResourceList", carbon_GetComponentPublicResourceList, ROMLIB_CARBON_PPC_FRAME, 0x724,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BatteryStatus", carbon_BatteryStatus, ROMLIB_CARBON_PPC_FRAME, 0x700, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AOff", carbon_AOff, ROMLIB_CARBON_PPC_FRAME, 0x731, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AOn", carbon_AOn, ROMLIB_CARBON_PPC_FRAME, 0x52c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AOnIgnoreModem", carbon_AOnIgnoreModem, ROMLIB_CARBON_PPC_FRAME, 0x508, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BOff", carbon_BOff, ROMLIB_CARBON_PPC_FRAME, 0x710, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BOn", carbon_BOn, ROMLIB_CARBON_PPC_FRAME, 0x535, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBShareSync", carbon_file_PBShareSync, ROMLIB_CARBON_PPC_FRAME, 0x697, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBShareAsync", carbon_file_PBShareAsync, ROMLIB_CARBON_PPC_FRAME, 0x50f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBUnshareSync", carbon_file_PBUnshareSync, ROMLIB_CARBON_PPC_FRAME, 0x526, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBUnshareAsync", carbon_file_PBUnshareAsync, ROMLIB_CARBON_PPC_FRAME, 0x688, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetUGEntrySync", carbon_file_PBGetUGEntrySync, ROMLIB_CARBON_PPC_FRAME, 0x54a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetUGEntryAsync", carbon_file_PBGetUGEntryAsync, ROMLIB_CARBON_PPC_FRAME, 0x552, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetDirAccessAsync", carbon_file_PBHGetDirAccessAsync, ROMLIB_CARBON_PPC_FRAME, 0x6d9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetDirAccessSync", carbon_file_PBHGetDirAccessSync, ROMLIB_CARBON_PPC_FRAME, 0x675, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetDirAccessAsync", carbon_file_PBHSetDirAccessAsync, ROMLIB_CARBON_PPC_FRAME, 0x6c9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetDirAccessSync", carbon_file_PBHSetDirAccessSync, ROMLIB_CARBON_PPC_FRAME, 0x6df, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMapIDAsync", carbon_file_PBHMapIDAsync, ROMLIB_CARBON_PPC_FRAME, 0x7a4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMapIDSync", carbon_file_PBHMapIDSync, ROMLIB_CARBON_PPC_FRAME, 0x6c0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMapNameAsync", carbon_file_PBHMapNameAsync, ROMLIB_CARBON_PPC_FRAME, 0x756, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMapNameSync", carbon_file_PBHMapNameSync, ROMLIB_CARBON_PPC_FRAME, 0x51b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetLogInInfoSync", carbon_file_PBHGetLogInInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x737, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForeignPrivsAsync", carbon_file_PBGetForeignPrivsAsync, ROMLIB_CARBON_PPC_FRAME, 0x583, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForeignPrivsAsync", carbon_file_PBSetForeignPrivsAsync, ROMLIB_CARBON_PPC_FRAME, 0x59e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForeignPrivsSync", carbon_file_PBGetForeignPrivsSync, ROMLIB_CARBON_PPC_FRAME, 0x6bf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForeignPrivsSync", carbon_file_PBSetForeignPrivsSync, ROMLIB_CARBON_PPC_FRAME, 0x7c7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetLogInInfoAsync", carbon_file_PBHGetLogInInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x6a2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSEnabled", carbon_FNSEnabled, ROMLIB_CARBON_PPC_FRAME, 0x41f, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSSysInfoGet", carbon_FNSSysInfoGet, ROMLIB_CARBON_PPC_FRAME, 0x42f, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileClear", carbon_FNSProfileClear, ROMLIB_CARBON_PPC_FRAME, 0x41b, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileCompact", carbon_FNSProfileCompact, ROMLIB_CARBON_PPC_FRAME, 0x42e, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileRemoveIndReference", carbon_FNSProfileRemoveIndReference, ROMLIB_CARBON_PPC_FRAME, 0x41e, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileRemoveReference", carbon_FNSProfileRemoveReference, ROMLIB_CARBON_PPC_FRAME, 0x424, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileAddReference", carbon_FNSProfileAddReference, ROMLIB_CARBON_PPC_FRAME, 0x430, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileCreate", carbon_FNSProfileCreate, ROMLIB_CARBON_PPC_FRAME, 0x423, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileOpen", carbon_FNSProfileOpen, ROMLIB_CARBON_PPC_FRAME, 0x431, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileClose", carbon_FNSProfileClose, ROMLIB_CARBON_PPC_FRAME, 0x422, "FontSyncLib", ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileGetVersion", carbon_FNSProfileGetVersion, ROMLIB_CARBON_PPC_FRAME, 0x428, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileMatchReference", carbon_FNSProfileMatchReference, ROMLIB_CARBON_PPC_FRAME, 0x42a, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileGetIndReference", carbon_FNSProfileGetIndReference, ROMLIB_CARBON_PPC_FRAME, 0x427, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSProfileCountReferences", carbon_FNSProfileCountReferences, ROMLIB_CARBON_PPC_FRAME, 0x421, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSMatchDefaultsGet", carbon_FNSMatchDefaultsGet, ROMLIB_CARBON_PPC_FRAME, 0x41a, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceMatch", carbon_FNSReferenceMatch, ROMLIB_CARBON_PPC_FRAME, 0x429, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceMatchFonts", carbon_FNSReferenceMatchFonts, ROMLIB_CARBON_PPC_FRAME, 0x426, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceMatchFamilies", carbon_FNSReferenceMatchFamilies, ROMLIB_CARBON_PPC_FRAME, 0x432, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceCreate", carbon_FNSReferenceCreate, ROMLIB_CARBON_PPC_FRAME, 0x42b, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceCreateFromFamily", carbon_FNSReferenceCreateFromFamily, ROMLIB_CARBON_PPC_FRAME, 0x42d, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceDispose", carbon_FNSReferenceDispose, ROMLIB_CARBON_PPC_FRAME, 0x419, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceGetVersion", carbon_FNSReferenceGetVersion, ROMLIB_CARBON_PPC_FRAME, 0x434, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceGetFamilyInfo", carbon_FNSReferenceGetFamilyInfo, ROMLIB_CARBON_PPC_FRAME, 0x433, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceCountNames", carbon_FNSReferenceCountNames, ROMLIB_CARBON_PPC_FRAME, 0x425, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceGetIndName", carbon_FNSReferenceGetIndName, ROMLIB_CARBON_PPC_FRAME, 0x42c, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceUnflatten", carbon_FNSReferenceUnflatten, ROMLIB_CARBON_PPC_FRAME, 0x41d, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceFlatten", carbon_FNSReferenceFlatten, ROMLIB_CARBON_PPC_FRAME, 0x420, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceFlattenedSize", carbon_FNSReferenceFlattenedSize, ROMLIB_CARBON_PPC_FRAME, 0x435, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FNSReferenceFindName", carbon_FNSReferenceFindName, ROMLIB_CARBON_PPC_FRAME, 0x41c, "FontSyncLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFromFontFamilyInstance", carbon_FMGetFontFromFontFamilyInstance, ROMLIB_CARBON_PPC_FRAME, 0x418,
     "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontTable", carbon_FMGetFontTable, ROMLIB_CARBON_PPC_FRAME, 0x414, "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMCreateFontFamilyInstanceIterator", carbon_FMCreateFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x402,
     "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMResetFontFamilyInstanceIterator", carbon_FMResetFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x3ff,
     "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetNextFontFamilyInstance", carbon_FMGetNextFontFamilyInstance, ROMLIB_CARBON_PPC_FRAME, 0x411, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFormat", carbon_FMGetFontFormat, ROMLIB_CARBON_PPC_FRAME, 0x416, "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFamilyInstanceFromFont", carbon_FMGetFontFamilyInstanceFromFont, ROMLIB_CARBON_PPC_FRAME, 0x40b,
     "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontGeneration", carbon_FMGetFontGeneration, ROMLIB_CARBON_PPC_FRAME, 0x40f, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMDisposeFontFamilyInstanceIterator", carbon_FMDisposeFontFamilyInstanceIterator, ROMLIB_CARBON_PPC_FRAME, 0x400,
     "FontManager", ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontTableDirectory", carbon_FMGetFontTableDirectory, ROMLIB_CARBON_PPC_FRAME, 0x40c, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMCreateFontFamilyIterator", carbon_FMCreateFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x412, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMResetFontFamilyIterator", carbon_FMResetFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x407, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMDisposeFontFamilyIterator", carbon_FMDisposeFontFamilyIterator, ROMLIB_CARBON_PPC_FRAME, 0x410, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetNextFontFamily", carbon_FMGetNextFontFamily, ROMLIB_CARBON_PPC_FRAME, 0x40d, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFamilyFromName", carbon_FMGetFontFamilyFromName, ROMLIB_CARBON_PPC_FRAME, 0x401, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"FMGetFontFamilyName", carbon_FMGetFontFamilyName, ROMLIB_CARBON_PPC_FRAME, 0x415, "FontManager",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeCursor", carbon_SetThemeCursor, ROMLIB_CARBON_PPC_FRAME, 0x248, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconRef", carbon_PlotIconRef, ROMLIB_CARBON_PPC_FRAME, 0x43b, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"PtInIconRef", carbon_PtInIconRef, ROMLIB_CARBON_PPC_FRAME, 0x43c, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsIconRefMaskEmpty", carbon_IsIconRefMaskEmpty, ROMLIB_CARBON_PPC_FRAME, 0x43d, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IconRefToRgn", carbon_IconRefToRgn, ROMLIB_CARBON_PPC_FRAME, 0x43f, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"IconFamilyToIconSuite", carbon_IconFamilyToIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x444, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IconSuiteToIconFamily", carbon_IconSuiteToIconFamily, ROMLIB_CARBON_PPC_FRAME, 0x44b, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RectInIconRef", carbon_RectInIconRef, ROMLIB_CARBON_PPC_FRAME, 0x450, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIconSizesFromIconRef", carbon_GetIconSizesFromIconRef, ROMLIB_CARBON_PPC_FRAME, 0x445, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconRefInPort", carbon_PlotIconRefInPort, ROMLIB_CARBON_PPC_FRAME, 0x31f18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CompositeIconRef", carbon_CompositeIconRef, ROMLIB_CARBON_PPC_FRAME, 0x437, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsIconRefComposite", carbon_IsIconRefComposite, ROMLIB_CARBON_PPC_FRAME, 0x438, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconRefVariant", carbon_GetIconRefVariant, ROMLIB_CARBON_PPC_FRAME, 0x439, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsValidIconRef", carbon_IsValidIconRef, ROMLIB_CARBON_PPC_FRAME, 0x43a, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseIconRef", carbon_ReleaseIconRef, ROMLIB_CARBON_PPC_FRAME, 0x43e, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IconRefToIconFamily", carbon_IconRefToIconFamily, ROMLIB_CARBON_PPC_FRAME, 0x443, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconRefOwners", carbon_GetIconRefOwners, ROMLIB_CARBON_PPC_FRAME, 0x446, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AcquireIconRef", carbon_AcquireIconRef, ROMLIB_CARBON_PPC_FRAME, 0x447, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconRef", carbon_GetIconRef, ROMLIB_CARBON_PPC_FRAME, 0x449, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"UpdateIconRef", carbon_UpdateIconRef, ROMLIB_CARBON_PPC_FRAME, 0x44d, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIconRefFromFile", carbon_GetIconRefFromFile, ROMLIB_CARBON_PPC_FRAME, 0x452, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconRefFromFolder", carbon_GetIconRefFromFolder, ROMLIB_CARBON_PPC_FRAME, 0x457, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterIconRefFromIconFamily", carbon_RegisterIconRefFromIconFamily, ROMLIB_CARBON_PPC_FRAME, 0x44a,
     "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"ReadIconFile", carbon_ReadIconFile, ROMLIB_CARBON_PPC_FRAME, 0x44f, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"WriteIconFile", carbon_WriteIconFile, ROMLIB_CARBON_PPC_FRAME, 0x440, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"RegisterIconRefFromIconFile", carbon_RegisterIconRefFromIconFile, ROMLIB_CARBON_PPC_FRAME, 0x441,
     "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"RegisterIconRefFromResource", carbon_RegisterIconRefFromResource, ROMLIB_CARBON_PPC_FRAME, 0x442,
     "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"OverrideIconRef", carbon_OverrideIconRef, ROMLIB_CARBON_PPC_FRAME, 0x458, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OverrideIconRefFromResource", carbon_OverrideIconRefFromResource, ROMLIB_CARBON_PPC_FRAME, 0x456,
     "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"RemoveIconRefOverride", carbon_RemoveIconRefOverride, ROMLIB_CARBON_PPC_FRAME, 0x451, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushIconRefs", carbon_FlushIconRefs, ROMLIB_CARBON_PPC_FRAME, 0x448, "IconServicesLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIconDevice", carbon_GetIconDevice, ROMLIB_CARBON_PPC_FRAME, 0xa65, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetIconDevice", carbon_SetIconDevice, ROMLIB_CARBON_PPC_FRAME, 0xa66, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushIconRefsByVolume", carbon_FlushIconRefsByVolume, ROMLIB_CARBON_PPC_FRAME, 0x436, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCustomIconsEnabled", carbon_GetCustomIconsEnabled, ROMLIB_CARBON_PPC_FRAME, 0x44c, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetCustomIconsEnabled", carbon_SetCustomIconsEnabled, ROMLIB_CARBON_PPC_FRAME, 0x44e, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDeepIconsEnabled", carbon_GetDeepIconsEnabled, ROMLIB_CARBON_PPC_FRAME, 0xa3c, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDeepIconsEnabled", carbon_SetDeepIconsEnabled, ROMLIB_CARBON_PPC_FRAME, 0xa3d, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetIconFamilyData", carbon_SetIconFamilyData, ROMLIB_CARBON_PPC_FRAME, 0x453, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UnregisterIconRef", carbon_UnregisterIconRef, ROMLIB_CARBON_PPC_FRAME, 0x454, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconFamilyData", carbon_GetIconFamilyData, ROMLIB_CARBON_PPC_FRAME, 0x455, "IconServicesLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeFont", carbon_GetThemeFont, ROMLIB_CARBON_PPC_FRAME, 0x530c0, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSystemFont", carbon_GetSystemFont, ROMLIB_CARBON_PPC_FRAME, 0xa90, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSmallSystemFont", carbon_GetSmallSystemFont, ROMLIB_CARBON_PPC_FRAME, 0xa91, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetViewsFont", carbon_GetViewsFont, ROMLIB_CARBON_PPC_FRAME, 0xa7f, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetViewsFont", carbon_SetViewsFont, ROMLIB_CARBON_PPC_FRAME, 0xa81, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetSystemFont", carbon_SetSystemFont, ROMLIB_CARBON_PPC_FRAME, 0xa84, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetSmallSystemFont", carbon_SetSmallSystemFont, ROMLIB_CARBON_PPC_FRAME, 0xa92, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeFontSmoothing", carbon_GetThemeFontSmoothing, ROMLIB_CARBON_PPC_FRAME, 0xa98, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeFontSmoothing", carbon_SetThemeFontSmoothing, ROMLIB_CARBON_PPC_FRAME, 0xa96, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UseThemeFont", carbon_UseThemeFont, ROMLIB_CARBON_PPC_FRAME, 0x534bc, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawThemeTextBox", carbon_DrawThemeTextBox, ROMLIB_CARBON_PPC_FRAME, 0x5362c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TruncateThemeText", carbon_TruncateThemeText, ROMLIB_CARBON_PPC_FRAME, 0x53a08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTextDimensions", carbon_GetThemeTextDimensions, ROMLIB_CARBON_PPC_FRAME, 0x53c74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThemeTextShadowOutset", carbon_GetThemeTextShadowOutset, ROMLIB_CARBON_PPC_FRAME, 0x53f74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetAnimatedThemeCursor", carbon_SetAnimatedThemeCursor, ROMLIB_CARBON_PPC_FRAME, 0x234, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThemeCursorWithOptions", carbon_SetThemeCursorWithOptions, ROMLIB_CARBON_PPC_FRAME, 0xa99, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBVersion", carbon_SPBVersion, ROMLIB_CARBON_PPC_FRAME, 0x5f1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBSignInDevice", carbon_SPBSignInDevice, ROMLIB_CARBON_PPC_FRAME, 0x592, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SndRecord", carbon_SndRecord, ROMLIB_CARBON_PPC_FRAME, 0x717, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBSignOutDevice", carbon_SPBSignOutDevice, ROMLIB_CARBON_PPC_FRAME, 0x718, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBGetIndexedDevice", carbon_SPBGetIndexedDevice, ROMLIB_CARBON_PPC_FRAME, 0x54d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBOpenDevice", carbon_SPBOpenDevice, ROMLIB_CARBON_PPC_FRAME, 0x79a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBCloseDevice", carbon_SPBCloseDevice, ROMLIB_CARBON_PPC_FRAME, 0x609, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBGetDeviceInfo", carbon_SPBGetDeviceInfo, ROMLIB_CARBON_PPC_FRAME, 0x5de, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBSetDeviceInfo", carbon_SPBSetDeviceInfo, ROMLIB_CARBON_PPC_FRAME, 0x5a6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBRecord", carbon_SPBRecord, ROMLIB_CARBON_PPC_FRAME, 0x62a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SPBStopRecording", carbon_SPBStopRecording, ROMLIB_CARBON_PPC_FRAME, 0x6f8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBPauseRecording", carbon_SPBPauseRecording, ROMLIB_CARBON_PPC_FRAME, 0x5f0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBResumeRecording", carbon_SPBResumeRecording, ROMLIB_CARBON_PPC_FRAME, 0x63f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBGetRecordingStatus", carbon_SPBGetRecordingStatus, ROMLIB_CARBON_PPC_FRAME, 0x72e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBMillisecondsToBytes", carbon_SPBMillisecondsToBytes, ROMLIB_CARBON_PPC_FRAME, 0x575, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SPBBytesToMilliseconds", carbon_SPBBytesToMilliseconds, ROMLIB_CARBON_PPC_FRAME, 0x606, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadTerminator", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b0, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadSwitcher", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b3, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDebuggerNotificationProcs", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b9, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadScheduler", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9bf, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThreadScheduler", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0xabc, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThreadCurrentTaskRef", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9ae, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ThreadCurrentStackSpace", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b7, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThreadStateGivenTaskRef", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9ba, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadReadyGivenTaskRef", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9c2, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDefaultThreadStackSize", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9af, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b1, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFreeThreadCount", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b2, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"YieldToThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b4, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSpecificFreeThreadCount", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b5, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ThreadBeginCritical", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b6, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateThreadPool", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9b8, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadState", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9bb, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetThreadState", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9bc, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9bd, "ThreadsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetThreadStateEndCritical", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9be, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9c0, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ThreadEndCritical", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9c1, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"YieldToAnyThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x9c3, "ThreadsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentScrap", carbon_scrap_GetCurrentScrap, ROMLIB_CARBON_PPC_FRAME, 0x52290, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClearCurrentScrap", carbon_scrap_ClearCurrentScrap, ROMLIB_CARBON_PPC_FRAME, 0x52310, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PutScrapFlavor", carbon_scrap_PutScrapFlavor, ROMLIB_CARBON_PPC_FRAME, 0x52460, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CallInScrapPromises", carbon_scrap_CallInScrapPromises, ROMLIB_CARBON_PPC_FRAME, 0x51d78, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetScrapPromiseKeeper", carbon_scrap_SetScrapPromiseKeeper, ROMLIB_CARBON_PPC_FRAME, 0x52608, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScrapFlavorCount", carbon_scrap_GetScrapFlavorCount, ROMLIB_CARBON_PPC_FRAME, 0x526a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScrapFlavorInfoList", carbon_scrap_GetScrapFlavorInfoList, ROMLIB_CARBON_PPC_FRAME, 0x527e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScrapFlavorFlags", carbon_scrap_GetScrapFlavorFlags, ROMLIB_CARBON_PPC_FRAME, 0x529cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScrapFlavorSize", carbon_scrap_GetScrapFlavorSize, ROMLIB_CARBON_PPC_FRAME, 0x52b30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScrapFlavorData", carbon_scrap_GetScrapFlavorData, ROMLIB_CARBON_PPC_FRAME, 0x52c98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ResolveDefaultTextEncoding", carbon_text_ResolveDefaultTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x985, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"NearestMacTextEncodings", carbon_text_NearestMacTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x988, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextEncodingName", carbon_text_GetTextEncodingName, ROMLIB_CARBON_PPC_FRAME, 0x98e, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"UCGetTextBreakLocatorBreakTypes", carbon_UCGetTextBreakLocatorBreakTypes, ROMLIB_CARBON_PPC_FRAME, 0x3798,
     "UnicodeUtilitiesLib.CL", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"UCCreateTextBreakLocator", carbon_UCCreateTextBreakLocator, ROMLIB_CARBON_PPC_FRAME, 0x32b5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UCFindTextBreak", carbon_UCFindTextBreak, ROMLIB_CARBON_PPC_FRAME, 0x32c14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UCDisposeTextBreakLocator", carbon_UCDisposeTextBreakLocator, ROMLIB_CARBON_PPC_FRAME, 0x32ce4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UCCompareText", carbon_UCCompareText, ROMLIB_CARBON_PPC_FRAME, 0x32904, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UCCompareTextDefault", carbon_UCCompareTextDefault, ROMLIB_CARBON_PPC_FRAME, 0x32a8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UCGetCollationKey", carbon_UCGetCollationKey, ROMLIB_CARBON_PPC_FRAME, 0x3283c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UCCreateCollator", carbon_UCCreateCollator, ROMLIB_CARBON_PPC_FRAME, 0x32784, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UCDisposeCollator", carbon_UCDisposeCollator, ROMLIB_CARBON_PPC_FRAME, 0x329d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UCKeyboardLayoutStringMax", carbon_UCKeyboardLayoutStringMax, ROMLIB_CARBON_PPC_FRAME, 0x0,
     "UnicodeUtilitiesCoreLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"UCKeyTranslate", carbon_UCKeyTranslate, ROMLIB_CARBON_PPC_FRAME, 0x9e8, "UnicodeUtilitiesCoreLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UCCompareTextNoLocale", ROMlib_carbon_compare_text_no_locale, ROMLIB_CARBON_PPC_FRAME, 0x9ea,
     "UnicodeUtilitiesCoreLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
    {"UCCompareCollationKeys", ROMlib_carbon_compare_collation_keys, ROMLIB_CARBON_PPC_FRAME, 0x9e9,
     "UnicodeUtilitiesCoreLib", ROMLIB_CARBON_PPC_ONLY},
    {"UCGetCharProperty", carbon_text_UCGetCharProperty, ROMLIB_CARBON_PPC_FRAME, 0x987, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"UCUseCharPropsTablePriv", carbon_text_UCUseCharPropsTablePriv, ROMLIB_CARBON_PPC_FRAME, 0xabb, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"UCLoadCharPropsTablePriv", carbon_text_UCLoadCharPropsTablePriv, ROMLIB_CARBON_PPC_FRAME, 0xab8, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"UCUnloadCharPropsTablePriv", carbon_text_UCUnloadCharPropsTablePriv, ROMLIB_CARBON_PPC_FRAME, 0xaba, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetApplicationTextEncoding", carbon_text_GetApplicationTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x56174, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetApplicationScript", carbon_GetApplicationScript, ROMLIB_CARBON_PPC_FRAME, 0x56080, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UpgradeScriptInfoToTextEncoding", carbon_text_UpgradeScriptInfoToTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x98f,
     "TextCommon", ROMLIB_CARBON_PPC_ONLY},
    {"RevertTextEncodingToScriptInfo", carbon_text_RevertTextEncodingToScriptInfo, ROMLIB_CARBON_PPC_FRAME, 0x98c,
     "TextCommon", ROMLIB_CARBON_PPC_ONLY},
    {"MapScriptInfoAndISOCodes", carbon_text_MapScriptInfoAndISOCodes, ROMLIB_CARBON_PPC_FRAME, 0xab9, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateTextEncoding", carbon_text_CreateTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x98a, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextEncodingBase", carbon_text_GetTextEncodingBase, ROMLIB_CARBON_PPC_FRAME, 0x98b, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextEncodingVariant", carbon_text_GetTextEncodingVariant, ROMLIB_CARBON_PPC_FRAME, 0x986, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextEncodingFormat", carbon_text_GetTextEncodingFormat, ROMLIB_CARBON_PPC_FRAME, 0x98d, "TextCommon",
     ROMLIB_CARBON_PPC_ONLY},
    {"ResetTextToUnicodeInfo", carbon_text_ResetTextToUnicodeInfo, ROMLIB_CARBON_PPC_FRAME, 0x9cf, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"ResetUnicodeToTextInfo", carbon_text_ResetUnicodeToTextInfo, ROMLIB_CARBON_PPC_FRAME, 0x9d1, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"ResetUnicodeToTextRunInfo", carbon_text_ResetUnicodeToTextRunInfo, ROMLIB_CARBON_PPC_FRAME, 0x9dc,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTextToUnicodeInfo", carbon_text_DisposeTextToUnicodeInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e2,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUnicodeToTextRunInfo", carbon_text_DisposeUnicodeToTextRunInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e0,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUnicodeToTextInfo", carbon_text_DisposeUnicodeToTextInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e3,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateTextToUnicodeInfo", carbon_text_CreateTextToUnicodeInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e4, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateUnicodeToTextInfo", carbon_text_CreateUnicodeToTextInfo, ROMLIB_CARBON_PPC_FRAME, 0x9db, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateTextToUnicodeInfoByEncoding", carbon_text_CreateTextToUnicodeInfoByEncoding, ROMLIB_CARBON_PPC_FRAME, 0x9de,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateUnicodeToTextInfoByEncoding", carbon_text_CreateUnicodeToTextInfoByEncoding, ROMLIB_CARBON_PPC_FRAME, 0x9e7,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateUnicodeToTextRunInfo", carbon_text_CreateUnicodeToTextRunInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e5,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateUnicodeToTextRunInfoByEncoding", carbon_text_CreateUnicodeToTextRunInfoByEncoding, ROMLIB_CARBON_PPC_FRAME,
     0x9df, "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateUnicodeToTextRunInfoByScriptCode", carbon_text_CreateUnicodeToTextRunInfoByScriptCode,
     ROMLIB_CARBON_PPC_FRAME, 0x9d0, "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromUnicodeToTextRun", carbon_text_ConvertFromUnicodeToTextRun, ROMLIB_CARBON_PPC_FRAME, 0x9d3,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromUnicodeToScriptCodeRun", carbon_text_ConvertFromUnicodeToScriptCodeRun, ROMLIB_CARBON_PPC_FRAME, 0x9d2,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"SetFallbackUnicodeToText", carbon_text_SetFallbackUnicodeToText, ROMLIB_CARBON_PPC_FRAME, 0x9ce,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"SetFallbackUnicodeToTextRun", carbon_text_SetFallbackUnicodeToTextRun, ROMLIB_CARBON_PPC_FRAME, 0x9d8,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromPStringToUnicode", carbon_text_ConvertFromPStringToUnicode, ROMLIB_CARBON_PPC_FRAME, 0x9d9,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromUnicodeToPString", carbon_text_ConvertFromUnicodeToPString, ROMLIB_CARBON_PPC_FRAME, 0x9cd,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromTextToUnicode", carbon_text_ConvertFromTextToUnicode, ROMLIB_CARBON_PPC_FRAME, 0x9da,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"LockMappingTable", carbon_text_LockMappingTable, ROMLIB_CARBON_PPC_FRAME, 0xabd, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"LockTextToUnicodeInfo", carbon_text_LockTextToUnicodeInfo, ROMLIB_CARBON_PPC_FRAME, 0xabf, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"LockUnicodeToTextInfo", carbon_text_LockUnicodeToTextInfo, ROMLIB_CARBON_PPC_FRAME, 0xac0, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountUnicodeMappings", carbon_text_CountUnicodeMappings, ROMLIB_CARBON_PPC_FRAME, 0x9d4, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"QueryUnicodeMappings", carbon_text_QueryUnicodeMappings, ROMLIB_CARBON_PPC_FRAME, 0x9e6, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"UnicodeValidConversionLength", carbon_text_UnicodeValidConversionLength, ROMLIB_CARBON_PPC_FRAME, 0xabe,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountAvailableTextEncodings", carbon_tec_TECCountAvailableTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a0,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountDirectTextEncodingConversions", carbon_tec_TECCountDirectTextEncodingConversions, ROMLIB_CARBON_PPC_FRAME,
     0x998, "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountAvailableSniffers", carbon_tec_TECCountAvailableSniffers, ROMLIB_CARBON_PPC_FRAME, 0x995,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetAvailableTextEncodings", carbon_tec_TECGetAvailableTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x99a,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetDirectTextEncodingConversions", carbon_tec_TECGetDirectTextEncodingConversions, ROMLIB_CARBON_PPC_FRAME,
     0x997, "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetAvailableSniffers", carbon_tec_TECGetAvailableSniffers, ROMLIB_CARBON_PPC_FRAME, 0x9a7,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetTextEncodingInternetName", carbon_tec_TECGetTextEncodingInternetName, ROMLIB_CARBON_PPC_FRAME, 0x99f,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetTextEncodingFromInternetName", carbon_tec_TECGetTextEncodingFromInternetName, ROMLIB_CARBON_PPC_FRAME,
     0x990, "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCreateConverter", carbon_tec_TECCreateConverter, ROMLIB_CARBON_PPC_FRAME, 0x996, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECCreateConverterFromPath", carbon_tec_TECCreateConverterFromPath, ROMLIB_CARBON_PPC_FRAME, 0x99b,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECDisposeConverter", carbon_tec_TECDisposeConverter, ROMLIB_CARBON_PPC_FRAME, 0x994, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECConvertText", carbon_tec_TECConvertText, ROMLIB_CARBON_PPC_FRAME, 0x993, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECFlushText", carbon_tec_TECFlushText, ROMLIB_CARBON_PPC_FRAME, 0x99c, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECClearConverterContextInfo", carbon_tec_TECClearConverterContextInfo, ROMLIB_CARBON_PPC_FRAME, 0x99d,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetEncodingList", carbon_tec_TECGetEncodingList, ROMLIB_CARBON_PPC_FRAME, 0x9a6, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECCountSubTextEncodings", carbon_tec_TECCountSubTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a3,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetSubTextEncodings", carbon_tec_TECGetSubTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9ab,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountMailTextEncodings", carbon_tec_TECCountMailTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9ac,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetMailTextEncodings", carbon_tec_TECGetMailTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a8,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountWebTextEncodings", carbon_tec_TECCountWebTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a4,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetWebTextEncodings", carbon_tec_TECGetWebTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9aa,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCountDestinationTextEncodings", carbon_tec_TECCountDestinationTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x992,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetDestinationTextEncodings", carbon_tec_TECGetDestinationTextEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a1,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECCreateSniffer", carbon_tec_TECCreateSniffer, ROMLIB_CARBON_PPC_FRAME, 0x99e, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECClearSnifferContextInfo", carbon_tec_TECClearSnifferContextInfo, ROMLIB_CARBON_PPC_FRAME, 0x9ad,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECDisposeSniffer", carbon_tec_TECDisposeSniffer, ROMLIB_CARBON_PPC_FRAME, 0x9a2, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECSniffTextEncoding", carbon_tec_TECSniffTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x999, "TextEncodingConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TECCreateOneToManyConverter", carbon_tec_TECCreateOneToManyConverter, ROMLIB_CARBON_PPC_FRAME, 0x991,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECConvertTextToMultipleEncodings", carbon_tec_TECConvertTextToMultipleEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a9,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECFlushMultipleEncodings", carbon_tec_TECFlushMultipleEncodings, ROMLIB_CARBON_PPC_FRAME, 0x9a5,
     "TextEncodingConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TECGetInfo", carbon_tec_TECGetInfo, ROMLIB_CARBON_PPC_FRAME, 0x989, "TextCommon", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertFromUnicodeToText", carbon_text_ConvertFromUnicodeToText, ROMLIB_CARBON_PPC_FRAME, 0x9d5,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"ChangeTextToUnicodeInfo", carbon_text_ChangeTextToUnicodeInfo, ROMLIB_CARBON_PPC_FRAME, 0x9dd, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeUnicodeToTextInfo", carbon_text_ChangeUnicodeToTextInfo, ROMLIB_CARBON_PPC_FRAME, 0x9e1, "UnicodeConverter",
     ROMLIB_CARBON_PPC_ONLY},
    {"TruncateForTextToUnicode", carbon_text_TruncateForTextToUnicode, ROMLIB_CARBON_PPC_FRAME, 0x9d7,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"TruncateForUnicodeToText", carbon_text_TruncateForUnicodeToText, ROMLIB_CARBON_PPC_FRAME, 0x9d6,
     "UnicodeConverter", ROMLIB_CARBON_PPC_ONLY},
    {"CreateEvent", carbon_event_CreateEvent, ROMLIB_CARBON_PPC_FRAME, 0x4473c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyEvent", carbon_event_CopyEvent, ROMLIB_CARBON_PPC_FRAME, 0x44878, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RetainEvent", carbon_event_RetainEvent, ROMLIB_CARBON_PPC_FRAME, 0x44a80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseEvent", carbon_event_ReleaseEvent, ROMLIB_CARBON_PPC_FRAME, 0x44b7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetEventRetainCount", carbon_event_GetEventRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x44cb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEventKind", carbon_event_GetEventKind, ROMLIB_CARBON_PPC_FRAME, 0x44d18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetEventAttributes", carbon_event_GetEventAttributes, ROMLIB_CARBON_PPC_FRAME, 0x44d80, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEventClass", carbon_event_GetEventClass, ROMLIB_CARBON_PPC_FRAME, 0x44de8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetEventTime", carbon_event_GetEventTime, ROMLIB_CARBON_PPC_FRAME, 0x44e50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__WaitNextEvent", carbon_event___WaitNextEvent, ROMLIB_CARBON_PPC_FRAME, 0x3bcd0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__GetNextEvent", carbon_event___GetNextEvent, ROMLIB_CARBON_PPC_FRAME, 0x3be6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"WaitNextEvent", carbon_event_WaitNextEvent, ROMLIB_CARBON_PPC_FRAME, 0x3b564, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsEventInMask", carbon_event_IsEventInMask, ROMLIB_CARBON_PPC_FRAME, 0x3c578, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ConvertEventRefToEventRecord", carbon_event_ConvertEventRefToEventRecord, ROMLIB_CARBON_PPC_FRAME, 0x3c7bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"__FlushEvents", carbon_event___FlushEvents, ROMLIB_CARBON_PPC_FRAME, 0x3c350, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__WaitMouseUp", carbon_event___WaitMouseUp, ROMLIB_CARBON_PPC_FRAME, 0x3c454, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__StillDown", carbon_event___StillDown, ROMLIB_CARBON_PPC_FRAME, 0x3c4cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__GetOSEvent", carbon_event___GetOSEvent, ROMLIB_CARBON_PPC_FRAME, 0x3c1ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__OSEventAvail", carbon_event___OSEventAvail, ROMLIB_CARBON_PPC_FRAME, 0x3c2bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__EventAvail", carbon_event___EventAvail, ROMLIB_CARBON_PPC_FRAME, 0x3c240, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CheckEventQueueForUserCancel", carbon_event_CheckEventQueueForUserCancel, ROMLIB_CARBON_PPC_FRAME, 0x47ed0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsUserCancelEventRef", carbon_event_IsUserCancelEventRef, ROMLIB_CARBON_PPC_FRAME, 0x4762c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsShowContextualMenuEvent", carbon_event_IsShowContextualMenuEvent, ROMLIB_CARBON_PPC_FRAME, 0x70758, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CouldBeMenuKeyEvent", carbon_event_CouldBeMenuKeyEvent, ROMLIB_CARBON_PPC_FRAME, 0x1b284, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlDragTracking", carbon_event_HandleControlDragTracking, ROMLIB_CARBON_PPC_FRAME, 0x6c360, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HandleControlDragReceive", carbon_event_HandleControlDragReceive, ROMLIB_CARBON_PPC_FRAME, 0x6c4d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlDragTrackingEnabled", carbon_event_SetControlDragTrackingEnabled, ROMLIB_CARBON_PPC_FRAME, 0x6c74c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsControlDragTrackingEnabled", carbon_event_IsControlDragTrackingEnabled, ROMLIB_CARBON_PPC_FRAME, 0x6c904, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetAutomaticControlDragTrackingEnabledForWindow", carbon_event_SetAutomaticControlDragTrackingEnabledForWindow,
     ROMLIB_CARBON_PPC_FRAME, 0x6ca88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsAutomaticControlDragTrackingEnabledForWindow", carbon_event_IsAutomaticControlDragTrackingEnabledForWindow,
     ROMLIB_CARBON_PPC_FRAME, 0x6c5e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RunCurrentEventLoop", carbon_event_RunCurrentEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x4171c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushSpecificEventsFromQueue", carbon_event_FlushSpecificEventsFromQueue, ROMLIB_CARBON_PPC_FRAME, 0x44000, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RunApplicationEventLoop", carbon_event_RunApplicationEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x3dd44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QuitApplicationEventLoop", carbon_event_QuitApplicationEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x3de58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterOpen", carbon_SoundConverterOpen, ROMLIB_CARBON_PPC_FRAME, 0x923, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterClose", carbon_SoundConverterClose, ROMLIB_CARBON_PPC_FRAME, 0x942, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterBeginConversion", carbon_SoundConverterBeginConversion, ROMLIB_CARBON_PPC_FRAME, 0x944, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterGetBufferSizes", carbon_SoundConverterGetBufferSizes, ROMLIB_CARBON_PPC_FRAME, 0x933, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterConvertBuffer", carbon_SoundConverterConvertBuffer, ROMLIB_CARBON_PPC_FRAME, 0x941, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterFillBuffer", carbon_SoundConverterFillBuffer, ROMLIB_CARBON_PPC_FRAME, 0x921, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SleepQInstall", carbon_SleepQInstall, ROMLIB_CARBON_PPC_FRAME, 0x483, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SleepQRemove", carbon_SleepQRemove, ROMLIB_CARBON_PPC_FRAME, 0x6a8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TransliterateText", carbon_TransliterateText, ROMLIB_CARBON_PPC_FRAME, 0x549, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IdleUpdate", carbon_IdleUpdate, ROMLIB_CARBON_PPC_FRAME, 0x739, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SpeechManagerVersion", carbon_vector_SpeechManagerVersion, ROMLIB_CARBON_PPC_FRAME, 0x957, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountVoices", carbon_vector_CountVoices, ROMLIB_CARBON_PPC_FRAME, 0x95a, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndVoice", carbon_vector_GetIndVoice, ROMLIB_CARBON_PPC_FRAME, 0x94c, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"MakeVoiceSpec", carbon_vector_MakeVoiceSpec, ROMLIB_CARBON_PPC_FRAME, 0x95d, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetVoiceInfo", carbon_vector_GetVoiceInfo, ROMLIB_CARBON_PPC_FRAME, 0x956, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetVoiceDescription", carbon_vector_GetVoiceDescription, ROMLIB_CARBON_PPC_FRAME, 0x945, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechChannel", carbon_vector_NewSpeechChannel, ROMLIB_CARBON_PPC_FRAME, 0x958, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechChannel", carbon_vector_DisposeSpeechChannel, ROMLIB_CARBON_PPC_FRAME, 0x946, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SpeakString", carbon_vector_SpeakString, ROMLIB_CARBON_PPC_FRAME, 0x94a, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"UseDictionary", carbon_UseDictionary, ROMLIB_CARBON_PPC_FRAME, 0x955, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TextToPhonemes", carbon_TextToPhonemes, ROMLIB_CARBON_PPC_FRAME, 0x950, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SpeakText", carbon_vector_SpeakText, ROMLIB_CARBON_PPC_FRAME, 0x947, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"SpeakBuffer", carbon_vector_SpeakBuffer, ROMLIB_CARBON_PPC_FRAME, 0x94f, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"StopSpeech", carbon_vector_StopSpeech, ROMLIB_CARBON_PPC_FRAME, 0x959, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"StopSpeechAt", carbon_StopSpeechAt, ROMLIB_CARBON_PPC_FRAME, 0x94e, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"PauseSpeechAt", carbon_vector_PauseSpeechAt, ROMLIB_CARBON_PPC_FRAME, 0x952, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"ContinueSpeech", carbon_vector_ContinueSpeech, ROMLIB_CARBON_PPC_FRAME, 0x951, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SpeechBusy", carbon_vector_SpeechBusy, ROMLIB_CARBON_PPC_FRAME, 0x94b, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"SpeechBusySystemWide", carbon_vector_SpeechBusySystemWide, ROMLIB_CARBON_PPC_FRAME, 0x948, "SpeechLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSpeechRate", carbon_vector_SetSpeechRate, ROMLIB_CARBON_PPC_FRAME, 0x949, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSpeechRate", carbon_vector_GetSpeechRate, ROMLIB_CARBON_PPC_FRAME, 0x94d, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetSpeechPitch", carbon_vector_SetSpeechPitch, ROMLIB_CARBON_PPC_FRAME, 0x954, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSpeechPitch", carbon_vector_GetSpeechPitch, ROMLIB_CARBON_PPC_FRAME, 0x95b, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetSpeechInfo", carbon_vector_SetSpeechInfo, ROMLIB_CARBON_PPC_FRAME, 0x953, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSpeechInfo", carbon_vector_GetSpeechInfo, ROMLIB_CARBON_PPC_FRAME, 0x95c, "SpeechLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLAddServiceToServicesList", carbon_NSLAddServiceToServicesList, ROMLIB_CARBON_PPC_FRAME, 0x8c0, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLFreeTypedDataPtr", carbon_NSLFreeTypedDataPtr, ROMLIB_CARBON_PPC_FRAME, 0x8c1, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLStandardGetURL", carbon_NSLStandardGetURL, ROMLIB_CARBON_PPC_FRAME, 0x8e2, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLFreeURL", carbon_NSLFreeURL, ROMLIB_CARBON_PPC_FRAME, 0x8c4, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetNameFromNeighborhood", carbon_NSLGetNameFromNeighborhood, ROMLIB_CARBON_PPC_FRAME, 0x8cb, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLStandardRegisterURL", carbon_NSLStandardRegisterURL, ROMLIB_CARBON_PPC_FRAME, 0x8d4, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLStandardDeregisterURL", carbon_NSLStandardDeregisterURL, ROMLIB_CARBON_PPC_FRAME, 0x8dc, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLOpenNavigationAPI", carbon_NSLOpenNavigationAPI, ROMLIB_CARBON_PPC_FRAME, 0x8dd, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLCloseNavigationAPI", carbon_NSLCloseNavigationAPI, ROMLIB_CARBON_PPC_FRAME, 0x8da, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLPrepareRequest", carbon_NSLPrepareRequest, ROMLIB_CARBON_PPC_FRAME, 0x8c3, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLDeleteRequest", carbon_NSLDeleteRequest, ROMLIB_CARBON_PPC_FRAME, 0x8ca, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLStartNeighborhoodLookup", carbon_NSLStartNeighborhoodLookup, ROMLIB_CARBON_PPC_FRAME, 0x8cf, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLStartServicesLookup", carbon_NSLStartServicesLookup, ROMLIB_CARBON_PPC_FRAME, 0x8c8, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLContinueLookup", carbon_NSLContinueLookup, ROMLIB_CARBON_PPC_FRAME, 0x8d1, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLCancelRequest", carbon_NSLCancelRequest, ROMLIB_CARBON_PPC_FRAME, 0x8c5, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLErrorToString", carbon_NSLErrorToString, ROMLIB_CARBON_PPC_FRAME, 0x8e3, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetDefaultDialogOptions", carbon_NSLGetDefaultDialogOptions, ROMLIB_CARBON_PPC_FRAME, 0x8c7, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLNewThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x8d8, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLDisposeThread", ROMlib_ppc_threads_service, ROMLIB_CARBON_PPC_THREAD, 0x8d2, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetNSLErrorStringsResHandle", carbon_GetNSLErrorStringsResHandle, ROMLIB_CARBON_PPC_FRAME, 0x5408, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetNSLErrorStringsFromHandle", carbon_GetNSLErrorStringsFromHandle, ROMLIB_CARBON_PPC_FRAME, 0x50a4, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"NSLGetErrorStringsFromResource", carbon_NSLGetErrorStringsFromResource, ROMLIB_CARBON_PPC_FRAME, 0x8c2,
     "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLHexDecodeText", carbon_NSLHexDecodeText, ROMLIB_CARBON_PPC_FRAME, 0x8c6, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLHexEncodeText", carbon_NSLHexEncodeText, ROMLIB_CARBON_PPC_FRAME, 0x8c9, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetNextUrl", carbon_NSLGetNextUrl, ROMLIB_CARBON_PPC_FRAME, 0x8cc, "NSLPPCLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSLMakeNewNeighborhood", carbon_NSLMakeNewNeighborhood, ROMLIB_CARBON_PPC_FRAME, 0x8cd, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLMakeNewServicesList", carbon_NSLMakeNewServicesList, ROMLIB_CARBON_PPC_FRAME, 0x8ce, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLFreeNeighborhood", carbon_NSLFreeNeighborhood, ROMLIB_CARBON_PPC_FRAME, 0x8d0, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLParseServicesRequestPB", carbon_NSLParseServicesRequestPB, ROMLIB_CARBON_PPC_FRAME, 0x8d3, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetNeighborhoodLength", carbon_NSLGetNeighborhoodLength, ROMLIB_CARBON_PPC_FRAME, 0x8d5, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLServiceIsInServiceList", carbon_NSLServiceIsInServiceList, ROMLIB_CARBON_PPC_FRAME, 0x8d6, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLParseServiceRegistrationPB", carbon_NSLParseServiceRegistrationPB, ROMLIB_CARBON_PPC_FRAME, 0x8d7, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLCopyNeighborhood", carbon_NSLCopyNeighborhood, ROMLIB_CARBON_PPC_FRAME, 0x8d9, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetServiceFromURL", carbon_NSLGetServiceFromURL, ROMLIB_CARBON_PPC_FRAME, 0x8db, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLLibraryVersion", carbon_NSLLibraryVersion, ROMLIB_CARBON_PPC_FRAME, 0x8de, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLMakeServicesRequestPB", carbon_NSLMakeServicesRequestPB, ROMLIB_CARBON_PPC_FRAME, 0x8df, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLDisposeServicesList", carbon_NSLDisposeServicesList, ROMLIB_CARBON_PPC_FRAME, 0x8e0, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NSLGetNextNeighborhood", carbon_NSLGetNextNeighborhood, ROMLIB_CARBON_PPC_FRAME, 0x8e1, "NSLPPCLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavLoad", carbon_NavLoad, ROMLIB_CARBON_PPC_FRAME, 0xb85, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavUnload", carbon_NavUnload, ROMLIB_CARBON_PPC_FRAME, 0xb9b, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavLibraryVersion", carbon_NavLibraryVersion, ROMLIB_CARBON_PPC_FRAME, 0xb9f, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavServicesCanRun", carbon_NavServicesCanRun, ROMLIB_CARBON_PPC_FRAME, 0xb8e, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavGetDefaultDialogOptions", carbon_NavGetDefaultDialogOptions, ROMLIB_CARBON_PPC_FRAME, 0xb86,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavGetDefaultDialogCreationOptions", carbon_NavGetDefaultDialogCreationOptions, ROMLIB_CARBON_PPC_FRAME, 0xba5,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavGetFile", carbon_NavGetFile, ROMLIB_CARBON_PPC_FRAME, 0xb98, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavChooseFile", carbon_NavChooseFile, ROMLIB_CARBON_PPC_FRAME, 0xba9, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavChooseFolder", carbon_NavChooseFolder, ROMLIB_CARBON_PPC_FRAME, 0xbaa, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavChooseObject", carbon_NavChooseObject, ROMLIB_CARBON_PPC_FRAME, 0xb96, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavChooseVolume", carbon_NavChooseVolume, ROMLIB_CARBON_PPC_FRAME, 0xba7, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavNewFolder", carbon_NavNewFolder, ROMLIB_CARBON_PPC_FRAME, 0xb99, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreatePreview", carbon_NavCreatePreview, ROMLIB_CARBON_PPC_FRAME, 0xba0, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavHasPreview", carbon_NavHasPreview, ROMLIB_CARBON_PPC_FRAME, 0xb84, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreatePreviewReference", carbon_NavCreatePreviewReference, ROMLIB_CARBON_PPC_FRAME, 0xba8, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDisposePreviewReference", carbon_NavDisposePreviewReference, ROMLIB_CARBON_PPC_FRAME, 0xb9a,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavSetupPreview", carbon_NavSetupPreview, ROMLIB_CARBON_PPC_FRAME, 0xba2, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDrawPreview", carbon_NavDrawPreview, ROMLIB_CARBON_PPC_FRAME, 0xb89, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavHandlePreviewEvent", carbon_NavHandlePreviewEvent, ROMLIB_CARBON_PPC_FRAME, 0xb92, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavGetPreviewArea", carbon_NavGetPreviewArea, ROMLIB_CARBON_PPC_FRAME, 0xb9d, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavSetPreviewArea", carbon_NavSetPreviewArea, ROMLIB_CARBON_PPC_FRAME, 0xba1, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavPutFile", carbon_NavPutFile, ROMLIB_CARBON_PPC_FRAME, 0xb95, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavAskSaveChanges", carbon_NavAskSaveChanges, ROMLIB_CARBON_PPC_FRAME, 0xb80, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCustomAskSaveChanges", carbon_NavCustomAskSaveChanges, ROMLIB_CARBON_PPC_FRAME, 0xb8c, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavAskDiscardChanges", carbon_NavAskDiscardChanges, ROMLIB_CARBON_PPC_FRAME, 0xb88, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateAskSaveChangesDialog", carbon_NavCreateAskSaveChangesDialog, ROMLIB_CARBON_PPC_FRAME, 0xb91,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateAskDiscardChangesDialog", carbon_NavCreateAskDiscardChangesDialog, ROMLIB_CARBON_PPC_FRAME, 0xb8d,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateChooseFileDialog", carbon_NavCreateChooseFileDialog, ROMLIB_CARBON_PPC_FRAME, 0xba3, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateChooseFolderDialog", carbon_NavCreateChooseFolderDialog, ROMLIB_CARBON_PPC_FRAME, 0xb90,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateChooseObjectDialog", carbon_NavCreateChooseObjectDialog, ROMLIB_CARBON_PPC_FRAME, 0xb8a,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateChooseVolumeDialog", carbon_NavCreateChooseVolumeDialog, ROMLIB_CARBON_PPC_FRAME, 0xb93,
     "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateNewFolderDialog", carbon_NavCreateNewFolderDialog, ROMLIB_CARBON_PPC_FRAME, 0xb8f, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCreateGetFileDialog", carbon_NavCreateGetFileDialog, ROMLIB_CARBON_PPC_FRAME, 0xb7e, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCreatePutFileDialog", carbon_NavCreatePutFileDialog, ROMLIB_CARBON_PPC_FRAME, 0xb7f, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogDispose", carbon_NavDialogDispose, ROMLIB_CARBON_PPC_FRAME, 0xba6, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogGetReply", carbon_NavDialogGetReply, ROMLIB_CARBON_PPC_FRAME, 0xb82, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogGetSaveFileName", carbon_NavDialogGetSaveFileName, ROMLIB_CARBON_PPC_FRAME, 0xb9c, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogGetUserAction", carbon_NavDialogGetUserAction, ROMLIB_CARBON_PPC_FRAME, 0xb9e, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogGetWindow", carbon_NavDialogGetWindow, ROMLIB_CARBON_PPC_FRAME, 0xb87, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogRun", carbon_NavDialogRun, ROMLIB_CARBON_PPC_FRAME, 0xb94, "NavigationLib.CL", ROMLIB_CARBON_PPC_ONLY},
    {"NavDialogSetSaveFileName", carbon_NavDialogSetSaveFileName, ROMLIB_CARBON_PPC_FRAME, 0xba4, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCustomControl", carbon_NavCustomControl, ROMLIB_CARBON_PPC_FRAME, 0xb8b, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavTranslateFile", carbon_NavTranslateFile, ROMLIB_CARBON_PPC_FRAME, 0xb97, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavCompleteSave", carbon_NavCompleteSave, ROMLIB_CARBON_PPC_FRAME, 0xb81, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"NavDisposeReply", carbon_NavDisposeReply, ROMLIB_CARBON_PPC_FRAME, 0xb83, "NavigationLib.CL",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFileTypesThatAppCanNativelyOpen", carbon_GetFileTypesThatAppCanNativelyOpen, ROMLIB_CARBON_PPC_FRAME, 0x9cc,
     "Translation", ROMLIB_CARBON_PPC_ONLY},
    {"GetFileTranslationPaths", carbon_GetFileTranslationPaths, ROMLIB_CARBON_PPC_FRAME, 0x9c4, "Translation",
     ROMLIB_CARBON_PPC_ONLY},
    {"ExtendFileTypeList", carbon_ExtendFileTypeList, ROMLIB_CARBON_PPC_FRAME, 0x9c6, "Translation",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTranslationExtensionName", carbon_GetTranslationExtensionName, ROMLIB_CARBON_PPC_FRAME, 0x9c8, "Translation",
     ROMLIB_CARBON_PPC_ONLY},
    {"TranslateScrap", carbon_TranslateScrap, ROMLIB_CARBON_PPC_FRAME, 0x9c9, "Translation", ROMLIB_CARBON_PPC_ONLY},
    {"TranslateFile", carbon_TranslateFile, ROMLIB_CARBON_PPC_FRAME, 0x9ca, "Translation", ROMLIB_CARBON_PPC_ONLY},
    {"GetDocumentKindString", carbon_GetDocumentKindString, ROMLIB_CARBON_PPC_FRAME, 0x9cb, "Translation",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPathFromTranslationDialog", carbon_GetPathFromTranslationDialog, ROMLIB_CARBON_PPC_FRAME, 0x9c5,
     "Translation", ROMLIB_CARBON_PPC_ONLY},
    {"CanDocBeOpened", carbon_CanDocBeOpened, ROMLIB_CARBON_PPC_FRAME, 0x9c7, "Translation", ROMLIB_CARBON_PPC_ONLY},
    {"URLGetURLAccessVersion", carbon_URLGetURLAccessVersion, ROMLIB_CARBON_PPC_FRAME, 0x9ee, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLUpload", carbon_URLUpload, ROMLIB_CARBON_PPC_FRAME, 0x9f6, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLSimpleUpload", carbon_URLSimpleUpload, ROMLIB_CARBON_PPC_FRAME, 0x9f9, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLSimpleDownload", carbon_URLSimpleDownload, ROMLIB_CARBON_PPC_FRAME, 0x9f2, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLDownload", carbon_URLDownload, ROMLIB_CARBON_PPC_FRAME, 0x9f3, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLGetFileInfo", carbon_URLGetFileInfo, ROMLIB_CARBON_PPC_FRAME, 0x9eb, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLNewReference", carbon_URLNewReference, ROMLIB_CARBON_PPC_FRAME, 0x9ef, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLDisposeReference", carbon_URLDisposeReference, ROMLIB_CARBON_PPC_FRAME, 0x9ed, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLOpen", carbon_URLOpen, ROMLIB_CARBON_PPC_FRAME, 0x9f4, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLAbort", carbon_URLAbort, ROMLIB_CARBON_PPC_FRAME, 0x9f0, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLIdle", carbon_URLIdle, ROMLIB_CARBON_PPC_FRAME, 0x9fb, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLGetCurrentState", carbon_URLGetCurrentState, ROMLIB_CARBON_PPC_FRAME, 0x9f8, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLGetError", carbon_URLGetError, ROMLIB_CARBON_PPC_FRAME, 0x9fa, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLGetDataAvailable", carbon_URLGetDataAvailable, ROMLIB_CARBON_PPC_FRAME, 0x9f5, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLGetBuffer", carbon_URLGetBuffer, ROMLIB_CARBON_PPC_FRAME, 0x9ec, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLReleaseBuffer", carbon_URLReleaseBuffer, ROMLIB_CARBON_PPC_FRAME, 0x9f1, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLGetProperty", carbon_URLGetProperty, ROMLIB_CARBON_PPC_FRAME, 0x9fc, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"URLGetPropertySize", carbon_URLGetPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x9fd, "URLAccessLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"URLSetProperty", carbon_URLSetProperty, ROMLIB_CARBON_PPC_FRAME, 0x9f7, "URLAccessLib", ROMLIB_CARBON_PPC_ONLY},
    {"ExitToShell", carbon_vector_ExitToShell, ROMLIB_CARBON_PPC_FRAME, 0xaf238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetSharedLibrary", carbon_GetSharedLibrary, ROMLIB_CARBON_PPC_FRAME, 0x6b4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDiskFragment", carbon_GetDiskFragment, ROMLIB_CARBON_PPC_FRAME, 0x623, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMemFragment", carbon_GetMemFragment, ROMLIB_CARBON_PPC_FRAME, 0x7a8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FindSymbol", carbon_FindSymbol, ROMLIB_CARBON_PPC_FRAME, 0x76c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CloseConnection", carbon_CloseConnection, ROMLIB_CARBON_PPC_FRAME, 0x4b6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountSymbols", carbon_CountSymbols, ROMLIB_CARBON_PPC_FRAME, 0x671, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndSymbol", carbon_GetIndSymbol, ROMLIB_CARBON_PPC_FRAME, 0x590, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UpdateSystemActivity", carbon_UpdateSystemActivity, ROMLIB_CARBON_PPC_FRAME, 0x912, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DelaySystemIdle", carbon_DelaySystemIdle, ROMLIB_CARBON_PPC_FRAME, 0x90c, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetLastActivity", carbon_GetLastActivity, ROMLIB_CARBON_PPC_FRAME, 0x90e, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"MinimumProcessorSpeed", carbon_MinimumProcessorSpeed, ROMLIB_CARBON_PPC_FRAME, 0x8f2, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEAddKeyEntry", carbon_vector_AEAddKeyEntry, ROMLIB_CARBON_PPC_FRAME, 0xa67, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDisposeHashTable", carbon_vector_AEDisposeHashTable, ROMLIB_CARBON_PPC_FRAME, 0xa78, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEReplaceEntry", carbon_vector_AEReplaceEntry, ROMLIB_CARBON_PPC_FRAME, 0xa58, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AENewHashTable", carbon_vector_AENewHashTable, ROMLIB_CARBON_PPC_FRAME, 0xa50, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEKeyAtValue", carbon_vector_AEKeyAtValue, ROMLIB_CARBON_PPC_FRAME, 0xa4b, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetKeyValue", carbon_vector_AEGetKeyValue, ROMLIB_CARBON_PPC_FRAME, 0xa70, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AERemoveKeyEntry", carbon_vector_AERemoveKeyEntry, ROMLIB_CARBON_PPC_FRAME, 0xa79, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RequestVolumeNotification", carbon_vector_RequestVolumeNotification, ROMLIB_CARBON_PPC_FRAME, 0xa52, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DeclineVolumeNotification", carbon_vector_DeclineVolumeNotification, ROMLIB_CARBON_PPC_FRAME, 0xa56, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetLabel", carbon_vector_SetLabel, ROMLIB_CARBON_PPC_FRAME, 0xa6a, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RebuildKeybdMenu", carbon_vector_RebuildKeybdMenu, ROMLIB_CARBON_PPC_FRAME, 0xa4d, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetXCatInfoSync", carbon_PBGetXCatInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x727, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetXCatInfoAsync", carbon_PBGetXCatInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x4dd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SCSIAction", carbon_SCSIAction, ROMLIB_CARBON_PPC_FRAME, 0x636, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWUTime", carbon_GetWUTime, ROMLIB_CARBON_PPC_FRAME, 0x4cf, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetWUTime", carbon_SetWUTime, ROMLIB_CARBON_PPC_FRAME, 0x4c6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisableWUTime", carbon_DisableWUTime, ROMLIB_CARBON_PPC_FRAME, 0x7ad, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWakeupTimer", carbon_GetWakeupTimer, ROMLIB_CARBON_PPC_FRAME, 0x8f3, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetWakeupTimer", carbon_SetWakeupTimer, ROMLIB_CARBON_PPC_FRAME, 0x8f7, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetStartupTimer", carbon_GetStartupTimer, ROMLIB_CARBON_PPC_FRAME, 0x908, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetStartupTimer", carbon_SetStartupTimer, ROMLIB_CARBON_PPC_FRAME, 0x915, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSCSIDiskModeAddress", carbon_GetSCSIDiskModeAddress, ROMLIB_CARBON_PPC_FRAME, 0x91a, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSoundMixerState", carbon_GetSoundMixerState, ROMLIB_CARBON_PPC_FRAME, 0x90f, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HardDiskQInstall", carbon_HardDiskQInstall, ROMLIB_CARBON_PPC_FRAME, 0x902, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HardDiskQRemove", carbon_HardDiskQRemove, ROMLIB_CARBON_PPC_FRAME, 0x917, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PMgrStateQInstall", carbon_PMgrStateQInstall, ROMLIB_CARBON_PPC_FRAME, 0x913, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PMgrStateQRemove", carbon_PMgrStateQRemove, ROMLIB_CARBON_PPC_FRAME, 0x8fb, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSelectorCount", carbon_PMSelectorCount, ROMLIB_CARBON_PPC_FRAME, 0x8f8, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSCSIDiskModeAddress", carbon_SetSCSIDiskModeAddress, ROMLIB_CARBON_PPC_FRAME, 0x919, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSoundMixerState", carbon_SetSoundMixerState, ROMLIB_CARBON_PPC_FRAME, 0x8f9, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PMFeatures", carbon_PMFeatures, ROMLIB_CARBON_PPC_FRAME, 0x914, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSleepTimeout", carbon_GetSleepTimeout, ROMLIB_CARBON_PPC_FRAME, 0x8ff, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetSleepTimeout", carbon_SetSleepTimeout, ROMLIB_CARBON_PPC_FRAME, 0x91d, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetHardDiskTimeout", carbon_GetHardDiskTimeout, ROMLIB_CARBON_PPC_FRAME, 0x8fa, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetHardDiskTimeout", carbon_SetHardDiskTimeout, ROMLIB_CARBON_PPC_FRAME, 0x918, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsSpindownDisabled", carbon_IsSpindownDisabled, ROMLIB_CARBON_PPC_FRAME, 0x916, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSpindownDisable", carbon_SetSpindownDisable, ROMLIB_CARBON_PPC_FRAME, 0x90b, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AutoSleepControl", carbon_AutoSleepControl, ROMLIB_CARBON_PPC_FRAME, 0x8fd, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDimmingTimeout", carbon_GetDimmingTimeout, ROMLIB_CARBON_PPC_FRAME, 0x8fe, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDimmingTimeout", carbon_SetDimmingTimeout, ROMLIB_CARBON_PPC_FRAME, 0x910, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DimmingControl", carbon_DimmingControl, ROMLIB_CARBON_PPC_FRAME, 0x91e, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsDimmingControlDisabled", carbon_IsDimmingControlDisabled, ROMLIB_CARBON_PPC_FRAME, 0x909, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsAutoSlpControlDisabled", carbon_IsAutoSlpControlDisabled, ROMLIB_CARBON_PPC_FRAME, 0x91b, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDimSuspendState", carbon_GetDimSuspendState, ROMLIB_CARBON_PPC_FRAME, 0x911, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDimSuspendState", carbon_SetDimSuspendState, ROMLIB_CARBON_PPC_FRAME, 0x8f1, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ModemStatus", carbon_ModemStatus, ROMLIB_CARBON_PPC_FRAME, 0x6e5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIntModemInfo", carbon_GetIntModemInfo, ROMLIB_CARBON_PPC_FRAME, 0x903, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"MaximumProcessorSpeed", carbon_MaximumProcessorSpeed, ROMLIB_CARBON_PPC_FRAME, 0x900, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisableIdle", carbon_DisableIdle, ROMLIB_CARBON_PPC_FRAME, 0x53c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EnableIdle", carbon_EnableIdle, ROMLIB_CARBON_PPC_FRAME, 0x793, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetCPUSpeed", carbon_GetCPUSpeed, ROMLIB_CARBON_PPC_FRAME, 0x6c8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CurrentProcessorSpeed", carbon_CurrentProcessorSpeed, ROMLIB_CARBON_PPC_FRAME, 0x905, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FullProcessorSpeed", carbon_FullProcessorSpeed, ROMLIB_CARBON_PPC_FRAME, 0x907, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetProcessorSpeed", carbon_SetProcessorSpeed, ROMLIB_CARBON_PPC_FRAME, 0x8f5, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HardDiskPowered", carbon_HardDiskPowered, ROMLIB_CARBON_PPC_FRAME, 0x904, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SpinDownHardDisk", carbon_SpinDownHardDisk, ROMLIB_CARBON_PPC_FRAME, 0x8f6, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetIntModemState", carbon_SetIntModemState, ROMLIB_CARBON_PPC_FRAME, 0x901, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"EnableProcessorCycling", carbon_EnableProcessorCycling, ROMLIB_CARBON_PPC_FRAME, 0x90a, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsProcessorCyclingEnabled", carbon_IsProcessorCyclingEnabled, ROMLIB_CARBON_PPC_FRAME, 0x8f4, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BatteryCount", carbon_BatteryCount, ROMLIB_CARBON_PPC_FRAME, 0x90d, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetBatteryVoltage", carbon_GetBatteryVoltage, ROMLIB_CARBON_PPC_FRAME, 0x906, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScaledBatteryInfo", carbon_GetScaledBatteryInfo, ROMLIB_CARBON_PPC_FRAME, 0x91c, "PowerMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetBatteryTimes", carbon_GetBatteryTimes, ROMLIB_CARBON_PPC_FRAME, 0x8fc, "PowerMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"SoundConverterEndConversion", carbon_SoundConverterEndConversion, ROMLIB_CARBON_PPC_FRAME, 0x92f, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DateString", carbon_intl_DateString, ROMLIB_CARBON_PPC_FRAME, 0x4b7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TimeString", carbon_intl_TimeString, ROMLIB_CARBON_PPC_FRAME, 0x4c08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LongDateString", carbon_intl_LongDateString, ROMLIB_CARBON_PPC_FRAME, 0x4c94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LongTimeString", carbon_intl_LongTimeString, ROMLIB_CARBON_PPC_FRAME, 0x4d20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CompareString", carbon_intl_CompareString, ROMLIB_CARBON_PPC_FRAME, 0x4dac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EqualString", carbon_EqualString, ROMLIB_CARBON_PPC_FRAME, 0xa6d28, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RelString", carbon_RelString, ROMLIB_CARBON_PPC_FRAME, 0xa6da8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"relstring", carbon_relstring, ROMLIB_CARBON_PPC_FRAME, 0xa7108, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LowercaseText", carbon_LowercaseText, ROMLIB_CARBON_PPC_FRAME, 0x574, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StripDiacritics", carbon_StripDiacritics, ROMLIB_CARBON_PPC_FRAME, 0x57a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UppercaseText", carbon_UppercaseText, ROMLIB_CARBON_PPC_FRAME, 0x569, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UppercaseStripDiacritics", carbon_UppercaseStripDiacritics, ROMLIB_CARBON_PPC_FRAME, 0x550, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReplaceText", carbon_vector_ReplaceText, ROMLIB_CARBON_PPC_FRAME, 0x4b8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IdenticalString", carbon_intl_IdenticalString, ROMLIB_CARBON_PPC_FRAME, 0x4e48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StringOrder", carbon_intl_StringOrder, ROMLIB_CARBON_PPC_FRAME, 0x4ee4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CompareText", carbon_intl_CompareText, ROMLIB_CARBON_PPC_FRAME, 0x4f98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IdenticalText", carbon_intl_IdenticalText, ROMLIB_CARBON_PPC_FRAME, 0x5044, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TextOrder", carbon_intl_TextOrder, ROMLIB_CARBON_PPC_FRAME, 0x50f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LanguageOrder", carbon_intl_LanguageOrder, ROMLIB_CARBON_PPC_FRAME, 0x51b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ScriptOrder", carbon_intl_ScriptOrder, ROMLIB_CARBON_PPC_FRAME, 0xa6e20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClearIntlResourceCache", carbon_intl_ClearIntlResourceCache, ROMLIB_CARBON_PPC_FRAME, 0x513, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIntlResource", carbon_intl_GetIntlResource, ROMLIB_CARBON_PPC_FRAME, 0x6fe, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIntlResourceTable", carbon_intl_GetIntlResourceTable, ROMLIB_CARBON_PPC_FRAME, 0x59c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushEventQueue", carbon_event_FlushEventQueue, ROMLIB_CARBON_PPC_FRAME, 0x43a14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FlushEventsMatchingListFromQueue", carbon_event_FlushEventsMatchingListFromQueue, ROMLIB_CARBON_PPC_FRAME,
     0x43870, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FindSpecificEventInQueue", carbon_event_FindSpecificEventInQueue, ROMLIB_CARBON_PPC_FRAME, 0x44194, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ReceiveNextEvent", carbon_event_ReceiveNextEvent, ROMLIB_CARBON_PPC_FRAME, 0x3b058, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QuitEventLoop", carbon_event_QuitEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x417bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BeginAppModalStateForWindow", carbon_event_BeginAppModalStateForWindow, ROMLIB_CARBON_PPC_FRAME, 0x41df4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_BeginAppModalStateForWindow", carbon_event__BeginAppModalStateForWindow, ROMLIB_CARBON_PPC_FRAME, 0x41ee0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"EndAppModalStateForWindow", carbon_event_EndAppModalStateForWindow, ROMLIB_CARBON_PPC_FRAME, 0x42030, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_EndAppModalStateForWindow", carbon_event__EndAppModalStateForWindow, ROMLIB_CARBON_PPC_FRAME, 0x42070, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RunAppModalLoopForWindow", carbon_event_RunAppModalLoopForWindow, ROMLIB_CARBON_PPC_FRAME, 0x4213c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_RunAppModalLoopForWindow", carbon_event__RunAppModalLoopForWindow, ROMLIB_CARBON_PPC_FRAME, 0x42204, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QuitAppModalLoopForWindow", carbon_event_QuitAppModalLoopForWindow, ROMLIB_CARBON_PPC_FRAME, 0x4224c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_QuitAppModalLoopForWindow", carbon_event__QuitAppModalLoopForWindow, ROMLIB_CARBON_PPC_FRAME, 0x4228c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowModality", carbon_event_GetWindowModality, ROMLIB_CARBON_PPC_FRAME, 0x4f560, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowModality", carbon_event_SetWindowModality, ROMLIB_CARBON_PPC_FRAME, 0x4f624, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetEventTime", carbon_event_SetEventTime, ROMLIB_CARBON_PPC_FRAME, 0x44ebc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetEventPriority", carbon_event_GetEventPriority, ROMLIB_CARBON_PPC_FRAME, 0x44f24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetEventParameter", carbon_event_SetEventParameter, ROMLIB_CARBON_PPC_FRAME, 0x45198, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEventParameter", carbon_event_GetEventParameter, ROMLIB_CARBON_PPC_FRAME, 0x45290, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentEventTime", carbon_event_GetCurrentEventTime, ROMLIB_CARBON_PPC_FRAME, 0x42668, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentKeyModifiers", carbon_event_GetCurrentKeyModifiers, ROMLIB_CARBON_PPC_FRAME, 0x426d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackMouseLocation", carbon_event_TrackMouseLocation, ROMLIB_CARBON_PPC_FRAME, 0x47c18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackMouseLocationWithOptions", carbon_event_TrackMouseLocationWithOptions, ROMLIB_CARBON_PPC_FRAME, 0x477ac,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TrackMouseRegion", carbon_event_TrackMouseRegion, ROMLIB_CARBON_PPC_FRAME, 0x47c50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetLastUserEventTime", carbon_event_GetLastUserEventTime, ROMLIB_CARBON_PPC_FRAME, 0x44188, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMainEventLoop", carbon_event_GetMainEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x41024, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowEventTarget", carbon_event_GetWindowEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x4c070, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlEventTarget", carbon_event_GetControlEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x3ac34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuEventTarget", carbon_event_GetMenuEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x3f880, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallStandardEventHandler", carbon_event_InstallStandardEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x46bf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentEventLoop", carbon_event_GetCurrentEventLoop, ROMLIB_CARBON_PPC_FRAME, 0x4104c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMainEventQueue", carbon_event_GetMainEventQueue, ROMLIB_CARBON_PPC_FRAME, 0x42eb4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentEventQueue", carbon_event_GetCurrentEventQueue, ROMLIB_CARBON_PPC_FRAME, 0x42f64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PostEventToQueue", carbon_event_PostEventToQueue, ROMLIB_CARBON_PPC_FRAME, 0x434ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNumEventsInQueue", carbon_event_GetNumEventsInQueue, ROMLIB_CARBON_PPC_FRAME, 0x43594, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveEventFromQueue", carbon_event_RemoveEventFromQueue, ROMLIB_CARBON_PPC_FRAME, 0x43614, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsEventInQueue", carbon_event_IsEventInQueue, ROMLIB_CARBON_PPC_FRAME, 0x43768, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetApplicationEventTarget", carbon_event_GetApplicationEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x3f7d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEventDispatcherTarget", carbon_event_GetEventDispatcherTarget, ROMLIB_CARBON_PPC_FRAME, 0x3dc0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetUserFocusEventTarget", carbon_event_GetUserFocusEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x3f998, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallEventHandler", carbon_event_InstallEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x46424, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveEventHandler", carbon_event_RemoveEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x47390, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AddEventTypesToHandler", carbon_event_AddEventTypesToHandler, ROMLIB_CARBON_PPC_FRAME, 0x46f14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveEventTypesFromHandler", carbon_event_RemoveEventTypesFromHandler, ROMLIB_CARBON_PPC_FRAME, 0x4726c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SendEventToEventTarget", carbon_event_SendEventToEventTarget, ROMLIB_CARBON_PPC_FRAME, 0x46dc0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CallNextEventHandler", carbon_event_CallNextEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x46df8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallEventLoopTimer", carbon_event_InstallEventLoopTimer, ROMLIB_CARBON_PPC_FRAME, 0x418d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveEventLoopTimer", carbon_event_RemoveEventLoopTimer, ROMLIB_CARBON_PPC_FRAME, 0x41a24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetEventLoopTimerNextFireTime", carbon_event_SetEventLoopTimerNextFireTime, ROMLIB_CARBON_PPC_FRAME, 0x41b18,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionSetPSInjectionData", ROMlib_carbon_PMSessionSetPSInjectionData, ROMLIB_CARBON_PPC_FRAME, 0x8f970, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"__PMDebugAssert", ROMlib_carbon_PMDebugAssert, ROMLIB_CARBON_PPC_FRAME, 0x82ac0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__PMDebugComment", ROMlib_carbon_PMDebugComment, ROMLIB_CARBON_PPC_FRAME, 0x82af8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_PMDebugBreak", ROMlib_carbon_PMDebugBreak, ROMLIB_CARBON_PPC_FRAME, 0x82c10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"__PMDebugWriteCFDataToFile", ROMlib_carbon_PMDebugWriteCFDataToFile, ROMLIB_CARBON_PPC_FRAME, 0x82b34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMLogAdd", ROMlib_carbon_PMLogAdd, ROMLIB_CARBON_PPC_FRAME, 0x97044, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMLogInit", ROMlib_carbon_PMLogInit, ROMLIB_CARBON_PPC_FRAME, 0x9703c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"KeyIsInternal", ROMlib_carbon_KeyIsInternal, ROMLIB_CARBON_PPC_FRAME, 0x7ea00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionBeginDocumentNoDialog", ROMlib_carbon_PMSessionBeginDocumentNoDialog, ROMLIB_CARBON_PPC_FRAME, 0x8e86c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionEndDocumentNoDialog", ROMlib_carbon_PMSessionEndDocumentNoDialog, ROMLIB_CARBON_PPC_FRAME, 0x8e9f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionBeginPageNoDialog", ROMlib_carbon_PMSessionBeginPageNoDialog, ROMLIB_CARBON_PPC_FRAME, 0x8eae8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionEndPageNoDialog", ROMlib_carbon_PMSessionEndPageNoDialog, ROMLIB_CARBON_PPC_FRAME, 0x8ec64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPostScriptBegin", ROMlib_carbon_PMSessionPostScriptBegin, ROMLIB_CARBON_PPC_FRAME, 0x8f630, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPostScriptEnd", ROMlib_carbon_PMSessionPostScriptEnd, ROMLIB_CARBON_PPC_FRAME, 0x8f6f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionSetDocumentFormatGeneration", ROMlib_carbon_PMSessionSetDocumentFormatGeneration,
     ROMLIB_CARBON_PPC_FRAME, 0x8fc6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPageSetupDialog", ROMlib_carbon_PMSessionPageSetupDialog, ROMLIB_CARBON_PPC_FRAME, 0x93f44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPrintDialog", ROMlib_carbon_PMSessionPrintDialog, ROMLIB_CARBON_PPC_FRAME, 0x94068, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionBeginDocument", ROMlib_carbon_PMSessionBeginDocument, ROMLIB_CARBON_PPC_FRAME, 0x9516c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionEndDocument", ROMlib_carbon_PMSessionEndDocument, ROMLIB_CARBON_PPC_FRAME, 0x95190, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionBeginPage", ROMlib_carbon_PMSessionBeginPage, ROMLIB_CARBON_PPC_FRAME, 0x951b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionEndPage", ROMlib_carbon_PMSessionEndPage, ROMLIB_CARBON_PPC_FRAME, 0x951d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMBegin", ROMlib_carbon_PMBegin, ROMLIB_CARBON_PPC_FRAME, 0x90998, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPageSetupDialogInit", ROMlib_carbon_PMSessionPageSetupDialogInit, ROMLIB_CARBON_PPC_FRAME, 0x941d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPrintDialogInit", ROMlib_carbon_PMSessionPrintDialogInit, ROMLIB_CARBON_PPC_FRAME, 0x942f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPrintDialogMain", ROMlib_carbon_PMSessionPrintDialogMain, ROMLIB_CARBON_PPC_FRAME, 0x94450, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPageSetupDialogMain", ROMlib_carbon_PMSessionPageSetupDialogMain, ROMLIB_CARBON_PPC_FRAME, 0x9459c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrintDialogInit", ROMlib_carbon_PMPrintDialogInit, ROMLIB_CARBON_PPC_FRAME, 0x947dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPageSetupDialogInit", ROMlib_carbon_PMPageSetupDialogInit, ROMLIB_CARBON_PPC_FRAME, 0x9477c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrintDialogInitWithPageFormat", ROMlib_carbon_PMPrintDialogInitWithPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x94920,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMPrintDialogMain", ROMlib_carbon_PMPrintDialogMain, ROMLIB_CARBON_PPC_FRAME, 0x94984, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPageSetupDialogMain", ROMlib_carbon_PMPageSetupDialogMain, ROMLIB_CARBON_PPC_FRAME, 0x949ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionSetDataInSession", ROMlib_carbon_PMSessionSetDataInSession, ROMLIB_CARBON_PPC_FRAME, 0x8ed54, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGetDataFromSession", ROMlib_carbon_PMSessionGetDataFromSession, ROMLIB_CARBON_PPC_FRAME, 0x8ee7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPrinterResolution", ROMlib_carbon_PMGetPrinterResolution, ROMLIB_CARBON_PPC_FRAME, 0x93454, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPrinterResolutionCount", ROMlib_carbon_PMGetPrinterResolutionCount, ROMLIB_CARBON_PPC_FRAME, 0x93528, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetIndexedPrinterResolution", ROMlib_carbon_PMGetIndexedPrinterResolution, ROMLIB_CARBON_PPC_FRAME, 0x935ec,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetLanguageInfo", ROMlib_carbon_PMGetLanguageInfo, ROMLIB_CARBON_PPC_FRAME, 0x938b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDriverReleaseInfo", ROMlib_carbon_PMGetDriverReleaseInfo, ROMLIB_CARBON_PPC_FRAME, 0x93984, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDriverCreator", ROMlib_carbon_PMGetDriverCreator, ROMLIB_CARBON_PPC_FRAME, 0x93a48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPostScriptBegin", ROMlib_carbon_PMPostScriptBegin, ROMLIB_CARBON_PPC_FRAME, 0x93b0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPostScriptEnd", ROMlib_carbon_PMPostScriptEnd, ROMLIB_CARBON_PPC_FRAME, 0x93b80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMPostScriptFile", ROMlib_carbon_PMPostScriptFile, ROMLIB_CARBON_PPC_FRAME, 0x93cf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPageSetupDialog", ROMlib_carbon_PMPageSetupDialog, ROMLIB_CARBON_PPC_FRAME, 0x946b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrintDialog", ROMlib_carbon_PMPrintDialog, ROMLIB_CARBON_PPC_FRAME, 0x94718, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMBeginDocument", ROMlib_carbon_PMBeginDocument, ROMLIB_CARBON_PPC_FRAME, 0x951fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMEndDocument", ROMlib_carbon_PMEndDocument, ROMLIB_CARBON_PPC_FRAME, 0x952a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMBeginPage", ROMlib_carbon_PMBeginPage, ROMLIB_CARBON_PPC_FRAME, 0x95310, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMEndPage", ROMlib_carbon_PMEndPage, ROMLIB_CARBON_PPC_FRAME, 0x953a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetGrafPtr", ROMlib_carbon_PMGetGrafPtr, ROMLIB_CARBON_PPC_FRAME, 0x90ae8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMIsPostScriptDriver", ROMlib_carbon_PMIsPostScriptDriver, ROMLIB_CARBON_PPC_FRAME, 0x937fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionMakeOldPrintRecord", ROMlib_carbon_PMSessionMakeOldPrintRecord, ROMLIB_CARBON_PPC_FRAME, 0x8f340, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionConvertOldPrintRecord", ROMlib_carbon_PMSessionConvertOldPrintRecord, ROMLIB_CARBON_PPC_FRAME, 0x8f238,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMakeOldPrintRecord", ROMlib_carbon_PMMakeOldPrintRecord, ROMLIB_CARBON_PPC_FRAME, 0x90da0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMConvertOldPrintRecord", ROMlib_carbon_PMConvertOldPrintRecord, ROMLIB_CARBON_PPC_FRAME, 0x936c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCFPrefsCopyMutableArray", ROMlib_carbon_PMCFPrefsCopyMutableArray, ROMLIB_CARBON_PPC_FRAME, 0x95af8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCFTypeIsStringOrArrayOfStrings", ROMlib_carbon_PMCFTypeIsStringOrArrayOfStrings, ROMLIB_CARBON_PPC_FRAME,
     0x95fe4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMCopyPageFormat", ROMlib_carbon_PMCopyPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x923c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCopyPrintSettings", ROMlib_carbon_PMCopyPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x90e8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFArray", ROMlib_carbon_PMCreateCFArray, ROMLIB_CARBON_PPC_FRAME, 0x956ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMReadCFDataFromFile", ROMlib_carbon_PMReadCFDataFromFile, ROMLIB_CARBON_PPC_FRAME, 0x95cc0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMWriteCFDataToFile", ROMlib_carbon_PMWriteCFDataToFile, ROMLIB_CARBON_PPC_FRAME, 0x95bc4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMReadCFPropertyListFromFile", ROMlib_carbon_PMReadCFPropertyListFromFile, ROMLIB_CARBON_PPC_FRAME, 0x95f0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMWriteCFPropertyListToFile", ROMlib_carbon_PMWriteCFPropertyListToFile, ROMLIB_CARBON_PPC_FRAME, 0x95e34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateSubTicketKey", ROMlib_carbon_CreateSubTicketKey, ROMLIB_CARBON_PPC_FRAME, 0x7ebe4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindAllSubTickets", ROMlib_carbon_FindAllSubTickets, ROMLIB_CARBON_PPC_FRAME, 0x7f4e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindSubDict", ROMlib_carbon_FindSubDict, ROMLIB_CARBON_PPC_FRAME, 0x7f1e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SearchLeafForItem", ROMlib_carbon_SearchLeafForItem, ROMLIB_CARBON_PPC_FRAME, 0x7f278, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SearchNodeForItem", ROMlib_carbon_SearchNodeForItem, ROMLIB_CARBON_PPC_FRAME, 0x7f358, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindEnumTicketType", ROMlib_carbon_FindEnumTicketType, ROMLIB_CARBON_PPC_FRAME, 0x7eef8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ValidItem", ROMlib_carbon_ValidItem, ROMLIB_CARBON_PPC_FRAME, 0x7e0a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddItem", ROMlib_carbon_AddItem, ROMLIB_CARBON_PPC_FRAME, 0x7e674, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UpdateItem", ROMlib_carbon_UpdateItem, ROMLIB_CARBON_PPC_FRAME, 0x7e870, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BuildItemDictionary", ROMlib_carbon_BuildItemDictionary, ROMLIB_CARBON_PPC_FRAME, 0x7e158, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetItemArrayAndDict", ROMlib_carbon_GetItemArrayAndDict, ROMLIB_CARBON_PPC_FRAME, 0x7e318, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetLockedBitState", ROMlib_carbon_GetLockedBitState, ROMLIB_CARBON_PPC_FRAME, 0x7e3d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetLockedBitState", ROMlib_carbon_SetLockedBitState, ROMLIB_CARBON_PPC_FRAME, 0x7e498, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LockOrUnlockItem", ROMlib_carbon_LockOrUnlockItem, ROMLIB_CARBON_PPC_FRAME, 0x7e59c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMTicketGetTypedItem", ROMlib_carbon_PMTicketGetTypedItem, ROMLIB_CARBON_PPC_FRAME, 0x7e980, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveMetaData", ROMlib_carbon_RemoveMetaData, ROMLIB_CARBON_PPC_FRAME, 0x7eb00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetProfile", ROMlib_carbon_PMSetProfile, ROMLIB_CARBON_PPC_FRAME, 0x92070, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexCreate", ROMlib_carbon_PMMutexCreate, ROMLIB_CARBON_PPC_FRAME, 0x97648, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexRetain", ROMlib_carbon_PMMutexRetain, ROMLIB_CARBON_PPC_FRAME, 0x9772c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexRelease", ROMlib_carbon_PMMutexRelease, ROMLIB_CARBON_PPC_FRAME, 0x977b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexLock", ROMlib_carbon_PMMutexLock, ROMLIB_CARBON_PPC_FRAME, 0x97854, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexTryLock", ROMlib_carbon_PMMutexTryLock, ROMLIB_CARBON_PPC_FRAME, 0x978e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMMutexUnlock", ROMlib_carbon_PMMutexUnlock, ROMLIB_CARBON_PPC_FRAME, 0x9798c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMTicketSetRetainCount", ROMlib_carbon_PMTicketSetRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x80354, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMTicketLock", ROMlib_carbon_PMTicketLock, ROMLIB_CARBON_PPC_FRAME, 0x810b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMTicketUnlock", ROMlib_carbon_PMTicketUnlock, ROMLIB_CARBON_PPC_FRAME, 0x8110c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFStringFromCFIndex", ROMlib_carbon_PMCreateCFStringFromCFIndex, ROMLIB_CARBON_PPC_FRAME, 0x954e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCStringFromCFString", ROMlib_carbon_PMCreateCStringFromCFString, ROMLIB_CARBON_PPC_FRAME, 0x95568, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFArrayFromPMRect", ROMlib_carbon_PMCreateCFArrayFromPMRect, ROMLIB_CARBON_PPC_FRAME, 0x95780, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFArrayFromPMResolution", ROMlib_carbon_PMCreateCFArrayFromPMResolution, ROMLIB_CARBON_PPC_FRAME, 0x95980,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFNumberFromDouble", ROMlib_carbon_PMCreateCFNumberFromDouble, ROMLIB_CARBON_PPC_FRAME, 0x9562c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFNumberFromSInt32", ROMlib_carbon_PMCreateCFNumberFromSInt32, ROMLIB_CARBON_PPC_FRAME, 0x9568c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFStringFromCString", ROMlib_carbon_PMCreateCFStringFromCString, ROMLIB_CARBON_PPC_FRAME, 0x9542c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateCFStringFromPString", ROMlib_carbon_PMCreateCFStringFromPString, ROMLIB_CARBON_PPC_FRAME, 0x95488, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreatePMRectFromCFArray", ROMlib_carbon_PMCreatePMRectFromCFArray, ROMLIB_CARBON_PPC_FRAME, 0x95908, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreatePMResolutionFromCFArray", ROMlib_carbon_PMCreatePMResolutionFromCFArray, ROMLIB_CARBON_PPC_FRAME, 0x95a80,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMCreatePageFormat", ROMlib_carbon_PMCreatePageFormat, ROMLIB_CARBON_PPC_FRAME, 0x92330, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreatePrintSettings", ROMlib_carbon_PMCreatePrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x90df4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMCreateSession", ROMlib_carbon_PMCreateSession, ROMLIB_CARBON_PPC_FRAME, 0x8e280, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMDefaultPageFormat", ROMlib_carbon_PMDefaultPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x924ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMDefaultPrintSettings", ROMlib_carbon_PMDefaultPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x90f84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMDisableColorSync", ROMlib_carbon_PMDisableColorSync, ROMLIB_CARBON_PPC_FRAME, 0x93788, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMDisposePageFormat", ROMlib_carbon_PMDisposePageFormat, ROMLIB_CARBON_PPC_FRAME, 0x92530, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMDisposePrintSettings", ROMlib_carbon_PMDisposePrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x91008, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMEnableColorSync", ROMlib_carbon_PMEnableColorSync, ROMLIB_CARBON_PPC_FRAME, 0x93714, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMEnd", ROMlib_carbon_PMEnd, ROMLIB_CARBON_PPC_FRAME, 0x90a34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMError", ROMlib_carbon_PMError, ROMLIB_CARBON_PPC_FRAME, 0x90c24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMFlattenPageFormat", ROMlib_carbon_PMFlattenPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x925b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMFlattenPrintSettings", ROMlib_carbon_PMFlattenPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x91088, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGeneral", ROMlib_carbon_PMGeneral, ROMLIB_CARBON_PPC_FRAME, 0x90d1c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetAdjustedPageRect", ROMlib_carbon_PMGetAdjustedPageRect, ROMLIB_CARBON_PPC_FRAME, 0x92780, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetAdjustedPaperRect", ROMlib_carbon_PMGetAdjustedPaperRect, ROMLIB_CARBON_PPC_FRAME, 0x92860, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetColorMode", ROMlib_carbon_PMGetColorMode, ROMLIB_CARBON_PPC_FRAME, 0x9124c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetCopies", ROMlib_carbon_PMGetCopies, ROMLIB_CARBON_PPC_FRAME, 0x9132c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDestination", ROMlib_carbon_PMGetDestination, ROMLIB_CARBON_PPC_FRAME, 0x91168, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDialogAccepted", ROMlib_carbon_PMGetDialogAccepted, ROMLIB_CARBON_PPC_FRAME, 0x94f10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDialogDone", ROMlib_carbon_PMGetDialogDone, ROMLIB_CARBON_PPC_FRAME, 0x94fdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetDialogPtr", ROMlib_carbon_PMGetDialogPtr, ROMLIB_CARBON_PPC_FRAME, 0x94a50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetFirstPage", ROMlib_carbon_PMGetFirstPage, ROMLIB_CARBON_PPC_FRAME, 0x9140c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetItemProc", ROMlib_carbon_PMGetItemProc, ROMLIB_CARBON_PPC_FRAME, 0x94cb4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetJobNameCFString", ROMlib_carbon_PMGetJobNameCFString, ROMLIB_CARBON_PPC_FRAME, 0x914ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetJobName", ROMlib_carbon_PMGetJobName, ROMLIB_CARBON_PPC_FRAME, 0x915cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetScale", ROMlib_carbon_PMGetScale, ROMLIB_CARBON_PPC_FRAME, 0x92d08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetLastPage", ROMlib_carbon_PMGetLastPage, ROMLIB_CARBON_PPC_FRAME, 0x916a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetModalFilterProc", ROMlib_carbon_PMGetModalFilterProc, ROMLIB_CARBON_PPC_FRAME, 0x94b1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetOrientation", ROMlib_carbon_PMGetOrientation, ROMLIB_CARBON_PPC_FRAME, 0x92940, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPageFormatExtendedData", ROMlib_carbon_PMGetPageFormatExtendedData, ROMLIB_CARBON_PPC_FRAME, 0x92690, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPageRange", ROMlib_carbon_PMGetPageRange, ROMLIB_CARBON_PPC_FRAME, 0x91784, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPhysicalPageSize", ROMlib_carbon_PMGetPhysicalPageSize, ROMLIB_CARBON_PPC_FRAME, 0x92be0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPhysicalPaperSize", ROMlib_carbon_PMGetPhysicalPaperSize, ROMLIB_CARBON_PPC_FRAME, 0x92ce4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetPrintSettingsExtendedData", ROMlib_carbon_PMGetPrintSettingsExtendedData, ROMLIB_CARBON_PPC_FRAME, 0x9187c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetResolution", ROMlib_carbon_PMGetResolution, ROMLIB_CARBON_PPC_FRAME, 0x92a20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMGetUnadjustedPageRect", ROMlib_carbon_PMGetUnadjustedPageRect, ROMLIB_CARBON_PPC_FRAME, 0x92b00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMGetUnadjustedPaperRect", ROMlib_carbon_PMGetUnadjustedPaperRect, ROMLIB_CARBON_PPC_FRAME, 0x92c04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMNewPageFormat", ROMlib_carbon_PMNewPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x932d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMNewPrintSettings", ROMlib_carbon_PMNewPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x921ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPostScriptData", ROMlib_carbon_PMPostScriptData, ROMLIB_CARBON_PPC_FRAME, 0x93c5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPostScriptHandle", ROMlib_carbon_PMPostScriptHandle, ROMLIB_CARBON_PPC_FRAME, 0x93bd8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetDescriptionURL", ROMlib_carbon_PMPrinterGetDescriptionURL, ROMLIB_CARBON_PPC_FRAME, 0x9010c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetDriverCreator", ROMlib_carbon_PMPrinterGetDriverCreator, ROMLIB_CARBON_PPC_FRAME, 0x9088c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetDriverReleaseInfo", ROMlib_carbon_PMPrinterGetDriverReleaseInfo, ROMLIB_CARBON_PPC_FRAME, 0x90754,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetIndexedPrinterResolution", ROMlib_carbon_PMPrinterGetIndexedPrinterResolution,
     ROMLIB_CARBON_PPC_FRAME, 0x904d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetLanguageInfo", ROMlib_carbon_PMPrinterGetLanguageInfo, ROMLIB_CARBON_PPC_FRAME, 0x9061c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetPrinterResolution", ROMlib_carbon_PMPrinterGetPrinterResolution, ROMLIB_CARBON_PPC_FRAME, 0x90254,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMPrinterGetPrinterResolutionCount", ROMlib_carbon_PMPrinterGetPrinterResolutionCount, ROMLIB_CARBON_PPC_FRAME,
     0x9039c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMRelease", ROMlib_carbon_PMRelease, ROMLIB_CARBON_PPC_FRAME, 0x8e20c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMRetain", ROMlib_carbon_PMRetain, ROMLIB_CARBON_PPC_FRAME, 0x8e198, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionDefaultPageFormat", ROMlib_carbon_PMSessionDefaultPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x8e470, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionDefaultPrintSettings", ROMlib_carbon_PMSessionDefaultPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x8e35c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionDisableColorSync", ROMlib_carbon_PMSessionDisableColorSync, ROMLIB_CARBON_PPC_FRAME, 0x8f560, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionEnableColorSync", ROMlib_carbon_PMSessionEnableColorSync, ROMLIB_CARBON_PPC_FRAME, 0x8f490, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionError", ROMlib_carbon_PMSessionError, ROMLIB_CARBON_PPC_FRAME, 0x8efa4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGeneral", ROMlib_carbon_PMSessionGeneral, ROMLIB_CARBON_PPC_FRAME, 0x8f11c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGetCurrentPrinter", ROMlib_carbon_PMSessionGetCurrentPrinter, ROMLIB_CARBON_PPC_FRAME, 0x90048, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGetDocumentFormatGeneration", ROMlib_carbon_PMSessionGetDocumentFormatGeneration,
     ROMLIB_CARBON_PPC_FRAME, 0x8fb90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGetDocumentFormatSupported", ROMlib_carbon_PMSessionGetDocumentFormatSupported, ROMLIB_CARBON_PPC_FRAME,
     0x8fdc8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionGetGraphicsContext", ROMlib_carbon_PMSessionGetGraphicsContext, ROMLIB_CARBON_PPC_FRAME, 0x8ff70, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionIsDocumentFormatSupported", ROMlib_carbon_PMSessionIsDocumentFormatSupported, ROMLIB_CARBON_PPC_FRAME,
     0x8fe9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPostScriptData", ROMlib_carbon_PMSessionPostScriptData, ROMLIB_CARBON_PPC_FRAME, 0x8f894, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPostScriptFile", ROMlib_carbon_PMSessionPostScriptFile, ROMLIB_CARBON_PPC_FRAME, 0x8fab4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionPostScriptHandle", ROMlib_carbon_PMSessionPostScriptHandle, ROMLIB_CARBON_PPC_FRAME, 0x8f7b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionSetError", ROMlib_carbon_PMSessionSetError, ROMLIB_CARBON_PPC_FRAME, 0x8f050, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionSetIdleProc", ROMlib_carbon_PMSessionSetIdleProc, ROMLIB_CARBON_PPC_FRAME, 0x8e7b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionValidatePageFormat", ROMlib_carbon_PMSessionValidatePageFormat, ROMLIB_CARBON_PPC_FRAME, 0x8e69c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSessionValidatePrintSettings", ROMlib_carbon_PMSessionValidatePrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x8e584,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetAdjustedPageRect", ROMlib_carbon_PMSetAdjustedPageRect, ROMLIB_CARBON_PPC_FRAME, 0x93e40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetAdjustedPaperRect", ROMlib_carbon_PMSetAdjustedPaperRect, ROMLIB_CARBON_PPC_FRAME, 0x93d4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetColorMode", ROMlib_carbon_PMSetColorMode, ROMLIB_CARBON_PPC_FRAME, 0x9196c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetCopies", ROMlib_carbon_PMSetCopies, ROMLIB_CARBON_PPC_FRAME, 0x91a38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetDialogAccepted", ROMlib_carbon_PMSetDialogAccepted, ROMLIB_CARBON_PPC_FRAME, 0x94e4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetDialogDone", ROMlib_carbon_PMSetDialogDone, ROMLIB_CARBON_PPC_FRAME, 0x950a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetError", ROMlib_carbon_PMSetError, ROMLIB_CARBON_PPC_FRAME, 0x90c98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetFirstPage", ROMlib_carbon_PMSetFirstPage, ROMLIB_CARBON_PPC_FRAME, 0x91b14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetIdleProc", ROMlib_carbon_PMSetIdleProc, ROMLIB_CARBON_PPC_FRAME, 0x90ba0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetItemProc", ROMlib_carbon_PMSetItemProc, ROMLIB_CARBON_PPC_FRAME, 0x94d80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetJobNameCFString", ROMlib_carbon_PMSetJobNameCFString, ROMLIB_CARBON_PPC_FRAME, 0x91bf4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetJobName", ROMlib_carbon_PMSetJobName, ROMLIB_CARBON_PPC_FRAME, 0x91cd4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetScale", ROMlib_carbon_PMSetScale, ROMLIB_CARBON_PPC_FRAME, 0x931fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetUnadjustedPaperRect", ROMlib_carbon_PMSetUnadjustedPaperRect, ROMLIB_CARBON_PPC_FRAME, 0x92ef8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetPhysicalPaperSize", ROMlib_carbon_PMSetPhysicalPaperSize, ROMLIB_CARBON_PPC_FRAME, 0x9301c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetLastPage", ROMlib_carbon_PMSetLastPage, ROMLIB_CARBON_PPC_FRAME, 0x91db8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetModalFilterProc", ROMlib_carbon_PMSetModalFilterProc, ROMLIB_CARBON_PPC_FRAME, 0x94be8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetOrientation", ROMlib_carbon_PMSetOrientation, ROMLIB_CARBON_PPC_FRAME, 0x93040, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetPageFormatExtendedData", ROMlib_carbon_PMSetPageFormatExtendedData, ROMLIB_CARBON_PPC_FRAME, 0x92e10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMSetPageRange", ROMlib_carbon_PMSetPageRange, ROMLIB_CARBON_PPC_FRAME, 0x91e98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetPrintSettingsExtendedData", ROMlib_carbon_PMSetPrintSettingsExtendedData, ROMLIB_CARBON_PPC_FRAME, 0x91f88,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMSetResolution", ROMlib_carbon_PMSetResolution, ROMLIB_CARBON_PPC_FRAME, 0x9311c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PMUnflattenPageFormat", ROMlib_carbon_PMUnflattenPageFormat, ROMLIB_CARBON_PPC_FRAME, 0x93310, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMUnflattenPrintSettings", ROMlib_carbon_PMUnflattenPrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x921ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMValidatePageFormat", ROMlib_carbon_PMValidatePageFormat, ROMLIB_CARBON_PPC_FRAME, 0x933c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PMValidatePrintSettings", ROMlib_carbon_PMValidatePrintSettings, ROMLIB_CARBON_PPC_FRAME, 0x9229c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateTextLayout", carbon_ATSUCreateTextLayout, ROMLIB_CARBON_PPC_FRAME, 0x26c48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateTextLayoutWithTextPtr", carbon_ATSUCreateTextLayoutWithTextPtr, ROMLIB_CARBON_PPC_FRAME, 0x26de0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateTextLayoutWithTextHandle", carbon_ATSUCreateTextLayoutWithTextHandle, ROMLIB_CARBON_PPC_FRAME, 0x26d04,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateAndCopyTextLayout", carbon_ATSUCreateAndCopyTextLayout, ROMLIB_CARBON_PPC_FRAME, 0x26ae0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUDisposeTextLayout", carbon_ATSUDisposeTextLayout, ROMLIB_CARBON_PPC_FRAME, 0x26f78, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetTextPointerLocation", carbon_ATSUSetTextPointerLocation, ROMLIB_CARBON_PPC_FRAME, 0x29ca0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetTextHandleLocation", carbon_ATSUSetTextHandleLocation, ROMLIB_CARBON_PPC_FRAME, 0x29b30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetRunStyle", carbon_ATSUSetRunStyle, ROMLIB_CARBON_PPC_FRAME, 0x2991c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetRunStyle", carbon_ATSUGetRunStyle, ROMLIB_CARBON_PPC_FRAME, 0x28660, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetLayoutControls", carbon_ATSUSetLayoutControls, ROMLIB_CARBON_PPC_FRAME, 0x2978c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetLayoutControl", carbon_ATSUGetLayoutControl, ROMLIB_CARBON_PPC_FRAME, 0x284d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAllLayoutControls", carbon_ATSUGetAllLayoutControls, ROMLIB_CARBON_PPC_FRAME, 0x27718, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearLayoutControls", carbon_ATSUClearLayoutControls, ROMLIB_CARBON_PPC_FRAME, 0x25fc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetLineControls", carbon_ATSUSetLineControls, ROMLIB_CARBON_PPC_FRAME, 0x29850, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetLineControl", carbon_ATSUGetLineControl, ROMLIB_CARBON_PPC_FRAME, 0x28594, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAllLineControls", carbon_ATSUGetAllLineControls, ROMLIB_CARBON_PPC_FRAME, 0x277d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearLineControls", carbon_ATSUClearLineControls, ROMLIB_CARBON_PPC_FRAME, 0x2607c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetSoftLineBreak", carbon_ATSUSetSoftLineBreak, ROMLIB_CARBON_PPC_FRAME, 0x299d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearSoftLineBreaks", carbon_ATSUClearSoftLineBreaks, ROMLIB_CARBON_PPC_FRAME, 0x26138, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUDrawText", carbon_ATSUDrawText, ROMLIB_CARBON_PPC_FRAME, 0x27034, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetTextHighlight", carbon_ATSUGetTextHighlight, ROMLIB_CARBON_PPC_FRAME, 0x2889c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUMeasureText", carbon_ATSUMeasureText, ROMLIB_CARBON_PPC_FRAME, 0x28e94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUMeasureTextImage", carbon_ATSUMeasureTextImage, ROMLIB_CARBON_PPC_FRAME, 0x28f68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUFONDtoFontID", carbon_ATSUFONDtoFontID, ROMLIB_CARBON_PPC_FRAME, 0x270f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUFontCount", carbon_ATSUFontCount, ROMLIB_CARBON_PPC_FRAME, 0x27364, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontNames", carbon_ATSUCountFontNames, ROMLIB_CARBON_PPC_FRAME, 0x26828, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontIDs", carbon_ATSUGetFontIDs, ROMLIB_CARBON_PPC_FRAME, 0x27ddc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSULoadGlyphVector", carbon_ATSULoadGlyphVector, ROMLIB_CARBON_PPC_FRAME, 0x2ab64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUConvertCharToGlyphs", carbon_ATSUConvertCharToGlyphs, ROMLIB_CARBON_PPC_FRAME, 0x2ac30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGlyphGetCurvePaths", carbon_ATSUGlyphGetCurvePaths, ROMLIB_CARBON_PPC_FRAME, 0x2a88c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGlyphGetQuadraticPaths", carbon_ATSUGlyphGetQuadraticPaths, ROMLIB_CARBON_PPC_FRAME, 0x2a6d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGlyphGetCubicPaths", carbon_ATSUGlyphGetCubicPaths, ROMLIB_CARBON_PPC_FRAME, 0x2a7b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCopyToHandle", carbon_ATSUCopyToHandle, ROMLIB_CARBON_PPC_FRAME, 0x26570, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUPasteFromHandle", carbon_ATSUPasteFromHandle, ROMLIB_CARBON_PPC_FRAME, 0x29268, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetContinuousAttributes", carbon_ATSUGetContinuousAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2795c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUMatchFontsToText", carbon_ATSUMatchFontsToText, ROMLIB_CARBON_PPC_FRAME, 0x28dc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUDrawGlyphInfo", carbon_ATSUDrawGlyphInfo, ROMLIB_CARBON_PPC_FRAME, 0x2a3c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TypeSelectFindItem", carbon_TypeSelectFindItem, ROMLIB_CARBON_PPC_FRAME, 0xa76, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TypeSelectClear", carbon_TypeSelectClear, ROMLIB_CARBON_PPC_FRAME, 0xa6e, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TypeSelectNewKey", carbon_TypeSelectNewKey, ROMLIB_CARBON_PPC_FRAME, 0xa5c, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TypeSelectCompare", carbon_TypeSelectCompare, ROMLIB_CARBON_PPC_FRAME, 0xa55, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CharacterType", carbon_CharacterType, ROMLIB_CARBON_PPC_FRAME, 0x6ac, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetGlyphInfo", carbon_ATSUGetGlyphInfo, ROMLIB_CARBON_PPC_FRAME, 0x2a2fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetGlyphBounds", carbon_ATSUGetGlyphBounds, ROMLIB_CARBON_PPC_FRAME, 0x28178, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGlyphGetIdealMetrics", carbon_ATSUGlyphGetIdealMetrics, ROMLIB_CARBON_PPC_FRAME, 0x2a490, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGlyphGetScreenMetrics", carbon_ATSUGlyphGetScreenMetrics, ROMLIB_CARBON_PPC_FRAME, 0x2a600, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCalculateBaselineDeltas", carbon_ATSUCalculateBaselineDeltas, ROMLIB_CARBON_PPC_FRAME, 0x25c44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetStyleGroup", carbon_ATSUGetStyleGroup, ROMLIB_CARBON_PPC_FRAME, 0x2acfc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUDisposeStyleGroup", carbon_ATSUDisposeStyleGroup, ROMLIB_CARBON_PPC_FRAME, 0x2ada8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetStyleIndex", carbon_ATSUGetStyleIndex, ROMLIB_CARBON_PPC_FRAME, 0x2ae64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetNativeCurveType", carbon_ATSUGetNativeCurveType, ROMLIB_CARBON_PPC_FRAME, 0x2a554, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUFontIDtoFOND", carbon_ATSUFontIDtoFOND, ROMLIB_CARBON_PPC_FRAME, 0x27420, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetIndFontName", carbon_ATSUGetIndFontName, ROMLIB_CARBON_PPC_FRAME, 0x2825c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUFindFontName", carbon_ATSUFindFontName, ROMLIB_CARBON_PPC_FRAME, 0x27280, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUFindFontFromName", carbon_ATSUFindFontFromName, ROMLIB_CARBON_PPC_FRAME, 0x271ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontFeatureTypes", carbon_ATSUCountFontFeatureTypes, ROMLIB_CARBON_PPC_FRAME, 0x266d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontFeatureTypes", carbon_ATSUGetFontFeatureTypes, ROMLIB_CARBON_PPC_FRAME, 0x27d20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontFeatureSelectors", carbon_ATSUCountFontFeatureSelectors, ROMLIB_CARBON_PPC_FRAME, 0x2661c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontFeatureSelectors", carbon_ATSUGetFontFeatureSelectors, ROMLIB_CARBON_PPC_FRAME, 0x27c4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontFeatureNameCode", carbon_ATSUGetFontFeatureNameCode, ROMLIB_CARBON_PPC_FRAME, 0x27b90, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontTracking", carbon_ATSUCountFontTracking, ROMLIB_CARBON_PPC_FRAME, 0x268d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetIndFontTracking", carbon_ATSUGetIndFontTracking, ROMLIB_CARBON_PPC_FRAME, 0x28340, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontVariations", carbon_ATSUCountFontVariations, ROMLIB_CARBON_PPC_FRAME, 0x26988, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetIndFontVariation", carbon_ATSUGetIndFontVariation, ROMLIB_CARBON_PPC_FRAME, 0x28404, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontVariationNameCode", carbon_ATSUGetFontVariationNameCode, ROMLIB_CARBON_PPC_FRAME, 0x28010, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCountFontInstances", carbon_ATSUCountFontInstances, ROMLIB_CARBON_PPC_FRAME, 0x2677c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontInstance", carbon_ATSUGetFontInstance, ROMLIB_CARBON_PPC_FRAME, 0x27e90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontInstanceNameCode", carbon_ATSUGetFontInstanceNameCode, ROMLIB_CARBON_PPC_FRAME, 0x27f5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearLayoutCache", carbon_ATSUClearLayoutCache, ROMLIB_CARBON_PPC_FRAME, 0x25f1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSInitializeGlyphVector", carbon_ATSInitializeGlyphVector, ROMLIB_CARBON_PPC_FRAME, 0x2a948, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSGrowGlyphVector", carbon_ATSGrowGlyphVector, ROMLIB_CARBON_PPC_FRAME, 0x2a9fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSSetStyleTransform", carbon_ATSSetStyleTransform, ROMLIB_CARBON_PPC_FRAME, 0x2b368, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSGetStyleTransform", carbon_ATSGetStyleTransform, ROMLIB_CARBON_PPC_FRAME, 0x2b414, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewFeaturesDialog", carbon_NewFeaturesDialog, ROMLIB_CARBON_PPC_FRAME, 0x246, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"StandardInternalAboutBox", carbon_StandardInternalAboutBox, ROMLIB_CARBON_PPC_FRAME, 0xa36, "MacDialogsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DTInstall", carbon_DTInstall, ROMLIB_CARBON_PPC_FRAME, 0x56b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PopupButtonCDEF", carbon_PopupButtonCDEF, ROMLIB_CARBON_PPC_FRAME, 0x39630, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ShrinkToFitEditFieldCDEF", carbon_ShrinkToFitEditFieldCDEF, ROMLIB_CARBON_PPC_FRAME, 0x36b1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSDrawGlyphs", carbon_ATSDrawGlyphs, ROMLIB_CARBON_PPC_FRAME, 0x2b720, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StandardGlyphs", carbon_StandardGlyphs, ROMLIB_CARBON_PPC_FRAME, 0x091f, "QuickDrawText", ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyDevicePositioning", carbon_ATSApplyDevicePositioning, ROMLIB_CARBON_PPC_FRAME, 0x2b638, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSCalculateBiDiLevels", carbon_ATSCalculateBiDiLevels, ROMLIB_CARBON_PPC_FRAME, 0x2af18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSLayoutText", carbon_ATSLayoutText, ROMLIB_CARBON_PPC_FRAME, 0x2b56c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyMorph", carbon_ATSApplyMorph, ROMLIB_CARBON_PPC_FRAME, 0x2afe4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyKerning", carbon_ATSApplyKerning, ROMLIB_CARBON_PPC_FRAME, 0x2b090, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyTracking", carbon_ATSApplyTracking, ROMLIB_CARBON_PPC_FRAME, 0x2b14c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyBaselines", carbon_ATSApplyBaselines, ROMLIB_CARBON_PPC_FRAME, 0x2b208, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyPositions", carbon_ATSApplyPositions, ROMLIB_CARBON_PPC_FRAME, 0x2b4c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSApplyJustification", carbon_ATSApplyJustification, ROMLIB_CARBON_PPC_FRAME, 0x2b2b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSClearGlyphVector", carbon_ATSClearGlyphVector, ROMLIB_CARBON_PPC_FRAME, 0x2aaa8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUIdle", carbon_ATSUIdle, ROMLIB_CARBON_PPC_FRAME, 0x28c50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUTextDeleted", carbon_ATSUTextDeleted, ROMLIB_CARBON_PPC_FRAME, 0x29f78, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUTextInserted", carbon_ATSUTextInserted, ROMLIB_CARBON_PPC_FRAME, 0x2a02c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCopyLineControls", carbon_ATSUCopyLineControls, ROMLIB_CARBON_PPC_FRAME, 0x264b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUHighlightText", carbon_ATSUHighlightText, ROMLIB_CARBON_PPC_FRAME, 0x28b8c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUUnhighlightText", carbon_ATSUUnhighlightText, ROMLIB_CARBON_PPC_FRAME, 0x2a238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUPositionToOffset", carbon_ATSUPositionToOffset, ROMLIB_CARBON_PPC_FRAME, 0x29314, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUOffsetToPosition", carbon_ATSUOffsetToPosition, ROMLIB_CARBON_PPC_FRAME, 0x290f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUNextCursorPosition", carbon_ATSUNextCursorPosition, ROMLIB_CARBON_PPC_FRAME, 0x29034, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUPreviousCursorPosition", carbon_ATSUPreviousCursorPosition, ROMLIB_CARBON_PPC_FRAME, 0x293e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSURightwardCursorPosition", carbon_ATSURightwardCursorPosition, ROMLIB_CARBON_PPC_FRAME, 0x2949c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSULeftwardCursorPosition", carbon_ATSULeftwardCursorPosition, ROMLIB_CARBON_PPC_FRAME, 0x28d0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUBreakLine", carbon_ATSUBreakLine, ROMLIB_CARBON_PPC_FRAME, 0x25b80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateAndCopyStyle", carbon_ATSUCreateAndCopyStyle, ROMLIB_CARBON_PPC_FRAME, 0x26a34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCompareStyles", carbon_ATSUCompareStyles, ROMLIB_CARBON_PPC_FRAME, 0x262a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCopyAttributes", carbon_ATSUCopyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2635c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUOverwriteAttributes", carbon_ATSUOverwriteAttributes, ROMLIB_CARBON_PPC_FRAME, 0x291bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUUnderwriteAttributes", carbon_ATSUUnderwriteAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2a18c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearStyle", carbon_ATSUClearStyle, ROMLIB_CARBON_PPC_FRAME, 0x261ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAttribute", carbon_ATSUGetAttribute, ROMLIB_CARBON_PPC_FRAME, 0x27898, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAllAttributes", carbon_ATSUGetAllAttributes, ROMLIB_CARBON_PPC_FRAME, 0x274d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearAttributes", carbon_ATSUClearAttributes, ROMLIB_CARBON_PPC_FRAME, 0x25cf8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetFontFeatures", carbon_ATSUSetFontFeatures, ROMLIB_CARBON_PPC_FRAME, 0x296d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearFontFeatures", carbon_ATSUClearFontFeatures, ROMLIB_CARBON_PPC_FRAME, 0x25dac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetVariations", carbon_ATSUSetVariations, ROMLIB_CARBON_PPC_FRAME, 0x29e10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUClearFontVariations", carbon_ATSUClearFontVariations, ROMLIB_CARBON_PPC_FRAME, 0x25e68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCopyLayoutControls", carbon_ATSUCopyLayoutControls, ROMLIB_CARBON_PPC_FRAME, 0x26408, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUTextMoved", carbon_ATSUTextMoved, ROMLIB_CARBON_PPC_FRAME, 0x2a0e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUCreateStyle", carbon_ATSUCreateStyle, ROMLIB_CARBON_PPC_FRAME, 0x26b8c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUDisposeStyle", carbon_ATSUDisposeStyle, ROMLIB_CARBON_PPC_FRAME, 0x26ebc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetStyleRefCon", carbon_ATSUGetStyleRefCon, ROMLIB_CARBON_PPC_FRAME, 0x287f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetStyleRefCon", carbon_ATSUSetStyleRefCon, ROMLIB_CARBON_PPC_FRAME, 0x29a84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUStyleIsEmpty", carbon_ATSUStyleIsEmpty, ROMLIB_CARBON_PPC_FRAME, 0x29ecc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetAttributes", carbon_ATSUSetAttributes, ROMLIB_CARBON_PPC_FRAME, 0x29558, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontFeature", carbon_ATSUGetFontFeature, ROMLIB_CARBON_PPC_FRAME, 0x27ad4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAllFontFeatures", carbon_ATSUGetAllFontFeatures, ROMLIB_CARBON_PPC_FRAME, 0x27590, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontVariationValue", carbon_ATSUGetFontVariationValue, ROMLIB_CARBON_PPC_FRAME, 0x280c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetAllFontVariations", carbon_ATSUGetAllFontVariations, ROMLIB_CARBON_PPC_FRAME, 0x27654, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetTextLayoutRefCon", carbon_ATSUGetTextLayoutRefCon, ROMLIB_CARBON_PPC_FRAME, 0x28968, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetTextLayoutRefCon", carbon_ATSUSetTextLayoutRefCon, ROMLIB_CARBON_PPC_FRAME, 0x29bf4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetTextLocation", carbon_ATSUGetTextLocation, ROMLIB_CARBON_PPC_FRAME, 0x28a14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetTransientFontMatching", carbon_ATSUGetTransientFontMatching, ROMLIB_CARBON_PPC_FRAME, 0x28ae0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetTransientFontMatching", carbon_ATSUSetTransientFontMatching, ROMLIB_CARBON_PPC_FRAME, 0x29d64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetSoftLineBreaks", carbon_ATSUGetSoftLineBreaks, ROMLIB_CARBON_PPC_FRAME, 0x28724, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUGetFontFallbacks", carbon_ATSUGetFontFallbacks, ROMLIB_CARBON_PPC_FRAME, 0x27a18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ATSUSetFontFallbacks", carbon_ATSUSetFontFallbacks, ROMLIB_CARBON_PPC_FRAME, 0x2961c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ActivateControl", carbon_ActivateControl, ROMLIB_CARBON_PPC_FRAME, 0x230, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DeactivateControl", carbon_DeactivateControl, ROMLIB_CARBON_PPC_FRAME, 0x23a, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsControlActive", carbon_IsControlActive, ROMLIB_CARBON_PPC_FRAME, 0x28e, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsControlVisible", carbon_IsControlVisible, ROMLIB_CARBON_PPC_FRAME, 0x266, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsValidControlHandle", carbon_IsValidControlHandle, ROMLIB_CARBON_PPC_FRAME, 0x60398, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetKeyboardFocus", carbon_SetKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x231, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetKeyboardFocus", carbon_GetKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x25f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ClearKeyboardFocus", carbon_ClearKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x284, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AdvanceKeyboardFocus", carbon_AdvanceKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x271, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReverseKeyboardFocus", carbon_ReverseKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x238, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IdleControls", carbon_IdleControls, ROMLIB_CARBON_PPC_FRAME, 0x27b, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogItemAsControl", carbon_GetDialogItemAsControl, ROMLIB_CARBON_PPC_FRAME, 0x240, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlData", carbon_GetControlData, ROMLIB_CARBON_PPC_FRAME, 0x252, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetControlData", carbon_SetControlData, ROMLIB_CARBON_PPC_FRAME, 0x261, "AppearanceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetControlDataSize", carbon_GetControlDataSize, ROMLIB_CARBON_PPC_FRAME, 0x23f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlFeatures", carbon_GetControlFeatures, ROMLIB_CARBON_PPC_FRAME, 0x241, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlID", carbon_GetControlID, ROMLIB_CARBON_PPC_FRAME, 0x6a3dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetControlID", carbon_SetControlID, ROMLIB_CARBON_PPC_FRAME, 0x6a2fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetControlByID", carbon_GetControlByID, ROMLIB_CARBON_PPC_FRAME, 0x6a4c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetControlCommandID", carbon_GetControlCommandID, ROMLIB_CARBON_PPC_FRAME, 0x69a34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetControlCommandID", carbon_SetControlCommandID, ROMLIB_CARBON_PPC_FRAME, 0x6a608, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowBounds", carbon_GetWindowBounds, ROMLIB_CARBON_PPC_FRAME, 0x593a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowRegion", carbon_GetWindowRegion, ROMLIB_CARBON_PPC_FRAME, 0x59214, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetAuxiliaryControlRecord", carbon_vector_GetAuxiliaryControlRecord, ROMLIB_CARBON_PPC_FRAME, 0x485,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetControlAction", carbon_vector_GetControlAction, ROMLIB_CARBON_PPC_FRAME, 0x527, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlMaximum", carbon_vector_GetControlMaximum, ROMLIB_CARBON_PPC_FRAME, 0x61e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlMinimum", carbon_vector_GetControlMinimum, ROMLIB_CARBON_PPC_FRAME, 0x5cf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlReference", carbon_GetControlReference, ROMLIB_CARBON_PPC_FRAME, 0x4c0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlTitle", carbon_GetControlTitle, ROMLIB_CARBON_PPC_FRAME, 0x505, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlValue", carbon_vector_GetControlValue, ROMLIB_CARBON_PPC_FRAME, 0x775, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlVariant", carbon_vector_GetControlVariant, ROMLIB_CARBON_PPC_FRAME, 0x64b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlAction", carbon_vector_SetControlAction, ROMLIB_CARBON_PPC_FRAME, 0x519, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlMaximum", carbon_vector_SetControlMaximum, ROMLIB_CARBON_PPC_FRAME, 0x602, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlMinimum", carbon_vector_SetControlMinimum, ROMLIB_CARBON_PPC_FRAME, 0x788, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlReference", carbon_SetControlReference, ROMLIB_CARBON_PPC_FRAME, 0x4f8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlTitle", carbon_SetControlTitle, ROMLIB_CARBON_PPC_FRAME, 0x4ee, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlTitleWithCFString", carbon_SetControlTitleWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x6a1c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextAndEncodingFromCFString", carbon_GetTextAndEncodingFromCFString, ROMLIB_CARBON_PPC_FRAME, 0x33518, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyControlTitleAsCFString", carbon_CopyControlTitleAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x6a250, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlValue", carbon_vector_SetControlValue, ROMLIB_CARBON_PPC_FRAME, 0x770, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UpdateControls", carbon_vector_UpdateControls, ROMLIB_CARBON_PPC_FRAME, 0x484, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MenuBarVisibleKludgeNotification", carbon_MenuBarVisibleKludgeNotification, ROMLIB_CARBON_PPC_FRAME, 0xaab,
     "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"HideMenuBar", carbon_HideMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x8bf, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"ShowMenuBar", carbon_ShowMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x8be, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuBarVisible", carbon_IsMenuBarVisible, 1, 0x8bd, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateAllMenuSizes", carbon_InvalidateAllMenuSizes, ROMLIB_CARBON_PPC_FRAME, 0xaaa, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ValidateMenuBar", carbon_ValidateMenuBar, ROMLIB_CARBON_PPC_FRAME, 0xaad, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuBarHeight", carbon_SetMenuBarHeight, ROMLIB_CARBON_PPC_FRAME, 0xab7, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuBarClockEnabled", carbon_IsMenuBarClockEnabled, ROMLIB_CARBON_PPC_FRAME, 0xab6, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EnableMenuBarClock", carbon_EnableMenuBarClock, ROMLIB_CARBON_PPC_FRAME, 0xaac, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisableMenuBarClock", carbon_DisableMenuBarClock, ROMLIB_CARBON_PPC_FRAME, 0xaa8, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuBarClockConfig", carbon_GetMenuBarClockConfig, ROMLIB_CARBON_PPC_FRAME, 0xab2, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuBarClockConfig", carbon_SetMenuBarClockConfig, ROMLIB_CARBON_PPC_FRAME, 0xab5, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RefreshMenuBarClock", carbon_RefreshMenuBarClock, ROMLIB_CARBON_PPC_FRAME, 0xaae, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AdjustDesktopRgnForMenuBar", carbon_AdjustDesktopRgnForMenuBar, ROMLIB_CARBON_PPC_FRAME, 0xab1, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CacheMenuPixels", carbon_CacheMenuPixels, ROMLIB_CARBON_PPC_FRAME, 0xab3, "MenusLib", ROMLIB_CARBON_PPC_ONLY},
    {"RedrawCachedMenuPixels", carbon_RedrawCachedMenuPixels, ROMLIB_CARBON_PPC_FRAME, 0xaaf, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateCachedMenuPixels", carbon_InvalidateCachedMenuPixels, ROMLIB_CARBON_PPC_FRAME, 0xaa9, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateAllCachedMenuPixels", carbon_InvalidateAllCachedMenuPixels, ROMLIB_CARBON_PPC_FRAME, 0xab4, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EnableMenuItem", carbon_EnableMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x5f5b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisableMenuItem", carbon_DisableMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x5f798, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuItemEnabled", carbon_IsMenuItemEnabled, ROMLIB_CARBON_PPC_FRAME, 0x5d050, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EnableAllMenuItems", carbon_EnableAllMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x6e74c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisableAllMenuItems", carbon_DisableAllMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x6e5c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MenuHasEnabledItems", carbon_MenuHasEnabledItems, ROMLIB_CARBON_PPC_FRAME, 0x6d5e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CheckMenuItem", carbon_CheckMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x7560c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemTextEncoding", carbon_GetMenuItemTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x267, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemTextEncoding", carbon_SetMenuItemTextEncoding, ROMLIB_CARBON_PPC_FRAME, 0x5f018, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyMenuTitleAsCFString", carbon_CopyMenuTitleAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x16b64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuTitleWithCFString", carbon_SetMenuTitleWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x16c5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AppendMenuItemTextWithCFString", carbon_AppendMenuItemTextWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x16d90, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InsertMenuItemTextWithCFString", carbon_InsertMenuItemTextWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x16f1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyMenuItemTextAsCFString", carbon_CopyMenuItemTextAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x170b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemTextWithCFString", carbon_SetMenuItemTextWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x171f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemCommandID", carbon_GetMenuItemCommandID, ROMLIB_CARBON_PPC_FRAME, 0x265, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemPencilGlyph", carbon_GetMenuItemPencilGlyph, ROMLIB_CARBON_PPC_FRAME, 0xa94, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemCommandID", carbon_SetMenuItemCommandID, ROMLIB_CARBON_PPC_FRAME, 0x5e278, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemCommandID", appearance_SetMenuItemCommandID, ROMLIB_CARBON_PPC_FRAME, 0x39620, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CountMenuItemsWithCommandID", carbon_CountMenuItemsWithCommandID, ROMLIB_CARBON_PPC_FRAME, 0x15184, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIndMenuItemWithCommandID", carbon_GetIndMenuItemWithCommandID, ROMLIB_CARBON_PPC_FRAME, 0x156bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"EnableMenuCommand", carbon_EnableMenuCommand, ROMLIB_CARBON_PPC_FRAME, 0x157e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisableMenuCommand", carbon_DisableMenuCommand, ROMLIB_CARBON_PPC_FRAME, 0x15830, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuCommandEnabled", carbon_IsMenuCommandEnabled, ROMLIB_CARBON_PPC_FRAME, 0x15878, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuCommandMark", carbon_SetMenuCommandMark, ROMLIB_CARBON_PPC_FRAME, 0x158d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuCommandMark", carbon_GetMenuCommandMark, ROMLIB_CARBON_PPC_FRAME, 0x15934, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuCommandProperty", carbon_GetMenuCommandProperty, ROMLIB_CARBON_PPC_FRAME, 0x15994, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuCommandPropertySize", carbon_GetMenuCommandPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x15a0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuCommandProperty", carbon_SetMenuCommandProperty, ROMLIB_CARBON_PPC_FRAME, 0x15a84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveMenuCommandProperty", carbon_RemoveMenuCommandProperty, ROMLIB_CARBON_PPC_FRAME, 0x15af4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlProperty", carbon_control_GetControlProperty, ROMLIB_CARBON_PPC_FRAME, 0x7c14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlPropertySize", carbon_control_GetControlPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x7e3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlProperty", carbon_control_SetControlProperty, ROMLIB_CARBON_PPC_FRAME, 0x802c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveControlProperty", carbon_control_RemoveControlProperty, ROMLIB_CARBON_PPC_FRAME, 0x8224, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlPropertyAttributes", carbon_control_GetControlPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x843c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeControlPropertyAttributes", carbon_control_ChangeControlPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x8658,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetControlSystemProperty", carbon_control_GetControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x86f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlSystemPropertySize", carbon_control_GetControlSystemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x878c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlSystemProperty", carbon_control_SetControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x8818, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveControlSystemProperty", carbon_control_RemoveControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x88a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlSystemPropertyAttributes", carbon_control_GetControlSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0x8918, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ChangeControlSystemPropertyAttributes", carbon_control_ChangeControlSystemPropertyAttributes,
     ROMLIB_CARBON_PPC_FRAME, 0x89a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowProperty", carbon_window_GetWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x8d10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowPropertySize", carbon_window_GetWindowPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x8f50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowProperty", carbon_window_SetWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x9138, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveWindowProperty", carbon_window_RemoveWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x9348, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowPropertyAttributes", carbon_window_GetWindowPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x9548, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeWindowPropertyAttributes", carbon_window_ChangeWindowPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x975c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowSystemProperty", carbon_window_GetWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x9824, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowSystemPropertySize", carbon_window_GetWindowSystemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x98e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowSystemProperty", carbon_window_SetWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x9984, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveWindowSystemProperty", carbon_window_RemoveWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x9a34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowSystemPropertyAttributes", carbon_window_GetWindowSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0x9acc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ChangeWindowSystemPropertyAttributes", carbon_window_ChangeWindowSystemPropertyAttributes,
     ROMLIB_CARBON_PPC_FRAME, 0x9b70, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowDefaultButton", carbon_window_SetWindowDefaultButton, ROMLIB_CARBON_PPC_FRAME, 0x3ff14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowCancelButton", carbon_window_SetWindowCancelButton, ROMLIB_CARBON_PPC_FRAME, 0x3ffac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowDefaultButton", carbon_window_GetWindowDefaultButton, ROMLIB_CARBON_PPC_FRAME, 0x40044, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowCancelButton", carbon_window_GetWindowCancelButton, ROMLIB_CARBON_PPC_FRAME, 0x40108, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFontFamilyFromMenuSelection", carbon_GetFontFamilyFromMenuSelection, ROMLIB_CARBON_PPC_FRAME, 0x18780, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemProperty", carbon_GetMenuItemProperty, ROMLIB_CARBON_PPC_FRAME, 0x6b54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemPropertySize", carbon_GetMenuItemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x6ce4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemProperty", carbon_SetMenuItemProperty, ROMLIB_CARBON_PPC_FRAME, 0x6e34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RemoveMenuItemProperty", carbon_RemoveMenuItemProperty, ROMLIB_CARBON_PPC_FRAME, 0x6f9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemPropertyAttributes", carbon_GetMenuItemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x710c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeMenuItemPropertyAttributes", carbon_ChangeMenuItemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x72a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemSystemProperty", carbon_GetMenuItemSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x734c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemSystemPropertySize", carbon_GetMenuItemSystemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x73ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemSystemProperty", carbon_SetMenuItemSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x7474, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveMenuItemSystemProperty", carbon_RemoveMenuItemSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x7508, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemSystemPropertyAttributes", carbon_GetMenuItemSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x7594,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ChangeMenuItemSystemPropertyAttributes", carbon_ChangeMenuItemSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0x761c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCollection", carbon_NewCollection, ROMLIB_CARBON_PPC_FRAME, 0x34f, "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCollection", carbon_DisposeCollection, ROMLIB_CARBON_PPC_FRAME, 0x34d, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CloneCollection", carbon_CloneCollection, ROMLIB_CARBON_PPC_FRAME, 0x357, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountCollectionOwners", carbon_CountCollectionOwners, ROMLIB_CARBON_PPC_FRAME, 0x363, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyCollection", carbon_CopyCollection, ROMLIB_CARBON_PPC_FRAME, 0x355, "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionDefaultAttributes", carbon_GetCollectionDefaultAttributes, ROMLIB_CARBON_PPC_FRAME, 0x343,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetCollectionDefaultAttributes", carbon_SetCollectionDefaultAttributes, ROMLIB_CARBON_PPC_FRAME, 0x35e,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountCollectionItems", carbon_CountCollectionItems, ROMLIB_CARBON_PPC_FRAME, 0x360, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddCollectionItem", carbon_AddCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x361, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionItem", carbon_GetCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x366, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveCollectionItem", carbon_RemoveCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x345, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetCollectionItemInfo", carbon_SetCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x353, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionItemInfo", carbon_GetCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x35b, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReplaceIndexedCollectionItem", carbon_ReplaceIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x34a,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedCollectionItem", carbon_GetIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x344, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveIndexedCollectionItem", carbon_RemoveIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x35a,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetIndexedCollectionItemInfo", carbon_SetIndexedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x34c,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedCollectionItemInfo", carbon_GetIndexedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x35c,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"CollectionTagExists", carbon_CollectionTagExists, ROMLIB_CARBON_PPC_FRAME, 0x362, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountCollectionTags", carbon_CountCollectionTags, ROMLIB_CARBON_PPC_FRAME, 0x35f, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedCollectionTag", carbon_GetIndexedCollectionTag, ROMLIB_CARBON_PPC_FRAME, 0x350, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountTaggedCollectionItems", carbon_CountTaggedCollectionItems, ROMLIB_CARBON_PPC_FRAME, 0x364, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTaggedCollectionItem", carbon_GetTaggedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x35d, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTaggedCollectionItemInfo", carbon_GetTaggedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x349,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"PurgeCollection", carbon_PurgeCollection, ROMLIB_CARBON_PPC_FRAME, 0x34b, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PurgeCollectionTag", carbon_PurgeCollectionTag, ROMLIB_CARBON_PPC_FRAME, 0x34e, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EmptyCollection", carbon_EmptyCollection, ROMLIB_CARBON_PPC_FRAME, 0x354, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionExceptionProc", carbon_GetCollectionExceptionProc, ROMLIB_CARBON_PPC_FRAME, 0x367, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetCollectionExceptionProc", carbon_SetCollectionExceptionProc, ROMLIB_CARBON_PPC_FRAME, 0x365, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddCollectionItemHdl", carbon_AddCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x342, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionItemHdl", carbon_GetCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x359, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReplaceIndexedCollectionItemHdl", carbon_ReplaceIndexedCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x358,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedCollectionItemHdl", carbon_GetIndexedCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x356,
     "CollectionsLib", ROMLIB_CARBON_PPC_ONLY},
    {"FlattenCollection", carbon_FlattenCollection, ROMLIB_CARBON_PPC_FRAME, 0x351, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlattenPartialCollection", carbon_FlattenPartialCollection, ROMLIB_CARBON_PPC_FRAME, 0x341, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UnflattenCollection", carbon_UnflattenCollection, ROMLIB_CARBON_PPC_FRAME, 0x347, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlattenCollectionToHdl", carbon_FlattenCollectionToHdl, ROMLIB_CARBON_PPC_FRAME, 0x352, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UnflattenCollectionFromHdl", carbon_UnflattenCollectionFromHdl, ROMLIB_CARBON_PPC_FRAME, 0x348, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetNewCollection", carbon_GetNewCollection, ROMLIB_CARBON_PPC_FRAME, 0x346, "CollectionsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetNewCollection", carbon_GetNewCollection, ROMLIB_CARBON_PPC_FRAME, 0x1034, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AddCollectionItemHdl", carbon_AddCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x11e4, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"ReplaceIndexedCollectionItemHdl", carbon_ReplaceIndexedCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x1350, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetIndexedCollectionItemHdl", carbon_GetIndexedCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x14d8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionItemHdl", carbon_GetCollectionItemHdl, ROMLIB_CARBON_PPC_FRAME, 0x15b8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FlattenCollectionToHdl", carbon_FlattenCollectionToHdl, ROMLIB_CARBON_PPC_FRAME, 0x16a8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"UnflattenCollectionFromHdl", carbon_UnflattenCollectionFromHdl, ROMLIB_CARBON_PPC_FRAME, 0x17b4, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionNotificationAddProc", carbon_GetCollectionNotificationAddProc, ROMLIB_CARBON_PPC_FRAME, 0x1934, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetCollectionNotificationAddProc", carbon_SetCollectionNotificationAddProc, ROMLIB_CARBON_PPC_FRAME, 0x1940, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionNotificationRemoveProc", carbon_GetCollectionNotificationRemoveProc, ROMLIB_CARBON_PPC_FRAME, 0x194c, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetCollectionNotificationRemoveProc", carbon_SetCollectionNotificationRemoveProc, ROMLIB_CARBON_PPC_FRAME, 0x1958, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"NewCollection", carbon_NewCollection, ROMLIB_CARBON_PPC_FRAME, 0x1a58, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"EmptyCollection", carbon_EmptyCollection, ROMLIB_CARBON_PPC_FRAME, 0x1aa0, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DisposeCollection", carbon_DisposeCollection, ROMLIB_CARBON_PPC_FRAME, 0x1b00, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CloneCollection", carbon_CloneCollection, ROMLIB_CARBON_PPC_FRAME, 0x1b84, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CountCollectionOwners", carbon_CountCollectionOwners, ROMLIB_CARBON_PPC_FRAME, 0x1b98, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CopyCollection", carbon_CopyCollection, ROMLIB_CARBON_PPC_FRAME, 0x1ba4, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionDefaultAttributes", carbon_GetCollectionDefaultAttributes, ROMLIB_CARBON_PPC_FRAME, 0x1dd8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetCollectionDefaultAttributes", carbon_SetCollectionDefaultAttributes, ROMLIB_CARBON_PPC_FRAME, 0x1de4, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CountCollectionItems", carbon_CountCollectionItems, ROMLIB_CARBON_PPC_FRAME, 0x1e04, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AddCollectionItem", carbon_AddCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x1e10, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionItem", carbon_GetCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x1ecc, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetIndexedCollectionItem", carbon_GetIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x1f58, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetTaggedCollectionItem", carbon_GetTaggedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x1fb8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"RemoveCollectionItem", carbon_RemoveCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x2080, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetIndexedCollectionItemInfo", carbon_SetIndexedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x20fc, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetCollectionItemInfo", carbon_SetCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x21dc, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetIndexedCollectionItemInfo", carbon_GetIndexedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x2270, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionItemInfo", carbon_GetCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x2340, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"ReplaceIndexedCollectionItem", carbon_ReplaceIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x23f0, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"RemoveIndexedCollectionItem", carbon_RemoveIndexedCollectionItem, ROMLIB_CARBON_PPC_FRAME, 0x2478, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CollectionTagExists", carbon_CollectionTagExists, ROMLIB_CARBON_PPC_FRAME, 0x24d8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CountCollectionTags", carbon_CountCollectionTags, ROMLIB_CARBON_PPC_FRAME, 0x250c, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetIndexedCollectionTag", carbon_GetIndexedCollectionTag, ROMLIB_CARBON_PPC_FRAME, 0x25a0, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CountTaggedCollectionItems", carbon_CountTaggedCollectionItems, ROMLIB_CARBON_PPC_FRAME, 0x2628, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetTaggedCollectionItemInfo", carbon_GetTaggedCollectionItemInfo, ROMLIB_CARBON_PPC_FRAME, 0x26c4, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"PurgeCollection", carbon_PurgeCollection, ROMLIB_CARBON_PPC_FRAME, 0x27a8, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"PurgeCollectionTag", carbon_PurgeCollectionTag, ROMLIB_CARBON_PPC_FRAME, 0x2850, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FlattenCollection", carbon_FlattenCollection, ROMLIB_CARBON_PPC_FRAME, 0x2974, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"FlattenPartialCollection", carbon_FlattenPartialCollection, ROMLIB_CARBON_PPC_FRAME, 0x2a24, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"UnflattenCollection", carbon_UnflattenCollection, ROMLIB_CARBON_PPC_FRAME, 0x2c54, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"GetCollectionExceptionProc", carbon_GetCollectionExceptionProc, ROMLIB_CARBON_PPC_FRAME, 0x2c80, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"SetCollectionExceptionProc", carbon_SetCollectionExceptionProc, ROMLIB_CARBON_PPC_FRAME, 0x2c8c, "Collections",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"RetainCollection", carbon_RetainCollection, ROMLIB_CARBON_PPC_FRAME, 0x5555c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseCollection", carbon_ReleaseCollection, ROMLIB_CARBON_PPC_FRAME, 0x5559c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCollectionRetainCount", carbon_GetCollectionRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x555d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIndString", carbon_GetIndString, ROMLIB_CARBON_PPC_FRAME, 0xa6fc8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuID", carbon_GetMenuID, ROMLIB_CARBON_PPC_FRAME, 0x75204, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowKind", carbon_GetWindowKind, PTR1(2), 0x139b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowTitleLength", carbon_GetWindowTitleLength, PTR2(4), 0xad5, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowVisualClass", carbon_window_GetWindowVisualClass, ROMLIB_CARBON_PPC_FRAME, 0xaec, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowProcess", carbon_window_GetWindowProcess, ROMLIB_CARBON_PPC_FRAME, 0xaf5, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowModified", carbon_window_SetWindowModified, ROMLIB_CARBON_PPC_FRAME, 0xa06, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowModified", carbon_window_IsWindowModified, ROMLIB_CARBON_PPC_FRAME, 0xa16, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowGadgetDropThreshold", carbon_window_SetWindowGadgetDropThreshold, ROMLIB_CARBON_PPC_FRAME, 0xacc,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGadgetDropThreshold", carbon_window_GetWindowGadgetDropThreshold, ROMLIB_CARBON_PPC_FRAME, 0xac2,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowDoubleClickAction", carbon_window_SetWindowDoubleClickAction, ROMLIB_CARBON_PPC_FRAME, 0xaf7,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowDoubleClickAction", carbon_window_GetWindowDoubleClickAction, ROMLIB_CARBON_PPC_FRAME, 0xad1,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"DoubleClickWindowTitle", carbon_window_DoubleClickWindowTitle, ROMLIB_CARBON_PPC_FRAME, 0xafa, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TransitionWindow", carbon_window_TransitionWindow, ROMLIB_CARBON_PPC_FRAME, 0xa19, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowFeatures", carbon_window_SetWindowFeatures, ROMLIB_CARBON_PPC_FRAME, 0xad6, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WMGetWindowFeatures", carbon_window_WMGetWindowFeatures, ROMLIB_CARBON_PPC_FRAME, 0xae4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WMIsWindowCollapsable", carbon_window_WMIsWindowCollapsable, ROMLIB_CARBON_PPC_FRAME, 0xaf4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WMIsWindowCollapsed", carbon_window_WMIsWindowCollapsed, ROMLIB_CARBON_PPC_FRAME, 0xb06, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WMCollapseWindow", carbon_window_WMCollapseWindow, ROMLIB_CARBON_PPC_FRAME, 0xac8, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WMCollapseAllWindows", carbon_window_WMCollapseAllWindows, ROMLIB_CARBON_PPC_FRAME, 0xad9, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallTBInstanceDefinitionDirect", carbon_InstallTBInstanceDefinitionDirect, ROMLIB_CARBON_PPC_FRAME, 0x55cd0,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InstallTBInstanceDefinition", carbon_InstallTBInstanceDefinition, ROMLIB_CARBON_PPC_FRAME, 0x55d10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindDefinitionFromTBInstance", carbon_FindDefinitionFromTBInstance, ROMLIB_CARBON_PPC_FRAME, 0x55d74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveTBInstanceDefinition", carbon_RemoveTBInstanceDefinition, ROMLIB_CARBON_PPC_FRAME, 0x55e40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowPathSelectEvent", carbon_IsWindowPathSelectEvent, ROMLIB_CARBON_PPC_FRAME, 0x4f0a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateWindowFromResource", carbon_CreateWindowFromResource, ROMLIB_CARBON_PPC_FRAME, 0x1068c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowPathSelectClick", carbon_window_IsWindowPathSelectClick, ROMLIB_CARBON_PPC_FRAME, 0xa07, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowContentPattern", carbon_window_GetWindowContentPattern, ROMLIB_CARBON_PPC_FRAME, 0xa15, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowContentPattern", carbon_window_SetWindowContentPattern, ROMLIB_CARBON_PPC_FRAME, 0xa13, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WindowManagerSetThemeWindowBackground", carbon_window_WindowManagerSetThemeWindowBackground,
     ROMLIB_CARBON_PPC_FRAME, 0xafc, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetNextWindowActivateEvent", carbon_window_GetNextWindowActivateEvent, ROMLIB_CARBON_PPC_FRAME, 0xae8,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"PostDelayedWindowReshape", carbon_window_PostDelayedWindowReshape, ROMLIB_CARBON_PPC_FRAME, 0xb01, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PostWindowActivateEvent", carbon_window_PostWindowActivateEvent, ROMLIB_CARBON_PPC_FRAME, 0xaff, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HiliteWindowFrameForDrag", carbon_window_HiliteWindowFrameForDrag, ROMLIB_CARBON_PPC_FRAME, 0xa10, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowProxyAlias", carbon_window_GetWindowProxyAlias, ROMLIB_CARBON_PPC_FRAME, 0xa17, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowProxyFSSpec", carbon_window_GetWindowProxyFSSpec, ROMLIB_CARBON_PPC_FRAME, 0xa12, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowProxyIcon", carbon_window_GetWindowProxyIcon, ROMLIB_CARBON_PPC_FRAME, 0xa08, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowProxyAlias", carbon_window_SetWindowProxyAlias, ROMLIB_CARBON_PPC_FRAME, 0xa0d, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowProxyFSSpec", carbon_window_SetWindowProxyFSSpec, ROMLIB_CARBON_PPC_FRAME, 0xa0b, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowProxyIcon", carbon_window_SetWindowProxyIcon, ROMLIB_CARBON_PPC_FRAME, 0xa0f, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowProxyCreatorAndType", carbon_window_SetWindowProxyCreatorAndType, ROMLIB_CARBON_PPC_FRAME, 0xa14,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"RemoveWindowProxy", carbon_window_RemoveWindowProxy, ROMLIB_CARBON_PPC_FRAME, 0xa09, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BeginWindowProxyDrag", carbon_window_BeginWindowProxyDrag, ROMLIB_CARBON_PPC_FRAME, 0xa1a, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"EndWindowProxyDrag", carbon_window_EndWindowProxyDrag, ROMLIB_CARBON_PPC_FRAME, 0xa18, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackWindowProxyDrag", carbon_window_TrackWindowProxyDrag, ROMLIB_CARBON_PPC_FRAME, 0xa11, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackWindowProxyFromExistingDrag", carbon_window_TrackWindowProxyFromExistingDrag, ROMLIB_CARBON_PPC_FRAME, 0xa0a,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"WMGetWindowRegion", carbon_window_WMGetWindowRegion, ROMLIB_CARBON_PPC_FRAME, 0xace, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GlobalFindWindow", carbon_window_GlobalFindWindow, ROMLIB_CARBON_PPC_FRAME, 0xaee, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallWindowContentPaintProc", carbon_window_InstallWindowContentPaintProc, ROMLIB_CARBON_PPC_FRAME, 0xa0e,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"EraseWindowRegion", carbon_window_EraseWindowRegion, ROMLIB_CARBON_PPC_FRAME, 0xae2, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDesktopPattern", carbon_window_SetDesktopPattern, ROMLIB_CARBON_PPC_FRAME, 0xaea, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDesktopPattern", carbon_window_GetDesktopPattern, ROMLIB_CARBON_PPC_FRAME, 0xacd, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDesktopPixPat", carbon_window_GetDesktopPixPat, ROMLIB_CARBON_PPC_FRAME, 0xae5, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawDesktop", carbon_window_DrawDesktop, ROMLIB_CARBON_PPC_FRAME, 0xadb, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"RebuildDesktopRegion", carbon_window_RebuildDesktopRegion, ROMLIB_CARBON_PPC_FRAME, 0xaf6, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentMonitorDesktopList", carbon_window_GetCurrentMonitorDesktopList, ROMLIB_CARBON_PPC_FRAME, 0xb05,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetCurrentMonitorDesktopList", carbon_window_SetCurrentMonitorDesktopList, ROMLIB_CARBON_PPC_FRAME, 0xaca,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMonitorDesktopList", carbon_window_DisposeMonitorDesktopList, ROMLIB_CARBON_PPC_FRAME, 0xad4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RefreshMonitorDesktopList", carbon_window_RefreshMonitorDesktopList, ROMLIB_CARBON_PPC_FRAME, 0xac4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetInternalMonitorDesktopList", carbon_window_GetInternalMonitorDesktopList, ROMLIB_CARBON_PPC_FRAME, 0xae7,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"InternalMonitorDesktopListChanged", carbon_window_InternalMonitorDesktopListChanged, ROMLIB_CARBON_PPC_FRAME,
     0xaf0, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountMonitorDesktopRecordsInList", carbon_window_CountMonitorDesktopRecordsInList, ROMLIB_CARBON_PPC_FRAME, 0xadf,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMonitorDesktopRecordFromList", carbon_window_GetMonitorDesktopRecordFromList, ROMLIB_CARBON_PPC_FRAME, 0xaed,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetMonitorDesktopRecordFromList", carbon_window_SetMonitorDesktopRecordFromList, ROMLIB_CARBON_PPC_FRAME, 0xae0,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"MonitorDesktopHasPicture", carbon_window_MonitorDesktopHasPicture, ROMLIB_CARBON_PPC_FRAME, 0xac9, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMonitorDesktopAlignment", carbon_window_GetMonitorDesktopAlignment, ROMLIB_CARBON_PPC_FRAME, 0xade,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetMonitorDesktopAlignment", carbon_window_SetMonitorDesktopAlignment, ROMLIB_CARBON_PPC_FRAME, 0xadc,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetMonitorDesktopToFile", carbon_window_SetMonitorDesktopToFile, ROMLIB_CARBON_PPC_FRAME, 0xafe, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyMonitorDesktopFile", carbon_window_CopyMonitorDesktopFile, ROMLIB_CARBON_PPC_FRAME, 0xaf2, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDesktopPictureForDevice", carbon_window_SetDesktopPictureForDevice, ROMLIB_CARBON_PPC_FRAME, 0xaeb,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDesktopPictureForDevice", carbon_window_GetDesktopPictureForDevice, ROMLIB_CARBON_PPC_FRAME, 0xacb,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"FileContainsPossibleDesktopPicture", carbon_window_FileContainsPossibleDesktopPicture, ROMLIB_CARBON_PPC_FRAME,
     0xb03, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetPictureFromFile", carbon_window_GetPictureFromFile, ROMLIB_CARBON_PPC_FRAME, 0xae6, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ConstrainedDragRgn", carbon_window_ConstrainedDragRgn, ROMLIB_CARBON_PPC_FRAME, 0xb02, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawMonitorDesktopFromList", carbon_window_DrawMonitorDesktopFromList, ROMLIB_CARBON_PPC_FRAME, 0xafb,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawMonitorDesktopFromListWillTakeTime", carbon_window_DrawMonitorDesktopFromListWillTakeTime,
     ROMLIB_CARBON_PPC_FRAME, 0xae1, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"RepositionWindow", carbon_window_RepositionWindow, ROMLIB_CARBON_PPC_FRAME, 0xa0c, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReshapeWindows", carbon_window_ReshapeWindows, ROMLIB_CARBON_PPC_FRAME, 0xaf1, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RecalculateAllWindowTitleWidths", carbon_window_RecalculateAllWindowTitleWidths, ROMLIB_CARBON_PPC_FRAME, 0xad8,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsScreenBitSavingEnabled", carbon_window_IsScreenBitSavingEnabled, ROMLIB_CARBON_PPC_FRAME, 0xad2, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetScreenBitSavingEnabled", carbon_window_SetScreenBitSavingEnabled, ROMLIB_CARBON_PPC_FRAME, 0xb04, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MoveSavedScreenBits", carbon_window_MoveSavedScreenBits, ROMLIB_CARBON_PPC_FRAME, 0xaef, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SaveScreenBits", carbon_window_SaveScreenBits, ROMLIB_CARBON_PPC_FRAME, 0xb00, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RestoreScreenBits", carbon_window_RestoreScreenBits, ROMLIB_CARBON_PPC_FRAME, 0xadd, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSavedScreenBits", carbon_window_DisposeSavedScreenBits, ROMLIB_CARBON_PPC_FRAME, 0xac6, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSavedScreenBitsRepresentativePixMap", carbon_window_GetSavedScreenBitsRepresentativePixMap,
     ROMLIB_CARBON_PPC_FRAME, 0xae9, "WindowsLib", ROMLIB_CARBON_PPC_ONLY},
    {"HLockHi", carbon_HLockHi, ROMLIB_CARBON_PPC_FRAME, 0x58a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsValidWindowPtr", ROMlib_valid_window, PTR1(1), 0xcda8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ShowSheetWindow", carbon_ShowSheetWindow, ROMLIB_CARBON_PPC_FRAME, 0x147f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HideSheetWindow", carbon_HideSheetWindow, ROMLIB_CARBON_PPC_FRAME, 0x14928, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetSheetWindowParent", carbon_window_GetSheetWindowParent, ROMLIB_CARBON_PPC_FRAME, 0x14a2c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_IsWindowLatentVisible", carbon_window__IsWindowLatentVisible, ROMLIB_CARBON_PPC_FRAME, 0x5a580, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ScrollWindowRegion", carbon_window_ScrollWindowRegion, ROMLIB_CARBON_PPC_FRAME, 0xa030, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ScrollWindowRect", carbon_window_ScrollWindowRect, ROMLIB_CARBON_PPC_FRAME, 0xa3f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FindWindowOfClass", carbon_window_FindWindowOfClass, ROMLIB_CARBON_PPC_FRAME, 0x11188, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowVisible", carbon_IsWindowVisible, PTR1(1), 0x59194, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuTitle", carbon_SetMenuTitle, ROMLIB_CARBON_PPC_FRAME, 0x754e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowKind", carbon_SetWindowKind, (UINT64_C(5) << 6) | (UINT64_C(2) << 3), 0x13a74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AppendMenu", carbon_vector_AppendMenu, ROMLIB_CARBON_PPC_FRAME, 0x5e424, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClearMenuBar", carbon_vector_ClearMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c7fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CloseResFile", carbon_vector_CloseResFile, ROMLIB_CARBON_PPC_FRAME, 0x60274, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CountMenuItems", carbon_vector_CountMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x755e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DeleteMenu", carbon_vector_DeleteMenu, ROMLIB_CARBON_PPC_FRAME, 0x5ad60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DeleteMenuItem", carbon_DeleteMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x5c070, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DialogSelect", carbon_vector_DialogSelect, ROMLIB_CARBON_PPC_FRAME, 0x5861c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMenu", carbon_DisposeMenu, ROMLIB_CARBON_PPC_FRAME, 0x5acc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuRetainCount", carbon_GetMenuRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x6efcc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RetainMenu", carbon_RetainMenu, ROMLIB_CARBON_PPC_FRAME, 0x6f078, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseMenu", carbon_ReleaseMenu, ROMLIB_CARBON_PPC_FRAME, 0x6f160, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuAttributes", carbon_GetMenuAttributes, ROMLIB_CARBON_PPC_FRAME, 0x6d4dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemHierarchicalID", carbon_GetMenuItemHierarchicalID, ROMLIB_CARBON_PPC_FRAME, 0x5de7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemHierarchicalID", carbon_SetMenuItemHierarchicalID, ROMLIB_CARBON_PPC_FRAME, 0x5dff8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemHierarchicalMenu", carbon_GetMenuItemHierarchicalMenu, ROMLIB_CARBON_PPC_FRAME, 0x6fd44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemHierarchicalMenu", carbon_SetMenuItemHierarchicalMenu, ROMLIB_CARBON_PPC_FRAME, 0x6f4b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuTitleIcon", carbon_GetMenuTitleIcon, ROMLIB_CARBON_PPC_FRAME, 0x709d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuTitleIcon", carbon_SetMenuTitleIcon, ROMLIB_CARBON_PPC_FRAME, 0x7085c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibCustomMDEF", carbon_CarbonLibCustomMDEF, ROMLIB_CARBON_PPC_FRAME, 0x1ea74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibWrapperMDEF", carbon_CarbonLibWrapperMDEF, ROMLIB_CARBON_PPC_FRAME, 0x1ed8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"StandardMDEF", carbon_StandardMDEF, ROMLIB_CARBON_PPC_FRAME, 0x23da4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibDefaultMBDF", carbon_CarbonLibDefaultMBDF, ROMLIB_CARBON_PPC_FRAME, 0x204c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuDefinition", carbon_GetMenuDefinition, ROMLIB_CARBON_PPC_FRAME, 0x6eb9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuDefinition", carbon_SetMenuDefinition, ROMLIB_CARBON_PPC_FRAME, 0x6dab4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateCustomMenu", carbon_CreateCustomMenu, ROMLIB_CARBON_PPC_FRAME, 0x6dc4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AcquireRootMenu", carbon_AcquireRootMenu, ROMLIB_CARBON_PPC_FRAME, 0x6fb40, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetRootMenu", carbon_SetRootMenu, ROMLIB_CARBON_PPC_FRAME, 0x6fe38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AppendMenuItemText", carbon_AppendMenuItemText, ROMLIB_CARBON_PPC_FRAME, 0x5f1e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertMenuItemText", carbon_InsertMenuItemText, ROMLIB_CARBON_PPC_FRAME, 0x5f3dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DeleteMenuItems", carbon_DeleteMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x19334, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyMenuItems", carbon_CopyMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x18f48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyMenuItemData", carbon_CopyMenuItemData, ROMLIB_CARBON_PPC_FRAME, 0x15b5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemData", carbon_SetMenuItemData, ROMLIB_CARBON_PPC_FRAME, 0x16518, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DuplicateMenu", carbon_DuplicateMenu, ROMLIB_CARBON_PPC_FRAME, 0x18b6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DuplicateMenuBar", carbon_DuplicateMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c980, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMenuBar", carbon_DisposeMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c9f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RegisterMenuDefinition", carbon_RegisterMenuDefinition, ROMLIB_CARBON_PPC_FRAME, 0x6eaec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsValidMenu", carbon_IsValidMenu, ROMLIB_CARBON_PPC_FRAME, 0x6eefc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_ScrollMenuImage", carbon_ScrollMenuImage, ROMLIB_CARBON_PPC_FRAME, 0x70ee0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AppendResMenu", carbon_AppendResMenu, ROMLIB_CARBON_PPC_FRAME, 0x5a9e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateStandardFontMenu", carbon_CreateStandardFontMenu, ROMLIB_CARBON_PPC_FRAME, 0x18568, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UpdateStandardFontMenu", carbon_UpdateStandardFontMenu, ROMLIB_CARBON_PPC_FRAME, 0x18684, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InsertFontResMenu", carbon_InsertFontResMenu, ROMLIB_CARBON_PPC_FRAME, 0x5e7b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertIntlResMenu", carbon_InsertIntlResMenu, ROMLIB_CARBON_PPC_FRAME, 0x5e84c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CallMenuDef", carbon_CallMenuDef, ROMLIB_CARBON_PPC_FRAME, 0x5bb60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMGetHelpMenu", carbon_HMGetHelpMenu, ROMLIB_CARBON_PPC_FRAME, 0x61e2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMSetControlHelpContent", carbon_HMSetControlHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x6214c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetControlHelpContent", carbon_HMGetControlHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x62354, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMSetWindowHelpContent", carbon_HMSetWindowHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x623ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetWindowHelpContent", carbon_HMGetWindowHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x625b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMSetMenuItemHelpContent", carbon_HMSetMenuItemHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x6260c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetMenuItemHelpContent", carbon_HMGetMenuItemHelpContent, ROMLIB_CARBON_PPC_FRAME, 0x62794, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMInstallControlContentCallback", carbon_HMInstallControlContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x627f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMInstallMenuItemContentCallback", carbon_HMInstallMenuItemContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62870,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMInstallMenuTitleContentCallback", carbon_HMInstallMenuTitleContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x628f8,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMInstallWindowContentCallback", carbon_HMInstallWindowContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62980, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetControlContentCallback", carbon_HMGetControlContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62a00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetMenuItemContentCallback", carbon_HMGetMenuItemContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62a68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetMenuTitleContentCallback", carbon_HMGetMenuTitleContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62ad4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetWindowContentCallback", carbon_HMGetWindowContentCallback, ROMLIB_CARBON_PPC_FRAME, 0x62b40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMAreHelpTagsDisplayed", carbon_HMAreHelpTagsDisplayed, ROMLIB_CARBON_PPC_FRAME, 0x62ba8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMSetHelpTagsDisplayed", carbon_HMSetHelpTagsDisplayed, ROMLIB_CARBON_PPC_FRAME, 0x62bb4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMSetTagDelay", carbon_HMSetTagDelay, ROMLIB_CARBON_PPC_FRAME, 0x62c18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMGetTagDelay", carbon_HMGetTagDelay, ROMLIB_CARBON_PPC_FRAME, 0x62c80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMSetMenuItem", carbon_HMSetMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x62d9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMGetControlContent", carbon_HMGetControlContent, ROMLIB_CARBON_PPC_FRAME, 0x62e0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMGetWindowContent", carbon_HMGetWindowContent, ROMLIB_CARBON_PPC_FRAME, 0x62f0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HMGetMenuTitleContent", carbon_HMGetMenuTitleContent, ROMLIB_CARBON_PPC_FRAME, 0x62fdc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HMGetMenuItemContent", carbon_HMGetMenuItemContent, ROMLIB_CARBON_PPC_FRAME, 0x630d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuType", carbon_GetMenuType, ROMLIB_CARBON_PPC_FRAME, 0x6ee14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ChangeMenuAttributes", carbon_ChangeMenuAttributes, ROMLIB_CARBON_PPC_FRAME, 0x6d9b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateNewMenu", carbon_CreateNewMenu, ROMLIB_CARBON_PPC_FRAME, 0x6d9d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateMenuSize", carbon_InvalidateMenuSize, ROMLIB_CARBON_PPC_FRAME, 0x6da5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuSizeInvalid", carbon_IsMenuSizeInvalid, ROMLIB_CARBON_PPC_FRAME, 0x6ef08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuBarInvalid", carbon_IsMenuBarInvalid, ROMLIB_CARBON_PPC_FRAME, 0x6ef70, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuKeyEvent", carbon_IsMenuKeyEvent, ROMLIB_CARBON_PPC_FRAME, 0x1b880, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateMenuKeyCache", carbon_InvalidateMenuKeyCache, ROMLIB_CARBON_PPC_FRAME, 0x1b808, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateMenuEnabling", carbon_InvalidateMenuEnabling, ROMLIB_CARBON_PPC_FRAME, 0x1d14c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateMenuItems", carbon_InvalidateMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x1c7e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuItemInvalid", carbon_IsMenuItemInvalid, ROMLIB_CARBON_PPC_FRAME, 0x1c3e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuTrackingData", carbon_GetMenuTrackingData, ROMLIB_CARBON_PPC_FRAME, 0x6ecb4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UpdateInvalidMenuItems", carbon_UpdateInvalidMenuItems, ROMLIB_CARBON_PPC_FRAME, 0x1c508, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemAttributes", carbon_GetMenuItemAttributes, ROMLIB_CARBON_PPC_FRAME, 0x6e0dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeMenuItemAttributes", carbon_ChangeMenuItemAttributes, ROMLIB_CARBON_PPC_FRAME, 0x6e4a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSubmenuParentChoosable", carbon_GetSubmenuParentChoosable, ROMLIB_CARBON_PPC_FRAME, 0xab0, "MenusLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSubmenuParentChoosable", carbon_SetSubmenuParentChoosable, ROMLIB_CARBON_PPC_FRAME, 0x5fe34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsMenuItemIconEnabled", carbon_IsMenuItemIconEnabled, ROMLIB_CARBON_PPC_FRAME, 0x5fe8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"EnableMenuItemIcon", carbon_EnableMenuItemIcon, ROMLIB_CARBON_PPC_FRAME, 0x5fed8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisableMenuItemIcon", carbon_DisableMenuItemIcon, ROMLIB_CARBON_PPC_FRAME, 0x5ff08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuExcludesMarkColumn", carbon_GetMenuExcludesMarkColumn, ROMLIB_CARBON_PPC_FRAME, 0x5fd20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuExcludesMarkColumn", carbon_SetMenuExcludesMarkColumn, ROMLIB_CARBON_PPC_FRAME, 0x5fde0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuFont", carbon_GetMenuFont, ROMLIB_CARBON_PPC_FRAME, 0x5fb5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuFont", carbon_SetMenuFont, ROMLIB_CARBON_PPC_FRAME, 0x5fc54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemFontID", carbon_vector_GetMenuItemFontID, ROMLIB_CARBON_PPC_FRAME, 0x26f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemFontID", carbon_vector_SetMenuItemFontID, ROMLIB_CARBON_PPC_FRAME, 0x5f0b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemIconHandle", carbon_vector_GetMenuItemIconHandle, ROMLIB_CARBON_PPC_FRAME, 0x27f, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemIconHandle", carbon_vector_SetMenuItemIconHandle, ROMLIB_CARBON_PPC_FRAME, 0x5ef34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemIndent", carbon_GetMenuItemIndent, ROMLIB_CARBON_PPC_FRAME, 0x70b0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemIndent", carbon_SetMenuItemIndent, ROMLIB_CARBON_PPC_FRAME, 0x70bbc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemCommandKey", carbon_GetMenuItemCommandKey, ROMLIB_CARBON_PPC_FRAME, 0x70cb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemCommandKey", carbon_SetMenuItemCommandKey, ROMLIB_CARBON_PPC_FRAME, 0x70d84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeWindow", carbon_DisposeWindow, ROMLIB_CARBON_PPC_FRAME, 0xd548, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DragWindow", carbon_vector_DragWindow, ROMLIB_CARBON_PPC_FRAME, 0xbefc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawMenuBar", carbon_vector_DrawMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c0e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FindFolder", carbon_vector_FindFolder, ROMLIB_CARBON_PPC_FRAME, 0x65bb4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FindWindow", carbon_vector_FindWindow, ROMLIB_CARBON_PPC_FRAME, 0x112f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrontWindow", carbon_vector_FrontWindow, ROMLIB_CARBON_PPC_FRAME, 0x10cc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetItemCmd", carbon_vector_GetItemCmd, ROMLIB_CARBON_PPC_FRAME, 0x5da8c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetItemMark", carbon_vector_GetItemMark, ROMLIB_CARBON_PPC_FRAME, 0x5ddc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetItemStyle", carbon_vector_GetItemStyle, ROMLIB_CARBON_PPC_FRAME, 0x4d9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenu", carbon_vector_GetMenu, ROMLIB_CARBON_PPC_FRAME, 0x5b6d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuBar", carbon_vector_GetMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c2e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNewCWindow", carbon_vector_GetNewCWindow, ROMLIB_CARBON_PPC_FRAME, 0x127d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNewDialog", carbon_vector_GetNewDialog, ROMLIB_CARBON_PPC_FRAME, 0x583a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNewMBar", carbon_vector_GetNewMBar, ROMLIB_CARBON_PPC_FRAME, 0x5b504, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNewWindow", carbon_vector_GetNewWindow, ROMLIB_CARBON_PPC_FRAME, 0x13080, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GrowWindow", carbon_vector_GrowWindow, ROMLIB_CARBON_PPC_FRAME, 0xc674, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertMenu", carbon_vector_InsertMenu, ROMLIB_CARBON_PPC_FRAME, 0x5aec8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertMenuItem", carbon_InsertMenuItem, ROMLIB_CARBON_PPC_FRAME, 0x5e5a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertResMenu", carbon_vector_InsertResMenu, ROMLIB_CARBON_PPC_FRAME, 0x5e724, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCWindow", carbon_vector_NewCWindow, ROMLIB_CARBON_PPC_FRAME, 0xe768, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDialog", carbon_vector_NewDialog, ROMLIB_CARBON_PPC_FRAME, 0x58008, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewWindow", carbon_vector_NewWindow, ROMLIB_CARBON_PPC_FRAME, 0x13050, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetItemCmd", carbon_vector_SetItemCmd, ROMLIB_CARBON_PPC_FRAME, 0x5dbec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetItemIcon", carbon_vector_SetItemIcon, ROMLIB_CARBON_PPC_FRAME, 0x5ed14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetItemStyle", carbon_vector_SetItemStyle, ROMLIB_CARBON_PPC_FRAME, 0x5eda4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuBar", carbon_vector_SetMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x5c620, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuFlashCount", carbon_vector_SetMenuFlashCount, ROMLIB_CARBON_PPC_FRAME, 0x75664, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuItemText", carbon_vector_SetMenuItemText, ROMLIB_CARBON_PPC_FRAME, 0x5e358, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowUnicodeTitle", carbon_GetWindowUnicodeTitle, ROMLIB_CARBON_PPC_FRAME, 0xad3, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowUnicodeTitle", carbon_SetWindowUnicodeTitle, ROMLIB_CARBON_PPC_FRAME, 0xae3, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WindowHasUnicodeTitle", carbon_WindowHasUnicodeTitle, ROMLIB_CARBON_PPC_FRAME, 0xafd, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWTitle", carbon_SetWTitle, ROMLIB_CARBON_PPC_FRAME, 0xfbbc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyWindowTitleAsCFString", carbon_window_CopyWindowTitleAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x1363c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowTitleWithCFString", carbon_window_SetWindowTitleWithCFString, ROMLIB_CARBON_PPC_FRAME, 0x0fca8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CopyWindowAlternateTitle", carbon_window_CopyWindowAlternateTitle, ROMLIB_CARBON_PPC_FRAME, 0x1388c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowAlternateTitle", carbon_window_SetWindowAlternateTitle, ROMLIB_CARBON_PPC_FRAME, 0x1372c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowClass", carbon_window_GetWindowClass, ROMLIB_CARBON_PPC_FRAME, 0xd238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateWindowFromCollection", ROMlib_carbon_create_window_from_collection, ROMLIB_CARBON_PPC_FRAME, 0xfe64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"StoreWindowIntoCollection", ROMlib_carbon_store_window_into_collection, ROMLIB_CARBON_PPC_FRAME, 0xdbc4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateNewWindow", ROMlib_carbon_create_new_window, ROMLIB_CARBON_PPC_FRAME, 0xf7d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_SetEventTraceEnabled", carbon_trace__SetEventTraceEnabled, ROMLIB_CARBON_PPC_FRAME, 0x408ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_TraceEvent", carbon_trace__TraceEvent, ROMLIB_CARBON_PPC_FRAME, 0x40af0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_TraceEventByName", carbon_trace__TraceEventByName, ROMLIB_CARBON_PPC_FRAME, 0x40b08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenEventLog", carbon_trace_OpenEventLog, ROMLIB_CARBON_PPC_FRAME, 0x40ba8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CloseEventLog", carbon_trace_CloseEventLog, ROMLIB_CARBON_PPC_FRAME, 0x40bdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ProcessHICommand", ROMlib_carbon_process_hi_command, ROMLIB_CARBON_PPC_FRAME, 0x3fce4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateStandardWindowMenu", ROMlib_carbon_create_standard_window_menu, ROMLIB_CARBON_PPC_FRAME, 0x32d9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"WindowPathSelect", ROMlib_carbon_window_path_select, ROMLIB_CARBON_PPC_FRAME, 0x5a630, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ResizeWindow", ROMlib_carbon_resize_window, ROMLIB_CARBON_PPC_FRAME, 0xc378, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibCustomWDEF", ROMlib_carbon_custom_window_definition, ROMLIB_CARBON_PPC_FRAME, 0x1e258, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibInterceptorWDEF", ROMlib_carbon_interceptor_window_definition, ROMLIB_CARBON_PPC_FRAME, 0x1e064,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CarbonLibObjectWDEF", ROMlib_carbon_object_window_definition, ROMLIB_CARBON_PPC_FRAME, 0x1e414, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateCustomWindow", ROMlib_carbon_create_custom_window, ROMLIB_CARBON_PPC_FRAME, 0x59d48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ReshapeCustomWindow", ROMlib_carbon_reshape_custom_window, ROMLIB_CARBON_PPC_FRAME, 0x59f28, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterWindowDefinition", ROMlib_carbon_register_window_definition, ROMLIB_CARBON_PPC_FRAME, 0x5a114, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisableScreenUpdates", carbon_DisableScreenUpdates, ROMLIB_CARBON_PPC_FRAME, 0x14554, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EnableScreenUpdates", carbon_EnableScreenUpdates, ROMLIB_CARBON_PPC_FRAME, 0x1455c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RetainWindowGroup", carbon_window_RetainWindowGroup, ROMLIB_CARBON_PPC_FRAME, 0x341f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseWindowGroup", carbon_window_ReleaseWindowGroup, ROMLIB_CARBON_PPC_FRAME, 0x34200, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGroupRetainCount", carbon_window_GetWindowGroupRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x34208, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGroupOfClass", carbon_window_GetWindowGroupOfClass, ROMLIB_CARBON_PPC_FRAME, 0x34210, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGroup", carbon_window_GetWindowGroup, ROMLIB_CARBON_PPC_FRAME, 0x342dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowGroup", carbon_window_SetWindowGroup, ROMLIB_CARBON_PPC_FRAME, 0x34340, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowContainedInGroup", carbon_window_IsWindowContainedInGroup, ROMLIB_CARBON_PPC_FRAME, 0x3441c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIndexedWindow", carbon_window_GetIndexedWindow, ROMLIB_CARBON_PPC_FRAME, 0x3467c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CountWindowGroupContents", carbon_window_CountWindowGroupContents, ROMLIB_CARBON_PPC_FRAME, 0x346d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGroupContents", carbon_window_GetWindowGroupContents, ROMLIB_CARBON_PPC_FRAME, 0x347f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowIndex", carbon_window_GetWindowIndex, ROMLIB_CARBON_PPC_FRAME, 0x34980, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrontNonFloatingWindow", carbon_window_FrontNonFloatingWindow, ROMLIB_CARBON_PPC_FRAME, 0xf058, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AreFloatingWindowsVisible", carbon_window_AreFloatingWindowsVisible, ROMLIB_CARBON_PPC_FRAME, 0x11838, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ShowFloatingWindows", carbon_window_ShowFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x12618, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HideFloatingWindows", carbon_window_HideFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x1263c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ActiveNonFloatingWindow", carbon_window_ActiveNonFloatingWindow, ROMLIB_CARBON_PPC_FRAME, 0x34ae8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowActive", carbon_window_IsWindowActive, ROMLIB_CARBON_PPC_FRAME, 0x34b1c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ActivateWindow", carbon_window_ActivateWindow, ROMLIB_CARBON_PPC_FRAME, 0x34c14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNextWindow", carbon_window_GetNextWindow, ROMLIB_CARBON_PPC_FRAME, 0xd2a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowList", carbon_window_GetWindowList, ROMLIB_CARBON_PPC_FRAME, 0xed38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetUserFocusWindow", carbon_window_GetUserFocusWindow, ROMLIB_CARBON_PPC_FRAME, 0x33b64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetUserFocusWindow", carbon_window_SetUserFocusWindow, ROMLIB_CARBON_PPC_FRAME, 0x33894, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowIdealUserState", carbon_window_GetWindowIdealUserState, ROMLIB_CARBON_PPC_FRAME, 0x250cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowIdealUserState", carbon_window_SetWindowIdealUserState, ROMLIB_CARBON_PPC_FRAME, 0x2531c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ZoomWindowIdeal", carbon_window_ZoomWindowIdeal, ROMLIB_CARBON_PPC_FRAME, 0x254f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ConstrainWindowToScreen", carbon_window_ConstrainWindowToScreen, ROMLIB_CARBON_PPC_FRAME, 0x24f30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsWindowInStandardState", carbon_window_IsWindowInStandardState, ROMLIB_CARBON_PPC_FRAME, 0x257b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowWidgetHilite", carbon_window_GetWindowWidgetHilite, ROMLIB_CARBON_PPC_FRAME, 0x1d998, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MoveWindowStructure", carbon_window_MoveWindowStructure, ROMLIB_CARBON_PPC_FRAME, 0x59c40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowStructureWidths", carbon_window_GetWindowStructureWidths, ROMLIB_CARBON_PPC_FRAME, 0x59b5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowContentColor", carbon_window_SetWindowContentColor, ROMLIB_CARBON_PPC_FRAME, 0x5a228, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowContentColor", carbon_window_GetWindowContentColor, ROMLIB_CARBON_PPC_FRAME, 0x5a404, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowBounds", carbon_window_SetWindowBounds, ROMLIB_CARBON_PPC_FRAME, 0x59810, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetAvailableWindowPositioningBounds", carbon_window_GetAvailableWindowPositioningBounds, ROMLIB_CARBON_PPC_FRAME,
     0x249e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowGreatestAreaDevice", carbon_window_GetWindowGreatestAreaDevice, ROMLIB_CARBON_PPC_FRAME, 0x24b0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowAttributes", carbon_window_GetWindowAttributes, ROMLIB_CARBON_PPC_FRAME, 0xd7e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeWindowAttributes", carbon_window_ChangeWindowAttributes, ROMLIB_CARBON_PPC_FRAME, 0xe334, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetNextWindowOfClass", carbon_window_GetNextWindowOfClass, ROMLIB_CARBON_PPC_FRAME, 0x10d40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFrontWindowOfClass", carbon_window_GetFrontWindowOfClass, ROMLIB_CARBON_PPC_FRAME, 0x10f1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowOwnerCount", carbon_window_GetWindowOwnerCount, ROMLIB_CARBON_PPC_FRAME, 0xd3ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowRetainCount", carbon_GetWindowRetainCount, ROMLIB_CARBON_PPC_FRAME, 0x13584, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RetainWindow", carbon_RetainWindow, ROMLIB_CARBON_PPC_FRAME, 0x135b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CloneWindow", carbon_CloneWindow, ROMLIB_CARBON_PPC_FRAME, 0x13448, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseWindow", carbon_ReleaseWindow, ROMLIB_CARBON_PPC_FRAME, 0x135dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowActivationScope", carbon_window_GetWindowActivationScope, ROMLIB_CARBON_PPC_FRAME, 0x10bc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowActivationScope", carbon_window_SetWindowActivationScope, ROMLIB_CARBON_PPC_FRAME, 0x34c88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowClass", carbon_window_SetWindowClass, ROMLIB_CARBON_PPC_FRAME, 0x145b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_IsValidWindowClass", carbon_window__IsValidWindowClass, ROMLIB_CARBON_PPC_FRAME, 0x340d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_GetAvailableWindowAttributes", carbon_window__GetAvailableWindowAttributes, ROMLIB_CARBON_PPC_FRAME, 0x34120,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SizeWindow", carbon_vector_SizeWindow, ROMLIB_CARBON_PPC_FRAME, 0x59700, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TrackBox", carbon_vector_TrackBox, ROMLIB_CARBON_PPC_FRAME, 0x58d00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ZoomWindow", carbon_vector_ZoomWindow, ROMLIB_CARBON_PPC_FRAME, 0x1268c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddPt", carbon_AddPt, ROMLIB_CARBON_PPC_FRAME, 0x60f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DeltaPoint", carbon_DeltaPoint, ROMLIB_CARBON_PPC_FRAME, 0x4c4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"deltapoint", carbon_deltapoint, ROMLIB_CARBON_PPC_FRAME, 0x491, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EmptyRect", carbon_EmptyRect, ROMLIB_CARBON_PPC_FRAME, 0x720, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EqualPt", carbon_EqualPt, ROMLIB_CARBON_PPC_FRAME, 0x782, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EqualRect", carbon_EqualRect, ROMLIB_CARBON_PPC_FRAME, 0x65b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"InsetRect", carbon_InsetRect, ROMLIB_CARBON_PPC_FRAME, 0x4ad, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsRegionRectangular", carbon_IsRegionRectangular, ROMLIB_CARBON_PPC_FRAME, 0x74950, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MapPt", carbon_MapPt, ROMLIB_CARBON_PPC_FRAME, 0x4f5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"MapRect", carbon_MapRect, ROMLIB_CARBON_PPC_FRAME, 0x506, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"OffsetRect", carbon_OffsetRect, ROMLIB_CARBON_PPC_FRAME, 0x619, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Pt2Rect", carbon_Pt2Rect, ROMLIB_CARBON_PPC_FRAME, 0x72b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PtInRect", carbon_PtInRect, ROMLIB_CARBON_PPC_FRAME, 0x6cc, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"QDIsPortBuffered", carbon_unbuffered_port_query, ROMLIB_CARBON_PPC_FRAME, 0x41d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDIsPortBufferDirty", carbon_unbuffered_port_query, ROMLIB_CARBON_PPC_FRAME, 0x41e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDFlushPortBuffer", carbon_QDFlushPortBuffer, ROMLIB_CARBON_PPC_FRAME, 0x41e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDSetDirtyRegion", carbon_QDSetDirtyRegion, ROMLIB_CARBON_PPC_FRAME, 0x41ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDGetDirtyRegion", ROMlib_carbon_get_dirty_region, ROMLIB_CARBON_PPC_FRAME, 0x41f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDGetPatternOrigin", ROMlib_QDGetPatternOrigin, PTR1(0), 0x19, "NQD", ROMLIB_CARBON_PPC_ONLY},
    {"QDGlobalToLocalPoint", carbon_QDGlobalToLocalPoint, ROMLIB_CARBON_PPC_FRAME, 0x4410, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDGlobalToLocalRect", carbon_QDGlobalToLocalRect, ROMLIB_CARBON_PPC_FRAME, 0x45b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDGlobalToLocalRegion", carbon_QDGlobalToLocalRegion, ROMLIB_CARBON_PPC_FRAME, 0x478c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDLocalToGlobalPoint", carbon_QDLocalToGlobalPoint, ROMLIB_CARBON_PPC_FRAME, 0x4358, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDLocalToGlobalRect", carbon_QDLocalToGlobalRect, ROMLIB_CARBON_PPC_FRAME, 0x44c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDLocalToGlobalRegion", carbon_QDLocalToGlobalRegion, ROMLIB_CARBON_PPC_FRAME, 0x46a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDSetPatternOrigin", carbon_QDSetPatternOrigin, ROMLIB_CARBON_PPC_FRAME, 0x1a, "NQD", ROMLIB_CARBON_PPC_ONLY},
    {"RSect", ROMlib_carbon_intersect_rects, ROMLIB_CARBON_PPC_FRAME, 0x18d8c, "NQD",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
#define NQD_TOOLBOX(name, trap, info, result_type, offset) \
    {#name,  carbon_##name, ROMLIB_CARBON_PPC_FRAME,       \
     offset, "NQD",         ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
#define NQD_NATIVE(name, handler, offset)      \
    {#name,  handler, ROMLIB_CARBON_PPC_FRAME, \
     offset, "NQD",   ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_PRELOAD_REFERENCE},
#define NQD_OFFSCREEN(name, info, selector, result_type, offset) NQD_NATIVE(name, carbon_##name, offset)
#include "nqd_entries.h"
#undef NQD_OFFSCREEN
#undef NQD_TOOLBOX
#undef NQD_NATIVE
    {"Random", carbon_Random, ROMLIB_CARBON_PPC_FRAME, 0x629, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ScalePt", carbon_ScalePt, ROMLIB_CARBON_PPC_FRAME, 0x652, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SectRect", carbon_SectRect, ROMLIB_CARBON_PPC_FRAME, 0x4ed, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetPt", carbon_SetPt, ROMLIB_CARBON_PPC_FRAME, 0x730, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetRect", carbon_SetRect, ROMLIB_CARBON_PPC_FRAME, 0x643, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SubPt", carbon_SubPt, ROMLIB_CARBON_PPC_FRAME, 0x693, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UnionRect", carbon_UnionRect, ROMLIB_CARBON_PPC_FRAME, 0x4f3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BlockMove", carbon_vector_BlockMove, ROMLIB_CARBON_PPC_FRAME, 0x621, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BlockMoveData", carbon_vector_BlockMoveData, ROMLIB_CARBON_PPC_FRAME, 0x68b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BlockMoveDataUncached", carbon_BlockMoveDataUncached, ROMLIB_CARBON_PPC_FRAME, 0x563a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"BlockMoveUncached", carbon_BlockMoveUncached, ROMLIB_CARBON_PPC_FRAME, 0x5637c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BlockZero", carbon_BlockZero, ROMLIB_CARBON_PPC_FRAME, 0xaf940, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateNotification", carbon_MPCreateNotification, ROMLIB_CARBON_PPC_FRAME, 0x5a7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteNotification", carbon_MPDeleteNotification, ROMLIB_CARBON_PPC_FRAME, 0x5aa8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPModifyNotification", carbon_MPModifyNotification, ROMLIB_CARBON_PPC_FRAME, 0x5ad4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPModifyNotificationParameters", carbon_MPModifyNotificationParameters, ROMLIB_CARBON_PPC_FRAME, 0x5b00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCauseNotification", carbon_MPCauseNotification, ROMLIB_CARBON_PPC_FRAME, 0x5b2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDelayUntil", carbon_MPDelayUntil, ROMLIB_CARBON_PPC_FRAME, 0x5b58, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateTimer", carbon_MPCreateTimer, ROMLIB_CARBON_PPC_FRAME, 0x5b84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteTimer", carbon_MPDeleteTimer, ROMLIB_CARBON_PPC_FRAME, 0x5bb0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetTimerNotify", carbon_MPSetTimerNotify, ROMLIB_CARBON_PPC_FRAME, 0x5bdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPArmTimer", carbon_MPArmTimer, ROMLIB_CARBON_PPC_FRAME, 0x5c08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCancelTimer", carbon_MPCancelTimer, ROMLIB_CARBON_PPC_FRAME, 0x5c34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateQueue", carbon_MPCreateQueue, ROMLIB_CARBON_PPC_FRAME, 0x5790, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteQueue", carbon_MPDeleteQueue, ROMLIB_CARBON_PPC_FRAME, 0x57bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPNotifyQueue", carbon_MPNotifyQueue, ROMLIB_CARBON_PPC_FRAME, 0x57e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPWaitOnQueue", carbon_MPWaitOnQueue, ROMLIB_CARBON_PPC_FRAME, 0x5814, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetQueueReserve", carbon_MPSetQueueReserve, ROMLIB_CARBON_PPC_FRAME, 0x5840, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateSemaphore", carbon_MPCreateSemaphore, ROMLIB_CARBON_PPC_FRAME, 0x586c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteSemaphore", carbon_MPDeleteSemaphore, ROMLIB_CARBON_PPC_FRAME, 0x5898, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSignalSemaphore", carbon_MPSignalSemaphore, ROMLIB_CARBON_PPC_FRAME, 0x58c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPWaitOnSemaphore", carbon_MPWaitOnSemaphore, ROMLIB_CARBON_PPC_FRAME, 0x58f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateCriticalRegion", carbon_MPCreateCriticalRegion, ROMLIB_CARBON_PPC_FRAME, 0x591c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteCriticalRegion", carbon_MPDeleteCriticalRegion, ROMLIB_CARBON_PPC_FRAME, 0x5948, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPEnterCriticalRegion", carbon_MPEnterCriticalRegion, ROMLIB_CARBON_PPC_FRAME, 0x5974, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPExitCriticalRegion", carbon_MPExitCriticalRegion, ROMLIB_CARBON_PPC_FRAME, 0x59a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPRemoteCall", carbon_MPRemoteCall, ROMLIB_CARBON_PPC_FRAME, 0x5e44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPYield", carbon_MPYield, ROMLIB_CARBON_PPC_FRAME, 0x565c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateTask", carbon_MPCreateTask, ROMLIB_CARBON_PPC_FRAME, 0x5580, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPTerminateTask", carbon_MPTerminateTask, ROMLIB_CARBON_PPC_FRAME, 0x55ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetTaskWeight", carbon_MPSetTaskWeight, ROMLIB_CARBON_PPC_FRAME, 0x55d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetTaskType", carbon_MPSetTaskType, ROMLIB_CARBON_PPC_FRAME, 0x56b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPExtractTaskState", carbon_MPExtractTaskState, ROMLIB_CARBON_PPC_FRAME, 0x5d94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MPSetExceptionHandler", carbon_MPSetExceptionHandler, ROMLIB_CARBON_PPC_FRAME, 0x5d10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MPThrowException", carbon_MPThrowException, ROMLIB_CARBON_PPC_FRAME, 0x5d3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDisposeTaskException", carbon_MPDisposeTaskException, ROMLIB_CARBON_PPC_FRAME, 0x5d68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MPRegisterDebugger", carbon_MPRegisterDebugger, ROMLIB_CARBON_PPC_FRAME, 0x5dec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPUnregisterDebugger", carbon_MPUnregisterDebugger, ROMLIB_CARBON_PPC_FRAME, 0x5e18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MPSetTaskState", carbon_MPSetTaskState, ROMLIB_CARBON_PPC_FRAME, 0x5dc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPExit", carbon_MPExit, ROMLIB_CARBON_PPC_FRAME, 0x5630, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCurrentTaskID", carbon_MPCurrentTaskID, ROMLIB_CARBON_PPC_FRAME, 0x5688, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPTaskIsPreemptive", carbon_MPTaskIsPreemptive, ROMLIB_CARBON_PPC_FRAME, 0x5604, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPAllocateTaskStorageIndex", carbon_MPAllocateTaskStorageIndex, ROMLIB_CARBON_PPC_FRAME, 0x56e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeallocateTaskStorageIndex", carbon_MPDeallocateTaskStorageIndex, ROMLIB_CARBON_PPC_FRAME, 0x570c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPGetTaskStorageValue", carbon_MPGetTaskStorageValue, ROMLIB_CARBON_PPC_FRAME, 0x5764, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetTaskStorageValue", carbon_MPSetTaskStorageValue, ROMLIB_CARBON_PPC_FRAME, 0x5738, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPCreateEvent", carbon_MPCreateEvent, ROMLIB_CARBON_PPC_FRAME, 0x59cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDeleteEvent", carbon_MPDeleteEvent, ROMLIB_CARBON_PPC_FRAME, 0x59f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPSetEvent", carbon_MPSetEvent, ROMLIB_CARBON_PPC_FRAME, 0x5a24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPWaitForEvent", carbon_MPWaitForEvent, ROMLIB_CARBON_PPC_FRAME, 0x5a50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_MPLibraryVersion", carbon_MPLibraryVersion, ROMLIB_CARBON_PPC_FRAME, 0x643c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"_MPLibraryIsCompatible", carbon_MPLibraryIsCompatible, ROMLIB_CARBON_PPC_FRAME, 0x6468, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"_MPIsFullyInitialized", carbon_MPIsFullyInitialized, ROMLIB_CARBON_PPC_FRAME, 0x6388, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MPProcessors", carbon_mp_processor_count, 1, 0x5528, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPProcessorsScheduled", carbon_mp_processor_count, 1, 0x5554, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPBlockCopy", carbon_vector_BlockMoveData, ROMLIB_CARBON_PPC_FRAME, 0x5c8c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPBlockClear", carbon_BlockZero, ROMLIB_CARBON_PPC_FRAME, 0x5cb8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MPDataToCode", carbon_MPDataToCode, ROMLIB_CARBON_PPC_FRAME, 0x5ce4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BlockZeroUncached", carbon_BlockZero, ROMLIB_CARBON_PPC_FRAME, 0xaf938, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FixMul", carbon_FixMul, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa9cb0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FracMul", carbon_FracMul, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa9cec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FixDiv", carbon_FixDiv, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa9248, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FracDiv", carbon_FracDiv, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa914c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FixRatio", carbon_FixRatio, 4 | (UINT64_C(2) << 3) | (UINT64_C(2) << 6), 0xa9344, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ExtendedToString", carbon_ExtendedToString, ROMLIB_CARBON_PPC_FRAME, 0x520, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StringToExtended", carbon_StringToExtended, ROMLIB_CARBON_PPC_FRAME, 0x59b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StringToFormatRec", carbon_StringToFormatRec, ROMLIB_CARBON_PPC_FRAME, 0x536, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FormatRecToString", carbon_FormatRecToString, ROMLIB_CARBON_PPC_FRAME, 0x728, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NumToString", carbon_NumToString, ROMLIB_CARBON_PPC_FRAME, 0xa6f24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StringToNum", carbon_StringToNum, ROMLIB_CARBON_PPC_FRAME, 0xa6e98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Fix2Frac", carbon_Fix2Frac, 4 | (UINT64_C(4) << 3), 0xa8d8c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Fix2Long", carbon_Fix2Long, 4 | (UINT64_C(4) << 3), 0xa8dd0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Fix2X", ROMlib_carbon_fixed_to_double, ROMLIB_CARBON_PPC_FRAME, 0xa8e88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Frac2X", ROMlib_carbon_fract_to_double, ROMLIB_CARBON_PPC_FRAME, 0xa8e5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"X2Fix", ROMlib_carbon_double_to_fixed, ROMLIB_CARBON_PPC_FRAME, 0xa8eb4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"X2Frac", ROMlib_carbon_double_to_fract, ROMLIB_CARBON_PPC_FRAME, 0xa9000, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FracCos", ROMlib_carbon_fract_cosine, ROMLIB_CARBON_PPC_FRAME, 0xa99c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FracSin", ROMlib_carbon_fract_sine, ROMLIB_CARBON_PPC_FRAME, 0xa97d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FracSqrt", ROMlib_carbon_fract_square_root, ROMLIB_CARBON_PPC_FRAME, 0xa944c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FixATan2", ROMlib_carbon_fixed_atan2, ROMLIB_CARBON_PPC_FRAME, 0xa9b50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FixRound", carbon_FixRound, 2 | (UINT64_C(4) << 3), 0xa8de0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Frac2Fix", carbon_Frac2Fix, 4 | (UINT64_C(4) << 3), 0xa8e4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCaretTime", carbon_GetCaretTime, ROMLIB_CARBON_PPC_FRAME, 0x698, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDateTime", carbon_vector_GetDateTime, ROMLIB_CARBON_PPC_FRAME, 0x5e5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ReadDateTime", carbon_vector_ReadDateTime, ROMLIB_CARBON_PPC_FRAME, 0x6bc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDateTime", carbon_vector_SetDateTime, ROMLIB_CARBON_PPC_FRAME, 0x5b6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetTime", carbon_SetTime, ROMLIB_CARBON_PPC_FRAME, 0x63e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Delay", carbon_Delay, ROMLIB_CARBON_PPC_FRAME, 0x5da, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WriteParam", carbon_vector_WriteParam, ROMLIB_CARBON_PPC_FRAME, 0x66e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetSysPPtr", carbon_GetSysPPtr, ROMLIB_CARBON_PPC_FRAME, 0x7bd, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ScreenRes", carbon_ScreenRes, ROMLIB_CARBON_PPC_FRAME, 0x5b4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AnimatePalette", carbon_vector_AnimatePalette, ROMLIB_CARBON_PPC_FRAME, 0x6b5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ResizePalette", carbon_vector_ResizePalette, ROMLIB_CARBON_PPC_FRAME, 0x599, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEFromScrap", carbon_TEFromScrap, ROMLIB_CARBON_PPC_FRAME, 0x7b3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEToScrap", carbon_TEToScrap, ROMLIB_CARBON_PPC_FRAME, 0x70f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ReadLocation", carbon_ReadLocation, ROMLIB_CARBON_PPC_FRAME, 0x6a1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WriteLocation", carbon_WriteLocation, ROMLIB_CARBON_PPC_FRAME, 0x61f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ConvertLocalTimeToUTC", carbon_ConvertLocalTimeToUTC, ROMLIB_CARBON_PPC_FRAME, 0x9ff, "UTCUtils",
     ROMLIB_CARBON_PPC_ONLY},
    {"ConvertUTCToLocalTime", carbon_ConvertUTCToLocalTime, ROMLIB_CARBON_PPC_FRAME, 0xa02, "UTCUtils",
     ROMLIB_CARBON_PPC_ONLY},
    {"ConvertLocalToUTCDateTime", carbon_ConvertLocalToUTCDateTime, ROMLIB_CARBON_PPC_FRAME, 0x9fe, "UTCUtils",
     ROMLIB_CARBON_PPC_ONLY},
    {"ConvertUTCToLocalDateTime", carbon_ConvertUTCToLocalDateTime, ROMLIB_CARBON_PPC_FRAME, 0xa01, "UTCUtils",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetLocalDateTime", carbon_GetLocalDateTime, ROMLIB_CARBON_PPC_FRAME, 0xa04, "UTCUtils", ROMLIB_CARBON_PPC_ONLY},
    {"GetUTCDateTime", carbon_GetUTCDateTime, ROMLIB_CARBON_PPC_FRAME, 0xa00, "UTCUtils", ROMLIB_CARBON_PPC_ONLY},
    {"SetLocalDateTime", carbon_SetLocalDateTime, ROMLIB_CARBON_PPC_FRAME, 0xa05, "UTCUtils", ROMLIB_CARBON_PPC_ONLY},
    {"SetUTCDateTime", carbon_SetUTCDateTime, ROMLIB_CARBON_PPC_FRAME, 0xa03, "UTCUtils", ROMLIB_CARBON_PPC_ONLY},
    {"GetDblTime", carbon_GetDblTime, ROMLIB_CARBON_PPC_FRAME, 0x511, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetGrayRgn", carbon_GetGrayRgn, ROMLIB_CARBON_PPC_FRAME, 0x78e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetGrowZone", carbon_GetGrowZone, ROMLIB_CARBON_PPC_FRAME, 0x56618, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetHandleSize", carbon_vector_GetHandleSize, ROMLIB_CARBON_PPC_FRAME, 0x795, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetKeys", carbon_GetKeys, ROMLIB_CARBON_PPC_FRAME, 0x75698, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetScriptVariable", carbon_vector_GetScriptVariable, ROMLIB_CARBON_PPC_FRAME, 0x709, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HoldMemory", carbon_HoldMemory, ROMLIB_CARBON_PPC_FRAME, 0xaed0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Long2Fix", carbon_Long2Fix, 4 | (UINT64_C(4) << 3), 0xa8e08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MemError", carbon_MemError, ROMLIB_CARBON_PPC_FRAME, 0x5d7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewGWorld", carbon_vector_NewGWorld, ROMLIB_CARBON_PPC_FRAME, 0xaaf6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetEventMask", carbon_SetEventMask, ROMLIB_CARBON_PPC_FRAME, 0x5e7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TickCount", carbon_TickCount, ROMLIB_CARBON_PPC_FRAME, 0x42660, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MakeMemoryResident", carbon_MakeMemoryResident, ROMLIB_CARBON_PPC_FRAME, 0xaeda4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseMemoryData", carbon_ReleaseMemoryData, ROMLIB_CARBON_PPC_FRAME, 0xaedf0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MakeMemoryNonResident", carbon_MakeMemoryNonResident, ROMLIB_CARBON_PPC_FRAME, 0xaee3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushMemory", carbon_FlushMemory, ROMLIB_CARBON_PPC_FRAME, 0xaee88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnholdMemory", carbon_UnholdMemory, ROMLIB_CARBON_PPC_FRAME, 0xaed58, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UpdateGWorld", carbon_vector_UpdateGWorld, ROMLIB_CARBON_PPC_FRAME, 0xab038, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddIconToSuite", carbon_vector_AddIconToSuite, ROMLIB_CARBON_PPC_FRAME, 0x47e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CMY2RGB", carbon_vector_CMY2RGB, ROMLIB_CARBON_PPC_FRAME, 0x6ce, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CTab2Palette", carbon_vector_CTab2Palette, ROMLIB_CARBON_PPC_FRAME, 0x7e0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CalcMenuSize", carbon_vector_CalcMenuSize, ROMLIB_CARBON_PPC_FRAME, 0x7d1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CalcVis", carbon_vector_CalcVis, ROMLIB_CARBON_PPC_FRAME, 0x69c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CalcVisBehind", carbon_vector_CalcVisBehind, ROMLIB_CARBON_PPC_FRAME, 0x567, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CharToPixel", carbon_vector_CharToPixel, ROMLIB_CARBON_PPC_FRAME, 0x4ab, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CharacterByteType", carbon_vector_CharacterByteType, ROMLIB_CARBON_PPC_FRAME, 0x7b5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ClipAbove", carbon_vector_ClipAbove, ROMLIB_CARBON_PPC_FRAME, 0x773, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeIconSuite", carbon_vector_DisposeIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x637, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawJustified", carbon_vector_DrawJustified, ROMLIB_CARBON_PPC_FRAME, 0x555, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"Entry2Index", carbon_vector_Entry2Index, ROMLIB_CARBON_PPC_FRAME, 0x48b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FillParseTable", carbon_vector_FillParseTable, ROMLIB_CARBON_PPC_FRAME, 0x4b1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"Fix2SmallFract", carbon_vector_Fix2SmallFract, ROMLIB_CARBON_PPC_FRAME, 0x5a1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ForEachIconDo", carbon_vector_ForEachIconDo, ROMLIB_CARBON_PPC_FRAME, 0x662, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PickColor", carbon_PickColor, ROMLIB_CARBON_PPC_FRAME, 0x33f, "ColorPickerLib", ROMLIB_CARBON_PPC_ONLY},
    {"NPickColor", carbon_NPickColor, ROMLIB_CARBON_PPC_FRAME, 0x340, "ColorPickerLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetColor", carbon_vector_GetColor, ROMLIB_CARBON_PPC_FRAME, 0x489, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetGray", carbon_vector_GetGray, ROMLIB_CARBON_PPC_FRAME, 0x5ea, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIconCacheData", carbon_vector_GetIconCacheData, ROMLIB_CARBON_PPC_FRAME, 0x635, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconCacheProc", carbon_vector_GetIconCacheProc, ROMLIB_CARBON_PPC_FRAME, 0x71c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconFromSuite", carbon_vector_GetIconFromSuite, ROMLIB_CARBON_PPC_FRAME, 0x566, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetIconSuite", carbon_vector_GetIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x65f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetLabel", carbon_vector_GetLabel, ROMLIB_CARBON_PPC_FRAME, 0x5a5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMCEntry", carbon_vector_GetMCEntry, ROMLIB_CARBON_PPC_FRAME, 0x665, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMCInfo", carbon_vector_GetMCInfo, ROMLIB_CARBON_PPC_FRAME, 0x601, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetPaletteUpdates", carbon_vector_GetPaletteUpdates, ROMLIB_CARBON_PPC_FRAME, 0x493, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPictInfo", carbon_GetPictInfo, ROMLIB_CARBON_PPC_FRAME, 0x7de, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetPixMapInfo", carbon_GetPixMapInfo, ROMLIB_CARBON_PPC_FRAME, 0x5e9, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewPictInfo", carbon_NewPictInfo, ROMLIB_CARBON_PPC_FRAME, 0x5f9, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RecordPictInfo", carbon_RecordPictInfo, ROMLIB_CARBON_PPC_FRAME, 0x677, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RecordPixMapInfo", carbon_RecordPixMapInfo, ROMLIB_CARBON_PPC_FRAME, 0x4ea, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RetrievePictInfo", carbon_RetrievePictInfo, ROMLIB_CARBON_PPC_FRAME, 0x5f5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePictInfo", carbon_DisposePictInfo, ROMLIB_CARBON_PPC_FRAME, 0x5b7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetScriptVariable", carbon_vector_SetScriptVariable, ROMLIB_CARBON_PPC_FRAME, 0x76f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MeasureJustified", carbon_vector_MeasureJustified, ROMLIB_CARBON_PPC_FRAME, 0x5c9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsShowContextualMenuClick", carbon_IsShowContextualMenuClick, ROMLIB_CARBON_PPC_FRAME, 0x368, "ContextualMenu",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsCmdChar", carbon_IsCmdChar, ROMLIB_CARBON_PPC_FRAME, 0x4a2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IntlTokenize", carbon_IntlTokenize, ROMLIB_CARBON_PPC_FRAME, 0x55e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FindWordBreaks", carbon_FindWordBreaks, ROMLIB_CARBON_PPC_FRAME, 0x67a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FindScriptRun", carbon_FindScriptRun, ROMLIB_CARBON_PPC_FRAME, 0xa71d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetFormatOrder", carbon_GetFormatOrder, ROMLIB_CARBON_PPC_FRAME, 0x6f2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HiliteText", carbon_HiliteText, ROMLIB_CARBON_PPC_FRAME, 0x69f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FontScript", carbon_vector_FontScript, ROMLIB_CARBON_PPC_FRAME, 0x564, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IntlScript", carbon_vector_IntlScript, ROMLIB_CARBON_PPC_FRAME, 0x56a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FontToScript", carbon_vector_FontToScript, ROMLIB_CARBON_PPC_FRAME, 0x67d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetScriptManagerVariable", carbon_vector_GetScriptManagerVariable, ROMLIB_CARBON_PPC_FRAME, 0x6e4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSoundHeaderOffset", carbon_vector_GetSoundHeaderOffset, ROMLIB_CARBON_PPC_FRAME, 0x4bb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSysBeepVolume", carbon_vector_GetSysBeepVolume, ROMLIB_CARBON_PPC_FRAME, 0x6dd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSysBeepVolume", carbon_vector_SetSysBeepVolume, ROMLIB_CARBON_PPC_FRAME, 0x6d4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDefaultOutputVolume", carbon_vector_GetDefaultOutputVolume, ROMLIB_CARBON_PPC_FRAME, 0x60b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDefaultOutputVolume", carbon_vector_SetDefaultOutputVolume, ROMLIB_CARBON_PPC_FRAME, 0x74b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetupAIFFHeader", carbon_vector_SetupAIFFHeader, ROMLIB_CARBON_PPC_FRAME, 0x6f9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetupSndHeader", carbon_vector_SetupSndHeader, ROMLIB_CARBON_PPC_FRAME, 0x6f6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCompressionInfo", carbon_vector_GetCompressionInfo, ROMLIB_CARBON_PPC_FRAME, 0x93a, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCompressionName", carbon_GetCompressionName, ROMLIB_CARBON_PPC_FRAME, 0x937, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ParseAIFFHeader", carbon_vector_ParseAIFFHeader, ROMLIB_CARBON_PPC_FRAME, 0x93b, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ParseSndHeader", carbon_vector_ParseSndHeader, ROMLIB_CARBON_PPC_FRAME, 0x930, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSoundPreference", carbon_vector_GetSoundPreference, ROMLIB_CARBON_PPC_FRAME, 0x940, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSoundPreference", carbon_vector_SetSoundPreference, ROMLIB_CARBON_PPC_FRAME, 0x935, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetStdFilterProc", carbon_vector_GetStdFilterProc, ROMLIB_CARBON_PPC_FRAME, 0x4e8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetSuiteLabel", carbon_vector_GetSuiteLabel, ROMLIB_CARBON_PPC_FRAME, 0x4e9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HSL2RGB", carbon_vector_HSL2RGB, ROMLIB_CARBON_PPC_FRAME, 0x67f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HSV2RGB", carbon_vector_HSV2RGB, ROMLIB_CARBON_PPC_FRAME, 0x56c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HasDepth", carbon_vector_HasDepth, ROMLIB_CARBON_PPC_FRAME, 0x48e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IconIDToRgn", carbon_vector_IconIDToRgn, ROMLIB_CARBON_PPC_FRAME, 0x5ac, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"IconMethodToRgn", carbon_vector_IconMethodToRgn, ROMLIB_CARBON_PPC_FRAME, 0x475, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IconSuiteToRgn", carbon_vector_IconSuiteToRgn, ROMLIB_CARBON_PPC_FRAME, 0x5df, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ToggleDate", carbon_ToggleDate, ROMLIB_CARBON_PPC_FRAME, 0x5b5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ValidDate", carbon_ValidDate, ROMLIB_CARBON_PPC_FRAME, 0x6e1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"InitDateCache", carbon_vector_InitDateCache, ROMLIB_CARBON_PPC_FRAME, 0x764, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InitPalettes", carbon_vector_InitPalettes, ROMLIB_CARBON_PPC_FRAME, 0x6d6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalMenuBar", carbon_vector_InvalMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x4cd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KeyScript", carbon_vector_KeyScript, ROMLIB_CARBON_PPC_FRAME, 0x708, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LActivate", carbon_vector_LActivate, ROMLIB_CARBON_PPC_FRAME, 0x4fd, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LocaleRefFromLangOrRegionCode", carbon_LocaleRefFromLangOrRegionCode, ROMLIB_CARBON_PPC_FRAME, 0x3141c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleRefFromLocaleString", carbon_LocaleRefFromLocaleString, ROMLIB_CARBON_PPC_FRAME, 0x314d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleRefGetPartString", carbon_LocaleRefGetPartString, ROMLIB_CARBON_PPC_FRAME, 0x3157c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleStringToLangAndRegionCodes", carbon_LocaleStringToLangAndRegionCodes, ROMLIB_CARBON_PPC_FRAME, 0x31638,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationCountLocales", carbon_LocaleOperationCountLocales, ROMLIB_CARBON_PPC_FRAME, 0x316ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationGetLocales", carbon_LocaleOperationGetLocales, ROMLIB_CARBON_PPC_FRAME, 0x31798, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleGetName", carbon_LocaleGetName, ROMLIB_CARBON_PPC_FRAME, 0x31854, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LocaleCountNames", carbon_LocaleCountNames, ROMLIB_CARBON_PPC_FRAME, 0x31928, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LocaleGetIndName", carbon_LocaleGetIndName, ROMLIB_CARBON_PPC_FRAME, 0x319e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LocaleGetRegionLanguageName", carbon_LocaleGetRegionLanguageName, ROMLIB_CARBON_PPC_FRAME, 0x31ac0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationGetName", carbon_LocaleOperationGetName, ROMLIB_CARBON_PPC_FRAME, 0x31b6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationCountNames", carbon_LocaleOperationCountNames, ROMLIB_CARBON_PPC_FRAME, 0x31c30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationGetIndName", carbon_LocaleOperationGetIndName, ROMLIB_CARBON_PPC_FRAME, 0x31cdc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationLoadData", carbon_LocaleOperationLoadData, ROMLIB_CARBON_PPC_FRAME, 0x31da8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LocaleOperationUnloadData", carbon_LocaleOperationUnloadData, ROMLIB_CARBON_PPC_FRAME, 0x31e6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LAddColumn", carbon_vector_LAddColumn, ROMLIB_CARBON_PPC_FRAME, 0x7bf, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LAddRow", carbon_vector_LAddRow, ROMLIB_CARBON_PPC_FRAME, 0x4ba, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LAddToCell", carbon_vector_LAddToCell, ROMLIB_CARBON_PPC_FRAME, 0x4c9, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LAutoScroll", carbon_vector_LAutoScroll, ROMLIB_CARBON_PPC_FRAME, 0x7db, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LCellSize", carbon_vector_LCellSize, ROMLIB_CARBON_PPC_FRAME, 0x563, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LClick", carbon_vector_LClick, ROMLIB_CARBON_PPC_FRAME, 0x5d6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LClrCell", carbon_vector_LClrCell, ROMLIB_CARBON_PPC_FRAME, 0x694, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LDelColumn", carbon_vector_LDelColumn, ROMLIB_CARBON_PPC_FRAME, 0x523, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LDelRow", carbon_vector_LDelRow, ROMLIB_CARBON_PPC_FRAME, 0x5d4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LDispose", carbon_vector_LDispose, ROMLIB_CARBON_PPC_FRAME, 0x754, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LDraw", carbon_vector_LDraw, ROMLIB_CARBON_PPC_FRAME, 0x651, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LGetCell", carbon_vector_LGetCell, ROMLIB_CARBON_PPC_FRAME, 0x62d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LGetSelect", carbon_vector_LGetSelect, ROMLIB_CARBON_PPC_FRAME, 0x712, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LLastClick", carbon_LLastClick, ROMLIB_CARBON_PPC_FRAME, 0x7a3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CreateWindowFromNib", carbon_CreateWindowFromNib, ROMLIB_CARBON_PPC_FRAME, 0xa1654, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateMenuBarFromNib", carbon_CreateMenuBarFromNib, ROMLIB_CARBON_PPC_FRAME, 0xa1848, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuBarFromNib", carbon_SetMenuBarFromNib, ROMLIB_CARBON_PPC_FRAME, 0xa1718, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateMenuFromNib", carbon_CreateMenuFromNib, ROMLIB_CARBON_PPC_FRAME, 0xa19b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateNibReference", carbon_CreateNibReference, ROMLIB_CARBON_PPC_FRAME, 0xa11ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateNibReferenceWithCFBundle", carbon_CreateNibReferenceWithCFBundle, ROMLIB_CARBON_PPC_FRAME, 0xa1130, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNibReference", carbon_DisposeNibReference, ROMLIB_CARBON_PPC_FRAME, 0xa1238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateCustomList", carbon_CreateCustomList, ROMLIB_CARBON_PPC_FRAME, 0x60118, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LNew", carbon_vector_LNew, ROMLIB_CARBON_PPC_FRAME, 0x7ab, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LNextCell", carbon_vector_LNextCell, ROMLIB_CARBON_PPC_FRAME, 0x707, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LRect", carbon_vector_LRect, ROMLIB_CARBON_PPC_FRAME, 0x7ce, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LScroll", carbon_vector_LScroll, ROMLIB_CARBON_PPC_FRAME, 0x4e7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LSearch", carbon_vector_LSearch, ROMLIB_CARBON_PPC_FRAME, 0x5bd, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LSetCell", carbon_vector_LSetCell, ROMLIB_CARBON_PPC_FRAME, 0x47a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LSetDrawingMode", carbon_vector_LSetDrawingMode, ROMLIB_CARBON_PPC_FRAME, 0x486, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LSetSelect", carbon_vector_LSetSelect, ROMLIB_CARBON_PPC_FRAME, 0x705, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LSize", carbon_vector_LSize, ROMLIB_CARBON_PPC_FRAME, 0x7be, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LUpdate", carbon_vector_LUpdate, ROMLIB_CARBON_PPC_FRAME, 0x62c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LoadIconCache", carbon_vector_LoadIconCache, ROMLIB_CARBON_PPC_FRAME, 0x529, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LongDateToSeconds", carbon_vector_LongDateToSeconds, ROMLIB_CARBON_PPC_FRAME, 0x706, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LongSecondsToDate", carbon_vector_LongSecondsToDate, ROMLIB_CARBON_PPC_FRAME, 0x6a9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MakeIconCache", carbon_vector_MakeIconCache, ROMLIB_CARBON_PPC_FRAME, 0x500, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MeasureText", carbon_vector_MeasureText, ROMLIB_CARBON_PPC_FRAME, 0x760, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewIconSuite", carbon_vector_NewIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x628, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PMgrVersion", carbon_vector_PMgrVersion, ROMLIB_CARBON_PPC_FRAME, 0x686, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Palette2CTab", carbon_vector_Palette2CTab, ROMLIB_CARBON_PPC_FRAME, 0x4a7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PixelToChar", carbon_vector_PixelToChar, ROMLIB_CARBON_PPC_FRAME, 0x655, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PlotCIconHandle", carbon_vector_PlotCIconHandle, ROMLIB_CARBON_PPC_FRAME, 0x792, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconHandle", carbon_vector_PlotIconHandle, ROMLIB_CARBON_PPC_FRAME, 0x65a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconID", carbon_vector_PlotIconID, ROMLIB_CARBON_PPC_FRAME, 0x607, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconMethod", carbon_vector_PlotIconMethod, ROMLIB_CARBON_PPC_FRAME, 0x62b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PlotIconSuite", carbon_vector_PlotIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x703, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PlotSICNHandle", carbon_vector_PlotSICNHandle, ROMLIB_CARBON_PPC_FRAME, 0x658, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PortionLine", carbon_vector_PortionLine, ROMLIB_CARBON_PPC_FRAME, 0x79f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PtInIconID", carbon_vector_PtInIconID, ROMLIB_CARBON_PPC_FRAME, 0x6e7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PtInIconMethod", carbon_vector_PtInIconMethod, ROMLIB_CARBON_PPC_FRAME, 0x6d1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PtInIconSuite", carbon_vector_PtInIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x759, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RGB2CMY", carbon_vector_RGB2CMY, ROMLIB_CARBON_PPC_FRAME, 0x71e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RGB2HSL", carbon_vector_RGB2HSL, ROMLIB_CARBON_PPC_FRAME, 0x725, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RGB2HSV", carbon_vector_RGB2HSV, ROMLIB_CARBON_PPC_FRAME, 0x715, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RectInIconID", carbon_vector_RectInIconID, ROMLIB_CARBON_PPC_FRAME, 0x4e3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RectInIconMethod", carbon_vector_RectInIconMethod, ROMLIB_CARBON_PPC_FRAME, 0x751, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RectInIconSuite", carbon_vector_RectInIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x6cf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RestoreBack", carbon_vector_RestoreBack, ROMLIB_CARBON_PPC_FRAME, 0x479, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RestoreDeviceClut", carbon_vector_RestoreDeviceClut, ROMLIB_CARBON_PPC_FRAME, 0x53d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RestoreFore", carbon_vector_RestoreFore, ROMLIB_CARBON_PPC_FRAME, 0x4c1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SaveBack", carbon_vector_SaveBack, ROMLIB_CARBON_PPC_FRAME, 0x52f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SaveFore", carbon_vector_SaveFore, ROMLIB_CARBON_PPC_FRAME, 0x4de, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDepth", carbon_vector_SetDepth, ROMLIB_CARBON_PPC_FRAME, 0x532, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetIconCacheData", carbon_vector_SetIconCacheData, ROMLIB_CARBON_PPC_FRAME, 0x63c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetIconCacheProc", carbon_vector_SetIconCacheProc, ROMLIB_CARBON_PPC_FRAME, 0x68f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMCEntries", carbon_vector_SetMCEntries, ROMLIB_CARBON_PPC_FRAME, 0x70b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMCInfo", carbon_vector_SetMCInfo, ROMLIB_CARBON_PPC_FRAME, 0x61a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetPaletteUpdates", carbon_vector_SetPaletteUpdates, ROMLIB_CARBON_PPC_FRAME, 0x4b7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetSuiteLabel", carbon_vector_SetSuiteLabel, ROMLIB_CARBON_PPC_FRAME, 0x51c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SmallFract2Fix", carbon_vector_SmallFract2Fix, ROMLIB_CARBON_PPC_FRAME, 0x64d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndChannelStatus", carbon_vector_SndChannelStatus, ROMLIB_CARBON_PPC_FRAME, 0x50a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndGetSysBeepState", carbon_vector_SndGetSysBeepState, ROMLIB_CARBON_PPC_FRAME, 0x4a8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndManagerStatus", carbon_vector_SndManagerStatus, ROMLIB_CARBON_PPC_FRAME, 0x732, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndSetSysBeepState", carbon_vector_SndSetSysBeepState, ROMLIB_CARBON_PPC_FRAME, 0x4b2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"StringToDate", carbon_vector_StringToDate, ROMLIB_CARBON_PPC_FRAME, 0x5fe, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"StringToTime", carbon_vector_StringToTime, ROMLIB_CARBON_PPC_FRAME, 0x538, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"StyledLineBreak", carbon_vector_StyledLineBreak, ROMLIB_CARBON_PPC_FRAME, 0x510, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEContinuousStyle", carbon_vector_TEContinuousStyle, ROMLIB_CARBON_PPC_FRAME, 0x55d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEGetHeight", carbon_vector_TEGetHeight, ROMLIB_CARBON_PPC_FRAME, 0x543, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetPoint", carbon_TEGetPoint, ROMLIB_CARBON_PPC_FRAME, 0x6b2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEActivate", carbon_TEActivate, ROMLIB_CARBON_PPC_FRAME, 0x71ab8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEDeactivate", carbon_TEDeactivate, ROMLIB_CARBON_PPC_FRAME, 0x71ca0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEDispose", carbon_TEDispose, ROMLIB_CARBON_PPC_FRAME, 0x72064, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEIdle", carbon_TEIdle, ROMLIB_CARBON_PPC_FRAME, 0x71f20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEClick", carbon_TEClick, ROMLIB_CARBON_PPC_FRAME, 0x71d38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEKey", carbon_TEKey, ROMLIB_CARBON_PPC_FRAME, 0x71e30, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEFeatureFlag", carbon_TEFeatureFlag, ROMLIB_CARBON_PPC_FRAME, 0x71fac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEGetStyle", carbon_vector_TEGetStyle, ROMLIB_CARBON_PPC_FRAME, 0x7af, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetStyleHandle", carbon_vector_TEGetStyleHandle, ROMLIB_CARBON_PPC_FRAME, 0x60e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEGetStyleScrapHandle", carbon_vector_TEGetStyleScrapHandle, ROMLIB_CARBON_PPC_FRAME, 0x4e1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TENumStyles", carbon_vector_TENumStyles, ROMLIB_CARBON_PPC_FRAME, 0x7d9, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEReplaceStyle", carbon_vector_TEReplaceStyle, ROMLIB_CARBON_PPC_FRAME, 0x474, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TESetStyle", carbon_vector_TESetStyle, ROMLIB_CARBON_PPC_FRAME, 0x7aa, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESetStyleHandle", carbon_vector_TESetStyleHandle, ROMLIB_CARBON_PPC_FRAME, 0x58d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEStyleInsert", carbon_vector_TEStyleInsert, ROMLIB_CARBON_PPC_FRAME, 0x785, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEStylePaste", carbon_vector_TEStylePaste, ROMLIB_CARBON_PPC_FRAME, 0x4eb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TEUseStyleScrap", carbon_vector_TEUseStyleScrap, ROMLIB_CARBON_PPC_FRAME, 0x4a4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TruncString", carbon_vector_TruncString, ROMLIB_CARBON_PPC_FRAME, 0x573, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TruncText", carbon_vector_TruncText, ROMLIB_CARBON_PPC_FRAME, 0x59f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"VisibleLength", carbon_vector_VisibleLength, ROMLIB_CARBON_PPC_FRAME, 0x507, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECoerceDesc", carbon_vector_AECoerceDesc, ROMLIB_CARBON_PPC_FRAME, 0x51f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECoercePtr", carbon_vector_AECoercePtr, ROMLIB_CARBON_PPC_FRAME, 0x595, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AECountItems", carbon_vector_AECountItems, ROMLIB_CARBON_PPC_FRAME, 0x5e4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECreateAppleEvent", carbon_vector_AECreateAppleEvent, ROMLIB_CARBON_PPC_FRAME, 0x666, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECreateDesc", carbon_vector_AECreateDesc, ROMLIB_CARBON_PPC_FRAME, 0x692, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMRegisterDictionaryFile", carbon_DCMRegisterDictionaryFile, ROMLIB_CARBON_PPC_FRAME, 0x3aa, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryIDFromFile", carbon_DCMGetDictionaryIDFromFile, ROMLIB_CARBON_PPC_FRAME, 0x394, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFileFromDictionaryID", carbon_DCMGetFileFromDictionaryID, ROMLIB_CARBON_PPC_FRAME, 0x39e, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMUnregisterDictionary", carbon_DCMUnregisterDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3ae, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryProperty", carbon_DCMGetDictionaryProperty, ROMLIB_CARBON_PPC_FRAME, 0x3a7, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryPropertyList", carbon_DCMGetDictionaryPropertyList, ROMLIB_CARBON_PPC_FRAME, 0x393, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCreateDictionaryIteratorInternal", carbon_DCMCreateDictionaryIteratorInternal, ROMLIB_CARBON_PPC_FRAME, 0xa38, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCreateDictionaryIterator", carbon_DCMCreateDictionaryIterator, ROMLIB_CARBON_PPC_FRAME, 0x3b2, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCountObjectIterator", carbon_DCMCountObjectIterator, ROMLIB_CARBON_PPC_FRAME, 0x392, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMIterateObject", carbon_DCMIterateObject, ROMLIB_CARBON_PPC_FRAME, 0x399, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMResetObjectIterator", carbon_DCMResetObjectIterator, ROMLIB_CARBON_PPC_FRAME, 0x3ba, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMDisposeObjectIterator", carbon_DCMDisposeObjectIterator, ROMLIB_CARBON_PPC_FRAME, 0x3b4, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetAccessMethodIDFromName", carbon_DCMGetAccessMethodIDFromName, ROMLIB_CARBON_PPC_FRAME, 0x3a2, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCreateAccessMethodIterator", carbon_DCMCreateAccessMethodIterator, ROMLIB_CARBON_PPC_FRAME, 0x397, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMNewDictionary", carbon_DCMNewDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3a8, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMDeriveNewDictionary", carbon_DCMDeriveNewDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3b9, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMDeleteDictionary", carbon_DCMDeleteDictionary, ROMLIB_CARBON_PPC_FRAME, 0x398, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMOpenDictionary", carbon_DCMOpenDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3b6, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCloseDictionary", carbon_DCMCloseDictionary, ROMLIB_CARBON_PPC_FRAME, 0x39c, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryIDFromRef", carbon_DCMGetDictionaryIDFromRef, ROMLIB_CARBON_PPC_FRAME, 0x39d, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryWriteAccess", carbon_DCMGetDictionaryWriteAccess, ROMLIB_CARBON_PPC_FRAME, 0x3a4, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMReleaseDictionaryWriteAccess", carbon_DCMReleaseDictionaryWriteAccess, ROMLIB_CARBON_PPC_FRAME, 0x396, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetDictionaryFieldInfo", carbon_DCMGetDictionaryFieldInfo, ROMLIB_CARBON_PPC_FRAME, 0x3ac, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMAddRecord", carbon_DCMAddRecord, ROMLIB_CARBON_PPC_FRAME, 0x3af, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMDeleteRecord", carbon_DCMDeleteRecord, ROMLIB_CARBON_PPC_FRAME, 0x3ab, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCountRecord", carbon_DCMCountRecord, ROMLIB_CARBON_PPC_FRAME, 0x390, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMSetFieldData", carbon_DCMSetFieldData, ROMLIB_CARBON_PPC_FRAME, 0x39f, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldData", carbon_DCMGetFieldData, ROMLIB_CARBON_PPC_FRAME, 0x3a0, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetRecordSequenceNumber", carbon_DCMGetRecordSequenceNumber, ROMLIB_CARBON_PPC_FRAME, 0x3b8, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetNthRecord", carbon_DCMGetNthRecord, ROMLIB_CARBON_PPC_FRAME, 0x3ad, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetNextRecord", carbon_DCMGetNextRecord, ROMLIB_CARBON_PPC_FRAME, 0x3a3, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetPrevRecord", carbon_DCMGetPrevRecord, ROMLIB_CARBON_PPC_FRAME, 0x3a9, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMFindRecords", carbon_DCMFindRecords, ROMLIB_CARBON_PPC_FRAME, 0x395, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCountRecordIterator", carbon_DCMCountRecordIterator, ROMLIB_CARBON_PPC_FRAME, 0x39b, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMIterateFoundRecordFast", carbon_DCMIterateFoundRecordFast, ROMLIB_CARBON_PPC_FRAME, 0xa37, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMIterateFoundRecord", carbon_DCMIterateFoundRecord, ROMLIB_CARBON_PPC_FRAME, 0x391, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMDisposeRecordIterator", carbon_DCMDisposeRecordIterator, ROMLIB_CARBON_PPC_FRAME, 0x3a1, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCompactDictionary", carbon_DCMCompactDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3b5, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMReorganizeDictionary", carbon_DCMReorganizeDictionary, ROMLIB_CARBON_PPC_FRAME, 0x3bb, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetEnvironmentList", carbon_LAGetEnvironmentList, ROMLIB_CARBON_PPC_FRAME, 0x7ee, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetEnvironmentName", carbon_LAGetEnvironmentName, ROMLIB_CARBON_PPC_FRAME, 0x7e7, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetEnvironmentRef", carbon_LAGetEnvironmentRef, ROMLIB_CARBON_PPC_FRAME, 0x7f2, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LACreateCustomEnvironment", carbon_LACreateCustomEnvironment, ROMLIB_CARBON_PPC_FRAME, 0x7ec, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LADeleteCustomEnvironment", carbon_LADeleteCustomEnvironment, ROMLIB_CARBON_PPC_FRAME, 0x7eb, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetEnvironmentProperty", carbon_LAGetEnvironmentProperty, ROMLIB_CARBON_PPC_FRAME, 0xa3f, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LASetEnvironmentProperty", carbon_LASetEnvironmentProperty, ROMLIB_CARBON_PPC_FRAME, 0xa41, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAOpenContext", carbon_LAOpenContext, ROMLIB_CARBON_PPC_FRAME, 0xa43, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAOpenAnalysisContext", carbon_LAOpenAnalysisContext, ROMLIB_CARBON_PPC_FRAME, 0x7e5, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LACloseContext", carbon_LACloseContext, ROMLIB_CARBON_PPC_FRAME, 0xa48, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LACloseAnalysisContext", carbon_LACloseAnalysisContext, ROMLIB_CARBON_PPC_FRAME, 0x7f0, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAOpenDictionary", carbon_LAOpenDictionary, ROMLIB_CARBON_PPC_FRAME, 0x7e6, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LACloseDictionary", carbon_LACloseDictionary, ROMLIB_CARBON_PPC_FRAME, 0x7e8, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAListAvailableDictionaries", carbon_LAListAvailableDictionaries, ROMLIB_CARBON_PPC_FRAME, 0x7e4, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAAddNewWord", carbon_LAAddNewWord, ROMLIB_CARBON_PPC_FRAME, 0x7e2, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAResetAnalysis", carbon_LAResetAnalysis, ROMLIB_CARBON_PPC_FRAME, 0x7ed, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAContinuousMorphemeAnalysis", carbon_LAContinuousMorphemeAnalysis, ROMLIB_CARBON_PPC_FRAME, 0x7ea, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAContinuousMorphemeAnalysisPriv", carbon_LAContinuousMorphemeAnalysisPriv, ROMLIB_CARBON_PPC_FRAME, 0xa44, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAMorphemeAnalysisPriv", carbon_LAMorphemeAnalysisPriv, ROMLIB_CARBON_PPC_FRAME, 0xa47, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetMorphemesPriv", carbon_LAGetMorphemesPriv, ROMLIB_CARBON_PPC_FRAME, 0xa3e, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAGetMorphemes", carbon_LAGetMorphemes, ROMLIB_CARBON_PPC_FRAME, 0x7e3, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAShiftMorphemes", carbon_LAShiftMorphemes, ROMLIB_CARBON_PPC_FRAME, 0x7ef, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LAMorphemeAnalysis", carbon_LAMorphemeAnalysis, ROMLIB_CARBON_PPC_FRAME, 0x7f1, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LATextToMorphemes", carbon_LATextToMorphemes, ROMLIB_CARBON_PPC_FRAME, 0x7f3, "LanguageAnalysisMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMCreateFieldInfoRecord", ROMlib_carbon_DCMCreateFieldInfoRecord, ROMLIB_CARBON_PPC_FRAME, 0x3b7,
     "DictionaryMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldTagAndType", ROMlib_carbon_DCMGetFieldTagAndType, ROMLIB_CARBON_PPC_FRAME, 0x3bc, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldMaxRecordSize", ROMlib_carbon_DCMGetFieldMaxRecordSize, ROMLIB_CARBON_PPC_FRAME, 0x3b3,
     "DictionaryMgrLib", ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldAttributes", ROMlib_carbon_DCMGetFieldAttributes, ROMLIB_CARBON_PPC_FRAME, 0x3b1, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldDefaultData", ROMlib_carbon_DCMGetFieldDefaultData, ROMLIB_CARBON_PPC_FRAME, 0x3a6, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DCMGetFieldFindMethods", ROMlib_carbon_DCMGetFieldFindMethods, ROMLIB_CARBON_PPC_FRAME, 0x3b0, "DictionaryMgrLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECreateList", carbon_vector_AECreateList, ROMLIB_CARBON_PPC_FRAME, 0x65c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AECallObjectAccessor", C_AECallObjectAccessor, PTOC_AECallObjectAccessor, 0x8e6, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDisposeToken", C_AEDisposeToken, PTOC_AEDisposeToken, 0x8e7, "ObjectSupportLib", ROMLIB_CARBON_PPC_ONLY},
    {"AEGetObjectAccessor", C_AEGetObjectAccessor, PTOC_AEGetObjectAccessor, 0x8ea, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInstallObjectAccessor", C_AEInstallObjectAccessor, PTOC_AEInstallObjectAccessor, 0x8f0, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEObjectInit", ROMlib_ae_object_init, 2, 0x8ec, "ObjectSupportLib", ROMLIB_CARBON_PPC_ONLY},
    {"AERemoveObjectAccessor", C_AERemoveObjectAccessor, PTOC_AERemoveObjectAccessor, 0x8eb, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEResolve", C_AEREesolve, PTOC_AEREesolve, 0x8ed, "ObjectSupportLib", ROMLIB_CARBON_PPC_ONLY},
    {"AESetObjectCallbacks", C_AESetObjectCallbacks, PTOC_AESetObjectCallbacks, 0x8e4, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateCompDescriptor", ROMlib_carbon_CreateCompDescriptor, ROMLIB_CARBON_PPC_FRAME, 0x8e8, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateLogicalDescriptor", ROMlib_carbon_CreateLogicalDescriptor, ROMLIB_CARBON_PPC_FRAME, 0x8e5,
     "ObjectSupportLib", ROMLIB_CARBON_PPC_ONLY},
    {"CreateObjSpecifier", ROMlib_carbon_CreateObjSpecifier, ROMLIB_CARBON_PPC_FRAME, 0x8ee, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateOffsetDescriptor", ROMlib_carbon_CreateOffsetDescriptor, ROMLIB_CARBON_PPC_FRAME, 0x8ef, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CreateRangeDescriptor", ROMlib_carbon_CreateRangeDescriptor, ROMLIB_CARBON_PPC_FRAME, 0x8e9, "ObjectSupportLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDeleteItem", carbon_vector_AEDeleteItem, ROMLIB_CARBON_PPC_FRAME, 0x771, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDeleteParam", carbon_vector_AEDeleteParam, ROMLIB_CARBON_PPC_FRAME, 0x57c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDisposeDesc", carbon_vector_AEDisposeDesc, ROMLIB_CARBON_PPC_FRAME, 0x63d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEDuplicateDesc", carbon_vector_AEDuplicateDesc, ROMLIB_CARBON_PPC_FRAME, 0x50b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetAttributeDesc", carbon_vector_AEGetAttributeDesc, ROMLIB_CARBON_PPC_FRAME, 0x7a9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetAttributePtr", carbon_vector_AEGetAttributePtr, ROMLIB_CARBON_PPC_FRAME, 0x75d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetCoercionHandler", carbon_vector_AEGetCoercionHandler, ROMLIB_CARBON_PPC_FRAME, 0x54c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetEventHandler", carbon_vector_AEGetEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x50c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetTheCurrentEvent", carbon_vector_AEGetTheCurrentEvent, ROMLIB_CARBON_PPC_FRAME, 0x6ff, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEManagerInfo", carbon_vector_AEManagerInfo, ROMLIB_CARBON_PPC_FRAME, 0x6ed, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEResumeTheCurrentEvent", carbon_vector_AEResumeTheCurrentEvent, ROMLIB_CARBON_PPC_FRAME, 0x768, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AESetTheCurrentEvent", carbon_vector_AESetTheCurrentEvent, ROMLIB_CARBON_PPC_FRAME, 0x691, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AESuspendTheCurrentEvent", carbon_vector_AESuspendTheCurrentEvent, ROMLIB_CARBON_PPC_FRAME, 0x534, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetInteractionAllowed", carbon_vector_AEGetInteractionAllowed, ROMLIB_CARBON_PPC_FRAME, 0x4bc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInteractWithUser", carbon_vector_AEInteractWithUser, ROMLIB_CARBON_PPC_FRAME, 0x624, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetNthDesc", carbon_vector_AEGetNthDesc, ROMLIB_CARBON_PPC_FRAME, 0x799, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetNthPtr", carbon_vector_AEGetNthPtr, ROMLIB_CARBON_PPC_FRAME, 0x6d8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AEGetParamDesc", carbon_vector_AEGetParamDesc, ROMLIB_CARBON_PPC_FRAME, 0x5e0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetParamPtr", carbon_vector_AEGetParamPtr, ROMLIB_CARBON_PPC_FRAME, 0x541, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetSpecialHandler", carbon_vector_AEGetSpecialHandler, ROMLIB_CARBON_PPC_FRAME, 0x6f0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInstallCoercionHandler", carbon_vector_AEInstallCoercionHandler, ROMLIB_CARBON_PPC_FRAME, 0x6d3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInstallEventHandler", carbon_vector_AEInstallEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x7b7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInstallSpecialHandler", carbon_vector_AEInstallSpecialHandler, ROMLIB_CARBON_PPC_FRAME, 0x5f7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEProcessAppleEvent", carbon_vector_AEProcessAppleEvent, ROMLIB_CARBON_PPC_FRAME, 0x757, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEPutAttributeDesc", carbon_vector_AEPutAttributeDesc, ROMLIB_CARBON_PPC_FRAME, 0x73a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEPutAttributePtr", carbon_vector_AEPutAttributePtr, ROMLIB_CARBON_PPC_FRAME, 0x7bc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEPutDesc", carbon_vector_AEPutDesc, ROMLIB_CARBON_PPC_FRAME, 0x7c0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AEPutParamDesc", carbon_vector_AEPutParamDesc, ROMLIB_CARBON_PPC_FRAME, 0x571, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEPutParamPtr", carbon_vector_AEPutParamPtr, ROMLIB_CARBON_PPC_FRAME, 0x4db, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEPutPtr", carbon_vector_AEPutPtr, ROMLIB_CARBON_PPC_FRAME, 0x60c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AERemoveCoercionHandler", carbon_vector_AERemoveCoercionHandler, ROMLIB_CARBON_PPC_FRAME, 0x5d1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AERemoveEventHandler", carbon_vector_AERemoveEventHandler, ROMLIB_CARBON_PPC_FRAME, 0x58b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AERemoveSpecialHandler", carbon_vector_AERemoveSpecialHandler, ROMLIB_CARBON_PPC_FRAME, 0x5c2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEResetTimer", carbon_vector_AEResetTimer, ROMLIB_CARBON_PPC_FRAME, 0x4d6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AESend", carbon_vector_AESend, ROMLIB_CARBON_PPC_FRAME, 0x5ae, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AESetInteractionAllowed", carbon_vector_AESetInteractionAllowed, ROMLIB_CARBON_PPC_FRAME, 0x612, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AESizeOfAttribute", carbon_vector_AESizeOfAttribute, ROMLIB_CARBON_PPC_FRAME, 0x7a6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AESizeOfNthItem", carbon_vector_AESizeOfNthItem, ROMLIB_CARBON_PPC_FRAME, 0x6fd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AESizeOfParam", carbon_vector_AESizeOfParam, ROMLIB_CARBON_PPC_FRAME, 0x51e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ActivatePalette", carbon_vector_ActivatePalette, ROMLIB_CARBON_PPC_FRAME, 0x7d7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"Alert", carbon_vector_Alert, ROMLIB_CARBON_PPC_FRAME, 0x613, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AnimateEntry", carbon_vector_AnimateEntry, ROMLIB_CARBON_PPC_FRAME, 0x509, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"BeginUpdate", carbon_vector_BeginUpdate, ROMLIB_CARBON_PPC_FRAME, 0x4ec, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitAnd", carbon_vector_BitAnd, ROMLIB_CARBON_PPC_FRAME, 0x777, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitClr", carbon_vector_BitClr, ROMLIB_CARBON_PPC_FRAME, 0x781, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitNot", carbon_vector_BitNot, ROMLIB_CARBON_PPC_FRAME, 0x7ac, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitOr", carbon_vector_BitOr, ROMLIB_CARBON_PPC_FRAME, 0x5c5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitSet", carbon_vector_BitSet, ROMLIB_CARBON_PPC_FRAME, 0x70a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitShift", carbon_vector_BitShift, ROMLIB_CARBON_PPC_FRAME, 0x593, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitTst", carbon_vector_BitTst, ROMLIB_CARBON_PPC_FRAME, 0x758, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BitXor", carbon_vector_BitXor, ROMLIB_CARBON_PPC_FRAME, 0x762, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"BringToFront", carbon_vector_BringToFront, ROMLIB_CARBON_PPC_FRAME, 0x765, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"Button", carbon_vector_Button, ROMLIB_CARBON_PPC_FRAME, 0x5c4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CautionAlert", carbon_vector_CautionAlert, ROMLIB_CARBON_PPC_FRAME, 0x49d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CharExtra", carbon_vector_CharExtra, ROMLIB_CARBON_PPC_FRAME, 0x6e9, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CharWidth", carbon_vector_CharWidth, ROMLIB_CARBON_PPC_FRAME, 0x56d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CheckUpdate", carbon_vector_CheckUpdate, ROMLIB_CARBON_PPC_FRAME, 0x47b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CopyPalette", carbon_vector_CopyPalette, ROMLIB_CARBON_PPC_FRAME, 0x78f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCIcon", carbon_vector_DisposeCIcon, ROMLIB_CARBON_PPC_FRAME, 0x5a0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControl", carbon_DisposeControl, ROMLIB_CARBON_PPC_FRAME, 0x77e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDialog", carbon_vector_DisposeDialog, ROMLIB_CARBON_PPC_FRAME, 0x6ca, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePalette", carbon_vector_DisposePalette, ROMLIB_CARBON_PPC_FRAME, 0x522, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DragControl", carbon_vector_DragControl, ROMLIB_CARBON_PPC_FRAME, 0x4e2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DragGrayRgn", carbon_vector_DragGrayRgn, ROMLIB_CARBON_PPC_FRAME, 0x5ff, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DragTheRgn", carbon_vector_DragTheRgn, ROMLIB_CARBON_PPC_FRAME, 0x5fa, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Draw1Control", carbon_vector_Draw1Control, ROMLIB_CARBON_PPC_FRAME, 0x591, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawChar", carbon_vector_DrawChar, ROMLIB_CARBON_PPC_FRAME, 0x5ad, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawControls", carbon_vector_DrawControls, ROMLIB_CARBON_PPC_FRAME, 0x6e6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawDialog", carbon_vector_DrawDialog, ROMLIB_CARBON_PPC_FRAME, 0x4d4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawGrowIcon", carbon_vector_DrawGrowIcon, ROMLIB_CARBON_PPC_FRAME, 0x783, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DrawString", carbon_vector_DrawString, ROMLIB_CARBON_PPC_FRAME, 0x702, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DrawText", carbon_vector_DrawText, ROMLIB_CARBON_PPC_FRAME, 0x53a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EndUpdate", carbon_vector_EndUpdate, ROMLIB_CARBON_PPC_FRAME, 0x4d3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"EventAvail", carbon_vector_EventAvail, ROMLIB_CARBON_PPC_FRAME, 0x52e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FindControl", carbon_vector_FindControl, ROMLIB_CARBON_PPC_FRAME, 0x5d0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FlashMenuBar", carbon_vector_FlashMenuBar, ROMLIB_CARBON_PPC_FRAME, 0x4a3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetCIcon", carbon_vector_GetCIcon, ROMLIB_CARBON_PPC_FRAME, 0x650, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogItem", carbon_vector_GetDialogItem, ROMLIB_CARBON_PPC_FRAME, 0x54f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogItemText", carbon_vector_GetDialogItemText, ROMLIB_CARBON_PPC_FRAME, 0x684, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEntryColor", carbon_vector_GetEntryColor, ROMLIB_CARBON_PPC_FRAME, 0x6a4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetEntryUsage", carbon_vector_GetEntryUsage, ROMLIB_CARBON_PPC_FRAME, 0x5e3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFontInfo", carbon_vector_GetFontInfo, ROMLIB_CARBON_PPC_FRAME, 0x5ce, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetIcon", carbon_vector_GetIcon, ROMLIB_CARBON_PPC_FRAME, 0x5c8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetItemIcon", carbon_vector_GetItemIcon, ROMLIB_CARBON_PPC_FRAME, 0x69a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuHandle", carbon_vector_GetMenuHandle, ROMLIB_CARBON_PPC_FRAME, 0x596, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuItemText", carbon_vector_GetMenuItemText, ROMLIB_CARBON_PPC_FRAME, 0x586, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMouse", carbon_vector_GetMouse, ROMLIB_CARBON_PPC_FRAME, 0x57f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetNewControl", carbon_vector_GetNewControl, ROMLIB_CARBON_PPC_FRAME, 0x679, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetNewPalette", carbon_vector_GetNewPalette, ROMLIB_CARBON_PPC_FRAME, 0x58c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetNextEvent", carbon_vector_GetNextEvent, ROMLIB_CARBON_PPC_FRAME, 0x5b1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPalette", carbon_vector_GetPalette, ROMLIB_CARBON_PPC_FRAME, 0x608, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetString", carbon_vector_GetString, ROMLIB_CARBON_PPC_FRAME, 0x72d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWRefCon", carbon_vector_GetWRefCon, ROMLIB_CARBON_PPC_FRAME, 0x67c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWTitle", carbon_vector_GetWTitle, ROMLIB_CARBON_PPC_FRAME, 0x75b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWVariant", carbon_vector_GetWVariant, ROMLIB_CARBON_PPC_FRAME, 0x587, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetWindowPic", carbon_vector_GetWindowPic, ROMLIB_CARBON_PPC_FRAME, 0x4af, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HideControl", carbon_vector_HideControl, ROMLIB_CARBON_PPC_FRAME, 0x4e5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HideWindow", carbon_vector_HideWindow, ROMLIB_CARBON_PPC_FRAME, 0x641, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HiliteControl", carbon_vector_HiliteControl, ROMLIB_CARBON_PPC_FRAME, 0x6c7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HiliteMenu", carbon_vector_HiliteMenu, ROMLIB_CARBON_PPC_FRAME, 0x748, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HiliteWindow", carbon_vector_HiliteWindow, ROMLIB_CARBON_PPC_FRAME, 0x4e6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"IsDialogEvent", carbon_vector_IsDialogEvent, ROMLIB_CARBON_PPC_FRAME, 0x4d8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"KillControls", carbon_vector_KillControls, ROMLIB_CARBON_PPC_FRAME, 0x540, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MenuChoice", carbon_vector_MenuChoice, ROMLIB_CARBON_PPC_FRAME, 0x58e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"MenuKey", carbon_vector_MenuKey, ROMLIB_CARBON_PPC_FRAME, 0x59d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"MenuSelect", carbon_vector_MenuSelect, ROMLIB_CARBON_PPC_FRAME, 0x504, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ModalDialog", carbon_vector_ModalDialog, ROMLIB_CARBON_PPC_FRAME, 0x4e4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"MoveControl", carbon_vector_MoveControl, ROMLIB_CARBON_PPC_FRAME, 0x4dc, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"MoveWindow", carbon_vector_MoveWindow, ROMLIB_CARBON_PPC_FRAME, 0x494, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Munger", carbon_vector_Munger, ROMLIB_CARBON_PPC_FRAME, 0x738, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NSetPalette", carbon_vector_NSetPalette, ROMLIB_CARBON_PPC_FRAME, 0x539, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewControl", carbon_vector_NewControl, ROMLIB_CARBON_PPC_FRAME, 0x610, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewMenu", carbon_vector_NewMenu, ROMLIB_CARBON_PPC_FRAME, 0x553, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewPalette", carbon_vector_NewPalette, ROMLIB_CARBON_PPC_FRAME, 0x6f4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewString", carbon_vector_NewString, ROMLIB_CARBON_PPC_FRAME, 0x501, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NoteAlert", carbon_vector_NoteAlert, ROMLIB_CARBON_PPC_FRAME, 0x5e6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PaintBehind", carbon_vector_PaintBehind, ROMLIB_CARBON_PPC_FRAME, 0x584, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PaintOne", carbon_vector_PaintOne, ROMLIB_CARBON_PPC_FRAME, 0x75f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ParamText", carbon_vector_ParamText, ROMLIB_CARBON_PPC_FRAME, 0x7d3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PinRect", carbon_vector_PinRect, ROMLIB_CARBON_PPC_FRAME, 0x7d0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PlotCIcon", carbon_vector_PlotCIcon, ROMLIB_CARBON_PPC_FRAME, 0x5a2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PlotIcon", carbon_vector_PlotIcon, ROMLIB_CARBON_PPC_FRAME, 0x5b2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PmBackColor", carbon_vector_PmBackColor, ROMLIB_CARBON_PPC_FRAME, 0x551, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PmForeColor", carbon_vector_PmForeColor, ROMLIB_CARBON_PPC_FRAME, 0x488, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PopUpMenuSelect", carbon_vector_PopUpMenuSelect, ROMLIB_CARBON_PPC_FRAME, 0x6a0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SelectWindow", carbon_vector_SelectWindow, ROMLIB_CARBON_PPC_FRAME, 0x7c2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SendBehind", carbon_vector_SendBehind, ROMLIB_CARBON_PPC_FRAME, 0x4d5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogCancelItem", ROMlib_carbon_set_dialog_cancel_item, ROMLIB_CARBON_PPC_FRAME, 0x73d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogTracksCursor", ROMlib_carbon_set_dialog_tracks_cursor, ROMLIB_CARBON_PPC_FRAME, 0x503, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogDefaultItem", ROMlib_carbon_set_dialog_default_item, ROMLIB_CARBON_PPC_FRAME, 0x618, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetModalDialogEventMask", carbon_SetModalDialogEventMask, ROMLIB_CARBON_PPC_FRAME, 0x38f, "MacDialogsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetModalDialogEventMask", carbon_GetModalDialogEventMask, ROMLIB_CARBON_PPC_FRAME, 0x38e, "MacDialogsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogTimeout", carbon_SetDialogTimeout, ROMLIB_CARBON_PPC_FRAME, 0x38c, "MacDialogsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogTimeout", carbon_GetDialogTimeout, ROMLIB_CARBON_PPC_FRAME, 0x38d, "MacDialogsLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetEntryColor", carbon_vector_SetEntryColor, ROMLIB_CARBON_PPC_FRAME, 0x6dc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetEntryUsage", carbon_vector_SetEntryUsage, ROMLIB_CARBON_PPC_FRAME, 0x5aa, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetItemMark", carbon_vector_SetItemMark, ROMLIB_CARBON_PPC_FRAME, 0x6e2, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetString", carbon_vector_SetString, ROMLIB_CARBON_PPC_FRAME, 0x726, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetWRefCon", carbon_vector_SetWRefCon, ROMLIB_CARBON_PPC_FRAME, 0x668, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetWindowPic", carbon_vector_SetWindowPic, ROMLIB_CARBON_PPC_FRAME, 0x52a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ShowControl", carbon_vector_ShowControl, ROMLIB_CARBON_PPC_FRAME, 0x52b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ShowHide", carbon_vector_ShowHide, ROMLIB_CARBON_PPC_FRAME, 0x4e0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ShowWindow", carbon_vector_ShowWindow, ROMLIB_CARBON_PPC_FRAME, 0x633, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SizeControl", carbon_vector_SizeControl, ROMLIB_CARBON_PPC_FRAME, 0x53e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SndDisposeChannel", carbon_vector_SndDisposeChannel, ROMLIB_CARBON_PPC_FRAME, 0x632, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndDoCommand", carbon_vector_SndDoCommand, ROMLIB_CARBON_PPC_FRAME, 0x499, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndDoImmediate", carbon_vector_SndDoImmediate, ROMLIB_CARBON_PPC_FRAME, 0x685, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndNewChannel", carbon_vector_SndNewChannel, ROMLIB_CARBON_PPC_FRAME, 0x75c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SndPlay", carbon_vector_SndPlay, ROMLIB_CARBON_PPC_FRAME, 0x690, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SpaceExtra", carbon_vector_SpaceExtra, ROMLIB_CARBON_PPC_FRAME, 0x6b8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StdText", carbon_vector_StdText, ROMLIB_CARBON_PPC_FRAME, 0x4d7, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"stdtext", carbon_stdtext, ROMLIB_CARBON_PPC_FRAME, 0x680, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SysError", carbon_SysError, ROMLIB_CARBON_PPC_FRAME, 0x648, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StdTxMeas", carbon_vector_StdTxMeas, ROMLIB_CARBON_PPC_FRAME, 0x605, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StillDown", carbon_vector_StillDown, ROMLIB_CARBON_PPC_FRAME, 0x736, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StopAlert", carbon_vector_StopAlert, ROMLIB_CARBON_PPC_FRAME, 0x482, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"StringWidth", carbon_vector_StringWidth, ROMLIB_CARBON_PPC_FRAME, 0x66f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SysBeep", carbon_vector_SysBeep, ROMLIB_CARBON_PPC_FRAME, 0x512, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEAutoView", carbon_vector_TEAutoView, ROMLIB_CARBON_PPC_FRAME, 0x530, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TECalText", carbon_vector_TECalText, ROMLIB_CARBON_PPC_FRAME, 0x744, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TECopy", carbon_vector_TECopy, ROMLIB_CARBON_PPC_FRAME, 0x5f4, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TECut", carbon_vector_TECut, ROMLIB_CARBON_PPC_FRAME, 0x537, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEDelete", carbon_vector_TEDelete, ROMLIB_CARBON_PPC_FRAME, 0x7c3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetOffset", carbon_vector_TEGetOffset, ROMLIB_CARBON_PPC_FRAME, 0x56e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESetClickLoop", carbon_TESetClickLoop, ROMLIB_CARBON_PPC_FRAME, 0x797, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TECustomHook", carbon_TECustomHook, ROMLIB_CARBON_PPC_FRAME, 0x77c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetText", carbon_vector_TEGetText, ROMLIB_CARBON_PPC_FRAME, 0x743, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEInsert", carbon_vector_TEInsert, ROMLIB_CARBON_PPC_FRAME, 0x47f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TENew", carbon_vector_TENew, ROMLIB_CARBON_PPC_FRAME, 0x525, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEPaste", carbon_vector_TEPaste, ROMLIB_CARBON_PPC_FRAME, 0x6c6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEPinScroll", carbon_vector_TEPinScroll, ROMLIB_CARBON_PPC_FRAME, 0x4a0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEScroll", carbon_vector_TEScroll, ROMLIB_CARBON_PPC_FRAME, 0x71d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESelView", carbon_vector_TESelView, ROMLIB_CARBON_PPC_FRAME, 0x682, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESetSelect", carbon_vector_TESetSelect, ROMLIB_CARBON_PPC_FRAME, 0x65e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESetText", carbon_vector_TESetText, ROMLIB_CARBON_PPC_FRAME, 0x57b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEUpdate", carbon_vector_TEUpdate, ROMLIB_CARBON_PPC_FRAME, 0x5c0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TestControl", carbon_vector_TestControl, ROMLIB_CARBON_PPC_FRAME, 0x7df, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextFace", carbon_vector_TextFace, ROMLIB_CARBON_PPC_FRAME, 0x487, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextFont", carbon_vector_TextFont, ROMLIB_CARBON_PPC_FRAME, 0x4cc, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextMode", carbon_vector_TextMode, ROMLIB_CARBON_PPC_FRAME, 0x518, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextSize", carbon_vector_TextSize, ROMLIB_CARBON_PPC_FRAME, 0x589, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TextWidth", carbon_vector_TextWidth, ROMLIB_CARBON_PPC_FRAME, 0x71a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TrackControl", carbon_vector_TrackControl, ROMLIB_CARBON_PPC_FRAME, 0x7b0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackGoAway", carbon_vector_TrackGoAway, ROMLIB_CARBON_PPC_FRAME, 0x5b0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WaitMouseUp", carbon_vector_WaitMouseUp, ROMLIB_CARBON_PPC_FRAME, 0x77d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DirCreate", carbon_file_DirCreate, ROMLIB_CARBON_PPC_FRAME, 0x784, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FSMakeFSSpec", ROMlib_carbon_file_make_spec, ROMLIB_CARBON_PPC_FRAME, 0xa7cec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpMakeFSRef", carbon_fs_FSpMakeFSRef, ROMLIB_CARBON_PPC_FRAME, 0xa7dc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSPathMakeRef", carbon_fs_FSPathMakeRef, ROMLIB_CARBON_PPC_FRAME, 0x32148, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSRefMakePath", carbon_fs_FSRefMakePath, ROMLIB_CARBON_PPC_FRAME, 0x324a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetCatalogInfo", carbon_fs_FSGetCatalogInfo, ROMLIB_CARBON_PPC_FRAME, 0xa7fcc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCompareFSRefs", carbon_fs_FSCompareFSRefs, ROMLIB_CARBON_PPC_FRAME, 0xa85c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSFindFolder", carbon_fs_FSFindFolder, ROMLIB_CARBON_PPC_FRAME, 0x65db0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetVolumeInfo", carbon_fs_FSGetVolumeInfo, ROMLIB_CARBON_PPC_FRAME, 0xa8534, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSSetVolumeInfo", carbon_fs_FSSetVolumeInfo, ROMLIB_CARBON_PPC_FRAME, 0xa8590, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSRefSync", carbon_fs_PBMakeFSRefSync, ROMLIB_CARBON_PPC_FRAME, 0x721, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSRefAsync", carbon_fs_PBMakeFSRefAsync, ROMLIB_CARBON_PPC_FRAME, 0x79e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatalogInfoSync", carbon_fs_PBGetCatalogInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x4d0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatalogInfoAsync", carbon_fs_PBGetCatalogInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x5d8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCompareFSRefsSync", carbon_fs_PBCompareFSRefsSync, ROMLIB_CARBON_PPC_FRAME, 0x761, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCompareFSRefsAsync", carbon_fs_PBCompareFSRefsAsync, ROMLIB_CARBON_PPC_FRAME, 0x7a0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetVolumeInfoSync", carbon_fs_PBGetVolumeInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x5cb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetVolumeInfoAsync", carbon_fs_PBGetVolumeInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x7c9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetVolumeInfoSync", carbon_fs_PBSetVolumeInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x604, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetVolumeInfoAsync", carbon_fs_PBSetVolumeInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x6ee, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FSMakeFSRefUnicode", carbon_fs_FSMakeFSRefUnicode, ROMLIB_CARBON_PPC_FRAME, 0xa7e08, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSCreateFileUnicode", carbon_fs_FSCreateFileUnicode, ROMLIB_CARBON_PPC_FRAME, 0xa7e48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSCreateDirectoryUnicode", carbon_fs_FSCreateDirectoryUnicode, ROMLIB_CARBON_PPC_FRAME, 0xa7e90, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSDeleteObject", carbon_fs_FSDeleteObject, ROMLIB_CARBON_PPC_FRAME, 0xa7ef0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSMoveObject", carbon_fs_FSMoveObject, ROMLIB_CARBON_PPC_FRAME, 0xa7f20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PBExchangeObjectsSync", carbon_fs_PBExchangeObjectsSync, ROMLIB_CARBON_PPC_FRAME, 0x517, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBExchangeObjectsAsync", carbon_fs_PBExchangeObjectsAsync, ROMLIB_CARBON_PPC_FRAME, 0x5ef, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBExchangeFilesSync", carbon_fs_PBExchangeFilesSync, ROMLIB_CARBON_PPC_FRAME, 0x6b6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBExchangeFilesAsync", carbon_fs_PBExchangeFilesAsync, ROMLIB_CARBON_PPC_FRAME, 0x514, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FSExchangeObjects", carbon_fs_FSExchangeObjects, ROMLIB_CARBON_PPC_FRAME, 0xa7f98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpExchangeFiles", carbon_fs_FSpExchangeFiles, ROMLIB_CARBON_PPC_FRAME, 0x31fec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSRenameUnicode", carbon_fs_FSRenameUnicode, ROMLIB_CARBON_PPC_FRAME, 0xa7f58, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSSetCatalogInfo", carbon_fs_FSSetCatalogInfo, ROMLIB_CARBON_PPC_FRAME, 0xa8010, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetDataForkName", carbon_fs_FSGetDataForkName, ROMLIB_CARBON_PPC_FRAME, 0xa7d6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetResourceForkName", carbon_fs_FSGetResourceForkName, ROMLIB_CARBON_PPC_FRAME, 0xa7d7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSOpenFork", carbon_fs_FSOpenFork, ROMLIB_CARBON_PPC_FRAME, 0xa81a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSReadFork", carbon_fs_FSReadFork, ROMLIB_CARBON_PPC_FRAME, 0xa81f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSWriteFork", carbon_fs_FSWriteFork, ROMLIB_CARBON_PPC_FRAME, 0xa8254, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetForkPosition", carbon_fs_FSGetForkPosition, ROMLIB_CARBON_PPC_FRAME, 0xa82b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSSetForkPosition", carbon_fs_FSSetForkPosition, ROMLIB_CARBON_PPC_FRAME, 0xa8300, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetForkSize", carbon_fs_FSGetForkSize, ROMLIB_CARBON_PPC_FRAME, 0xa833c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSSetForkSize", carbon_fs_FSSetForkSize, ROMLIB_CARBON_PPC_FRAME, 0xa838c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSAllocateFork", carbon_fs_FSAllocateFork, ROMLIB_CARBON_PPC_FRAME, 0xa83c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSFlushFork", carbon_fs_FSFlushFork, ROMLIB_CARBON_PPC_FRAME, 0xa8434, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCloseFork", carbon_fs_FSCloseFork, ROMLIB_CARBON_PPC_FRAME, 0xa8464, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSRefUnicodeSync", carbon_fs_PBMakeFSRefUnicodeSync, ROMLIB_CARBON_PPC_FRAME, 0x742, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSRefUnicodeAsync", carbon_fs_PBMakeFSRefUnicodeAsync, ROMLIB_CARBON_PPC_FRAME, 0x73b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateFileUnicodeSync", carbon_fs_PBCreateFileUnicodeSync, ROMLIB_CARBON_PPC_FRAME, 0x669, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateFileUnicodeAsync", carbon_fs_PBCreateFileUnicodeAsync, ROMLIB_CARBON_PPC_FRAME, 0x63a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateDirectoryUnicodeSync", carbon_fs_PBCreateDirectoryUnicodeSync, ROMLIB_CARBON_PPC_FRAME, 0x6ba,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateDirectoryUnicodeAsync", carbon_fs_PBCreateDirectoryUnicodeAsync, ROMLIB_CARBON_PPC_FRAME, 0x74d,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteObjectSync", carbon_fs_PBDeleteObjectSync, ROMLIB_CARBON_PPC_FRAME, 0x77f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteObjectAsync", carbon_fs_PBDeleteObjectAsync, ROMLIB_CARBON_PPC_FRAME, 0x4da, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMoveObjectSync", carbon_fs_PBMoveObjectSync, ROMLIB_CARBON_PPC_FRAME, 0x4c7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMoveObjectAsync", carbon_fs_PBMoveObjectAsync, ROMLIB_CARBON_PPC_FRAME, 0x5fc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBRenameUnicodeSync", carbon_fs_PBRenameUnicodeSync, ROMLIB_CARBON_PPC_FRAME, 0x572, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBRenameUnicodeAsync", carbon_fs_PBRenameUnicodeAsync, ROMLIB_CARBON_PPC_FRAME, 0x753, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetCatalogInfoSync", carbon_fs_PBSetCatalogInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x51d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetCatalogInfoAsync", carbon_fs_PBSetCatalogInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x594, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBOpenForkSync", carbon_fs_PBOpenForkSync, ROMLIB_CARBON_PPC_FRAME, 0x557, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBOpenForkAsync", carbon_fs_PBOpenForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x5f6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBReadForkSync", carbon_fs_PBReadForkSync, ROMLIB_CARBON_PPC_FRAME, 0x5c3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBReadForkAsync", carbon_fs_PBReadForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x5c1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBWriteForkSync", carbon_fs_PBWriteForkSync, ROMLIB_CARBON_PPC_FRAME, 0x6f7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBWriteForkAsync", carbon_fs_PBWriteForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x5b9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkPositionSync", carbon_fs_PBGetForkPositionSync, ROMLIB_CARBON_PPC_FRAME, 0x7b4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkPositionAsync", carbon_fs_PBGetForkPositionAsync, ROMLIB_CARBON_PPC_FRAME, 0x47c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForkPositionSync", carbon_fs_PBSetForkPositionSync, ROMLIB_CARBON_PPC_FRAME, 0x617, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForkPositionAsync", carbon_fs_PBSetForkPositionAsync, ROMLIB_CARBON_PPC_FRAME, 0x4c2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkSizeSync", carbon_fs_PBGetForkSizeSync, ROMLIB_CARBON_PPC_FRAME, 0x699, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkSizeAsync", carbon_fs_PBGetForkSizeAsync, ROMLIB_CARBON_PPC_FRAME, 0x616, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForkSizeSync", carbon_fs_PBSetForkSizeSync, ROMLIB_CARBON_PPC_FRAME, 0x6a7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetForkSizeAsync", carbon_fs_PBSetForkSizeAsync, ROMLIB_CARBON_PPC_FRAME, 0x598, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocateForkSync", carbon_fs_PBAllocateForkSync, ROMLIB_CARBON_PPC_FRAME, 0x5af, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocateForkAsync", carbon_fs_PBAllocateForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x6da, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushForkSync", carbon_fs_PBFlushForkSync, ROMLIB_CARBON_PPC_FRAME, 0x4ca, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushForkAsync", carbon_fs_PBFlushForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x5cc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseForkSync", carbon_fs_PBCloseForkSync, ROMLIB_CARBON_PPC_FRAME, 0x667, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseForkAsync", carbon_fs_PBCloseForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x600, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FSGetForkCBInfo", carbon_fs_FSGetForkCBInfo, ROMLIB_CARBON_PPC_FRAME, 0xa8494, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCreateFork", carbon_fs_FSCreateFork, ROMLIB_CARBON_PPC_FRAME, 0xa85fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSDeleteFork", carbon_fs_FSDeleteFork, ROMLIB_CARBON_PPC_FRAME, 0xa8634, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSIterateForks", carbon_fs_FSIterateForks, ROMLIB_CARBON_PPC_FRAME, 0xa866c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSOpenIterator", carbon_fs_FSOpenIterator, ROMLIB_CARBON_PPC_FRAME, 0xa8048, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCloseIterator", carbon_fs_FSCloseIterator, ROMLIB_CARBON_PPC_FRAME, 0xa8090, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSGetCatalogInfoBulk", carbon_fs_FSGetCatalogInfoBulk, ROMLIB_CARBON_PPC_FRAME, 0xa80c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSCatalogSearch", carbon_fs_FSCatalogSearch, ROMLIB_CARBON_PPC_FRAME, 0xa8130, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddFolderDescriptor", carbon_vector_AddFolderDescriptor, ROMLIB_CARBON_PPC_FRAME, 0xafa4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindFolderInternalExtended", carbon_vector_FindFolderInternalExtended, ROMLIB_CARBON_PPC_FRAME, 0xafe44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindFolderNewInstallerEntryExtended", carbon_vector_FindFolderNewInstallerEntryExtended, ROMLIB_CARBON_PPC_FRAME, 0xafeac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindFolderExtended", ROMlib_carbon_find_folder_extended, ROMLIB_CARBON_PPC_FRAME, 0x65c64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSFindFolderExtended", carbon_fs_FSFindFolderExtended, ROMLIB_CARBON_PPC_FRAME, 0x65d24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetVRefNum", carbon_fs_GetVRefNum, ROMLIB_CARBON_PPC_FRAME, 0x6f5, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FlushVol", carbon_fs_FlushVol, ROMLIB_CARBON_PPC_FRAME, 0x65d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CatMove", carbon_fs_CatMove, ROMLIB_CARBON_PPC_FRAME, 0x6de, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkCBInfoSync", carbon_fs_PBGetForkCBInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x72c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetForkCBInfoAsync", carbon_fs_PBGetForkCBInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x701, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateForkSync", carbon_fs_PBCreateForkSync, ROMLIB_CARBON_PPC_FRAME, 0x49b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateForkAsync", carbon_fs_PBCreateForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x755, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteForkSync", carbon_fs_PBDeleteForkSync, ROMLIB_CARBON_PPC_FRAME, 0x542, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteForkAsync", carbon_fs_PBDeleteForkAsync, ROMLIB_CARBON_PPC_FRAME, 0x7dc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBIterateForksSync", carbon_fs_PBIterateForksSync, ROMLIB_CARBON_PPC_FRAME, 0x578, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBIterateForksAsync", carbon_fs_PBIterateForksAsync, ROMLIB_CARBON_PPC_FRAME, 0x63b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBOpenIteratorSync", carbon_fs_PBOpenIteratorSync, ROMLIB_CARBON_PPC_FRAME, 0x4c3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBOpenIteratorAsync", carbon_fs_PBOpenIteratorAsync, ROMLIB_CARBON_PPC_FRAME, 0x5a8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseIteratorSync", carbon_fs_PBCloseIteratorSync, ROMLIB_CARBON_PPC_FRAME, 0x5dd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseIteratorAsync", carbon_fs_PBCloseIteratorAsync, ROMLIB_CARBON_PPC_FRAME, 0x73e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatalogInfoBulkSync", carbon_fs_PBGetCatalogInfoBulkSync, ROMLIB_CARBON_PPC_FRAME, 0x4cb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatalogInfoBulkAsync", carbon_fs_PBGetCatalogInfoBulkAsync, ROMLIB_CARBON_PPC_FRAME, 0x558, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatalogSearchSync", carbon_fs_PBCatalogSearchSync, ROMLIB_CARBON_PPC_FRAME, 0x72f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatalogSearchAsync", carbon_fs_PBCatalogSearchAsync, ROMLIB_CARBON_PPC_FRAME, 0x7c4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBXGetVolInfoSync", carbon_fs_PBXGetVolInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x76e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBXGetVolInfoAsync", carbon_fs_PBXGetVolInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x516, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocContigSync", carbon_file_PBAllocContigSync, ROMLIB_CARBON_PPC_FRAME, 0x6b1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocContigAsync", carbon_file_PBAllocContigAsync, ROMLIB_CARBON_PPC_FRAME, 0x5d3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBLockRangeSync", carbon_file_PBLockRangeSync, ROMLIB_CARBON_PPC_FRAME, 0x77b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBLockRangeAsync", carbon_file_PBLockRangeAsync, ROMLIB_CARBON_PPC_FRAME, 0x734, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBUnlockRangeSync", carbon_file_PBUnlockRangeSync, ROMLIB_CARBON_PPC_FRAME, 0x4c8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBUnlockRangeAsync", carbon_file_PBUnlockRangeAsync, ROMLIB_CARBON_PPC_FRAME, 0x7c5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FSpCatMove", carbon_file_FSpCatMove, ROMLIB_CARBON_PPC_FRAME, 0xa7c84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpCreate", carbon_file_FSpCreate, ROMLIB_CARBON_PPC_FRAME, 0xa7888, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpDelete", carbon_file_FSpDelete, ROMLIB_CARBON_PPC_FRAME, 0xa79fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpDirCreate", carbon_file_FSpDirCreate, ROMLIB_CARBON_PPC_FRAME, 0xa7944, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpGetFInfo", carbon_file_FSpGetFInfo, ROMLIB_CARBON_PPC_FRAME, 0xa7a48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpOpenDF", carbon_file_FSpOpenDF, ROMLIB_CARBON_PPC_FRAME, 0xa77b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpOpenRF", carbon_file_FSpOpenRF, ROMLIB_CARBON_PPC_FRAME, 0xa781c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpRename", carbon_file_FSpRename, ROMLIB_CARBON_PPC_FRAME, 0xa7c34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpRstFLock", carbon_file_FSpRstFLock, ROMLIB_CARBON_PPC_FRAME, 0xa7be8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpSetFInfo", carbon_file_FSpSetFInfo, ROMLIB_CARBON_PPC_FRAME, 0xa7afc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpSetFLock", carbon_file_FSpSetFLock, ROMLIB_CARBON_PPC_FRAME, 0xa7b9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSClose", carbon_file_FSClose, ROMLIB_CARBON_PPC_FRAME, 0x472, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FSRead", carbon_file_FSRead, ROMLIB_CARBON_PPC_FRAME, 0x6ab, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FSWrite", carbon_file_FSWrite, ROMLIB_CARBON_PPC_FRAME, 0x745, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetEOF", carbon_file_GetEOF, ROMLIB_CARBON_PPC_FRAME, 0x798, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetFPos", carbon_file_GetFPos, ROMLIB_CARBON_PPC_FRAME, 0x528, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HCreate", carbon_file_HCreate, ROMLIB_CARBON_PPC_FRAME, 0x5fb, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HDelete", carbon_file_HDelete, ROMLIB_CARBON_PPC_FRAME, 0x664, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HGetFInfo", carbon_file_HGetFInfo, ROMLIB_CARBON_PPC_FRAME, 0x780, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HGetVol", carbon_file_HGetVol, ROMLIB_CARBON_PPC_FRAME, 0x6e8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HOpen", carbon_file_HOpen, ROMLIB_CARBON_PPC_FRAME, 0x656, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HOpenDF", carbon_file_HOpenDF, ROMLIB_CARBON_PPC_FRAME, 0x670, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HOpenRF", carbon_file_HOpenRF, ROMLIB_CARBON_PPC_FRAME, 0x64f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HRename", carbon_file_HRename, ROMLIB_CARBON_PPC_FRAME, 0x791, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HRstFLock", carbon_file_HRstFLock, ROMLIB_CARBON_PPC_FRAME, 0x5f3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HSetFLock", carbon_file_HSetFLock, ROMLIB_CARBON_PPC_FRAME, 0x7b1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HSetVol", carbon_file_HSetVol, ROMLIB_CARBON_PPC_FRAME, 0x7cb, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Allocate", carbon_file_Allocate, ROMLIB_CARBON_PPC_FRAME, 0x614, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AllocContig", carbon_file_AllocContig, ROMLIB_CARBON_PPC_FRAME, 0x48a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocateAsync", carbon_file_PBAllocateAsync, ROMLIB_CARBON_PPC_FRAME, 0x66c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBAllocateSync", carbon_file_PBAllocateSync, ROMLIB_CARBON_PPC_FRAME, 0x5ee, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatMoveAsync", carbon_file_PBCatMoveAsync, ROMLIB_CARBON_PPC_FRAME, 0x48f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatMoveSync", carbon_file_PBCatMoveSync, ROMLIB_CARBON_PPC_FRAME, 0x5c7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatSearchAsync", carbon_file_PBCatSearchAsync, ROMLIB_CARBON_PPC_FRAME, 0x5d5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCatSearchSync", carbon_file_PBCatSearchSync, ROMLIB_CARBON_PPC_FRAME, 0x790, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseAsync", carbon_file_PBCloseAsync, ROMLIB_CARBON_PPC_FRAME, 0x638, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBCloseSync", carbon_file_PBCloseSync, ROMLIB_CARBON_PPC_FRAME, 0x5e1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateFileIDRefAsync", carbon_file_PBCreateFileIDRefAsync, ROMLIB_CARBON_PPC_FRAME, 0x749, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBCreateFileIDRefSync", carbon_file_PBCreateFileIDRefSync, ROMLIB_CARBON_PPC_FRAME, 0x67e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteFileIDRefAsync", carbon_file_PBDeleteFileIDRefAsync, ROMLIB_CARBON_PPC_FRAME, 0x66a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDeleteFileIDRefSync", carbon_file_PBDeleteFileIDRefSync, ROMLIB_CARBON_PPC_FRAME, 0x627, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBResolveFileIDRefAsync", carbon_file_PBResolveFileIDRefAsync, ROMLIB_CARBON_PPC_FRAME, 0x626, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBResolveFileIDRefSync", carbon_file_PBResolveFileIDRefSync, ROMLIB_CARBON_PPC_FRAME, 0x787, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTAddAPPLAsync", carbon_file_PBDTAddAPPLAsync, ROMLIB_CARBON_PPC_FRAME, 0x5ed, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTAddAPPLSync", carbon_file_PBDTAddAPPLSync, ROMLIB_CARBON_PPC_FRAME, 0x4ef, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTAddIconAsync", carbon_file_PBDTAddIconAsync, ROMLIB_CARBON_PPC_FRAME, 0x5f2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTAddIconSync", carbon_file_PBDTAddIconSync, ROMLIB_CARBON_PPC_FRAME, 0x69b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTCloseDown", carbon_file_PBDTCloseDown, ROMLIB_CARBON_PPC_FRAME, 0x639, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTDeleteAsync", carbon_file_PBDTDeleteAsync, ROMLIB_CARBON_PPC_FRAME, 0x4d1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTDeleteSync", carbon_file_PBDTDeleteSync, ROMLIB_CARBON_PPC_FRAME, 0x4aa, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTFlushAsync", carbon_file_PBDTFlushAsync, ROMLIB_CARBON_PPC_FRAME, 0x5db, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTFlushSync", carbon_file_PBDTFlushSync, ROMLIB_CARBON_PPC_FRAME, 0x547, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetAPPLAsync", carbon_file_PBDTGetAPPLAsync, ROMLIB_CARBON_PPC_FRAME, 0x5f8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetAPPLSync", carbon_file_PBDTGetAPPLSync, ROMLIB_CARBON_PPC_FRAME, 0x4f2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetCommentAsync", carbon_file_PBDTGetCommentAsync, ROMLIB_CARBON_PPC_FRAME, 0x644, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetCommentSync", carbon_file_PBDTGetCommentSync, ROMLIB_CARBON_PPC_FRAME, 0x66b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetIconAsync", carbon_file_PBDTGetIconAsync, ROMLIB_CARBON_PPC_FRAME, 0x5d9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetIconInfoAsync", carbon_file_PBDTGetIconInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x689, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetIconInfoSync", carbon_file_PBDTGetIconInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x766, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetIconSync", carbon_file_PBDTGetIconSync, ROMLIB_CARBON_PPC_FRAME, 0x695, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetInfoAsync", carbon_file_PBDTGetInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x5ab, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetInfoSync", carbon_file_PBDTGetInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x67b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTGetPath", carbon_file_PBDTGetPath, ROMLIB_CARBON_PPC_FRAME, 0x53f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBDTOpenInform", carbon_file_PBDTOpenInform, ROMLIB_CARBON_PPC_FRAME, 0x70e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTRemoveAPPLAsync", carbon_file_PBDTRemoveAPPLAsync, ROMLIB_CARBON_PPC_FRAME, 0x6be, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTRemoveAPPLSync", carbon_file_PBDTRemoveAPPLSync, ROMLIB_CARBON_PPC_FRAME, 0x4b4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTRemoveCommentAsync", carbon_file_PBDTRemoveCommentAsync, ROMLIB_CARBON_PPC_FRAME, 0x7c8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTRemoveCommentSync", carbon_file_PBDTRemoveCommentSync, ROMLIB_CARBON_PPC_FRAME, 0x7a7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTResetAsync", carbon_file_PBDTResetAsync, ROMLIB_CARBON_PPC_FRAME, 0x603, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTResetSync", carbon_file_PBDTResetSync, ROMLIB_CARBON_PPC_FRAME, 0x554, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTSetCommentAsync", carbon_file_PBDTSetCommentAsync, ROMLIB_CARBON_PPC_FRAME, 0x6c2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDTSetCommentSync", carbon_file_PBDTSetCommentSync, ROMLIB_CARBON_PPC_FRAME, 0x6d2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDirCreateAsync", carbon_file_PBDirCreateAsync, ROMLIB_CARBON_PPC_FRAME, 0x6bb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBDirCreateSync", carbon_file_PBDirCreateSync, ROMLIB_CARBON_PPC_FRAME, 0x582, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushFileAsync", carbon_file_PBFlushFileAsync, ROMLIB_CARBON_PPC_FRAME, 0x496, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushFileSync", carbon_file_PBFlushFileSync, ROMLIB_CARBON_PPC_FRAME, 0x642, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushVolAsync", carbon_file_PBFlushVolAsync, ROMLIB_CARBON_PPC_FRAME, 0x4f9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBFlushVolSync", carbon_file_PBFlushVolSync, ROMLIB_CARBON_PPC_FRAME, 0x6eb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBUnmountVol", ROMlib_carbon_PBUnmountVol, ROMLIB_CARBON_PPC_FRAME, 0x60538, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnmountVol", ROMlib_carbon_UnmountVol, ROMLIB_CARBON_PPC_FRAME, 0x60688, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PBWaitIOComplete", ROMlib_carbon_PBWaitIOComplete, ROMLIB_CARBON_PPC_FRAME, 0xa9e24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatInfoAsync", carbon_file_PBGetCatInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x61c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetCatInfoSync", carbon_file_PBGetCatInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x61d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetEOFAsync", carbon_file_PBGetEOFAsync, ROMLIB_CARBON_PPC_FRAME, 0x719, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetEOFSync", carbon_file_PBGetEOFSync, ROMLIB_CARBON_PPC_FRAME, 0x4a1, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBGetFCBInfoAsync", carbon_file_PBGetFCBInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x56f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetFCBInfoSync", carbon_file_PBGetFCBInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x5ba, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetFPosAsync", carbon_file_PBGetFPosAsync, ROMLIB_CARBON_PPC_FRAME, 0x476, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetFPosSync", carbon_file_PBGetFPosSync, ROMLIB_CARBON_PPC_FRAME, 0x5bc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHCreateAsync", carbon_file_PBHCreateAsync, ROMLIB_CARBON_PPC_FRAME, 0x7b9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHCreateSync", carbon_file_PBHCreateSync, ROMLIB_CARBON_PPC_FRAME, 0x661, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHDeleteAsync", carbon_file_PBHDeleteAsync, ROMLIB_CARBON_PPC_FRAME, 0x611, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHDeleteSync", carbon_file_PBHDeleteSync, ROMLIB_CARBON_PPC_FRAME, 0x74a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetFInfoAsync", carbon_file_PBHGetFInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x548, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetFInfoSync", carbon_file_PBHGetFInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x6b0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVInfoAsync", carbon_file_PBHGetVInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x565, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVInfoSync", carbon_file_PBHGetVInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x6a6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVolAsync", carbon_file_PBHGetVolAsync, ROMLIB_CARBON_PPC_FRAME, 0x5bf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVolParmsAsync", carbon_file_PBHGetVolParmsAsync, ROMLIB_CARBON_PPC_FRAME, 0x673, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NMInstall", carbon_vector_NMInstall, ROMLIB_CARBON_PPC_FRAME, 0x498, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"NMRemove", carbon_vector_NMRemove, ROMLIB_CARBON_PPC_FRAME, 0x48d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBGetVolMountInfoSize", carbon_file_PBGetVolMountInfoSize, ROMLIB_CARBON_PPC_FRAME, 0x622, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBGetVolMountInfo", carbon_file_PBGetVolMountInfo, ROMLIB_CARBON_PPC_FRAME, 0x631, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBVolumeMount", carbon_file_PBVolumeMount, ROMLIB_CARBON_PPC_FRAME, 0x6af, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVolParmsSync", carbon_file_PBHGetVolParmsSync, ROMLIB_CARBON_PPC_FRAME, 0x76d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHGetVolSync", carbon_file_PBHGetVolSync, ROMLIB_CARBON_PPC_FRAME, 0x568, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHCopyFileAsync", carbon_file_PBHCopyFileAsync, ROMLIB_CARBON_PPC_FRAME, 0x53b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHCopyFileSync", carbon_file_PBHCopyFileSync, ROMLIB_CARBON_PPC_FRAME, 0x51a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMoveRenameAsync", carbon_file_PBHMoveRenameAsync, ROMLIB_CARBON_PPC_FRAME, 0x5b8, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHMoveRenameSync", carbon_file_PBHMoveRenameSync, ROMLIB_CARBON_PPC_FRAME, 0x7ba, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenAsync", carbon_file_PBHOpenAsync, ROMLIB_CARBON_PPC_FRAME, 0x6db, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenDenyAsync", carbon_file_PBHOpenDenyAsync, ROMLIB_CARBON_PPC_FRAME, 0x6ae, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenDenySync", carbon_file_PBHOpenDenySync, ROMLIB_CARBON_PPC_FRAME, 0x7ca, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenRFDenyAsync", carbon_file_PBHOpenRFDenyAsync, ROMLIB_CARBON_PPC_FRAME, 0x683, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenRFDenySync", carbon_file_PBHOpenRFDenySync, ROMLIB_CARBON_PPC_FRAME, 0x786, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenDFAsync", carbon_file_PBHOpenDFAsync, ROMLIB_CARBON_PPC_FRAME, 0x4fc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenDFSync", carbon_file_PBHOpenDFSync, ROMLIB_CARBON_PPC_FRAME, 0x5ca, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenRFAsync", carbon_file_PBHOpenRFAsync, ROMLIB_CARBON_PPC_FRAME, 0x789, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenRFSync", carbon_file_PBHOpenRFSync, ROMLIB_CARBON_PPC_FRAME, 0x49c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHOpenSync", carbon_file_PBHOpenSync, ROMLIB_CARBON_PPC_FRAME, 0x79d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBHRenameAsync", carbon_file_PBHRenameAsync, ROMLIB_CARBON_PPC_FRAME, 0x645, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHRenameSync", carbon_file_PBHRenameSync, ROMLIB_CARBON_PPC_FRAME, 0x570, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHRstFLockAsync", carbon_file_PBHRstFLockAsync, ROMLIB_CARBON_PPC_FRAME, 0x672, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHRstFLockSync", carbon_file_PBHRstFLockSync, ROMLIB_CARBON_PPC_FRAME, 0x6fc, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetFInfoAsync", carbon_file_PBHSetFInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x576, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetFInfoSync", carbon_file_PBHSetFInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x630, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetFLockAsync", carbon_file_PBHSetFLockAsync, ROMLIB_CARBON_PPC_FRAME, 0x6b9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetFLockSync", carbon_file_PBHSetFLockSync, ROMLIB_CARBON_PPC_FRAME, 0x747, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetVolAsync", carbon_file_PBHSetVolAsync, ROMLIB_CARBON_PPC_FRAME, 0x61b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBHSetVolSync", carbon_file_PBHSetVolSync, ROMLIB_CARBON_PPC_FRAME, 0x559, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSSpecAsync", carbon_file_PBMakeFSSpecAsync, ROMLIB_CARBON_PPC_FRAME, 0x76a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBMakeFSSpecSync", carbon_file_PBMakeFSSpecSync, ROMLIB_CARBON_PPC_FRAME, 0x64e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBReadAsync", carbon_file_PBReadAsync, ROMLIB_CARBON_PPC_FRAME, 0x696, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBReadSync", carbon_file_PBReadSync, ROMLIB_CARBON_PPC_FRAME, 0x55b, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBSetCatInfoAsync", carbon_file_PBSetCatInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x5e2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetCatInfoSync", carbon_file_PBSetCatInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x597, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetEOFAsync", carbon_file_PBSetEOFAsync, ROMLIB_CARBON_PPC_FRAME, 0x75e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetEOFSync", carbon_file_PBSetEOFSync, ROMLIB_CARBON_PPC_FRAME, 0x481, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBSetFPosAsync", carbon_file_PBSetFPosAsync, ROMLIB_CARBON_PPC_FRAME, 0x4f6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetFPosSync", carbon_file_PBSetFPosSync, ROMLIB_CARBON_PPC_FRAME, 0x615, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetVInfoAsync", carbon_file_PBSetVInfoAsync, ROMLIB_CARBON_PPC_FRAME, 0x5a7, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBSetVInfoSync", carbon_file_PBSetVInfoSync, ROMLIB_CARBON_PPC_FRAME, 0x79c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PBWriteAsync", carbon_file_PBWriteAsync, ROMLIB_CARBON_PPC_FRAME, 0x78a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PBWriteSync", carbon_file_PBWriteSync, ROMLIB_CARBON_PPC_FRAME, 0x55f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetEOF", carbon_file_SetEOF, ROMLIB_CARBON_PPC_FRAME, 0x6b3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetFPos", carbon_file_SetFPos, ROMLIB_CARBON_PPC_FRAME, 0x6e0, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RegisterComponent", carbon_component_RegisterComponent, ROMLIB_CARBON_PPC_FRAME, 0x76b, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UnregisterComponent", carbon_component_UnregisterComponent, ROMLIB_CARBON_PPC_FRAME, 0x70d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountComponents", carbon_component_CountComponents, ROMLIB_CARBON_PPC_FRAME, 0x7b6, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FindNextComponent", carbon_component_FindNextComponent, ROMLIB_CARBON_PPC_FRAME, 0x4bf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentInfo", carbon_component_GetComponentInfo, ROMLIB_CARBON_PPC_FRAME, 0x5d2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentTypeModSeed", carbon_component_GetComponentTypeModSeed, ROMLIB_CARBON_PPC_FRAME, 0x6ef,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"OpenComponentResFile", carbon_component_OpenComponentResFile, ROMLIB_CARBON_PPC_FRAME, 0x4b3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CloseComponentResFile", carbon_component_CloseComponentResFile, ROMLIB_CARBON_PPC_FRAME, 0x74c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenAComponentResFile", carbon_component_OpenAComponentResFile, ROMLIB_CARBON_PPC_FRAME, 0x776, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentIconSuite", carbon_component_GetComponentIconSuite, ROMLIB_CARBON_PPC_FRAME, 0x55a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentPublicResource", carbon_component_GetComponentPublicResource, ROMLIB_CARBON_PPC_FRAME, 0x4f7,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentPublicIndString", carbon_component_GetComponentPublicIndString, ROMLIB_CARBON_PPC_FRAME, 0x625,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentResource", carbon_component_GetComponentResource, ROMLIB_CARBON_PPC_FRAME, 0x4ac, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentIndString", carbon_component_GetComponentIndString, ROMLIB_CARBON_PPC_FRAME, 0x577, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentListModSeed", carbon_component_GetComponentListModSeed, ROMLIB_CARBON_PPC_FRAME, 0x74e,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"OpenComponent", carbon_component_OpenComponent, ROMLIB_CARBON_PPC_FRAME, 0x794, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ICStart", carbon_component_ICStart, ROMLIB_CARBON_PPC_FRAME, 0x7d198, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICStop", carbon_component_ICStop, ROMLIB_CARBON_PPC_FRAME, 0x7d2c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetVersion", carbon_component_ICGetVersion, ROMLIB_CARBON_PPC_FRAME, 0x7d348, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetConfigName", carbon_component_ICGetConfigName, ROMLIB_CARBON_PPC_FRAME, 0x7d3e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetSeed", carbon_component_ICGetSeed, ROMLIB_CARBON_PPC_FRAME, 0x7d434, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetPerm", carbon_component_ICGetPerm, ROMLIB_CARBON_PPC_FRAME, 0x7d47c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICBegin", carbon_component_ICBegin, ROMLIB_CARBON_PPC_FRAME, 0x7d4c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetPref", carbon_component_ICGetPref, ROMLIB_CARBON_PPC_FRAME, 0x7d514, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICSetPref", carbon_component_ICSetPref, ROMLIB_CARBON_PPC_FRAME, 0x7d568, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICFindPrefHandle", carbon_component_ICFindPrefHandle, ROMLIB_CARBON_PPC_FRAME, 0x7d5bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetPrefHandle", carbon_component_ICGetPrefHandle, ROMLIB_CARBON_PPC_FRAME, 0x7d60c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICSetPrefHandle", carbon_component_ICSetPrefHandle, ROMLIB_CARBON_PPC_FRAME, 0x7d65c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICCountPref", carbon_component_ICCountPref, ROMLIB_CARBON_PPC_FRAME, 0x7d6ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetIndPref", carbon_component_ICGetIndPref, ROMLIB_CARBON_PPC_FRAME, 0x7d6f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICDeletePref", carbon_component_ICDeletePref, ROMLIB_CARBON_PPC_FRAME, 0x7d740, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICEnd", carbon_component_ICEnd, ROMLIB_CARBON_PPC_FRAME, 0x7d788, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetDefaultPref", carbon_component_ICGetDefaultPref, ROMLIB_CARBON_PPC_FRAME, 0x7d7c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICEditPreferences", carbon_component_ICEditPreferences, ROMLIB_CARBON_PPC_FRAME, 0x7d814, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICLaunchURL", carbon_component_ICLaunchURL, ROMLIB_CARBON_PPC_FRAME, 0x7d85c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICParseURL", carbon_component_ICParseURL, ROMLIB_CARBON_PPC_FRAME, 0x7d8b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICCreateGURLEvent", carbon_component_ICCreateGURLEvent, ROMLIB_CARBON_PPC_FRAME, 0x7d910, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICSendGURLEvent", carbon_component_ICSendGURLEvent, ROMLIB_CARBON_PPC_FRAME, 0x7d960, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICMapFilename", carbon_component_ICMapFilename, ROMLIB_CARBON_PPC_FRAME, 0x7d9a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICMapTypeCreator", carbon_component_ICMapTypeCreator, ROMLIB_CARBON_PPC_FRAME, 0x7d9f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICMapEntriesFilename", carbon_component_ICMapEntriesFilename, ROMLIB_CARBON_PPC_FRAME, 0x7da48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICMapEntriesTypeCreator", carbon_component_ICMapEntriesTypeCreator, ROMLIB_CARBON_PPC_FRAME, 0x7da98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICCountMapEntries", carbon_component_ICCountMapEntries, ROMLIB_CARBON_PPC_FRAME, 0x7daf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetIndMapEntry", carbon_component_ICGetIndMapEntry, ROMLIB_CARBON_PPC_FRAME, 0x7db3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetMapEntry", carbon_component_ICGetMapEntry, ROMLIB_CARBON_PPC_FRAME, 0x7db90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICSetMapEntry", carbon_component_ICSetMapEntry, ROMLIB_CARBON_PPC_FRAME, 0x7dbe0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICDeleteMapEntry", carbon_component_ICDeleteMapEntry, ROMLIB_CARBON_PPC_FRAME, 0x7dc30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAddMapEntry", carbon_component_ICAddMapEntry, ROMLIB_CARBON_PPC_FRAME, 0x7dc7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICGetCurrentProfile", carbon_component_ICGetCurrentProfile, ROMLIB_CARBON_PPC_FRAME, 0x7dcc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICSetCurrentProfile", carbon_component_ICSetCurrentProfile, ROMLIB_CARBON_PPC_FRAME, 0x7dd10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICCountProfiles", carbon_component_ICCountProfiles, ROMLIB_CARBON_PPC_FRAME, 0x7dd58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetIndProfile", carbon_component_ICGetIndProfile, ROMLIB_CARBON_PPC_FRAME, 0x7dda0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICGetProfileName", carbon_component_ICGetProfileName, ROMLIB_CARBON_PPC_FRAME, 0x7ddec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICSetProfileName", carbon_component_ICSetProfileName, ROMLIB_CARBON_PPC_FRAME, 0x7de38, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ICAddProfile", carbon_component_ICAddProfile, ROMLIB_CARBON_PPC_FRAME, 0x7de84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ICDeleteProfile", carbon_component_ICDeleteProfile, ROMLIB_CARBON_PPC_FRAME, 0x7ded0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CloseComponent", carbon_component_CloseComponent, ROMLIB_CARBON_PPC_FRAME, 0x50d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentInstanceError", carbon_component_GetComponentInstanceError, ROMLIB_CARBON_PPC_FRAME, 0x774,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetComponentInstanceError", carbon_component_SetComponentInstanceError, ROMLIB_CARBON_PPC_FRAME, 0x733,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentInstanceStorage", carbon_component_GetComponentInstanceStorage, ROMLIB_CARBON_PPC_FRAME, 0x50e,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetComponentInstanceStorage", carbon_component_SetComponentInstanceStorage, ROMLIB_CARBON_PPC_FRAME, 0x4fe,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentRefcon", carbon_component_GetComponentRefcon, ROMLIB_CARBON_PPC_FRAME, 0x55c, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetComponentRefcon", carbon_component_SetComponentRefcon, ROMLIB_CARBON_PPC_FRAME, 0x6d0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RegisterComponentResource", carbon_component_RegisterComponentResource, ROMLIB_CARBON_PPC_FRAME, 0x769,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountComponentInstances", carbon_component_CountComponentInstances, ROMLIB_CARBON_PPC_FRAME, 0x772,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RegisterComponentResourceFile", carbon_component_RegisterComponentResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x561,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CaptureComponent", carbon_component_CaptureComponent, ROMLIB_CARBON_PPC_FRAME, 0x663, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UncaptureComponent", carbon_component_UncaptureComponent, ROMLIB_CARBON_PPC_FRAME, 0x4f4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDefaultComponent", carbon_component_SetDefaultComponent, ROMLIB_CARBON_PPC_FRAME, 0x6fb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ResolveComponentAlias", carbon_component_ResolveComponentAlias, ROMLIB_CARBON_PPC_FRAME, 0x7a2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenDefaultComponent", carbon_component_OpenDefaultComponent, ROMLIB_CARBON_PPC_FRAME, 0x676, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenAComponent", carbon_component_OpenAComponent, ROMLIB_CARBON_PPC_FRAME, 0x4f0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenADefaultComponent", carbon_component_OpenADefaultComponent, ROMLIB_CARBON_PPC_FRAME, 0x779, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentFunction", carbon_component_CallComponentFunction, ROMLIB_CARBON_PPC_FRAME, 0x546, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentFunctionWithStorage", carbon_component_CallComponentFunctionWithStorage, ROMLIB_CARBON_PPC_FRAME,
     0x68e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentFunctionWithStorageProcInfo", carbon_component_CallComponentFunctionWithStorageProcInfo,
     ROMLIB_CARBON_PPC_FRAME, 0x478, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentDispatch", carbon_component_CallComponentDispatch, ROMLIB_CARBON_PPC_FRAME, 0x7594c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentOpen", carbon_component_CallComponentOpen, ROMLIB_CARBON_PPC_FRAME, 0x47d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentClose", carbon_component_CallComponentClose, ROMLIB_CARBON_PPC_FRAME, 0x6f1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentCanDo", carbon_component_CallComponentCanDo, ROMLIB_CARBON_PPC_FRAME, 0x62e, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentVersion", carbon_component_CallComponentVersion, ROMLIB_CARBON_PPC_FRAME, 0x480, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentRegister", carbon_component_CallComponentRegister, ROMLIB_CARBON_PPC_FRAME, 0x4fb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentTarget", carbon_component_CallComponentTarget, ROMLIB_CARBON_PPC_FRAME, 0x723, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentUnregister", carbon_component_CallComponentUnregister, ROMLIB_CARBON_PPC_FRAME, 0x654,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentGetMPWorkFunction", carbon_component_CallComponentGetMPWorkFunction, ROMLIB_CARBON_PPC_FRAME, 0x5c6,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"CallComponentGetPublicResource", carbon_component_CallComponentGetPublicResource, ROMLIB_CARBON_PPC_FRAME, 0x68d,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ComponentFunctionImplemented", carbon_component_ComponentFunctionImplemented, ROMLIB_CARBON_PPC_FRAME, 0x660,
     "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetComponentVersion", carbon_component_GetComponentVersion, ROMLIB_CARBON_PPC_FRAME, 0x6aa, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ComponentSetTarget", carbon_component_ComponentSetTarget, ROMLIB_CARBON_PPC_FRAME, 0x7b2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DelegateComponentCall", carbon_component_DelegateComponentCall, ROMLIB_CARBON_PPC_FRAME, 0x657, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AEInitializeDesc", carbon_AEInitializeDesc, ROMLIB_CARBON_PPC_FRAME, 0x7229c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Gestalt", carbon_Gestalt, ROMLIB_CARBON_PPC_FRAME, 0x72170, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetGlobalMouse", carbon_GetGlobalMouse, ROMLIB_CARBON_PPC_FRAME, 0x7568c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEGetDoTextHook", carbon_TEGetDoTextHook, ROMLIB_CARBON_PPC_FRAME, 0x66e44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TESetDoTextHook", carbon_TESetDoTextHook, ROMLIB_CARBON_PPC_FRAME, 0x66e4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEGetFindWordHook", carbon_TEGetFindWordHook, ROMLIB_CARBON_PPC_FRAME, 0x66e54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TESetFindWordHook", carbon_TESetFindWordHook, ROMLIB_CARBON_PPC_FRAME, 0x66e5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEGetRecalcHook", carbon_TEGetRecalcHook, ROMLIB_CARBON_PPC_FRAME, 0x66e34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TESetRecalcHook", carbon_TESetRecalcHook, ROMLIB_CARBON_PPC_FRAME, 0x66e3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEGetScrapHandle", carbon_TEGetScrapHandle, ROMLIB_CARBON_PPC_FRAME, 0x66e64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TESetScrapHandle", carbon_TESetScrapHandle, ROMLIB_CARBON_PPC_FRAME, 0x66e6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TEScrapHandle", carbon_TEScrapHandle, ROMLIB_CARBON_PPC_FRAME, 0x62f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetScrapLength", carbon_TEGetScrapLength, ROMLIB_CARBON_PPC_FRAME, 0x531, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TESetScrapLength", carbon_TESetScrapLength, ROMLIB_CARBON_PPC_FRAME, 0x4b5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"PtrToHand", carbon_PtrToHand, ROMLIB_CARBON_PPC_FRAME, 0x66d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"HandToHand", carbon_HandToHand, ROMLIB_CARBON_PPC_FRAME, 0x6c3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PurgeSpace", carbon_PurgeSpace, ROMLIB_CARBON_PPC_FRAME, 0x711, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"Microseconds", carbon_Microseconds, ROMLIB_CARBON_PPC_FRAME, 0x713, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UpTime", carbon_UpTime, ROMLIB_CARBON_PPC_FRAME, 0x64a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AbsoluteToNanoseconds", carbon_AbsoluteToNanoseconds, ROMLIB_CARBON_PPC_FRAME, 0x562, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NanosecondsToAbsolute", carbon_NanosecondsToAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x4d2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AbsoluteToDuration", carbon_AbsoluteToDuration, ROMLIB_CARBON_PPC_FRAME, 0x72a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NanosecondsToDuration", carbon_NanosecondsToDuration, ROMLIB_CARBON_PPC_FRAME, 0x5a9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DurationToAbsolute", carbon_DurationToAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x6ec, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DurationToNanoseconds", carbon_DurationToNanoseconds, ROMLIB_CARBON_PPC_FRAME, 0x6a3, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddAbsoluteToAbsolute", carbon_AddAbsoluteToAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x746, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SubAbsoluteFromAbsolute", carbon_SubAbsoluteFromAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x796, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AbsoluteDeltaToDuration", carbon_AbsoluteDeltaToDuration, ROMLIB_CARBON_PPC_FRAME, 0x59a, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AbsoluteDeltaToNanoseconds", carbon_AbsoluteDeltaToNanoseconds, ROMLIB_CARBON_PPC_FRAME, 0x78d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddDurationToAbsolute", carbon_AddDurationToAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x4df, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SubDurationFromAbsolute", carbon_SubDurationFromAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x4c5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"AddNanosecondsToAbsolute", carbon_AddNanosecondsToAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x7d2, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SubNanosecondsFromAbsolute", carbon_SubNanosecondsFromAbsolute, ROMLIB_CARBON_PPC_FRAME, 0x74f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CalcCMask", carbon_vector_CalcCMask, ROMLIB_CARBON_PPC_FRAME, 0xad244, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SeedCFill", carbon_vector_SeedCFill, ROMLIB_CARBON_PPC_FRAME, 0xad1e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SeedFill", carbon_vector_SeedFill, ROMLIB_CARBON_PPC_FRAME, 0xac4ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyDeepMask", carbon_vector_CopyDeepMask, ROMLIB_CARBON_PPC_FRAME, 0xada54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PtToAngle", carbon_vector_PtToAngle, ROMLIB_CARBON_PPC_FRAME, 0x49a, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LoadScrap", carbon_vector_LoadScrap, ROMLIB_CARBON_PPC_FRAME, 0x57e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UnloadScrap", carbon_vector_UnloadScrap, ROMLIB_CARBON_PPC_FRAME, 0x7c6, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"FindDialogItem", carbon_vector_FindDialogItem, ROMLIB_CARBON_PPC_FRAME, 0x7cf, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"HideDialogItem", carbon_vector_HideDialogItem, ROMLIB_CARBON_PPC_FRAME, 0x767, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ShowDialogItem", carbon_vector_ShowDialogItem, ROMLIB_CARBON_PPC_FRAME, 0x716, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SelectDialogItemText", carbon_vector_SelectDialogItemText, ROMLIB_CARBON_PPC_FRAME, 0x6ad, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogItem", carbon_vector_SetDialogItem, ROMLIB_CARBON_PPC_FRAME, 0x580, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogItemText", carbon_vector_SetDialogItemText, ROMLIB_CARBON_PPC_FRAME, 0x7c1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UpdateDialog", carbon_vector_UpdateDialog, ROMLIB_CARBON_PPC_FRAME, 0x4b0, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPtrSize", carbon_vector_GetPtrSize, ROMLIB_CARBON_PPC_FRAME, 0x521, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DateToSeconds", carbon_DateToSeconds, ROMLIB_CARBON_PPC_FRAME, 0x659, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SecondsToDate", carbon_SecondsToDate, ROMLIB_CARBON_PPC_FRAME, 0x640, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetTime", carbon_GetTime, ROMLIB_CARBON_PPC_FRAME, 0x495, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TESetAlignment", carbon_vector_TESetAlignment, ROMLIB_CARBON_PPC_FRAME, 0x4a9, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TETextBox", carbon_vector_TETextBox, ROMLIB_CARBON_PPC_FRAME, 0x49e, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEStyleNew", carbon_vector_TEStyleNew, ROMLIB_CARBON_PPC_FRAME, 0x73f, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"DeleteMCEntries", carbon_vector_DeleteMCEntries, ROMLIB_CARBON_PPC_FRAME, 0x4ae, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMCInfo", carbon_vector_DisposeMCInfo, ROMLIB_CARBON_PPC_FRAME, 0x722, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPalette", carbon_vector_SetPalette, ROMLIB_CARBON_PPC_FRAME, 0x5ec, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"LGetCellDataLocation", carbon_vector_LGetCellDataLocation, ROMLIB_CARBON_PPC_FRAME, 0x4ff, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WideAdd", carbon_fixmath_WideAdd, ROMLIB_CARBON_PPC_FRAME, 0x750, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WideBitShift", carbon_fixmath_WideBitShift, ROMLIB_CARBON_PPC_FRAME, 0x7a5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WideCompare", carbon_fixmath_WideCompare, ROMLIB_CARBON_PPC_FRAME, 0x492, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WideDivide", carbon_fixmath_WideDivide, ROMLIB_CARBON_PPC_FRAME, 0x729, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WideMultiply", carbon_fixmath_WideMultiply, ROMLIB_CARBON_PPC_FRAME, 0x52d, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WideNegate", carbon_fixmath_WideNegate, ROMLIB_CARBON_PPC_FRAME, 0x560, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WideShift", carbon_fixmath_WideShift, ROMLIB_CARBON_PPC_FRAME, 0x7cd, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"WideSquareRoot", carbon_fixmath_WideSquareRoot, ROMLIB_CARBON_PPC_FRAME, 0x7d4, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WideSubtract", carbon_fixmath_WideSubtract, ROMLIB_CARBON_PPC_FRAME, 0x4a5, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WideWideDivide", carbon_fixmath_WideWideDivide, ROMLIB_CARBON_PPC_FRAME, 0x778, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LongDoubleToSInt64", carbon_math_wide_LongDoubleToSInt64, ROMLIB_CARBON_PPC_FRAME, 0xbd9, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"LongDoubleToUInt64", carbon_math_wide_LongDoubleToUInt64, ROMLIB_CARBON_PPC_FRAME, 0xbda, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S32Set", carbon_math_wide_S32Set, ROMLIB_CARBON_PPC_FRAME, 0xbc8, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Absolute", carbon_math_wide_S64Absolute, ROMLIB_CARBON_PPC_FRAME, 0xbd3, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Add", carbon_math_wide_S64Add, ROMLIB_CARBON_PPC_FRAME, 0xbb3, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64And", carbon_math_wide_S64And, ROMLIB_CARBON_PPC_FRAME, 0xbd5, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64BitwiseAnd", carbon_math_wide_S64BitwiseAnd, ROMLIB_CARBON_PPC_FRAME, 0xbc9, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64BitwiseEor", carbon_math_wide_S64BitwiseEor, ROMLIB_CARBON_PPC_FRAME, 0xbcd, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64BitwiseNot", carbon_math_wide_S64BitwiseNot, ROMLIB_CARBON_PPC_FRAME, 0xbbb, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64BitwiseOr", carbon_math_wide_S64BitwiseOr, ROMLIB_CARBON_PPC_FRAME, 0xbbd, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64Compare", carbon_math_wide_S64Compare, ROMLIB_CARBON_PPC_FRAME, 0xbbf, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Divide", carbon_math_wide_S64Divide, ROMLIB_CARBON_PPC_FRAME, 0xbc5, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Eor", carbon_math_wide_S64Eor, ROMLIB_CARBON_PPC_FRAME, 0xbb8, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Max", carbon_math_wide_S64Max, ROMLIB_CARBON_PPC_FRAME, 0xbc2, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Min", carbon_math_wide_S64Min, ROMLIB_CARBON_PPC_FRAME, 0xbcf, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Multiply", carbon_math_wide_S64Multiply, ROMLIB_CARBON_PPC_FRAME, 0xbd0, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Negate", carbon_math_wide_S64Negate, ROMLIB_CARBON_PPC_FRAME, 0xbce, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Not", carbon_math_wide_S64Not, ROMLIB_CARBON_PPC_FRAME, 0xbca, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Or", carbon_math_wide_S64Or, ROMLIB_CARBON_PPC_FRAME, 0xbc4, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64Set", carbon_math_wide_S64Set, ROMLIB_CARBON_PPC_FRAME, 0xbae, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64SetU", carbon_math_wide_S64SetU, ROMLIB_CARBON_PPC_FRAME, 0xbd4, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"S64ShiftLeft", carbon_math_wide_S64ShiftLeft, ROMLIB_CARBON_PPC_FRAME, 0xbb2, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64ShiftRight", carbon_math_wide_S64ShiftRight, ROMLIB_CARBON_PPC_FRAME, 0xbb4, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"S64Subtract", carbon_math_wide_S64Subtract, ROMLIB_CARBON_PPC_FRAME, 0xbc1, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"SInt64ToLongDouble", carbon_math_wide_SInt64ToLongDouble, ROMLIB_CARBON_PPC_FRAME, 0xbd2, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SInt64ToUInt64", carbon_math_wide_SInt64ToUInt64, ROMLIB_CARBON_PPC_FRAME, 0xbb6, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U32SetU", carbon_math_wide_U32SetU, ROMLIB_CARBON_PPC_FRAME, 0xbdb, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Add", carbon_math_wide_U64Add, ROMLIB_CARBON_PPC_FRAME, 0xbb1, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64And", carbon_math_wide_U64And, ROMLIB_CARBON_PPC_FRAME, 0xbd8, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64BitwiseAnd", carbon_math_wide_U64BitwiseAnd, ROMLIB_CARBON_PPC_FRAME, 0xbcc, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64BitwiseEor", carbon_math_wide_U64BitwiseEor, ROMLIB_CARBON_PPC_FRAME, 0xbc7, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64BitwiseNot", carbon_math_wide_U64BitwiseNot, ROMLIB_CARBON_PPC_FRAME, 0xbba, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64BitwiseOr", carbon_math_wide_U64BitwiseOr, ROMLIB_CARBON_PPC_FRAME, 0xbbc, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64Compare", carbon_math_wide_U64Compare, ROMLIB_CARBON_PPC_FRAME, 0xbc0, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Divide", carbon_math_wide_U64Divide, ROMLIB_CARBON_PPC_FRAME, 0xbc6, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Eor", carbon_math_wide_U64Eor, ROMLIB_CARBON_PPC_FRAME, 0xbb9, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Max", carbon_math_wide_U64Max, ROMLIB_CARBON_PPC_FRAME, 0xbc3, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Multiply", carbon_math_wide_U64Multiply, ROMLIB_CARBON_PPC_FRAME, 0xbd1, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Not", carbon_math_wide_U64Not, ROMLIB_CARBON_PPC_FRAME, 0xbcb, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Or", carbon_math_wide_U64Or, ROMLIB_CARBON_PPC_FRAME, 0xbd6, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64Set", carbon_math_wide_U64Set, ROMLIB_CARBON_PPC_FRAME, 0xbaf, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64SetU", carbon_math_wide_U64SetU, ROMLIB_CARBON_PPC_FRAME, 0xbd7, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"U64ShiftLeft", carbon_math_wide_U64ShiftLeft, ROMLIB_CARBON_PPC_FRAME, 0xbb0, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64ShiftRight", carbon_math_wide_U64ShiftRight, ROMLIB_CARBON_PPC_FRAME, 0xbb5, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"U64Subtract", carbon_math_wide_U64Subtract, ROMLIB_CARBON_PPC_FRAME, 0xbbe, "Math64Lib", ROMLIB_CARBON_PPC_ONLY},
    {"UInt64ToLongDouble", carbon_math_wide_UInt64ToLongDouble, ROMLIB_CARBON_PPC_FRAME, 0xbad, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"UInt64ToSInt64", carbon_math_wide_UInt64ToSInt64, ROMLIB_CARBON_PPC_FRAME, 0xbb7, "Math64Lib",
     ROMLIB_CARBON_PPC_ONLY},
    {"acosl", carbon_math_entry_acosl, ROMLIB_CARBON_PPC_FRAME, 0x8a6, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"asinl", carbon_math_entry_asinl, ROMLIB_CARBON_PPC_FRAME, 0x852, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atanl", carbon_math_entry_atanl, ROMLIB_CARBON_PPC_FRAME, 0x8a2, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"cosl", carbon_math_entry_cosl, ROMLIB_CARBON_PPC_FRAME, 0x89f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"exp2l", carbon_math_entry_exp2l, ROMLIB_CARBON_PPC_FRAME, 0x8ad, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"expl", carbon_math_entry_expl, ROMLIB_CARBON_PPC_FRAME, 0x82c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"expm1l", carbon_math_entry_expm1l, ROMLIB_CARBON_PPC_FRAME, 0x89a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log10l", carbon_math_entry_log10l, ROMLIB_CARBON_PPC_FRAME, 0x870, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log1pl", carbon_math_entry_log1pl, ROMLIB_CARBON_PPC_FRAME, 0x832, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log2l", carbon_math_entry_log2l, ROMLIB_CARBON_PPC_FRAME, 0x8af, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"logbl", carbon_math_entry_logbl, ROMLIB_CARBON_PPC_FRAME, 0x84f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"logl", carbon_math_entry_logl, ROMLIB_CARBON_PPC_FRAME, 0x874, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sinl", carbon_math_entry_sinl, ROMLIB_CARBON_PPC_FRAME, 0x84b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"tanl", carbon_math_entry_tanl, ROMLIB_CARBON_PPC_FRAME, 0x8a4, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atan2l", carbon_math_entry_atan2l, ROMLIB_CARBON_PPC_FRAME, 0x854, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"hypotl", carbon_math_entry_hypotl, ROMLIB_CARBON_PPC_FRAME, 0x887, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"powl", carbon_math_entry_powl, ROMLIB_CARBON_PPC_FRAME, 0x853, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"acoshl", carbon_math_entry_acoshl, ROMLIB_CARBON_PPC_FRAME, 0x877, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"asinhl", carbon_math_entry_asinhl, ROMLIB_CARBON_PPC_FRAME, 0x87d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atanhl", carbon_math_entry_atanhl, ROMLIB_CARBON_PPC_FRAME, 0x881, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"coshl", carbon_math_entry_coshl, ROMLIB_CARBON_PPC_FRAME, 0x898, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"erfl", carbon_math_entry_erfl, ROMLIB_CARBON_PPC_FRAME, 0x84d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"erfcl", carbon_math_entry_erfcl, ROMLIB_CARBON_PPC_FRAME, 0x8a5, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"lgammal", carbon_math_entry_lgammal, ROMLIB_CARBON_PPC_FRAME, 0x87f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sinhl", carbon_math_entry_sinhl, ROMLIB_CARBON_PPC_FRAME, 0x895, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"tanhl", carbon_math_entry_tanhl, ROMLIB_CARBON_PPC_FRAME, 0x86e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"gammal", carbon_math_entry_gammal, ROMLIB_CARBON_PPC_FRAME, 0x883, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fdiml", carbon_math_entry_fdiml, ROMLIB_CARBON_PPC_FRAME, 0x863, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fmaxl", carbon_math_entry_fmaxl, ROMLIB_CARBON_PPC_FRAME, 0x837, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fminl", carbon_math_entry_fminl, ROMLIB_CARBON_PPC_FRAME, 0x8ab, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"remainderl", carbon_math_entry_remainderl, ROMLIB_CARBON_PPC_FRAME, 0x8bb, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"remquol", carbon_math_entry_remquol, ROMLIB_CARBON_PPC_FRAME, 0x8b7, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"modff", carbon_math_entry_modff, ROMLIB_CARBON_PPC_FRAME, 0x896, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nextafterf", carbon_math_entry_nextafterf, ROMLIB_CARBON_PPC_FRAME, 0x875, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"randomx", carbon_math_entry_randomx, ROMLIB_CARBON_PPC_FRAME, 0x87a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"feclearexcept", carbon_math_entry_feclearexcept, ROMLIB_CARBON_PPC_FRAME, 0x891, "MathLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"fegetexcept", carbon_math_entry_fegetexcept, ROMLIB_CARBON_PPC_FRAME, 0x83b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fesetexcept", carbon_math_entry_fesetexcept, ROMLIB_CARBON_PPC_FRAME, 0x841, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"feraiseexcept", carbon_math_entry_feraiseexcept, ROMLIB_CARBON_PPC_FRAME, 0x866, "MathLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"feupdateenv", carbon_math_entry_feupdateenv, ROMLIB_CARBON_PPC_FRAME, 0x830, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"floorl", carbon_math_entry_floorl, ROMLIB_CARBON_PPC_FRAME, 0x872, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"ceill", carbon_math_entry_ceill, ROMLIB_CARBON_PPC_FRAME, 0x867, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"truncl", carbon_math_entry_truncl, ROMLIB_CARBON_PPC_FRAME, 0x88d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"roundl", carbon_math_entry_roundl, ROMLIB_CARBON_PPC_FRAME, 0x84e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"rintl", carbon_math_entry_rintl, ROMLIB_CARBON_PPC_FRAME, 0x838, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nearbyintl", carbon_math_entry_nearbyintl, ROMLIB_CARBON_PPC_FRAME, 0x8b0, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sqrtl", carbon_math_entry_sqrtl, ROMLIB_CARBON_PPC_FRAME, 0x890, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"scalbl", carbon_math_entry_scalbl, ROMLIB_CARBON_PPC_FRAME, 0x84c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"modfl", carbon_math_entry_modfl, ROMLIB_CARBON_PPC_FRAME, 0x83a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"relationl", carbon_math_entry_relationl, ROMLIB_CARBON_PPC_FRAME, 0x8b2, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"rinttol", carbon_math_entry_rinttol, ROMLIB_CARBON_PPC_FRAME, 0x882, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"roundtol", carbon_math_entry_roundtol, ROMLIB_CARBON_PPC_FRAME, 0x8b3, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"rinttoll", carbon_math_entry_rinttoll, ROMLIB_CARBON_PPC_FRAME, 0x8b1, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"roundtoll", carbon_math_entry_roundtoll, ROMLIB_CARBON_PPC_FRAME, 0x85a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"x80tod", carbon_math_entry_x80tod, ROMLIB_CARBON_PPC_FRAME, 0x8a1, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dtox80", carbon_math_entry_dtox80, ROMLIB_CARBON_PPC_FRAME, 0x879, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"x80told", carbon_math_entry_x80told, ROMLIB_CARBON_PPC_FRAME, 0x885, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"ldtox80", carbon_math_entry_ldtox80, ROMLIB_CARBON_PPC_FRAME, 0x876, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"compound", carbon_math_entry_compound, ROMLIB_CARBON_PPC_FRAME, 0x88f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"annuity", carbon_math_entry_annuity, ROMLIB_CARBON_PPC_FRAME, 0x840, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"acos", carbon_math_entry_acos, ROMLIB_CARBON_PPC_FRAME, 0x88e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"acosh", carbon_math_entry_acosh, ROMLIB_CARBON_PPC_FRAME, 0x878, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"asin", carbon_math_entry_asin, ROMLIB_CARBON_PPC_FRAME, 0x8bc, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"asinh", carbon_math_entry_asinh, ROMLIB_CARBON_PPC_FRAME, 0x836, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atan", carbon_math_entry_atan, ROMLIB_CARBON_PPC_FRAME, 0x845, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atanh", carbon_math_entry_atanh, ROMLIB_CARBON_PPC_FRAME, 0x86d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"ceil", carbon_math_entry_ceil, ROMLIB_CARBON_PPC_FRAME, 0x833, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"cos", carbon_math_entry_cos, ROMLIB_CARBON_PPC_FRAME, 0x847, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"cosh", carbon_math_entry_cosh, ROMLIB_CARBON_PPC_FRAME, 0x86f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"erf", carbon_math_entry_erf, ROMLIB_CARBON_PPC_FRAME, 0x85c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"erfc", carbon_math_entry_erfc, ROMLIB_CARBON_PPC_FRAME, 0x88c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"exp", carbon_math_entry_exp, ROMLIB_CARBON_PPC_FRAME, 0x859, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"exp2", carbon_math_entry_exp2, ROMLIB_CARBON_PPC_FRAME, 0x89b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"expm1", carbon_math_entry_expm1, ROMLIB_CARBON_PPC_FRAME, 0x831, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"floor", carbon_math_entry_floor, ROMLIB_CARBON_PPC_FRAME, 0x839, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"lgamma", carbon_math_entry_lgamma, ROMLIB_CARBON_PPC_FRAME, 0x86b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log", carbon_math_entry_log, ROMLIB_CARBON_PPC_FRAME, 0x873, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log10", carbon_math_entry_log10, ROMLIB_CARBON_PPC_FRAME, 0x834, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log1p", carbon_math_entry_log1p, ROMLIB_CARBON_PPC_FRAME, 0x858, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"log2", carbon_math_entry_log2, ROMLIB_CARBON_PPC_FRAME, 0x83d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"logb", carbon_math_entry_logb, ROMLIB_CARBON_PPC_FRAME, 0x85f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nearbyint", carbon_math_entry_nearbyint, ROMLIB_CARBON_PPC_FRAME, 0x83c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"rint", carbon_math_entry_rint, ROMLIB_CARBON_PPC_FRAME, 0x856, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"round", carbon_math_entry_round, ROMLIB_CARBON_PPC_FRAME, 0x862, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sin", carbon_math_entry_sin, ROMLIB_CARBON_PPC_FRAME, 0x860, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sinh", carbon_math_entry_sinh, ROMLIB_CARBON_PPC_FRAME, 0x82d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"sqrt", carbon_math_entry_sqrt, ROMLIB_CARBON_PPC_FRAME, 0x82b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"tan", carbon_math_entry_tan, ROMLIB_CARBON_PPC_FRAME, 0x894, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"tanh", carbon_math_entry_tanh, ROMLIB_CARBON_PPC_FRAME, 0x87c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"trunc", carbon_math_entry_trunc, ROMLIB_CARBON_PPC_FRAME, 0x82a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"gamma", carbon_math_entry_gamma, ROMLIB_CARBON_PPC_FRAME, 0x829, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"atan2", carbon_math_entry_atan2, ROMLIB_CARBON_PPC_FRAME, 0x861, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fdim", carbon_math_entry_fdim, ROMLIB_CARBON_PPC_FRAME, 0x8b5, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fmax", carbon_math_entry_fmax, ROMLIB_CARBON_PPC_FRAME, 0x8ac, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fmin", carbon_math_entry_fmin, ROMLIB_CARBON_PPC_FRAME, 0x892, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fmod", carbon_math_entry_fmod, ROMLIB_CARBON_PPC_FRAME, 0x8aa, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"hypot", carbon_math_entry_hypot, ROMLIB_CARBON_PPC_FRAME, 0x82e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"pow", carbon_math_entry_pow, ROMLIB_CARBON_PPC_FRAME, 0x8ba, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"remainder", carbon_math_entry_remainder, ROMLIB_CARBON_PPC_FRAME, 0x87e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nextafterd", carbon_math_entry_nextafterd, ROMLIB_CARBON_PPC_FRAME, 0x899, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nextafterl", carbon_math_entry_nextafterl, ROMLIB_CARBON_PPC_FRAME, 0x842, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__fpclassify", carbon_math_entry___fpclassify, ROMLIB_CARBON_PPC_FRAME, 0x864, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__fpclassifyd", carbon_math_entry___fpclassifyd, ROMLIB_CARBON_PPC_FRAME, 0x87b, "MathLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"__fpclassifyf", carbon_math_entry___fpclassifyf, ROMLIB_CARBON_PPC_FRAME, 0x897, "MathLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"__isfinite", carbon_math_entry___isfinite, ROMLIB_CARBON_PPC_FRAME, 0x8a9, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isfinited", carbon_math_entry___isfinited, ROMLIB_CARBON_PPC_FRAME, 0x871, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isfinitef", carbon_math_entry___isfinitef, ROMLIB_CARBON_PPC_FRAME, 0x884, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnan", carbon_math_entry___isnan, ROMLIB_CARBON_PPC_FRAME, 0x8b9, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnand", carbon_math_entry___isnand, ROMLIB_CARBON_PPC_FRAME, 0x8ae, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnanf", carbon_math_entry___isnanf, ROMLIB_CARBON_PPC_FRAME, 0x8b8, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnormal", carbon_math_entry___isnormal, ROMLIB_CARBON_PPC_FRAME, 0x857, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnormald", carbon_math_entry___isnormald, ROMLIB_CARBON_PPC_FRAME, 0x869, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__isnormalf", carbon_math_entry___isnormalf, ROMLIB_CARBON_PPC_FRAME, 0x886, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__signbit", carbon_math_entry___signbit, ROMLIB_CARBON_PPC_FRAME, 0x88a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__signbitd", carbon_math_entry___signbitd, ROMLIB_CARBON_PPC_FRAME, 0x865, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__signbitf", carbon_math_entry___signbitf, ROMLIB_CARBON_PPC_FRAME, 0x850, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fabs", carbon_math_entry_fabs, ROMLIB_CARBON_PPC_FRAME, 0x848, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fabsl", carbon_math_entry_fabsl, ROMLIB_CARBON_PPC_FRAME, 0x89d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"copysign", carbon_math_entry_copysign, ROMLIB_CARBON_PPC_FRAME, 0x86c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"copysignl", carbon_math_entry_copysignl, ROMLIB_CARBON_PPC_FRAME, 0x88b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"__inf", carbon_math_entry___inf, ROMLIB_CARBON_PPC_FRAME, 0x85e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"relation", carbon_math_entry_relation, ROMLIB_CARBON_PPC_FRAME, 0x83e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"frexp", carbon_math_entry_frexp, ROMLIB_CARBON_PPC_FRAME, 0x888, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"ldexp", carbon_math_entry_ldexp, ROMLIB_CARBON_PPC_FRAME, 0x893, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"scalb", carbon_math_entry_scalb, ROMLIB_CARBON_PPC_FRAME, 0x85d, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"modf", carbon_math_entry_modf, ROMLIB_CARBON_PPC_FRAME, 0x8a7, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"remquo", carbon_math_entry_remquo, ROMLIB_CARBON_PPC_FRAME, 0x889, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fegetround", carbon_math_entry_fegetround, ROMLIB_CARBON_PPC_FRAME, 0x844, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fesetround", carbon_math_entry_fesetround, ROMLIB_CARBON_PPC_FRAME, 0x849, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fegetenv", carbon_math_entry_fegetenv, ROMLIB_CARBON_PPC_FRAME, 0x86a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fesetenv", carbon_math_entry_fesetenv, ROMLIB_CARBON_PPC_FRAME, 0x82f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"feholdexcept", carbon_math_entry_feholdexcept, ROMLIB_CARBON_PPC_FRAME, 0x8b6, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"fetestexcept", carbon_math_entry_fetestexcept, ROMLIB_CARBON_PPC_FRAME, 0x85b, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"frexpl", ROMlib_carbon_math_dd_frexp, ROMLIB_CARBON_PPC_FRAME, 0x8b4, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"ldexpl", carbon_math_entry_ldexpl, ROMLIB_CARBON_PPC_FRAME, 0x8a3, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2f", carbon_math_entry_dec2f, ROMLIB_CARBON_PPC_FRAME, 0x868, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2numl", carbon_math_entry_dec2numl, ROMLIB_CARBON_PPC_FRAME, 0x843, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"num2decl", carbon_math_entry_num2decl, ROMLIB_CARBON_PPC_FRAME, 0x84a, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"num2dec", carbon_math_entry_num2dec, ROMLIB_CARBON_PPC_FRAME, 0x89c, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2str", carbon_math_entry_dec2str, ROMLIB_CARBON_PPC_FRAME, 0x846, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"str2dec", carbon_math_entry_str2dec, ROMLIB_CARBON_PPC_FRAME, 0x851, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2num", carbon_math_entry_dec2num, ROMLIB_CARBON_PPC_FRAME, 0x8a0, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2s", carbon_math_entry_dec2s, ROMLIB_CARBON_PPC_FRAME, 0x89e, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"dec2l", carbon_math_entry_dec2l, ROMLIB_CARBON_PPC_FRAME, 0x83f, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nan", carbon_math_entry_nan, ROMLIB_CARBON_PPC_FRAME, 0x855, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nanf", carbon_math_entry_nan, ROMLIB_CARBON_PPC_FRAME, 0x880, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"nanl", carbon_math_entry_nanl, ROMLIB_CARBON_PPC_FRAME, 0x828, "MathLib", ROMLIB_CARBON_PPC_ONLY},
    {"IsOutline", carbon_vector_IsOutline, ROMLIB_CARBON_PPC_FRAME, 0xa8a94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PtInRgn", carbon_vector_PtInRgn, ROMLIB_CARBON_PPC_FRAME, 0xacc80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdLine", carbon_vector_StdLine, ROMLIB_CARBON_PPC_FRAME, 0xaccc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMaskTable", carbon_vector_GetMaskTable, ROMLIB_CARBON_PPC_FRAME, 0xadaec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ShieldCursor", carbon_vector_ShieldCursor, ROMLIB_CARBON_PPC_FRAME, 0xadbc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHandle", carbon_vector_NewHandle, ROMLIB_CARBON_PPC_FRAME, 0xae28c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHandleClear", carbon_vector_NewHandleClear, ROMLIB_CARBON_PPC_FRAME, 0xae30c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RecoverHandle", carbon_vector_RecoverHandle, ROMLIB_CARBON_PPC_FRAME, 0xae3cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPtr", carbon_vector_NewPtr, ROMLIB_CARBON_PPC_FRAME, 0xae40c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPtrClear", carbon_vector_NewPtrClear, ROMLIB_CARBON_PPC_FRAME, 0xae48c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MaxBlock", carbon_vector_MaxBlock, ROMLIB_CARBON_PPC_FRAME, 0xae50c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StackSpace", carbon_vector_StackSpace, ROMLIB_CARBON_PPC_FRAME, 0xae544, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewEmptyHandle", carbon_vector_NewEmptyHandle, ROMLIB_CARBON_PPC_FRAME, 0xae57c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HLock", carbon_vector_HLock, ROMLIB_CARBON_PPC_FRAME, 0xae5b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HUnlock", carbon_vector_HUnlock, ROMLIB_CARBON_PPC_FRAME, 0xae5ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HPurge", carbon_vector_HPurge, ROMLIB_CARBON_PPC_FRAME, 0xae628, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HNoPurge", carbon_vector_HNoPurge, ROMLIB_CARBON_PPC_FRAME, 0xae664, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CompactMem", carbon_vector_CompactMem, ROMLIB_CARBON_PPC_FRAME, 0xae784, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PurgeMem", carbon_vector_PurgeMem, ROMLIB_CARBON_PPC_FRAME, 0xae7c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FreeMem", carbon_vector_FreeMem, ROMLIB_CARBON_PPC_FRAME, 0xae800, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReserveMem", carbon_vector_ReserveMem, ROMLIB_CARBON_PPC_FRAME, 0xae838, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetGrowZone", carbon_vector_SetGrowZone, ROMLIB_CARBON_PPC_FRAME, 0xae874, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MoveHHi", carbon_vector_MoveHHi, ROMLIB_CARBON_PPC_FRAME, 0xae8b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePtr", carbon_vector_DisposePtr, ROMLIB_CARBON_PPC_FRAME, 0xae8ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPtrSize", carbon_vector_SetPtrSize, ROMLIB_CARBON_PPC_FRAME, 0xae928, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHandle", carbon_vector_DisposeHandle, ROMLIB_CARBON_PPC_FRAME, 0xae968, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetHandleSize", carbon_vector_SetHandleSize, ROMLIB_CARBON_PPC_FRAME, 0xae9a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReallocateHandle", carbon_vector_ReallocateHandle, ROMLIB_CARBON_PPC_FRAME, 0xae9e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"EmptyHandle", carbon_vector_EmptyHandle, ROMLIB_CARBON_PPC_FRAME, 0xaea24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HSetRBit", carbon_vector_HSetRBit, ROMLIB_CARBON_PPC_FRAME, 0xaea60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HClrRBit", carbon_vector_HClrRBit, ROMLIB_CARBON_PPC_FRAME, 0xaea9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HGetState", carbon_vector_HGetState, ROMLIB_CARBON_PPC_FRAME, 0xaead8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HSetState", carbon_vector_HSetState, ROMLIB_CARBON_PPC_FRAME, 0xaeb1c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PurgeSpaceTotal", carbon_vector_PurgeSpaceTotal, ROMLIB_CARBON_PPC_FRAME, 0xaeb5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PurgeSpaceContiguous", carbon_vector_PurgeSpaceContiguous, ROMLIB_CARBON_PPC_FRAME, 0xaeb94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MoreMasters", carbon_vector_MoreMasters, ROMLIB_CARBON_PPC_FRAME, 0xaec00, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MoreMasterPointers", carbon_MoreMasterPointers, ROMLIB_CARBON_PPC_FRAME, 0x5642c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CheckAllHeaps", carbon_CheckAllHeaps, ROMLIB_CARBON_PPC_FRAME, 0x55948, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPointerValid", carbon_IsPointerValid, ROMLIB_CARBON_PPC_FRAME, 0x55a74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsHandleValid", carbon_IsHandleValid, ROMLIB_CARBON_PPC_FRAME, 0x55b18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsHeapValid", carbon_IsHeapValid, ROMLIB_CARBON_PPC_FRAME, 0x55c44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PtrToXHand", carbon_vector_PtrToXHand, ROMLIB_CARBON_PPC_FRAME, 0xaeed4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HandAndHand", carbon_vector_HandAndHand, ROMLIB_CARBON_PPC_FRAME, 0xaef18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PtrAndHand", carbon_vector_PtrAndHand, ROMLIB_CARBON_PPC_FRAME, 0xaef58, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Enqueue", carbon_vector_Enqueue, ROMLIB_CARBON_PPC_FRAME, 0xaf014, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Dequeue", carbon_vector_Dequeue, ROMLIB_CARBON_PPC_FRAME, 0xaf04c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InitUtil", carbon_vector_InitUtil, ROMLIB_CARBON_PPC_FRAME, 0xaf08c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LaunchApplication", carbon_vector_LaunchApplication, ROMLIB_CARBON_PPC_FRAME, 0xaf0c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InsTime", carbon_vector_InsTime, ROMLIB_CARBON_PPC_FRAME, 0xb0b9c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"InsXTime", carbon_vector_InsXTime, ROMLIB_CARBON_PPC_FRAME, 0xb0bd8, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"PrimeTime", carbon_vector_PrimeTime, ROMLIB_CARBON_PPC_FRAME, 0xb0c14, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"RmvTime", carbon_vector_RmvTime, ROMLIB_CARBON_PPC_FRAME, 0xb0c54, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"InstallTimeTask", carbon_vector_InstallTimeTask, ROMLIB_CARBON_PPC_FRAME, 0xb0c90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InstallXTimeTask", carbon_vector_InstallXTimeTask, ROMLIB_CARBON_PPC_FRAME, 0xb0cd4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PrimeTimeTask", carbon_vector_PrimeTimeTask, ROMLIB_CARBON_PPC_FRAME, 0xb0d18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RemoveTimeTask", carbon_vector_RemoveTimeTask, ROMLIB_CARBON_PPC_FRAME, 0xb0d60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewATSQuadraticLineUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x76908, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSQuadraticLineUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x76918, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSQuadraticLineUPP", carbon_InvokeATSQuadraticLineUPP, ROMLIB_CARBON_PPC_FRAME, 0x76928, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSQuadraticCurveUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7690c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSQuadraticCurveUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7691c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSQuadraticCurveUPP", carbon_InvokeATSQuadraticCurveUPP, ROMLIB_CARBON_PPC_FRAME, 0x76950, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSQuadraticNewPathUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x76910, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSQuadraticNewPathUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x76920, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSQuadraticNewPathUPP", carbon_InvokeATSQuadraticNewPathUPP, ROMLIB_CARBON_PPC_FRAME, 0x76978, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSQuadraticClosePathUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x76914, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSQuadraticClosePathUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x76924, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSQuadraticClosePathUPP", carbon_InvokeATSQuadraticClosePathUPP, ROMLIB_CARBON_PPC_FRAME, 0x769a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSCubicMoveToUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x769c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSCubicMoveToUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x769d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSCubicMoveToUPP", carbon_InvokeATSCubicMoveToUPP, ROMLIB_CARBON_PPC_FRAME, 0x769e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSCubicLineToUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x769cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSCubicLineToUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x769dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSCubicLineToUPP", carbon_InvokeATSCubicLineToUPP, ROMLIB_CARBON_PPC_FRAME, 0x76a10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSCubicCurveToUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x769d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSCubicCurveToUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x769e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSCubicCurveToUPP", carbon_InvokeATSCubicCurveToUPP, ROMLIB_CARBON_PPC_FRAME, 0x76a38, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewATSCubicClosePathUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x769d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeATSCubicClosePathUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x769e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeATSCubicClosePathUPP", carbon_InvokeATSCubicClosePathUPP, ROMLIB_CARBON_PPC_FRAME, 0x76a60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFBCIndexFilterUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79494, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFBCIndexFilterUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x79498, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFBCIndexFilterUPP", carbon_InvokeFBCIndexFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x7949c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFBCTaskCompletionUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x794c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFBCTaskCompletionUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x794c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFBCTaskCompletionUPP", carbon_InvokeFBCTaskCompletionUPP, ROMLIB_CARBON_PPC_FRAME, 0x794cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHRWasCFURLVisitedUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79634, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRWasCFURLVisitedUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x796c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRWasCFURLVisitedUPP", carbon_InvokeHRWasCFURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x79754, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallExceptionHandler", carbon_InstallExceptionHandler, ROMLIB_CARBON_PPC_FRAME, 0x4bd, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NewExceptionHandlerUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79e18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeExceptionHandlerUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x79e1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeExceptionHandlerUPP", carbon_InvokeExceptionHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x79e20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThreadEntryUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7ccdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThreadEntryUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7ccf8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThreadEntryUPP", carbon_InvokeThreadEntryUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cd14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThreadSchedulerUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7cce0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThreadSchedulerUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7ccfc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThreadSchedulerUPP", carbon_InvokeThreadSchedulerUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cd3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThreadSwitchUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7cce4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThreadSwitchUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7cd00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThreadSwitchUPP", carbon_InvokeThreadSwitchUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cd64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThreadTerminationUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7cce8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThreadTerminationUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7cd04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThreadTerminationUPP", carbon_InvokeThreadTerminationUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cd8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebuggerNewThreadUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7ccec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebuggerNewThreadUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7cd08, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDebuggerNewThreadUPP", carbon_InvokeDebuggerNewThreadUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cdb4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebuggerDisposeThreadUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7ccf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebuggerDisposeThreadUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7cd0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDebuggerDisposeThreadUPP", carbon_InvokeDebuggerDisposeThreadUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cddc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebuggerThreadSchedulerUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7ccf4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebuggerThreadSchedulerUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7cd10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDebuggerThreadSchedulerUPP", carbon_InvokeDebuggerThreadSchedulerUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ce04,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewURLNotifyUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7d138, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeURLNotifyUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7d140, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeURLNotifyUPP", carbon_InvokeURLNotifyUPP, ROMLIB_CARBON_PPC_FRAME, 0x7d148, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewURLSystemEventUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x7d13c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeURLSystemEventUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x7d144, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeURLSystemEventUPP", carbon_InvokeURLSystemEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x7d170, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFBCCallbackUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79460, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFBCCallbackUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x79464, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFBCCallbackUPP", carbon_InvokeFBCCallbackUPP, ROMLIB_CARBON_PPC_FRAME, 0x79468, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHRNewCFURLUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79664, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRNewCFURLUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x796e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRNewCFURLUPP", carbon_InvokeHRNewCFURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x797bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHRURLToFSRefUPP", carbon_borrow_ppc_upp, 4 | (UINT64_C(4) << 3), 0x79698, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRURLToFSRefUPP", carbon_release_borrowed_ppc_upp, UINT64_C(4) << 3, 0x79710, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRURLToFSRefUPP", carbon_InvokeHRURLToFSRefUPP, ROMLIB_CARBON_PPC_FRAME, 0x79830, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewComponentFunctionUPP", ROMlib_carbon_new_ppc_descriptor, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75900,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAVLWalkUPP", carbon_InvokeAVLWalkUPP, ROMLIB_CARBON_PPC_FRAME, 0x76798, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlCNTLToCollectionUPP", carbon_InvokeControlCNTLToCollectionUPP, ROMLIB_CARBON_PPC_FRAME, 0x787d8,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserDrawItemUPP", carbon_InvokeDataBrowserDrawItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x783a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"MakeDataExecutable", carbon_romaw_MakeDataExecutable, ROMLIB_CARBON_PPC_FRAME, 0x5eb, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"FlushToExecute", carbon_romaw_FlushToExecute, ROMLIB_CARBON_PPC_FRAME, 0xa72, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MakeExecutable", carbon_romaw_MakeExecutable, ROMLIB_CARBON_PPC_FRAME, 0xa64, "PrivateInterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TaskLevel", carbon_TaskLevel, ROMLIB_CARBON_PPC_FRAME, 0x387, "DebugLib", ROMLIB_CARBON_PPC_ONLY},
    {"DebugAssert", carbon_DebugAssert, ROMLIB_CARBON_PPC_FRAME, 0x388, "DebugLib", ROMLIB_CARBON_PPC_ONLY},
    {"Debugger", carbon_romaw_Debugger, ROMLIB_CARBON_PPC_FRAME, 0x4fa, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SysBreak", carbon_romaw_SysBreak, ROMLIB_CARBON_PPC_FRAME, 0x674, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SysBreakStr", carbon_romaw_SysBreakStr, ROMLIB_CARBON_PPC_FRAME, 0x68c, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"SysBreakFunc", carbon_romaw_SysBreakFunc, ROMLIB_CARBON_PPC_FRAME, 0x7e1, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DebugStr", carbon_romaw_DebugStr, ROMLIB_CARBON_PPC_FRAME, 0x581, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"UnsignedFixedMulDiv", carbon_UnsignedFixedMulDiv, ROMLIB_CARBON_PPC_FRAME, 0x93f, "SoundLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallDebugAssertOutputHandler", carbon_InstallDebugAssertOutputHandler, ROMLIB_CARBON_PPC_FRAME, 0x38b,
     "DebugLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDebugComponentInfo", carbon_GetDebugComponentInfo, ROMLIB_CARBON_PPC_FRAME, 0x383, "DebugLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDebugOptionValue", carbon_SetDebugOptionValue, ROMLIB_CARBON_PPC_FRAME, 0x384, "DebugLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDebugOptionInfo", carbon_GetDebugOptionInfo, ROMLIB_CARBON_PPC_FRAME, 0x385, "DebugLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebugComponent", carbon_DisposeDebugComponent, ROMLIB_CARBON_PPC_FRAME, 0x386, "DebugLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebugComponent", carbon_NewDebugComponent, ROMLIB_CARBON_PPC_FRAME, 0x389, "DebugLib", ROMLIB_CARBON_PPC_ONLY},
    {"NewDebugOption", carbon_NewDebugOption, ROMLIB_CARBON_PPC_FRAME, 0x38a, "DebugLib", ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDebugAssertOutputHandlerUPP", carbon_InvokeDebugAssertOutputHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x78b98,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragDrawingUPP", carbon_InvokeDragDrawingUPP, ROMLIB_CARBON_PPC_FRAME, 0x7937c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeListDefUPP", carbon_InvokeListDefUPP, ROMLIB_CARBON_PPC_FRAME, 0x79b60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSACreateAppleEventUPP", carbon_InvokeOSACreateAppleEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a89c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSASendUPP", carbon_InvokeOSASendUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a8f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLAccessorUPP", carbon_InvokeOSLAccessorUPP, ROMLIB_CARBON_PPC_FRAME, 0x75ef0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsTSMTEDialog", carbon_IsTSMTEDialog, ROMLIB_CARBON_PPC_FRAME, 0x74c30, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetTSMTEDialogDocumentID", carbon_GetTSMTEDialogDocumentID, ROMLIB_CARBON_PPC_FRAME, 0x74c6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTSMTEDialogTSMTERecHandle", carbon_GetTSMTEDialogTSMTERecHandle, ROMLIB_CARBON_PPC_FRAME, 0x74cb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetTSMTEDialogDocumentID", carbon_SetTSMTEDialogDocumentID, ROMLIB_CARBON_PPC_FRAME, 0x74cf4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetTSMTEDialogTSMTERecHandle", carbon_SetTSMTEDialogTSMTERecHandle, ROMLIB_CARBON_PPC_FRAME, 0x74d30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTSMTEPostUpdateUPP", carbon_InvokeTSMTEPostUpdateUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cf94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTXNFindUPP", carbon_InvokeTXNFindUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a074, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTXNIncomingDataFilterUPP", carbon_InvokeTXNIncomingDataFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a178, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeUnicodeToTextFallbackUPP", carbon_InvokeUnicodeToTextFallbackUPP, ROMLIB_CARBON_PPC_FRAME, 0x7d0d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDeferredTaskUPP", carbon_InvokeDeferredTaskUPP, ROMLIB_CARBON_PPC_FRAME, 0x7aa34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeIOCompletionUPP", carbon_InvokeIOCompletionUPP, ROMLIB_CARBON_PPC_FRAME, 0x7942c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeListClickLoopUPP", carbon_InvokeListClickLoopUPP, ROMLIB_CARBON_PPC_FRAME, 0x79b30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDStdGlyphsUPP", carbon_InvokeQDStdGlyphsUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b930, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeRegionToRectsUPP", carbon_InvokeRegionToRectsUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bc1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeResErrUPP", carbon_InvokeResErrUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bd3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSIInterruptUPP", carbon_InvokeSIInterruptUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c490, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSleepQUPP", carbon_InvokeSleepQUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b030, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTEClickLoopUPP", carbon_InvokeTEClickLoopUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cc18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHighHookUPP", carbon_InvokeHighHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c8c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeEOLHookUPP", carbon_InvokeEOLHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c900, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCaretHookUPP", carbon_InvokeCaretHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c940, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeWidthHookUPP", carbon_InvokeWidthHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c978, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTextWidthHookUPP", carbon_InvokeTextWidthHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c9c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNWidthHookUPP", carbon_InvokeNWidthHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ca10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDrawHookUPP", carbon_InvokeDrawHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ca7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHitTestHookUPP", carbon_InvokeHitTestHookUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cac0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTEFindWordUPP", carbon_InvokeTEFindWordUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cb3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTERecalcUPP", carbon_InvokeTERecalcUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cb84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTEDoTextUPP", carbon_InvokeTEDoTextUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cbc8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTimerUPP", carbon_InvokeTimerUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cca8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeUserFnUPP", carbon_InvokeUserFnUPP, ROMLIB_CARBON_PPC_FRAME, 0x79f9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAECoerceDescUPP", carbon_InvokeAECoerceDescUPP, ROMLIB_CARBON_PPC_FRAME, 0x75a24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAECoercePtrUPP", carbon_InvokeAECoercePtrUPP, ROMLIB_CARBON_PPC_FRAME, 0x75a68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAEEventHandlerUPP", carbon_InvokeAEEventHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x75b08, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAEIdleUPP", carbon_InvokeAEIdleUPP, ROMLIB_CARBON_PPC_FRAME, 0x75be4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAEFilterUPP", carbon_InvokeAEFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x75c24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLCompareUPP", carbon_InvokeOSLCompareUPP, ROMLIB_CARBON_PPC_FRAME, 0x75f4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLCountUPP", carbon_InvokeOSLCountUPP, ROMLIB_CARBON_PPC_FRAME, 0x75f90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLDisposeTokenUPP", carbon_InvokeOSLDisposeTokenUPP, ROMLIB_CARBON_PPC_FRAME, 0x75fd4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLGetMarkTokenUPP", carbon_InvokeOSLGetMarkTokenUPP, ROMLIB_CARBON_PPC_FRAME, 0x76008, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLGetErrDescUPP", carbon_InvokeOSLGetErrDescUPP, ROMLIB_CARBON_PPC_FRAME, 0x76044, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLMarkUPP", carbon_InvokeOSLMarkUPP, ROMLIB_CARBON_PPC_FRAME, 0x76078, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSLAdjustMarksUPP", carbon_InvokeOSLAdjustMarksUPP, ROMLIB_CARBON_PPC_FRAME, 0x760b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAliasFilterUPP", carbon_InvokeAliasFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x76140, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThemeTabTitleDrawUPP", carbon_InvokeThemeTabTitleDrawUPP, ROMLIB_CARBON_PPC_FRAME, 0x76318, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThemeEraseUPP", carbon_InvokeThemeEraseUPP, ROMLIB_CARBON_PPC_FRAME, 0x7636c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThemeButtonDrawUPP", carbon_InvokeThemeButtonDrawUPP, ROMLIB_CARBON_PPC_FRAME, 0x763ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeWindowTitleDrawingUPP", carbon_InvokeWindowTitleDrawingUPP, ROMLIB_CARBON_PPC_FRAME, 0x763fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeThemeIteratorUPP", carbon_InvokeThemeIteratorUPP, ROMLIB_CARBON_PPC_FRAME, 0x7643c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeMenuTitleDrawingUPP", carbon_InvokeMenuTitleDrawingUPP, ROMLIB_CARBON_PPC_FRAME, 0x76524, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeMenuItemDrawingUPP", carbon_InvokeMenuItemDrawingUPP, ROMLIB_CARBON_PPC_FRAME, 0x76564, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAVLCompareItemsUPP", carbon_InvokeAVLCompareItemsUPP, ROMLIB_CARBON_PPC_FRAME, 0x766e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAVLItemSizeUPP", carbon_InvokeAVLItemSizeUPP, ROMLIB_CARBON_PPC_FRAME, 0x76728, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeAVLDisposeItemUPP", carbon_InvokeAVLDisposeItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x76760, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFMFontFamilyCallbackFilterUPP", carbon_InvokeFMFontFamilyCallbackFilterUPP, ROMLIB_CARBON_PPC_FRAME,
     0x76898, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFMFontCallbackFilterUPP", carbon_InvokeFMFontCallbackFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x768d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeEventComparatorUPP", carbon_InvokeEventComparatorUPP, ROMLIB_CARBON_PPC_FRAME, 0x76ad8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeEventLoopTimerUPP", carbon_InvokeEventLoopTimerUPP, ROMLIB_CARBON_PPC_FRAME, 0x76b68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeEventHandlerUPP", carbon_InvokeEventHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x76bf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMProfileIterateUPP", carbon_InvokeCMProfileIterateUPP, ROMLIB_CARBON_PPC_FRAME, 0x76cc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMMIterateUPP", carbon_InvokeCMMIterateUPP, ROMLIB_CARBON_PPC_FRAME, 0x76d04, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCalibrateEventUPP", carbon_InvokeCalibrateEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x76e30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCanCalibrateUPP", carbon_InvokeCanCalibrateUPP, ROMLIB_CARBON_PPC_FRAME, 0x76e60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCalibrateUPP", carbon_InvokeCalibrateUPP, ROMLIB_CARBON_PPC_FRAME, 0x76ea0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMFlattenUPP", carbon_InvokeCMFlattenUPP, ROMLIB_CARBON_PPC_FRAME, 0x77068, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMBitmapCallBackUPP", carbon_InvokeCMBitmapCallBackUPP, ROMLIB_CARBON_PPC_FRAME, 0x770ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMConcatCallBackUPP", carbon_InvokeCMConcatCallBackUPP, ROMLIB_CARBON_PPC_FRAME, 0x770ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMProfileFilterUPP", carbon_InvokeCMProfileFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x7712c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCMProfileAccessUPP", carbon_InvokeCMProfileAccessUPP, ROMLIB_CARBON_PPC_FRAME, 0x7716c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCollectionFlattenUPP", carbon_InvokeCollectionFlattenUPP, ROMLIB_CARBON_PPC_FRAME, 0x77258, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCollectionExceptionUPP", carbon_InvokeCollectionExceptionUPP, ROMLIB_CARBON_PPC_FRAME, 0x77294, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeColorChangedUPP", carbon_InvokeColorChangedUPP, ROMLIB_CARBON_PPC_FRAME, 0x773c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNColorChangedUPP", carbon_InvokeNColorChangedUPP, ROMLIB_CARBON_PPC_FRAME, 0x773f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeUserEventUPP", carbon_InvokeUserEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x77430, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeComponentMPWorkFunctionUPP", carbon_InvokeComponentMPWorkFunctionUPP, ROMLIB_CARBON_PPC_FRAME, 0x7755c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeComponentRoutineUPP", carbon_InvokeComponentRoutineUPP, ROMLIB_CARBON_PPC_FRAME, 0x77594, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeGetMissingComponentResourceUPP", carbon_InvokeGetMissingComponentResourceUPP, ROMLIB_CARBON_PPC_FRAME,
     0x775cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneDrawUPP", carbon_InvokeControlUserPaneDrawUPP, ROMLIB_CARBON_PPC_FRAME, 0x7789c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneHitTestUPP", carbon_InvokeControlUserPaneHitTestUPP, ROMLIB_CARBON_PPC_FRAME, 0x778d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneTrackingUPP", carbon_InvokeControlUserPaneTrackingUPP, ROMLIB_CARBON_PPC_FRAME, 0x77914,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneIdleUPP", carbon_InvokeControlUserPaneIdleUPP, ROMLIB_CARBON_PPC_FRAME, 0x77954, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneKeyDownUPP", carbon_InvokeControlUserPaneKeyDownUPP, ROMLIB_CARBON_PPC_FRAME, 0x77984, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneActivateUPP", carbon_InvokeControlUserPaneActivateUPP, ROMLIB_CARBON_PPC_FRAME, 0x779cc,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneFocusUPP", carbon_InvokeControlUserPaneFocusUPP, ROMLIB_CARBON_PPC_FRAME, 0x77a04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlUserPaneBackgroundUPP", carbon_InvokeControlUserPaneBackgroundUPP, ROMLIB_CARBON_PPC_FRAME, 0x77a40,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlEditTextValidationUPP", carbon_InvokeControlEditTextValidationUPP, ROMLIB_CARBON_PPC_FRAME, 0x77ac8,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemUPP", carbon_InvokeDataBrowserItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x77b48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemDataUPP", carbon_InvokeDataBrowserItemDataUPP, ROMLIB_CARBON_PPC_FRAME, 0x77eac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemCompareUPP", carbon_InvokeDataBrowserItemCompareUPP, ROMLIB_CARBON_PPC_FRAME, 0x77ef4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemNotificationUPP", carbon_InvokeDataBrowserItemNotificationUPP, ROMLIB_CARBON_PPC_FRAME,
     0x77f3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserAddDragItemUPP", carbon_InvokeDataBrowserAddDragItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x77f74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserAcceptDragUPP", carbon_InvokeDataBrowserAcceptDragUPP, ROMLIB_CARBON_PPC_FRAME, 0x77fbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserReceiveDragUPP", carbon_InvokeDataBrowserReceiveDragUPP, ROMLIB_CARBON_PPC_FRAME, 0x77ffc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserPostProcessDragUPP", carbon_InvokeDataBrowserPostProcessDragUPP, ROMLIB_CARBON_PPC_FRAME,
     0x7803c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserGetContextualMenuUPP", carbon_InvokeDataBrowserGetContextualMenuUPP, ROMLIB_CARBON_PPC_FRAME,
     0x78074, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserSelectContextualMenuUPP", carbon_InvokeDataBrowserSelectContextualMenuUPP,
     ROMLIB_CARBON_PPC_FRAME, 0x780bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemHelpContentUPP", carbon_InvokeDataBrowserItemHelpContentUPP, ROMLIB_CARBON_PPC_FRAME,
     0x78108, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserEditItemUPP", carbon_InvokeDataBrowserEditItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x78400, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserHitTestUPP", carbon_InvokeDataBrowserHitTestUPP, ROMLIB_CARBON_PPC_FRAME, 0x78454, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserTrackingUPP", carbon_InvokeDataBrowserTrackingUPP, ROMLIB_CARBON_PPC_FRAME, 0x784a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemDragRgnUPP", carbon_InvokeDataBrowserItemDragRgnUPP, ROMLIB_CARBON_PPC_FRAME, 0x784f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemAcceptDragUPP", carbon_InvokeDataBrowserItemAcceptDragUPP, ROMLIB_CARBON_PPC_FRAME, 0x78540,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserItemReceiveDragUPP", carbon_InvokeDataBrowserItemReceiveDragUPP, ROMLIB_CARBON_PPC_FRAME,
     0x78588, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlActionUPP", carbon_InvokeControlActionUPP, ROMLIB_CARBON_PPC_FRAME, 0x78628, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlDefUPP", carbon_InvokeControlDefUPP, ROMLIB_CARBON_PPC_FRAME, 0x786b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlKeyFilterUPP", carbon_InvokeControlKeyFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x78740, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeControlColorUPP", carbon_InvokeControlColorUPP, ROMLIB_CARBON_PPC_FRAME, 0x788a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserGetSetItemDataUPP", carbon_InvokeDataBrowserGetSetItemDataUPP, ROMLIB_CARBON_PPC_FRAME, 0x789e0,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserCompareUPP", carbon_InvokeDataBrowserCompareUPP, ROMLIB_CARBON_PPC_FRAME, 0x78a28, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDataBrowserGetHelpContentUPP", carbon_InvokeDataBrowserGetHelpContentUPP, ROMLIB_CARBON_PPC_FRAME, 0x78a70,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDebugComponentCallbackUPP", carbon_InvokeDebugComponentCallbackUPP, ROMLIB_CARBON_PPC_FRAME, 0x78b60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeModalFilterUPP", carbon_InvokeModalFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x78cf8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeModalFilterYDUPP", carbon_InvokeModalFilterYDUPP, ROMLIB_CARBON_PPC_FRAME, 0x78d38, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeUserItemUPP", carbon_InvokeUserItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x78d80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMNotificationUPP", carbon_InvokeDMNotificationUPP, ROMLIB_CARBON_PPC_FRAME, 0x78f98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMExtendedNotificationUPP", carbon_InvokeDMExtendedNotificationUPP, ROMLIB_CARBON_PPC_FRAME, 0x78fc8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMComponentListIteratorUPP", carbon_InvokeDMComponentListIteratorUPP, ROMLIB_CARBON_PPC_FRAME, 0x79000,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMDisplayModeListIteratorUPP", carbon_InvokeDMDisplayModeListIteratorUPP, ROMLIB_CARBON_PPC_FRAME, 0x79038,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMProfileListIteratorUPP", carbon_InvokeDMProfileListIteratorUPP, ROMLIB_CARBON_PPC_FRAME, 0x79070, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDMDisplayListIteratorUPP", carbon_InvokeDMDisplayListIteratorUPP, ROMLIB_CARBON_PPC_FRAME, 0x790a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDrag", carbon_NewDrag, ROMLIB_CARBON_PPC_FRAME, 0x3df, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDrag", carbon_DisposeDrag, ROMLIB_CARBON_PPC_FRAME, 0x3cf, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"AddDragItemFlavor", carbon_AddDragItemFlavor, ROMLIB_CARBON_PPC_FRAME, 0x3c7, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragItemFlavorData", carbon_SetDragItemFlavorData, ROMLIB_CARBON_PPC_FRAME, 0x3db, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDragSendProc", carbon_SetDragSendProc, ROMLIB_CARBON_PPC_FRAME, 0x3dd, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"CountDragItems", carbon_CountDragItems, ROMLIB_CARBON_PPC_FRAME, 0x3c8, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragItemReferenceNumber", carbon_GetDragItemReferenceNumber, ROMLIB_CARBON_PPC_FRAME, 0x3c5, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CountDragItemFlavors", carbon_CountDragItemFlavors, ROMLIB_CARBON_PPC_FRAME, 0x3d2, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFlavorType", carbon_GetFlavorType, ROMLIB_CARBON_PPC_FRAME, 0x3d5, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetFlavorFlags", carbon_GetFlavorFlags, ROMLIB_CARBON_PPC_FRAME, 0x3c2, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetFlavorDataSize", carbon_GetFlavorDataSize, ROMLIB_CARBON_PPC_FRAME, 0x3bd, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetFlavorData", carbon_GetFlavorData, ROMLIB_CARBON_PPC_FRAME, 0x3d9, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragItemBounds", carbon_GetDragItemBounds, ROMLIB_CARBON_PPC_FRAME, 0x3be, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragItemBounds", carbon_SetDragItemBounds, ROMLIB_CARBON_PPC_FRAME, 0x3c6, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragDrawingProc", carbon_SetDragDrawingProc, ROMLIB_CARBON_PPC_FRAME, 0x3cc, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ChangeDragBehaviors", carbon_ChangeDragBehaviors, ROMLIB_CARBON_PPC_FRAME, 0x3bf, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"WaitMouseMoved", carbon_WaitMouseMoved, ROMLIB_CARBON_PPC_FRAME, 0x3c0, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"ZoomRects", carbon_ZoomRects, ROMLIB_CARBON_PPC_FRAME, 0x3c1, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"ZoomRegion", carbon_ZoomRegion, ROMLIB_CARBON_PPC_FRAME, 0x3cd, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragImage", carbon_SetDragImage, ROMLIB_CARBON_PPC_FRAME, 0x3c3, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragImageWithAlpha", carbon_SetDragImageWithAlpha, ROMLIB_CARBON_PPC_FRAME, 0xa39, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ShowDragHilite", carbon_ShowDragHilite, ROMLIB_CARBON_PPC_FRAME, 0x3c4, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"HideDragHilite", carbon_HideDragHilite, ROMLIB_CARBON_PPC_FRAME, 0x3dc, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"UpdateDragHilite", carbon_UpdateDragHilite, ROMLIB_CARBON_PPC_FRAME, 0x3d4, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"DragPreScroll", carbon_DragPreScroll, ROMLIB_CARBON_PPC_FRAME, 0x3d1, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"DragPostScroll", carbon_DragPostScroll, ROMLIB_CARBON_PPC_FRAME, 0x3c9, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"TEGetHiliteRgn", carbon_TEGetHiliteRgn, ROMLIB_CARBON_PPC_FRAME, 0x3da, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragHiliteColor", carbon_GetDragHiliteColor, ROMLIB_CARBON_PPC_FRAME, 0x3e3, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"TrackDrag", carbon_TrackDrag, ROMLIB_CARBON_PPC_FRAME, 0x3de, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragRegion", carbon_GetDragRegion, ROMLIB_CARBON_PPC_FRAME, 0xa3b, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragRegion", carbon_SetDragRegion, ROMLIB_CARBON_PPC_FRAME, 0xa3a, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragAttributes", carbon_GetDragAttributes, ROMLIB_CARBON_PPC_FRAME, 0x3e4, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragMouse", carbon_GetDragMouse, ROMLIB_CARBON_PPC_FRAME, 0x3d7, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragMouse", carbon_SetDragMouse, ROMLIB_CARBON_PPC_FRAME, 0x3d6, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragOrigin", carbon_GetDragOrigin, ROMLIB_CARBON_PPC_FRAME, 0x3e1, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDragModifiers", carbon_GetDragModifiers, ROMLIB_CARBON_PPC_FRAME, 0x3d8, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDragInputProc", carbon_SetDragInputProc, ROMLIB_CARBON_PPC_FRAME, 0x3d3, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetDropLocation", carbon_GetDropLocation, ROMLIB_CARBON_PPC_FRAME, 0x3e2, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"SetDropLocation", carbon_SetDropLocation, ROMLIB_CARBON_PPC_FRAME, 0x3ca, "DragLib", ROMLIB_CARBON_PPC_ONLY},
    {"InstallTrackingHandler", carbon_InstallTrackingHandler, ROMLIB_CARBON_PPC_FRAME, 0x3cb, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InstallReceiveHandler", carbon_InstallReceiveHandler, ROMLIB_CARBON_PPC_FRAME, 0x3ce, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveTrackingHandler", carbon_RemoveTrackingHandler, ROMLIB_CARBON_PPC_FRAME, 0x3d0, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveReceiveHandler", carbon_RemoveReceiveHandler, ROMLIB_CARBON_PPC_FRAME, 0x3e0, "DragLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragTrackingHandlerUPP", carbon_InvokeDragTrackingHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x79180, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragReceiveHandlerUPP", carbon_InvokeDragReceiveHandlerUPP, ROMLIB_CARBON_PPC_FRAME, 0x791c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragSendDataUPP", carbon_InvokeDragSendDataUPP, ROMLIB_CARBON_PPC_FRAME, 0x792f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragInputUPP", carbon_InvokeDragInputUPP, ROMLIB_CARBON_PPC_FRAME, 0x79338, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeFolderManagerNotificationUPP", carbon_InvokeFolderManagerNotificationUPP, ROMLIB_CARBON_PPC_FRAME, 0x79544,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSelectorFunctionUPP", carbon_InvokeSelectorFunctionUPP, ROMLIB_CARBON_PPC_FRAME, 0x795cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRWasURLVisitedUPP", carbon_InvokeHRWasURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x79714, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRNewURLUPP", carbon_InvokeHRNewURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x7977c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHRURLToFSSpecUPP", carbon_InvokeHRURLToFSSpecUPP, ROMLIB_CARBON_PPC_FRAME, 0x797e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeIconActionUPP", carbon_InvokeIconActionUPP, ROMLIB_CARBON_PPC_FRAME, 0x798fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeIconGetterUPP", carbon_InvokeIconGetterUPP, ROMLIB_CARBON_PPC_FRAME, 0x79938, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeKCCallbackUPP", carbon_InvokeKCCallbackUPP, ROMLIB_CARBON_PPC_FRAME, 0x799c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeListSearchUPP", carbon_InvokeListSearchUPP, ROMLIB_CARBON_PPC_FRAME, 0x79aec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHMControlContentUPP", carbon_InvokeHMControlContentUPP, ROMLIB_CARBON_PPC_FRAME, 0x79d00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHMWindowContentUPP", carbon_InvokeHMWindowContentUPP, ROMLIB_CARBON_PPC_FRAME, 0x79d4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHMMenuTitleContentUPP", carbon_InvokeHMMenuTitleContentUPP, ROMLIB_CARBON_PPC_FRAME, 0x79d98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHMMenuItemContentUPP", carbon_InvokeHMMenuItemContentUPP, ROMLIB_CARBON_PPC_FRAME, 0x79dd8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeGrowZoneUPP", carbon_InvokeGrowZoneUPP, ROMLIB_CARBON_PPC_FRAME, 0x79f3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokePurgeUPP", carbon_InvokePurgeUPP, ROMLIB_CARBON_PPC_FRAME, 0x79f6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTXNActionKeyMapperUPP", carbon_InvokeTXNActionKeyMapperUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a0ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeWindowDefUPP", carbon_InvokeWindowDefUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a284, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeWindowPaintUPP", carbon_InvokeWindowPaintUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a2c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeMenuDefUPP", carbon_InvokeMenuDefUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a364, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNavEventUPP", carbon_InvokeNavEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a49c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNavPreviewUPP", carbon_InvokeNavPreviewUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a4d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNavObjectFilterUPP", carbon_InvokeNavObjectFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a514, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNMUPP", carbon_InvokeNMUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a5ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNSLURLFilterUPP", carbon_InvokeNSLURLFilterUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a67c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNSLEventUPP", carbon_InvokeNSLEventUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a6bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNSLMgrNotifyUPP", carbon_InvokeNSLMgrNotifyUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a794, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeNSLClientNotifyUPP", carbon_InvokeNSLClientNotifyUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a7c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeOSAActiveUPP", carbon_InvokeOSAActiveUPP, ROMLIB_CARBON_PPC_FRAME, 0x7a9ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeInitPickMethodUPP", carbon_InvokeInitPickMethodUPP, ROMLIB_CARBON_PPC_FRAME, 0x7aba8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeRecordColorsUPP", carbon_InvokeRecordColorsUPP, ROMLIB_CARBON_PPC_FRAME, 0x7abe4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeCalcColorTableUPP", carbon_InvokeCalcColorTableUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ac28, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDisposeColorPickMethodUPP", carbon_InvokeDisposeColorPickMethodUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ac6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMItemUPP", carbon_InvokePMItemUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ade0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMPrintDialogInitUPP", carbon_InvokePMPrintDialogInitUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ae18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMPageSetupDialogInitUPP", carbon_InvokePMPageSetupDialogInitUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ae50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMSheetDoneUPP", carbon_InvokePMSheetDoneUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ae88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMIdleUPP", carbon_InvokePMIdleUPP, ROMLIB_CARBON_PPC_FRAME, 0x7af14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeHDSpindownUPP", carbon_InvokeHDSpindownUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b06c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokePMgrStateChangeUPP", carbon_InvokePMgrStateChangeUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b09c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDTextUPP", carbon_InvokeQDTextUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b5dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDLineUPP", carbon_InvokeQDLineUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b620, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDRectUPP", carbon_InvokeQDRectUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b654, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDRRectUPP", carbon_InvokeQDRRectUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b68c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDOvalUPP", carbon_InvokeQDOvalUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b6cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDArcUPP", carbon_InvokeQDArcUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b704, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDPolyUPP", carbon_InvokeQDPolyUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b744, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDRgnUPP", carbon_InvokeQDRgnUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b77c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDBitsUPP", carbon_InvokeQDBitsUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b7b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDCommentUPP", carbon_InvokeQDCommentUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b7fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDTxMeasUPP", carbon_InvokeQDTxMeasUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b834, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDGetPicUPP", carbon_InvokeQDGetPicUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b880, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDPutPicUPP", carbon_InvokeQDPutPicUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b8b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDOpcodeUPP", carbon_InvokeQDOpcodeUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b8f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeQDJShieldCursorUPP", carbon_InvokeQDJShieldCursorUPP, ROMLIB_CARBON_PPC_FRAME, 0x7b968, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDragGrayRgnUPP", carbon_InvokeDragGrayRgnUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ba9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeColorSearchUPP", carbon_InvokeColorSearchUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bac4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeColorComplementUPP", carbon_InvokeColorComplementUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bb04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeDeviceLoopDrawingUPP", carbon_InvokeDeviceLoopDrawingUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bb8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeStyleRunDirectionUPP", carbon_InvokeStyleRunDirectionUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bcac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeScrapPromiseKeeperUPP", carbon_InvokeScrapPromiseKeeperUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bdbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSCSICallbackUPP", carbon_InvokeSCSICallbackUPP, ROMLIB_CARBON_PPC_FRAME, 0x7be44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSRCallBackUPP", carbon_InvokeSRCallBackUPP, ROMLIB_CARBON_PPC_FRAME, 0x7bec4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechTextDoneUPP", carbon_InvokeSpeechTextDoneUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c0d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechDoneUPP", carbon_InvokeSpeechDoneUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c120, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechSyncUPP", carbon_InvokeSpeechSyncUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c158, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechErrorUPP", carbon_InvokeSpeechErrorUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c190, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechPhonemeUPP", carbon_InvokeSpeechPhonemeUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c1d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSpeechWordUPP", carbon_InvokeSpeechWordUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c20c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSndCallBackUPP", carbon_InvokeSndCallBackUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c29c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSoundParamUPP", carbon_InvokeSoundParamUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c418, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSoundConverterFillBufferDataUPP", carbon_InvokeSoundConverterFillBufferDataUPP, ROMLIB_CARBON_PPC_FRAME,
     0x7c450, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvokeSICompletionUPP", carbon_InvokeSICompletionUPP, ROMLIB_CARBON_PPC_FRAME, 0x7c4d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeGetScrapDataUPP", carbon_InvokeGetScrapDataUPP, ROMLIB_CARBON_PPC_FRAME, 0x7ce7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeTSMTEPreUpdateUPP", carbon_InvokeTSMTEPreUpdateUPP, ROMLIB_CARBON_PPC_FRAME, 0x7cf5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvokeIndexToStringUPP", carbon_InvokeIndexToStringUPP, ROMLIB_CARBON_PPC_FRAME, 0x7d03c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeComponentFunctionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75928, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAECoerceDescUPP", carbon_NewAECoerceDescUPP, 4 | (UINT64_C(4) << 3), 0x75980, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewAECoercePtrUPP", carbon_NewAECoercePtrUPP, 4 | (UINT64_C(4) << 3), 0x759ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAECoerceDescUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x759dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAECoercePtrUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75a00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAEEventHandlerUPP", carbon_NewAEEventHandlerUPP, 4 | (UINT64_C(4) << 3), 0x75ab8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAEEventHandlerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75ae4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAEIdleUPP", carbon_NewAEIdleUPP, 4 | (UINT64_C(4) << 3), 0x75b44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewAEFilterUPP", carbon_NewAEFilterUPP, 4 | (UINT64_C(4) << 3), 0x75b70, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAEIdleUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75b9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAEFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75bc0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLAccessorUPP", carbon_NewOSLAccessorUPP, 4 | (UINT64_C(4) << 3), 0x75c6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLCompareUPP", carbon_NewOSLCompareUPP, 4 | (UINT64_C(4) << 3), 0x75c9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLCountUPP", carbon_NewOSLCountUPP, 4 | (UINT64_C(4) << 3), 0x75cc8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLDisposeTokenUPP", carbon_NewOSLDisposeTokenUPP, 4 | (UINT64_C(4) << 3), 0x75cf4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLGetMarkTokenUPP", carbon_NewOSLGetMarkTokenUPP, 4 | (UINT64_C(4) << 3), 0x75d20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLGetErrDescUPP", carbon_NewOSLGetErrDescUPP, 4 | (UINT64_C(4) << 3), 0x75d4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLMarkUPP", carbon_NewOSLMarkUPP, 4 | (UINT64_C(4) << 3), 0x75d78, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewOSLAdjustMarksUPP", carbon_NewOSLAdjustMarksUPP, 4 | (UINT64_C(4) << 3), 0x75da4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLAccessorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75dd0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLCompareUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75df4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLCountUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75e18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLDisposeTokenUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75e3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLGetMarkTokenUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75e60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLGetErrDescUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75e84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLMarkUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75ea8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSLAdjustMarksUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x75ecc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAliasFilterUPP", carbon_NewAliasFilterUPP, 4 | (UINT64_C(4) << 3), 0x760f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAliasFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7611c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThemeTabTitleDrawUPP", carbon_NewThemeTabTitleDrawUPP, 4 | (UINT64_C(4) << 3), 0x76180, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThemeEraseUPP", carbon_NewThemeEraseUPP, 4 | (UINT64_C(4) << 3), 0x761b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewThemeButtonDrawUPP", carbon_NewThemeButtonDrawUPP, 4 | (UINT64_C(4) << 3), 0x761dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewWindowTitleDrawingUPP", carbon_NewWindowTitleDrawingUPP, 4 | (UINT64_C(4) << 3), 0x7620c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewThemeIteratorUPP", carbon_NewThemeIteratorUPP, 4 | (UINT64_C(4) << 3), 0x76238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThemeTabTitleDrawUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76264, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThemeEraseUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76288, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThemeButtonDrawUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x762ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeWindowTitleDrawingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x762d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeThemeIteratorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x762f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewMenuTitleDrawingUPP", carbon_NewMenuTitleDrawingUPP, 4 | (UINT64_C(4) << 3), 0x76484, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewMenuItemDrawingUPP", carbon_NewMenuItemDrawingUPP, 4 | (UINT64_C(4) << 3), 0x764b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMenuTitleDrawingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x764dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMenuItemDrawingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76500, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAVLCompareItemsUPP", carbon_NewAVLCompareItemsUPP, 4 | (UINT64_C(4) << 3), 0x765a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAVLItemSizeUPP", carbon_NewAVLItemSizeUPP, 4 | (UINT64_C(4) << 3), 0x765d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewAVLDisposeItemUPP", carbon_NewAVLDisposeItemUPP, 4 | (UINT64_C(4) << 3), 0x765fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAVLWalkUPP", carbon_NewAVLWalkUPP, 4 | (UINT64_C(4) << 3), 0x76628, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAVLCompareItemsUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76658, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAVLItemSizeUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7667c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAVLDisposeItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x766a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeAVLWalkUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x766c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFMFontFamilyCallbackFilterUPP", carbon_NewFMFontFamilyCallbackFilterUPP, 4 | (UINT64_C(4) << 3), 0x767f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFMFontCallbackFilterUPP", carbon_NewFMFontCallbackFilterUPP, 4 | (UINT64_C(4) << 3), 0x76824, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFMFontFamilyCallbackFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76850, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFMFontCallbackFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76874, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewEventComparatorUPP", carbon_NewEventComparatorUPP, 4 | (UINT64_C(4) << 3), 0x76a88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeEventComparatorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76ab4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewEventLoopTimerUPP", carbon_NewEventLoopTimerUPP, 4 | (UINT64_C(4) << 3), 0x76b18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeEventLoopTimerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76b44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewEventHandlerUPP", carbon_NewEventHandlerUPP, 4 | (UINT64_C(4) << 3), 0x76ba0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeEventHandlerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76bcc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMProfileIterateUPP", carbon_NewCMProfileIterateUPP, 4 | (UINT64_C(4) << 3), 0x76c28, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMMIterateUPP", carbon_NewCMMIterateUPP, 4 | (UINT64_C(4) << 3), 0x76c54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMProfileIterateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76c80, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMMIterateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76ca4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCalibrateEventUPP", carbon_NewCalibrateEventUPP, 4 | (UINT64_C(4) << 3), 0x76d40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCanCalibrateUPP", carbon_NewCanCalibrateUPP, 4 | (UINT64_C(4) << 3), 0x76d6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCalibrateUPP", carbon_NewCalibrateUPP, 4 | (UINT64_C(4) << 3), 0x76d98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCalibrateEventUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76dc4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCanCalibrateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76de8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCalibrateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76e0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMFlattenUPP", carbon_NewCMFlattenUPP, 4 | (UINT64_C(4) << 3), 0x76ed4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCMBitmapCallBackUPP", carbon_NewCMBitmapCallBackUPP, 4 | (UINT64_C(4) << 3), 0x76f00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMConcatCallBackUPP", carbon_NewCMConcatCallBackUPP, 4 | (UINT64_C(4) << 3), 0x76f2c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMProfileFilterUPP", carbon_NewCMProfileFilterUPP, 4 | (UINT64_C(4) << 3), 0x76f58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCMProfileAccessUPP", carbon_NewCMProfileAccessUPP, 4 | (UINT64_C(4) << 3), 0x76f84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMFlattenUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76fb4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMBitmapCallBackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76fd8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMConcatCallBackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x76ffc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMProfileFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77020, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCMProfileAccessUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77044, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCollectionFlattenUPP", carbon_NewCollectionFlattenUPP, 4 | (UINT64_C(4) << 3), 0x771b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewCollectionExceptionUPP", carbon_NewCollectionExceptionUPP, 4 | (UINT64_C(4) << 3), 0x771e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCollectionFlattenUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77210, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCollectionExceptionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77234, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewColorChangedUPP", carbon_NewColorChangedUPP, 4 | (UINT64_C(4) << 3), 0x772d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNColorChangedUPP", carbon_NewNColorChangedUPP, 4 | (UINT64_C(4) << 3), 0x772fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewUserEventUPP", carbon_NewUserEventUPP, 4 | (UINT64_C(4) << 3), 0x77328, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeColorChangedUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77354, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNColorChangedUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77378, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUserEventUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7739c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewComponentMPWorkFunctionUPP", carbon_NewComponentMPWorkFunctionUPP, 4 | (UINT64_C(4) << 3), 0x77468, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewComponentRoutineUPP", carbon_NewComponentRoutineUPP, 4 | (UINT64_C(4) << 3), 0x77494, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewGetMissingComponentResourceUPP", carbon_NewGetMissingComponentResourceUPP, 4 | (UINT64_C(4) << 3), 0x774c0,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeComponentMPWorkFunctionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x774f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeComponentRoutineUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77514, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeGetMissingComponentResourceUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77538, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneDrawUPP", carbon_NewControlUserPaneDrawUPP, 4 | (UINT64_C(4) << 3), 0x7761c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneHitTestUPP", carbon_NewControlUserPaneHitTestUPP, 4 | (UINT64_C(4) << 3), 0x77648, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneTrackingUPP", carbon_NewControlUserPaneTrackingUPP, 4 | (UINT64_C(4) << 3), 0x77674, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneIdleUPP", carbon_NewControlUserPaneIdleUPP, 4 | (UINT64_C(4) << 3), 0x776a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneKeyDownUPP", carbon_NewControlUserPaneKeyDownUPP, 4 | (UINT64_C(4) << 3), 0x776cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneActivateUPP", carbon_NewControlUserPaneActivateUPP, 4 | (UINT64_C(4) << 3), 0x776f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneFocusUPP", carbon_NewControlUserPaneFocusUPP, 4 | (UINT64_C(4) << 3), 0x77724, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlUserPaneBackgroundUPP", carbon_NewControlUserPaneBackgroundUPP, 4 | (UINT64_C(4) << 3), 0x77750, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneDrawUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7777c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneHitTestUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x777a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneTrackingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x777c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneIdleUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x777e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneKeyDownUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7780c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneActivateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77830, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneFocusUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77854, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlUserPaneBackgroundUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77878, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlEditTextValidationUPP", carbon_NewControlEditTextValidationUPP, 4 | (UINT64_C(4) << 3), 0x77a78, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlEditTextValidationUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77aa4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemUPP", carbon_NewDataBrowserItemUPP, 4 | (UINT64_C(4) << 3), 0x77af8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77b24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemDataUPP", carbon_NewDataBrowserItemDataUPP, 4 | (UINT64_C(4) << 3), 0x77b80, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemCompareUPP", carbon_NewDataBrowserItemCompareUPP, 4 | (UINT64_C(4) << 3), 0x77bac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemNotificationUPP", carbon_NewDataBrowserItemNotificationUPP, 4 | (UINT64_C(4) << 3), 0x77bd8,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserAddDragItemUPP", carbon_NewDataBrowserAddDragItemUPP, 4 | (UINT64_C(4) << 3), 0x77c04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserAcceptDragUPP", carbon_NewDataBrowserAcceptDragUPP, 4 | (UINT64_C(4) << 3), 0x77c30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserReceiveDragUPP", carbon_NewDataBrowserReceiveDragUPP, 4 | (UINT64_C(4) << 3), 0x77c5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserPostProcessDragUPP", carbon_NewDataBrowserPostProcessDragUPP, 4 | (UINT64_C(4) << 3), 0x77c88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserGetContextualMenuUPP", carbon_NewDataBrowserGetContextualMenuUPP, 4 | (UINT64_C(4) << 3), 0x77cb4,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserSelectContextualMenuUPP", carbon_NewDataBrowserSelectContextualMenuUPP, 4 | (UINT64_C(4) << 3),
     0x77ce4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemHelpContentUPP", carbon_NewDataBrowserItemHelpContentUPP, 4 | (UINT64_C(4) << 3), 0x77d14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemDataUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77d44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemCompareUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77d68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemNotificationUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77d8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserAddDragItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77db0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserAcceptDragUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77dd4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserReceiveDragUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77df8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserPostProcessDragUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77e1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserGetContextualMenuUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77e40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserSelectContextualMenuUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77e64,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemHelpContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x77e88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserDrawItemUPP", carbon_NewDataBrowserDrawItemUPP, 4 | (UINT64_C(4) << 3), 0x78154, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserEditItemUPP", carbon_NewDataBrowserEditItemUPP, 4 | (UINT64_C(4) << 3), 0x78184, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserHitTestUPP", carbon_NewDataBrowserHitTestUPP, 4 | (UINT64_C(4) << 3), 0x781b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserTrackingUPP", carbon_NewDataBrowserTrackingUPP, 4 | (UINT64_C(4) << 3), 0x781e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemDragRgnUPP", carbon_NewDataBrowserItemDragRgnUPP, 4 | (UINT64_C(4) << 3), 0x78214, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemAcceptDragUPP", carbon_NewDataBrowserItemAcceptDragUPP, 4 | (UINT64_C(4) << 3), 0x78244, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserItemReceiveDragUPP", carbon_NewDataBrowserItemReceiveDragUPP, 4 | (UINT64_C(4) << 3), 0x78274, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserDrawItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x782a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserEditItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x782c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserHitTestUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x782ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserTrackingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78310, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemDragRgnUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78334, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemAcceptDragUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78358, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserItemReceiveDragUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7837c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlActionUPP", carbon_NewControlActionUPP, 4 | (UINT64_C(4) << 3), 0x785d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlActionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78604, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlDefUPP", carbon_NewControlDefUPP, 4 | (UINT64_C(4) << 3), 0x78660, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlDefUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7868c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlKeyFilterUPP", carbon_NewControlKeyFilterUPP, 4 | (UINT64_C(4) << 3), 0x786f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlKeyFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7871c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlCNTLToCollectionUPP", carbon_NewControlCNTLToCollectionUPP, 4 | (UINT64_C(4) << 3), 0x78784, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlCNTLToCollectionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x787b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewControlColorUPP", carbon_NewControlColorUPP, 4 | (UINT64_C(4) << 3), 0x78858, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeControlColorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78884, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserGetSetItemDataUPP", carbon_NewDataBrowserGetSetItemDataUPP, 4 | (UINT64_C(4) << 3), 0x788ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserCompareUPP", carbon_NewDataBrowserCompareUPP, 4 | (UINT64_C(4) << 3), 0x78918, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDataBrowserGetHelpContentUPP", carbon_NewDataBrowserGetHelpContentUPP, 4 | (UINT64_C(4) << 3), 0x78944, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserGetSetItemDataUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78974, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserCompareUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78998, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDataBrowserGetHelpContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x789bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebugComponentCallbackUPP", carbon_NewDebugComponentCallbackUPP, 4 | (UINT64_C(4) << 3), 0x78abc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDebugAssertOutputHandlerUPP", carbon_NewDebugAssertOutputHandlerUPP, 4 | (UINT64_C(4) << 3), 0x78ae8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebugComponentCallbackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78b18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDebugAssertOutputHandlerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78b3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewModalFilterUPP", carbon_NewModalFilterUPP, 4 | (UINT64_C(4) << 3), 0x78c08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewModalFilterYDUPP", carbon_NewModalFilterYDUPP, 4 | (UINT64_C(4) << 3), 0x78c34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewUserItemUPP", carbon_NewUserItemUPP, 4 | (UINT64_C(4) << 3), 0x78c60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeModalFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78c8c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeModalFilterYDUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78cb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUserItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78cd4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMNotificationUPP", carbon_NewDMNotificationUPP, 4 | (UINT64_C(4) << 3), 0x78db8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMExtendedNotificationUPP", carbon_NewDMExtendedNotificationUPP, 4 | (UINT64_C(4) << 3), 0x78de4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMComponentListIteratorUPP", carbon_NewDMComponentListIteratorUPP, 4 | (UINT64_C(4) << 3), 0x78e10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMDisplayModeListIteratorUPP", carbon_NewDMDisplayModeListIteratorUPP, 4 | (UINT64_C(4) << 3), 0x78e3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMProfileListIteratorUPP", carbon_NewDMProfileListIteratorUPP, 4 | (UINT64_C(4) << 3), 0x78e68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDMDisplayListIteratorUPP", carbon_NewDMDisplayListIteratorUPP, 4 | (UINT64_C(4) << 3), 0x78e94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMNotificationUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78ec0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMExtendedNotificationUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78ee4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMComponentListIteratorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78f08, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMDisplayModeListIteratorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78f2c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMProfileListIteratorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78f50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDMDisplayListIteratorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x78f74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDragTrackingHandlerUPP", carbon_NewDragTrackingHandlerUPP, 4 | (UINT64_C(4) << 3), 0x790e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDragReceiveHandlerUPP", carbon_NewDragReceiveHandlerUPP, 4 | (UINT64_C(4) << 3), 0x7910c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragTrackingHandlerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79138, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragReceiveHandlerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7915c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDragSendDataUPP", carbon_NewDragSendDataUPP, 4 | (UINT64_C(4) << 3), 0x79200, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDragInputUPP", carbon_NewDragInputUPP, 4 | (UINT64_C(4) << 3), 0x7922c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDragDrawingUPP", carbon_NewDragDrawingUPP, 4 | (UINT64_C(4) << 3), 0x79258, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragSendDataUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79288, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragInputUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x792ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragDrawingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x792d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewIOCompletionUPP", carbon_NewIOCompletionUPP, 4 | (UINT64_C(4) << 3), 0x793d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeIOCompletionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79408, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewFolderManagerNotificationUPP", carbon_NewFolderManagerNotificationUPP, 4 | (UINT64_C(4) << 3), 0x794f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeFolderManagerNotificationUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79520, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSelectorFunctionUPP", carbon_NewSelectorFunctionUPP, 4 | (UINT64_C(4) << 3), 0x7957c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSelectorFunctionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x795a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHRWasURLVisitedUPP", carbon_NewHRWasURLVisitedUPP, 4 | (UINT64_C(4) << 3), 0x79608, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHRNewURLUPP", carbon_NewHRNewURLUPP, 4 | (UINT64_C(4) << 3), 0x79638, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHRURLToFSSpecUPP", carbon_NewHRURLToFSSpecUPP, 4 | (UINT64_C(4) << 3), 0x79668, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRWasURLVisitedUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7969c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRNewURLUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x796c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHRURLToFSSpecUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x796ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewIconActionUPP", carbon_NewIconActionUPP, 4 | (UINT64_C(4) << 3), 0x7985c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewIconGetterUPP", carbon_NewIconGetterUPP, 4 | (UINT64_C(4) << 3), 0x79888, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeIconActionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x798b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeIconGetterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x798d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewKCCallbackUPP", carbon_NewKCCallbackUPP, 4 | (UINT64_C(4) << 3), 0x79970, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeKCCallbackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7999c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewListSearchUPP", carbon_NewListSearchUPP, 4 | (UINT64_C(4) << 3), 0x799f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewListClickLoopUPP", carbon_NewListClickLoopUPP, 4 | (UINT64_C(4) << 3), 0x79a24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewListDefUPP", carbon_NewListDefUPP, 4 | (UINT64_C(4) << 3), 0x79a50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeListSearchUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79a80, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeListClickLoopUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79aa4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeListDefUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79ac8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHMControlContentUPP", carbon_NewHMControlContentUPP, 4 | (UINT64_C(4) << 3), 0x79bb8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHMWindowContentUPP", carbon_NewHMWindowContentUPP, 4 | (UINT64_C(4) << 3), 0x79be8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHMMenuTitleContentUPP", carbon_NewHMMenuTitleContentUPP, 4 | (UINT64_C(4) << 3), 0x79c18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHMMenuItemContentUPP", carbon_NewHMMenuItemContentUPP, 4 | (UINT64_C(4) << 3), 0x79c44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHMControlContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79c70, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHMWindowContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79c94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHMMenuTitleContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79cb8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHMMenuItemContentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79cdc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewGrowZoneUPP", carbon_NewGrowZoneUPP, 4 | (UINT64_C(4) << 3), 0x79e48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPurgeUPP", carbon_NewPurgeUPP, 4 | (UINT64_C(4) << 3), 0x79e74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewUserFnUPP", carbon_NewUserFnUPP, 4 | (UINT64_C(4) << 3), 0x79ea0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeGrowZoneUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79ed0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePurgeUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79ef4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUserFnUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x79f18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTXNFindUPP", carbon_NewTXNFindUPP, 4 | (UINT64_C(4) << 3), 0x79fd0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTXNActionKeyMapperUPP", carbon_NewTXNActionKeyMapperUPP, 4 | (UINT64_C(4) << 3), 0x7a000, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTXNFindUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a02c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTXNActionKeyMapperUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a050, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTXNIncomingDataFilterUPP", carbon_NewTXNIncomingDataFilterUPP, 4 | (UINT64_C(4) << 3), 0x7a124, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTXNIncomingDataFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a154, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewWindowDefUPP", carbon_NewWindowDefUPP, 4 | (UINT64_C(4) << 3), 0x7a1e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewWindowPaintUPP", carbon_NewWindowPaintUPP, 4 | (UINT64_C(4) << 3), 0x7a20c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeWindowDefUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a23c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeWindowPaintUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a260, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewMenuDefUPP", carbon_NewMenuDefUPP, 4 | (UINT64_C(4) << 3), 0x7a310, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeMenuDefUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a340, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewNavEventUPP", carbon_NewNavEventUPP, 4 | (UINT64_C(4) << 3), 0x7a3ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNavPreviewUPP", carbon_NewNavPreviewUPP, 4 | (UINT64_C(4) << 3), 0x7a3d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNavObjectFilterUPP", carbon_NewNavObjectFilterUPP, 4 | (UINT64_C(4) << 3), 0x7a404, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNavEventUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a430, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNavPreviewUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a454, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNavObjectFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a478, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewNMUPP", carbon_NewNMUPP, 4 | (UINT64_C(4) << 3), 0x7a55c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNMUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a588, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNSLURLFilterUPP", carbon_NewNSLURLFilterUPP, 4 | (UINT64_C(4) << 3), 0x7a5dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNSLEventUPP", carbon_NewNSLEventUPP, 4 | (UINT64_C(4) << 3), 0x7a608, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNSLURLFilterUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a634, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNSLEventUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a658, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewNSLMgrNotifyUPP", carbon_NewNSLMgrNotifyUPP, 4 | (UINT64_C(4) << 3), 0x7a6f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNSLClientNotifyUPP", carbon_NewNSLClientNotifyUPP, 4 | (UINT64_C(4) << 3), 0x7a720, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNSLMgrNotifyUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a74c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNSLClientNotifyUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a770, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSACreateAppleEventUPP", carbon_NewOSACreateAppleEventUPP, 4 | (UINT64_C(4) << 3), 0x7a7f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSASendUPP", carbon_NewOSASendUPP, 4 | (UINT64_C(4) << 3), 0x7a824, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSACreateAppleEventUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a854, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSASendUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a878, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewOSAActiveUPP", carbon_NewOSAActiveUPP, 4 | (UINT64_C(4) << 3), 0x7a95c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeOSAActiveUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7a988, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDeferredTaskUPP", carbon_NewDeferredTaskUPP, 4 | (UINT64_C(4) << 3), 0x7a9e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDeferredTaskUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7aa10, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewInitPickMethodUPP", carbon_NewInitPickMethodUPP, 4 | (UINT64_C(4) << 3), 0x7aa68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewRecordColorsUPP", carbon_NewRecordColorsUPP, 4 | (UINT64_C(4) << 3), 0x7aa94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCalcColorTableUPP", carbon_NewCalcColorTableUPP, 4 | (UINT64_C(4) << 3), 0x7aac0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDisposeColorPickMethodUPP", carbon_NewDisposeColorPickMethodUPP, 4 | (UINT64_C(4) << 3), 0x7aaec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeInitPickMethodUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ab18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeRecordColorsUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ab3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCalcColorTableUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ab60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDisposeColorPickMethodUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ab84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewPMItemUPP", carbon_NewPMItemUPP, 4 | (UINT64_C(4) << 3), 0x7aca0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPMPrintDialogInitUPP", carbon_NewPMPrintDialogInitUPP, 4 | (UINT64_C(4) << 3), 0x7accc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewPMPageSetupDialogInitUPP", carbon_NewPMPageSetupDialogInitUPP, 4 | (UINT64_C(4) << 3), 0x7acf8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewPMSheetDoneUPP", carbon_NewPMSheetDoneUPP, 4 | (UINT64_C(4) << 3), 0x7ad24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMItemUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ad50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMPrintDialogInitUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ad74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMPageSetupDialogInitUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ad98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMSheetDoneUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7adbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewPMIdleUPP", carbon_NewPMIdleUPP, 4 | (UINT64_C(4) << 3), 0x7aec4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMIdleUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7aef0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSleepQUPP", carbon_NewSleepQUPP, 4 | (UINT64_C(4) << 3), 0x7af3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHDSpindownUPP", carbon_NewHDSpindownUPP, 4 | (UINT64_C(4) << 3), 0x7af6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPMgrStateChangeUPP", carbon_NewPMgrStateChangeUPP, 4 | (UINT64_C(4) << 3), 0x7af98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSleepQUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7afc4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHDSpindownUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7afe8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposePMgrStateChangeUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b00c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewQDTextUPP", carbon_NewQDTextUPP, 4 | (UINT64_C(4) << 3), 0x7b0d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDLineUPP", carbon_NewQDLineUPP, 4 | (UINT64_C(4) << 3), 0x7b100, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDRectUPP", carbon_NewQDRectUPP, 4 | (UINT64_C(4) << 3), 0x7b12c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDRRectUPP", carbon_NewQDRRectUPP, 4 | (UINT64_C(4) << 3), 0x7b158, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDOvalUPP", carbon_NewQDOvalUPP, 4 | (UINT64_C(4) << 3), 0x7b184, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDArcUPP", carbon_NewQDArcUPP, 4 | (UINT64_C(4) << 3), 0x7b1b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDPolyUPP", carbon_NewQDPolyUPP, 4 | (UINT64_C(4) << 3), 0x7b1dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDRgnUPP", carbon_NewQDRgnUPP, 4 | (UINT64_C(4) << 3), 0x7b208, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDBitsUPP", carbon_NewQDBitsUPP, 4 | (UINT64_C(4) << 3), 0x7b234, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDCommentUPP", carbon_NewQDCommentUPP, 4 | (UINT64_C(4) << 3), 0x7b264, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDTxMeasUPP", carbon_NewQDTxMeasUPP, 4 | (UINT64_C(4) << 3), 0x7b290, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDGetPicUPP", carbon_NewQDGetPicUPP, 4 | (UINT64_C(4) << 3), 0x7b2c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDPutPicUPP", carbon_NewQDPutPicUPP, 4 | (UINT64_C(4) << 3), 0x7b2ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDOpcodeUPP", carbon_NewQDOpcodeUPP, 4 | (UINT64_C(4) << 3), 0x7b318, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDStdGlyphsUPP", carbon_NewQDStdGlyphsUPP, 4 | (UINT64_C(4) << 3), 0x7b344, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewQDJShieldCursorUPP", carbon_NewQDJShieldCursorUPP, 4 | (UINT64_C(4) << 3), 0x7b370, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDTextUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b39c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDLineUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b3c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDRectUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b3e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDRRectUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b408, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDOvalUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b42c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDArcUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b450, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDPolyUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b474, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDRgnUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b498, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDBitsUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b4bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDCommentUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b4e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDTxMeasUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b504, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDGetPicUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b528, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDPutPicUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b54c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDOpcodeUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b570, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDStdGlyphsUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b594, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeQDJShieldCursorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7b5b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDragGrayRgnUPP", carbon_NewDragGrayRgnUPP, 4 | (UINT64_C(4) << 3), 0x7b9ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewColorSearchUPP", carbon_NewColorSearchUPP, 4 | (UINT64_C(4) << 3), 0x7b9d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewColorComplementUPP", carbon_NewColorComplementUPP, 4 | (UINT64_C(4) << 3), 0x7ba04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDragGrayRgnUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ba30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeColorSearchUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ba54, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeColorComplementUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ba78, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewDeviceLoopDrawingUPP", carbon_NewDeviceLoopDrawingUPP, 4 | (UINT64_C(4) << 3), 0x7bb3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDeviceLoopDrawingUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bb68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewRegionToRectsUPP", carbon_NewRegionToRectsUPP, 4 | (UINT64_C(4) << 3), 0x7bbcc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeRegionToRectsUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bbf8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewStyleRunDirectionUPP", carbon_NewStyleRunDirectionUPP, 4 | (UINT64_C(4) << 3), 0x7bc5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeStyleRunDirectionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bc88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewResErrUPP", carbon_NewResErrUPP, 4 | (UINT64_C(4) << 3), 0x7bcec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeResErrUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bd18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewScrapPromiseKeeperUPP", carbon_NewScrapPromiseKeeperUPP, 4 | (UINT64_C(4) << 3), 0x7bd6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeScrapPromiseKeeperUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bd98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSCSICallbackUPP", carbon_NewSCSICallbackUPP, 4 | (UINT64_C(4) << 3), 0x7bdf4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSCSICallbackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7be20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSRCallBackUPP", carbon_NewSRCallBackUPP, 4 | (UINT64_C(4) << 3), 0x7be74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSRCallBackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7bea0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechTextDoneUPP", carbon_NewSpeechTextDoneUPP, 4 | (UINT64_C(4) << 3), 0x7bef4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechDoneUPP", carbon_NewSpeechDoneUPP, 4 | (UINT64_C(4) << 3), 0x7bf24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechSyncUPP", carbon_NewSpeechSyncUPP, 4 | (UINT64_C(4) << 3), 0x7bf50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechErrorUPP", carbon_NewSpeechErrorUPP, 4 | (UINT64_C(4) << 3), 0x7bf7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechPhonemeUPP", carbon_NewSpeechPhonemeUPP, 4 | (UINT64_C(4) << 3), 0x7bfa8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSpeechWordUPP", carbon_NewSpeechWordUPP, 4 | (UINT64_C(4) << 3), 0x7bfd4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechTextDoneUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c000, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechDoneUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c024, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechSyncUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c048, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechErrorUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c06c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechPhonemeUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c090, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSpeechWordUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c0b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSndCallBackUPP", carbon_NewSndCallBackUPP, 4 | (UINT64_C(4) << 3), 0x7c24c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSndCallBackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c278, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewSoundParamUPP", carbon_NewSoundParamUPP, 4 | (UINT64_C(4) << 3), 0x7c2d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSoundConverterFillBufferDataUPP", carbon_NewSoundConverterFillBufferDataUPP, 4 | (UINT64_C(4) << 3), 0x7c300,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSIInterruptUPP", carbon_NewSIInterruptUPP, 4 | (UINT64_C(4) << 3), 0x7c32c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewSICompletionUPP", carbon_NewSICompletionUPP, 4 | (UINT64_C(4) << 3), 0x7c35c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSoundParamUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c388, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSoundConverterFillBufferDataUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c3ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSIInterruptUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c3d0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeSICompletionUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c3f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewHighHookUPP", carbon_NewHighHookUPP, 4 | (UINT64_C(4) << 3), 0x7c504, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewEOLHookUPP", carbon_NewEOLHookUPP, 4 | (UINT64_C(4) << 3), 0x7c530, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewCaretHookUPP", carbon_NewCaretHookUPP, 4 | (UINT64_C(4) << 3), 0x7c55c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewWidthHookUPP", carbon_NewWidthHookUPP, 4 | (UINT64_C(4) << 3), 0x7c588, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTextWidthHookUPP", carbon_NewTextWidthHookUPP, 4 | (UINT64_C(4) << 3), 0x7c5b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewNWidthHookUPP", carbon_NewNWidthHookUPP, 4 | (UINT64_C(4) << 3), 0x7c5e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewDrawHookUPP", carbon_NewDrawHookUPP, 4 | (UINT64_C(4) << 3), 0x7c60c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewHitTestHookUPP", carbon_NewHitTestHookUPP, 4 | (UINT64_C(4) << 3), 0x7c638, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTEFindWordUPP", carbon_NewTEFindWordUPP, 4 | (UINT64_C(4) << 3), 0x7c664, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTERecalcUPP", carbon_NewTERecalcUPP, 4 | (UINT64_C(4) << 3), 0x7c690, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTEDoTextUPP", carbon_NewTEDoTextUPP, 4 | (UINT64_C(4) << 3), 0x7c6bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewTEClickLoopUPP", carbon_NewTEClickLoopUPP, 4 | (UINT64_C(4) << 3), 0x7c6e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHighHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c718, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeEOLHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c73c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCaretHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c760, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeWidthHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c784, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTextWidthHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c7a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeNWidthHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c7cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeDrawHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c7f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeHitTestHookUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c814, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTEFindWordUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c838, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTERecalcUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c85c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTEDoTextUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c880, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTEClickLoopUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7c8a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTimerUPP", carbon_NewTimerUPP, 4 | (UINT64_C(4) << 3), 0x7cc54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTimerUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7cc84, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewGetScrapDataUPP", carbon_NewGetScrapDataUPP, 4 | (UINT64_C(4) << 3), 0x7ce2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeGetScrapDataUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7ce58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTSMTEPreUpdateUPP", carbon_NewTSMTEPreUpdateUPP, 4 | (UINT64_C(4) << 3), 0x7ceb8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTSMTEPostUpdateUPP", carbon_NewTSMTEPostUpdateUPP, 4 | (UINT64_C(4) << 3), 0x7cee4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTSMTEPreUpdateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7cf14, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeTSMTEPostUpdateUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7cf38, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewIndexToStringUPP", carbon_NewIndexToStringUPP, 4 | (UINT64_C(4) << 3), 0x7cfec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeIndexToStringUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7d018, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewUnicodeToTextFallbackUPP", carbon_NewUnicodeToTextFallbackUPP, 4 | (UINT64_C(4) << 3), 0x7d084, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DisposeUnicodeToTextFallbackUPP", ROMlib_carbon_dispose_descriptor, 0 | (UINT64_C(4) << 3), 0x7d0b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AppendDialogItemList", carbon_vector_AppendDialogItemList, ROMLIB_CARBON_PPC_FRAME, 0x56644, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewColorDialog", ROMlib_carbon_new_color_dialog, ROMLIB_CARBON_PPC_FRAME, 0x57ef0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AutoSizeDialog", ROMlib_carbon_auto_size_dialog, ROMLIB_CARBON_PPC_FRAME, 0x233, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"MoveDialogItem", ROMlib_carbon_move_dialog_item, ROMLIB_CARBON_PPC_FRAME, 0x277, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"SizeDialogItem", ROMlib_carbon_size_dialog_item, ROMLIB_CARBON_PPC_FRAME, 0x276, "AppearanceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CheckWindowPosition", carbon_vector_CheckWindowPosition, ROMLIB_CARBON_PPC_FRAME, 0x5a53c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTSMDocument", carbon_vector_NewTSMDocument, ROMLIB_CARBON_PPC_FRAME, 0xa6528, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DeleteTSMDocument", carbon_vector_DeleteTSMDocument, ROMLIB_CARBON_PPC_FRAME, 0xa6578, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SendAEFromTSMComponent", carbon_vector_SendAEFromTSMComponent, ROMLIB_CARBON_PPC_FRAME, 0xa673c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"OutlineMetrics", carbon_vector_OutlineMetrics, ROMLIB_CARBON_PPC_FRAME, 0xa8b40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ActivateTSMDocument", carbon_vector_ActivateTSMDocument, ROMLIB_CARBON_PPC_FRAME, 0xa65b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DeactivateTSMDocument", carbon_vector_DeactivateTSMDocument, ROMLIB_CARBON_PPC_FRAME, 0xa65f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FixTSMDocument", carbon_vector_FixTSMDocument, ROMLIB_CARBON_PPC_FRAME, 0xa662c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetServiceList", carbon_vector_GetServiceList, ROMLIB_CARBON_PPC_FRAME, 0xa6668, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenTextService", carbon_vector_OpenTextService, ROMLIB_CARBON_PPC_FRAME, 0xa66b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CloseTextService", carbon_vector_CloseTextService, ROMLIB_CARBON_PPC_FRAME, 0xa66fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDefaultInputMethod", carbon_vector_SetDefaultInputMethod, ROMLIB_CARBON_PPC_FRAME, 0xa6798, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDefaultInputMethod", carbon_vector_GetDefaultInputMethod, ROMLIB_CARBON_PPC_FRAME, 0xa67d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetTextServiceLanguage", carbon_vector_SetTextServiceLanguage, ROMLIB_CARBON_PPC_FRAME, 0xa6818, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTextServiceLanguage", carbon_vector_GetTextServiceLanguage, ROMLIB_CARBON_PPC_FRAME, 0xa6854, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UseInputWindow", carbon_vector_UseInputWindow, ROMLIB_CARBON_PPC_FRAME, 0xa6890, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DialogCut", carbon_vector_DialogCut, ROMLIB_CARBON_PPC_FRAME, 0xa872c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DialogPaste", carbon_vector_DialogPaste, ROMLIB_CARBON_PPC_FRAME, 0xa8760, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DialogCopy", carbon_vector_DialogCopy, ROMLIB_CARBON_PPC_FRAME, 0xa8794, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DialogDelete", carbon_vector_DialogDelete, ROMLIB_CARBON_PPC_FRAME, 0xa87c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetOutlinePreferred", carbon_vector_SetOutlinePreferred, ROMLIB_CARBON_PPC_FRAME, 0xa8ad8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetOutlinePreferred", carbon_vector_GetOutlinePreferred, ROMLIB_CARBON_PPC_FRAME, 0xa8b0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPreserveGlyph", carbon_vector_SetPreserveGlyph, ROMLIB_CARBON_PPC_FRAME, 0xa8bbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPreserveGlyph", carbon_vector_GetPreserveGlyph, ROMLIB_CARBON_PPC_FRAME, 0xa8bf0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetAntiAliasedTextEnabled", carbon_vector_SetAntiAliasedTextEnabled, ROMLIB_CARBON_PPC_FRAME, 0xa8c58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"IsAntiAliasedTextEnabled", carbon_vector_IsAntiAliasedTextEnabled, ROMLIB_CARBON_PPC_FRAME, 0xa8c98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDTextBounds", carbon_vector_QDTextBounds, ROMLIB_CARBON_PPC_FRAME, 0xa8cd4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FetchFontInfo", carbon_vector_FetchFontInfo, ROMLIB_CARBON_PPC_FRAME, 0xa8d10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewGestaltValue", carbon_vector_NewGestaltValue, ROMLIB_CARBON_PPC_FRAME, 0xa9d28, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewGestalt", carbon_romaw_NewGestalt, ROMLIB_CARBON_PPC_FRAME, 0x678, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"ReplaceGestalt", carbon_romaw_ReplaceGestalt, ROMLIB_CARBON_PPC_FRAME, 0x49f, "InterfaceLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"ReplaceGestaltValue", carbon_vector_ReplaceGestaltValue, ROMLIB_CARBON_PPC_FRAME, 0xa9d68, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetGestaltValue", carbon_vector_SetGestaltValue, ROMLIB_CARBON_PPC_FRAME, 0xa9da8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DeleteGestaltValue", carbon_vector_DeleteGestaltValue, ROMLIB_CARBON_PPC_FRAME, 0xa9de8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetFirstScreenDevice", carbon_vector_DMGetFirstScreenDevice, ROMLIB_CARBON_PPC_FRAME, 0xa9f74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetNextScreenDevice", carbon_vector_DMGetNextScreenDevice, ROMLIB_CARBON_PPC_FRAME, 0xa9fb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMDrawDesktopRect", carbon_vector_DMDrawDesktopRect, ROMLIB_CARBON_PPC_FRAME, 0xa9fec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMDrawDesktopRegion", carbon_vector_DMDrawDesktopRegion, ROMLIB_CARBON_PPC_FRAME, 0xaa020, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMBeginConfigureDisplays", carbon_vector_DMBeginConfigureDisplays, ROMLIB_CARBON_PPC_FRAME, 0xaa054, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMEndConfigureDisplays", carbon_vector_DMEndConfigureDisplays, ROMLIB_CARBON_PPC_FRAME, 0xaa090, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMMoveDisplay", carbon_vector_DMMoveDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa128, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMDisableDisplay", carbon_vector_DMDisableDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa174, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMEnableDisplay", carbon_vector_DMEnableDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa1b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMAddDisplay", carbon_vector_DMAddDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa0cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMCheckDisplayMode", carbon_vector_DMCheckDisplayMode, ROMLIB_CARBON_PPC_FRAME, 0xaa2c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewDisplay", carbon_vector_DMNewDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa6bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVPanelList", carbon_vector_DMNewAVPanelList, ROMLIB_CARBON_PPC_FRAME, 0xaa824, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVEngineList", carbon_vector_DMNewAVEngineList, ROMLIB_CARBON_PPC_FRAME, 0xaa880, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVPortListByDeviceAVID", carbon_vector_DMNewAVPortListByDeviceAVID, ROMLIB_CARBON_PPC_FRAME, 0xaabfc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMRemoveDisplay", carbon_vector_DMRemoveDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa1f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMSetMainDisplay", carbon_vector_DMSetMainDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa234, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSetDisplayMode", carbon_vector_DMSetDisplayMode, ROMLIB_CARBON_PPC_FRAME, 0xaa274, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDeskRegion", carbon_vector_DMGetDeskRegion, ROMLIB_CARBON_PPC_FRAME, 0xaa318, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMRegisterNotifyProc", carbon_vector_DMRegisterNotifyProc, ROMLIB_CARBON_PPC_FRAME, 0xaa354, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMRemoveNotifyProc", carbon_vector_DMRemoveNotifyProc, ROMLIB_CARBON_PPC_FRAME, 0xaa394, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMQDIsMirroringCapable", carbon_vector_DMQDIsMirroringCapable, ROMLIB_CARBON_PPC_FRAME, 0xaa3d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMCanMirrorNow", carbon_vector_DMCanMirrorNow, ROMLIB_CARBON_PPC_FRAME, 0xaa410, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMIsMirroringOn", carbon_vector_DMIsMirroringOn, ROMLIB_CARBON_PPC_FRAME, 0xaa44c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMMirrorDevices", carbon_vector_DMMirrorDevices, ROMLIB_CARBON_PPC_FRAME, 0xaa488, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMUnmirrorDevice", carbon_vector_DMUnmirrorDevice, ROMLIB_CARBON_PPC_FRAME, 0xaa4cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetNextMirroredDevice", carbon_vector_DMGetNextMirroredDevice, ROMLIB_CARBON_PPC_FRAME, 0xaa50c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMBlockMirroring", carbon_vector_DMBlockMirroring, ROMLIB_CARBON_PPC_FRAME, 0xaa54c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMUnblockMirroring", carbon_vector_DMUnblockMirroring, ROMLIB_CARBON_PPC_FRAME, 0xaa580, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDisplayIDByGDevice", carbon_vector_DMGetDisplayIDByGDevice, ROMLIB_CARBON_PPC_FRAME, 0xaa5b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetGDeviceByDisplayID", carbon_vector_DMGetGDeviceByDisplayID, ROMLIB_CARBON_PPC_FRAME, 0xaa5f8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSetDisplayComponent", carbon_vector_DMSetDisplayComponent, ROMLIB_CARBON_PPC_FRAME, 0xaa63c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDisplayComponent", carbon_vector_DMGetDisplayComponent, ROMLIB_CARBON_PPC_FRAME, 0xaa67c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMDisposeDisplay", carbon_vector_DMDisposeDisplay, ROMLIB_CARBON_PPC_FRAME, 0xaa718, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMResolveDisplayComponents", carbon_vector_DMResolveDisplayComponents, ROMLIB_CARBON_PPC_FRAME, 0xaa758, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMRegisterExtendedNotifyProc", carbon_vector_DMRegisterExtendedNotifyProc, ROMLIB_CARBON_PPC_FRAME, 0xaa78c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMRemoveExtendedNotifyProc", carbon_vector_DMRemoveExtendedNotifyProc, ROMLIB_CARBON_PPC_FRAME, 0xaa7d8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVDeviceList", carbon_vector_DMNewAVDeviceList, ROMLIB_CARBON_PPC_FRAME, 0xaa8dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVPortListByPortType", carbon_vector_DMNewAVPortListByPortType, ROMLIB_CARBON_PPC_FRAME, 0xaa92c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetIndexedComponentFromList", carbon_vector_DMGetIndexedComponentFromList, ROMLIB_CARBON_PPC_FRAME, 0xaa97c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMDisposeList", carbon_vector_DMDisposeList, ROMLIB_CARBON_PPC_FRAME, 0xaa9cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMGetNameByAVID", carbon_vector_DMGetNameByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaaa08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVIDByPortComponent", carbon_vector_DMNewAVIDByPortComponent, ROMLIB_CARBON_PPC_FRAME, 0xaaa4c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetPortComponentByAVID", carbon_vector_DMGetPortComponentByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaaa98, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSendDependentNotification", carbon_vector_DMSendDependentNotification, ROMLIB_CARBON_PPC_FRAME, 0xaaae4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMDisposeAVComponent", carbon_vector_DMDisposeAVComponent, ROMLIB_CARBON_PPC_FRAME, 0xaab30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSaveScreenPrefs", carbon_vector_DMSaveScreenPrefs, ROMLIB_CARBON_PPC_FRAME, 0xaab6c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewAVIDByDeviceComponent", carbon_vector_DMNewAVIDByDeviceComponent, ROMLIB_CARBON_PPC_FRAME, 0xaabb0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDeviceComponentByAVID", carbon_vector_DMGetDeviceComponentByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaac50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMNewDisplayModeList", carbon_vector_DMNewDisplayModeList, ROMLIB_CARBON_PPC_FRAME, 0xaac9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetIndexedDisplayModeFromList", carbon_vector_DMGetIndexedDisplayModeFromList, ROMLIB_CARBON_PPC_FRAME, 0xaacec,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DMGetGraphicInfoByAVID", carbon_vector_DMGetGraphicInfoByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaad3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetAVPowerState", carbon_vector_DMGetAVPowerState, ROMLIB_CARBON_PPC_FRAME, 0xaad88, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSetAVPowerState", carbon_vector_DMSetAVPowerState, ROMLIB_CARBON_PPC_FRAME, 0xaadcc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDeviceAVIDByPortAVID", carbon_vector_DMGetDeviceAVIDByPortAVID, ROMLIB_CARBON_PPC_FRAME, 0xaae18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetEnableByAVID", carbon_vector_DMGetEnableByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaae58, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMSetEnableByAVID", carbon_vector_DMSetEnableByAVID, ROMLIB_CARBON_PPC_FRAME, 0xaae9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMGetDisplayMode", carbon_vector_DMGetDisplayMode, ROMLIB_CARBON_PPC_FRAME, 0xaaee0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DMConfirmConfiguration", carbon_vector_DMConfirmConfiguration, ROMLIB_CARBON_PPC_FRAME, 0xaaf20, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LockPixels", carbon_vector_LockPixels, ROMLIB_CARBON_PPC_FRAME, 0xaafc0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnlockPixels", carbon_vector_UnlockPixels, ROMLIB_CARBON_PPC_FRAME, 0xab000, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeGWorld", carbon_vector_DisposeGWorld, ROMLIB_CARBON_PPC_FRAME, 0xab08c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetGWorld", carbon_vector_SetGWorld, ROMLIB_CARBON_PPC_FRAME, 0xab100, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CTabChanged", carbon_vector_CTabChanged, ROMLIB_CARBON_PPC_FRAME, 0xab13c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PixPatChanged", carbon_vector_PixPatChanged, ROMLIB_CARBON_PPC_FRAME, 0xab174, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PortChanged", carbon_vector_PortChanged, ROMLIB_CARBON_PPC_FRAME, 0xab1ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GDeviceChanged", carbon_vector_GDeviceChanged, ROMLIB_CARBON_PPC_FRAME, 0xab1e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AllowPurgePixels", carbon_vector_AllowPurgePixels, ROMLIB_CARBON_PPC_FRAME, 0xab21c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NoPurgePixels", carbon_vector_NoPurgePixels, ROMLIB_CARBON_PPC_FRAME, 0xab254, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPixelsState", carbon_vector_SetPixelsState, ROMLIB_CARBON_PPC_FRAME, 0xab2c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewScreenBuffer", carbon_vector_NewScreenBuffer, ROMLIB_CARBON_PPC_FRAME, 0xab340, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeScreenBuffer", carbon_vector_DisposeScreenBuffer, ROMLIB_CARBON_PPC_FRAME, 0xab390, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDDone", carbon_vector_QDDone, ROMLIB_CARBON_PPC_FRAME, 0xab404, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OffscreenVersion", carbon_vector_OffscreenVersion, ROMLIB_CARBON_PPC_FRAME, 0xab444, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewTempScreenBuffer", carbon_vector_NewTempScreenBuffer, ROMLIB_CARBON_PPC_FRAME, 0xab478, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"PixMap32Bit", carbon_vector_PixMap32Bit, ROMLIB_CARBON_PPC_FRAME, 0xab4c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPortCustomXFerProc", carbon_vector_GetPortCustomXFerProc, ROMLIB_CARBON_PPC_FRAME, 0xadcd8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPortCustomXFerProc", carbon_vector_SetPortCustomXFerProc, ROMLIB_CARBON_PPC_FRAME, 0xadd28, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"OpenCursorComponent", carbon_vector_OpenCursorComponent, ROMLIB_CARBON_PPC_FRAME, 0xadd78, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CloseCursorComponent", carbon_vector_CloseCursorComponent, ROMLIB_CARBON_PPC_FRAME, 0xaddbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetCursorComponent", carbon_vector_SetCursorComponent, ROMLIB_CARBON_PPC_FRAME, 0xaddfc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CursorComponentChanged", carbon_vector_CursorComponentChanged, ROMLIB_CARBON_PPC_FRAME, 0xade3c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CursorComponentSetData", carbon_vector_CursorComponentSetData, ROMLIB_CARBON_PPC_FRAME, 0xade7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"NewAlias", carbon_vector_NewAlias, ROMLIB_CARBON_PPC_FRAME, 0xadec0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewAliasMinimal", carbon_vector_NewAliasMinimal, ROMLIB_CARBON_PPC_FRAME, 0xadf04, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewAliasMinimalFromFullPath", carbon_vector_NewAliasMinimalFromFullPath, ROMLIB_CARBON_PPC_FRAME, 0xadf44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ResolveAlias", carbon_vector_ResolveAlias, ROMLIB_CARBON_PPC_FRAME, 0xadf98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetAliasInfo", carbon_vector_GetAliasInfo, ROMLIB_CARBON_PPC_FRAME, 0xadfe4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSNewAlias", carbon_FSNewAlias, ROMLIB_CARBON_PPC_FRAME, 0x3c5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSNewAliasMinimal", carbon_FSNewAliasMinimal, ROMLIB_CARBON_PPC_FRAME, 0x3d14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSIsAliasFile", carbon_FSIsAliasFile, ROMLIB_CARBON_PPC_FRAME, 0x3d70, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSResolveAlias", carbon_FSResolveAlias, ROMLIB_CARBON_PPC_FRAME, 0x3f0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSResolveAliasWithMountFlags", carbon_FSResolveAliasWithMountFlags, ROMLIB_CARBON_PPC_FRAME, 0x3e38, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSResolveAliasFile", carbon_FSResolveAliasFile, ROMLIB_CARBON_PPC_FRAME, 0x3fdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSResolveAliasFileWithMountFlags", carbon_FSResolveAliasFileWithMountFlags, ROMLIB_CARBON_PPC_FRAME, 0x3f34, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSFollowFinderAlias", carbon_FSFollowFinderAlias, ROMLIB_CARBON_PPC_FRAME, 0x4008, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSUpdateAlias", carbon_FSUpdateAlias, ROMLIB_CARBON_PPC_FRAME, 0x410c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsAliasFile", carbon_vector_IsAliasFile, ROMLIB_CARBON_PPC_FRAME, 0xae028, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ResolveAliasWithMountFlags", carbon_vector_ResolveAliasWithMountFlags, ROMLIB_CARBON_PPC_FRAME, 0xae06c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ResolveAliasFile", carbon_vector_ResolveAliasFile, ROMLIB_CARBON_PPC_FRAME, 0xae0bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ResolveAliasFileWithMountFlags", carbon_vector_ResolveAliasFileWithMountFlags, ROMLIB_CARBON_PPC_FRAME, 0xae108,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ResolveAliasFileWithMountFlagsNoUI", carbon_ResolveAliasFileWithMountFlagsNoUI, ROMLIB_CARBON_PPC_FRAME, 0x3c08,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FollowFinderAlias", carbon_vector_FollowFinderAlias, ROMLIB_CARBON_PPC_FRAME, 0xae158, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"UpdateAlias", carbon_vector_UpdateAlias, ROMLIB_CARBON_PPC_FRAME, 0xae1a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MatchAlias", carbon_vector_MatchAlias, ROMLIB_CARBON_PPC_FRAME, 0xae1f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MatchAliasNoUI", carbon_MatchAliasNoUI, ROMLIB_CARBON_PPC_FRAME, 0x3c34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempNewHandle", carbon_vector_TempNewHandle, ROMLIB_CARBON_PPC_FRAME, 0xae6a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempMaxMem", carbon_vector_TempMaxMem, ROMLIB_CARBON_PPC_FRAME, 0xae6dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempFreeMem", carbon_vector_TempFreeMem, ROMLIB_CARBON_PPC_FRAME, 0xae714, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempHLock", carbon_vector_TempHLock, ROMLIB_CARBON_PPC_FRAME, 0xaec34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempHUnlock", carbon_vector_TempHUnlock, ROMLIB_CARBON_PPC_FRAME, 0xaec6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TempDisposeHandle", carbon_vector_TempDisposeHandle, ROMLIB_CARBON_PPC_FRAME, 0xaeca4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TempTopMem", carbon_vector_TempTopMem, ROMLIB_CARBON_PPC_FRAME, 0xaecdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsMetric", carbon_vector_IsMetric, ROMLIB_CARBON_PPC_FRAME, 0xaefe0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCurrentProcess", carbon_vector_GetCurrentProcess, ROMLIB_CARBON_PPC_FRAME, 0xaf100, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFinderAddress", carbon_GetFinderAddress, ROMLIB_CARBON_PPC_FRAME, 0x97250, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNextProcess", carbon_vector_GetNextProcess, ROMLIB_CARBON_PPC_FRAME, 0xaf13c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetProcessInformation", carbon_vector_GetProcessInformation, ROMLIB_CARBON_PPC_FRAME, 0xaf178, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetFrontProcess", carbon_vector_SetFrontProcess, ROMLIB_CARBON_PPC_FRAME, 0xaf1b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SameProcess", carbon_vector_SameProcess, ROMLIB_CARBON_PPC_FRAME, 0xaf1f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseFolder", carbon_vector_ReleaseFolder, ROMLIB_CARBON_PPC_FRAME, 0xafa08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetFolderDescriptor", carbon_vector_GetFolderDescriptor, ROMLIB_CARBON_PPC_FRAME, 0xafab8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFolderTypes", carbon_vector_GetFolderTypes, ROMLIB_CARBON_PPC_FRAME, 0xafafc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RemoveFolderDescriptor", carbon_vector_RemoveFolderDescriptor, ROMLIB_CARBON_PPC_FRAME, 0xafb40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFolderName", carbon_vector_GetFolderName, ROMLIB_CARBON_PPC_FRAME, 0xafb7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddFolderRouting", carbon_vector_AddFolderRouting, ROMLIB_CARBON_PPC_FRAME, 0xafbcc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveFolderRouting", carbon_vector_RemoveFolderRouting, ROMLIB_CARBON_PPC_FRAME, 0xafc1c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FindFolderRouting", carbon_vector_FindFolderRouting, ROMLIB_CARBON_PPC_FRAME, 0xafc5c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetFolderRoutings", carbon_vector_GetFolderRoutings, ROMLIB_CARBON_PPC_FRAME, 0xafca8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InvalidateFolderDescriptorCache", carbon_vector_InvalidateFolderDescriptorCache, ROMLIB_CARBON_PPC_FRAME, 0xafcf4,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IdentifyFolder", carbon_vector_IdentifyFolder, ROMLIB_CARBON_PPC_FRAME, 0xafd38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FolderManagerRegisterNotificationProc", carbon_vector_FolderManagerRegisterNotificationProc,
     ROMLIB_CARBON_PPC_FRAME, 0xafd80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FolderManagerUnregisterNotificationProc", carbon_vector_FolderManagerUnregisterNotificationProc,
     ROMLIB_CARBON_PPC_FRAME, 0xafdc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FolderManagerRegisterCallNotificationProcs", carbon_vector_FolderManagerRegisterCallNotificationProcs,
     ROMLIB_CARBON_PPC_FRAME, 0xafe04, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FolderManagerRemoveAllEntriesForProcess", carbon_vector_FolderManagerRemoveAllEntriesForProcess,
     ROMLIB_CARBON_PPC_FRAME, 0xaff14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InitializeFolderManager", carbon_vector_InitializeFolderManager, ROMLIB_CARBON_PPC_FRAME, 0xaff48, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AVLInit", carbon_vector_AVLInit, ROMLIB_CARBON_PPC_FRAME, 0xaff78, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLDispose", carbon_vector_AVLDispose, ROMLIB_CARBON_PPC_FRAME, 0xaffcc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLWalk", carbon_vector_AVLWalk, ROMLIB_CARBON_PPC_FRAME, 0xb000c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLCount", carbon_vector_AVLCount, ROMLIB_CARBON_PPC_FRAME, 0xb0058, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLGetIndItem", carbon_vector_AVLGetIndItem, ROMLIB_CARBON_PPC_FRAME, 0xb0098, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLInsert", carbon_vector_AVLInsert, ROMLIB_CARBON_PPC_FRAME, 0xb00e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLRemove", carbon_vector_AVLRemove, ROMLIB_CARBON_PPC_FRAME, 0xb0124, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLFind", carbon_vector_AVLFind, ROMLIB_CARBON_PPC_FRAME, 0xb0170, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AVLGetRefcon", carbon_vector_AVLGetRefcon, ROMLIB_CARBON_PPC_FRAME, 0xb01bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpOpenResFile", carbon_vector_FSpOpenResFile, ROMLIB_CARBON_PPC_FRAME, 0xb0a20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCreateResFile", carbon_FSCreateResFile, ROMLIB_CARBON_PPC_FRAME, 0x66814, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSCreateResourceFile", carbon_FSCreateResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x66a50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSOpenResFile", carbon_FSOpenResFile, ROMLIB_CARBON_PPC_FRAME, 0x6693c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSOpenResourceFile", carbon_FSOpenResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x66cac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSResourceFileAlreadyOpen", carbon_FSResourceFileAlreadyOpen, ROMLIB_CARBON_PPC_FRAME, 0x669bc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSpResourceFileAlreadyOpen", carbon_FSpResourceFileAlreadyOpen, ROMLIB_CARBON_PPC_FRAME, 0x65f7c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSpCreateDataForkAsResourceFile", carbon_FSpCreateDataForkAsResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x3a5c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FSpOpenDataForkAsResourceFile", carbon_FSpOpenDataForkAsResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x3a528, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DetachResourceFile", carbon_DetachResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x66420, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertOverrideFile", carbon_InsertOverrideFile, ROMLIB_CARBON_PPC_FRAME, 0x6675c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertSystemOverrideFile", carbon_InsertSystemOverrideFile, ROMLIB_CARBON_PPC_FRAME, 0x667e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InsertResourceFile", carbon_InsertResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x6621c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpOpenOrphanResFile", carbon_FSpOpenOrphanResFile, ROMLIB_CARBON_PPC_FRAME, 0x6648c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetTopResourceFile", carbon_GetTopResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x66670, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNextResourceFile", carbon_GetNextResourceFile, ROMLIB_CARBON_PPC_FRAME, 0x666b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FSpCreateResFile", carbon_vector_FSpCreateResFile, ROMLIB_CARBON_PPC_FRAME, 0xb0a60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"ReadPartialResource", carbon_vector_ReadPartialResource, ROMLIB_CARBON_PPC_FRAME, 0xb0aa4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"WritePartialResource", carbon_vector_WritePartialResource, ROMLIB_CARBON_PPC_FRAME, 0xb0ae8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetResourceSize", carbon_vector_SetResourceSize, ROMLIB_CARBON_PPC_FRAME, 0xb0b2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNextFOND", carbon_vector_GetNextFOND, ROMLIB_CARBON_PPC_FRAME, 0xb0b64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetFontName", carbon_vector_GetFontName, ROMLIB_CARBON_PPC_FRAME, 0xa8928, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetFNum", carbon_vector_GetFNum, ROMLIB_CARBON_PPC_FRAME, 0xa895c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RealFont", carbon_vector_RealFont, ROMLIB_CARBON_PPC_FRAME, 0xa8990, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FMSwapFont", carbon_vector_FMSwapFont, ROMLIB_CARBON_PPC_FRAME, 0xa89d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetFScaleDisable", carbon_vector_SetFScaleDisable, ROMLIB_CARBON_PPC_FRAME, 0xa8a04, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"FontMetrics", carbon_vector_FontMetrics, ROMLIB_CARBON_PPC_FRAME, 0xa8a34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetFractEnable", carbon_vector_SetFractEnable, ROMLIB_CARBON_PPC_FRAME, 0xa8a64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPort", carbon_vector_SetPort, ROMLIB_CARBON_PPC_FRAME, 0xab574, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPort", carbon_vector_GetPort, ROMLIB_CARBON_PPC_FRAME, 0xab5a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GrafDevice", carbon_vector_GrafDevice, ROMLIB_CARBON_PPC_FRAME, 0xab5d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortBits", carbon_vector_SetPortBits, ROMLIB_CARBON_PPC_FRAME, 0xab604, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PortSize", carbon_vector_PortSize, ROMLIB_CARBON_PPC_FRAME, 0xab634, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MovePortTo", carbon_vector_MovePortTo, ROMLIB_CARBON_PPC_FRAME, 0xab668, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetOrigin", carbon_vector_SetOrigin, ROMLIB_CARBON_PPC_FRAME, 0xab69c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetClip", carbon_vector_SetClip, ROMLIB_CARBON_PPC_FRAME, 0xab6d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetClip", carbon_vector_GetClip, ROMLIB_CARBON_PPC_FRAME, 0xab700, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClipRect", carbon_vector_ClipRect, ROMLIB_CARBON_PPC_FRAME, 0xab730, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BackPat", carbon_vector_BackPat, ROMLIB_CARBON_PPC_FRAME, 0xab760, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InitCursor", carbon_vector_InitCursor, ROMLIB_CARBON_PPC_FRAME, 0xab790, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetCursor", carbon_vector_SetCursor, ROMLIB_CARBON_PPC_FRAME, 0xab7bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HideCursor", carbon_vector_HideCursor, ROMLIB_CARBON_PPC_FRAME, 0xab7ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ShowCursor", carbon_vector_ShowCursor, ROMLIB_CARBON_PPC_FRAME, 0xab818, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ObscureCursor", carbon_vector_ObscureCursor, ROMLIB_CARBON_PPC_FRAME, 0xab844, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HidePen", carbon_vector_HidePen, ROMLIB_CARBON_PPC_FRAME, 0xab870, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ShowPen", carbon_vector_ShowPen, ROMLIB_CARBON_PPC_FRAME, 0xab89c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPen", carbon_vector_GetPen, ROMLIB_CARBON_PPC_FRAME, 0xab8c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPenState", carbon_vector_GetPenState, ROMLIB_CARBON_PPC_FRAME, 0xab8f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPenState", carbon_vector_SetPenState, ROMLIB_CARBON_PPC_FRAME, 0xab928, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PenSize", carbon_vector_PenSize, ROMLIB_CARBON_PPC_FRAME, 0xab958, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PenMode", carbon_vector_PenMode, ROMLIB_CARBON_PPC_FRAME, 0xab98c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PenPat", carbon_vector_PenPat, ROMLIB_CARBON_PPC_FRAME, 0xab9bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PenNormal", carbon_vector_PenNormal, ROMLIB_CARBON_PPC_FRAME, 0xab9ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MoveTo", carbon_vector_MoveTo, ROMLIB_CARBON_PPC_FRAME, 0xaba18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Move", carbon_vector_Move, ROMLIB_CARBON_PPC_FRAME, 0xaba4c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LineTo", carbon_vector_LineTo, ROMLIB_CARBON_PPC_FRAME, 0xaba80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Line", carbon_vector_Line, ROMLIB_CARBON_PPC_FRAME, 0xabab4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ForeColor", carbon_vector_ForeColor, ROMLIB_CARBON_PPC_FRAME, 0xabae8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BackColor", carbon_vector_BackColor, ROMLIB_CARBON_PPC_FRAME, 0xabb18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ColorBit", carbon_vector_ColorBit, ROMLIB_CARBON_PPC_FRAME, 0xabb48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrameRect", carbon_vector_FrameRect, ROMLIB_CARBON_PPC_FRAME, 0xabb78, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintRect", carbon_vector_PaintRect, ROMLIB_CARBON_PPC_FRAME, 0xabba8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EraseRect", carbon_vector_EraseRect, ROMLIB_CARBON_PPC_FRAME, 0xabbd8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertRect", carbon_vector_InvertRect, ROMLIB_CARBON_PPC_FRAME, 0xabc08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillRect", carbon_vector_FillRect, ROMLIB_CARBON_PPC_FRAME, 0xabc38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrameOval", carbon_vector_FrameOval, ROMLIB_CARBON_PPC_FRAME, 0xabc6c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintOval", carbon_vector_PaintOval, ROMLIB_CARBON_PPC_FRAME, 0xabc9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EraseOval", carbon_vector_EraseOval, ROMLIB_CARBON_PPC_FRAME, 0xabccc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertOval", carbon_vector_InvertOval, ROMLIB_CARBON_PPC_FRAME, 0xabcfc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillOval", carbon_vector_FillOval, ROMLIB_CARBON_PPC_FRAME, 0xabd2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrameRoundRect", carbon_vector_FrameRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xabd60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintRoundRect", carbon_vector_PaintRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xabd98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EraseRoundRect", carbon_vector_EraseRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xabdd0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertRoundRect", carbon_vector_InvertRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xabe08, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillRoundRect", carbon_vector_FillRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xabe40, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrameArc", carbon_vector_FrameArc, ROMLIB_CARBON_PPC_FRAME, 0xabe7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintArc", carbon_vector_PaintArc, ROMLIB_CARBON_PPC_FRAME, 0xabeb4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EraseArc", carbon_vector_EraseArc, ROMLIB_CARBON_PPC_FRAME, 0xabeec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertArc", carbon_vector_InvertArc, ROMLIB_CARBON_PPC_FRAME, 0xabf24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillArc", carbon_vector_FillArc, ROMLIB_CARBON_PPC_FRAME, 0xabf5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewRgn", carbon_vector_NewRgn, ROMLIB_CARBON_PPC_FRAME, 0xabf98, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenRgn", carbon_vector_OpenRgn, ROMLIB_CARBON_PPC_FRAME, 0xabfc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CloseRgn", carbon_vector_CloseRgn, ROMLIB_CARBON_PPC_FRAME, 0xabff0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BitMapToRegion", carbon_vector_BitMapToRegion, ROMLIB_CARBON_PPC_FRAME, 0xac020, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeRgn", carbon_vector_DisposeRgn, ROMLIB_CARBON_PPC_FRAME, 0xac05c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyRgn", carbon_vector_CopyRgn, ROMLIB_CARBON_PPC_FRAME, 0xac08c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetEmptyRgn", carbon_vector_SetEmptyRgn, ROMLIB_CARBON_PPC_FRAME, 0xac0c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetRectRgn", carbon_vector_SetRectRgn, ROMLIB_CARBON_PPC_FRAME, 0xac0f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RectRgn", carbon_vector_RectRgn, ROMLIB_CARBON_PPC_FRAME, 0xac13c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OffsetRgn", carbon_vector_OffsetRgn, ROMLIB_CARBON_PPC_FRAME, 0xac170, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsetRgn", carbon_vector_InsetRgn, ROMLIB_CARBON_PPC_FRAME, 0xac1a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SectRgn", carbon_vector_SectRgn, ROMLIB_CARBON_PPC_FRAME, 0xac1e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnionRgn", carbon_vector_UnionRgn, ROMLIB_CARBON_PPC_FRAME, 0xac218, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DiffRgn", carbon_vector_DiffRgn, ROMLIB_CARBON_PPC_FRAME, 0xac250, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"XorRgn", carbon_vector_XorRgn, ROMLIB_CARBON_PPC_FRAME, 0xac288, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RectInRgn", carbon_vector_RectInRgn, ROMLIB_CARBON_PPC_FRAME, 0xac2c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EqualRgn", carbon_vector_EqualRgn, ROMLIB_CARBON_PPC_FRAME, 0xac2fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EmptyRgn", carbon_vector_EmptyRgn, ROMLIB_CARBON_PPC_FRAME, 0xac338, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FrameRgn", carbon_vector_FrameRgn, ROMLIB_CARBON_PPC_FRAME, 0xac370, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintRgn", carbon_vector_PaintRgn, ROMLIB_CARBON_PPC_FRAME, 0xac3a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"EraseRgn", carbon_vector_EraseRgn, ROMLIB_CARBON_PPC_FRAME, 0xac3d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertRgn", carbon_vector_InvertRgn, ROMLIB_CARBON_PPC_FRAME, 0xac400, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillRgn", carbon_vector_FillRgn, ROMLIB_CARBON_PPC_FRAME, 0xac430, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ScrollRect", carbon_vector_ScrollRect, ROMLIB_CARBON_PPC_FRAME, 0xac464, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyBits", carbon_vector_CopyBits, ROMLIB_CARBON_PPC_FRAME, 0xac4a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CalcMask", carbon_vector_CalcMask, ROMLIB_CARBON_PPC_FRAME, 0xac554, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyMask", carbon_vector_CopyMask, ROMLIB_CARBON_PPC_FRAME, 0xac5a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenPicture", carbon_vector_OpenPicture, ROMLIB_CARBON_PPC_FRAME, 0xac5ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PicComment", carbon_vector_PicComment, ROMLIB_CARBON_PPC_FRAME, 0xac620, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClosePicture", carbon_vector_ClosePicture, ROMLIB_CARBON_PPC_FRAME, 0xac658, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DrawPicture", carbon_vector_DrawPicture, ROMLIB_CARBON_PPC_FRAME, 0xac684, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"KillPicture", carbon_vector_KillPicture, ROMLIB_CARBON_PPC_FRAME, 0xac6b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenPoly", carbon_vector_OpenPoly, ROMLIB_CARBON_PPC_FRAME, 0xac6e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ClosePoly", carbon_vector_ClosePoly, ROMLIB_CARBON_PPC_FRAME, 0xac714, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"KillPoly", carbon_vector_KillPoly, ROMLIB_CARBON_PPC_FRAME, 0xac740, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OffsetPoly", carbon_vector_OffsetPoly, ROMLIB_CARBON_PPC_FRAME, 0xac770, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FramePoly", carbon_vector_FramePoly, ROMLIB_CARBON_PPC_FRAME, 0xac7a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PaintPoly", carbon_vector_PaintPoly, ROMLIB_CARBON_PPC_FRAME, 0xac7d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ErasePoly", carbon_vector_ErasePoly, ROMLIB_CARBON_PPC_FRAME, 0xac808, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertPoly", carbon_vector_InvertPoly, ROMLIB_CARBON_PPC_FRAME, 0xac838, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillPoly", carbon_vector_FillPoly, ROMLIB_CARBON_PPC_FRAME, 0xac868, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LocalToGlobal", carbon_vector_LocalToGlobal, ROMLIB_CARBON_PPC_FRAME, 0xac89c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GlobalToLocal", carbon_vector_GlobalToLocal, ROMLIB_CARBON_PPC_FRAME, 0xac8cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StuffHex", carbon_vector_StuffHex, ROMLIB_CARBON_PPC_FRAME, 0xac8fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPixel", carbon_vector_GetPixel, ROMLIB_CARBON_PPC_FRAME, 0xac930, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MapRgn", carbon_vector_MapRgn, ROMLIB_CARBON_PPC_FRAME, 0xac970, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MapPoly", carbon_vector_MapPoly, ROMLIB_CARBON_PPC_FRAME, 0xac9a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetStdProcs", carbon_vector_SetStdProcs, ROMLIB_CARBON_PPC_FRAME, 0xac9e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdRect", carbon_vector_StdRect, ROMLIB_CARBON_PPC_FRAME, 0xaca10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdRRect", carbon_vector_StdRRect, ROMLIB_CARBON_PPC_FRAME, 0xaca44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdOval", carbon_vector_StdOval, ROMLIB_CARBON_PPC_FRAME, 0xaca84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdArc", carbon_vector_StdArc, ROMLIB_CARBON_PPC_FRAME, 0xacab8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdPoly", carbon_vector_StdPoly, ROMLIB_CARBON_PPC_FRAME, 0xacaf8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdRgn", carbon_vector_StdRgn, ROMLIB_CARBON_PPC_FRAME, 0xacb2c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdBits", carbon_vector_StdBits, ROMLIB_CARBON_PPC_FRAME, 0xacb60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdComment", carbon_vector_StdComment, ROMLIB_CARBON_PPC_FRAME, 0xacba4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdGetPic", carbon_vector_StdGetPic, ROMLIB_CARBON_PPC_FRAME, 0xacbdc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdPutPic", carbon_vector_StdPutPic, ROMLIB_CARBON_PPC_FRAME, 0xacc10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdOpcode", carbon_vector_StdOpcode, ROMLIB_CARBON_PPC_FRAME, 0xacc44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPixMap", carbon_vector_NewPixMap, ROMLIB_CARBON_PPC_FRAME, 0xacd54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePixMap", carbon_vector_DisposePixMap, ROMLIB_CARBON_PPC_FRAME, 0xacd80, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyPixMap", carbon_vector_CopyPixMap, ROMLIB_CARBON_PPC_FRAME, 0xacdb0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewPixPat", carbon_vector_NewPixPat, ROMLIB_CARBON_PPC_FRAME, 0xacde4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePixPat", carbon_vector_DisposePixPat, ROMLIB_CARBON_PPC_FRAME, 0xace10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CopyPixPat", carbon_vector_CopyPixPat, ROMLIB_CARBON_PPC_FRAME, 0xace40, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PenPixPat", carbon_vector_PenPixPat, ROMLIB_CARBON_PPC_FRAME, 0xace74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"BackPixPat", carbon_vector_BackPixPat, ROMLIB_CARBON_PPC_FRAME, 0xacea4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPixPat", carbon_vector_GetPixPat, ROMLIB_CARBON_PPC_FRAME, 0xaced4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MakeRGBPat", carbon_vector_MakeRGBPat, ROMLIB_CARBON_PPC_FRAME, 0xacf0c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCRect", carbon_vector_FillCRect, ROMLIB_CARBON_PPC_FRAME, 0xacf40, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCOval", carbon_vector_FillCOval, ROMLIB_CARBON_PPC_FRAME, 0xacf74, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCRoundRect", carbon_vector_FillCRoundRect, ROMLIB_CARBON_PPC_FRAME, 0xacfa8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCArc", carbon_vector_FillCArc, ROMLIB_CARBON_PPC_FRAME, 0xacfe4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCRgn", carbon_vector_FillCRgn, ROMLIB_CARBON_PPC_FRAME, 0xad020, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"FillCPoly", carbon_vector_FillCPoly, ROMLIB_CARBON_PPC_FRAME, 0xad054, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RGBForeColor", carbon_vector_RGBForeColor, ROMLIB_CARBON_PPC_FRAME, 0xad088, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RGBBackColor", carbon_vector_RGBBackColor, ROMLIB_CARBON_PPC_FRAME, 0xad0b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetCPixel", carbon_vector_SetCPixel, ROMLIB_CARBON_PPC_FRAME, 0xad0e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPix", carbon_vector_SetPortPix, ROMLIB_CARBON_PPC_FRAME, 0xad120, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCPixel", carbon_vector_GetCPixel, ROMLIB_CARBON_PPC_FRAME, 0xad150, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetForeColor", carbon_vector_GetForeColor, ROMLIB_CARBON_PPC_FRAME, 0xad188, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetBackColor", carbon_vector_GetBackColor, ROMLIB_CARBON_PPC_FRAME, 0xad1b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenCPicture", carbon_vector_OpenCPicture, ROMLIB_CARBON_PPC_FRAME, 0xad290, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpColor", carbon_vector_OpColor, ROMLIB_CARBON_PPC_FRAME, 0xad2c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HiliteColor", carbon_vector_HiliteColor, ROMLIB_CARBON_PPC_FRAME, 0xad2f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCTable", carbon_vector_DisposeCTable, ROMLIB_CARBON_PPC_FRAME, 0xad324, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCTable", carbon_vector_GetCTable, ROMLIB_CARBON_PPC_FRAME, 0xad354, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCCursor", carbon_vector_GetCCursor, ROMLIB_CARBON_PPC_FRAME, 0xad38c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetCCursor", carbon_vector_SetCCursor, ROMLIB_CARBON_PPC_FRAME, 0xad3c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AllocCursor", carbon_vector_AllocCursor, ROMLIB_CARBON_PPC_FRAME, 0xad3f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeCCursor", carbon_vector_DisposeCCursor, ROMLIB_CARBON_PPC_FRAME, 0xad420, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetStdCProcs", carbon_vector_SetStdCProcs, ROMLIB_CARBON_PPC_FRAME, 0xad450, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMaxDevice", carbon_vector_GetMaxDevice, ROMLIB_CARBON_PPC_FRAME, 0xad480, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCTSeed", carbon_vector_GetCTSeed, ROMLIB_CARBON_PPC_FRAME, 0xad4b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetDeviceList", carbon_vector_GetDeviceList, ROMLIB_CARBON_PPC_FRAME, 0xad4e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMainDevice", carbon_vector_GetMainDevice, ROMLIB_CARBON_PPC_FRAME, 0xad510, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNextDevice", carbon_vector_GetNextDevice, ROMLIB_CARBON_PPC_FRAME, 0xad53c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TestDeviceAttribute", carbon_vector_TestDeviceAttribute, ROMLIB_CARBON_PPC_FRAME, 0xad570, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDeviceAttribute", carbon_vector_SetDeviceAttribute, ROMLIB_CARBON_PPC_FRAME, 0xad5ac, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"InitGDevice", carbon_vector_InitGDevice, ROMLIB_CARBON_PPC_FRAME, 0xad5e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewGDevice", carbon_vector_NewGDevice, ROMLIB_CARBON_PPC_FRAME, 0xad61c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposeGDevice", carbon_vector_DisposeGDevice, ROMLIB_CARBON_PPC_FRAME, 0xad658, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetGDevice", carbon_vector_SetGDevice, ROMLIB_CARBON_PPC_FRAME, 0xad688, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetGDevice", carbon_vector_GetGDevice, ROMLIB_CARBON_PPC_FRAME, 0xad6b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Color2Index", carbon_vector_Color2Index, ROMLIB_CARBON_PPC_FRAME, 0xad6e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Index2Color", carbon_vector_Index2Color, ROMLIB_CARBON_PPC_FRAME, 0xad718, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InvertColor", carbon_vector_InvertColor, ROMLIB_CARBON_PPC_FRAME, 0xad74c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RealColor", carbon_vector_RealColor, ROMLIB_CARBON_PPC_FRAME, 0xad77c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetSubTable", carbon_vector_GetSubTable, ROMLIB_CARBON_PPC_FRAME, 0xad7b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"MakeITable", carbon_vector_MakeITable, ROMLIB_CARBON_PPC_FRAME, 0xad7ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddSearch", carbon_vector_AddSearch, ROMLIB_CARBON_PPC_FRAME, 0xad824, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddComp", carbon_vector_AddComp, ROMLIB_CARBON_PPC_FRAME, 0xad854, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DelSearch", carbon_vector_DelSearch, ROMLIB_CARBON_PPC_FRAME, 0xad884, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DelComp", carbon_vector_DelComp, ROMLIB_CARBON_PPC_FRAME, 0xad8b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetClientID", carbon_vector_SetClientID, ROMLIB_CARBON_PPC_FRAME, 0xad8e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ProtectEntry", carbon_vector_ProtectEntry, ROMLIB_CARBON_PPC_FRAME, 0xad914, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReserveEntry", carbon_vector_ReserveEntry, ROMLIB_CARBON_PPC_FRAME, 0xad948, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetEntries", carbon_vector_SetEntries, ROMLIB_CARBON_PPC_FRAME, 0xad97c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SaveEntries", carbon_vector_SaveEntries, ROMLIB_CARBON_PPC_FRAME, 0xad9b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RestoreEntries", carbon_vector_RestoreEntries, ROMLIB_CARBON_PPC_FRAME, 0xad9ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDError", carbon_vector_QDError, ROMLIB_CARBON_PPC_FRAME, 0xada24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HandleToRgn", ROMlib_carbon_convert_region_handle, ROMLIB_CARBON_PPC_FRAME, 0x4ab8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RgnToHandle", ROMlib_carbon_convert_region_handle, ROMLIB_CARBON_PPC_FRAME, 0x4b04, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDSaveRegionBits", carbon_QDSaveRegionBits, ROMLIB_CARBON_PPC_FRAME, 0x71834, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDRestoreRegionBits", carbon_QDRestoreRegionBits, ROMLIB_CARBON_PPC_FRAME, 0x71940, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"QDDisposeRegionBits", carbon_QDDisposeRegionBits, ROMLIB_CARBON_PPC_FRAME, 0x71908, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CreateNewPort", ROMlib_carbon_create_port, ROMLIB_CARBON_PPC_FRAME, 0x74968, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DisposePort", ROMlib_carbon_dispose_port, ROMLIB_CARBON_PPC_FRAME, 0x749cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsValidPort", ROMlib_carbon_valid_port, ROMLIB_CARBON_PPC_FRAME, 0x4230, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPortPrintingReference", ROMlib_carbon_get_port_printing_reference, ROMLIB_CARBON_PPC_FRAME, 0x73bbc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPrintingReference", ROMlib_carbon_set_port_printing_reference, ROMLIB_CARBON_PPC_FRAME, 0x74548, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"QDRegionToRects", ROMlib_carbon_region_to_rects, ROMLIB_CARBON_PPC_FRAME, 0x0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNVersionInformation", carbon_TXNVersionInformation, ROMLIB_CARBON_PPC_FRAME, 0x308fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNDataSize", carbon_TXNDataSize, ROMLIB_CARBON_PPC_FRAME, 0x2f898, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetSelection", carbon_TXNGetSelection, ROMLIB_CARBON_PPC_FRAME, 0x2f334, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNIsSelectionEmpty", carbon_TXNIsSelectionEmpty, ROMLIB_CARBON_PPC_FRAME, 0x2f414, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetViewRect", carbon_TXNGetViewRect, ROMLIB_CARBON_PPC_FRAME, 0x2ff34, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetLineCount", carbon_TXNGetLineCount, ROMLIB_CARBON_PPC_FRAME, 0x30b30, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNIsObjectAttachedToWindow", carbon_TXNIsObjectAttachedToWindow, ROMLIB_CARBON_PPC_FRAME, 0x30264, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNIsObjectAttachedToSpecificWindow", carbon_TXNIsObjectAttachedToSpecificWindow, ROMLIB_CARBON_PPC_FRAME,
     0x302e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetChangeCount", carbon_TXNGetChangeCount, ROMLIB_CARBON_PPC_FRAME, 0x2fb70, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetActionChangeCount", carbon_TXNGetActionChangeCount, ROMLIB_CARBON_PPC_FRAME, 0x30c50, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNClearActionChangeCount", carbon_TXNClearActionChangeCount, ROMLIB_CARBON_PPC_FRAME, 0x30cd4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetDataFilter", carbon_TXNGetDataFilter, ROMLIB_CARBON_PPC_FRAME, 0x30dec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetDataFilter", carbon_TXNSetDataFilter, ROMLIB_CARBON_PPC_FRAME, 0x30d68, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetSleepTicks", carbon_TXNGetSleepTicks, ROMLIB_CARBON_PPC_FRAME, 0x2ed5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetSelection", carbon_TXNSetSelection, ROMLIB_CARBON_PPC_FRAME, 0x2f494, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCanUndo", carbon_TXNCanUndo, ROMLIB_CARBON_PPC_FRAME, 0x2ef44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCanRedo", carbon_TXNCanRedo, ROMLIB_CARBON_PPC_FRAME, 0x2f03c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNIsTyping", carbon_TXNIsTyping, ROMLIB_CARBON_PPC_FRAME, 0x30fec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetFontDefaults", carbon_TXNGetFontDefaults, ROMLIB_CARBON_PPC_FRAME, 0x3015c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetFontDefaults", carbon_TXNSetFontDefaults, ROMLIB_CARBON_PPC_FRAME, 0x300d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetFontMenuHandle", carbon_TXNGetFontMenuHandle, ROMLIB_CARBON_PPC_FRAME, 0x306c8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNNewFontMenuObject", carbon_TXNNewFontMenuObject, ROMLIB_CARBON_PPC_FRAME, 0x3063c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNDisposeFontMenuObject", carbon_TXNDisposeFontMenuObject, ROMLIB_CARBON_PPC_FRAME, 0x3075c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNPrepareFontMenu", carbon_TXNPrepareFontMenu, ROMLIB_CARBON_PPC_FRAME, 0x30868, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNDoFontMenuSelection", carbon_TXNDoFontMenuSelection, ROMLIB_CARBON_PPC_FRAME, 0x307dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNSelectAll", carbon_TXNSelectAll, ROMLIB_CARBON_PPC_FRAME, 0x2eb48, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNEmptyUndoStack", carbon_TXNEmptyUndoStack, ROMLIB_CARBON_PPC_FRAME, 0x30efc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNForceUpdate", carbon_TXNForceUpdate, ROMLIB_CARBON_PPC_FRAME, 0x2ecf8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetBackground", carbon_TXNSetBackground, ROMLIB_CARBON_PPC_FRAME, 0x3051c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNDraw", carbon_TXNDraw, ROMLIB_CARBON_PPC_FRAME, 0x2ec84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNFocus", carbon_TXNFocus, ROMLIB_CARBON_PPC_FRAME, 0x2ebac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNEchoMode", carbon_TXNEchoMode, ROMLIB_CARBON_PPC_FRAME, 0x305b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNUndo", carbon_TXNUndo, ROMLIB_CARBON_PPC_FRAME, 0x2efd8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNRedo", carbon_TXNRedo, ROMLIB_CARBON_PPC_FRAME, 0x2f0d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNShowSelection", carbon_TXNShowSelection, ROMLIB_CARBON_PPC_FRAME, 0x2f3a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetViewRect", carbon_TXNSetViewRect, ROMLIB_CARBON_PPC_FRAME, 0x2ffa8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNOffsetToPoint", carbon_TXNOffsetToPoint, ROMLIB_CARBON_PPC_FRAME, 0x30a18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPointToOffset", carbon_TXNPointToOffset, ROMLIB_CARBON_PPC_FRAME, 0x3097c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCountRunsInRange", carbon_TXNCountRunsInRange, ROMLIB_CARBON_PPC_FRAME, 0x2f758, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetIndexedRunInfoFromRange", carbon_TXNGetIndexedRunInfoFromRange, ROMLIB_CARBON_PPC_FRAME, 0x2f7e4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetData", carbon_TXNGetData, ROMLIB_CARBON_PPC_FRAME, 0x2f918, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNActivate", carbon_TXNActivate, ROMLIB_CARBON_PPC_FRAME, 0x30498, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCountElements", carbon_TXNCountElements, ROMLIB_CARBON_PPC_FRAME, 0x3106c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNInitTextension", carbon_TXNInitTextension, ROMLIB_CARBON_PPC_FRAME, 0x2e91c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNTerminateTextension", carbon_TXNTerminateTextension, ROMLIB_CARBON_PPC_FRAME, 0x2e9a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNNewObject", carbon_TXNNewObject, ROMLIB_CARBON_PPC_FRAME, 0x2e704, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNFind", carbon_TXNFind, ROMLIB_CARBON_PPC_FRAME, 0x3001c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNIsScrapPastable", carbon_TXNIsScrapPastable, ROMLIB_CARBON_PPC_FRAME, 0x2fe14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNConvertToPublicScrap", carbon_TXNConvertToPublicScrap, ROMLIB_CARBON_PPC_FRAME, 0x2fe74, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNConvertFromPublicScrap", carbon_TXNConvertFromPublicScrap, ROMLIB_CARBON_PPC_FRAME, 0x2fed4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNFindElementByIndex", carbon_TXNFindElementByIndex, ROMLIB_CARBON_PPC_FRAME, 0x31100, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNUpdate", carbon_TXNUpdate, ROMLIB_CARBON_PPC_FRAME, 0x2ec20, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNResizeFrame", carbon_TXNResizeFrame, ROMLIB_CARBON_PPC_FRAME, 0x2e824, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNZoomWindow", carbon_TXNZoomWindow, ROMLIB_CARBON_PPC_FRAME, 0x2eed0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetFrameBounds", carbon_TXNSetFrameBounds, ROMLIB_CARBON_PPC_FRAME, 0x2e898, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNAdjustCursor", carbon_TXNAdjustCursor, ROMLIB_CARBON_PPC_FRAME, 0x2ea60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNClear", carbon_TXNClear, ROMLIB_CARBON_PPC_FRAME, 0x2f2b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCut", carbon_TXNCut, ROMLIB_CARBON_PPC_FRAME, 0x2f134, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNCopy", carbon_TXNCopy, ROMLIB_CARBON_PPC_FRAME, 0x2f1b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPaste", carbon_TXNPaste, ROMLIB_CARBON_PPC_FRAME, 0x2f234, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGrowWindow", carbon_TXNGrowWindow, ROMLIB_CARBON_PPC_FRAME, 0x2ee5c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNAttachObjectToWindow", carbon_TXNAttachObjectToWindow, ROMLIB_CARBON_PPC_FRAME, 0x301e0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetLineMetrics", carbon_TXNGetLineMetrics, ROMLIB_CARBON_PPC_FRAME, 0x30bc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetReferencedData", carbon_TXNGetReferencedData, ROMLIB_CARBON_PPC_FRAME, 0x30e70, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNCountLinesToPrint", carbon_TXNCountLinesToPrint, ROMLIB_CARBON_PPC_FRAME, 0x3139c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNDrawInRectangle", carbon_TXNDrawInRectangle, ROMLIB_CARBON_PPC_FRAME, 0x311a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNClick", carbon_TXNClick, ROMLIB_CARBON_PPC_FRAME, 0x2ead4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNDeleteObject", carbon_TXNDeleteObject, ROMLIB_CARBON_PPC_FRAME, 0x2e7c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNDragTracker", carbon_TXNDragTracker, ROMLIB_CARBON_PPC_FRAME, 0x30368, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNDragReceiver", carbon_TXNDragReceiver, ROMLIB_CARBON_PPC_FRAME, 0x30404, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNIdle", carbon_TXNIdle, ROMLIB_CARBON_PPC_FRAME, 0x2eddc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNKeyDown", carbon_TXNKeyDown, ROMLIB_CARBON_PPC_FRAME, 0x2e9ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPsuedoUnicodeKeyDown", carbon_TXNPsuedoUnicodeKeyDown, ROMLIB_CARBON_PPC_FRAME, 0x30f60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNRevert", carbon_TXNRevert, ROMLIB_CARBON_PPC_FRAME, 0x2fc94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPageSetup", carbon_TXNPageSetup, ROMLIB_CARBON_PPC_FRAME, 0x2fd14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPrint", carbon_TXNPrint, ROMLIB_CARBON_PPC_FRAME, 0x2fd94, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetDataEncoded", carbon_TXNGetDataEncoded, ROMLIB_CARBON_PPC_FRAME, 0x2f9a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetContinuousTypeAttributes", carbon_TXNGetContinuousTypeAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2f518, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetTypeAttributes", carbon_TXNSetTypeAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2f5a4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetDataFromFile", carbon_TXNSetDataFromFile, ROMLIB_CARBON_PPC_FRAME, 0x2fa38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetData", carbon_TXNSetData, ROMLIB_CARBON_PPC_FRAME, 0x2fad4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNSave", carbon_TXNSave, ROMLIB_CARBON_PPC_FRAME, 0x2fbf0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNGetTXNObjectControls", carbon_TXNGetTXNObjectControls, ROMLIB_CARBON_PPC_FRAME, 0x2f6cc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNDrawUnicodeTextBox", carbon_TXNDrawUnicodeTextBox, ROMLIB_CARBON_PPC_FRAME, 0x30a9c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNDrawCFStringTextBox", carbon_TXNDrawCFStringTextBox, ROMLIB_CARBON_PPC_FRAME, 0x9b7a8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNSetTXNObjectControls", carbon_TXNSetTXNObjectControls, ROMLIB_CARBON_PPC_FRAME, 0x2f638, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"TXNBeginPrinting", carbon_TXNBeginPrinting, ROMLIB_CARBON_PPC_FRAME, 0x31218, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNEndPrinting", carbon_TXNEndPrinting, ROMLIB_CARBON_PPC_FRAME, 0x312b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"TXNPrintPage", carbon_TXNPrintPage, ROMLIB_CARBON_PPC_FRAME, 0x31328, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"NewGWorldFromPtr", ROMlib_carbon_new_gworld_from_ptr, ROMLIB_CARBON_PPC_FRAME, 0x4878, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"DeviceLoop", carbon_vector_DeviceLoop, ROMLIB_CARBON_PPC_FRAME, 0xadab0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPattern", carbon_vector_GetPattern, ROMLIB_CARBON_PPC_FRAME, 0xadb18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetCursor", carbon_vector_GetCursor, ROMLIB_CARBON_PPC_FRAME, 0xadb50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPicture", carbon_vector_GetPicture, ROMLIB_CARBON_PPC_FRAME, 0xadb88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"PackBits", carbon_vector_PackBits, ROMLIB_CARBON_PPC_FRAME, 0xadbf8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnpackBits", carbon_vector_UnpackBits, ROMLIB_CARBON_PPC_FRAME, 0xadc30, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SlopeFromAngle", carbon_vector_SlopeFromAngle, ROMLIB_CARBON_PPC_FRAME, 0xadc68, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AngleFromSlope", carbon_vector_AngleFromSlope, ROMLIB_CARBON_PPC_FRAME, 0xadca0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ResError", carbon_vector_ResError, ROMLIB_CARBON_PPC_FRAME, 0xb01fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CurResFile", carbon_vector_CurResFile, ROMLIB_CARBON_PPC_FRAME, 0xb022c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HomeResFile", carbon_vector_HomeResFile, ROMLIB_CARBON_PPC_FRAME, 0xb025c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UseResFile", carbon_vector_UseResFile, ROMLIB_CARBON_PPC_FRAME, 0xb0294, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CountTypes", carbon_vector_CountTypes, ROMLIB_CARBON_PPC_FRAME, 0xb02c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Count1Types", carbon_vector_Count1Types, ROMLIB_CARBON_PPC_FRAME, 0xb02f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetIndType", carbon_vector_GetIndType, ROMLIB_CARBON_PPC_FRAME, 0xb0324, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Get1IndType", carbon_vector_Get1IndType, ROMLIB_CARBON_PPC_FRAME, 0xb0358, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetResLoad", carbon_vector_SetResLoad, ROMLIB_CARBON_PPC_FRAME, 0xb038c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CountResources", carbon_vector_CountResources, ROMLIB_CARBON_PPC_FRAME, 0xb03bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Count1Resources", carbon_vector_Count1Resources, ROMLIB_CARBON_PPC_FRAME, 0xb03f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetIndResource", carbon_vector_GetIndResource, ROMLIB_CARBON_PPC_FRAME, 0xb042c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Get1IndResource", carbon_vector_Get1IndResource, ROMLIB_CARBON_PPC_FRAME, 0xb0464, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetResource", carbon_vector_GetResource, ROMLIB_CARBON_PPC_FRAME, 0xb049c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Get1Resource", carbon_vector_Get1Resource, ROMLIB_CARBON_PPC_FRAME, 0xb04d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetNamedResource", carbon_vector_GetNamedResource, ROMLIB_CARBON_PPC_FRAME, 0xb050c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"Get1NamedResource", carbon_vector_Get1NamedResource, ROMLIB_CARBON_PPC_FRAME, 0xb0544, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LoadResource", carbon_vector_LoadResource, ROMLIB_CARBON_PPC_FRAME, 0xb057c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ReleaseResource", carbon_vector_ReleaseResource, ROMLIB_CARBON_PPC_FRAME, 0xb05ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"DetachResource", carbon_vector_DetachResource, ROMLIB_CARBON_PPC_FRAME, 0xb05dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UniqueID", carbon_vector_UniqueID, ROMLIB_CARBON_PPC_FRAME, 0xb060c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"Unique1ID", carbon_vector_Unique1ID, ROMLIB_CARBON_PPC_FRAME, 0xb0644, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetResAttrs", carbon_vector_GetResAttrs, ROMLIB_CARBON_PPC_FRAME, 0xb067c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetResInfo", carbon_vector_GetResInfo, ROMLIB_CARBON_PPC_FRAME, 0xb06b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetResInfo", carbon_vector_SetResInfo, ROMLIB_CARBON_PPC_FRAME, 0xb06f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AddResource", carbon_vector_AddResource, ROMLIB_CARBON_PPC_FRAME, 0xb0728, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetResourceSizeOnDisk", carbon_vector_GetResourceSizeOnDisk, ROMLIB_CARBON_PPC_FRAME, 0xb0764, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMaxResourceSize", carbon_vector_GetMaxResourceSize, ROMLIB_CARBON_PPC_FRAME, 0xb0798, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetResAttrs", carbon_vector_SetResAttrs, ROMLIB_CARBON_PPC_FRAME, 0xb07cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ChangedResource", carbon_vector_ChangedResource, ROMLIB_CARBON_PPC_FRAME, 0xb0800, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"RemoveResource", carbon_vector_RemoveResource, ROMLIB_CARBON_PPC_FRAME, 0xb0830, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UpdateResFile", carbon_vector_UpdateResFile, ROMLIB_CARBON_PPC_FRAME, 0xb0860, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"WriteResource", carbon_vector_WriteResource, ROMLIB_CARBON_PPC_FRAME, 0xb0890, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetResPurge", carbon_vector_SetResPurge, ROMLIB_CARBON_PPC_FRAME, 0xb08c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetResFileAttrs", carbon_vector_GetResFileAttrs, ROMLIB_CARBON_PPC_FRAME, 0xb08f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetResFileAttrs", carbon_vector_SetResFileAttrs, ROMLIB_CARBON_PPC_FRAME, 0xb092c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"OpenRFPerm", carbon_vector_OpenRFPerm, ROMLIB_CARBON_PPC_FRAME, 0xb0960, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HOpenResFile", carbon_vector_HOpenResFile, ROMLIB_CARBON_PPC_FRAME, 0xb09a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HCreateResFile", carbon_vector_HCreateResFile, ROMLIB_CARBON_PPC_FRAME, 0xb09e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeAddGregorianUnits", ROMlib_cfx_CFAbsoluteTimeAddGregorianUnits, ROMLIB_CARBON_PPC_FRAME, 0x197,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeGetDayOfWeek", ROMlib_cfx_CFAbsoluteTimeGetDayOfWeek, ROMLIB_CARBON_PPC_FRAME, 0x10c,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeGetDayOfYear", ROMlib_cfx_CFAbsoluteTimeGetDayOfYear, ROMLIB_CARBON_PPC_FRAME, 0x1a9,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeGetDifferenceAsGregorianUnits", ROMlib_cfx_CFAbsoluteTimeGetDifferenceAsGregorianUnits,
     ROMLIB_CARBON_PPC_FRAME, 0x19e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeGetGregorianDate", ROMlib_cfx_CFAbsoluteTimeGetGregorianDate, ROMLIB_CARBON_PPC_FRAME, 0xd1,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAbsoluteTimeGetWeekOfYear", ROMlib_cfx_CFAbsoluteTimeGetWeekOfYear, ROMLIB_CARBON_PPC_FRAME, 0x1b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBSearch", ROMlib_cfx_CFBSearch, ROMLIB_CARBON_PPC_FRAME, 0x1a124, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFCharacterSetCompact", ROMlib_cfx_CFCharacterSetCompact, ROMLIB_CARBON_PPC_FRAME, 0x35094, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFCharacterSetFast", ROMlib_cfx_CFCharacterSetFast, ROMLIB_CARBON_PPC_FRAME, 0x352e8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFCopyTypeIDDescription", ROMlib_cfx_CFCopyTypeIDDescription, ROMLIB_CARBON_PPC_FRAME, 0x94, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDateCreate", ROMlib_cfx_CFDateCreate, ROMLIB_CARBON_PPC_FRAME, 0x1a7, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFGregorianDateGetAbsoluteTime", ROMlib_cfx_CFGregorianDateGetAbsoluteTime, ROMLIB_CARBON_PPC_FRAME, 0x28,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFGregorianDateIsValid", ROMlib_cfx_CFGregorianDateIsValid, ROMLIB_CARBON_PPC_FRAME, 0x1b5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFHashBytes", ROMlib_cfx_CFHashBytes, ROMLIB_CARBON_PPC_FRAME, 0x1a838, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFLog", ROMlib_cfx_CFLog, ROMLIB_CARBON_PPC_FRAME, 0x403fc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFMergeSortArray", ROMlib_cfx_CFMergeSortArray, ROMLIB_CARBON_PPC_FRAME, 0x4e938, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFQSortArray", ROMlib_cfx_CFQSortArray, ROMLIB_CARBON_PPC_FRAME, 0x4e960, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFShow", ROMlib_cfx_CFShow, ROMLIB_CARBON_PPC_FRAME, 0x166, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFShowStr", ROMlib_cfx_CFShowStr, ROMLIB_CARBON_PPC_FRAME, 0x14a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppendFormat", ROMlib_cfx_CFStringAppendFormat, ROMLIB_CARBON_PPC_FRAME, 0x174, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppendFormatAndArguments", ROMlib_cfx_CFStringAppendFormatAndArguments, ROMLIB_CARBON_PPC_FRAME, 0xea,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithFormat", ROMlib_cfx_CFStringCreateWithFormat, ROMLIB_CARBON_PPC_FRAME, 0xe6,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithFormatAndArguments", ROMlib_cfx_CFStringCreateWithFormatAndArguments, ROMLIB_CARBON_PPC_FRAME,
     0xdc, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringFileSystemEncoding", ROMlib_cfx_CFStringFileSystemEncoding, ROMLIB_CARBON_PPC_FRAME, 0x35600,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStringGetDoubleValue", ROMlib_cfx_CFStringGetDoubleValue, ROMLIB_CARBON_PPC_FRAME, 0x2d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateDataAndPropertiesFromResource", ROMlib_cfx_CFURLCreateDataAndPropertiesFromResource,
     ROMLIB_CARBON_PPC_FRAME, 0x51, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreatePropertyFromResource", ROMlib_cfx_CFURLCreatePropertyFromResource, ROMLIB_CARBON_PPC_FRAME, 0x92,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateStringByAddingPercentEscapes", ROMlib_cfx_CFURLCreateStringByAddingPercentEscapes,
     ROMLIB_CARBON_PPC_FRAME, 0xe7, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateStringByReplacingPercentEscapes", ROMlib_cfx_CFURLCreateStringByReplacingPercentEscapes,
     ROMLIB_CARBON_PPC_FRAME, 0x4d, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLDestroyResource", ROMlib_cfx_CFURLDestroyResource, ROMLIB_CARBON_PPC_FRAME, 0x9e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLWriteDataAndPropertiesToResource", ROMlib_cfx_CFURLWriteDataAndPropertiesToResource, ROMLIB_CARBON_PPC_FRAME,
     0x179, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDCreateWithBytes", ROMlib_cfx_CFUUIDCreateWithBytes, ROMLIB_CARBON_PPC_FRAME, 0x53, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDGetConstantUUIDWithBytes", ROMlib_cfx_CFUUIDGetConstantUUIDWithBytes, ROMLIB_CARBON_PPC_FRAME, 0x9b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFAppendPathComponent", ROMlib_cfx_CFAppendPathComponent, ROMLIB_CARBON_PPC_FRAME, 0x19010, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFAppendPathExtension", ROMlib_cfx_CFAppendPathExtension, ROMLIB_CARBON_PPC_FRAME, 0x19110, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFArgv", ROMlib_cfx_CFArgv, ROMLIB_CARBON_PPC_FRAME, 0x19468, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFBundleCopyBuiltInPlugInsURL", ROMlib_cfx_CFBundleCopyBuiltInPlugInsURL, ROMLIB_CARBON_PPC_FRAME, 0x216,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyBundleRegionsArray", ROMlib_cfx_CFBundleCopyBundleRegionsArray, ROMLIB_CARBON_PPC_FRAME, 0x206,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyBundleURLForExecutableURL", ROMlib_cfx_CFBundleCopyBundleURLForExecutableURL,
     ROMLIB_CARBON_PPC_FRAME, 0x1f8, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyExecutableURLInDirectory", ROMlib_cfx_CFBundleCopyExecutableURLInDirectory, ROMLIB_CARBON_PPC_FRAME,
     0x1e9, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyInfoDictionaryInResourceFork", ROMlib_cfx_CFBundleCopyInfoDictionaryInResourceFork,
     ROMLIB_CARBON_PPC_FRAME, 0x1ea, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyInfoPlistURL", ROMlib_cfx_CFBundleCopyInfoPlistURL, ROMLIB_CARBON_PPC_FRAME, 0x208,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyLanguageSearchListInDirectory", ROMlib_cfx_CFBundleCopyLanguageSearchListInDirectory,
     ROMLIB_CARBON_PPC_FRAME, 0x13550, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFBundleCopyPrivateFrameworksURL", ROMlib_cfx_CFBundleCopyPrivateFrameworksURL, ROMLIB_CARBON_PPC_FRAME, 0x1ee,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyResourceForkURL", ROMlib_cfx_CFBundleCopyResourceForkURL, ROMLIB_CARBON_PPC_FRAME, 0x211,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyResourceURLForLanguage", ROMlib_cfx_CFBundleCopyResourceURLForLanguage, ROMLIB_CARBON_PPC_FRAME,
     0x1fe, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopyResourceURLsOfTypeForLanguage", ROMlib_cfx_CFBundleCopyResourceURLsOfTypeForLanguage,
     ROMLIB_CARBON_PPC_FRAME, 0x1ec, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopySharedFrameworksURL", ROMlib_cfx_CFBundleCopySharedFrameworksURL, ROMLIB_CARBON_PPC_FRAME, 0x1fd,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCopySharedSupportURL", ROMlib_cfx_CFBundleCopySharedSupportURL, ROMLIB_CARBON_PPC_FRAME, 0x204,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCreateIfLooksLikeBundle", ROMlib_cfx_CFBundleCreateIfLooksLikeBundle, ROMLIB_CARBON_PPC_FRAME, 0x207,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleCreateWithExecutableURLIfLooksLikeBundle", ROMlib_cfx_CFBundleCreateWithExecutableURLIfLooksLikeBundle,
     ROMLIB_CARBON_PPC_FRAME, 0x223, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetCFMFunctionPointerForName", ROMlib_cfx_CFBundleGetCFMFunctionPointerForName, ROMLIB_CARBON_PPC_FRAME,
     0x1ed, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetCFMFunctionPointersForNames", ROMlib_cfx_CFBundleGetCFMFunctionPointersForNames,
     ROMLIB_CARBON_PPC_FRAME, 0x205, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetHasChanged", ROMlib_cfx_CFBundleGetHasChanged, ROMLIB_CARBON_PPC_FRAME, 0x1f9, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetLanguageAndRegionCodes", ROMlib_cfx_CFBundleGetLanguageAndRegionCodes, ROMLIB_CARBON_PPC_FRAME, 0x1f6,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetLanguageSearchList", ROMlib_cfx_CFBundleGetLanguageSearchList, ROMLIB_CARBON_PPC_FRAME, 0xdb60,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFBundleGetLocalInfoDictionary", ROMlib_cfx_CFBundleGetLocalInfoDictionary, ROMLIB_CARBON_PPC_FRAME, 0x1fb,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetMainBundleIfLooksLikeBundle", ROMlib_cfx_CFBundleGetMainBundleIfLooksLikeBundle,
     ROMLIB_CARBON_PPC_FRAME, 0x1eb, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetPackageInfoInDirectory", ROMlib_cfx_CFBundleGetPackageInfoInDirectory, ROMLIB_CARBON_PPC_FRAME, 0x20f,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleGetValueForInfoKey", ROMlib_cfx_CFBundleGetValueForInfoKey, ROMLIB_CARBON_PPC_FRAME, 0x1ff,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleLayoutVersion", ROMlib_cfx_CFBundleLayoutVersion, ROMLIB_CARBON_PPC_FRAME, 0xf9cc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFBundleCloseBundleResourceFork", ROMlib_cfx_CFBundleCloseBundleResourceFork, ROMLIB_CARBON_PPC_FRAME, 0x21d,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCopySearchPathForDirectoriesInDomains", ROMlib_cfx_CFCopySearchPathForDirectoriesInDomains,
     ROMLIB_CARBON_PPC_FRAME, 0x1f2, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleOpenBundleResourceFork", ROMlib_cfx_CFBundleOpenBundleResourceFork, ROMLIB_CARBON_PPC_FRAME, 0x1ef,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFBundleURLLooksLikeBundle", ROMlib_cfx_CFBundleURLLooksLikeBundle, ROMLIB_CARBON_PPC_FRAME, 0x220,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFContentsOfDirectory", ROMlib_cfx_CFContentsOfDirectory, ROMLIB_CARBON_PPC_FRAME, 0x1897c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFCopyExtensionForAbstractType", ROMlib_cfx_CFCopyExtensionForAbstractType, ROMLIB_CARBON_PPC_FRAME, 0x1848c,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFCopySystemVersionDictionary", ROMlib_cfx_CFCopySystemVersionDictionary, ROMLIB_CARBON_PPC_FRAME, 0x1a99c,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFCreateDirectory", ROMlib_cfx_CFCreateDirectory, ROMLIB_CARBON_PPC_FRAME, 0x184c0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFCreateURLFromFSSpec", ROMlib_cfx_CFCreateURLFromFSSpec, ROMLIB_CARBON_PPC_FRAME, 0x20d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"_CFDeleteFile", ROMlib_cfx_CFDeleteFile, ROMLIB_CARBON_PPC_FRAME, 0x18618, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFEnviron", ROMlib_cfx_CFEnviron, ROMLIB_CARBON_PPC_FRAME, 0x19478, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFGetEnvironmentVariable", ROMlib_cfx_CFGetEnvironmentVariable, ROMLIB_CARBON_PPC_FRAME, 0x19480,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFGetFSSpecFromURL", ROMlib_cfx_CFGetFSSpecFromURL, ROMLIB_CARBON_PPC_FRAME, 0x214, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"_CFGetFileProperties", ROMlib_cfx_CFGetFileProperties, ROMLIB_CARBON_PPC_FRAME, 0x18ce4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFIsAbsolutePath", ROMlib_cfx_CFIsAbsolutePath, ROMLIB_CARBON_PPC_FRAME, 0x18f74, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFLengthAfterDeletingLastPathComponent", ROMlib_cfx_CFLengthAfterDeletingLastPathComponent,
     ROMLIB_CARBON_PPC_FRAME, 0x19370, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFLengthAfterDeletingPathExtension", ROMlib_cfx_CFLengthAfterDeletingPathExtension, ROMLIB_CARBON_PPC_FRAME,
     0x1942c, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFProcessName", ROMlib_cfx_CFProcessName, ROMLIB_CARBON_PPC_FRAME, 0x197e4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFProcessNameString", ROMlib_cfx_CFProcessNameString, ROMLIB_CARBON_PPC_FRAME, 0x1983c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFProcessPath", ROMlib_cfx_CFProcessPath, ROMLIB_CARBON_PPC_FRAME, 0x19520, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPropertyListCreateFromXMLData", ROMlib_cfx_CFPropertyListCreateFromXMLData, ROMLIB_CARBON_PPC_FRAME, 0x29f94,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFReadBytesFromFile", ROMlib_cfx_CFReadBytesFromFile, ROMLIB_CARBON_PPC_FRAME, 0x186c0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFRemoveDirectory", ROMlib_cfx_CFRemoveDirectory, ROMLIB_CARBON_PPC_FRAME, 0x18570, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStartOfLastPathComponent", ROMlib_cfx_CFStartOfLastPathComponent, ROMLIB_CARBON_PPC_FRAME, 0x19324,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStartOfPathExtension", ROMlib_cfx_CFStartOfPathExtension, ROMLIB_CARBON_PPC_FRAME, 0x193cc,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringEncodeByteStream", ROMlib_cfx_CFStringEncodeByteStream, ROMLIB_CARBON_PPC_FRAME, 0x419b8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringCreateImmutableFunnel2", ROMlib_cfx_CFStringCreateImmutableFunnel2, ROMLIB_CARBON_PPC_FRAME, 0x36eb8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStringCreateWithBytesNoCopy", ROMlib_cfx_CFStringCreateWithBytesNoCopy, ROMLIB_CARBON_PPC_FRAME, 0x37964,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStringCreateWithFormatAndArgumentsAux", ROMlib_cfx_CFStringCreateWithFormatAndArgumentsAux,
     ROMLIB_CARBON_PPC_FRAME, 0x379d8, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStringEncodingSetForceASCIICompatibility", ROMlib_cfx_CFStringEncodingSetForceASCIICompatibility,
     ROMLIB_CARBON_PPC_FRAME, 0x40648, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStringGetFileSystemRepresentation", ROMlib_cfx_CFStringGetFileSystemRepresentation, ROMLIB_CARBON_PPC_FRAME,
     0x42580, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStringIsLegalURLString", ROMlib_cfx_CFStringIsLegalURLString, ROMLIB_CARBON_PPC_FRAME, 0x6bac,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStripTrailingPathSlashes", ROMlib_cfx_CFStripTrailingPathSlashes, ROMLIB_CARBON_PPC_FRAME, 0x18fa0,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFTemporaryMemoryAllocator", ROMlib_cfx_CFTemporaryMemoryAllocator, ROMLIB_CARBON_PPC_FRAME, 0x179b8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFTransmutePathSlashes", ROMlib_cfx_CFTransmutePathSlashes, ROMLIB_CARBON_PPC_FRAME, 0x19290,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFWriteBytesToFile", ROMlib_cfx_CFWriteBytesToFile, ROMLIB_CARBON_PPC_FRAME, 0x18828, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFRangeMake", ROMlib_cfx_CFRangeMake, ROMLIB_CARBON_PPC_FRAME, 0x6e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"__CFStorageGetCapacity", ROMlib_cfx_CFStorageGetCapacity, ROMLIB_CARBON_PPC_FRAME, 0x4aac0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStorageGetValueSize", ROMlib_cfx_CFStorageGetValueSize, ROMLIB_CARBON_PPC_FRAME, 0x4aaf8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringCheckMutableAndReplace", ROMlib_cfx_CFStringCheckMutableAndReplace, ROMLIB_CARBON_PPC_FRAME, 0x3d8f8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringComputeEightBitStringEncoding", ROMlib_cfx_CFStringComputeEightBitStringEncoding,
     ROMLIB_CARBON_PPC_FRAME, 0x357c4, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringIsEightBit", ROMlib_cfx_CFStringIsEightBit, ROMLIB_CARBON_PPC_FRAME, 0x35454, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFStringIsMutable", ROMlib_cfx_CFStringIsMutable, ROMLIB_CARBON_PPC_FRAME, 0x3543c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFAllocatorSetDefault", ROMlib_cfw_AllocatorSetDefault, 0 | (UINT64_C(4) << 3), 0xa0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCloseBundleResourceMap", ROMlib_cfw_BundleCloseBundleResourceMap,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xd3, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyAuxiliaryExecutableURL", ROMlib_cfw_BundleCopyAuxiliaryExecutableURL,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x4f, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyBuiltInPlugInsURL", ROMlib_cfw_BundleCopyBuiltInPlugInsURL, 4 | (UINT64_C(4) << 3), 0xeb,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyBundleLocalizations", ROMlib_cfw_BundleCopyBundleLocalizations, 4 | (UINT64_C(4) << 3), 0x108,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyExecutableURL", ROMlib_cfw_BundleCopyExecutableURL, 4 | (UINT64_C(4) << 3), 0x7a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyInfoDictionaryInDirectory", ROMlib_cfw_BundleCopyInfoDictionaryInDirectory, 4 | (UINT64_C(4) << 3),
     0xe1, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyLocalizationForLocalizationInfo", ROMlib_cfw_BundleCopyLocalizationForLocalizationInfo,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x224, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyLocalizedString", ROMlib_cfw_BundleCopyLocalizedString,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x160, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyPreferredLocalizationsFromArray", ROMlib_cfw_BundleCopyPreferredLocalizationsFromArray,
     4 | (UINT64_C(4) << 3), 0x70, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyPrivateFrameworksURL", ROMlib_cfw_BundleCopyPrivateFrameworksURL, 4 | (UINT64_C(4) << 3), 0x37,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURL", ROMlib_cfw_BundleCopyResourceURL,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x185, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURLForLocalization", ROMlib_cfw_BundleCopyResourceURLForLocalization,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x114, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURLInDirectory", ROMlib_cfw_BundleCopyResourceURLInDirectory,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x2e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURLsOfType", ROMlib_cfw_BundleCopyResourceURLsOfType,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xc8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURLsOfTypeForLocalization", ROMlib_cfw_BundleCopyResourceURLsOfTypeForLocalization,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x1c6, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourceURLsOfTypeInDirectory", ROMlib_cfw_BundleCopyResourceURLsOfTypeInDirectory,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x177, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyResourcesDirectoryURL", ROMlib_cfw_BundleCopyResourcesDirectoryURL, 4 | (UINT64_C(4) << 3), 0xc6,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopySharedFrameworksURL", ROMlib_cfw_BundleCopySharedFrameworksURL, 4 | (UINT64_C(4) << 3), 0x16a,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopySharedSupportURL", ROMlib_cfw_BundleCopySharedSupportURL, 4 | (UINT64_C(4) << 3), 0x10e,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopySupportFilesDirectoryURL", ROMlib_cfw_BundleCopySupportFilesDirectoryURL, 4 | (UINT64_C(4) << 3),
     0xad, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCreateBundlesFromDirectory", ROMlib_cfw_BundleCreateBundlesFromDirectory,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1b0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetAllBundles", ROMlib_cfw_BundleGetAllBundles, 4, 0x183, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetBundleWithIdentifier", ROMlib_cfw_BundleGetBundleWithIdentifier, 4 | (UINT64_C(4) << 3), 0xb4,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetLocalizationInfoForLocalization", ROMlib_cfw_BundleGetLocalizationInfoForLocalization,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x20e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetMainBundle", ROMlib_cfw_BundleGetMainBundle, 4, 0x162, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetPackageInfo", ROMlib_cfw_BundleGetPackageInfo,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1cf, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetPackageInfoInDirectory", ROMlib_cfw_BundleGetPackageInfoInDirectory,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xf5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleOpenBundleResourceFiles", ROMlib_cfw_BundleOpenBundleResourceFiles,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x3c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleOpenBundleResourceMap", ROMlib_cfw_BundleOpenBundleResourceMap, 4 | (UINT64_C(4) << 3), 0x1be,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInAddInstanceForFactory", ROMlib_cfw_PlugInAddInstanceForFactory, 0 | (UINT64_C(4) << 3), 0x18b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInCreate", ROMlib_cfw_PlugInCreate, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1cc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInFindFactoriesForPlugInType", ROMlib_cfw_PlugInFindFactoriesForPlugInType, 4 | (UINT64_C(4) << 3), 0x147,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInFindFactoriesForPlugInTypeInPlugIn", ROMlib_cfw_PlugInFindFactoriesForPlugInTypeInPlugIn,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1bf, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInGetBundle", ROMlib_cfw_PlugInGetBundle, 4 | (UINT64_C(4) << 3), 0x168, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInGetTypeID", ROMlib_cfw_PlugInGetTypeID, 4, 0x69, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceCreate", ROMlib_cfw_PlugInInstanceCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x4b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceCreateWithInstanceDataSize", ROMlib_cfw_PlugInInstanceCreateWithInstanceDataSize,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x1b8, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceGetFactoryName", ROMlib_cfw_PlugInInstanceGetFactoryName, 4 | (UINT64_C(4) << 3), 0x7f,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceGetInstanceData", ROMlib_cfw_PlugInInstanceGetInstanceData, 4 | (UINT64_C(4) << 3), 0x1d1,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceGetInterfaceFunctionTable", ROMlib_cfw_PlugInInstanceGetInterfaceFunctionTable,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x5a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInInstanceGetTypeID", ROMlib_cfw_PlugInInstanceGetTypeID, 4, 0x132, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInIsLoadOnDemand", ROMlib_cfw_PlugInIsLoadOnDemand, 4 | (UINT64_C(4) << 3), 0xfc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInRegisterFactoryFunction", ROMlib_cfw_PlugInRegisterFactoryFunction,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x56, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInRegisterFactoryFunctionByName", ROMlib_cfw_PlugInRegisterFactoryFunctionByName,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x63, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInRegisterPlugInType", ROMlib_cfw_PlugInRegisterPlugInType, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x24, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInRemoveInstanceForFactory", ROMlib_cfw_PlugInRemoveInstanceForFactory, 0 | (UINT64_C(4) << 3), 0x1c7,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInSetLoadOnDemand", ROMlib_cfw_PlugInSetLoadOnDemand, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x124,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInUnregisterFactory", ROMlib_cfw_PlugInUnregisterFactory, 4 | (UINT64_C(4) << 3), 0x1f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPlugInUnregisterPlugInType", ROMlib_cfw_PlugInUnregisterPlugInType, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x5e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeCreate", ROMlib_cfw_XMLNodeCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15), 0x34,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeCreateCopy", ROMlib_cfw_XMLNodeCreateCopy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1c3,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeGetInfoPtr", ROMlib_cfw_XMLNodeGetInfoPtr, 4 | (UINT64_C(4) << 3), 0x165, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeGetString", ROMlib_cfw_XMLNodeGetString, 4 | (UINT64_C(4) << 3), 0x8e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeGetTypeCode", ROMlib_cfw_XMLNodeGetTypeCode, 4 | (UINT64_C(4) << 3), 0xf1, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeGetTypeID", ROMlib_cfw_XMLNodeGetTypeID, 4, 0x13a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLNodeGetVersion", ROMlib_cfw_XMLNodeGetVersion, 4 | (UINT64_C(4) << 3), 0x1ad, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserAbort", ROMlib_cfw_XMLParserAbort, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9),
     0x1c, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserCopyErrorDescription", ROMlib_cfw_XMLParserCopyErrorDescription, 4 | (UINT64_C(4) << 3), 0x2b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserCreate", ROMlib_cfw_XMLParserCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18) | (UINT64_C(4) << 21),
     0x128, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserCreateWithDataFromURL", ROMlib_cfw_XMLParserCreateWithDataFromURL,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18),
     0x1ac, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetCallBacks", ROMlib_cfw_XMLParserGetCallBacks, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x11b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetContext", ROMlib_cfw_XMLParserGetContext, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x43,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetDocument", ROMlib_cfw_XMLParserGetDocument, 4 | (UINT64_C(4) << 3), 0x5f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetLineNumber", ROMlib_cfw_XMLParserGetLineNumber, 4 | (UINT64_C(4) << 3), 0x17f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetLocation", ROMlib_cfw_XMLParserGetLocation, 4 | (UINT64_C(4) << 3), 0x76, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetSourceURL", ROMlib_cfw_XMLParserGetSourceURL, 4 | (UINT64_C(4) << 3), 0xee, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetStatusCode", ROMlib_cfw_XMLParserGetStatusCode, 4 | (UINT64_C(4) << 3), 0x1d6, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserGetTypeID", ROMlib_cfw_XMLParserGetTypeID, 4, 0x1e4, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLParserParse", ROMlib_cfw_XMLParserParse, 4 | (UINT64_C(4) << 3), 0x12c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLTreeCreateFromData", ROMlib_cfw_XMLTreeCreateFromData,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15), 0xbe,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLTreeCreateWithDataFromURL", ROMlib_cfw_XMLTreeCreateWithDataFromURL,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x1e6, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLTreeCreateWithNode", ROMlib_cfw_XMLTreeCreateWithNode, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x49,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLTreeCreateXMLData", ROMlib_cfw_XMLTreeCreateXMLData, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1a2,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFXMLTreeGetNode", ROMlib_cfw_XMLTreeGetNode, 4 | (UINT64_C(4) << 3), 0x14f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"_CFApplicationPreferencesAddDomain", ROMlib_cfw_ApplicationPreferencesAddDomain,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x146c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesAddSuitePreferences", ROMlib_cfw_ApplicationPreferencesAddSuitePreferences,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1078, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesContainsDomain", ROMlib_cfw_ApplicationPreferencesContainsDomain,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x14fc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesCopyRepresentation", ROMlib_cfw_ApplicationPreferencesCopyRepresentation,
     4 | (UINT64_C(4) << 3), 0xf68, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesCopyRepresentationWithHint", ROMlib_cfw_ApplicationPreferencesCopyRepresentationWithHint,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xee4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesCreateValueForKey", ROMlib_cfw_ApplicationPreferencesCreateValueForKey,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x78c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesCreateWithUser", ROMlib_cfw_ApplicationPreferencesCreateWithUser,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa88, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesRemove", ROMlib_cfw_ApplicationPreferencesRemove,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x908, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesRemoveDomain", ROMlib_cfw_ApplicationPreferencesRemoveDomain,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1590, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesRemoveSuitePreferences", ROMlib_cfw_ApplicationPreferencesRemoveSuitePreferences,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1310, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesSet", ROMlib_cfw_ApplicationPreferencesSet,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x828, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesSetCacheForApp", ROMlib_cfw_ApplicationPreferencesSetCacheForApp,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xd3c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesSetSearchList", ROMlib_cfw_ApplicationPreferencesSetSearchList,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xf8c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesSetStandardSearchList", ROMlib_cfw_ApplicationPreferencesSetStandardSearchList,
     0 | (UINT64_C(4) << 3), 0xb44, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesSynchronize", ROMlib_cfw_ApplicationPreferencesSynchronize, 4 | (UINT64_C(4) << 3),
     0xa38, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFApplicationPreferencesUpdate", ROMlib_cfw_ApplicationPreferencesUpdate, 0 | (UINT64_C(4) << 3), 0x744,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFDeallocateApplicationPreferences", ROMlib_cfw_DeallocateApplicationPreferences, 0 | (UINT64_C(4) << 3), 0xe14,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesCreateDomainList", ROMlib_cfw_PreferencesCreateDomainList,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x2694, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainCopyDictionary", ROMlib_cfw_PreferencesDomainCopyDictionary, 4 | (UINT64_C(4) << 3), 0x2ee8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainCreate", ROMlib_cfw_PreferencesDomainCreate, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x2b70, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainCreateValueForKey", ROMlib_cfw_PreferencesDomainCreateValueForKey,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x2c10, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainExists", ROMlib_cfw_PreferencesDomainExists,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x2f94, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainGetKeysAndValues", ROMlib_cfw_PreferencesDomainGetKeysAndValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x2cc8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainSet", ROMlib_cfw_PreferencesDomainSet,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x2c4c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainSetDictionary", ROMlib_cfw_PreferencesDomainSetDictionary,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x2d50, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainSetIsWorldReadable", ROMlib_cfw_PreferencesDomainSetIsWorldReadable,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x2d0c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesDomainSynchronize", ROMlib_cfw_PreferencesDomainSynchronize, 4 | (UINT64_C(4) << 3), 0x2c90,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFPreferencesStandardDomain", ROMlib_cfw_PreferencesStandardDomain,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x2434, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFStandardApplicationPreferences", ROMlib_cfw_StandardApplicationPreferences, 4 | (UINT64_C(4) << 3), 0xc54,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFSynchronizeDomainCache", ROMlib_cfw_SynchronizeDomainCache, 4, 0x2634, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFPreferencesAllocator", ROMlib_cfw_PreferencesAllocator, 4, 0x1650, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},

    {"CFBagAddValue", ROMlib_cfc_CFBagAddValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x126, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagApplyFunction", ROMlib_cfc_CFBagApplyFunction,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xc5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagContainsValue", ROMlib_cfc_CFBagContainsValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x142,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagCreate", ROMlib_cfc_CFBagCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x1a3, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagCreateCopy", ROMlib_cfc_CFBagCreateCopy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xcd,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagCreateMutable", ROMlib_cfc_CFBagCreateMutable,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x11a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagCreateMutableCopy", ROMlib_cfc_CFBagCreateMutableCopy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x192, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetCount", ROMlib_cfc_CFBagGetCount, 4 | (UINT64_C(4) << 3), 0x84, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetCountOfValue", ROMlib_cfc_CFBagGetCountOfValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1b6,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetTypeID", ROMlib_cfc_CFBagGetTypeID, 4, 0x23, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetValue", ROMlib_cfc_CFBagGetValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x10a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetValueIfPresent", ROMlib_cfc_CFBagGetValueIfPresent,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1b4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagGetValues", ROMlib_cfc_CFBagGetValues, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1c9,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagRemoveAllValues", ROMlib_cfc_CFBagRemoveAllValues, 0 | (UINT64_C(4) << 3), 0x15f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBagRemoveValue", ROMlib_cfc_CFBagRemoveValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x11c,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagReplaceValue", ROMlib_cfc_CFBagReplaceValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xcc,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBagSetValue", ROMlib_cfc_CFBagSetValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x7c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryAddValue", ROMlib_cfc_CFDictionaryAddValue,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x74, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryApplyFunction", ROMlib_cfc_CFDictionaryApplyFunction,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xa5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryContainsKey", ROMlib_cfc_CFDictionaryContainsKey, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x105,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryContainsValue", ROMlib_cfc_CFDictionaryContainsValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0xe2, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryCreate", ROMlib_cfc_CFDictionaryCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18),
     0xf7, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryCreateCopy", ROMlib_cfc_CFDictionaryCreateCopy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xb0,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryCreateMutable", ROMlib_cfc_CFDictionaryCreateMutable,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x15c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryCreateMutableCopy", ROMlib_cfc_CFDictionaryCreateMutableCopy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x89, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetCount", ROMlib_cfc_CFDictionaryGetCount, 4 | (UINT64_C(4) << 3), 0x1d4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetCountOfKey", ROMlib_cfc_CFDictionaryGetCountOfKey, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0xae, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetCountOfValue", ROMlib_cfc_CFDictionaryGetCountOfValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0xaf, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetKeysAndValues", ROMlib_cfc_CFDictionaryGetKeysAndValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x120, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetTypeID", ROMlib_cfc_CFDictionaryGetTypeID, 4, 0x154, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetValue", ROMlib_cfc_CFDictionaryGetValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa6,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryGetValueIfPresent", ROMlib_cfc_CFDictionaryGetValueIfPresent,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x17b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryRemoveAllValues", ROMlib_cfc_CFDictionaryRemoveAllValues, 0 | (UINT64_C(4) << 3), 0x135,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryRemoveValue", ROMlib_cfc_CFDictionaryRemoveValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x198,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionaryReplaceValue", ROMlib_cfc_CFDictionaryReplaceValue,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x99, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDictionarySetValue", ROMlib_cfc_CFDictionarySetValue,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x150, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesAddSuitePreferencesToApp", ROMlib_cfc_CFPreferencesAddSuitePreferencesToApp,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x8f, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesAppBooleanValue", ROMlib_cfc_CFPreferencesAppBooleanValue,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x50, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFPreferencesAppSynchronize", ROMlib_cfc_CFPreferencesAppSynchronize, 4 | (UINT64_C(4) << 3), 0xce,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesCopyAppValue", ROMlib_cfc_CFPreferencesCopyAppValue, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x4e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesCopyApplicationList", ROMlib_cfc_CFPreferencesCopyApplicationList,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xcf, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesCopyKeyList", ROMlib_cfc_CFPreferencesCopyKeyList,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x100, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesCopyMultiple", ROMlib_cfc_CFPreferencesCopyMultiple,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x36, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesCopyValue", ROMlib_cfc_CFPreferencesCopyValue,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0xac, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesGetAppBooleanValue", ROMlib_cfc_CFPreferencesGetAppBooleanValue,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x8c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesGetAppIntegerValue", ROMlib_cfc_CFPreferencesGetAppIntegerValue,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x140, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesRemoveSuitePreferencesFromApp", ROMlib_cfc_CFPreferencesRemoveSuitePreferencesFromApp,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x127, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesSetAppValue", ROMlib_cfc_CFPreferencesSetAppValue,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x11e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesSetMultiple", ROMlib_cfc_CFPreferencesSetMultiple,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x139, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesSetValue", ROMlib_cfc_CFPreferencesSetValue,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x129, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFPreferencesSynchronize", ROMlib_cfc_CFPreferencesSynchronize,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x13c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPropertyListCreateDeepCopy", ROMlib_cfc_CFPropertyListCreateDeepCopy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x12e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPropertyListCreateFromXMLData", ROMlib_cfc_CFPropertyListCreateFromXMLData,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x101, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFPropertyListCreateXMLData", ROMlib_cfc_CFPropertyListCreateXMLData, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x9a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetAddValue", ROMlib_cfc_CFSetAddValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xd2, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetApplyFunction", ROMlib_cfc_CFSetApplyFunction,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x7d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetCreate", ROMlib_cfc_CFSetCreate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x130, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetCreateCopy", ROMlib_cfc_CFSetCreateCopy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x138,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetCreateMutable", ROMlib_cfc_CFSetCreateMutable,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xb5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetCreateMutableCopy", ROMlib_cfc_CFSetCreateMutableCopy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x5b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetValueIfPresent", ROMlib_cfc_CFSetGetValueIfPresent,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xc4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetRemoveAllValues", ROMlib_cfc_CFSetRemoveAllValues, 0 | (UINT64_C(4) << 3), 0xa4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetRemoveValue", ROMlib_cfc_CFSetRemoveValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x48,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetReplaceValue", ROMlib_cfc_CFSetReplaceValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xaa,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetSetValue", ROMlib_cfc_CFSetSetValue, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x195, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStorageApplyFunction", ROMlib_cfc_CFStorageApplyFunction,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x4b110, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageCreate", ROMlib_cfc_CFStorageCreate, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x4acb0,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageDeleteValues", ROMlib_cfc_CFStorageDeleteValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x4af34, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageGetCount", ROMlib_cfc_CFStorageGetCount, 4 | (UINT64_C(4) << 3), 0x4ad3c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageGetTypeID", ROMlib_cfc_CFStorageGetTypeID, 4, 0x4ad34, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageGetValueAtIndex", ROMlib_cfc_CFStorageGetValueAtIndex,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x4ad4c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageGetValues", ROMlib_cfc_CFStorageGetValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x4b048,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageInsertValues", ROMlib_cfc_CFStorageInsertValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x4ae28, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStorageReplaceValues", ROMlib_cfc_CFStorageReplaceValues,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x4b1d8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFTreeAppendChild", ROMlib_cfc_CFTreeAppendChild, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x7e,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeApplyFunctionToChildren", ROMlib_cfc_CFTreeApplyFunctionToChildren,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x10f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeCreate", ROMlib_cfc_CFTreeCreate, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xc0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeFindRoot", ROMlib_cfc_CFTreeFindRoot, 4 | (UINT64_C(4) << 3), 0x90, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetChildAtIndex", ROMlib_cfc_CFTreeGetChildAtIndex, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1e7,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetChildCount", ROMlib_cfc_CFTreeGetChildCount, 4 | (UINT64_C(4) << 3), 0x18c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetChildren", ROMlib_cfc_CFTreeGetChildren, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x83,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetContext", ROMlib_cfc_CFTreeGetContext, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xff,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeSetContext", ROMlib_cfc_CFTreeSetContext, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x2a,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeSortChildren", ROMlib_cfc_CFTreeSortChildren,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x117, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetFirstChild", ROMlib_cfc_CFTreeGetFirstChild, 4 | (UINT64_C(4) << 3), 0x1d8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetNextSibling", ROMlib_cfc_CFTreeGetNextSibling, 4 | (UINT64_C(4) << 3), 0x4a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetParent", ROMlib_cfc_CFTreeGetParent, 4 | (UINT64_C(4) << 3), 0x80, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeGetTypeID", ROMlib_cfc_CFTreeGetTypeID, 4, 0x1a5, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeInsertSibling", ROMlib_cfc_CFTreeInsertSibling, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x47,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreePrependChild", ROMlib_cfc_CFTreePrependChild, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x149,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeRemove", ROMlib_cfc_CFTreeRemove, 0 | (UINT64_C(4) << 3), 0x1e8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTreeRemoveAllChildren", ROMlib_cfc_CFTreeRemoveAllChildren, 0 | (UINT64_C(4) << 3), 0x65, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDCreate", ROMlib_cfc_CFUUIDCreate, 4 | (UINT64_C(4) << 3), 0x1b2, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDCreateFromString", ROMlib_cfc_CFUUIDCreateFromString, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1e5,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDCreateFromUUIDBytes", ROMlib_cfc_CFUUIDCreateFromUUIDBytes,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x109, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDCreateString", ROMlib_cfc_CFUUIDCreateString, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xfe,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDGetTypeID", ROMlib_cfc_CFUUIDGetTypeID, 4, 0xf6, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFUUIDGetUUIDBytes", ROMlib_cfc_CFUUIDGetUUIDBytes, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x5c,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"_CFRuntimeCreateInstance", ROMlib_cfc_CFRuntimeCreateInstance,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x53204,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFRuntimeGetClassWithTypeID", ROMlib_cfc_CFRuntimeGetClassWithTypeID, 4 | (UINT64_C(4) << 3), 0x531f4,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFRuntimeRegisterClass", ROMlib_cfc_CFRuntimeRegisterClass, 4 | (UINT64_C(4) << 3), 0x531d0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFRuntimeSetInstanceTypeID", ROMlib_cfc_CFRuntimeSetInstanceTypeID, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x53360, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFArrayAppendArray", ROMlib_cfarray_append_array,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x111, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayAppendValue", ROMlib_cfarray_append, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1d2,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayContainsValue", ROMlib_cfarray_contains,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x62, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayCreateCopy", ROMlib_cfarray_create_copy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xb3,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayCreateMutable", ROMlib_cfarray_create_mutable,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x11d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayCreateMutableCopy", ROMlib_cfarray_create_mutable_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x6f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayExchangeValuesAtIndices", ROMlib_cfarray_exchange,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x31, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayGetCountOfValue", ROMlib_cfarray_count_value,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x68, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayGetFirstIndexOfValue", ROMlib_cfarray_first,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x10b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayGetLastIndexOfValue", ROMlib_cfarray_last,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x181, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayInsertValueAtIndex", ROMlib_cfarray_insert,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x161, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayRemoveAllValues", ROMlib_cfarray_remove_all, 0 | (UINT64_C(4) << 3), 0x103, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayRemoveValueAtIndex", ROMlib_cfarray_remove, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x15b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayReplaceValues", ROMlib_cfarray_replace,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x14b, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArraySetValueAtIndex", ROMlib_cfarray_set, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9),
     0x3f, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArraySortValues", ROMlib_cfarray_sort,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x131, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBooleanGetTypeID", ROMlib_cfvalue_boolean_type, 4, 0x96, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBooleanGetValue", ROMlib_cfvalue_boolean, 4 | (UINT64_C(4) << 3), 0x14d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetAddCharactersInRange", ROMlib_cfcharset_add_range,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x86, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetAddCharactersInString", ROMlib_cfcharset_add_string, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x38, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateBitmapRepresentation", ROMlib_cfcharset_create_bitmap,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x67, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateMutable", ROMlib_cfcharset_create_mutable, 4 | (UINT64_C(4) << 3), 0x25, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateMutableCopy", ROMlib_cfcharset_mutable_copy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x19f, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateWithBitmapRepresentation", ROMlib_cfcharset_bitmap,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xdb, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateWithCharactersInRange", ROMlib_cfcharset_range,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x115, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetCreateWithCharactersInString", ROMlib_cfcharset_string, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0xec, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetGetPredefined", ROMlib_cfcharset_predefined, 4 | (UINT64_C(4) << 3), 0x33, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetGetTypeID", ROMlib_cfvalue_charset_type, 4, 0x106, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetIntersect", ROMlib_cfcharset_intersect, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x18f,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetInvert", ROMlib_cfcharset_invert, 0 | (UINT64_C(4) << 3), 0x35, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetIsCharacterMember", ROMlib_cfcharset_member, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x16e,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetRemoveCharactersInRange", ROMlib_cfcharset_remove_range,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x173, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetRemoveCharactersInString", ROMlib_cfcharset_remove_string,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1ab, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCharacterSetUnion", ROMlib_cfcharset_union, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xfd,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCopyDescription", ROMlib_cfvalue_description, 4 | (UINT64_C(4) << 3), 0xbf, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDataAppendBytes", ROMlib_cfdata_append, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xe8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataCreate", ROMlib_cfdata_create, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1db,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataCreateCopy", ROMlib_cfdata_create_copy, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x15a,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataCreateMutable", ROMlib_cfdata_create_mutable, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x1df,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataCreateMutableCopy", ROMlib_cfdata_create_mutable_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xba, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDataCreateWithBytesNoCopy", ROMlib_cfdata_create_no_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x26, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDataDeleteBytes", ROMlib_cfdata_delete, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1d,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataGetTypeID", ROMlib_cfdata_type_id, 4, 0x64, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataIncreaseLength", ROMlib_cfdata_increase_length, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x72,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataReplaceBytes", ROMlib_cfdata_replace,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15), 0x55,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDataSetLength", ROMlib_cfdata_set_length, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xf9,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDateGetTypeID", ROMlib_cfvalue_date_type, 4, 0x137, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFGetUserName", carbon_CFGetUserName, ROMLIB_CARBON_PPC_FRAME, 0x21f, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFCopyHomeDirectoryURLForUser", carbon_CFCopyHomeDirectoryURLForUser, ROMLIB_CARBON_PPC_FRAME, 0x209,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFEqual", ROMlib_cfvalue_equal, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xc7, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFHash", ROMlib_cfvalue_hash, 4 | (UINT64_C(4) << 3), 0x196, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberCompare", ROMlib_cfnumber_compare, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x9d,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberCreate", ROMlib_cfnumber_create, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1c2,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberGetByteSize", ROMlib_cfvalue_number_size, 4 | (UINT64_C(4) << 3), 0x1d5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberGetType", ROMlib_cfvalue_number_type, 4 | (UINT64_C(4) << 3), 0x57, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberGetTypeID", ROMlib_cfvalue_number_type_id, 4, 0xb7, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberGetValue", ROMlib_cfnumber_value, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1b9,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFNumberIsFloatType", ROMlib_cfvalue_number_float, 4 | (UINT64_C(4) << 3), 0x1d3, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetContainsValue", ROMlib_cfset_contains, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x60,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetCount", ROMlib_cfset_count, 4 | (UINT64_C(4) << 3), 0x176, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetCountOfValue", ROMlib_cfset_count_value, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x27,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetTypeID", ROMlib_cfvalue_set_type, 4, 0x19d, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetValue", ROMlib_cfset_value, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xf2, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFSetGetValues", ROMlib_cfset_values, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x45, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppend", ROMlib_cfstring_append, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x122, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppendCString", ROMlib_cfstring_append_cstring,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x12a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppendCharacters", ROMlib_cfstring_append_characters,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x2c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringAppendPascalString", ROMlib_cfstring_append_pascal,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xd9, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCapitalize", ROMlib_cfstring_capitalize, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x17d,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertEncodingToIANACharSetName", ROMlib_cfstring_encoding_iana, 4 | (UINT64_C(4) << 3), 0x178,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertIANACharSetNameToEncoding", ROMlib_cfstring_iana_encoding, 4 | (UINT64_C(4) << 3), 0x71,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateArrayBySeparatingStrings", ROMlib_cfstring_separate,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x18d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateArrayWithFindResults", ROMlib_cfstring_find_results,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18),
     0xab, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateByCombiningStrings", ROMlib_cfstring_combine,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x182, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateExternalRepresentation", ROMlib_cfstring_external_representation,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x1c0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateFromExternalRepresentation", ROMlib_cfstring_from_external,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x134, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateMutable", ROMlib_cfstring_create_mutable, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x102,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateMutableCopy", ROMlib_cfstring_mutable_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x194, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateMutableWithExternalCharactersNoCopy", ROMlib_cfstring_mutable_external,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15), 0xcb,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithBytes", ROMlib_cfstring_bytes,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15),
     0x1aa, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithCString", ROMlib_cfstring_cstring,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xe0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithCStringNoCopy", ROMlib_cfstring_cstring_no_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x6b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithCharacters", ROMlib_cfstring_characters,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1b1, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithCharactersNoCopy", ROMlib_cfstring_characters_no_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0xd4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithPascalString", ROMlib_cfstring_pascal,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x59, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithPascalStringNoCopy", ROMlib_cfstring_pascal_no_copy,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x159, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateWithSubstring", ROMlib_cfstring_substring,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0xc1, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringDelete", ROMlib_cfstring_delete, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x112,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringFindWithOptions", ROMlib_cfstring_find_options,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18),
     0x30, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetLineBounds", ROMlib_cfstring_line_bounds,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18),
     0x143, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetListOfAvailableEncodings", ROMlib_cfstring_encoding_list, 4, 0x5d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetNameOfEncoding", ROMlib_cfstring_encoding_name, 4 | (UINT64_C(4) << 3), 0x180, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetSmallestEncoding", ROMlib_cfstring_smallest_encoding, 4 | (UINT64_C(4) << 3), 0x14e,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetSystemEncoding", ROMlib_cfstring_system_encoding, 4, 0x97, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetTypeID", ROMlib_cfvalue_string_type, 4, 0x16c, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringInsert", ROMlib_cfstring_insert, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0x1af,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringLowercase", ROMlib_cfstring_lowercase, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x119,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringPad", ROMlib_cfstring_pad,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x15e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringReplace", ROMlib_cfstring_replace,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0xdd, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringReplaceAll", ROMlib_cfstring_replace_all, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xbd,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringSetExternalCharactersNoCopy", ROMlib_cfstring_set_external,
     0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12), 0x1e1, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringTrim", ROMlib_cfstring_trim, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x41, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringTrimWhitespace", ROMlib_cfstring_trim_whitespace, 0 | (UINT64_C(4) << 3), 0x79, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringUppercase", ROMlib_cfstring_uppercase, 0 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x81,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetListPort", ROMlib_carbon_GetListPort, 4 | (UINT64_C(4) << 3), 0x7570c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListVerticalScrollBar", ROMlib_carbon_GetListVerticalScrollBar, 4 | (UINT64_C(4) << 3), 0x75760, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListHorizontalScrollBar", ROMlib_carbon_GetListHorizontalScrollBar, 4 | (UINT64_C(4) << 3), 0x7576c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListFlags", ROMlib_carbon_GetListFlags, 4 | (UINT64_C(4) << 3), 0x75778, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListSelectionFlags", ROMlib_carbon_GetListSelectionFlags, 4 | (UINT64_C(4) << 3), 0x75788, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListActive", ROMlib_carbon_GetListActive, 4 | (UINT64_C(4) << 3), 0x75798, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListClickTime", ROMlib_carbon_GetListClickTime, 4 | (UINT64_C(4) << 3), 0x757a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListClickLoop", ROMlib_carbon_GetListClickLoop, 4 | (UINT64_C(4) << 3), 0x757d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListRefCon", ROMlib_carbon_GetListRefCon, 4 | (UINT64_C(4) << 3), 0x757e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListDefinition", ROMlib_carbon_GetListDefinition, 4 | (UINT64_C(4) << 3), 0x757f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListUserHandle", ROMlib_carbon_GetListUserHandle, 4 | (UINT64_C(4) << 3), 0x757fc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListDataHandle", ROMlib_carbon_GetListDataHandle, 4 | (UINT64_C(4) << 3), 0x75828, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListViewBounds", ROMlib_carbon_GetListViewBounds, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x756f0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListCellIndent", ROMlib_carbon_GetListCellIndent, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75718, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListCellSize", ROMlib_carbon_GetListCellSize, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x7572c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetListVisibleCells", ROMlib_carbon_GetListVisibleCells, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75740,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListClickLocation", ROMlib_carbon_GetListClickLocation, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x757b0,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListMouseLocation", ROMlib_carbon_GetListMouseLocation, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x757c4,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetListDataBounds", ROMlib_carbon_GetListDataBounds, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75808, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListViewBounds", ROMlib_carbon_SetListViewBounds, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75834, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListCellIndent", ROMlib_carbon_SetListCellIndent, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75858, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListLastClick", ROMlib_carbon_SetListLastClick, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75898, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListPort", ROMlib_carbon_SetListPort, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x7584c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListClickTime", ROMlib_carbon_SetListClickTime, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75870, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListClickLoop", ROMlib_carbon_SetListClickLoop, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75884, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListRefCon", ROMlib_carbon_SetListRefCon, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x758b0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListFlags", ROMlib_carbon_SetListFlags, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x758c4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetListSelectionFlags", ROMlib_carbon_SetListSelectionFlags, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x758d8,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetListUserHandle", ROMlib_carbon_SetListUserHandle, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x758ec, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlHilite", ROMlib_carbon_GetControlHilite, 4 | (UINT64_C(4) << 3), 0x72914, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsControlHilited", ROMlib_carbon_IsControlHilited, 4 | (UINT64_C(4) << 3), 0x72900, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetControlDataHandle", ROMlib_carbon_GetControlDataHandle, 4 | (UINT64_C(4) << 3), 0x72920, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlOwner", ROMlib_carbon_GetControlOwner, 4 | (UINT64_C(4) << 3), 0x7292c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetControlBounds", ROMlib_carbon_SetControlBounds, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x72990, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlDataHandle", ROMlib_carbon_SetControlDataHandle, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x729b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlPopupMenuHandle", ROMlib_carbon_GetControlPopupMenuHandle, 4 | (UINT64_C(4) << 3), 0x72938, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetControlPopupMenuID", ROMlib_carbon_GetControlPopupMenuID, 4 | (UINT64_C(4) << 3), 0x72964, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetControlPopupMenuHandle", ROMlib_carbon_SetControlPopupMenuHandle, (UINT64_C(4) << 3) | (UINT64_C(4) << 6),
     0x729c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetControlPopupMenuID", ROMlib_carbon_SetControlPopupMenuID, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x729ec,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuWidth", ROMlib_carbon_GetMenuWidth, 4 | (UINT64_C(4) << 3), 0x75260, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuHeight", ROMlib_carbon_GetMenuHeight, 4 | (UINT64_C(4) << 3), 0x7527c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuID", ROMlib_carbon_SetMenuID, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x7530c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuWidth", ROMlib_carbon_SetMenuWidth, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75320, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetMenuHeight", ROMlib_carbon_SetMenuHeight, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75334, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetMenuTitle", ROMlib_carbon_GetMenuTitle, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x75298, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogCancelItem", ROMlib_carbon_GetDialogCancelItem, 4 | (UINT64_C(4) << 3), 0x72a24, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogKeyboardFocusItem", ROMlib_carbon_GetDialogKeyboardFocusItem, 4 | (UINT64_C(4) << 3), 0x72a2c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetDialogPort", ROMlib_carbon_GetDialogPort, 4 | (UINT64_C(4) << 3), 0x72a88, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetApFontID", ROMlib_carbon_LMGetApFontID, 4, 0xa7568, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetApplZone", ROMlib_carbon_LMGetApplZone, 4, 0xa73a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBootDrive", ROMlib_carbon_LMGetBootDrive, 4, 0xa7300, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBufPtr", ROMlib_carbon_LMGetBufPtr, 4, 0xa7260, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBufTgDate", ROMlib_carbon_LMGetBufTgDate, 4, 0xa742c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBufTgFBkNum", ROMlib_carbon_LMGetBufTgFBkNum, 4, 0xa741c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBufTgFFlg", ROMlib_carbon_LMGetBufTgFFlg, 4, 0xa740c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetBufTgFNum", ROMlib_carbon_LMGetBufTgFNum, 4, 0xa73fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCPUFlag", ROMlib_carbon_LMGetCPUFlag, 4, 0xa7280, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCurApName", ROMlib_carbon_LMGetCurApName, 4, 0xa74fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCurApRefNum", ROMlib_carbon_LMGetCurApRefNum, 4, 0xa74dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCurPageOption", ROMlib_carbon_LMGetCurPageOption, 4, 0xa7538, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCurPitch", ROMlib_carbon_LMGetCurPitch, 4, 0xa7380, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCurStackBase", ROMlib_carbon_LMGetCurStackBase, 4, 0xa74ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetCursorNew", ROMlib_carbon_LMGetCursorNew, 4, 0xa7760, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetDefltStack", ROMlib_carbon_LMGetDefltStack, 4, 0xa744c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetDeviceList", ROMlib_carbon_LMGetDeviceList, 4, 0xa749c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetDiskFormatingHFSDefaults", ROMlib_carbon_LMGetDiskFormatingHFSDefaults, 4, 0xa7790, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LMGetFinderName", ROMlib_carbon_LMGetFinderName, 4, 0xa73b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetFractEnable", ROMlib_carbon_LMGetFractEnable, 4, 0xa7708, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetGZMoveHnd", ROMlib_carbon_LMGetGZMoveHnd, 4, 0xa746c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetGZRootHnd", ROMlib_carbon_LMGetGZRootHnd, 4, 0xa745c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetHeapEnd", ROMlib_carbon_LMGetHeapEnd, 4, 0xa7270, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetHighHeapMark", ROMlib_carbon_LMGetHighHeapMark, 4, 0xa7770, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetHiliteMode", ROMlib_carbon_LMGetHiliteMode, 4, 0xa7548, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetHiliteRGB", ROMlib_carbon_LMGetHiliteRGB, 4 | (UINT64_C(4) << 3), 0xa7728, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetIntlSpec", ROMlib_carbon_LMGetIntlSpec, 4, 0xa76b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetJStash", ROMlib_carbon_LMGetJStash, 4, 0xa74cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetKbdLast", ROMlib_carbon_LMGetKbdLast, 4, 0xa7310, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetKbdType", ROMlib_carbon_LMGetKbdType, 4, 0xa7320, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetKeyRepThresh", ROMlib_carbon_LMGetKeyRepThresh, 4, 0xa72c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetKeyThresh", ROMlib_carbon_LMGetKeyThresh, 4, 0xa72b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetLastFOND", ROMlib_carbon_LMGetLastFOND, 4, 0xa76f8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetLastSPExtra", ROMlib_carbon_LMGetLastSPExtra, 4, 0xa7698, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetLvl2DT", ROMlib_carbon_LMGetLvl2DT, 4 | (UINT64_C(4) << 3), 0xa72d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetMainDevice", ROMlib_carbon_LMGetMainDevice, 4, 0xa748c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetMemErr", ROMlib_carbon_LMGetMemErr, 4, 0xa7330, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetMemTop", ROMlib_carbon_LMGetMemTop, 4, 0xa7250, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetMinStack", ROMlib_carbon_LMGetMinStack, 4, 0xa743c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetMinusOne", ROMlib_carbon_LMGetMinusOne, 4, 0xa75c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetOneOne", ROMlib_carbon_LMGetOneOne, 4, 0xa75b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetPrintErr", ROMlib_carbon_LMGetPrintErr, 4, 0xa7558, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetQDColors", ROMlib_carbon_LMGetQDColors, 4, 0xa74ac, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetResErr", ROMlib_carbon_LMGetResErr, 4, 0xa75fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetResLoad", ROMlib_carbon_LMGetResLoad, 4, 0xa75ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetRndSeed", ROMlib_carbon_LMGetRndSeed, 4, 0xa7290, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSEvtEnb", ROMlib_carbon_LMGetSEvtEnb, 4, 0xa72a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetScrDmpEnb", ROMlib_carbon_LMGetScrDmpEnb, 4, 0xa73ec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetScrHRes", ROMlib_carbon_LMGetScrHRes, 4, 0xa7240, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetScrVRes", ROMlib_carbon_LMGetScrVRes, 4, 0xa7230, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSdVolume", ROMlib_carbon_LMGetSdVolume, 4, 0xa7340, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSoundBase", ROMlib_carbon_LMGetSoundBase, 4, 0xa7360, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSoundLevel", ROMlib_carbon_LMGetSoundLevel, 4, 0xa7370, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSoundPtr", ROMlib_carbon_LMGetSoundPtr, 4, 0xa7350, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetStackLowPoint", ROMlib_carbon_LMGetStackLowPoint, 4, 0xa7780, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSysFontFam", ROMlib_carbon_LMGetSysFontFam, 4, 0xa76d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSysFontSize", ROMlib_carbon_LMGetSysFontSize, 4, 0xa76e8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSysMap", ROMlib_carbon_LMGetSysMap, 4, 0xa75dc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSysResName", ROMlib_carbon_LMGetSysResName, 4, 0xa7634, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetSysZone", ROMlib_carbon_LMGetSysZone, 4, 0xa7390, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetTheGDevice", ROMlib_carbon_LMGetTheGDevice, 4, 0xa7718, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetTheMenu", ROMlib_carbon_LMGetTheMenu, 4, 0xa75d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetTmpResLoad", ROMlib_carbon_LMGetTmpResLoad, 4, 0xa76a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetToExtFS", ROMlib_carbon_LMGetToExtFS, 4, 0xa747c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetToolScratch", ROMlib_carbon_LMGetToolScratch, 4, 0xa7578, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetWidthListHand", ROMlib_carbon_LMGetWidthListHand, 4, 0xa74bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetWidthPtr", ROMlib_carbon_LMGetWidthPtr, 4, 0xa7678, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetWidthTabHandle", ROMlib_carbon_LMGetWidthTabHandle, 4, 0xa7688, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMGetWordRedraw", ROMlib_carbon_LMGetWordRedraw, 4, 0xa76c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetApFontID", ROMlib_carbon_LMSetApFontID, (UINT64_C(4) << 3), 0xa7570, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetApplZone", ROMlib_carbon_LMSetApplZone, (UINT64_C(4) << 3), 0xa73a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBootDrive", ROMlib_carbon_LMSetBootDrive, (UINT64_C(4) << 3), 0xa7308, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBufPtr", ROMlib_carbon_LMSetBufPtr, (UINT64_C(4) << 3), 0xa7268, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBufTgDate", ROMlib_carbon_LMSetBufTgDate, (UINT64_C(4) << 3), 0xa7434, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBufTgFBkNum", ROMlib_carbon_LMSetBufTgFBkNum, (UINT64_C(4) << 3), 0xa7424, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBufTgFFlg", ROMlib_carbon_LMSetBufTgFFlg, (UINT64_C(4) << 3), 0xa7414, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetBufTgFNum", ROMlib_carbon_LMSetBufTgFNum, (UINT64_C(4) << 3), 0xa7404, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCPUFlag", ROMlib_carbon_LMSetCPUFlag, (UINT64_C(4) << 3), 0xa7288, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCurApName", ROMlib_carbon_LMSetCurApName, (UINT64_C(4) << 3), 0xa7508, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCurApRefNum", ROMlib_carbon_LMSetCurApRefNum, (UINT64_C(4) << 3), 0xa74e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCurPageOption", ROMlib_carbon_LMSetCurPageOption, (UINT64_C(4) << 3), 0xa7540, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCurPitch", ROMlib_carbon_LMSetCurPitch, (UINT64_C(4) << 3), 0xa7388, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCurStackBase", ROMlib_carbon_LMSetCurStackBase, (UINT64_C(4) << 3), 0xa74f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetCursorNew", ROMlib_carbon_LMSetCursorNew, (UINT64_C(4) << 3), 0xa7768, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetDefltStack", ROMlib_carbon_LMSetDefltStack, (UINT64_C(4) << 3), 0xa7454, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetDeviceList", ROMlib_carbon_LMSetDeviceList, (UINT64_C(4) << 3), 0xa74a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetDiskFormatingHFSDefaults", ROMlib_carbon_LMSetDiskFormatingHFSDefaults, (UINT64_C(4) << 3), 0xa77a0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LMSetFinderName", ROMlib_carbon_LMSetFinderName, (UINT64_C(4) << 3), 0xa73bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetFractEnable", ROMlib_carbon_LMSetFractEnable, (UINT64_C(4) << 3), 0xa7710, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetGZMoveHnd", ROMlib_carbon_LMSetGZMoveHnd, (UINT64_C(4) << 3), 0xa7474, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetGZRootHnd", ROMlib_carbon_LMSetGZRootHnd, (UINT64_C(4) << 3), 0xa7464, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetHeapEnd", ROMlib_carbon_LMSetHeapEnd, (UINT64_C(4) << 3), 0xa7278, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetHighHeapMark", ROMlib_carbon_LMSetHighHeapMark, (UINT64_C(4) << 3), 0xa7778, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetHiliteMode", ROMlib_carbon_LMSetHiliteMode, (UINT64_C(4) << 3), 0xa7550, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetHiliteRGB", ROMlib_carbon_LMSetHiliteRGB, (UINT64_C(4) << 3), 0xa7744, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetIntlSpec", ROMlib_carbon_LMSetIntlSpec, (UINT64_C(4) << 3), 0xa76c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetJStash", ROMlib_carbon_LMSetJStash, (UINT64_C(4) << 3), 0xa74d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetKbdLast", ROMlib_carbon_LMSetKbdLast, (UINT64_C(4) << 3), 0xa7318, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetKbdType", ROMlib_carbon_LMSetKbdType, (UINT64_C(4) << 3), 0xa7328, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetKeyRepThresh", ROMlib_carbon_LMSetKeyRepThresh, (UINT64_C(4) << 3), 0xa72c8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetKeyThresh", ROMlib_carbon_LMSetKeyThresh, (UINT64_C(4) << 3), 0xa72b8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetLastFOND", ROMlib_carbon_LMSetLastFOND, (UINT64_C(4) << 3), 0xa7700, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetLastSPExtra", ROMlib_carbon_LMSetLastSPExtra, (UINT64_C(4) << 3), 0xa76a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetLvl2DT", ROMlib_carbon_LMSetLvl2DT, (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0xa72e8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LMSetMainDevice", ROMlib_carbon_LMSetMainDevice, (UINT64_C(4) << 3), 0xa7494, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetMemErr", ROMlib_carbon_LMSetMemErr, (UINT64_C(4) << 3), 0xa7338, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetMemTop", ROMlib_carbon_LMSetMemTop, (UINT64_C(4) << 3), 0xa7258, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetMinStack", ROMlib_carbon_LMSetMinStack, (UINT64_C(4) << 3), 0xa7444, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetMinusOne", ROMlib_carbon_LMSetMinusOne, (UINT64_C(4) << 3), 0xa75cc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetOneOne", ROMlib_carbon_LMSetOneOne, (UINT64_C(4) << 3), 0xa75bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetPrintErr", ROMlib_carbon_LMSetPrintErr, (UINT64_C(4) << 3), 0xa7560, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetQDColors", ROMlib_carbon_LMSetQDColors, (UINT64_C(4) << 3), 0xa74b4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetResErr", ROMlib_carbon_LMSetResErr, (UINT64_C(4) << 3), 0xa7604, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetResLoad", ROMlib_carbon_LMSetResLoad, (UINT64_C(4) << 3), 0xa75f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetRndSeed", ROMlib_carbon_LMSetRndSeed, (UINT64_C(4) << 3), 0xa7298, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSEvtEnb", ROMlib_carbon_LMSetSEvtEnb, (UINT64_C(4) << 3), 0xa72a8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetScrDmpEnb", ROMlib_carbon_LMSetScrDmpEnb, (UINT64_C(4) << 3), 0xa73f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetScrHRes", ROMlib_carbon_LMSetScrHRes, (UINT64_C(4) << 3), 0xa7248, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetScrVRes", ROMlib_carbon_LMSetScrVRes, (UINT64_C(4) << 3), 0xa7238, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSdVolume", ROMlib_carbon_LMSetSdVolume, (UINT64_C(4) << 3), 0xa7348, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSoundBase", ROMlib_carbon_LMSetSoundBase, (UINT64_C(4) << 3), 0xa7368, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSoundLevel", ROMlib_carbon_LMSetSoundLevel, (UINT64_C(4) << 3), 0xa7378, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSoundPtr", ROMlib_carbon_LMSetSoundPtr, (UINT64_C(4) << 3), 0xa7358, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetStackLowPoint", ROMlib_carbon_LMSetStackLowPoint, (UINT64_C(4) << 3), 0xa7788, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSysFontFam", ROMlib_carbon_LMSetSysFontFam, (UINT64_C(4) << 3), 0xa76e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSysFontSize", ROMlib_carbon_LMSetSysFontSize, (UINT64_C(4) << 3), 0xa76f0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSysMap", ROMlib_carbon_LMSetSysMap, (UINT64_C(4) << 3), 0xa75e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSysResName", ROMlib_carbon_LMSetSysResName, (UINT64_C(4) << 3), 0xa7640, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetSysZone", ROMlib_carbon_LMSetSysZone, (UINT64_C(4) << 3), 0xa7398, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetTheGDevice", ROMlib_carbon_LMSetTheGDevice, (UINT64_C(4) << 3), 0xa7720, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetTmpResLoad", ROMlib_carbon_LMSetTmpResLoad, (UINT64_C(4) << 3), 0xa76b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetToExtFS", ROMlib_carbon_LMSetToExtFS, (UINT64_C(4) << 3), 0xa7484, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetToolScratch", ROMlib_carbon_LMSetToolScratch, (UINT64_C(4) << 3), 0xa7584, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetWidthListHand", ROMlib_carbon_LMSetWidthListHand, (UINT64_C(4) << 3), 0xa74c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetWidthPtr", ROMlib_carbon_LMSetWidthPtr, (UINT64_C(4) << 3), 0xa7680, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"LMSetWidthTabHandle", ROMlib_carbon_LMSetWidthTabHandle, (UINT64_C(4) << 3), 0xa7690, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"LMSetWordRedraw", ROMlib_carbon_LMSetWordRedraw, (UINT64_C(4) << 3), 0xa76d0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCompare", ROMlib_carbon_cf_string_compare,
     4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9), 0xe5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCompareWithOptions", ROMlib_carbon_cf_string_compare_options,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12) | (UINT64_C(5) << 15), 0xd8,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"__CFStringMakeConstantString", ROMlib_carbon_cf_string_constant, PTR1(5), 0xf0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringCreateCopy", ROMlib_carbon_cf_string_copy, 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x186,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringHasPrefix", ROMlib_carbon_cf_string_prefix, PTR2(4), 0xa3, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringHasSuffix", ROMlib_carbon_cf_string_suffix, PTR2(4), 0x1a0, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringFind", ROMlib_carbon_cf_string_find,
     (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9) | (UINT64_C(5) << 12), 0x193, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetIntValue", ROMlib_carbon_cf_string_int, PTR1(4), 0x136, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"HRGetHTMLRenderingLibVersion", carbon_HRGetHTMLRenderingLibVersion, ROMLIB_CARBON_PPC_FRAME, 0x2ba40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterURLToFSSpecUPP", carbon_HRRegisterURLToFSSpecUPP, ROMLIB_CARBON_PPC_FRAME, 0x2cb94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterURLToFSSpecUPP", carbon_HRUnregisterURLToFSSpecUPP, ROMLIB_CARBON_PPC_FRAME, 0x2cc00, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterWasURLVisitedUPP", carbon_HRRegisterWasURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x2c9f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterWasURLVisitedUPP", carbon_HRUnregisterWasURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x2ca60, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterNewURLUPP", carbon_HRRegisterNewURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x2cac4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterNewURLUPP", carbon_HRUnregisterNewURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x2cb30, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterURLToFSRefUPP", carbon_HRRegisterURLToFSRefUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d7f4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterURLToFSRefUPP", carbon_HRUnregisterURLToFSRefUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d860, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterNewCFURLUPP", carbon_HRRegisterNewCFURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d724, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterNewCFURLUPP", carbon_HRUnregisterNewCFURLUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d790, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRRegisterWasCFURLVisitedUPP", carbon_HRRegisterWasCFURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d654, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUnregisterWasCFURLVisitedUPP", carbon_HRUnregisterWasCFURLVisitedUPP, ROMLIB_CARBON_PPC_FRAME, 0x2d6c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRGetRootURL", carbon_HRGetRootURL, ROMLIB_CARBON_PPC_FRAME, 0x2c574, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetBaseURL", carbon_HRGetBaseURL, ROMLIB_CARBON_PPC_FRAME, 0x2c608, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetHTMLURL", carbon_HRGetHTMLURL, ROMLIB_CARBON_PPC_FRAME, 0x2c69c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetTitle", carbon_HRGetTitle, ROMLIB_CARBON_PPC_FRAME, 0x2c730, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetHTMLFile", carbon_HRGetHTMLFile, ROMLIB_CARBON_PPC_FRAME, 0x2c7c4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetRootURLAsCFString", carbon_HRGetRootURLAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x2d1d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetBaseURLAsCFString", carbon_HRGetBaseURLAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x2d268, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetHTMLURLAsCFURL", carbon_HRGetHTMLURLAsCFURL, ROMLIB_CARBON_PPC_FRAME, 0x2d2fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetTitleAsCFString", carbon_HRGetTitleAsCFString, ROMLIB_CARBON_PPC_FRAME, 0x2d390, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetHTMLFileAsFSRef", carbon_HRGetHTMLFileAsFSRef, ROMLIB_CARBON_PPC_FRAME, 0x2d424, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToFSRef", carbon_HRGoToFSRef, ROMLIB_CARBON_PPC_FRAME, 0x2cf9c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToCFURL", carbon_HRGoToCFURL, ROMLIB_CARBON_PPC_FRAME, 0x2d028, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToAnchorCFString", carbon_HRGoToAnchorCFString, ROMLIB_CARBON_PPC_FRAME, 0x2d0b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToData", carbon_HRGoToData, ROMLIB_CARBON_PPC_FRAME, 0x2d148, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRForceQuickdraw", carbon_HRForceQuickdraw, ROMLIB_CARBON_PPC_FRAME, 0x2c0f4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRSetGrowboxCutout", carbon_HRSetGrowboxCutout, ROMLIB_CARBON_PPC_FRAME, 0x2c2a0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRDisposeReference", carbon_HRDisposeReference, ROMLIB_CARBON_PPC_FRAME, 0x2bb44, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRScreenConfigurationChanged", carbon_HRScreenConfigurationChanged, ROMLIB_CARBON_PPC_FRAME, 0x2bc44, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRFreeMemory", carbon_HRFreeMemory, ROMLIB_CARBON_PPC_FRAME, 0x2bbc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRScrollToImageLocation32", carbon_HRScrollToImageLocation32, ROMLIB_CARBON_PPC_FRAME, 0x2cf18, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRActivate", carbon_HRActivate, ROMLIB_CARBON_PPC_FRAME, 0x2bda4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRDeactivate", carbon_HRDeactivate, ROMLIB_CARBON_PPC_FRAME, 0x2be24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToFile", carbon_HRGoToFile, ROMLIB_CARBON_PPC_FRAME, 0x2c334, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToURL", carbon_HRGoToURL, ROMLIB_CARBON_PPC_FRAME, 0x2c3c0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToPtr", carbon_HRGoToPtr, ROMLIB_CARBON_PPC_FRAME, 0x2c4e0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGoToAnchor", carbon_HRGoToAnchor, ROMLIB_CARBON_PPC_FRAME, 0x2c44c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRIsHREvent", carbon_HRIsHREvent, ROMLIB_CARBON_PPC_FRAME, 0x2bc90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRDraw", carbon_HRDraw, ROMLIB_CARBON_PPC_FRAME, 0x2bea4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRSetEmbeddingControl", carbon_HRSetEmbeddingControl, ROMLIB_CARBON_PPC_FRAME, 0x2cd7c, NULL,
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},
    {"HRSetGrafPtr", carbon_HRSetGrafPtr, ROMLIB_CARBON_PPC_FRAME, 0x2bd10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRSetRenderingRect", carbon_HRSetRenderingRect, ROMLIB_CARBON_PPC_FRAME, 0x2bf38, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRGetRenderedImageSize32", carbon_HRGetRenderedImageSize32, ROMLIB_CARBON_PPC_FRAME, 0x2ce94, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRGetRenderedImageSize", carbon_HRGetRenderedImageSize, ROMLIB_CARBON_PPC_FRAME, 0x2bfcc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRSetDrawBorder", carbon_HRSetDrawBorder, ROMLIB_CARBON_PPC_FRAME, 0x2c20c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRScrollToLocation", carbon_HRScrollToLocation, ROMLIB_CARBON_PPC_FRAME, 0x2c060, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRNewReference", carbon_HRNewReference, ROMLIB_CARBON_PPC_FRAME, 0x2bac0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRNewReferenceInWindow", carbon_HRNewReferenceInWindow, ROMLIB_CARBON_PPC_FRAME, 0x2cc64, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRSetWindowRef", carbon_HRSetWindowRef, ROMLIB_CARBON_PPC_FRAME, 0x2cce8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRDrawInPort", carbon_HRDrawInPort, ROMLIB_CARBON_PPC_FRAME, 0x2ce10, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRSetScrollbarState", carbon_HRSetScrollbarState, ROMLIB_CARBON_PPC_FRAME, 0x2c188, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilCreateFullURL", ROMlib_carbon_html_create_full_url, ROMLIB_CARBON_PPC_FRAME, 0x2c858, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilGetFSSpecFromURL", ROMlib_carbon_html_get_fsspec_from_url, ROMLIB_CARBON_PPC_FRAME, 0x2c8dc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilGetURLFromFSSpec", ROMlib_carbon_html_get_url_from_fsspec, ROMLIB_CARBON_PPC_FRAME, 0x2c960, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilCreateFullCFURL", ROMlib_carbon_html_create_full_cfurl, ROMLIB_CARBON_PPC_FRAME, 0x2d4b8, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilGetFSRefFromURL", ROMlib_carbon_html_get_fsref_from_url, ROMLIB_CARBON_PPC_FRAME, 0x2d53c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"HRUtilGetURLFromFSRef", ROMlib_carbon_html_get_url_from_fsref, ROMLIB_CARBON_PPC_FRAME, 0x2d5c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyAbsoluteURL", ROMlib_carbon_cf_url_absolute, PTR1(5), 0x116, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyFileSystemPath", ROMlib_carbon_cf_url_filesystem_path, 5 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6),
     0x121, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetFileSystemRepresentation", ROMlib_carbon_cf_url_filesystem_bytes,
     4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12), 0xca, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"_CFURLAlloc", ROMlib_carbon_cf_url_alloc, 5 | (UINT64_C(4) << 3), 0x6ac8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"_CFURLInitWithString", ROMlib_carbon_cf_url_initialize, PTR2(0) | (UINT64_C(5) << 9), 0x7084, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFURLCreateWithString", ROMlib_carbon_cf_url_create_string,
     5 | (UINT64_C(5) << 3) | (UINT64_C(5) << 6) | (UINT64_C(4) << 9), 0xd5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateWithBytes", ROMlib_carbon_cf_url_create_bytes,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12) | (UINT64_C(4) << 15),
     0x113, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateData", ROMlib_carbon_cf_url_create_data,
     5 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12), 0x19c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateWithFileSystemPath", ROMlib_carbon_cf_url_create_file,
     5 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12), 0x13d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateWithFileSystemPathRelativeToBase", ROMlib_carbon_cf_url_create_file_base,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12) | (UINT64_C(4) << 15),
     0x12b, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateCopyDeletingLastPathComponent", ROMlib_carbon_cf_url_delete_last,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x29, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateCopyAppendingPathExtension", ROMlib_carbon_cf_url_append_extension,
     5 | (UINT64_C(5) << 3) | (UINT64_C(5) << 6) | (UINT64_C(4) << 9), 0x13f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateCopyDeletingPathExtension", ROMlib_carbon_cf_url_delete_extension,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xb2, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyHostName", ROMlib_carbon_cf_url_host, PTR1(5), 0x1c8, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyUserName", ROMlib_carbon_cf_url_user, PTR1(5), 0x75, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyPassword", ROMlib_carbon_cf_url_password, PTR1(5), 0xb9, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyParameterString", ROMlib_carbon_cf_url_parameters, PTR2(5), 0xe4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyQueryString", ROMlib_carbon_cf_url_query, PTR2(5), 0x123, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyFragment", ROMlib_carbon_cf_url_fragment, PTR2(5), 0x13b, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetPortNumber", ROMlib_carbon_cf_url_port, PTR1(4), 0x190, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"__CFURLReservedPtr", ROMlib_carbon_cf_url_reserved, PTR1(5), 0x9258, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"__CFURLSetReservedPtr", ROMlib_carbon_cf_url_set_reserved, PTR2(0), 0x9260, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFURLCopyPathExtension", ROMlib_carbon_cf_url_extension, PTR1(5), 0x8b, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateFromFileSystemRepresentation", ROMlib_carbon_cf_url_from_bytes,
     5 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12), 0x1a6, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateFromFileSystemRepresentationRelativeToBase", ROMlib_carbon_cf_url_from_bytes_base,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12) | (UINT64_C(4) << 15), 0xd7,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateFromFSRef", ROMlib_carbon_cf_url_from_fsref, 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x3b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetFSRef", ROMlib_carbon_cf_url_get_fsref, PTR2(4), 0x1da, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetTypeID", ROMlib_carbon_cf_url_type_id, 4, 0x6a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCanBeDecomposed", ROMlib_carbon_cf_url_decomposable, PTR1(4), 0x1b3, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetString", ROMlib_carbon_cf_url_string, PTR1(5), 0x40, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLGetBaseURL", ROMlib_carbon_cf_url_base, PTR1(5), 0x187, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLHasDirectoryPath", ROMlib_carbon_cf_url_directory, PTR1(4), 0xb6, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyScheme", ROMlib_carbon_cf_url_scheme, PTR1(5), 0x8d, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyNetLocation", ROMlib_carbon_cf_url_net_location, PTR1(5), 0x6d, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyPath", ROMlib_carbon_cf_url_path, PTR1(5), 0x13e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyStrictPath", ROMlib_carbon_cf_url_strict_path, PTR2(5), 0x145, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyResourceSpecifier", ROMlib_carbon_cf_url_resource, PTR1(5), 0x42, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCopyLastPathComponent", ROMlib_carbon_cf_url_last_component, PTR1(5), 0xf4, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFURLCreateCopyAppendingPathComponent", ROMlib_carbon_cf_url_append,
     5 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12), 0x191, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCreate", ROMlib_carbon_cf_bundle_create, 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x1a4,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetLocalInfoDictionary", ROMlib_carbon_cf_bundle_local_info, PTR1(5), 0x1c5, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetVersionNumber", ROMlib_carbon_cf_bundle_version, PTR1(4), 0x1bc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetDevelopmentRegion", ROMlib_carbon_cf_bundle_development, PTR1(5), 0x1dd, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleUnloadExecutable", ROMlib_carbon_cf_bundle_unload, PTR1(0), 0xbc, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetFunctionPointersForNames", ROMlib_carbon_cf_bundle_functions, PTR2(0) | (UINT64_C(5) << 9), 0xc3,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetDataPointersForNames", ROMlib_carbon_cf_bundle_data_pointers, PTR2(0) | (UINT64_C(5) << 9), 0x88,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetTypeID", ROMlib_carbon_cf_bundle_type_id, 4, 0x1d7, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleCopyBundleURL", ROMlib_carbon_cf_bundle_url, PTR1(5), 0x1a1, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetInfoDictionary", ROMlib_carbon_cf_bundle_info, PTR1(5), 0x6c, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetValueForInfoDictionaryKey", ROMlib_carbon_cf_bundle_info_value, PTR2(5), 0x163, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetIdentifier", ROMlib_carbon_cf_bundle_identifier, PTR1(5), 0x1cb, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleIsExecutableLoaded", ROMlib_carbon_cf_bundle_loaded, PTR1(4), 0x3e, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleLoadExecutable", ROMlib_carbon_cf_bundle_load, PTR1(4), 0x32, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetPlugIn", ROMlib_carbon_cf_bundle_plugin, PTR1(5), 0x1e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},

    {"CFStringGetMaximumSizeForEncoding", ROMlib_carbon_cf_maximum_encoding_size,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x21, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertEncodingToNSStringEncoding", ROMlib_carbon_cf_encoding_to_ns, 4 | (UINT64_C(4) << 3), 0xde,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertNSStringEncodingToEncoding", ROMlib_carbon_cf_ns_to_encoding, 4 | (UINT64_C(4) << 3), 0x1cd,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertEncodingToWindowsCodepage", ROMlib_carbon_cf_encoding_to_windows, 4 | (UINT64_C(4) << 3), 0x44,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringConvertWindowsCodepageToEncoding", ROMlib_carbon_cf_windows_to_encoding, 4 | (UINT64_C(4) << 3), 0xa9,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringIsEncodingAvailable", ROMlib_carbon_cf_encoding_available, 4 | (UINT64_C(4) << 3), 0x16f,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetMostCompatibleMacStringEncoding", ROMlib_carbon_cf_compatible_mac_encoding, 4 | (UINT64_C(4) << 3),
     0x19a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetBytes", ROMlib_carbon_cf_string_bytes,
     4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(4) << 18) | (UINT64_C(4) << 21) | (UINT64_C(4) << 24) | (UINT64_C(5) << 27),
     0x17a, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetFastestEncoding", ROMlib_carbon_cf_string_fastest, PTR1(4), 0x158, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetCString", ROMlib_carbon_cf_string_c,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(5) << 12), 0x12f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetCStringPtr", ROMlib_carbon_cf_string_c_pointer, 5 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6), 0x46,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetPascalStringPtr", ROMlib_carbon_cf_string_pascal_pointer, 5 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6),
     0x107, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetPascalString", ROMlib_carbon_cf_string_pascal,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(5) << 12), 0x148, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetFunctionPointerForName", ROMlib_carbon_cf_bundle_function, PTR2(5), 0x189, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFBundleGetDataPointerForName", ROMlib_carbon_cf_bundle_data, PTR2(5), 0x157, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFUniCharIsMemberOf", ROMlib_carbon_cf_unichar_member, 4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6), 0x461fc,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"CFStringGetCharacterAtIndex", ROMlib_carbon_cf_string_character, 4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6),
     0x18e, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFStringGetCharacters", ROMlib_carbon_cf_string_get_characters,
     (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12), 0xb8, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayGetTypeID", ROMlib_carbon_cf_array_type_id, 4, 0x7b, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayCreate", ROMlib_carbon_cf_array_create,
     5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(5) << 12), 0xd0, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFRetain", ROMlib_carbon_cf_retain, 5 | (UINT64_C(5) << 3), 0x17c, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFRelease", ROMlib_carbon_cf_release, UINT64_C(5) << 3, 0x1ca, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFGetRetainCount", ROMlib_carbon_cf_retain_count, 4 | (UINT64_C(5) << 3), 0xa7, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFGetAllocator", ROMlib_carbon_cf_get_allocator, 5 | (UINT64_C(5) << 3), 0x11f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorGetDefault", ROMlib_carbon_cf_allocator_default, 5, 0x82, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorGetTypeID", ROMlib_carbon_cf_allocator_type_id, 4, 0x1e2, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorCreate", ROMlib_carbon_cf_allocator_create, 5 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xc2,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorAllocate", ROMlib_carbon_cf_allocator_allocate,
     5 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9), 0x167, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorReallocate", ROMlib_carbon_cf_allocator_reallocate,
     5 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(5) << 12), 0x3a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorDeallocate", ROMlib_carbon_cf_allocator_deallocate, (UINT64_C(5) << 3) | (UINT64_C(5) << 6), 0x164,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorGetContext", ROMlib_carbon_cf_allocator_context, (UINT64_C(5) << 3) | (UINT64_C(5) << 6), 0x175,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFAllocatorGetPreferredSizeForSize", ROMlib_carbon_cf_allocator_preferred,
     4 | (UINT64_C(4) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9), 0x85, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayBSearchValues", ROMlib_carbon_cf_array_search,
     4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(4) << 15) |
         (UINT64_C(5) << 18),
     0x110, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFArrayApplyFunction", ROMlib_carbon_cf_array_apply,
     (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(4) << 9) | (UINT64_C(4) << 12) | (UINT64_C(5) << 15), 0x1c1,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"GetGWorld", ROMlib_carbon_get_gworld, PTR2(0), 0xab0c4},
    {"GetGWorldDevice", ROMlib_carbon_gworld_device, PTR1(5), 0xab3c8, "InterfaceLib"},
    {"GetGWorldPixMap", ROMlib_carbon_gworld_pixmap, PTR1(5), 0xab508},
    {"GetPixBaseAddr", ROMlib_carbon_pix_base_addr, PTR1(5), 0xab304},
    {"GetPixelsState", ROMlib_carbon_pixels_state, PTR1(4), 0xab28c},
    {"CFAbsoluteTimeGetCurrent", ROMlib_carbon_cf_absolute_time, ROMLIB_CARBON_DOUBLE_RESULT, 0x8a,
     "CoreFoundationLib"},
    {"CFTimeZoneCopyAbbreviation", ROMlib_cfx_CFTimeZoneCopyAbbreviation, ROMLIB_CARBON_PPC_FRAME, 0x184,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCopyAbbreviationDictionary", ROMlib_cfx_CFTimeZoneCopyAbbreviationDictionary, ROMLIB_CARBON_PPC_FRAME,
     0x61, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCopyKnownNames", ROMlib_cfx_CFTimeZoneCopyKnownNames, ROMLIB_CARBON_PPC_FRAME, 0x170,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCreateWithName", ROMlib_cfx_CFTimeZoneCreateWithName, ROMLIB_CARBON_PPC_FRAME, 0x19b,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneSetAbbreviationDictionary", ROMlib_cfx_CFTimeZoneSetAbbreviationDictionary, ROMLIB_CARBON_PPC_FRAME,
     0xa8, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCopyDefault", ROMlib_cfx_CFTimeZoneCopyDefault, ROMLIB_CARBON_PPC_FRAME, 0xf3, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCopySystem", ROMlib_cfx_CFTimeZoneCopySystem, ROMLIB_CARBON_PPC_FRAME, 0xef, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCreate", ROMlib_cfx_CFTimeZoneCreate, ROMLIB_CARBON_PPC_FRAME, 0x171, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneCreateWithTimeIntervalFromGMT", ROMlib_cfx_CFTimeZoneCreateWithTimeIntervalFromGMT,
     ROMLIB_CARBON_PPC_FRAME, 0x1e3, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneGetData", ROMlib_cfx_CFTimeZoneGetData, ROMLIB_CARBON_PPC_FRAME, 0x2f, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneGetName", ROMlib_cfx_CFTimeZoneGetName, ROMLIB_CARBON_PPC_FRAME, 0x1bb, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneGetSecondsFromGMT", ROMlib_cfx_CFTimeZoneGetSecondsFromGMT,
     ROMLIB_CARBON_PPC_FRAME | ROMLIB_CARBON_DOUBLE_RESULT, 0x1e0, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneGetTypeID", ROMlib_cfx_CFTimeZoneGetTypeID, ROMLIB_CARBON_PPC_FRAME, 0x18a, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneIsDaylightSavingTime", ROMlib_cfx_CFTimeZoneIsDaylightSavingTime, ROMLIB_CARBON_PPC_FRAME, 0x95,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneResetSystem", ROMlib_cfx_CFTimeZoneResetSystem, ROMLIB_CARBON_PPC_FRAME, 0x66, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFTimeZoneSetDefault", ROMlib_cfx_CFTimeZoneSetDefault, ROMLIB_CARBON_PPC_FRAME, 0xa1, "CoreFoundationLib",
     ROMLIB_CARBON_PPC_ONLY},
    {"CFDateGetAbsoluteTime", ROMlib_carbon_cf_date_frame, ROMLIB_CARBON_PPC_FRAME | ROMLIB_CARBON_DOUBLE_RESULT, 0x3d,
     "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},
    {"CFDateGetTimeIntervalSinceDate", ROMlib_carbon_cf_date_interval, PTR2(ROMLIB_CARBON_DOUBLE_RESULT), 0x125,
     "CoreFoundationLib"},
    {"CFDateCompare", ROMlib_carbon_cf_date_compare, 4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9),
     0x58, "CoreFoundationLib"},
    {"CFArrayGetCount", ROMlib_carbon_cf_array_count, PTR1(4), 0xf8, "CoreFoundationLib"},
    {"CFStringGetLength", ROMlib_carbon_cf_string_length, PTR1(4), 0xda, "CoreFoundationLib"},
    {"CFStringGetCharactersPtr", ROMlib_carbon_cf_string_characters, PTR1(5), 0x146, "CoreFoundationLib"},
    {"CFArrayGetValueAtIndex", ROMlib_carbon_cf_array_value, 4 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6), 0x22,
     "CoreFoundationLib"},
    {"CFArrayGetValues", ROMlib_carbon_cf_array_values,
     (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12), 0xed, "CoreFoundationLib"},
    {"CFGetTypeID", ROMlib_carbon_cf_type_id, PTR1(4), 0x87, "CoreFoundationLib"},
    {"CFDataGetLength", ROMlib_carbon_cf_data_length, PTR1(4), 0x16d, "CoreFoundationLib"},
    {"CFDataGetBytePtr", ROMlib_carbon_cf_data_bytes, PTR1(5), 0x98, "CoreFoundationLib"},
    {"CFDataGetMutableBytePtr", ROMlib_carbon_cf_data_bytes, PTR1(5), 0x1bd, "CoreFoundationLib"},
    {"CFDataGetBytes", ROMlib_carbon_cf_data_get_bytes,
     (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9) | (UINT64_C(5) << 12), 0xe9, "CoreFoundationLib"},
    {"CheckSumDataPtr", carbon_tbu_CheckSumDataPtr, ROMLIB_CARBON_PPC_FRAME, 0x528, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"CheckSumDataHandle", carbon_tbu_CheckSumDataHandle, ROMLIB_CARBON_PPC_FRAME, 0x5ac, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memswap", carbon_tbu_memswap, ROMLIB_CARBON_PPC_FRAME, 0x3a30, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HGetStateLock", carbon_tbu_HGetStateLock, ROMLIB_CARBON_PPC_FRAME, 0x3b44, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HGetStateUnlock", carbon_tbu_HGetStateUnlock, ROMLIB_CARBON_PPC_FRAME, 0x3ba4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsPortOnscreen", carbon_tbu_IsPortOnscreen, ROMLIB_CARBON_PPC_FRAME, 0x3f38, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ShouldDrawOffscreen", carbon_tbu_ShouldDrawOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x3f84, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"CountStackListElements", carbon_tbu_CountStackListElements, ROMLIB_CARBON_PPC_FRAME, 0x2da8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetStackListElementSize", carbon_tbu_GetStackListElementSize, ROMLIB_CARBON_PPC_FRAME, 0x2db4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetStackListHeaderSize", carbon_tbu_GetStackListHeaderSize, ROMLIB_CARBON_PPC_FRAME, 0x2dc0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetStackListElementFromIndex", carbon_tbu_GetStackListElementFromIndex, ROMLIB_CARBON_PPC_FRAME, 0x2654, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TopOfStackList", carbon_tbu_TopOfStackList, ROMLIB_CARBON_PPC_FRAME, 0x2898, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"BottomOfStackList", carbon_tbu_BottomOfStackList, ROMLIB_CARBON_PPC_FRAME, 0x2930, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HeadOfStackList", carbon_tbu_HeadOfStackList, ROMLIB_CARBON_PPC_FRAME, 0x2b70, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TailOfStackList", carbon_tbu_TailOfStackList, ROMLIB_CARBON_PPC_FRAME, 0x2c08, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetFlatStackListSize", carbon_tbu_GetFlatStackListSize, ROMLIB_CARBON_PPC_FRAME, 0x311c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NewStackList", carbon_tbu_NewStackList, ROMLIB_CARBON_PPC_FRAME, 0x210c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NewStackListSys", carbon_tbu_NewStackListSys, ROMLIB_CARBON_PPC_FRAME, 0x2150, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ClearStackList", carbon_tbu_ClearStackList, ROMLIB_CARBON_PPC_FRAME, 0x2290, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DisposeStackList", carbon_tbu_DisposeStackList, ROMLIB_CARBON_PPC_FRAME, 0x232c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"CopyStackList", carbon_tbu_CopyStackList, ROMLIB_CARBON_PPC_FRAME, 0x235c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"InsertStackListElement", carbon_tbu_InsertStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x23f4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ReplaceStackListElement", carbon_tbu_ReplaceStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x24f4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"PushStackListElement", carbon_tbu_PushStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x26f0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"EnqueueStackListElement", carbon_tbu_EnqueueStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x29c8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveStackListElement", carbon_tbu_RemoveStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x2550, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"PopStackListElement", carbon_tbu_PopStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x2718, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DequeueStackListElement", carbon_tbu_DequeueStackListElement, ROMLIB_CARBON_PPC_FRAME, 0x29f0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SearchStackList", carbon_tbu_SearchStackList, ROMLIB_CARBON_PPC_FRAME, 0x2dcc, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SearchStackListFirstFourBytes", carbon_tbu_SearchStackListFirstFourBytes, ROMLIB_CARBON_PPC_FRAME, 0x2eac, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ConvertAndAppendStackList", carbon_tbu_ConvertAndAppendStackList, ROMLIB_CARBON_PPC_FRAME, 0x2f78, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FlattenStackListToBuffer", carbon_tbu_FlattenStackListToBuffer, ROMLIB_CARBON_PPC_FRAME, 0x3130, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ReplaceStackListFromFlatBuffer", carbon_tbu_ReplaceStackListFromFlatBuffer, ROMLIB_CARBON_PPC_FRAME, 0x3200, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBProcessManagerExists", carbon_tbu_HLTBProcessManagerExists, ROMLIB_CARBON_PPC_FRAME, 0x928, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBEnableProcessSwitching", carbon_tbu_HLTBEnableProcessSwitching, ROMLIB_CARBON_PPC_FRAME, 0x934, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBDisableProcessSwitching", carbon_tbu_HLTBDisableProcessSwitching, ROMLIB_CARBON_PPC_FRAME, 0x968, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBGetSystemProcess", carbon_tbu_HLTBGetSystemProcess, ROMLIB_CARBON_PPC_FRAME, 0x12b0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBIsSystemProcess", carbon_tbu_HLTBIsSystemProcess, ROMLIB_CARBON_PPC_FRAME, 0x12d4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBIsSameProcess", carbon_tbu_HLTBIsSameProcess, ROMLIB_CARBON_PPC_FRAME, 0x99c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBIsCurrentProcess", carbon_tbu_HLTBIsCurrentProcess, ROMLIB_CARBON_PPC_FRAME, 0xa1c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBIsFrontProcess", carbon_tbu_HLTBIsFrontProcess, ROMLIB_CARBON_PPC_FRAME, 0xaac, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBIsCurrentProcessFrontProcess", carbon_tbu_HLTBIsCurrentProcessFrontProcess, ROMLIB_CARBON_PPC_FRAME, 0xb3c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBGetCurrentProcess", carbon_tbu_HLTBGetCurrentProcess, ROMLIB_CARBON_PPC_FRAME, 0xba0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBGetFrontProcess", carbon_tbu_HLTBGetFrontProcess, ROMLIB_CARBON_PPC_FRAME, 0xc0c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBGetNextProcess", carbon_tbu_HLTBGetNextProcess, ROMLIB_CARBON_PPC_FRAME, 0xc78, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBFindProcess", carbon_tbu_HLTBFindProcess, ROMLIB_CARBON_PPC_FRAME, 0xce8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBYieldBlueTask", carbon_tbu_HLTBYieldBlueTask, ROMLIB_CARBON_PPC_FRAME, 0xd94, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SafePenPat", carbon_tbu_SafePenPat, ROMLIB_CARBON_PPC_FRAME, 0x179c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SafeBackPat", carbon_tbu_SafeBackPat, ROMLIB_CARBON_PPC_FRAME, 0x1830, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetColorTableColor", carbon_tbu_GetColorTableColor, ROMLIB_CARBON_PPC_FRAME, 0x18c4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetColorTableColor", carbon_tbu_SetColorTableColor, ROMLIB_CARBON_PPC_FRAME, 0x1940, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TestControlFeature", carbon_tbu_TestControlFeature, ROMLIB_CARBON_PPC_FRAME, 0x1b00, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxGetTextBounds", carbon_tbu_ToolboxGetTextBounds, ROMLIB_CARBON_PPC_FRAME, 0x1bb8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxGetTextWidth", carbon_tbu_ToolboxGetTextWidth, ROMLIB_CARBON_PPC_FRAME, 0x1c9c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxGetStringWidth", carbon_tbu_ToolboxGetStringWidth, ROMLIB_CARBON_PPC_FRAME, 0x1d24, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxGetStringPenAdvance", carbon_tbu_ToolboxGetStringPenAdvance, ROMLIB_CARBON_PPC_FRAME, 0x1d94, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxGetTextPenAdvance", carbon_tbu_ToolboxGetTextPenAdvance, ROMLIB_CARBON_PPC_FRAME, 0x1db8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetHandleSizeClear", carbon_tbu_SetHandleSizeClear, ROMLIB_CARBON_PPC_FRAME, 0x3ac4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NewRgnSys", carbon_tbu_NewRgnSys, ROMLIB_CARBON_PPC_FRAME, 0x3d00, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsPageableSystemHeapAvailable", carbon_tbu_IsPageableSystemHeapAvailable, ROMLIB_CARBON_PPC_FRAME, 0x3a24, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetSystemAllocationZone", carbon_tbu_GetSystemAllocationZone, ROMLIB_CARBON_PPC_FRAME, 0x3dd0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TrapAvailable", carbon_tbu_TrapAvailable, ROMLIB_CARBON_PPC_FRAME, 0x4e4c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetWindowFeature", carbon_tbu_SetWindowFeature, ROMLIB_CARBON_PPC_FRAME, 0x4fb4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TestWindowFeature", carbon_tbu_TestWindowFeature, ROMLIB_CARBON_PPC_FRAME, 0x5008, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FSpEqual", carbon_tbu_FSpEqual, ROMLIB_CARBON_PPC_FRAME, 0x5744, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetProcessFSSpec", carbon_tbu_GetProcessFSSpec, ROMLIB_CARBON_PPC_FRAME, 0x587c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"UseWindowFont", carbon_tbu_UseWindowFont, ROMLIB_CARBON_PPC_FRAME, 0x3270, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"UseSystemFont", carbon_tbu_UseSystemFont, ROMLIB_CARBON_PPC_FRAME, 0x3308, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SaveFontState", carbon_tbu_SaveFontState, ROMLIB_CARBON_PPC_FRAME, 0x339c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RestoreFontState", carbon_tbu_RestoreFontState, ROMLIB_CARBON_PPC_FRAME, 0x3400, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NormalizeGlyphState", carbon_tbu_NormalizeGlyphState, ROMLIB_CARBON_PPC_FRAME, 0x3458, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RestoreGlyphState", carbon_tbu_RestoreGlyphState, ROMLIB_CARBON_PPC_FRAME, 0x34c4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"AreMultipleLanguagesInstalled", carbon_tbu_AreMultipleLanguagesInstalled, ROMLIB_CARBON_PPC_FRAME, 0x3844, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetSystemFontForWindow", carbon_tbu_GetSystemFontForWindow, ROMLIB_CARBON_PPC_FRAME, 0x3880, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetSystemFontForWindow", carbon_tbu_SetSystemFontForWindow, ROMLIB_CARBON_PPC_FRAME, 0x3904, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetSystemFontForCurLayer", carbon_tbu_SetSystemFontForCurLayer, ROMLIB_CARBON_PPC_FRAME, 0x3990, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBAllocPreferredHeap", carbon_tbu_HLTBAllocPreferredHeap, ROMLIB_CARBON_PPC_FRAME, 0x3e10, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBAllocSecondaryHeap", carbon_tbu_HLTBAllocSecondaryHeap, ROMLIB_CARBON_PPC_FRAME, 0x3e90, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBAllocFinished", carbon_tbu_HLTBAllocFinished, ROMLIB_CARBON_PPC_FRAME, 0x3ef8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NewCollectionSys", carbon_tbu_NewCollectionSys, ROMLIB_CARBON_PPC_FRAME, 0x3d60, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetColorAndPenState", carbon_tbu_GetColorAndPenState, ROMLIB_CARBON_PPC_FRAME, 0x1308, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetColorAndPenState", carbon_tbu_SetColorAndPenState, ROMLIB_CARBON_PPC_FRAME, 0x1450, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NormalizeForegroundAndPen", carbon_tbu_NormalizeForegroundAndPen, ROMLIB_CARBON_PPC_FRAME, 0x155c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NormalizeColorAndPen", carbon_tbu_NormalizeColorAndPen, ROMLIB_CARBON_PPC_FRAME, 0x15dc, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SmartCopyMask", carbon_tbu_SmartCopyMask, ROMLIB_CARBON_PPC_FRAME, 0x1de4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ControlIsVisible", carbon_tbu_ControlIsVisible, ROMLIB_CARBON_PPC_FRAME, 0x1ec0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsDrawingNecessary", carbon_tbu_IsDrawingNecessary, ROMLIB_CARBON_PPC_FRAME, 0x2074, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetupClipForDrawing", carbon_tbu_SetupClipForDrawing, ROMLIB_CARBON_PPC_FRAME, 0x1f8c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RestoreClipAfterDrawing", carbon_tbu_RestoreClipAfterDrawing, ROMLIB_CARBON_PPC_FRAME, 0x2028, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SwitchToWindowManagerPort", carbon_tbu_SwitchToWindowManagerPort, ROMLIB_CARBON_PPC_FRAME, 0x19ac, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SwitchOutOfWindowManagerPort", carbon_tbu_SwitchOutOfWindowManagerPort, ROMLIB_CARBON_PPC_FRAME, 0x1a9c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SendWindowMessage", carbon_tbu_SendWindowMessage, ROMLIB_CARBON_PPC_FRAME, 0x506c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TBGetToolboxDefaults", carbon_tbu_TBGetToolboxDefaults, ROMLIB_CARBON_PPC_FRAME, 0x624c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"TBGetStoredCollection", carbon_tbu_TBGetStoredCollection, ROMLIB_CARBON_PPC_FRAME, 0x627c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetFSSpecFromFileRefNum", carbon_tbu_GetFSSpecFromFileRefNum, ROMLIB_CARBON_PPC_FRAME, 0x57bc, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBNewGWorld", carbon_tbu_HLTBNewGWorld, ROMLIB_CARBON_PPC_FRAME, 0x3c04, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"NewHashTable", carbon_tbu_NewHashTable, ROMLIB_CARBON_PPC_FRAME, 0x5148, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DisposeHashTable", carbon_tbu_DisposeHashTable, ROMLIB_CARBON_PPC_FRAME, 0x5298, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HashItemKeyCombination", carbon_tbu_HashItemKeyCombination, ROMLIB_CARBON_PPC_FRAME, 0x54e4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IterateHashTable", carbon_tbu_IterateHashTable, ROMLIB_CARBON_PPC_FRAME, 0x556c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetUpControlFont", carbon_tbu_SetUpControlFont, ROMLIB_CARBON_PPC_FRAME, 0x351c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetUpFontStyle", carbon_tbu_SetUpFontStyle, ROMLIB_CARBON_PPC_FRAME, 0x364c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxMemAllocate", carbon_tbu_ToolboxMemAllocate, ROMLIB_CARBON_PPC_FRAME, 0x354, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ToolboxMemRelease", carbon_tbu_ToolboxMemRelease, ROMLIB_CARBON_PPC_FRAME, 0x3f8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"CleanupAllocations", carbon_tbu_CleanupAllocations, ROMLIB_CARBON_PPC_FRAME, 0x464, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ReorientOffscreen", carbon_tbu_ReorientOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x4ad4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DisposeOffscreen", carbon_tbu_DisposeOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x4a78, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SwitchBackOnscreen", carbon_tbu_SwitchBackOnscreen, ROMLIB_CARBON_PPC_FRAME, 0x4824, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SwitchToOffscreen", carbon_tbu_SwitchToOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x462c, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"StartDrawingOffscreen", carbon_tbu_StartDrawingOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x3fdc, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"StartDrawingOffscreenAndCopyDest", carbon_tbu_StartDrawingOffscreenAndCopyDest, ROMLIB_CARBON_PPC_FRAME, 0x4110,
     "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DoneDrawingOffscreen", carbon_tbu_DoneDrawingOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x4384, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"BlitOffscreen", carbon_tbu_BlitOffscreen, ROMLIB_CARBON_PPC_FRAME, 0x48a0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"OffscreenMatches", carbon_tbu_OffscreenMatches, ROMLIB_CARBON_PPC_FRAME, 0x44e4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RegisterToolboxListener", carbon_tbu_RegisterToolboxListener, ROMLIB_CARBON_PPC_FRAME, 0x5bf8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RegisterSystemToolboxListener", carbon_tbu_RegisterSystemToolboxListener, ROMLIB_CARBON_PPC_FRAME, 0x5c48,
     "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"UnregisterToolboxListener", carbon_tbu_UnregisterToolboxListener, ROMLIB_CARBON_PPC_FRAME, 0x5c98, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"UnregisterToolboxListenersForProcess", carbon_tbu_UnregisterToolboxListenersForProcess, ROMLIB_CARBON_PPC_FRAME,
     0x5dd4, "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"BroadcastToolboxMessage", carbon_tbu_BroadcastToolboxMessage, ROMLIB_CARBON_PPC_FRAME, 0x5f20, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetHashedItem", carbon_tbu_GetHashedItem, ROMLIB_CARBON_PPC_FRAME, 0x52d0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveHashedItem", carbon_tbu_RemoveHashedItem, ROMLIB_CARBON_PPC_FRAME, 0x53d0, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RMRemoveResFileFromSearchPath", carbon_tbu_RMRemoveResFileFromSearchPath, ROMLIB_CARBON_PPC_FRAME, 0x5a10,
     "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RMAddResFileToSearchPath", carbon_tbu_RMAddResFileToSearchPath, ROMLIB_CARBON_PPC_FRAME, 0x5aac, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FindApplicationByCreator", carbon_tbu_FindApplicationByCreator, ROMLIB_CARBON_PPC_FRAME, 0x58c4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FSpFindApplicationByCreator", carbon_tbu_FSpFindApplicationByCreator, ROMLIB_CARBON_PPC_FRAME, 0x59e0,
     "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FindFileInFolderByTypeAndCreator", carbon_tbu_FindFileInFolderByTypeAndCreator, ROMLIB_CARBON_PPC_FRAME, 0x5b28,
     "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBInterProcessCall", carbon_tbu_HLTBInterProcessCall, ROMLIB_CARBON_PPC_FRAME, 0xff4, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBInterProcessCallForAllProcesses", carbon_tbu_HLTBInterProcessCallForAllProcesses, ROMLIB_CARBON_PPC_FRAME,
     0xe04, "ToolboxUtils", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBLaunchApplication", carbon_tbu_HLTBLaunchApplication, ROMLIB_CARBON_PPC_FRAME, 0x1164, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBPSNToProcessRef", carbon_tbu_HLTBPSNToProcessRef, ROMLIB_CARBON_PPC_FRAME, 0x920, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HLTBProcessRefToPSN", carbon_tbu_HLTBProcessRefToPSN, ROMLIB_CARBON_PPC_FRAME, 0x924, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"InstallTrapPatch", carbon_tbu_InstallTrapPatch, ROMLIB_CARBON_PPC_FRAME, 0x4eb8, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"LoadNativeTraps", carbon_tbu_LoadNativeTraps, ROMLIB_CARBON_PPC_FRAME, 0x4f28, "ToolboxUtils",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlProperty", carbon_ctl_GetControlProperty, ROMLIB_CARBON_PPC_FRAME, 0xa6c8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlPropertySize", carbon_ctl_GetControlPropertySize, ROMLIB_CARBON_PPC_FRAME, 0xa70c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetControlProperty", carbon_ctl_SetControlProperty, ROMLIB_CARBON_PPC_FRAME, 0xa750, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveControlProperty", carbon_ctl_RemoveControlProperty, ROMLIB_CARBON_PPC_FRAME, 0xa794, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlPropertyAttributes", carbon_ctl_GetControlPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0xa7d8,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ChangeControlPropertyAttributes", carbon_ctl_ChangeControlPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0xa81c,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlSystemProperty", carbon_ctl_GetControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0xa860, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlSystemPropertySize", carbon_ctl_GetControlSystemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0xa8a4,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetControlSystemProperty", carbon_ctl_SetControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0xa8d8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveControlSystemProperty", carbon_ctl_RemoveControlSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0xa914,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlSystemPropertyAttributes", carbon_ctl_GetControlSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0xa940, "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ChangeControlSystemPropertyAttributes", carbon_ctl_ChangeControlSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0xa974, "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsValidControlHandle", carbon_ctl_IsValidControlHandle, ROMLIB_CARBON_PPC_FRAME, 0x2c84, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetControlID", carbon_ctl_SetControlID, ROMLIB_CARBON_PPC_FRAME, 0x2ccc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlID", carbon_ctl_GetControlID, ROMLIB_CARBON_PPC_FRAME, 0x2d54, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlAction", carbon_ctl___GetControlAction, ROMLIB_CARBON_PPC_FRAME, 0x3db4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlAction", carbon_ctl___SetControlAction, ROMLIB_CARBON_PPC_FRAME, 0x3e18, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlReference", carbon_ctl___GetControlReference, ROMLIB_CARBON_PPC_FRAME, 0x3e78, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlReference", carbon_ctl___SetControlReference, ROMLIB_CARBON_PPC_FRAME, 0x3edc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlTitle", carbon_ctl___GetControlTitle, ROMLIB_CARBON_PPC_FRAME, 0x3f3c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlVariant", carbon_ctl___GetControlVariant, ROMLIB_CARBON_PPC_FRAME, 0x5c80, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetWindowProperty", carbon_win_SetWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x27c8, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowPropertySize", carbon_win_GetWindowPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x2914, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowProperty", carbon_win_GetWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x2a0c, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveWindowProperty", carbon_win_RemoveWindowProperty, ROMLIB_CARBON_PPC_FRAME, 0x2af0, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowPropertyAttributes", carbon_win_GetWindowPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2bf4,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ChangeWindowPropertyAttributes", carbon_win_ChangeWindowPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x2ca8,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetWindowSystemProperty", carbon_win_SetWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x2dec, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowSystemPropertySize", carbon_win_GetWindowSystemPropertySize, ROMLIB_CARBON_PPC_FRAME, 0x2f04,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowSystemProperty", carbon_win_GetWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x2fd8, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RemoveWindowSystemProperty", carbon_win_RemoveWindowSystemProperty, ROMLIB_CARBON_PPC_FRAME, 0x3078, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowSystemPropertyAttributes", carbon_win_GetWindowSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME, 0x3158,
     "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ChangeWindowSystemPropertyAttributes", carbon_win_ChangeWindowSystemPropertyAttributes, ROMLIB_CARBON_PPC_FRAME,
     0x31e8, "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowClass", carbon_win_GetWindowClass, ROMLIB_CARBON_PPC_FRAME, 0x00ec, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowAttributes", carbon_win_GetWindowAttributes, ROMLIB_CARBON_PPC_FRAME, 0x0150, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"CloneWindow", carbon_win_CloneWindow, ROMLIB_CARBON_PPC_FRAME, 0x0ea0, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowOwnerCount", carbon_win_GetWindowOwnerCount, ROMLIB_CARBON_PPC_FRAME, 0x0efc, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsValidWindowPtr", carbon_win_IsValidWindowPtr, ROMLIB_CARBON_PPC_FRAME, 0x21d4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__IsControlVisible", carbon_ctl___IsControlVisible, ROMLIB_CARBON_PPC_FRAME, 0x7e8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__IsControlActive", carbon_ctl___IsControlActive, ROMLIB_CARBON_PPC_FRAME, 0x868, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__ActivateControl", carbon_ctl___ActivateControl, ROMLIB_CARBON_PPC_FRAME, 0x8e4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__DeactivateControl", carbon_ctl___DeactivateControl, ROMLIB_CARBON_PPC_FRAME, 0x994, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlFeatures", carbon_ctl___GetControlFeatures, ROMLIB_CARBON_PPC_FRAME, 0x1424, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetControlDragTrackingEnabled", carbon_ctl_SetControlDragTrackingEnabled, ROMLIB_CARBON_PPC_FRAME, 0xb0fc,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsControlDragTrackingEnabled", carbon_ctl_IsControlDragTrackingEnabled, ROMLIB_CARBON_PPC_FRAME, 0xb160,
     "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsAutomaticControlDragTrackingEnabledForWindow", carbon_ctl_IsAutomaticControlDragTrackingEnabledForWindow,
     ROMLIB_CARBON_PPC_FRAME, 0xb214, "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetRootControl", carbon_ctl___GetRootControl, ROMLIB_CARBON_PPC_FRAME, 0x5cc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlData", carbon_ctl___SetControlData, ROMLIB_CARBON_PPC_FRAME, 0x1510, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlData", carbon_ctl___GetControlData, ROMLIB_CARBON_PPC_FRAME, 0x15b4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlDataSize", carbon_ctl___GetControlDataSize, ROMLIB_CARBON_PPC_FRAME, 0x1678, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__ScrollDelay", carbon_ctl___ScrollDelay, ROMLIB_CARBON_PPC_FRAME, 0x20b4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlValue", carbon_ctl___GetControlValue, ROMLIB_CARBON_PPC_FRAME, 0x3988, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlValue", carbon_ctl___SetControlValue, ROMLIB_CARBON_PPC_FRAME, 0x3a30, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlMaximum", carbon_ctl___GetControlMaximum, ROMLIB_CARBON_PPC_FRAME, 0x3aec, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlMaximum", carbon_ctl___SetControlMaximum, ROMLIB_CARBON_PPC_FRAME, 0x3b94, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetControlMinimum", carbon_ctl___GetControlMinimum, ROMLIB_CARBON_PPC_FRAME, 0x3c50, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlMinimum", carbon_ctl___SetControlMinimum, ROMLIB_CARBON_PPC_FRAME, 0x3cf8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowWidgetHilite", carbon_win_GetWindowWidgetHilite, ROMLIB_CARBON_PPC_FRAME, 0x5c18, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"AreFloatingWindowsVisible", carbon_win_AreFloatingWindowsVisible, ROMLIB_CARBON_PPC_FRAME, 0x8910, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"AreFloatingWindowsActive", carbon_win_AreFloatingWindowsActive, ROMLIB_CARBON_PPC_FRAME, 0x8940, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"FrontNonFloatingWindow", carbon_win_FrontNonFloatingWindow, ROMLIB_CARBON_PPC_FRAME, 0x8cf4, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowIdealUserState", carbon_win_GetWindowIdealUserState, ROMLIB_CARBON_PPC_FRAME, 0xfe28, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetWindowIdealUserState", carbon_win_SetWindowIdealUserState, ROMLIB_CARBON_PPC_FRAME, 0xfea8, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"InternalMonitorDesktopListChanged", carbon_win_InternalMonitorDesktopListChanged, ROMLIB_CARBON_PPC_FRAME,
     0x19244, "WindowsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetKeyboardFocus", carbon_ctl___GetKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x10ac, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetAutomaticControlDragTrackingEnabledForWindow", carbon_ctl_SetAutomaticControlDragTrackingEnabledForWindow,
     ROMLIB_CARBON_PPC_FRAME, 0xb1e0, "ControlsLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetSuperControl", carbon_ctl___GetSuperControl, ROMLIB_CARBON_PPC_FRAME, 0x173c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__CountSubControls", carbon_ctl___CountSubControls, ROMLIB_CARBON_PPC_FRAME, 0x1808, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetIndexedSubControl", carbon_ctl___GetIndexedSubControl, ROMLIB_CARBON_PPC_FRAME, 0x18e4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetKeyboardFocus", carbon_ctl___SetKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x116c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__ClearKeyboardFocus", carbon_ctl___ClearKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x1254, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__AdvanceKeyboardFocus", carbon_ctl___AdvanceKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x12ec, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__ReverseKeyboardFocus", carbon_ctl___ReverseKeyboardFocus, ROMLIB_CARBON_PPC_FRAME, 0x1388, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlSupervisor", carbon_ctl___SetControlSupervisor, ROMLIB_CARBON_PPC_FRAME, 0x19d8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetBestControlRect", carbon_ctl___GetBestControlRect, ROMLIB_CARBON_PPC_FRAME, 0x1ac8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetAuxiliaryControlRecord", carbon_ctl___GetAuxiliaryControlRecord, ROMLIB_CARBON_PPC_FRAME, 0x60d8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__TestControl", carbon_ctl___TestControl, ROMLIB_CARBON_PPC_FRAME, 0x25dc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlFontStyle", carbon_ctl___SetControlFontStyle, ROMLIB_CARBON_PPC_FRAME, 0x1bd0, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetUpControlBackground", carbon_ctl___SetUpControlBackground, ROMLIB_CARBON_PPC_FRAME, 0x1c90, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HandleControlContextualMenuClick", carbon_ctl_HandleControlContextualMenuClick, ROMLIB_CARBON_PPC_FRAME, 0xc98, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__HandleControlKey", carbon_ctl___HandleControlKey, ROMLIB_CARBON_PPC_FRAME, 0xeec, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__FindControlUnderMouse", carbon_ctl___FindControlUnderMouse, ROMLIB_CARBON_PPC_FRAME, 0xab4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__DrawControlInCurrentPort", carbon_ctl___DrawControlInCurrentPort, ROMLIB_CARBON_PPC_FRAME, 0x26c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__Draw1Control", carbon_ctl___Draw1Control, ROMLIB_CARBON_PPC_FRAME, 0x2654, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__DrawControls", carbon_ctl___DrawControls, ROMLIB_CARBON_PPC_FRAME, 0x277c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__UpdateControls", carbon_ctl___UpdateControls, ROMLIB_CARBON_PPC_FRAME, 0x28cc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__FindControl", carbon_ctl___FindControl, ROMLIB_CARBON_PPC_FRAME, 0x2ab0, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__KillControls", carbon_ctl___KillControls, ROMLIB_CARBON_PPC_FRAME, 0x2bec, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__IdleControls", carbon_ctl___IdleControls, ROMLIB_CARBON_PPC_FRAME, 0xfa4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlVisibility", carbon_ctl___SetControlVisibility, ROMLIB_CARBON_PPC_FRAME, 0x1f0c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__ShowControl", carbon_ctl___ShowControl, ROMLIB_CARBON_PPC_FRAME, 0x211c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__HideControl", carbon_ctl___HideControl, ROMLIB_CARBON_PPC_FRAME, 0x21e8, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__MoveControl", carbon_ctl___MoveControl, ROMLIB_CARBON_PPC_FRAME, 0x2320, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SizeControl", carbon_ctl___SizeControl, ROMLIB_CARBON_PPC_FRAME, 0x242c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__HiliteControl", carbon_ctl___HiliteControl, ROMLIB_CARBON_PPC_FRAME, 0x24bc, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__EmbedControl", carbon_ctl___EmbedControl, ROMLIB_CARBON_PPC_FRAME, 0x668, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__AutoEmbedControl", carbon_ctl___AutoEmbedControl, ROMLIB_CARBON_PPC_FRAME, 0x744, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__HandleControlClick", carbon_ctl___HandleControlClick, ROMLIB_CARBON_PPC_FRAME, 0xbac, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetControlByID", carbon_ctl_GetControlByID, ROMLIB_CARBON_PPC_FRAME, 0x2de4, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__SetControlTitle", carbon_ctl___SetControlTitle, ROMLIB_CARBON_PPC_FRAME, 0x3fac, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"__GetNewControl", carbon_ctl___GetNewControl, ROMLIB_CARBON_PPC_FRAME, 0x570c, "ControlsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowBounds", carbon_win_GetWindowBounds, ROMLIB_CARBON_PPC_FRAME, 0xed90, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowStructureWidths", carbon_win_GetWindowStructureWidths, ROMLIB_CARBON_PPC_FRAME, 0x10258, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"IsWindowInStandardState", carbon_win_IsWindowInStandardState, ROMLIB_CARBON_PPC_FRAME, 0xff2c, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"GetWindowContentColor", carbon_win_GetWindowContentColor, ROMLIB_CARBON_PPC_FRAME, 0xd31c, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"SetWindowContentColor", carbon_win_SetWindowContentColor, ROMLIB_CARBON_PPC_FRAME, 0xd234, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ShowFloatingWindows", carbon_win_ShowFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x86d8, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"HideFloatingWindows", carbon_win_HideFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x87fc, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ActivateFloatingWindows", carbon_win_ActivateFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x8954, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"DeactivateFloatingWindows", carbon_win_DeactivateFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x8a30, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"InitFloatingWindows", carbon_win_InitFloatingWindows, ROMLIB_CARBON_PPC_FRAME, 0x141fc, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"RegisterWindowNotificationProc", carbon_win_RegisterWindowNotificationProc, ROMLIB_CARBON_PPC_FRAME, 0x1381c, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"UnregisterWindowNotificationProc", carbon_win_UnregisterWindowNotificationProc, ROMLIB_CARBON_PPC_FRAME, 0x13950, "WindowsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLActivate", carbon_list__eLActivate, ROMLIB_CARBON_PPC_FRAME, 0x564, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLSetDrawingMode", carbon_list__eLSetDrawingMode, ROMLIB_CARBON_PPC_FRAME, 0x1814, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLLastClick_Hack", carbon_list__eLLastClick_Hack, ROMLIB_CARBON_PPC_FRAME, 0x31cc, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLGetCellDataLocation", carbon_list__eLGetCellDataLocation, ROMLIB_CARBON_PPC_FRAME, 0x31f4, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLGetCell", carbon_list__eLGetCell, ROMLIB_CARBON_PPC_FRAME, 0x18cc, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLAddToCell", carbon_list__eLAddToCell, ROMLIB_CARBON_PPC_FRAME, 0xa7c, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLSetCell", carbon_list__eLSetCell, ROMLIB_CARBON_PPC_FRAME, 0x1f24, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLClrCell", carbon_list__eLClrCell, ROMLIB_CARBON_PPC_FRAME, 0x1054, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLGetSelect", carbon_list__eLGetSelect, ROMLIB_CARBON_PPC_FRAME, 0x19c4, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLSetSelect", carbon_list__eLSetSelect, ROMLIB_CARBON_PPC_FRAME, 0x2048, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLNextCell", carbon_list__eLNextCell, ROMLIB_CARBON_PPC_FRAME, 0x1a9c, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLDispose", carbon_list__eLDispose, ROMLIB_CARBON_PPC_FRAME, 0x1750, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLDraw", carbon_list__eLDraw, ROMLIB_CARBON_PPC_FRAME, 0x1884, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLRect", carbon_list__eLRect, ROMLIB_CARBON_PPC_FRAME, 0x1ba8, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLCellSize", carbon_list__eLCellSize, ROMLIB_CARBON_PPC_FRAME, 0xc54, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLScroll", carbon_list__eLScroll, ROMLIB_CARBON_PPC_FRAME, 0x1cb0, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLAutoScroll", carbon_list__eLAutoScroll, ROMLIB_CARBON_PPC_FRAME, 0xbac, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLSearch", carbon_list__eLSearch, ROMLIB_CARBON_PPC_FRAME, 0x1da0, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"_eLUpdate", carbon_list__eLUpdate, ROMLIB_CARBON_PPC_FRAME, 0x24d0, "ListsLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isalnum", carbon_std_isalnum, ROMLIB_CARBON_PPC_FRAME, 0x6ec, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isalpha", carbon_std_isalpha, ROMLIB_CARBON_PPC_FRAME, 0x714, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"iscntrl", carbon_std_iscntrl, ROMLIB_CARBON_PPC_FRAME, 0x73c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isdigit", carbon_std_isdigit, ROMLIB_CARBON_PPC_FRAME, 0x764, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isgraph", carbon_std_isgraph, ROMLIB_CARBON_PPC_FRAME, 0x78c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"islower", carbon_std_islower, ROMLIB_CARBON_PPC_FRAME, 0x7b4, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isprint", carbon_std_isprint, ROMLIB_CARBON_PPC_FRAME, 0x7dc, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ispunct", carbon_std_ispunct, ROMLIB_CARBON_PPC_FRAME, 0x804, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isspace", carbon_std_isspace, ROMLIB_CARBON_PPC_FRAME, 0x82c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isupper", carbon_std_isupper, ROMLIB_CARBON_PPC_FRAME, 0x854, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isxdigit", carbon_std_isxdigit, ROMLIB_CARBON_PPC_FRAME, 0x87c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"tolower", carbon_std_tolower, ROMLIB_CARBON_PPC_FRAME, 0x8a4, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"toupper", carbon_std_toupper, ROMLIB_CARBON_PPC_FRAME, 0x8bc, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"isascii", carbon_std_isascii, ROMLIB_CARBON_PPC_FRAME, 0x8d4, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"toascii", carbon_std_toascii, ROMLIB_CARBON_PPC_FRAME, 0x8f0, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"abs", carbon_std_abs, ROMLIB_CARBON_PPC_FRAME, 0x2f0, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"labs", carbon_std_labs, ROMLIB_CARBON_PPC_FRAME, 0x9a4, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"llabs", carbon_std_llabs, ROMLIB_CARBON_PPC_FRAME, 0xbd9c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"rand", carbon_std_rand, ROMLIB_CARBON_PPC_FRAME, 0x1c0c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"srand", carbon_std_srand, ROMLIB_CARBON_PPC_FRAME, 0x1c00, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"atoi", carbon_std_atoi, ROMLIB_CARBON_PPC_FRAME, 0x37c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"atol", carbon_std_atol, ROMLIB_CARBON_PPC_FRAME, 0x444, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memccpy", carbon_std_memccpy, ROMLIB_CARBON_PPC_FRAME, 0x2cec, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memchr", carbon_std_memchr, ROMLIB_CARBON_PPC_FRAME, 0x2d30, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memcmp", carbon_std_memcmp, ROMLIB_CARBON_PPC_FRAME, 0x2d6c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memcpy", carbon_std_memcpy, ROMLIB_CARBON_PPC_FRAME, 0x2ed8, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memmove", carbon_std_memmove, ROMLIB_CARBON_PPC_FRAME, 0x30ec, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"memset", carbon_std_memset, ROMLIB_CARBON_PPC_FRAME, 0x3018, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strcat", carbon_std_strcat, ROMLIB_CARBON_PPC_FRAME, 0x4134, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strchr", carbon_std_strchr, ROMLIB_CARBON_PPC_FRAME, 0x4274, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strcmp", carbon_std_strcmp, ROMLIB_CARBON_PPC_FRAME, 0x4398, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strcoll", carbon_std_strcoll, ROMLIB_CARBON_PPC_FRAME, 0x31b8, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strcpy", carbon_std_strcpy, ROMLIB_CARBON_PPC_FRAME, 0x44b8, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strcspn", carbon_std_strcspn, ROMLIB_CARBON_PPC_FRAME, 0x4574, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strlen", carbon_std_strlen, ROMLIB_CARBON_PPC_FRAME, 0x45d8, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strncat", carbon_std_strncat, ROMLIB_CARBON_PPC_FRAME, 0x467c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strncmp", carbon_std_strncmp, ROMLIB_CARBON_PPC_FRAME, 0x484c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strncpy", carbon_std_strncpy, ROMLIB_CARBON_PPC_FRAME, 0x49c8, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strpbrk", carbon_std_strpbrk, ROMLIB_CARBON_PPC_FRAME, 0x4b20, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strrchr", carbon_std_strrchr, ROMLIB_CARBON_PPC_FRAME, 0x4b6c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strspn", carbon_std_strspn, ROMLIB_CARBON_PPC_FRAME, 0x4bc0, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strstr", carbon_std_strstr, ROMLIB_CARBON_PPC_FRAME, 0x4c28, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strtok", carbon_std_strtok, ROMLIB_CARBON_PPC_FRAME, 0x4c98, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"strxfrm", carbon_std_strxfrm, ROMLIB_CARBON_PPC_FRAME, 0x5b0c, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"div", carbon_std_div, ROMLIB_CARBON_PPC_FRAME, 0x13554, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"ldiv", carbon_std_ldiv, ROMLIB_CARBON_PPC_FRAME, 0x13554, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"localeconv", carbon_std_localeconv, ROMLIB_CARBON_PPC_FRAME, 0x9b4, "StdCLib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY | ROMLIB_CARBON_REQUIRE_REFERENCE},
    {"PLstrlen", ROMlib_carbon_pl_length, PTR1(2), 0xbdf, "StdCLib"},
    {"PLstrcmp", ROMlib_carbon_pl_compare, PTR2(2), 0xbf7, "StdCLib"},
    {"PLstrncmp", ROMlib_carbon_pl_compare_n, 2 | (UINT64_C(2) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9), 0xc06,
     "StdCLib"},
    {"PLstrcpy", ROMlib_carbon_pl_copy, PTR2(5), 0xbdc, "StdCLib"},
    {"PLstrncpy", ROMlib_carbon_pl_copy_n, 5 | (UINT64_C(2) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9), 0xbf0,
     "StdCLib"},
    {"PLstrcat", ROMlib_carbon_pl_append, PTR2(5), 0xbf2, "StdCLib"},
    {"PLstrncat", ROMlib_carbon_pl_append_n, 5 | (UINT64_C(2) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9), 0xbe1,
     "StdCLib"},
    {"PLstrchr", ROMlib_carbon_pl_find_char, 5 | (UINT64_C(2) << 3) | (UINT64_C(5) << 6), 0xc00, "StdCLib"},
    {"PLstrrchr", ROMlib_carbon_pl_find_last_char, 5 | (UINT64_C(2) << 3) | (UINT64_C(5) << 6), 0xbf6, "StdCLib"},
    {"PLstrpbrk", ROMlib_carbon_pl_find_any, PTR2(5), 0xbea, "StdCLib"},
    {"PLstrspn", ROMlib_carbon_pl_span, PTR2(2), 0xbfb, "StdCLib"},
    {"PLstrstr", ROMlib_carbon_pl_find_string, PTR2(5), 0xbdd, "StdCLib"},
    {"PLpos", ROMlib_carbon_pl_position, PTR2(2), 0xc02, "StdCLib"},
    {"AEGetDescData", ROMlib_carbon_get_desc_data, 2 | (UINT64_C(4) << 3) | (UINT64_C(5) << 6) | (UINT64_C(5) << 9),
     0x72454},
    {"AEGetDescDataSize", ROMlib_carbon_get_desc_data_size, PTR1(4), 0x724d8},
    {"AECheckIsRecord", ROMlib_carbon_AECheckIsRecord, ROMLIB_CARBON_PPC_FRAME, 0x723bc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AESizeOfFlattenedDesc", ROMlib_carbon_AESizeOfFlattenedDesc, ROMLIB_CARBON_PPC_FRAME, 0x72570, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AEFlattenDesc", ROMlib_carbon_AEFlattenDesc, ROMLIB_CARBON_PPC_FRAME, 0x7259c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEUnflattenDesc", ROMlib_carbon_AEUnflattenDesc, ROMLIB_CARBON_PPC_FRAME, 0x727e4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEPrintDescToHandle", ROMlib_carbon_AEPrintDescToHandle, ROMLIB_CARBON_PPC_FRAME, 0x11b4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AEGetArray", ROMlib_carbon_AEGetArray, ROMLIB_CARBON_PPC_FRAME, 0x5b3, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AEPutArray", ROMlib_carbon_AEPutArray, ROMLIB_CARBON_PPC_FRAME, 0x69d, "InterfaceLib", ROMLIB_CARBON_PPC_ONLY},
    {"AEBuildDesc", carbon_AEBuildDesc, ROMLIB_CARBON_PPC_FRAME, 0x37d8, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"vAEBuildDesc", carbon_vAEBuildDesc, ROMLIB_CARBON_PPC_FRAME, 0x3640, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEBuildParameters", carbon_AEBuildParameters, ROMLIB_CARBON_PPC_FRAME, 0x3bc4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"vAEBuildParameters", carbon_vAEBuildParameters, ROMLIB_CARBON_PPC_FRAME, 0x381c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEBuildAppleEvent", carbon_AEBuildAppleEvent, ROMLIB_CARBON_PPC_FRAME, 0x3b84, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"vAEBuildAppleEvent", carbon_vAEBuildAppleEvent, ROMLIB_CARBON_PPC_FRAME, 0x3a58, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpen", carbon_AEStreamOpen, ROMLIB_CARBON_PPC_FRAME, 0x129c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamClose", carbon_AEStreamClose, ROMLIB_CARBON_PPC_FRAME, 0x1558, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamWriteData", carbon_AEStreamWriteData, ROMLIB_CARBON_PPC_FRAME, 0x1734, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamWriteKey", carbon_AEStreamWriteKey, ROMLIB_CARBON_PPC_FRAME, 0x1754, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpenDesc", carbon_AEStreamOpenDesc, ROMLIB_CARBON_PPC_FRAME, 0x1910, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpenKeyDesc", carbon_AEStreamOpenKeyDesc, ROMLIB_CARBON_PPC_FRAME, 0x19d4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamCloseDesc", carbon_AEStreamCloseDesc, ROMLIB_CARBON_PPC_FRAME, 0x1a54, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpenRecord", carbon_AEStreamOpenRecord, ROMLIB_CARBON_PPC_FRAME, 0x1a64, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamSetRecordType", carbon_AEStreamSetRecordType, ROMLIB_CARBON_PPC_FRAME, 0x1b0c, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamCloseRecord", carbon_AEStreamCloseRecord, ROMLIB_CARBON_PPC_FRAME, 0x1b50, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpenList", carbon_AEStreamOpenList, ROMLIB_CARBON_PPC_FRAME, 0x1b60, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamCloseList", carbon_AEStreamCloseList, ROMLIB_CARBON_PPC_FRAME, 0x1c14, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamWriteDesc", carbon_AEStreamWriteDesc, ROMLIB_CARBON_PPC_FRAME, 0x1c24, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamWriteKeyDesc", carbon_AEStreamWriteKeyDesc, ROMLIB_CARBON_PPC_FRAME, 0x1d40, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamWriteAEDesc", carbon_AEStreamWriteAEDesc, ROMLIB_CARBON_PPC_FRAME, 0x1e18, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOpenEvent", carbon_AEStreamOpenEvent, ROMLIB_CARBON_PPC_FRAME, 0x1fec, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamCreateEvent", carbon_AEStreamCreateEvent, ROMLIB_CARBON_PPC_FRAME, 0x210c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"AEStreamOptionalParam", carbon_AEStreamOptionalParam, ROMLIB_CARBON_PPC_FRAME, 0x21d4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"AEReplaceDescData", ROMlib_carbon_replace_desc_data,
     2 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(5) << 9) | (UINT64_C(4) << 12), 0x72518},
    {"GetWindowPort", ROMlib_carbon_window_port, PTR1(5), 0x74a10},
    {"IsWindowHilited", ROMlib_carbon_window_hilited, PTR1(1), 0x74a14},
    {"IsWindowUpdatePending", ROMlib_carbon_window_update_pending, PTR1(1), 0x74a24},
    {"GetWindowStandardState", ROMlib_carbon_window_standard_state, PTR2(5), 0x74a6c},
    {"GetWindowUserState", ROMlib_carbon_window_user_state, PTR2(5), 0x74aa0},
    {"SetWindowStandardState", ROMlib_carbon_set_window_standard_state, PTR2(0), 0x74ad0},
    {"SetWindowUserState", ROMlib_carbon_set_window_user_state, PTR2(0), 0x74b00},
    {"SetPortWindowPort", ROMlib_carbon_set_port_window_port, PTR1(0), 0x74b2c},
    {"GetWindowPortBounds", ROMlib_carbon_window_port_bounds, PTR2(5), 0x74b58},
    {"GetWindowFromPort", ROMlib_carbon_window_from_port, PTR1(5), 0x74b9c},
    {"LockPortBits", ROMlib_carbon_lock_port_bits, PTR1(2), 0x4220, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"UnlockPortBits", ROMlib_carbon_unlock_port_bits, PTR1(2), 0x4228, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPortColor", ROMlib_carbon_port_is_color, PTR1(1), 0x72ef0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPortOffscreen", ROMlib_carbon_port_is_offscreen, PTR1(1), 0x72e7c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPortRegionBeingDefined", ROMlib_carbon_port_defining_region, PTR1(1), 0x72d3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPortPictureBeingDefined", ROMlib_carbon_port_defining_picture, PTR1(1), 0x72dbc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"IsPortPolyBeingDefined", ROMlib_carbon_port_defining_polygon, PTR1(1), 0x72e3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortBounds", ROMlib_carbon_set_port_bounds, PTR2(0), 0x73d30, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortClipRegion", ROMlib_carbon_set_port_clip, PTR2(0), 0x73e3c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortVisibleRegion", ROMlib_carbon_set_port_visible, PTR2(0), 0x73db4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortFracHPenLocation", ROMlib_carbon_set_port_fractional_pen, (UINT64_C(5) << 6) | (UINT64_C(2) << 3), 0x7442c,
     NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortGrafProcs", ROMlib_carbon_set_port_graf_procs, PTR2(0), 0x744a4, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortOpColor", ROMlib_carbon_set_port_op_color, PTR2(0), 0x742b0, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPenMode", ROMlib_carbon_set_port_pen_mode, (UINT64_C(5) << 6) | (UINT64_C(2) << 3), 0x743c0, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPenSize", ROMlib_carbon_set_port_pen_size, (UINT64_C(5) << 6) | (UINT64_C(4) << 3), 0x74354, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPortBackPixPatDirect", ROMlib_carbon_get_port_back_pixpat_direct, PTR1(5), 0x73194, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPortPenPixPatDirect", ROMlib_carbon_get_port_pen_pixpat_direct, PTR1(5), 0x73294, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"GetPortBackPixPat", ROMlib_carbon_get_port_back_pixpat, PTR2(5), 0x73200, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPortPenPixPat", ROMlib_carbon_get_port_pen_pixpat, PTR2(5), 0x73300, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPortFillPixPat", ROMlib_carbon_get_port_fill_pixpat, PTR2(5), 0x73394, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortBackPixPat", ROMlib_carbon_set_port_back_pixpat, PTR2(0), 0x7406c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPenPixPat", ROMlib_carbon_set_port_pen_pixpat, PTR2(0), 0x73f1c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortFillPixPat", ROMlib_carbon_set_port_fill_pixpat, PTR2(0), 0x74164, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortBackPixPatDirect", ROMlib_carbon_set_port_back_pixpat_direct, PTR2(0), 0x74014, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPortPenPixPatDirect", ROMlib_carbon_set_port_pen_pixpat_direct, PTR2(0), 0x73ec4, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetPortFillPixPatDirect", ROMlib_carbon_set_port_fill_pixpat_direct, PTR2(0), 0x74258, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetQDGlobalsArrow", ROMlib_carbon_set_qd_arrow, PTR1(0), 0x7485c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetPortBounds", ROMlib_carbon_port_bounds, PTR2(5), 0x72cb0},
    {"GetPortPixMap", ROMlib_carbon_port_pixmap, PTR1(5), 0x72be4},
    {"GetPortVisibleRegion", ROMlib_carbon_port_visible_region, PTR2(5), 0x72f54},
    {"GetPortClipRegion", ROMlib_carbon_port_clip_region, PTR2(5), 0x72fdc},
    {"GetPortTextFont", ROMlib_carbon_port_text_font, PTR1(2), 0x73428},
    {"GetPortTextSize", ROMlib_carbon_port_text_size, PTR1(2), 0x736e0},
    {"GetPixRowBytes", ROMlib_carbon_pix_rowbytes, PTR1(4), 0x60304},
    {"GetQDGlobalsThePort", ROMlib_carbon_qd_globals_port, 5, 0x74830},
    {"SetQDError", ROMlib_carbon_set_qd_error, UINT64_C(2) << 3, 0x72bdc},
    {"GetQDGlobalsBlack", ROMlib_carbon_qd_black, PTR1(5), 0x747a0},
    {"GetQDGlobalsWhite", ROMlib_carbon_qd_white, PTR1(5), 0x747e8},
    {"GetQDGlobalsGray", ROMlib_carbon_qd_gray, PTR1(5), 0x74758},
    {"GetQDGlobalsLightGray", ROMlib_carbon_qd_light_gray, PTR1(5), 0x74710},
    {"GetQDGlobalsDarkGray", ROMlib_carbon_qd_dark_gray, PTR1(5), 0x746c8},
    {"GetDialogWindow", ROMlib_carbon_dialog_window, PTR1(5), 0x72a10},
    {"GetDialogFromWindow", ROMlib_carbon_dialog_from_window, PTR1(5), 0x72a8c},
    {"GetDialogTextEditHandle", ROMlib_carbon_dialog_text_edit, PTR1(5), 0x72a14},
    {"GetDialogDefaultItem", ROMlib_carbon_dialog_default_item, PTR1(2), 0x72a1c},
    {"GetParamText", ROMlib_carbon_get_param_text, ROMLIB_CARBON_PPC_FRAME, 0x72a90, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"StdFilterProc", ROMlib_carbon_std_filter_proc, ROMLIB_CARBON_PPC_FRAME, 0xa8874, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"InsertDialogItem", ROMlib_carbon_insert_dialog_item, ROMLIB_CARBON_PPC_FRAME, 0x56684, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"RemoveDialogItems", ROMlib_carbon_remove_dialog_items, ROMLIB_CARBON_PPC_FRAME, 0x57adc, NULL,
     ROMLIB_CARBON_PPC_ONLY},
    {"SetDialogFont", carbon_SetDialogFont, ROMLIB_CARBON_PPC_FRAME, 0xa87fc, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"GetAlertStage", carbon_GetAlertStage, ROMLIB_CARBON_PPC_FRAME, 0xa8824, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"ResetAlertStage", carbon_ResetAlertStage, ROMLIB_CARBON_PPC_FRAME, 0xa884c, NULL, ROMLIB_CARBON_PPC_ONLY},
    {"SetPortDialogPort", ROMlib_carbon_set_port_dialog_port, PTR1(0), 0x72a5c},
    {"GetControlBounds", ROMlib_carbon_control_bounds, PTR2(5), 0x728d8},
    {"InvalWindowRect", ROMlib_carbon_inval_window_rect, PTR2(4), 0x58e98, "WindowsLib"},
    {"InvalWindowRgn", ROMlib_carbon_inval_window_region, PTR2(4), 0x58db4, "WindowsLib"},
    {"ValidWindowRect", ROMlib_carbon_valid_window_rect, PTR2(4), 0x59068, "WindowsLib"},
    {"ValidWindowRgn", ROMlib_carbon_valid_window_region, PTR2(4), 0x58f78, "WindowsLib"},
    {"CopyPascalStringToC", ROMlib_carbon_copy_pascal_to_c, PTR2(0), 0x5248},
    {"CopyCStringToPascal", ROMlib_carbon_copy_c_to_pascal, PTR2(0), 0x5314},
    {"c2pstrcpy", ROMlib_carbon_c2pstrcpy, PTR2(0), 0x5440},
    {"p2cstrcpy", ROMlib_carbon_p2cstrcpy, PTR2(0), 0x5470},
    {"CompareAndSwapAligned", ROMlib_carbon_compare_and_swap,
     1 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9), 0xd0, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"TestAndSetWordAligned", ROMlib_carbon_test_and_set_word, PTR1(4), 0x170, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"TestAndClearWordAligned", ROMlib_carbon_test_and_clear_word, PTR1(4), 0x1fc, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"AddAtomicAligned", ROMlib_carbon_add_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x270, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"IncrementAtomicAligned", ROMlib_carbon_increment_atomic, PTR1(4), 0x310, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"DecrementAtomicAligned", ROMlib_carbon_decrement_atomic, PTR1(4), 0x388, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"BitOrAtomicAligned", ROMlib_carbon_bit_or_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x400, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"BitAndAtomicAligned", ROMlib_carbon_bit_and_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x478, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"BitXorAtomicAligned", ROMlib_carbon_bit_xor_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0x4f0, "AtomicV0Lib",
     ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},
    {"IncrementAtomic", ROMlib_carbon_increment_atomic, PTR1(4), 0xaf320},
    {"DecrementAtomic", ROMlib_carbon_decrement_atomic, PTR1(4), 0xaf348},
    {"TestAndSet", ROMlib_carbon_test_and_set, 1 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf5f4},
    {"TestAndClear", ROMlib_carbon_test_and_clear, 1 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf654},
    {"GetPortTextFace", ROMlib_carbon_port_text_face, PTR1(4), 0x73488},
    {"GetPortTextMode", ROMlib_carbon_port_text_mode, PTR1(2), 0x734e8},
    {"GetPortPenMode", ROMlib_carbon_port_pen_mode, PTR1(2), 0x73a30},
    {"GetPortPenVisibility", ROMlib_carbon_port_pen_visibility, PTR1(2), 0x73620},
    {"GetPortSpExtra", ROMlib_carbon_port_space_extra, PTR1(4), 0x73680},
    {"GetPortChExtra", ROMlib_carbon_port_char_extra, PTR1(2), 0x735b4},
    {"GetPortFracHPenLocation", ROMlib_carbon_port_fractional_pen, PTR1(2), 0x73548},
    {"GetPortPenSize", ROMlib_carbon_port_pen_size, PTR2(5), 0x739b0},
    {"GetPortPenLocation", ROMlib_carbon_port_pen_location, PTR2(5), 0x73a90},
    {"GetPortGrafProcs", ROMlib_carbon_port_graf_procs, PTR1(5), 0x73740},
    {"GetPortBitMapForCopyBits", ROMlib_carbon_port_bitmap, PTR1(5), 0x72c50},
    {"GetPixBounds", ROMlib_carbon_pix_bounds, PTR2(5), 0x738f8},
    {"GetPixDepth", ROMlib_carbon_pix_depth, PTR1(2), 0x73970},
    {"GetRegionBounds", ROMlib_carbon_region_bounds, PTR2(5), 0x748f0},
    {"GetPortForeColor", ROMlib_carbon_port_fore_color, PTR2(5), 0x73064},
    {"GetPortBackColor", ROMlib_carbon_port_back_color, PTR2(5), 0x730fc},
    {"GetPortOpColor", ROMlib_carbon_port_op_color, PTR2(5), 0x737a0},
    {"GetPortHiliteColor", ROMlib_carbon_port_hilite_color, PTR2(5), 0x7384c},
    {"GetQDGlobalsRandomSeed", ROMlib_carbon_qd_random_seed, 4, 0x745e8},
    {"SetQDGlobalsRandomSeed", ROMlib_carbon_set_qd_random_seed, UINT64_C(4) << 3, 0x748bc},
    {"GetQDGlobalsScreenBits", ROMlib_carbon_qd_screen_bits, PTR1(5), 0x74614},
    {"GetQDGlobalsArrow", ROMlib_carbon_qd_arrow, PTR1(5), 0x7466c},
    {"AddAtomic", ROMlib_carbon_add_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf2f8},
    {"AddAtomic8", ROMlib_carbon_add_atomic8, 1 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf42c},
    {"AddAtomic16", ROMlib_carbon_add_atomic16, 2 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf490},
    {"IncrementAtomic8", ROMlib_carbon_increment_atomic8, PTR1(1), 0xaf470},
    {"DecrementAtomic8", ROMlib_carbon_decrement_atomic8, PTR1(1), 0xaf480},
    {"IncrementAtomic16", ROMlib_carbon_increment_atomic16, PTR1(2), 0xaf4d8},
    {"DecrementAtomic16", ROMlib_carbon_decrement_atomic16, PTR1(2), 0xaf4e8},
    {"BitAndAtomic", ROMlib_carbon_bit_and_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf398},
    {"BitOrAtomic", ROMlib_carbon_bit_or_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf370},
    {"BitXorAtomic", ROMlib_carbon_bit_xor_atomic, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf3c0},
    {"BitAndAtomic8", ROMlib_carbon_bit_and_atomic8, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf4f8},
    {"BitOrAtomic8", ROMlib_carbon_bit_or_atomic8, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf54c},
    {"BitXorAtomic8", ROMlib_carbon_bit_xor_atomic8, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf560},
    {"BitAndAtomic16", ROMlib_carbon_bit_and_atomic16, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf574},
    {"BitOrAtomic16", ROMlib_carbon_bit_or_atomic16, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf5cc},
    {"BitXorAtomic16", ROMlib_carbon_bit_xor_atomic16, 4 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6), 0xaf5e0},
    {"CompareAndSwap", ROMlib_carbon_compare_and_swap, 1 | (UINT64_C(5) << 3) | (UINT64_C(4) << 6) | (UINT64_C(4) << 9),
     0xaf3e8},
};

const ROMlib_carbon_export* ROMlib_carbon_exports(size_t* count)
{
    if (count)
        *count = sizeof exports / sizeof exports[0];
    return exports;
}

const ROMlib_carbon_export* ROMlib_carbon_find_export(const char* name, unsigned symbol_class)
{
    if (!name || (symbol_class != 0 && symbol_class != 2))
        return NULL;
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; ++i)
        if (!strcmp(exports[i].name, name))
            return exports[i].flags & ROMLIB_CARBON_COMPANION_ONLY ? NULL : &exports[i];
    return NULL;
}

const ROMlib_carbon_export* ROMlib_carbon_find_library_export(const char* library, const char* name,
                                                              unsigned symbol_class)
{
    if (!library || !name || (symbol_class != 0 && symbol_class != 2))
        return NULL;
    for (size_t i = 0; i < sizeof exports / sizeof exports[0]; ++i) {
        const ROMlib_carbon_export* entry = &exports[i];
        if (!strcmp(entry->name, name) &&
            ((!strcmp(library, "CarbonLib") && !(entry->flags & ROMLIB_CARBON_COMPANION_ONLY)) ||
             (entry->reference_library && !strcmp(library, entry->reference_library))))
            return entry;
    }
    return NULL;
}
