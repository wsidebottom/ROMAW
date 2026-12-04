/*+===================================================================
  File:      icon_utils_companion.h

  Summary:   System 9 IconUtils suite, cache, and drawing entry points.

  Classes:   None.

  Functions: Private IconUtils PowerPC frame handlers.

  Origin:    System 9 IconUtils fragment and ROMAW's native icon routines.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ICON_UTILS_COMPANION_H
#define ROMAW_CARBON_ICON_UTILS_COMPANION_H

#include "Iconutil.h"
#include "rsys/icon.h"

enum {
    icon_utils_suite_size = 0x4c,
    icon_utils_cache_size = 0x54,
    icon_utils_first_slot = 4,
    icon_utils_last_slot = 17,
};

static int icon_utils_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                          ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("IconUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x4c14 && reference->toc &&
        reference->toc_offset == 0x184 && reference->toc_size == 0x3a8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static Handle icon_utils_companion_handle(uint32 address)
{
    return address ? ROMlib_carbon_guest_memory(address, sizeof(HIDDEN_Ptr), 0) : NULL;
}

static bool icon_utils_companion_native_suite(Handle suite, Size size)
{
    if (size < (Size)sizeof(cotton_suite_layout_t))
        return false;
    const cotton_suite_layout_t* layout = (const cotton_suite_layout_t*)STARH(suite);
    return layout->signature == CLC(ICON_SUITE_SIGNATURE) || layout->signature == CLC(ICON_CACHE_SIGNATURE);
}

static unsigned icon_utils_companion_slot_count(Size size)
{
    if (size >= icon_utils_suite_size)
        return icon_utils_last_slot + 1;
    if (size >= 40)
        return 9;
    return 0;
}

static int icon_utils_companion_result(ROMlib_carbon_ppc_frame* call, OSErr error)
{
    call->words[0] = (int32_t)error;
    return 1;
}

static int icon_utils_companion_allocate(ROMlib_carbon_ppc_frame* call, bool cache)
{
    Byte* output = ROMlib_carbon_guest_memory(call->words[0], sizeof(uint32), 1);
    if (!output)
        return 0;
    const Handle handle = NewHandleClear(cache ? icon_utils_cache_size : icon_utils_suite_size);
    if (!handle && cache)
        return icon_utils_companion_result(call, CW(MemErr));
    if (handle && cache) {
        const uint32 record = US_TO_SYN68K(STARH(handle));
        if (!toolbox_utils_write_half(record, 1) || !cfp_write(record + 0x4c, call->words[2]) ||
            !cfp_write(record + 0x50, call->words[1])) {
            DisposHandle(handle);
            return 0;
        }
    }
    const uint32 encoded = CL(handle ? US_TO_SYN68K(handle) : 0);
    memcpy(output, &encoded, sizeof encoded);
    return icon_utils_companion_result(call, CW(MemErr));
}

static int carbon_icon_utils___NewIconSuite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__NewIconSuite", 0x754, call, &reference);
    return disposition == 1 ? icon_utils_companion_allocate(call, false) : disposition == 2;
}

static int carbon_icon_utils___MakeIconCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__MakeIconCache", 0x794, call, &reference);
    return disposition == 1 ? icon_utils_companion_allocate(call, true) : disposition == 2;
}

static int icon_utils_companion_item(ROMlib_carbon_ppc_frame* call, bool assign)
{
    ROMlib_carbon_reference reference;
    const char* name = assign ? "__AddIconToSuite" : "__GetIconFromSuite";
    const int disposition = icon_utils_companion_reference(name, assign ? 0x3ab8 : 0x3adc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 value = call->words[0], type = call->words[2];
    const Handle suite = icon_utils_companion_handle(call->words[1]);
    OSErr status = paramErr;
    uint32 result = 0;
    if (suite && STARH(suite)) {
        const Size size = GetHandleSize(suite);
        if (icon_utils_companion_native_suite(suite, size)) {
            if (assign)
                return icon_utils_companion_result(call,
                                                   C_AddIconToSuite(icon_utils_companion_handle(value), suite, type));
            uint32 encoded = 0;
            status = C_GetIconFromSuite((Handle*)&encoded, suite, type);
            result = CL(encoded);
        }
        else {
            uint32 types;
            if (!cfp_get(US_TO_SYN68K(reference.toc) - 0x30, &types))
                return 0;
            const uint32 record = US_TO_SYN68K(STARH(suite));
            const unsigned slots = icon_utils_companion_slot_count(size);
            for (unsigned slot = 0; slot < slots; ++slot) {
                uint32 candidate;
                if (!cfp_get(types + slot * sizeof(uint32), &candidate))
                    return 0;
                if (candidate != type)
                    continue;
                const uint32 address = record + icon_utils_first_slot + slot * sizeof(uint32);
                if (assign ? !cfp_write(address, value) : !cfp_get(address, &result))
                    return 0;
                status = noErr;
                break;
            }
        }
    }
    if (!assign && (!value || !cfp_write(value, result)))
        return value ? 0 : icon_utils_companion_result(call, paramErr);
    return icon_utils_companion_result(call, status);
}

static int carbon_icon_utils___AddIconToSuite(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_item(call, true);
}

static int carbon_icon_utils___GetIconFromSuite(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_item(call, false);
}

static int icon_utils_companion_suite_label(ROMlib_carbon_ppc_frame* call, bool assign)
{
    ROMlib_carbon_reference reference;
    const char* name = assign ? "__SetSuiteLabel" : "__GetSuiteLabel";
    const int disposition = icon_utils_companion_reference(name, assign ? 0xb10 : 0xb38, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Handle suite = icon_utils_companion_handle(call->words[0]);
    const int16_t label = call->words[1];
    if (!suite || !STARH(suite) || (assign && label > 7))
        return icon_utils_companion_result(call, paramErr);
    const Size size = GetHandleSize(suite);
    if (icon_utils_companion_native_suite(suite, size))
        return icon_utils_companion_result(call, assign ? C_SetSuiteLabel(suite, label) : C_GetSuiteLabel(suite));
    if (size < 4)
        return icon_utils_companion_result(call, paramErr);

    const uint32 address = US_TO_SYN68K(STARH(suite)) + 2;
    if (assign)
        return toolbox_utils_write_half(address, (uint16)label << 8) && icon_utils_companion_result(call, noErr);
    uint16 stored;
    return toolbox_utils_read_half(address, &stored) && icon_utils_companion_result(call, stored >> 8);
}

static int carbon_icon_utils___SetSuiteLabel(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_suite_label(call, true);
}

static int carbon_icon_utils___GetSuiteLabel(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_suite_label(call, false);
}

static int icon_utils_companion_cache_field(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                            unsigned field, bool assign)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Handle cache = icon_utils_companion_handle(call->words[0]);
    const uint32 argument = call->words[1];
    if (!cache || !STARH(cache))
        return icon_utils_companion_result(call, paramErr);
    const Size size = GetHandleSize(cache);
    uint32 address = US_TO_SYN68K(STARH(cache));
    if (icon_utils_companion_native_suite(cache, size)) {
        const cotton_suite_layout_t* layout = (const cotton_suite_layout_t*)STARH(cache);
        if (size < (Size)sizeof(cotton_cache_layout_t) || layout->signature != CLC(ICON_CACHE_SIGNATURE))
            return icon_utils_companion_result(call, paramErr);
        address += offsetof(cotton_cache_layout_t, data) + field * sizeof(uint32);
    }
    else {
        uint16 is_cache = 0;
        if (size < icon_utils_cache_size)
            return icon_utils_companion_result(call, paramErr);
        if (!toolbox_utils_read_half(address, &is_cache))
            return 0;
        if (!is_cache)
            return icon_utils_companion_result(call, paramErr);
        address += 0x4c + field * sizeof(uint32);
    }
    if (assign)
        return cfp_write(address, argument) && icon_utils_companion_result(call, noErr);
    uint32 value;
    return cfp_get(address, &value) && cfp_write(argument, value) && icon_utils_companion_result(call, noErr);
}

static int carbon_icon_utils___GetIconCacheData(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_cache_field(call, "__GetIconCacheData", 0xcb0, 0, false);
}

static int carbon_icon_utils___SetIconCacheData(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_cache_field(call, "__SetIconCacheData", 0xcd8, 0, true);
}

static int carbon_icon_utils___GetIconCacheProc(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_cache_field(call, "__GetIconCacheProc", 0xcfc, 1, false);
}

static int carbon_icon_utils___SetIconCacheProc(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_cache_field(call, "__SetIconCacheProc", 0xd24, 1, true);
}

static int icon_utils_companion_selector(const ROMlib_carbon_reference* reference, uint32* masks)
{
    return cfp_get(US_TO_SYN68K(reference->toc) - 0x28, masks) && *masks;
}

static int carbon_icon_utils___GetIconSuite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__GetIconSuite", 0xa9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], selector = call->words[2];
    const int16_t id = call->words[1];
    uint32 masks;
    if (!icon_utils_companion_selector(&reference, &masks))
        return 0;

    if (!icon_utils_companion_allocate(call, false))
        return 0;
    if (call->words[0])
        return 1;
    uint32 suite_address;
    if (!cfp_get(output, &suite_address))
        return 0;
    const Handle suite = icon_utils_companion_handle(suite_address);
    if (!suite)
        return 0;

    const SignedByte state = HGetState(suite);
    HLock(suite);
    const uint32 record = US_TO_SYN68K(STARH(suite));
    const uint32 types = US_TO_SYN68K(reference.toc) + 0x164;
    bool success = true;
    for (unsigned slot = 0; slot <= icon_utils_last_slot; ++slot) {
        uint32 bit, type;
        if (!cfp_get(masks + slot * sizeof(uint32), &bit)) {
            success = false;
            break;
        }
        if (!(selector & bit))
            continue;
        if (!cfp_get(types + slot * sizeof(uint32), &type)) {
            success = false;
            break;
        }
        Handle icon = C_GetResource(type, id);
        if (!cfp_write(record + icon_utils_first_slot + slot * sizeof(uint32), US_TO_SYN68K_CHECK0(icon))) {
            success = false;
            break;
        }
    }
    HSetState(suite, state);
    if (!success) {
        DisposHandle(suite);
        cfp_clear(output, sizeof(uint32));
        return 0;
    }
    return 1;
}

static int carbon_icon_utils___ForEachIconDo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__ForEachIconDo", 0x900, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Handle suite = icon_utils_companion_handle(call->words[0]);
    const uint32 selector = call->words[1], action = call->words[2], context = call->words[3];
    if (!suite || !STARH(suite) || !action)
        return icon_utils_companion_result(call, paramErr);
    const Size size = GetHandleSize(suite);
    if (icon_utils_companion_native_suite(suite, size))
        return icon_utils_companion_result(
            call,
            C_ForEachIconDo(suite, selector, (IconActionProcPtr)SYN68K_TO_US(action), SYN68K_TO_US_CHECK0(context)));
    const unsigned slots = icon_utils_companion_slot_count(size);
    if (!slots)
        return icon_utils_companion_result(call, paramErr);

    uint32 masks;
    if (!icon_utils_companion_selector(&reference, &masks))
        return 0;
    const uint32 types = US_TO_SYN68K(reference.toc) + 0x164;
    const SignedByte state = HGetState(suite);
    HLock(suite);
    const SignedByte locked_state = HGetState(suite);
    uint32 status = 0;
    bool success = true;
    for (unsigned slot = 0; slot < slots; ++slot) {
        uint32 bit, type;
        if (!cfp_get(masks + slot * sizeof(uint32), &bit)) {
            success = false;
            break;
        }
        if (!(selector & bit))
            continue;
        const uint32 address = US_TO_SYN68K(STARH(suite)) + icon_utils_first_slot + slot * sizeof(uint32);
        if (!cfp_get(types + slot * sizeof(uint32), &type)) {
            success = false;
            break;
        }
        const uint32 arguments[] = {action, 0xfe0, type, address, context};
        if (!cfp_private(&reference, 0x45b8, arguments, NELEM(arguments), &status)) {
            success = false;
            break;
        }
        if ((int16_t)status || !STARH(suite) || HGetState(suite) != locked_state)
            break;
    }
    if (STARH(suite) && HGetState(suite) == locked_state)
        HSetState(suite, state);
    return success && icon_utils_companion_result(call, (int16_t)status);
}

static int carbon_icon_utils___DisposeIconSuite(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__DisposeIconSuite", 0xbbc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Handle suite = icon_utils_companion_handle(call->words[0]);
    const bool dispose_data = (Byte)call->words[1] != 0;
    if (!suite)
        return icon_utils_companion_result(call, paramErr);
    if (STARH(suite) && dispose_data) {
        const Size size = GetHandleSize(suite);
        if (icon_utils_companion_native_suite(suite, size))
            return icon_utils_companion_result(call, C_DisposeIconSuite(suite, true));

        const unsigned slots = icon_utils_companion_slot_count(size);
        uint32 disposed[icon_utils_last_slot + 1];
        unsigned count_disposed = 0;
        for (unsigned slot = 0; slot < slots; ++slot) {
            uint32 icon;
            const uint32 address = US_TO_SYN68K(STARH(suite)) + icon_utils_first_slot + slot * sizeof(uint32);
            if (!cfp_get(address, &icon))
                return 0;
            if (!icon || icon == call->words[0])
                continue;
            bool duplicate = false;
            for (unsigned index = 0; index < count_disposed; ++index)
                duplicate |= disposed[index] == icon;
            if (duplicate)
                continue;
            const Handle data = icon_utils_companion_handle(icon);
            if (data && C_HomeResFile(data) == -1) {
                DisposHandle(data);
                disposed[count_disposed++] = icon;
            }
        }
    }
    DisposHandle(suite);
    return icon_utils_companion_result(call, CW(MemErr));
}

static const Rect* icon_utils_companion_rect(uint32 address)
{
    return address ? ROMlib_carbon_guest_memory(address, sizeof(Rect), 0) : NULL;
}

static int icon_utils_companion_plot_handle(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool color,
                                            Size mono_size)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if ((int16_t)call->words[1] != atNone || (int16_t)call->words[2] != ttNone)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const Rect* rect = icon_utils_companion_rect(call->words[0]);
    const Handle icon = icon_utils_companion_handle(call->words[3]);
    if (!rect || !icon)
        return icon_utils_companion_result(call, paramErr);
    if (!STARH(icon))
        C_LoadResource(icon);
    if (!STARH(icon) || (!color && GetHandleSize(icon) != mono_size))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (color)
        return icon_utils_companion_result(call, C_PlotCIconHandle(rect, atNone, ttNone, (CIconHandle)icon));
    if (mono_size == 32)
        return icon_utils_companion_result(call, C_PlotSICNHandle(rect, atNone, ttNone, icon));
    return icon_utils_companion_result(call, C_PlotIconHandle(rect, atNone, ttNone, icon));
}

static int carbon_icon_utils___PlotIconHandle(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_plot_handle(call, "__PlotIconHandle", 0x3e38, false, 128);
}

static int carbon_icon_utils___PlotSICNHandle(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_plot_handle(call, "__PlotSICNHandle", 0x3e68, false, 32);
}

static int carbon_icon_utils___PlotCIconHandle(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_plot_handle(call, "__PlotCIconHandle", 0x42f8, true, 0);
}

static int icon_utils_companion_device(ROMlib_carbon_ppc_frame* call, bool assign)
{
    ROMlib_carbon_reference reference;
    const char* name = assign ? "__SetIconDevice" : "__GetIconDevice";
    const int disposition = icon_utils_companion_reference(name, assign ? 0xd60 : 0xd48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, globals, record;
    if (!cfp_get(0x2b6, &process) || !process || !cfp_get(process + 0x174, &globals) || !globals ||
        !cfp_get(globals, &record) || !record)
        return 0;
    if (assign)
        return cfp_write(record + 0x260, call->words[0]);
    uint32 device;
    return cfp_get(record + 0x260, &device) && cfp_write(call->words[0], device);
}

static int carbon_icon_utils___GetIconDevice(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_device(call, false);
}

static int carbon_icon_utils___SetIconDevice(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_device(call, true);
}

enum icon_utils_operation {
    icon_utils_plot,
    icon_utils_region,
    icon_utils_rectangle,
    icon_utils_point,
    icon_utils_load_cache,
};

static int icon_utils_companion_draw(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                     enum icon_utils_operation operation, bool by_id)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const bool plotting = operation == icon_utils_plot || operation == icon_utils_load_cache;
    const Rect* rect = icon_utils_companion_rect(call->words[plotting ? 0 : 1]);
    const IconAlignmentType alignment = (int16_t)call->words[plotting ? 1 : 2];
    const IconTransformType transform = (int16_t)call->words[2];
    const Point point = {CW(call->words[0] >> 16), CW(call->words[0])};
    const bool hit_test = operation == icon_utils_rectangle || operation == icon_utils_point;
    if (!rect)
        return icon_utils_companion_result(call, hit_test ? 0 : paramErr);

    Handle suite = by_id ? NULL : icon_utils_companion_handle(call->words[3]);
    Handle temporary = NULL;
    if (by_id) {
        const int16_t id = call->words[3];
        const Byte load = ResLoad;
        const INTEGER error = ResErr;
        ResLoad = 0;
        bool extended = false;
        for (unsigned slot = N_SUITE_ICONS; slot <= icon_utils_last_slot; ++slot) {
            uint32 type;
            if (!cfp_get(US_TO_SYN68K(reference.toc) + 0x164 + slot * sizeof(uint32), &type)) {
                ResLoad = load;
                ResErr = error;
                return 0;
            }
            if (C_GetResource(type, id)) {
                extended = true;
                break;
            }
        }
        ResLoad = load;
        ResErr = error;
        if (extended)
            return ROMlib_carbon_invoke_frame(reference.function, call);

        uint32 encoded_suite = 0;
        const OSErr status = C_GetIconSuite((Handle*)&encoded_suite, id, svAllAvailableData);
        if (status)
            return icon_utils_companion_result(call, hit_test ? 0 : status);
        temporary = suite = icon_utils_companion_handle(CL(encoded_suite));
    }
    else {
        if (!suite || !STARH(suite))
            return icon_utils_companion_result(call, hit_test ? 0 : paramErr);

        const Size size = GetHandleSize(suite);
        if (!icon_utils_companion_native_suite(suite, size)) {
            const unsigned slots = icon_utils_companion_slot_count(size);
            if (!slots)
                return icon_utils_companion_result(call, hit_test ? 0 : paramErr);

            uint32 handles[N_SUITE_ICONS];
            uint16 kind, attributes;
            const uint32 record = US_TO_SYN68K(STARH(suite));
            if (!toolbox_utils_read_half(record, &kind) || !toolbox_utils_read_half(record + 2, &attributes))
                return 0;
            if (kind) {
                uint32 getter;
                if (size < icon_utils_cache_size || !cfp_get(record + 0x50, &getter))
                    return 0;
                if (getter)
                    return ROMlib_carbon_invoke_frame(reference.function, call);
            }
            else if (operation == icon_utils_load_cache)
                return icon_utils_companion_result(call, paramErr);

            for (unsigned slot = 0; slot < slots; ++slot) {
                uint32 value;
                if (!cfp_get(record + icon_utils_first_slot + slot * sizeof(uint32), &value))
                    return 0;
                if (slot < N_SUITE_ICONS)
                    handles[slot] = value;
                else if (value)
                    return ROMlib_carbon_invoke_frame(reference.function, call);
            }
            uint32 encoded_suite = 0;
            OSErr status =
                kind ? C_MakeIconCache((Handle*)&encoded_suite, NULL, NULL) : C_NewIconSuite((Handle*)&encoded_suite);
            if (status)
                return icon_utils_companion_result(call, hit_test ? 0 : status);
            temporary = suite = icon_utils_companion_handle(CL(encoded_suite));
            if (!temporary)
                return 0;
            cotton_suite_layout_t* native_suite = (cotton_suite_layout_t*)STARH(suite);
            native_suite->label = CW(attributes >> 8);
            for (unsigned slot = 0; slot < N_SUITE_ICONS; ++slot)
                native_suite->icons[slot] = icon_utils_companion_handle(handles[slot]);
        }
    }

    OSErr status = paramErr;
    switch (operation) {
    case icon_utils_plot:
        status = C_PlotIconSuite(rect, alignment, transform, suite);
        break;
    case icon_utils_region:
        status = C_IconSuiteToRgn((RgnHandle)icon_utils_companion_handle(call->words[0]), rect, alignment, suite);
        break;
    case icon_utils_rectangle:
        status = C_RectInIconSuite(icon_utils_companion_rect(call->words[0]), rect, alignment, suite);
        break;
    case icon_utils_point:
        status = C_PtInIconSuite(point, rect, alignment, suite);
        break;
    case icon_utils_load_cache:
        status = C_LoadIconCache(rect, alignment, transform, suite);
        break;
    }
    if (temporary)
        C_DisposeIconSuite(temporary, false);
    return icon_utils_companion_result(call, status);
}

static int carbon_icon_utils___PlotIconSuite(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__PlotIconSuite", 0x3854, icon_utils_plot, false);
}

static int carbon_icon_utils___IconSuiteToRgn(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__IconSuiteToRgn", 0x38c8, icon_utils_region, false);
}

static int carbon_icon_utils___RectInIconSuite(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__RectInIconSuite", 0x3960, icon_utils_rectangle, false);
}

static int carbon_icon_utils___PtInIconSuite(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__PtInIconSuite", 0x398c, icon_utils_point, false);
}

static int carbon_icon_utils___LoadIconCache(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__LoadIconCache", 0x3824, icon_utils_load_cache, false);
}

static int carbon_icon_utils___PlotIconID(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__PlotIconID", 0x37f0, icon_utils_plot, true);
}

static int carbon_icon_utils___IconIDToRgn(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__IconIDToRgn", 0x389c, icon_utils_region, true);
}

static int carbon_icon_utils___RectInIconID(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__RectInIconID", 0x38f0, icon_utils_rectangle, true);
}

static int carbon_icon_utils___PtInIconID(ROMlib_carbon_ppc_frame* call)
{
    return icon_utils_companion_draw(call, "__PtInIconID", 0x3920, icon_utils_point, true);
}

static int icon_utils_companion_globals(uint32* slot, uint32* handle, uint32* record)
{
    uint32 process;
    *handle = *record = 0;
    if (!cfp_get(0x2b6, &process) || !process)
        return 0;
    *slot = process + 0x174;
    return cfp_get(*slot, handle) && (!*handle || cfp_get(*handle, record));
}

static int carbon_icon_utils___GetLabel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__GetLabel", 0x3b00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t label = call->words[0];
    const uint32 color = call->words[1], text = call->words[2];
    if (label < 0 || label > 7)
        return icon_utils_companion_result(call, paramErr);

    uint32 slot, handle, record;
    if (!icon_utils_companion_globals(&slot, &handle, &record))
        return 0;
    if (!record) {
        RGBColor* output_color = color ? ROMlib_carbon_guest_memory(color, sizeof(RGBColor), 1) : NULL;
        StringPtr output_text = text ? ROMlib_carbon_guest_memory(text, sizeof(Str255), 1) : NULL;
        return icon_utils_companion_result(call, C_GetLabel(label, output_color, output_text));
    }
    if (color) {
        RGBColor* output = ROMlib_carbon_guest_memory(color, sizeof(RGBColor), 1);
        const RGBColor* input =
            ROMlib_carbon_guest_memory(record + 0x228 + label * sizeof(RGBColor), sizeof(RGBColor), 0);
        if (!input || !output)
            return 0;
        memmove(output, input, sizeof(*output));
    }
    if (text) {
        uint32 label_handle;
        if (!cfp_get(record + label * sizeof(uint32), &label_handle))
            return 0;
        const Handle resource = icon_utils_companion_handle(label_handle);
        C_LoadResource(resource);
        if (ResErr)
            return icon_utils_companion_result(call, CW(ResErr));
        if (!resource || !STARH(resource))
            return icon_utils_companion_result(call, resNotFound);
        const size_t count = (Byte)(*STARH(resource)) + 1u;
        StringPtr output = ROMlib_carbon_guest_memory(text, count, 1);
        if (!output || (size_t)GetHandleSize(resource) < count)
            return 0;
        memmove(output, STARH(resource), count);
    }
    return icon_utils_companion_result(call, noErr);
}

static OSErr icon_utils_companion_write_label_resource(Handle resource, const void* bytes, Size size)
{
    if (!resource)
        return resNotFound;
    C_LoadResource(resource);
    if (ResErr)
        return CW(ResErr);
    if (!STARH(resource) || GetHandleSize(resource) < size)
        return inputOutOfBounds;
    HNoPurge(resource);
    memmove(STARH(resource), bytes, size);
    C_ChangedResource(resource);
    const OSErr status = CW(ResErr);
    if (!status)
        C_WriteResource(resource);
    const OSErr written = status ? status : CW(ResErr);
    HPurge(resource);
    return written;
}

static int carbon_icon_utils___SetLabel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__SetLabel", 0x3c6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t label = call->words[0];
    const uint32 color = call->words[1], text = call->words[2];
    if (label < 1 || label > 7)
        return icon_utils_companion_result(call, paramErr);

    uint32 slot, handle, record;
    if (!icon_utils_companion_globals(&slot, &handle, &record))
        return 0;
    if (!record)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (color) {
        RGBColor* output = ROMlib_carbon_guest_memory(record + 0x228 + label * sizeof(RGBColor), sizeof(RGBColor), 1);
        const RGBColor* input = ROMlib_carbon_guest_memory(color, sizeof(RGBColor), 0);
        if (!input || !output)
            return 0;
        RGBColor value = *input;
        const Handle resource = C_GetResource(TICK("rgb "), label - 0x4008);
        const OSErr status = icon_utils_companion_write_label_resource(resource, &value, sizeof(value));
        if (status)
            return icon_utils_companion_result(call, status);
        *output = value;
        const uint16 caches[] = {0x120, 0x124, 0x160, 0x164, 0x1a0, 0x1a4, 0x1e0, 0x1e4};
        for (unsigned index = 0; index < NELEM(caches); ++index) {
            uint32 address;
            if (!cfp_get(record + caches[index] + label * 8, &address))
                return 0;
            if (address)
                EmptyHandle(icon_utils_companion_handle(address));
        }
    }
    if (text) {
        Byte length;
        uint32 address;
        if (!toolbox_utils_read_byte(text, &length) || !cfp_get(record + label * sizeof(uint32), &address))
            return 0;
        Byte label_text[32];
        const size_t size = MIN((size_t)length + 1, sizeof label_text);
        const void* source = ROMlib_carbon_guest_memory(text, size, 0);
        if (!source)
            return 0;
        memcpy(label_text, source, size);
        label_text[0] = size - 1;
        const OSErr status =
            icon_utils_companion_write_label_resource(icon_utils_companion_handle(address), label_text, size);
        if (status)
            return icon_utils_companion_result(call, status);
    }
    C_UpdateResFile(0);
    return icon_utils_companion_result(call, CW(ResErr));
}

static int carbon_icon_utils___UpdateIconGlobals(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = icon_utils_companion_reference("__UpdateIconGlobals", 0x28e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 slot, old_handle, old_record, device;
    if (!icon_utils_companion_globals(&slot, &old_handle, &old_record) || !cfp_get(0x8a8, &device))
        return 0;
    if (!old_record)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    struct {
        uint32 handle;
        uint32 seed;
    } devices[64];

    unsigned count = 0;
    while (device && count < NELEM(devices)) {
        uint32 gdevice, pixmap_handle, pixmap, table_handle, table;
        if (!cfp_get(device, &gdevice) || !gdevice || !cfp_get(gdevice + 0x16, &pixmap_handle) ||
            !cfp_get(pixmap_handle, &pixmap) || !pixmap || !cfp_get(pixmap + 0x2a, &table_handle) ||
            !cfp_get(table_handle, &table) || !table || !cfp_get(table, &devices[count].seed))
            return 0;
        devices[count++].handle = device;
        if (!cfp_get(gdevice + 0x1e, &device))
            return 0;
    }
    if (device)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32 fixed_size = 0x280, device_size = 0x18;
    const Handle replacement = NewHandleSysClear(fixed_size + count * device_size);
    if (!replacement)
        return icon_utils_companion_result(call, CW(MemErr));
    HLock(replacement);
    const uint32 record = US_TO_SYN68K(STARH(replacement));
    const void* input = ROMlib_carbon_guest_memory(old_record, fixed_size, 0);
    if (!input) {
        DisposHandle(replacement);
        return 0;
    }
    memcpy(STARH(replacement), input, fixed_size);
    if (!cfp_write(record + 0x264, count)) {
        DisposHandle(replacement);
        return 0;
    }
    for (unsigned index = 0; index < count; ++index) {
        const uint32 entry = record + 0x268 + index * device_size;
        if (!cfp_write(entry, devices[index].handle) || !cfp_write(entry + 4, devices[index].seed)) {
            DisposHandle(replacement);
            return 0;
        }
    }
    if (!cfp_write(slot, US_TO_SYN68K(replacement))) {
        DisposHandle(replacement);
        return 0;
    }
    DisposHandle(icon_utils_companion_handle(old_handle));
    return icon_utils_companion_result(call, noErr);
}

#endif
