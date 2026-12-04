/*+===================================================================
  File:      ats_unicode_carbon_companion.h

  Summary:   Native entries for the CarbonLib 1.4 ATSUnicode implementation.
  Origin:    Local ATSUnicodeLib.CL PEF and disassembly.
  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATS_UNICODE_CARBON_COMPANION_H
#define ROMAW_CARBON_ATS_UNICODE_CARBON_COMPANION_H

static int ats_unicode_cl_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                    ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSUnicodeLib.CL", name, reference))
        return 0;
    if (ROMlib_carbon_atsu_profile_matches(reference, offset))
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int32 ats_unicode_cl_object_status(uint32 object, uint32 offset, int32 invalid)
{
    uint16 signature;
    if (!object)
        return paramErr;
    return object <= UINT32_MAX - offset - 1 && toolbox_utils_read_half(object + offset, &signature) &&
                   signature == 0x4e95
               ? noErr
               : invalid;
}

static int ats_unicode_cl_lock(const ROMlib_carbon_reference* ref, uint32 layout, bool has_text, uint32* status)
{
    *status = ats_unicode_cl_object_status(layout, 8, -0x2256);
    if (*status)
        return 1;
    if (has_text) {
        Byte present;
        if (!toolbox_utils_read_byte(layout + 0xe, &present))
            return 0;
        if (!present) {
            *status = (int32)-0x2256;
            return 1;
        }
    }
    return cfp_private(ref, 0x1a4d0, &layout, 1, status);
}

static int ats_unicode_cl_finish(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, uint32 layout,
                                 bool completed, uint32 status)
{
    return cfp_private(ref, 0x1a598, &layout, 1, NULL) && completed && ats_unicode_result(call, status);
}

static int ats_unicode_cl_refcon(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool layout, bool set)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], parameter = call->words[1];
    if (!set && !parameter)
        return ats_unicode_result(call, paramErr);
    uint32 status;
    if (layout) {
        if (!ats_unicode_cl_lock(&ref, object, false, &status))
            return 0;
    }
    else
        status = ats_unicode_cl_object_status(object, 0xb8, -0x2257);
    if (status)
        return ats_unicode_result(call, status);
    const uint32 field = object + (layout ? 0xa : 0xba);
    uint32 value;
    const bool completed = set ? cfp_write(field, parameter) : cfp_get(field, &value) && cfp_write(parameter, value);
    return layout ? ats_unicode_cl_finish(&ref, call, object, completed, noErr)
                  : completed && ats_unicode_result(call, noErr);
}

static int ats_unicode_cl_matching(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool set)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], parameter = call->words[1];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);

    bool completed = true;
    if (set) {
        Byte* matching = ROMlib_carbon_try_guest_memory(layout + 0xf, 1, 1);
        completed = matching != NULL;
        if (matching && *matching != (Byte)parameter) {
            *matching = parameter;
            const uint32 invalidate[] = {layout, 0};
            completed = cfp_private(&ref, 0xed34, invalidate, NELEM(invalidate), NULL);
        }
    }
    else if (parameter) {
        Byte* matching = ROMlib_carbon_try_guest_memory(parameter, 1, 1);
        completed = matching && toolbox_utils_read_byte(layout + 0xf, matching);
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, noErr);
}

static int ats_unicode_cl_new_object(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool is_style,
                                     bool copy)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[copy], original = copy ? call->words[0] : 0;
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);

    uint32 status = 0;
    if (copy) {
        if (is_style)
            status = ats_unicode_cl_object_status(original, 0xb8, -0x2257);
        else if (!ats_unicode_cl_lock(&ref, original, false, &status))
            return 0;
        if (status)
            return ats_unicode_result(call, status);
    }

    const uint32 bytes = is_style ? 0xcc : 0xb8;
    uint32 object = 0;
    bool completed = cfp_private(&ref, 0x667c, &bytes, 1, &object);
    if (completed && object) {
        const uint32 construct[] = {object, original};
        const uint32 constructor = is_style ? (copy ? 0x89f0 : 0x8970) : (copy ? 0x125ec : 0x12514);
        completed = cfp_private(&ref, constructor, construct, copy ? 2 : 1, NULL);
    }
    if (completed && object && is_style && !copy) {
        completed = ats_unicode_virtual(object, 0x10c, &object, 1, &status);
        if (completed && status) {
            const uint32 dispose[] = {object, 1};
            completed = ats_unicode_virtual(object, 0x108, dispose, NELEM(dispose), NULL);
            object = 0;
        }
    }
    if (completed)
        completed = cfp_write(output, object);
    if (!object && !status)
        status = memFullErr;
    return copy && !is_style ? ats_unicode_cl_finish(&ref, call, original, completed, status)
                             : completed && ats_unicode_result(call, status);
}

static int ats_unicode_cl_dispose_object(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool style)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 object = call->words[0], args[] = {object, 1};
    const int32 status = ats_unicode_cl_object_status(object, style ? 0xb8 : 8, style ? -0x2257 : -0x2256);
    if (status)
        return ats_unicode_result(call, status);
    return ats_unicode_virtual(object, style ? 0x108 : 0, args, NELEM(args), NULL) &&
           ats_unicode_result(call, noErr);
}

#define ATS_CL_ENTRY(name, operation)                                    \
    static int carbon_ats_unicode_cl_##name(ROMlib_carbon_ppc_frame* call) \
    {                                                                    \
        return operation;                                                \
    }

ATS_CL_ENTRY(ATSUSetTextLayoutRefCon, ats_unicode_cl_refcon(call, "ATSUSetTextLayoutRefCon", 0xb04, true, true))
ATS_CL_ENTRY(ATSUGetTextLayoutRefCon, ats_unicode_cl_refcon(call, "ATSUGetTextLayoutRefCon", 0xb8c, true, false))
ATS_CL_ENTRY(ATSUSetStyleRefCon, ats_unicode_cl_refcon(call, "ATSUSetStyleRefCon", 0x2d54, false, true))
ATS_CL_ENTRY(ATSUGetStyleRefCon, ats_unicode_cl_refcon(call, "ATSUGetStyleRefCon", 0x2ddc, false, false))
ATS_CL_ENTRY(ATSUSetTransientFontMatching,
             ats_unicode_cl_matching(call, "ATSUSetTransientFontMatching", 0x29f8, true))
ATS_CL_ENTRY(ATSUGetTransientFontMatching,
             ats_unicode_cl_matching(call, "ATSUGetTransientFontMatching", 0x2a9c, false))
ATS_CL_ENTRY(ATSUCreateTextLayout, ats_unicode_cl_new_object(call, "ATSUCreateTextLayout", 0x4cc, false, false))
ATS_CL_ENTRY(ATSUCreateAndCopyTextLayout,
             ats_unicode_cl_new_object(call, "ATSUCreateAndCopyTextLayout", 0x738, false, true))
ATS_CL_ENTRY(ATSUCreateStyle, ats_unicode_cl_new_object(call, "ATSUCreateStyle", 0x2b48, true, false))
ATS_CL_ENTRY(ATSUCreateAndCopyStyle, ats_unicode_cl_new_object(call, "ATSUCreateAndCopyStyle", 0x2c20, true, true))
ATS_CL_ENTRY(ATSUDisposeTextLayout, ats_unicode_cl_dispose_object(call, "ATSUDisposeTextLayout", 0x9d0, false))
ATS_CL_ENTRY(ATSUDisposeStyle, ats_unicode_cl_dispose_object(call, "ATSUDisposeStyle", 0x2cc8, true))

#undef ATS_CL_ENTRY

static int carbon_ats_unicode_cl_ATSUStyleIsEmpty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUStyleIsEmpty", 0x327c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], output = call->words[1];
    Byte* empty = output ? ROMlib_carbon_try_guest_memory(output, 1, 1) : NULL;
    if (!empty)
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_cl_object_status(style, 0xb8, -0x2257);
    if (status)
        return ats_unicode_result(call, status);
    uint32 attributes, inherited, variations, features;
    Byte flags;
    if (!cfp_get(style + 0xa0, &attributes) || !cfp_get(style + 0xa4, &inherited) ||
        !cfp_get(style + 0xac, &variations) || !cfp_get(style + 0xbe, &features) ||
        !toolbox_utils_read_byte(style + 0xc2, &flags))
        return 0;
    *empty = !(attributes || inherited || variations || features || flags);
    return ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUVersionInformation(ROMlib_carbon_ppc_frame* call)
{
    const uint32 engine = call->words[0], data = call->words[1];
    return (!engine || cfp_write(engine, 0x40000)) && (!data || cfp_write(data, 7)) && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUSetCurrentMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUSetCurrentMemorySetting", 0x6998, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 setting = call->words[0];
    if (!setting)
        return ats_unicode_result(call, paramErr);
    uint32 allocator;
    return cfp_get(setting, &allocator) && cfp_write(US_TO_SYN68K(ref.toc) + 0x7b8, setting) &&
           cfp_import(&ref, 0x30848, "ATSGlue.CL", "ATSInitialize", &allocator, 1, NULL) &&
           ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUGetCurrentMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetCurrentMemorySetting", 0x69e0, call, &ref);
    return disposition == 1 ? cfp_get(US_TO_SYN68K(ref.toc) + 0x7b8, &call->words[0]) : disposition == 2;
}

static int carbon_ats_unicode_cl_ATSUDisposeMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUDisposeMemorySetting", 0x69ec, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 setting = call->words[0], toc = US_TO_SYN68K(ref.toc);
    if (!setting)
        return ats_unicode_result(call, paramErr);
    uint32 slot, current, pool, allocator;
    if (!cfp_get(toc - 0x19c, &slot) || !slot || !cfp_get(slot, &current) || !cfp_get(setting, &allocator) ||
        !cfp_get(setting + 4, &pool) || (current == setting && !cfp_write(slot, 0)))
        return 0;
    if (!cfp_import(&ref, 0x30590, "ATSSupport", "ATSFree", &setting, 1, NULL))
        return 0;
    const uint32 allocators[] = {pool, allocator};
    for (unsigned i = 0; i < NELEM(allocators); ++i)
        if (allocators[i] && !cfp_import(&ref, 0x305a8, "ATSSupport", "ATSDisposeAllocator", &allocators[i], 1, NULL))
            return 0;
    return ats_unicode_result(call, noErr);
}


static int ats_unicode_cl_style_settings(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                         bool variation, bool all)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (variation && !all && !call->words[2])
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_cl_object_status(call->words[0], 0xb8, -0x2257);
    return status ? ats_unicode_result(call, status) : ats_unicode_get_style_settings(call, variation, all, true);
}

static int ats_unicode_cl_style_generation(const ROMlib_carbon_reference* ref, uint32 style)
{
    uint32 slot, generation;
    return cfp_get(US_TO_SYN68K(ref->toc) - 0x174, &slot) && slot && cfp_get(slot, &generation) &&
           cfp_write(slot, generation + 1) && cfp_write(style + 0xb4, generation + 1);
}

static int ats_unicode_cl_set_settings(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool variation)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], count = call->words[1], width = variation ? 4 : 2;
    if (!call->words[2] || !call->words[3] || count > UINT32_MAX / width || (!variation && count > UINT16_MAX))
        return ats_unicode_result(call, paramErr);
    const int32 checked = ats_unicode_cl_object_status(style, 0xb8, -0x2257);
    if (checked)
        return ats_unicode_result(call, checked);
    const Byte* keys = count ? ROMlib_carbon_try_guest_memory(call->words[2], count * width, 0) : NULL;
    const Byte* values = count ? ROMlib_carbon_try_guest_memory(call->words[3], count * width, 0) : NULL;
    if (count && (!keys || !values))
        return 0;
    uint32 status = 0;
    for (uint32 i = 0; i < count; ++i) {
        if (variation) {
            uint32 pair[2];
            memcpy(pair, keys + i * width, width);
            memcpy(pair + 1, values + i * width, width);
            const uint32 args[] = {style, US_TO_SYN68K(pair)};
            if (!cfp_private(&ref, 0xcb74, args, NELEM(args), &status))
                return 0;
            if (status)
                break;
        }
        else {
            const uint32 args[] = {style, ats_unicode_sfnt_short(keys + i * width),
                                  ats_unicode_sfnt_short(values + i * width)};
            if (!cfp_private(&ref, 0xc740, args, NELEM(args), &status))
                return 0;
        }
    }
    return (!variation || ats_unicode_cl_style_generation(&ref, style)) && ats_unicode_result(call, status);
}

static int ats_unicode_cl_remove_setting(const ROMlib_carbon_reference* ref, uint32 style, uint32 key, bool variation)
{
    const uint32 field = variation ? 0xac : 0xa4, stride = variation ? 8 : 4;
    uint32 count, address;
    if (!cfp_get(style + field, &count) || count > UINT32_MAX / stride)
        return 0;
    if (!count)
        return 1;
    if (!cfp_get(style + field + 4, &address))
        return 0;
    Byte* records = ROMlib_carbon_try_guest_memory(address, count * stride, 1);
    if (!records)
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        Byte* record = records + i * stride;
        if (ats_unicode_sfnt_word(record) != key)
            continue;
        if (count == 1) {
            const uint32 clear[] = {style, 0, 0};
            return ats_unicode_virtual(style, variation ? 0x40 : 0x48, clear, NELEM(clear), NULL);
        }
        memmove(record, record + stride, (count - i - 1) * stride);
        return cfp_write(style + field, count - 1) &&
               cfp_import(ref, 0x30b00, "ATSGlue.CL", "InvalidateAttributes__8ATSStyleFv", &style, 1, NULL);
    }
    return 1;
}

static int ats_unicode_cl_clear_settings(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool variation)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], count = call->words[1], width = variation ? 4 : 2;
    int32 status = ats_unicode_cl_object_status(style, 0xb8, -0x2257);
    if (status)
        return ats_unicode_result(call, status);
    if (count == UINT32_MAX) {
        const uint32 clear[] = {style, 0, 0};
        if (!ats_unicode_virtual(style, variation ? 0x40 : 0x48, clear, NELEM(clear), NULL))
            return 0;
    }
    else if (!variation && (!call->words[2] || !call->words[3] || count > UINT16_MAX))
        status = paramErr;
    else if (count && call->words[2]) {
        if (count > UINT32_MAX / width)
            return ats_unicode_result(call, paramErr);
        const Byte* keys = ROMlib_carbon_try_guest_memory(call->words[2], count * width, 0);
        const Byte* selectors = variation ? NULL : ROMlib_carbon_try_guest_memory(call->words[3], count * width, 0);
        if (!keys || (!variation && !selectors))
            return 0;
        for (uint32 i = 0; i < count; ++i) {
            const uint32 key = variation ? ats_unicode_sfnt_word(keys + i * width)
                                         : ((uint32)ats_unicode_sfnt_short(keys + i * width) << 16) |
                                               ats_unicode_sfnt_short(selectors + i * width);
            if (!ats_unicode_cl_remove_setting(&ref, style, key, variation))
                return 0;
        }
    }
    return ats_unicode_cl_style_generation(&ref, style) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_cl_ATSUSetFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_set_settings(call, "ATSUSetFontFeatures", 0x3664, false);
}

static int carbon_ats_unicode_cl_ATSUGetFontFeature(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_style_settings(call, "ATSUGetFontFeature", 0x370c, false, false);
}

static int carbon_ats_unicode_cl_ATSUGetAllFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_style_settings(call, "ATSUGetAllFontFeatures", 0x3794, false, true);
}

static int carbon_ats_unicode_cl_ATSUClearFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_clear_settings(call, "ATSUClearFontFeatures", 0x3824, false);
}

static int carbon_ats_unicode_cl_ATSUSetVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_set_settings(call, "ATSUSetVariations", 0x38ac, true);
}

static int carbon_ats_unicode_cl_ATSUGetFontVariationValue(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_style_settings(call, "ATSUGetFontVariationValue", 0x3954, true, false);
}

static int carbon_ats_unicode_cl_ATSUGetAllFontVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_style_settings(call, "ATSUGetAllFontVariations", 0x39e4, true, true);
}

static int carbon_ats_unicode_cl_ATSUClearFontVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_clear_settings(call, "ATSUClearFontVariations", 0x3a74, true);
}


static int ats_unicode_cl_bind_text(const ROMlib_carbon_reference* ref, uint32 layout, const uint32* words,
                                     bool handle, uint32* result)
{
    const uint32 source = words[0], start = words[1], length = words[2], count = words[3];
    uint32 data = source;
    if ((handle && source && !cfp_get(source, &data)) || !data || start > count || length > count - start) {
        *result = paramErr;
        return 1;
    }
    if (!ats_unicode_cl_lock(ref, layout, false, result))
        return 0;
    if (*result)
        return 1;
    const uint32 set[] = {layout, source, start, length, count};
    const bool completed = cfp_private(ref, handle ? 0x12ca0 : 0x12c08, set, NELEM(set), result);
    return cfp_private(ref, 0x1a598, &layout, 1, NULL) && completed;
}

static int ats_unicode_cl_set_text(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool handle)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 status;
    return ats_unicode_cl_bind_text(&ref, call->words[0], call->words + 1, handle, &status) &&
           ats_unicode_result(call, status);
}

static int ats_unicode_cl_new_text(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool handle)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], requested_start = call->words[1], requested_length = call->words[2];
    const uint32 count = call->words[3], runs = call->words[4], lengths = call->words[5], styles = call->words[6];
    const uint32 output = call->words[7];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1) || (runs && (!lengths || !styles)))
        return ats_unicode_result(call, paramErr);
    const uint32 start = requested_start == UINT32_MAX ? 0 : requested_start;
    if (start > count)
        return ats_unicode_result(call, paramErr);
    const uint32 length = requested_length == UINT32_MAX ? count - start : requested_length;
    if (length > count - start)
        return ats_unicode_result(call, paramErr);

    uint32 data = source, layout = 0, status = 0;
    if (handle && source && !cfp_get(source, &data))
        return 0;
    const uint32 bytes = 0xb8;
    if (!cfp_private(&ref, 0x667c, &bytes, 1, &layout) ||
        (layout && !cfp_private(&ref, 0x12514, &layout, 1, NULL)) ||
        !cfp_write(output, layout))
        return 0;
    if (!layout)
        return ats_unicode_result(call, memFullErr);
    if (data) {
        const uint32 text[] = {source, start, length, count};
        if (!ats_unicode_cl_bind_text(&ref, layout, text, handle, &status))
            return 0;
        if (!status && runs) {
            const uint32 apply[] = {layout, start, length, runs, lengths, styles};
            if (!cfp_private(&ref, 0x278, apply, NELEM(apply), &status))
                return 0;
        }
    }
    return ats_unicode_result(call, status);
}

static int carbon_ats_unicode_cl_ATSUGetTextLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetTextLocation", 0xcb4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    const uint32 offsets[] = {4, 0x10, 0x12, 0x16, 0x1a};
    bool read = true;
    for (unsigned i = 0; read && i < NELEM(offsets); ++i) {
        const uint32 output = call->words[i + 1];
        if (output)
            read = cfp_move(output, layout + offsets[i], i == 1 ? 1 : 4);
    }
    return ats_unicode_cl_finish(&ref, call, layout, read, noErr);
}

static int carbon_ats_unicode_cl_ATSUTextMoved(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUTextMoved", 0xf1c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], replacement = call->words[1];
    if (!replacement)
        return ats_unicode_result(call, paramErr);
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    Byte handle = 0;
    const bool moved = toolbox_utils_read_byte(layout + 0x10, &handle) &&
                       (handle || cfp_write(layout + 4, replacement));
    return ats_unicode_cl_finish(&ref, call, layout, moved, handle ? paramErr : noErr);
}

static int ats_unicode_cl_edit_text(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, uint32 worker,
                                      bool remove, bool cache)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 range_start, range_length, start = call->words[1], count = call->words[2];
    bool completed = cfp_get(layout + 0x12, &range_start) && cfp_get(layout + 0x16, &range_length);
    if (completed) {
        if (start == UINT32_MAX) {
            start = range_start;
            if (start == UINT32_MAX && !remove)
                start = range_length - 1;
        }
        if (remove && count == UINT32_MAX)
            count = range_length - start;
        status = (int32)-0x2258;
        if (start >= range_start && start - range_start <= range_length &&
            (!remove || count <= range_length - (start - range_start))) {
            const uint32 args[] = {layout, start, count};
            completed = cfp_private(&ref, worker, args, cache ? 2 : 3, &status);
        }
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int carbon_ats_unicode_cl_ATSUSetTextPointerLocation(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_set_text(call, "ATSUSetTextPointerLocation", 0x56c, false);
}

static int carbon_ats_unicode_cl_ATSUSetTextHandleLocation(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_set_text(call, "ATSUSetTextHandleLocation", 0x7e0, true);
}

static int carbon_ats_unicode_cl_ATSUCreateTextLayoutWithTextPtr(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_new_text(call, "ATSUCreateTextLayoutWithTextPtr", 0x624, false);
}

static int carbon_ats_unicode_cl_ATSUCreateTextLayoutWithTextHandle(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_new_text(call, "ATSUCreateTextLayoutWithTextHandle", 0x8a4, true);
}

static int carbon_ats_unicode_cl_ATSUTextDeleted(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_edit_text(call, "ATSUTextDeleted", 0xd68, 0x12d8c, true, false);
}

static int carbon_ats_unicode_cl_ATSUTextInserted(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_edit_text(call, "ATSUTextInserted", 0xe40, 0x13030, false, false);
}

static int carbon_ats_unicode_cl_ATSUClearLayoutCache(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_edit_text(call, "ATSUClearLayoutCache", 0xa2c, 0x12b9c, false, true);
}


static int carbon_ats_unicode_cl_ATSUCreateMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUCreateMemorySetting", 0x67fc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(ref.toc), config = call->words[1], output = call->words[2];
    const uint16 kind = call->words[0];
    if (!output || kind > 3 || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);
    uint32 context, allocator = 0;
    if (!cfp_get(toc - 0x1a0, &context))
        return 0;
    if (kind == 1) {
        if (!cfp_import(&ref, 0x307e8, "ATSSupport", "ATSNewAppHeapAllocator", &context, 1, &allocator))
            return 0;
    }
    else {
        uint32 custom[] = {context, 0, 0, 0, 0, 0};
        if (kind == 3) {
            if (!config || config > UINT32_MAX - 15 || !cfp_get(config, &custom[2]) ||
                !cfp_get(config + 4, &custom[3]) || !cfp_get(config + 8, &custom[4]) ||
                !cfp_get(config + 12, &custom[1]) || !custom[2] || !custom[3] || !custom[4])
                return ats_unicode_result(call, paramErr);
        }
        else {
            if (kind == 2 && (!config || !cfp_get(config, &custom[1]) || !custom[1]))
                return ats_unicode_result(call, paramErr);
            custom[3] = toc + (kind == 2 ? 0x378 : 0x360);
            if (!cfp_get(toc - (kind == 2 ? 0x190 : 0x1b0), &custom[2]) ||
                !cfp_get(toc - (kind == 2 ? 0x18c : 0x1a8), &custom[4]))
                return 0;
        }
        if (!cfp_import(&ref, 0x30800, "ATSSupport", "ATSNewCustomAllocator", custom, NELEM(custom), &allocator))
            return 0;
    }
    if (!allocator)
        return ats_unicode_result(call, memFullErr);

    uint32 pool = 0, setting = 0;
    const uint32 make_pool[] = {context, allocator, 0x800}, make_setting[] = {allocator, 8, 1};
    bool completed = cfp_import(&ref, 0x30818, "ATSSupport", "ATSNewPoolAllocator", make_pool, NELEM(make_pool), &pool);
    if (completed && pool)
        completed = cfp_import(&ref, 0x30830, "ATSSupport", "ATSAlloc", make_setting, NELEM(make_setting), &setting);
    if (completed && setting && cfp_write(setting, allocator) && cfp_write(setting + 4, pool) &&
        cfp_write(output, setting))
        return ats_unicode_result(call, noErr);
    if (setting)
        completed = cfp_import(&ref, 0x30590, "ATSSupport", "ATSFree", &setting, 1, NULL) && completed;
    if (pool)
        completed = cfp_import(&ref, 0x305a8, "ATSSupport", "ATSDisposeAllocator", &pool, 1, NULL) && completed;
    return cfp_import(&ref, 0x305a8, "ATSSupport", "ATSDisposeAllocator", &allocator, 1, NULL) && completed &&
           ats_unicode_result(call, memFullErr);
}

static int carbon_ats_unicode_cl_ATSInitializeGlyphVector(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSInitializeGlyphVector", 0x1c628, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 count = call->words[0], unit = call->words[1], vector = call->words[2];
    if (!vector)
        return ats_unicode_result(call, -0x2264);
    const uint32 stride = (unit + 31) & ~3U;
    if (unit > UINT32_MAX - 31 || count > UINT32_MAX / stride)
        return ats_unicode_result(call, memFullErr);
    if (!cfp_clear(vector, 0x54))
        return 0;

    const uint32 sizes[] = {count * stride, 0x28, count};
    uint32 blocks[NELEM(sizes)] = {0};
    bool completed = true;
    for (unsigned i = 0; i < NELEM(sizes); ++i) {
        const uint32 allocate[] = {sizes[i], 1};
        if (!cfp_private(&ref, 0x65b4, allocate, NELEM(allocate), &blocks[i])) {
            completed = false;
            break;
        }
    }
    if (completed && blocks[0] && blocks[1] && blocks[2] && cfp_write(vector + 4, count) &&
        cfp_write(vector + 8, stride) && cfp_write(vector + 0xc, blocks[0]) &&
        cfp_write(vector + 0x10, blocks[2]) && cfp_write(vector + 0x14, 0x20000) &&
        cfp_write(vector + 0x1c, blocks[1]))
        return ats_unicode_result(call, noErr);
    for (unsigned i = 0; i < NELEM(blocks); ++i)
        if (blocks[i])
            completed = cfp_private(&ref, 0x6138, &blocks[i], 1, NULL) && completed;
    return cfp_clear(vector, 0x54) && completed && ats_unicode_result(call, memFullErr);
}

static int carbon_ats_unicode_cl_ATSGrowGlyphVector(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSGrowGlyphVector", 0x1c73c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 add = call->words[0], vector = call->words[1];
    if (!vector)
        return ats_unicode_result(call, paramErr);
    if (!add)
        return ats_unicode_result(call, noErr);
    uint32 count, stride, glyphs, mapping, old_bytes;
    if (!cfp_get(vector + 4, &count) || !cfp_get(vector + 8, &stride) || !cfp_get(vector + 0xc, &glyphs) ||
        !cfp_get(vector + 0x10, &mapping) ||
        !cfp_import(&ref, 0x30980, "ATSSupport", "ATSGetBlockSize", &glyphs, 1, &old_bytes))
        return 0;
    if (add > UINT32_MAX - count || (stride && count + add > UINT32_MAX / stride))
        return ats_unicode_result(call, memFullErr);

    const uint32 total = count + add, bytes = total * stride;
    uint32 grown = 0, grown_map = 0;
    const uint32 grow[] = {glyphs, bytes};
    if (!cfp_import(&ref, 0x30998, "ATSSupport", "ATSGrow", grow, NELEM(grow), &grown))
        return 0;
    if (grown && ((bytes > old_bytes && !cfp_clear(grown + old_bytes, bytes - old_bytes)) ||
                  !cfp_write(vector + 0xc, grown) || !cfp_write(vector + 4, total)))
        return 0;
    if (mapping) {
        const uint32 grow_map[] = {mapping, total};
        if (!cfp_import(&ref, 0x30998, "ATSSupport", "ATSGrow", grow_map, NELEM(grow_map), &grown_map))
            return 0;
        if (grown_map && (!cfp_clear(grown_map + count, add) || !cfp_write(vector + 0x10, grown_map)))
            return 0;
    }
    return ats_unicode_result(call, grown && grown_map ? noErr : memFullErr);
}

static int carbon_ats_unicode_cl_ATSClearGlyphVector(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSClearGlyphVector", 0x1c88c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 vector = call->words[0];
    if (!vector)
        return ats_unicode_result(call, paramErr);
    if (!ROMlib_carbon_try_guest_memory(vector, 0x54, 1))
        return 0;
    uint32 status;
    return cfp_import(&ref, 0x309c8, "LayoutCore.CL", "LLCFreeGlyphRecs", &vector, 1, &status) &&
           cfp_clear(vector, 0x54) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_cl_ATSUGetStyleIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetStyleIndex", 0x1c8ec, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 vector = call->words[0], style = call->words[1], output = call->words[2];
    if (!vector || !style || !output)
        return ats_unicode_result(call, paramErr);
    uint32 table;
    uint16 count;
    if (!ROMlib_carbon_try_guest_memory(output, 4, 1) || !cfp_get(vector + 0x1c, &table) ||
        !toolbox_utils_read_half(vector + 0x20, &count))
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        uint32 existing;
        if (!cfp_get(table + 8 * i, &existing))
            return 0;
        if (existing == style)
            return cfp_write(output, i) && ats_unicode_result(call, noErr);
    }
    const uint32 needed = 8 * ((uint32)count + 1);
    uint32 size;
    if (!cfp_import(&ref, 0x30980, "ATSSupport", "ATSGetBlockSize", &table, 1, &size))
        return 0;
    if (size < needed) {
        const uint32 grow[] = {table, needed};
        if (!cfp_import(&ref, 0x30998, "ATSSupport", "ATSGrow", grow, NELEM(grow), &table))
            return 0;
    }
    if (!table || count == UINT16_MAX)
        return cfp_write(output, 0) && ats_unicode_result(call, memFullErr);
    return cfp_write(vector + 0x1c, table) && cfp_write(table + 8 * count, style) &&
           cfp_write(table + 8 * count + 4, 0) && toolbox_utils_write_half(vector + 0x20, count + 1) &&
           cfp_write(output, count) && ats_unicode_result(call, noErr);
}


static int ats_unicode_cl_font_metadata(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                        enum ats_unicode_font_operation operation)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    return disposition == 1 ? ats_unicode_font_metadata_body(call, &ref, operation, true) : disposition == 2;
}

#define ATS_UNICODE_CL_FONT_ENTRY(name, entry, operation)                                   \
    static int carbon_ats_unicode_cl_##name(ROMlib_carbon_ppc_frame* call)                   \
    {                                                                                      \
        return ats_unicode_cl_font_metadata(call, #name, entry, ats_unicode_##operation); \
    }

ATS_UNICODE_CL_FONT_ENTRY(ATSUCountFontFeatureTypes, 0x4d64, count_types)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontFeatureTypes, 0x4e20, get_types)
ATS_UNICODE_CL_FONT_ENTRY(ATSUCountFontFeatureSelectors, 0x4f50, count_selectors)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontFeatureSelectors, 0x5038, get_selectors)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontFeatureNameCode, 0x52b8, feature_name)
ATS_UNICODE_CL_FONT_ENTRY(ATSUCountFontTracking, 0x5430, count_tracks)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetIndFontTracking, 0x5534, get_track)
ATS_UNICODE_CL_FONT_ENTRY(ATSUCountFontVariations, 0x568c, count_axes)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetIndFontVariation, 0x5748, get_axis)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontVariationNameCode, 0x5890, axis_name)
ATS_UNICODE_CL_FONT_ENTRY(ATSUCountFontInstances, 0x5980, count_instances)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontInstance, 0x5a3c, get_instance)
ATS_UNICODE_CL_FONT_ENTRY(ATSUGetFontInstanceNameCode, 0x5bcc, instance_name)

#undef ATS_UNICODE_CL_FONT_ENTRY


static int ats_unicode_cl_font_object(const ROMlib_carbon_reference* ref, uint32 id, uint32* font)
{
    return cfp_import(ref, 0x305d8, "FontObjects", "FOFindFontObjectFromID", &id, 1, font);
}

static int ats_unicode_cl_release_font(const ROMlib_carbon_reference* ref, uint32 font)
{
    return cfp_import(ref, 0x30608, "FontObjects", "FOUnlockFontObject", &font, 1, NULL);
}

static int ats_unicode_cl_font_eligible(const ROMlib_carbon_reference* ref, uint32 font, bool find_name, bool* eligible)
{
    uint32 format, scaler = 0, status;
    if (!cfp_import(ref, 0x30680, "FontObjects", "FOGetFormat", &font, 1, &format))
        return 0;
    *eligible = false;
    if (format == 0xa56c7374 || (find_name && format == 0xa56b6264))
        return 1;
    const uint32 resolve[] = {format, US_TO_SYN68K(&scaler)};
    if (!cfp_import(ref, 0x30698, "OFAServices", "OFAFindScalerForFormat", resolve, NELEM(resolve), &status))
        return 0;
    *eligible = status == noErr;
    return 1;
}

static int ats_unicode_cl_enumeration(const ROMlib_carbon_reference* ref, uint32* count, uint32* filtered)
{
    return cfp_private(ref, 0x42a8, NULL, 0, NULL) &&
           cfp_import(ref, 0x30758, "FontObjects", "FOCountFontObjects", NULL, 0, count) &&
           cfp_get(US_TO_SYN68K(ref->toc) + 0x7ac, filtered);
}

static int carbon_ats_unicode_cl_ATSUFontCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUFontCount", 0x48bc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!output)
        return ats_unicode_result(call, paramErr);
    uint32 count, filtered;
    return ats_unicode_cl_enumeration(&ref, &count, &filtered) && cfp_write(output, count - filtered) &&
           ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUGetFontIDs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetFontIDs", 0x4914, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], capacity = call->words[1], count_output = call->words[2];
    if ((!output && !count_output) || capacity > UINT32_MAX / 4 ||
        (output && capacity && !ROMlib_carbon_try_guest_memory(output, capacity * 4, 1)))
        return ats_unicode_result(call, paramErr);
    uint32 count, filtered;
    if (!ats_unicode_cl_enumeration(&ref, &count, &filtered))
        return 0;
    if (output) {
        uint32 written = 0;
        for (uint32 index = 0; index < count && written < capacity; ++index) {
            const uint32 ordinal = index + 1;
            uint32 font;
            if (!cfp_import(&ref, 0x30668, "FontObjects", "FOGetFontObject", &ordinal, 1, &font))
                return 0;
            if (!font)
                continue;
            uint32 id, checked = 0;
            bool eligible = false;
            bool ok = cfp_import(&ref, 0x306c8, "FontObjects", "FOGetFontID", &font, 1, &id) &&
                      ats_unicode_cl_font_object(&ref, id, &checked);
            if (ok && checked)
                ok = ats_unicode_cl_font_eligible(&ref, checked, false, &eligible) &&
                     ats_unicode_cl_release_font(&ref, checked);
            if (!ats_unicode_cl_release_font(&ref, font) || !ok)
                return 0;
            if (eligible && !cfp_write(output + 4 * written++, id))
                return 0;
        }
    }
    return (!count_output || cfp_write(count_output, count - filtered)) && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUFONDtoFontID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUFONDtoFontID", 0x4acc, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 family = (int32)(int16)call->words[0], style = (Byte)call->words[1], output = call->words[2];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);
    uint32 family_lookup;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0x2fc, &family_lookup))
        return 0;
    if (family_lookup) {
        uint16 actual_style = 0;
        const uint32 find[] = {family, style, output, US_TO_SYN68K(&actual_style)};
        uint32 status, id;
        if (!cfp_write(output, 0) ||
            !cfp_import(&ref, 0x30770, "FontObjects", "FOGetFontFromFontFamilyInstance", find, NELEM(find), &status) ||
            !cfp_get(output, &id))
            return 0;
        if (status || !id)
            return ats_unicode_result(call, -0x225c);
        return ats_unicode_result(call, (int32)(int16)CW(actual_style) == (int32)style ? noErr : -0x225b);
    }

    uint32 flags = 0, font;
    const uint32 find[] = {family, style, US_TO_SYN68K(&flags)};
    if (!cfp_import(&ref, 0x30788, "FontManager", "FontObjectForQDFontRequest", find, NELEM(find), &font))
        return 0;
    uint32 status = 0;
    bool ok = true;
    if (CL(flags) & 1)
        status = (int32)-0x225c;
    else if (!font)
        status = (int32)-0x225c + ((CL(flags) >> 3) & 1);
    else {
        uint32 id;
        ok = cfp_import(&ref, 0x306c8, "FontObjects", "FOGetFontID", &font, 1, &id) && cfp_write(output, id);
    }
    return (!font || ats_unicode_cl_release_font(&ref, font)) && ok && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_cl_ATSUFontIDtoFOND(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUFontIDtoFOND", 0x4c00, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 id = call->words[0], family = call->words[1], style = call->words[2];
    if (!family)
        return ats_unicode_result(call, paramErr);
    if (!id)
        return ats_unicode_result(call, -0x225c);
    uint32 font, family_lookup;
    if (!cfp_get(US_TO_SYN68K(ref.toc) - 0x2d8, &family_lookup) || !ats_unicode_cl_font_object(&ref, id, &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    uint16 actual_style = 0;
    Byte scratch = 0;
    const uint32 find[] = {font, family, family_lookup ? US_TO_SYN68K(&actual_style)
                                                    : style ? style : US_TO_SYN68K(&scratch)};
    uint32 status;
    bool ok = family_lookup
        ? cfp_import(&ref, 0x305f0, "FontObjects", "FOGetFontFamilyInstanceFromFont", find, NELEM(find), &status)
        : cfp_import(&ref, 0x30620, "FontManager", "QDFontFromFontObject", find, NELEM(find), &status);
    if (ok && !status && family_lookup && style) {
        Byte* target = ROMlib_carbon_try_guest_memory(style, 1, 1);
        ok = target != NULL;
        if (target)
            *target = CW(actual_style);
    }
    return ats_unicode_cl_release_font(&ref, font) && ok && ats_unicode_result(call, status ? -0x225b : noErr);
}

static int carbon_ats_unicode_cl_ATSUCountFontNames(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUCountFontNames", 0x5cb0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (!output)
        return ats_unicode_result(call, paramErr);
    uint32 font, count;
    if (!ats_unicode_cl_font_object(&ref, call->words[0], &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    const bool ok = cfp_import(&ref, 0x307a0, "FontObjects", "FOCountNames", &font, 1, &count) &&
                    cfp_write(output, count);
    return ats_unicode_cl_release_font(&ref, font) && ok && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_cl_ATSUGetIndFontName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetIndFontName", 0x5d38, call, &ref);
    return disposition == 1 ? ats_unicode_font_name_body(call, &ref, false, true) : disposition == 2;
}

static int carbon_ats_unicode_cl_ATSUFindFontName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUFindFontName", 0x5e58, call, &ref);
    return disposition == 1 ? ats_unicode_font_name_body(call, &ref, true, true) : disposition == 2;
}

static int carbon_ats_unicode_cl_ATSUFindFontFromName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUFindFontFromName", 0x5f78, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[6] || !cfp_write(args[6], 0))
        return ats_unicode_result(call, paramErr);
    for (uint32 ordinal = 1; ordinal; ++ordinal) {
        uint32 font;
        if (!cfp_import(&ref, 0x30668, "FontObjects", "FOGetFontObject", &ordinal, 1, &font))
            return 0;
        if (!font)
            break;
        bool eligible;
        bool ok = ats_unicode_cl_font_eligible(&ref, font, true, &eligible);
        uint32 found = 0;
        if (ok && eligible) {
            uint32 match;
            const uint32 query[] = {font, args[2], args[3], args[4], args[5], args[1], args[0]};
            ok = cfp_import(&ref, 0x306b0, "FontObjects", "FOMatchName", query, NELEM(query), &match);
            if (ok && match)
                ok = cfp_import(&ref, 0x306c8, "FontObjects", "FOGetFontID", &font, 1, &found);
        }
        if (!ats_unicode_cl_release_font(&ref, font) || !ok)
            return 0;
        if (found)
            return cfp_write(args[6], found) && ats_unicode_result(call, noErr);
    }
    return ats_unicode_result(call, -0x225c);
}

/* The Carbon control record adds a twelfth tag after the Classic fields. */
static const Byte ats_cl_control_field[] = {8, 0x20, 0x24, 0xc, 0x10, 4, 0x14, 0x18, 0x1c, 0x26, 0x28, 0x2c};
static const Byte ats_cl_control_width[] = {4, 4, 1, 4, 4, 0x80, 4, 4, 4, 2, 4, 4};

static int ats_unicode_cl_get_controls(uint32 controls, const uint32* args, bool all, uint32* result)
{
    uint32 fields;
    if (!cfp_get(controls, &fields))
        return 0;
    if (all) {
        if (!args[2]) {
            *result = paramErr;
            return 1;
        }
        uint32 count = 0;
        for (unsigned i = 0; i < NELEM(ats_cl_control_width); ++i) {
            if (!(fields & (1U << i)))
                continue;
            if (args[0] && count < args[1]) {
                const uint32 row = args[0] + 8 * count;
                if (!cfp_write(row, i + 1) || !cfp_write(row + 4, ats_cl_control_width[i]))
                    return 0;
            }
            ++count;
        }
        return cfp_write(args[2], count);
    }

    const uint32 tag = args[0], capacity = args[1], output = args[2], actual = args[3];
    if (!tag || tag > NELEM(ats_cl_control_width)) {
        *result = (int32)-0x225f;
        return 1;
    }
    const uint32 width = ats_cl_control_width[tag - 1];
    if (actual && !cfp_write(actual, width))
        return 0;
    if (capacity < width) {
        *result = (int32)-0x225e;
        return 1;
    }
    const bool present = (fields & (1U << (tag - 1))) != 0;
    *result = present ? noErr : -0x2261;
    if (!output)
        return 1;
    uint32 address = controls + ats_cl_control_field[tag - 1];
    if (tag == 6 && !cfp_get(address, &address))
        return 0;
    if (!address || (tag == 11 && actual && !present))
        return cfp_clear(output, width);
    return cfp_move(output, address, width);
}

static int ats_unicode_cl_query_controls(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool line,
                                         bool all)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, line, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 position = line ? call->words[1] : UINT32_MAX, controls;
    bool completed = !line || ats_unicode_line_offset(layout, &position, &status);
    if (completed && !status) {
        const uint32 get[] = {layout, position, 1, 0};
        completed = cfp_private(&ref, 0xeaa8, get, NELEM(get), &controls) && controls &&
                    ats_unicode_cl_get_controls(controls, call->words + (line ? 2 : 1), all, &status);
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int ats_unicode_cl_invalidate_controls(const ROMlib_carbon_reference* ref, uint32 layout, uint32 position)
{
    uint32 record = 0;
    if (position != UINT32_MAX) {
        uint32 index, records;
        const uint32 find[] = {layout, position, 1};
        if (!cfp_private(ref, 0xe9f0, find, NELEM(find), &index) || !cfp_get(layout + 0x90, &records) || !records ||
            index > (UINT32_MAX - records) / 0x6c)
            return 0;
        record = records + index * 0x6c;
    }
    const uint32 invalidate[] = {layout, record};
    return cfp_private(ref, 0xed34, invalidate, NELEM(invalidate), NULL);
}

static int ats_unicode_cl_change_controls(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool line,
                                          bool clear)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], *args = call->words + (line ? 2 : 1);
    const uint32 count = args[0];
    if (clear && count == UINT32_MAX)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (count > UINT32_MAX / 4 || (count && (!args[1] || (!clear && (!args[2] || !args[3])))))
        return ats_unicode_result(call, paramErr);
    for (uint32 i = 0; i < count; ++i) {
        uint32 tag;
        if (!cfp_get(args[1] + 4 * i, &tag))
            return 0;
        /* Break-locator operations and the line option that temporarily changes
           the glyph record use the saved implementation with its owned state. */
        if (tag == 10 || tag == 11 || (line && !clear && tag == 2) || !tag || tag > NELEM(ats_cl_control_width))
            return ROMlib_carbon_invoke_frame(ref.function, call);
    }

    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, line, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 position = line ? call->words[1] : UINT32_MAX;
    bool completed = !line || ats_unicode_line_offset(layout, &position, &status);
    uint32 controls = 0, fields = 0;
    if (completed && !status && count) {
        const uint32 get[] = {layout, position, 1, 0};
        completed = cfp_private(&ref, 0xeaa8, get, NELEM(get), &controls) && controls && cfp_get(controls, &fields);
    }
    if (completed && !status && !clear) {
        for (uint32 i = 0; i < count && !status; ++i) {
            uint32 tag, width, data;
            completed =
                cfp_get(args[1] + 4 * i, &tag) && cfp_get(args[2] + 4 * i, &width) && cfp_get(args[3] + 4 * i, &data);
            if (!completed)
                break;
            const uint32 validate[] = {layout, tag, width, data};
            completed = cfp_private(&ref, 0x18e8c, validate, NELEM(validate), &status);
            if (!completed)
                break;
        }
    }
    bool invalidated = false;
    for (uint32 i = 0; completed && !status && i < count; ++i) {
        uint32 tag, source = 0;
        completed = cfp_get(args[1] + 4 * i, &tag) && (clear || cfp_get(args[3] + 4 * i, &source));
        if (!completed)
            break;
        const uint32 mask = 1U << (tag - 1), field = controls + ats_cl_control_field[tag - 1];
        const bool present = (fields & mask) != 0;
        if (clear && !present)
            continue;
        if (!clear && line && (tag == 3 || tag == 7)) {
            status = (int32)-0x225f;
            break;
        }

        if (tag == 6) {
            uint32 tabs;
            completed = cfp_get(field, &tabs) && ROMlib_carbon_try_guest_memory(field, 4, 1);
            if (!completed)
                break;
            if (clear)
                completed = (!tabs || cfp_private(&ref, 0x6138, &tabs, 1, NULL)) && cfp_write(field, 0);
            else {
                const bool allocate_tabs = !tabs;
                const uint32 allocate[] = {0x80, 1};
                if (allocate_tabs && !cfp_private(&ref, 0x65b4, allocate, NELEM(allocate), &tabs)) {
                    completed = false;
                    break;
                }
                if (!tabs) {
                    status = memFullErr;
                    break;
                }
                completed = cfp_move(tabs, source, 0x80) && cfp_write(field, tabs);
                if (!completed && allocate_tabs)
                    cfp_private(&ref, 0x6138, &tabs, 1, NULL);
            }
            invalidated |= completed;
            fields = clear ? fields & ~mask : fields | mask;
        }
        else if (tag == 3) {
            Byte prior, value = 0;
            completed = toolbox_utils_read_byte(field, &prior) && (clear || toolbox_utils_read_byte(source, &value));
            Byte* target = completed ? ROMlib_carbon_try_guest_memory(field, 1, 1) : NULL;
            completed = target != NULL;
            if (target) {
                *target = value;
                invalidated |= clear || prior != value;
            }
            fields = clear ? fields & ~mask : fields | mask;
        }
        else {
            const bool metric = tag == 8 || tag == 9;
            uint32 prior, value = metric ? 0x7fffffff : 0;
            completed = cfp_get(field, &prior) && (clear || cfp_get(source, &value));
            if (!completed)
                break;
            const bool set = !clear && (metric ? value != 0x7fffffff : ((tag != 1 && tag != 12) || value != 0));
            completed = cfp_write(field, value);
            if (!metric && (clear || tag != 2))
                invalidated |= clear || prior != value;
            fields = set ? fields | mask : fields & ~mask;
        }
        if (completed)
            completed = cfp_write(controls, fields);
    }
    if (invalidated)
        completed = ats_unicode_cl_invalidate_controls(&ref, layout, position) && completed;
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int ats_unicode_cl_copy_layout_controls(const ROMlib_carbon_reference* ref, uint32 target, uint32 source,
                                               uint32* status)
{
    uint32 flags, source_tabs, tabs;
    if (!cfp_get(source + 0x1e, &flags) || !cfp_get(source + 0x22, &source_tabs) || !cfp_get(target + 0x22, &tabs) ||
        !ROMlib_carbon_try_guest_memory(target + 0x1e, 0x30, 1))
        return 0;
    if (source_tabs && (flags & 0x20)) {
        const uint32 allocate[] = {0x80, 1};
        const bool needs_tabs = !tabs;
        if (needs_tabs && !cfp_private(ref, 0x65b4, allocate, NELEM(allocate), &tabs))
            return 0;
        if (!tabs) {
            *status = memFullErr;
            return 1;
        }
        if (!cfp_move(tabs, source_tabs, 0x80)) {
            if (needs_tabs)
                cfp_private(ref, 0x6138, &tabs, 1, NULL);
            return 0;
        }
    }
    else if (tabs) {
        if (!cfp_private(ref, 0x6138, &tabs, 1, NULL))
            return 0;
        tabs = 0;
    }
    return cfp_move(target + 0x1e, source + 0x1e, 0x30) && cfp_write(target + 0x22, tabs) &&
           ((flags & 0x400) || cfp_write(target + 0x46, 0)) &&
           ats_unicode_cl_invalidate_controls(ref, target, UINT32_MAX);
}

static int ats_unicode_cl_copy_controls(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool line)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], target = call->words[line ? 2 : 1];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, source, line, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 source_position = call->words[1], target_position = call->words[3];
    bool completed = !line || ats_unicode_line_offset(source, &source_position, &status);
    bool target_locked = false;
    if (completed && !status && (!line || source != target)) {
        completed = ats_unicode_cl_lock(&ref, target, line, &status);
        target_locked = completed && !status;
    }
    if (completed && !status) {
        if (line) {
            completed = ats_unicode_line_offset(target, &target_position, &status);
            if (completed && !status) {
                const uint32 copy[] = {target, source, source_position, target_position};
                completed = cfp_private(&ref, 0x18fe0, copy, NELEM(copy), &status);
            }
        }
        else
            completed = ats_unicode_cl_copy_layout_controls(&ref, target, source, &status);
    }
    if (target_locked)
        completed = cfp_private(&ref, 0x1a598, &target, 1, NULL) && completed;
    return ats_unicode_cl_finish(&ref, call, source, completed, status);
}

static int carbon_ats_unicode_cl_ATSUCopyLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_copy_controls(call, "ATSUCopyLayoutControls", 0xfd4, false);
}

static int carbon_ats_unicode_cl_ATSUSetLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_change_controls(call, "ATSUSetLayoutControls", 0x1090, false, false);
}

static int carbon_ats_unicode_cl_ATSUGetLayoutControl(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_query_controls(call, "ATSUGetLayoutControl", 0x1124, false, false);
}

static int carbon_ats_unicode_cl_ATSUGetAllLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_query_controls(call, "ATSUGetAllLayoutControls", 0x11b8, false, true);
}

static int carbon_ats_unicode_cl_ATSUClearLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_change_controls(call, "ATSUClearLayoutControls", 0x1244, false, true);
}

static int carbon_ats_unicode_cl_ATSUCopyLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_copy_controls(call, "ATSUCopyLineControls", 0x12c8, true);
}

static int carbon_ats_unicode_cl_ATSUSetLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_change_controls(call, "ATSUSetLineControls", 0x1430, true, false);
}

static int carbon_ats_unicode_cl_ATSUGetLineControl(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_query_controls(call, "ATSUGetLineControl", 0x1514, true, false);
}

static int carbon_ats_unicode_cl_ATSUGetAllLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_query_controls(call, "ATSUGetAllLineControls", 0x15f8, true, true);
}

static int carbon_ats_unicode_cl_ATSUClearLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_change_controls(call, "ATSUClearLineControls", 0x16d4, true, true);
}

static int ats_unicode_cl_range(uint32 layout, uint32* start, uint32* length, uint32* status)
{
    if (!length)
        return ats_unicode_line_offset(layout, start, status);
    uint32 first, extent;
    if (!cfp_get(layout + 0x12, &first) || !cfp_get(layout + 0x16, &extent))
        return 0;
    if (*start == UINT32_MAX)
        *start = first;
    if (*length == UINT32_MAX)
        *length = extent - *start;
    *status = *start < first || *length > extent || *start + *length > first + extent ? (int32)-0x2258 : noErr;
    return 1;
}

static int ats_unicode_cl_invalidate_line_records(const ROMlib_carbon_reference* ref, uint32 layout, uint32 records,
                                                  uint32 first, uint32 last)
{
    if (!records)
        return 1;
    if (last > (UINT32_MAX - records) / 0x6c)
        return 0;
    for (uint32 i = first; i <= last; ++i) {
        const uint32 invalidate[] = {layout, records + i * 0x6c};
        if (!cfp_private(ref, 0xed34, invalidate, NELEM(invalidate), NULL))
            return 0;
    }
    return 1;
}

static int carbon_ats_unicode_cl_ATSUSetRunStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUSetRunStyle", 0x15c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], style = call->words[1];
    uint32 status = ats_unicode_cl_object_status(style, 0xb8, -0x2257);
    if (status)
        return ats_unicode_result(call, status);
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 start = call->words[2], length = call->words[3];
    bool completed = ats_unicode_cl_range(layout, &start, &length, &status);
    if (completed && !status) {
        const uint32 styles = layout + 0xa0, change[] = {styles, style, start, length};
        completed = ats_unicode_virtual(styles, 0xc, change, NELEM(change), &status);
        if (completed && !status) {
            uint32 records, breaks, count;
            completed =
                cfp_get(layout + 0x90, &records) && cfp_get(layout + 0x94, &breaks) && cfp_get(layout + 0x98, &count);
            if (completed && records) {
                uint32 first_line = 0, terminal = 0;
                for (; completed && terminal < count; ++terminal) {
                    uint32 boundary;
                    completed = cfp_get(breaks + 4 * terminal, &boundary);
                    if (!completed || boundary > start + length)
                        break;
                    if (boundary < start)
                        ++first_line;
                }
                completed =
                    completed && ats_unicode_cl_invalidate_line_records(&ref, layout, records, first_line, terminal);
            }
        }
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int carbon_ats_unicode_cl_ATSUGetRunStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference("ATSUGetRunStyle", 0x17a8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], styles = layout + 0xa0;
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 position = call->words[1], style = 0, start, length;
    bool completed = ats_unicode_cl_range(layout, &position, NULL, &status);
    if (completed && !status) {
        completed = cfp_get(layout + 0x12, &start) && cfp_get(layout + 0x16, &length);
        if (completed) {
            start = CL(start);
            length = CL(length);
            const uint32 read[] = {styles, position, US_TO_SYN68K(&style), US_TO_SYN68K(&start), US_TO_SYN68K(&length)};
            completed = ats_unicode_virtual(styles, 0x10, read, NELEM(read), &status) &&
                        ats_unicode_font_output(call->words[2], CL(style)) &&
                        ats_unicode_font_output(call->words[3], CL(start)) &&
                        ats_unicode_font_output(call->words[4], CL(length));
        }
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int ats_unicode_cl_soft_break_bounds(uint32 layout, uint32* records, uint32* breaks, uint32* count)
{
    return cfp_get(layout + 0x90, records) && cfp_get(layout + 0x94, breaks) && cfp_get(layout + 0x98, count) &&
           (!*count || (*breaks && *count <= (UINT32_MAX - *breaks) / 4)) &&
           (!*records || *count < (UINT32_MAX - *records) / 0x6c);
}

static int ats_unicode_cl_refresh_lines(const ROMlib_carbon_reference* ref, uint32 layout, uint32* status)
{
    uint32 records, breaks, count, start, length;
    if (!ats_unicode_cl_soft_break_bounds(layout, &records, &breaks, &count) || !cfp_get(layout + 0x12, &start) ||
        !cfp_get(layout + 0x16, &length))
        return 0;
    if (!records) {
        uint32 capacity;
        if (!cfp_get(layout + 0x9c, &capacity))
            return 0;
        if (capacity >= UINT32_MAX / 0x6c) {
            *status = memFullErr;
            return 1;
        }
        const uint32 allocate[] = {(capacity + 1) * 0x6c, 1};
        if (!cfp_private(ref, 0x65b4, allocate, NELEM(allocate), &records))
            return 0;
        if (!records) {
            *status = memFullErr;
            return 1;
        }
        if (!cfp_write(layout + 0x90, records))
            return 0;
    }
    if (!cfp_write(records + 0x54, start))
        return 0;
    const uint32 end = start + length;
    for (uint32 i = 0; i < count; ++i) {
        uint32 next;
        const uint32 entry = records + 0x6c * i;
        if (!cfp_get(breaks + 4 * i, &next) || !cfp_write(entry + 0x58, next - start) || !cfp_write(entry + 0xc0, next))
            return 0;
        start = next;
    }
    return cfp_write(records + 0x6c * count + 0x58, end - start);
}

static int ats_unicode_cl_insert_break(const ROMlib_carbon_reference* ref, uint32 layout, uint32 position,
                                       uint32* status)
{
    uint32 records, breaks, count, capacity;
    if (!ats_unicode_cl_soft_break_bounds(layout, &records, &breaks, &count) || !cfp_get(layout + 0x9c, &capacity) ||
        count > capacity)
        return 0;
    uint32 at = 0;
    for (; at < count; ++at) {
        uint32 current;
        if (!cfp_get(breaks + 4 * at, &current))
            return 0;
        if (current == position)
            return 1;
        if (current > position)
            break;
    }
    if (count == capacity) {
        if (capacity > UINT32_MAX / 0x6c - 6) {
            *status = memFullErr;
            return 1;
        }
        const uint32 grown_capacity = capacity + 5;
        uint32 grown_breaks, grown_records = records;
        if (!breaks) {
            const uint32 allocate[] = {4 * grown_capacity, 1};
            if (!cfp_private(ref, 0x65b4, allocate, NELEM(allocate), &grown_breaks))
                return 0;
        }
        else {
            const uint32 grow[] = {breaks, 4 * grown_capacity};
            if (!cfp_private(ref, 0x6658, grow, NELEM(grow), &grown_breaks))
                return 0;
        }
        if (!grown_breaks) {
            *status = memFullErr;
            return 1;
        }
        if (!cfp_write(layout + 0x94, grown_breaks))
            return 0;
        if (records) {
            const uint32 grow[] = {records, (grown_capacity + 1) * 0x6c};
            if (!cfp_private(ref, 0x6658, grow, NELEM(grow), &grown_records))
                return 0;
            if (!grown_records) {
                *status = memFullErr;
                return 1;
            }
            if (!cfp_write(layout + 0x90, grown_records) || !cfp_clear(grown_records + (count + 1) * 0x6c, 5 * 0x6c))
                return 0;
        }
        else if (!breaks) {
            const uint32 invalidate[] = {layout, 0};
            if (!cfp_private(ref, 0xed34, invalidate, NELEM(invalidate), NULL))
                return 0;
        }
        if (!cfp_write(layout + 0x9c, grown_capacity))
            return 0;
        records = grown_records;
        breaks = grown_breaks;
    }
    if (!ats_unicode_cl_invalidate_line_records(ref, layout, records, at, at))
        return 0;
    if (at < count && !cfp_move(breaks + 4 * (at + 1), breaks + 4 * at, 4 * (count - at)))
        return 0;
    if (records && (!cfp_move(records + 0x6c * (at + 2), records + 0x6c * (at + 1), 0x6c * (count - at)) ||
                    !cfp_clear(records + 0x6c * (at + 1), 0x6c)))
        return 0;
    return cfp_write(breaks + 4 * at, position) && cfp_write(layout + 0x98, count + 1) &&
           ats_unicode_cl_refresh_lines(ref, layout, status);
}

static int ats_unicode_cl_list_breaks(uint32 layout, uint32 start, uint32 length, const uint32* args)
{
    uint32 records, breaks, count, layout_start, layout_length;
    if (!ats_unicode_cl_soft_break_bounds(layout, &records, &breaks, &count) ||
        !cfp_get(layout + 0x12, &layout_start) || !cfp_get(layout + 0x16, &layout_length))
        return 0;
    uint32 end = start + length, found = 0;
    if (end == start || end == layout_start + layout_length)
        ++end;
    for (uint32 i = 0; i < count; ++i) {
        uint32 current;
        if (!cfp_get(breaks + 4 * i, &current))
            return 0;
        if (current <= start)
            continue;
        if (current >= end)
            break;
        if (args[4] && found < args[3] && !cfp_write(args[4] + 4 * found, current))
            return 0;
        ++found;
    }
    return ats_unicode_font_output(args[5], found);
}

static int ats_unicode_cl_clear_breaks(const ROMlib_carbon_reference* ref, uint32 layout, uint32 start, uint32 length,
                                       uint32* status)
{
    uint32 records, breaks, count;
    if (!ats_unicode_cl_soft_break_bounds(layout, &records, &breaks, &count))
        return 0;
    const uint32 end = length ? start + length : start + 1;
    uint32 first = 0, after = 0;
    for (; after < count; ++after) {
        uint32 current;
        if (!cfp_get(breaks + 4 * after, &current))
            return 0;
        if (current > end)
            break;
        if (current < start)
            ++first;
    }
    const uint32 removed = after - first;
    if (!removed)
        return 1;
    if (!ats_unicode_cl_invalidate_line_records(ref, layout, records, first, after))
        return 0;
    if (after < count && !cfp_move(breaks + 4 * first, breaks + 4 * after, 4 * (count - after)))
        return 0;
    if (records && (!cfp_move(records + 0x6c * first, records + 0x6c * after, 0x6c * (count - after + 1)) ||
                    !cfp_clear(records + 0x6c * (count - removed + 1), 0x6c * removed)))
        return 0;
    return cfp_write(layout + 0x98, count - removed) && ats_unicode_cl_refresh_lines(ref, layout, status);
}

enum ats_unicode_cl_break_operation { ats_cl_insert_break, ats_cl_list_breaks, ats_cl_clear_breaks };

static int ats_unicode_cl_soft_line_break(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                          enum ats_unicode_cl_break_operation operation)
{
    ROMlib_carbon_reference ref;
    const int disposition = ats_unicode_cl_reference(name, entry, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 status;
    if (!ats_unicode_cl_lock(&ref, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 start = call->words[1], length = call->words[2];
    bool completed = ats_unicode_cl_range(layout, &start, operation == ats_cl_insert_break ? NULL : &length, &status);
    if (completed && !status) {
        switch (operation) {
        case ats_cl_insert_break:
            completed = ats_unicode_cl_insert_break(&ref, layout, start, &status);
            break;
        case ats_cl_list_breaks:
            completed = ats_unicode_cl_list_breaks(layout, start, length, call->words);
            break;
        case ats_cl_clear_breaks:
            completed = ats_unicode_cl_clear_breaks(&ref, layout, start, length, &status);
            break;
        }
    }
    return ats_unicode_cl_finish(&ref, call, layout, completed, status);
}

static int carbon_ats_unicode_cl_ATSUSetSoftLineBreak(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_soft_line_break(call, "ATSUSetSoftLineBreak", 0x267c, ats_cl_insert_break);
}

static int carbon_ats_unicode_cl_ATSUGetSoftLineBreaks(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_soft_line_break(call, "ATSUGetSoftLineBreaks", 0x2750, ats_cl_list_breaks);
}

static int carbon_ats_unicode_cl_ATSUClearSoftLineBreaks(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_cl_soft_line_break(call, "ATSUClearSoftLineBreaks", 0x2838, ats_cl_clear_breaks);
}

/* Direct imports use the same native engine as CarbonLib's public exports. */
#define ATS_CL_SHARED_ENTRY(name, operation, entry)                         \
    static int carbon_ats_unicode_cl_##name(ROMlib_carbon_ppc_frame* call)  \
    {                                                                       \
        return ROMlib_carbon_atsu_companion(operation, #name, entry, call); \
    }

ATS_CL_SHARED_ENTRY(ATSUSetAttributes, ats_set_attributes, 0x33dc)
ATS_CL_SHARED_ENTRY(ATSUGetFontFallbacks, ats_get_fallbacks, 0x4874)
ATS_CL_SHARED_ENTRY(ATSUSetFontFallbacks, ats_set_fallbacks, 0x480c)
ATS_CL_SHARED_ENTRY(ATSUDrawText, ats_draw_text, 0x199c)
ATS_CL_SHARED_ENTRY(ATSUGetTextHighlight, ats_get_text_highlight, 0x1e6c)
ATS_CL_SHARED_ENTRY(ATSUMeasureText, ats_measure_text, 0x1a90)
ATS_CL_SHARED_ENTRY(ATSUMeasureTextImage, ats_measure_text_image, 0x1b80)
ATS_CL_SHARED_ENTRY(ATSUIdle, ats_idle, 0xc20)
ATS_CL_SHARED_ENTRY(ATSUHighlightText, ats_highlight, 0x1c84)
ATS_CL_SHARED_ENTRY(ATSUUnhighlightText, ats_unhighlight, 0x1d78)
ATS_CL_SHARED_ENTRY(ATSUPositionToOffset, ats_position_to_offset, 0x1fb0)
ATS_CL_SHARED_ENTRY(ATSUOffsetToPosition, ats_offset_to_position, 0x20ac)
ATS_CL_SHARED_ENTRY(ATSUNextCursorPosition, ats_next_cursor, 0x2190)
ATS_CL_SHARED_ENTRY(ATSUPreviousCursorPosition, ats_previous_cursor, 0x2268)
ATS_CL_SHARED_ENTRY(ATSURightwardCursorPosition, ats_right_cursor, 0x2340)
ATS_CL_SHARED_ENTRY(ATSULeftwardCursorPosition, ats_left_cursor, 0x2470)
ATS_CL_SHARED_ENTRY(ATSUBreakLine, ats_break_line, 0x25a0)
ATS_CL_SHARED_ENTRY(ATSULoadGlyphVector, ats_load_glyph_vector, 0x3ca0)
ATS_CL_SHARED_ENTRY(ATSUConvertCharToGlyphs, ats_convert_characters, 0x1ca2c)
ATS_CL_SHARED_ENTRY(ATSUGlyphGetCurvePaths, ats_get_curve_paths, 0x1d9e4)
ATS_CL_SHARED_ENTRY(ATSUGlyphGetQuadraticPaths, ats_get_quadratic_paths, 0x1cf2c)
ATS_CL_SHARED_ENTRY(ATSUGlyphGetCubicPaths, ats_get_cubic_paths, 0x1d89c)
ATS_CL_SHARED_ENTRY(ATSUCopyToHandle, ats_copy_to_handle, 0x3af4)
ATS_CL_SHARED_ENTRY(ATSUPasteFromHandle, ats_paste_from_handle, 0x3bd8)
ATS_CL_SHARED_ENTRY(ATSUGetContinuousAttributes, ats_continuous_attributes, 0x1884)
ATS_CL_SHARED_ENTRY(ATSUMatchFontsToText, ats_match_fonts, 0x2910)
ATS_CL_SHARED_ENTRY(ATSUDrawGlyphInfo, ats_draw_glyph_info, 0x1e46c)
ATS_CL_SHARED_ENTRY(ATSUGetGlyphInfo, ats_get_glyph_info, 0x3d98)
ATS_CL_SHARED_ENTRY(ATSUGetGlyphBounds, ats_get_glyph_bounds, 0x3a8)
ATS_CL_SHARED_ENTRY(ATSUGlyphGetIdealMetrics, ats_get_ideal_metrics, 0x1e1f0)
ATS_CL_SHARED_ENTRY(ATSUGlyphGetScreenMetrics, ats_get_screen_metrics, 0x4160)
ATS_CL_SHARED_ENTRY(ATSUCalculateBaselineDeltas, ats_baseline_deltas, 0x3320)
ATS_CL_SHARED_ENTRY(ATSUGetStyleGroup, ats_get_style_group, 0x3eac)
ATS_CL_SHARED_ENTRY(ATSUDisposeStyleGroup, ats_dispose_style_group, 0x3f64)
ATS_CL_SHARED_ENTRY(ATSUGetNativeCurveType, ats_get_native_curve, 0x1cc70)
ATS_CL_SHARED_ENTRY(ATSUCompareStyles, ats_compare_styles, 0x2e74)
ATS_CL_SHARED_ENTRY(ATSUCopyAttributes, ats_copy_attributes, 0x2fac)
ATS_CL_SHARED_ENTRY(ATSUOverwriteAttributes, ats_overwrite_attributes, 0x3064)
ATS_CL_SHARED_ENTRY(ATSUUnderwriteAttributes, ats_underwrite_attributes, 0x311c)
ATS_CL_SHARED_ENTRY(ATSUClearStyle, ats_clear_style, 0x31d4)
ATS_CL_SHARED_ENTRY(ATSUGetAttribute, ats_get_attribute, 0x34a4)
ATS_CL_SHARED_ENTRY(ATSUGetAllAttributes, ats_get_attributes, 0x3534)
ATS_CL_SHARED_ENTRY(ATSUClearAttributes, ats_clear_attributes, 0x35e4)
ATS_CL_SHARED_ENTRY(ATSSetStyleTransform, ats_set_style_transform, 0x3f8c)
ATS_CL_SHARED_ENTRY(ATSGetStyleTransform, ats_get_style_transform, 0x4084)
ATS_CL_SHARED_ENTRY(ATSDrawGlyphs, ats_draw_glyph_vector, 0x1e2b4)
ATS_CL_SHARED_ENTRY(ATSApplyDevicePositioning, ats_apply_device_positioning, 0x1e73c)
ATS_CL_SHARED_ENTRY(ATSApplyJustification, ats_apply_justification, 0x1e060)
ATS_CL_SHARED_ENTRY(ATSApplyPositions, ats_apply_positions, 0x1e09c)
ATS_CL_SHARED_ENTRY(ATSLayoutText, ats_layout_glyph_vector, 0x1e0c0)
ATS_CL_SHARED_ENTRY(ATSApplyMorph, ats_apply_morph, 0x1dfd0)
ATS_CL_SHARED_ENTRY(ATSApplyKerning, ats_apply_kerning, 0x1dff4)
ATS_CL_SHARED_ENTRY(ATSApplyTracking, ats_apply_tracking, 0x1e018)
ATS_CL_SHARED_ENTRY(ATSApplyBaselines, ats_apply_baselines, 0x1e03c)
ATS_CL_SHARED_ENTRY(ATSCalculateBiDiLevels, ats_calculate_bidi_levels, 0x1dbe4)

ATS_CL_SHARED_ENTRY(ATSFontGetNativeCurveType, ats_font_native_curve, 0x1e7a0)
ATS_CL_SHARED_ENTRY(ATSGlyphGetIdealMetrics, ats_strike_ideal_metrics, 0x1e870)
ATS_CL_SHARED_ENTRY(ATSGlyphGetScreenMetrics, ats_strike_screen_metrics, 0x1eabc)

#undef ATS_CL_SHARED_ENTRY

#endif
