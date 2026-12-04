/*+===================================================================
  File:      ats_glue_companion.h

  Summary:   Native ATSGlue style and layout operations for System 9.

  Classes:   None.

  Functions: Private ATSGlue PowerPC frame handlers.

  Origin:    System 9 ATSGlue fragment and the ATS style object layout.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATS_GLUE_COMPANION_H
#define ROMAW_CARBON_ATS_GLUE_COMPANION_H

static int ats_glue_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                        ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSGlue", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x2f64 && reference->toc &&
        reference->toc_offset == 0xec && reference->toc_size == 0x67c)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int ats_glue_carbon_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                     ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSGlue.CL", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3424 && reference->toc &&
        reference->toc_offset == 0x100 && reference->toc_size == 0x688)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int ats_glue_write_byte(uint32 address, Byte value)
{
    Byte* data = ROMlib_carbon_guest_memory(address, 1, 1);
    if (!data)
        return 0;
    *data = value;
    return 1;
}

static int ats_glue_free(const ROMlib_carbon_reference* reference, uint32 address)
{
    const uint32 free_offset = reference->code_size == 0x3424 ? 0x3008 : 0x2b90;
    return !address || cfp_private(reference, free_offset, &address, 1, NULL);
}

static int ats_glue_invalidate_attributes(const ROMlib_carbon_reference* reference, uint32 style)
{
    const uint32 field = style + (reference->code_size == 0x3424 ? 0x98 : 0x94);
    uint32 attributes;
    return cfp_get(field, &attributes) &&
           (!attributes || (ats_glue_free(reference, attributes) && cfp_write(field, 0)));
}

#define ATS_GLUE_STYLE_SETTER(name, offset, field)                                                            \
    static int carbon_ats_glue_##name(ROMlib_carbon_ppc_frame* call)                                          \
    {                                                                                                         \
        ROMlib_carbon_reference reference;                                                                    \
        const int disposition = ats_glue_companion_reference(#name, offset, call, &reference);                \
        if (disposition != 1)                                                                                 \
            return disposition == 2;                                                                          \
        const uint32 style = call->words[0];                                                                  \
        return cfp_write(style + field, call->words[1]) && ats_glue_invalidate_attributes(&reference, style); \
    }

ATS_GLUE_STYLE_SETTER(SetCharEncodingIndex__8ATSStyleFUl, 0x1900, 0x4a)
ATS_GLUE_STYLE_SETTER(SetPointSize__8ATSStyleFl, 0x19e0, 0x8)
ATS_GLUE_STYLE_SETTER(SetRunControls__8ATSStyleFUl, 0x1d44, 0x64)
ATS_GLUE_STYLE_SETTER(SetHangingInhibit__8ATSStyleFl, 0x1dac, 0x84)
ATS_GLUE_STYLE_SETTER(SetKerningInhibit__8ATSStyleFl, 0x1e14, 0x7c)
ATS_GLUE_STYLE_SETTER(SetBeforeWithStreamShift__8ATSStyleFl, 0x1e7c, 0x68)
ATS_GLUE_STYLE_SETTER(SetAfterWithStreamShift__8ATSStyleFl, 0x1ee4, 0x6c)
ATS_GLUE_STYLE_SETTER(SetCrossStreamShift__8ATSStyleFl, 0x1f4c, 0x70)
ATS_GLUE_STYLE_SETTER(SetTrack__8ATSStyleFl, 0x1fb4, 0x78)
ATS_GLUE_STYLE_SETTER(SetBaselineClass__8ATSStyleFUl, 0x201c, 0x80)
ATS_GLUE_STYLE_SETTER(SetDecompositionAdjustment__8ATSStyleFl, 0x21dc, 0x88)

#undef ATS_GLUE_STYLE_SETTER

static int carbon_ats_glue_InvalidateAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("InvalidateAttributes__8ATSStyleFv", 0xd24, call, &reference);
    return disposition == 1 ? ats_glue_invalidate_attributes(&reference, call->words[0]) : disposition == 2;
}

static int carbon_ats_glue_DetachAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("DetachAttributes__8ATSStyleFv", 0x14c8, call, &reference);
    return disposition == 1 ? cfp_write(call->words[0] + 0x94, 0) : disposition == 2;
}

static int carbon_ats_glue_TransferAttributes__8ATSStyleFP8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_companion_reference("TransferAttributes__8ATSStyleFP8ATSStyle", 0x145c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0], source = call->words[1];
    if (destination == source)
        return 1;
    uint32 attributes;
    if (!cfp_get(source + 0x94, &attributes))
        return 0;
    return !attributes || (ats_glue_invalidate_attributes(&reference, destination) &&
                           cfp_write(destination + 0x94, attributes) && cfp_write(source + 0x94, 0));
}

static int ats_glue_get_style_field(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, unsigned field)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference(name, offset, call, &reference);
    return disposition == 1 ? cfp_get(call->words[0] + field, &call->words[0]) : disposition == 2;
}

static int carbon_ats_glue_GetCharEncodingIndex__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_get_style_field(call, "GetCharEncodingIndex__8ATSStyleFv", 0x1968, 0x4a);
}

static int carbon_ats_glue_GetFont__8ATSStyleCFv(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_get_style_field(call, "GetFont__8ATSStyleCFv", 0x2460, 0x40);
}

static int carbon_ats_glue_SetEncoding__8ATSStyleFUlUlUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetEncoding__8ATSStyleFUlUlUl", 0x1890, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return cfp_write(style + 0x4e, call->words[1]) && cfp_write(style + 0x52, call->words[2]) &&
           cfp_write(style + 0x56, call->words[3]) && ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_SetScaler__8ATSStyleFUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetScaler__8ATSStyleFUl", 0x1970, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return cfp_write(style + 0x44, call->words[1]) && ats_glue_write_byte(style + 0x48, 1) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_SetQDStyle__8ATSStyleFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetQDStyle__8ATSStyleFUc", 0x20fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return ats_glue_write_byte(style + 0x60, (Byte)call->words[1]) && ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_SetAGColor__8ATSStyleFP8RGBColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetAGColor__8ATSStyleFP8RGBColor", 0x2084, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const RGBColor* color = ROMlib_carbon_guest_memory(call->words[1], sizeof(RGBColor), 0);
    RGBColor* output = ROMlib_carbon_guest_memory(style + 0x5a, sizeof(RGBColor), 1);
    if (!color || !output)
        return 0;
    memmove(output, color, sizeof(*output));
    return ats_glue_invalidate_attributes(&reference, style);
}

static int ats_glue_style_flags(uint32 address, uint32 mask, bool set)
{
    uint32 flags;
    return cfp_get(address, &flags) && cfp_write(address, set ? flags | mask : flags & ~mask);
}

static int carbon_ats_glue_SetApplyHints__8ATSStyleFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetApplyHints__8ATSStyleFUc", 0x1a48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return ats_glue_style_flags(style + 4, 1, (Byte)call->words[1] != 0) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_SetVerticalOrientation__8ATSStyleFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_companion_reference("SetVerticalOrientation__8ATSStyleFUc", 0x1ab4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const bool vertical = (Byte)call->words[1] != 0;
    return ats_glue_style_flags(style + 4, 8, vertical) && ats_glue_style_flags(style + 0x64, 0x01000000, vertical) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_SetImposedWidth__8ATSStyleFl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetImposedWidth__8ATSStyleFl", 0x2164, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], width = call->words[1];
    const bool imposed = (int32_t)width != -1;
    return cfp_write(style + 0x74, imposed ? width : 0) && ats_glue_style_flags(style + 0x64, 0x20000000, imposed) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int ats_glue_copy(uint32 destination, uint32 source, size_t size)
{
    const void* input = ROMlib_carbon_guest_memory(source, size, 0);
    void* output = ROMlib_carbon_guest_memory(destination, size, 1);
    if (!input || !output)
        return 0;
    memmove(output, input, size);
    return 1;
}

static int ats_glue_allocate(const ROMlib_carbon_reference* reference, uint32 size, bool clear, uint32* result)
{
    const bool carbon = reference->code_size == 0x3424;
    uint32 zone;
    if (!cfp_get(US_TO_SYN68K(reference->toc) + (carbon ? 0x66c : 0x660), &zone))
        return 0;
    const uint32 arguments[] = {zone, size, clear};
    return cfp_private(reference, carbon ? 0x30e0 : 0x2c68, arguments, NELEM(arguments), result);
}

static int ats_glue_array_count(uint32 address, bool short_count, uint32* count)
{
    if (!short_count)
        return cfp_get(address, count);
    uint16 value;
    if (!toolbox_utils_read_half(address, &value))
        return 0;
    *count = value;
    return 1;
}

static int ats_glue_store_array_count(uint32 address, bool short_count, uint32 count)
{
    return short_count ? toolbox_utils_write_half(address, count) : cfp_write(address, count);
}

static int ats_glue_set_array_fields(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                     unsigned count_field, unsigned pointer_field, uint32 element_size,
                                     bool short_count)
{
    const uint32 style = call->words[0], source = call->words[2];
    const uint32 count = !source ? 0 : short_count ? (uint16)call->words[1] : call->words[1];
    uint32 previous, previous_count;
    if (!cfp_get(style + pointer_field, &previous) ||
        !ats_glue_array_count(style + count_field, short_count, &previous_count) || count > INT32_MAX / element_size)
        return 0;

    const uint32 size = count * element_size;
    uint32 array = count ? previous : 0;
    if (count && (!previous || previous_count != count)) {
        if (!ats_glue_allocate(reference, size, false, &array))
            return 0;
    }
    if (array && !ats_glue_copy(array, source, size)) {
        if (array != previous)
            ats_glue_free(reference, array);
        return 0;
    }
    if (previous != array && !ats_glue_free(reference, previous)) {
        ats_glue_free(reference, array);
        return 0;
    }
    return cfp_write(style + pointer_field, array) &&
           ats_glue_store_array_count(style + count_field, short_count, array ? count : 0) &&
           ats_glue_invalidate_attributes(reference, style);
}

static int ats_glue_set_array(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, unsigned count_field,
                              unsigned pointer_field, uint32 element_size, bool short_count)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_array_fields(call, &reference, count_field, pointer_field, element_size, short_count);
}

static int ats_glue_get_array_fields(ROMlib_carbon_ppc_frame* call, unsigned count_field, unsigned pointer_field,
                                     bool short_count)
{
    const uint32 style = call->words[0], count_out = call->words[1], array_out = call->words[2];
    uint32 count, array;
    if (!ats_glue_array_count(style + count_field, short_count, &count) || !cfp_get(style + pointer_field, &array))
        return 0;
    return (!array_out || cfp_write(array_out, array)) &&
           (!count_out || ats_glue_store_array_count(count_out, short_count, count));
}

static int ats_glue_get_array(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, unsigned count_field,
                              unsigned pointer_field, bool short_count)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_get_array_fields(call, count_field, pointer_field, short_count);
}
static int carbon_ats_glue_SetVariation__8ATSStyleFUlP13FontVariation(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_set_array(call, "SetVariation__8ATSStyleFUlP13FontVariation", 0x1b34, 0xa4, 0xa8, 8, false);
}

static int carbon_ats_glue_GetVariation__8ATSStyleCFRUlRP13FontVariation(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_get_array(call, "GetVariation__8ATSStyleCFRUlRP13FontVariation", 0x1c28, 0xa4, 0xa8, false);
}

static int carbon_ats_glue_SetRunFeatures__8ATSStyleFUlP18sfntFontRunFeature(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_set_array(call, "SetRunFeatures__8ATSStyleFUlP18sfntFontRunFeature", 0x1c3c, 0x9c, 0xa0, 4, false);
}

static int carbon_ats_glue_GetRunFeatures__8ATSStyleCFRUlRP18sfntFontRunFeature(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_get_array(call, "GetRunFeatures__8ATSStyleCFRUlRP18sfntFontRunFeature", 0x1d30, 0x9c, 0xa0, false);
}

static int
carbon_ats_glue_SetGlyphJustOverrides__8ATSStyleFUsP30ATSJustGlyphWidthDeltaOverride(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_set_array(call, "SetGlyphJustOverrides__8ATSStyleFUsP30ATSJustGlyphWidthDeltaOverride", 0x2244,
                              0x62, 0x8c, 0x16, true);
}

static int
carbon_ats_glue_GetGlyphJustOverrides__8ATSStyleCFPUsPP30ATSJustGlyphWidthDeltaOverride(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_get_array(call, "GetGlyphJustOverrides__8ATSStyleCFPUsPP30ATSJustGlyphWidthDeltaOverride", 0x2334,
                              0x62, 0x8c, true);
}

static int ats_glue_set_priority_overrides(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                           unsigned field)
{
    const uint32 style = call->words[0], input = call->words[1];
    uint32 existing;
    if (!cfp_get(style + field, &existing))
        return 0;
    if (!input) {
        if (!ats_glue_free(reference, existing) || !cfp_write(style + field, 0))
            return 0;
    }
    else {
        uint32 output = existing;
        if (!output && !ats_glue_allocate(reference, 0x50, true, &output))
            return 0;
        if (output && !ats_glue_copy(output, input, 0x50)) {
            if (!existing)
                ats_glue_free(reference, output);
            return 0;
        }
        if (!cfp_write(style + field, output))
            return 0;
    }
    return ats_glue_invalidate_attributes(reference, style);
}

static int
carbon_ats_glue_SetPriorityJustOverrides__8ATSStyleFP30ATSJustWidthDeltaEntryOverride(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference(
        "SetPriorityJustOverrides__8ATSStyleFP30ATSJustWidthDeltaEntryOverride", 0x2358, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_priority_overrides(&reference, call, 0x90);
}

static int
carbon_ats_glue_GetPriorityJustOverrides__8ATSStyleCFPP30ATSJustWidthDeltaEntryOverride(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference(
        "GetPriorityJustOverrides__8ATSStyleCFPP30ATSJustWidthDeltaEntryOverride", 0x244c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 overrides;
    return !call->words[1] || (cfp_get(call->words[0] + 0x90, &overrides) && cfp_write(call->words[1], overrides));
}

static int ats_glue_virtual(const ROMlib_carbon_ppc_frame* caller, unsigned slot, const uint32* arguments,
                            unsigned count, uint32* result)
{
    uint32 vtable, vector;
    if (!cfp_get(arguments[0], &vtable) || !vtable || !cfp_get(vtable + slot, &vector) || !vector)
        return 0;
    ROMlib_carbon_ppc_frame callback_frame = *caller;
    memcpy(callback_frame.words, arguments, count * sizeof(*arguments));
    if (!ROMlib_carbon_invoke_transition_vector(vector, &callback_frame))
        return 0;
    if (result)
        *result = callback_frame.words[0];
    return 1;
}

static int ats_glue_set_font_by_name(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call);

static int ats_glue_default_font_by_name(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0];
    const uint32 args[] = {style, US_TO_SYN68K(reference->toc) + 0x3dc, 1};
    uint32 vtable, vector;
    if (!cfp_get(style, &vtable) || !vtable || !cfp_get(vtable + 0x28, &vector))
        return 0;
    if (!cfp_is_original_callback(reference, vector, 0x74, 0xb54))
        return ats_glue_virtual(call, 0x28, args, NELEM(args), NULL);
    ROMlib_carbon_ppc_frame named = *call;
    memcpy(named.words, args, sizeof(args));
    return ats_glue_set_font_by_name(reference, &named);
}

static int ats_glue_default_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0], toc = US_TO_SYN68K(reference->toc);
    uint32 vtable, vector;
    if (!cfp_get(style, &vtable) || !vtable || !cfp_get(vtable + 0x18, &vector))
        return 0;
    if (!cfp_is_original_callback(reference, vector, 0x54, 0x1574))
        return ats_glue_virtual(call, 0x18, &style, 1, NULL);
    uint32 initialized;
    Byte cached;
    if (!cfp_get(toc - 0x2c, &initialized) || !toolbox_utils_read_byte(initialized, &cached))
        return 0;
    uint32 set_font[] = {style, 0};
    if (cached) {
        if (!cfp_get(toc + 0x2ac, &set_font[1]) || !ats_glue_virtual(call, 0x24, set_font, NELEM(set_font), NULL))
            return 0;
    }
    else {
        uint16 family;
        uint32 matches, font;
        if (!toolbox_utils_read_half(0x984, &family))
            return 0;
        const uint32 find[] = {(int16)family, 0, US_TO_SYN68K(&matches)};
        if (!cfp_private(reference, 0x2e00, find, NELEM(find), &font))
            return 0;
        uint32 status = 1;
        if (font) {
            const int ok = cfp_private(reference, 0x2d70, &font, 1, &set_font[1]);
            if (!cfp_private(reference, 0x2bf0, &font, 1, NULL) || !ok ||
                !ats_glue_virtual(call, 0x24, set_font, NELEM(set_font), &status))
                return 0;
        }
        // The saved name lookup uses an unsigned decrement even when the font list is empty.
        uint32 default_font;
        if ((status && !ats_glue_default_font_by_name(reference, call)) || !cfp_get(style + 0x40, &default_font) ||
            !ats_glue_write_byte(initialized, 1) || !cfp_write(toc + 0x2ac, default_font))
            return 0;
    }
    const uint32 encoding[] = {style, 1, 0, UINT32_MAX};
    return cfp_write(style + 0x4a, 0) && ats_glue_virtual(call, 0x4c, encoding, NELEM(encoding), NULL);
}

static int ats_glue_identity_matrix(const ROMlib_carbon_reference* reference, uint32* matrix)
{
    const uint32 offset = reference->code_size == 0x3424 ? 0xf8 : 0xe8;
    return cfp_get(US_TO_SYN68K(reference->toc) - offset, matrix) && *matrix;
}

static int ats_glue_init_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0];
    uint16 system_font_size;
    uint32 matrix;
    if (!toolbox_utils_read_half(0xba8, &system_font_size) || !ats_glue_identity_matrix(reference, &matrix) ||
        !ats_glue_copy(style + 0xc, matrix, 0x24))
        return 0;

    const struct {
        uint16 offset;
        uint32 value;
    } fields[] = {
        {4, 1},           {8, (uint32)system_font_size << 16},
        {0x30, 0x480000}, {0x34, 0x480000},
        {0x38, 0x10000},  {0x3c, 0x10000},
        {0x40, 0},        {0x44, 0},
        {0x64, 0},        {0x68, 0},
        {0x6c, 0},        {0x70, 0},
        {0x74, 0},        {0x78, 0x80000000},
        {0x7c, 0},        {0x80, 0},
        {0x84, 0},        {0x88, 0},
        {0x8c, 0},        {0x90, 0},
        {0x94, 0},        {0x98, 0},
        {0x9c, 0},        {0xa0, 0},
        {0xa4, 0},        {0xa8, 0},
    };

    for (unsigned index = 0; index < NELEM(fields); ++index)
        if (!cfp_write(style + fields[index].offset, fields[index].value))
            return 0;
    if (!ats_glue_write_byte(style + 0x48, 0) || !cfp_clear(style + 0x5a, 7) ||
        !toolbox_utils_write_half(style + 0x62, 0))
        return 0;
    return ats_glue_default_style(reference, call);
}

static int carbon_ats_glue_InitStyleObject__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("InitStyleObject__8ATSStyleFv", 0xa18, call, &reference);
    return disposition == 1 ? ats_glue_init_style(&reference, call) : disposition == 2;
}

static int ats_glue_style_ctor(ROMlib_carbon_ppc_frame* call, bool named)
{
    ROMlib_carbon_reference reference;
    const char* name = named ? "__ct__8ATSStyleFPcUl" : "__ct__8ATSStyleFv";
    const int disposition = ats_glue_companion_reference(name, named ? 0xc34 : 0xb18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], vtable = US_TO_SYN68K(reference.toc) + 0x2b8;
    if (!cfp_write(style, vtable) || !ats_glue_init_style(&reference, call))
        return 0;
    ROMlib_carbon_ppc_frame font = *call;
    return !named || ats_glue_set_font_by_name(&reference, &font);
}

static int carbon_ats_glue___ct__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_style_ctor(call, false);
}

static int carbon_ats_glue___ct__8ATSStyleFPcUl(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_style_ctor(call, true);
}

static int ats_glue_style_clean(ROMlib_carbon_ppc_frame* call, bool destroy)
{
    ROMlib_carbon_reference reference;
    const char* name = destroy ? "__dt__8ATSStyleFv" : "CleanStyleObject__8ATSStyleFv";
    const int disposition = ats_glue_companion_reference(name, destroy ? 0xc98 : 0x14d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const uint16 fields[] = {0x94, 0xa8, 0xa0, 0x8c, 0x90};
    for (unsigned index = 0; index < NELEM(fields); ++index) {
        uint32 storage;
        if (!cfp_get(style + fields[index], &storage) || !ats_glue_free(&reference, storage) ||
            !cfp_write(style + fields[index], 0))
            return 0;
    }
    return destroy || ats_glue_virtual(call, 0x14, &style, 1, NULL);
}

static int carbon_ats_glue___dt__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_style_clean(call, true);
}

static int carbon_ats_glue_CleanStyleObject__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_style_clean(call, false);
}

static int carbon_ats_glue___ct__11ATSTransferFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("__ct__11ATSTransferFv", 0x2468, call, &reference);
    return disposition == 1 ? ats_glue_write_byte(call->words[0], 0) : disposition == 2;
}

static int carbon_ats_glue_SetAntiAliased__11ATSTransferFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetAntiAliased__11ATSTransferFUc", 0x2478, call, &reference);
    return disposition == 1 ? ats_glue_write_byte(call->words[0], (Byte)call->words[1]) : disposition == 2;
}

static int carbon_ats_glue_GetAntiAliased__11ATSTransferFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("GetAntiAliased__11ATSTransferFv", 0x2480, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte antialiased;
    if (!toolbox_utils_read_byte(call->words[0], &antialiased))
        return 0;
    call->words[0] = antialiased;
    return 1;
}

static int carbon_ats_glue___ct__9ATSLayoutFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("__ct__9ATSLayoutFv", 0x2488, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 matrix;
    return ats_glue_identity_matrix(&reference, &matrix) && cfp_clear(layout, 8) &&
           ats_glue_copy(layout + 8, matrix, 0x24) && cfp_clear(layout + 0x2c, 0x98);
}

static int carbon_ats_glue_SetLineMatrix__9ATSLayoutFP10Mapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_companion_reference("SetLineMatrix__9ATSLayoutFP10Mapping3x3", 0x2508, call, &reference);
    return disposition == 1 ? ats_glue_copy(call->words[0] + 8, call->words[1], 0x24) : disposition == 2;
}

static int ats_glue_compute_qd_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const bool carbon = reference->code_size == 0x3424;
    const uint32 style = call->words[0], strike = call->words[1];
    Byte flags;
    if (!toolbox_utils_read_byte(style + (carbon ? 0x65 : 0x60), &flags) || !ats_glue_copy(strike, style + 4, 0x3c))
        return 0;
    if (!(flags & 2))
        return 1;

    uint32 identity;
    _Alignas(16) uint32 matrix[9];
    const uint32 guest_matrix = US_TO_SYN68K(matrix);
    if (!ats_glue_identity_matrix(reference, &identity) || !ats_glue_copy(guest_matrix, identity, sizeof matrix))
        return 0;
    matrix[3] = CLC(0x4000);
    const uint32 arguments[] = {strike + 8, guest_matrix};
    return cfp_private(reference, carbon ? 0x3218 : 0x2db8, arguments, NELEM(arguments), NULL);
}

static int carbon_ats_glue_ComputeQDStyle__8ATSStyleFP15StrikeTransform(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_companion_reference("ComputeQDStyle__8ATSStyleFP15StrikeTransform", 0x169c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_compute_qd_style(&reference, call);
}

static int ats_glue_cl_compute_attributes(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* caller,
                                          uint32 style);

static int ats_glue_attributes(const ROMlib_carbon_reference* reference, uint32 style, uint32* attributes)
{
    const bool carbon = reference->code_size == 0x3424;
    const uint32 field = style + (carbon ? 0x98 : 0x94);
    if (!cfp_get(field, attributes))
        return 0;
    if (*attributes)
        return 1;
    if (carbon) {
        ROMlib_carbon_ppc_frame frame_args = {0};
        frame_args.words[0] = style;
        return ats_glue_cl_compute_attributes(reference, &frame_args, style) && cfp_get(field, attributes);
    }
    return cfp_private(reference, 0xf4c, &style, 1, NULL) && cfp_get(field, attributes);
}

static int carbon_ats_glue_GetAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("GetAttributes__8ATSStyleFv", 0x1720, call, &reference);
    return disposition == 1 ? ats_glue_attributes(&reference, call->words[0], &call->words[0]) : disposition == 2;
}

static int carbon_ats_glue_GetStrikeDescription__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("GetStrikeDescription__8ATSStyleFv", 0x1774, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 attributes;
    if (!ats_glue_virtual(call, 0xfc, call->words, 1, &attributes))
        return 0;
    const uint32 arguments[] = {attributes, TICK("strk"), 0};
    return cfp_private(&reference, 0x2da0, arguments, NELEM(arguments), &call->words[0]);
}

static int ats_glue_set_font_by_name(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0], name = call->words[1], name_kind = call->words[2];
    const bool carbon = reference->code_size == 0x3424;
    const uint32 count_offset = carbon ? 0x3188 : 0x2d10;
    const uint32 font_offset = carbon ? 0x31a0 : 0x2d28;
    const uint32 length_offset = carbon ? 0x31b8 : 0x2d40;
    const uint32 match_offset = carbon ? 0x31d0 : 0x2d58;
    const uint32 id_offset = carbon ? 0x31e8 : 0x2d70;
    const uint32 unlock_offset = carbon ? 0x3068 : 0x2bf0;
    uint32 count, length;
    if (!cfp_private(reference, count_offset, NULL, 0, &count) ||
        !cfp_private(reference, length_offset, &name, 1, &length))
        return 0;
    uint32 font_id = 0;
    for (uint32 index = 1; index && index <= count; ++index) {
        uint32 object;
        if (!cfp_private(reference, font_offset, &index, 1, &object))
            return 0;
        if (!object)
            continue;
        const uint32 args[] = {object, name_kind, carbon ? UINT32_MAX : 1, carbon ? UINT32_MAX : 0, UINT32_MAX,
                               length, name};
        uint32 match;
        const bool found = cfp_private(reference, match_offset, args, NELEM(args), &match);
        const bool identified = found && (!match || cfp_private(reference, id_offset, &object, 1, &font_id));
        if (!cfp_private(reference, unlock_offset, &object, 1, NULL) || !identified)
            return 0;
        if (match)
            break;
    }
    const uint32 args[] = {style, font_id};
    return ats_glue_virtual(call, 0x24, args, NELEM(args), &call->words[0]);
}

static int carbon_ats_glue_SetFont__8ATSStyleFPcUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetFont__8ATSStyleFPcUl", 0xb54, call, &reference);
    return disposition == 1 ? ats_glue_set_font_by_name(&reference, call) : disposition == 2;
}

static int carbon_ats_glue_SetFont__8ATSStyleFUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("SetFont__8ATSStyleFUl", 0x17b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], font = call->words[1];
    uint32 old_font;
    if (!cfp_get(style + 0x40, &old_font))
        return 0;
    call->words[0] = 0;
    if (!font || font == old_font)
        return 1;
    uint32 object;
    if (!cfp_private(&reference, 0x2ba8, &font, 1, &object))
        return 0;
    if (!object)
        return 1;

    Byte explicit_scaler;
    bool success = toolbox_utils_read_byte(style + 0x48, &explicit_scaler);
    uint32 scaler_status = 0;
    if (success && !explicit_scaler) {
        uint32 format;
        success = cfp_private(&reference, 0x2bc0, &object, 1, &format);
        if (success) {
            const uint32 args[] = {format, style + 0x44};
            success = cfp_private(&reference, 0x2bd8, args, NELEM(args), &scaler_status);
        }
    }
    if (success && scaler_status != 2) {
        uint32 variations;
        success = cfp_private(&reference, 0x2d88, &object, 1, &variations) && cfp_write(style + 0x98, variations) &&
                  cfp_write(style + 0x40, font) && ats_glue_invalidate_attributes(&reference, style);
    }
    call->words[0] = scaler_status == 2 ? 2 : 0;
    return cfp_private(&reference, 0x2bf0, &object, 1, NULL) && success;
}

static int carbon_ats_glue_InitializeFont__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("InitializeFont__8ATSStyleFv", 0x1574, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 default_id = toc + 0x2ac;
    uint32 initialized, font;
    Byte initialized_byte;
    if (!cfp_get(toc - 0x2c, &initialized) || !toolbox_utils_read_byte(initialized, &initialized_byte))
        return 0;
    if (!initialized_byte) {
        _Alignas(4) uint32 font_style = 0;
        uint16 system_font;
        if (!toolbox_utils_read_half(0x984, &system_font))
            return 0;
        const uint32 request[] = {(int32_t)(int16_t)system_font, 0, US_TO_SYN68K(&font_style)};
        uint32 object, status = 0;
        if (!cfp_private(&reference, 0x2e00, request, NELEM(request), &object))
            return 0;
        if (object) {
            const bool success = cfp_private(&reference, 0x2d70, &object, 1, &font);
            if (!cfp_private(&reference, 0x2bf0, &object, 1, NULL) || !success)
                return 0;
            const uint32 args[] = {style, font};
            if (!ats_glue_virtual(call, 0x24, args, NELEM(args), &status))
                return 0;
        }
        if (!object || status) {
            const uint32 args[] = {style, toc + 0x3dc, 1};
            if (!ats_glue_virtual(call, 0x28, args, NELEM(args), NULL))
                return 0;
        }
        if (!cfp_get(style + 0x40, &font) || !ats_glue_write_byte(initialized, 1) || !cfp_write(default_id, font))
            return 0;
    }
    else {
        if (!cfp_get(default_id, &font))
            return 0;
        const uint32 args[] = {style, font};
        if (!ats_glue_virtual(call, 0x24, args, NELEM(args), NULL))
            return 0;
    }
    const uint32 encoding[] = {style, 1, 0, UINT32_MAX};
    return cfp_write(style + 0x4a, 0) && ats_glue_virtual(call, 0x4c, encoding, NELEM(encoding), NULL);
}

static int carbon_ats_glue___as__8ATSStyleFRC8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("__as__8ATSStyleFRC8ATSStyle", 0xd88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0], source = call->words[1];
    if (destination == source)
        return 1;
    if (!ats_glue_virtual(call, 0x10, &destination, 1, NULL))
        return 0;

    const struct {
        uint16 offset;
        uint16 size;
    } fields[] = {
        {4, 0x45},
        {0x4a, 0x17},
        {0x62, 0x2a},
        {0x98, 4},
    };

    for (unsigned index = 0; index < NELEM(fields); ++index)
        if (!ats_glue_copy(destination + fields[index].offset, source + fields[index].offset, fields[index].size))
            return 0;

    const struct {
        uint16 slot;
        uint16 count_field;
        uint16 pointer_field;
        bool short_count;
    } arrays[] = {
        {0x40, 0xa4, 0xa8, false},
        {0x48, 0x9c, 0xa0, false},
        {0x58, 0x62, 0x8c, true},
    };

    for (unsigned index = 0; index < NELEM(arrays); ++index) {
        uint32 args[] = {destination, 0, 0};
        if (!ats_glue_array_count(source + arrays[index].count_field, arrays[index].short_count, &args[1]) ||
            !cfp_get(source + arrays[index].pointer_field, &args[2]) ||
            !ats_glue_virtual(call, arrays[index].slot, args, NELEM(args), NULL))
            return 0;
    }
    uint32 priority[] = {destination, 0};
    return cfp_get(source + 0x90, &priority[1]) && ats_glue_virtual(call, 0x5c, priority, NELEM(priority), NULL) &&
           ats_glue_invalidate_attributes(&reference, destination);
}

static int carbon_ats_glue___ne__8ATSStyleFR8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("__ne__8ATSStyleFR8ATSStyle", 0x13a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 left, right;
    if (!ats_glue_attributes(&reference, call->words[0], &left) ||
        !ats_glue_attributes(&reference, call->words[1], &right))
        return 0;
    uint32 left_checksum = 0, right_checksum = 0;
    if (left && right &&
        (!cfp_private(&reference, 0x2e18, &left, 1, &left_checksum) ||
         !cfp_private(&reference, 0x2e18, &right, 1, &right_checksum)))
        return 0;
    call->words[0] = !left || !right || left_checksum != right_checksum;
    return 1;
}

static int carbon_ats_glue___eq__8ATSStyleFR8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("__eq__8ATSStyleFR8ATSStyle", 0xf18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 unequal;
    if (!ats_glue_virtual(call, 0xc, call->words, 2, &unequal))
        return 0;
    call->words[0] = unequal == 0;
    return 1;
}

static int carbon_ats_glue_ATSInitialize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("ATSInitialize", 0x83c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[0];
    if (zone && !cfp_write(US_TO_SYN68K(reference.toc) + 0x660, zone))
        return 0;
    call->words[0] = zone ? 0 : 5;
    return 1;
}

static int carbon_ats_glue_ATSDisposeStrikeDescription(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_companion_reference("ATSDisposeStrikeDescription", 0x818, call, &reference);
    return disposition == 1 ? ats_glue_free(&reference, call->words[0]) : disposition == 2;
}

/* These selectors share ATSGlue operations, but Carbon's style records and
 * runtime imports have different offsets from the Classic fragment. */
#define ATS_GLUE_CL_STYLE_FIELD(name, offset, field, operation)                             \
    static int carbon_ats_glue_cl_##name(ROMlib_carbon_ppc_frame* call)                     \
    {                                                                                       \
        ROMlib_carbon_reference reference;                                                  \
        const int disposition = ats_glue_carbon_reference(#name, offset, call, &reference); \
        if (disposition != 1)                                                               \
            return disposition == 2;                                                        \
        return operation;                                                                   \
    }
#define ATS_GLUE_CL_SET(name, offset, field)                                     \
    ATS_GLUE_CL_STYLE_FIELD(name, offset, field,                                 \
                            cfp_write(call->words[0] + field, call->words[1]) && \
                                ats_glue_invalidate_attributes(&reference, call->words[0]))
#define ATS_GLUE_CL_GET(name, offset, field) \
    ATS_GLUE_CL_STYLE_FIELD(name, offset, field, cfp_get(call->words[0] + field, &call->words[0]))

ATS_GLUE_CL_SET(SetCharEncodingIndex__8ATSStyleFUl, 0x1d5c, 0x4e)
ATS_GLUE_CL_SET(SetPointSize__8ATSStyleFl, 0x1e3c, 0x8)
ATS_GLUE_CL_SET(SetRunControls__8ATSStyleFUl, 0x21b0, 0x68)
ATS_GLUE_CL_SET(SetHangingInhibit__8ATSStyleFl, 0x2218, 0x88)
ATS_GLUE_CL_SET(SetKerningInhibit__8ATSStyleFl, 0x2280, 0x80)
ATS_GLUE_CL_SET(SetBeforeWithStreamShift__8ATSStyleFl, 0x22e8, 0x6c)
ATS_GLUE_CL_SET(SetAfterWithStreamShift__8ATSStyleFl, 0x2350, 0x70)
ATS_GLUE_CL_SET(SetCrossStreamShift__8ATSStyleFl, 0x23b8, 0x74)
ATS_GLUE_CL_SET(SetTrack__8ATSStyleFl, 0x2420, 0x7c)
ATS_GLUE_CL_SET(SetBaselineClass__8ATSStyleFUl, 0x2488, 0x84)
ATS_GLUE_CL_SET(SetDecompositionAdjustment__8ATSStyleFl, 0x2648, 0x8c)
ATS_GLUE_CL_GET(GetCharEncodingIndex__8ATSStyleFv, 0x1dc4, 0x4e)
ATS_GLUE_CL_GET(GetFont__8ATSStyleCFv, 0x28cc, 0x40)

#undef ATS_GLUE_CL_GET
#undef ATS_GLUE_CL_SET
#undef ATS_GLUE_CL_STYLE_FIELD

static int carbon_ats_glue_cl_SetVariation__8ATSStyleFUlPC13FontVariation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("SetVariation__8ATSStyleFUlPC13FontVariation", 0x1fa0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_array_fields(call, &reference, 0xac, 0xb0, 8, false);
}

static int carbon_ats_glue_cl_GetVariation__8ATSStyleCFRUlRP13FontVariation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("GetVariation__8ATSStyleCFRUlRP13FontVariation", 0x2094, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_get_array_fields(call, 0xac, 0xb0, false);
}

static int carbon_ats_glue_cl_SetRunFeatures__8ATSStyleFUlPC18sfntFontRunFeature(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("SetRunFeatures__8ATSStyleFUlPC18sfntFontRunFeature", 0x20a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_array_fields(call, &reference, 0xa4, 0xa8, 4, false);
}

static int carbon_ats_glue_cl_GetRunFeatures__8ATSStyleCFRUlRP18sfntFontRunFeature(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("GetRunFeatures__8ATSStyleCFRUlRP18sfntFontRunFeature", 0x219c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_get_array_fields(call, 0xa4, 0xa8, false);
}

static int
carbon_ats_glue_cl_SetGlyphJustOverrides__8ATSStyleFUsPC30ATSJustGlyphWidthDeltaOverride(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference(
        "SetGlyphJustOverrides__8ATSStyleFUsPC30ATSJustGlyphWidthDeltaOverride", 0x26b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_array_fields(call, &reference, 0x66, 0x90, 0x16, true);
}

static int carbon_ats_glue_cl_GetGlyphJustOverrides__8ATSStyleCFPUsPP30ATSJustGlyphWidthDeltaOverride(
    ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference(
        "GetGlyphJustOverrides__8ATSStyleCFPUsPP30ATSJustGlyphWidthDeltaOverride", 0x27a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_get_array_fields(call, 0x66, 0x90, true);
}

static int carbon_ats_glue_cl_SetEncoding__8ATSStyleFUlUlUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetEncoding__8ATSStyleFUlUlUl", 0x1cec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return cfp_write(style + 0x52, call->words[1]) && cfp_write(style + 0x56, call->words[2]) &&
           cfp_write(style + 0x5a, call->words[3]) && ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_SetScaler__8ATSStyleFUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetScaler__8ATSStyleFUl", 0x1dcc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return cfp_write(style + 0x48, call->words[1]) && ats_glue_write_byte(style + 0x4c, 1) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_SetStyleTransformOptions__8ATSStyleFUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("SetStyleTransformOptions__8ATSStyleFUl", 0x1ea4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    uint32 flags;
    if (!cfp_get(style + 4, &flags))
        return 0;
    const uint32 updated = (flags & ~1U) | (call->words[1] & 1U);
    return updated == flags || (cfp_write(style + 4, updated) && ats_glue_invalidate_attributes(&reference, style));
}

static int carbon_ats_glue_cl_SetVerticalOrientation__8ATSStyleFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetVerticalOrientation__8ATSStyleFUc", 0x1f20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const bool vertical = (Byte)call->words[1] != 0;
    return ats_glue_style_flags(style + 4, 8, vertical) && ats_glue_style_flags(style + 0x68, 0x01000000, vertical) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_SetAGColor__8ATSStyleFPC8RGBColor(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetAGColor__8ATSStyleFPC8RGBColor", 0x24f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return ats_glue_copy(style + 0x5e, call->words[1], sizeof(RGBColor)) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_SetQDStyle__8ATSStyleFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetQDStyle__8ATSStyleFUc", 0x2568, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    return ats_glue_write_byte(style + 0x64, (Byte)call->words[1]) && ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_SetImposedWidth__8ATSStyleFl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetImposedWidth__8ATSStyleFl", 0x25d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], width = call->words[1];
    const bool imposed = (int32_t)width != -1;
    return cfp_write(style + 0x78, imposed ? width : 0) && ats_glue_style_flags(style + 0x68, 0x20000000, imposed) &&
           ats_glue_invalidate_attributes(&reference, style);
}

static int carbon_ats_glue_cl_InvalidateAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("InvalidateAttributes__8ATSStyleFv", 0xd30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_invalidate_attributes(&reference, call->words[0]);
}

static int carbon_ats_glue_cl_DetachAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("DetachAttributes__8ATSStyleFv", 0x18bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return cfp_write(call->words[0] + 0x98, 0);
}

static int carbon_ats_glue_cl_TransferAttributes__8ATSStyleFP8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("TransferAttributes__8ATSStyleFP8ATSStyle", 0x1850, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0], source = call->words[1];
    if (destination == source)
        return 1;
    uint32 attributes;
    if (!cfp_get(source + 0x98, &attributes))
        return 0;
    return !attributes || (ats_glue_invalidate_attributes(&reference, destination) &&
                           cfp_write(destination + 0x98, attributes) && cfp_write(source + 0x98, 0));
}

static int carbon_ats_glue_cl_GetAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("GetAttributes__8ATSStyleFv", 0x1c04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_attributes(&reference, call->words[0], &call->words[0]);
}

static int carbon_ats_glue_cl_GetStrikeDescription__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("GetStrikeDescription__8ATSStyleFv", 0x1c58, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 attributes;
    if (!ats_glue_virtual(call, 0x100, call->words, 1, &attributes))
        return 0;
    const uint32 args[] = {attributes, 0x7374726b, 0};
    return cfp_private(&reference, 0x3200, args, NELEM(args), &call->words[0]);
}

static int carbon_ats_glue_cl___ct__11ATSTransferFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__ct__11ATSTransferFv", 0x28d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_write_byte(call->words[0], 0);
}

static int carbon_ats_glue_cl_SetAntiAliased__11ATSTransferFUc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetAntiAliased__11ATSTransferFUc", 0x28e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_write_byte(call->words[0], (Byte)call->words[1]);
}

static int carbon_ats_glue_cl_GetAntiAliased__11ATSTransferFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("GetAntiAliased__11ATSTransferFv", 0x28ec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* value = ROMlib_carbon_guest_memory(call->words[0], 1, 0);
    if (!value)
        return 0;
    call->words[0] = *value;
    return 1;
}

static int carbon_ats_glue_cl___ct__9ATSLayoutFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__ct__9ATSLayoutFv", 0x28f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 matrix;
    void* data = ROMlib_carbon_guest_memory(layout, 0xc4, 1);
    if (!data || !ats_glue_identity_matrix(&reference, &matrix))
        return 0;
    memset(data, 0, 0xc4);
    return ats_glue_copy(layout + 8, matrix, 0x24);
}

static int carbon_ats_glue_cl_SetLineMatrix__9ATSLayoutFP10Mapping3x3(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("SetLineMatrix__9ATSLayoutFP10Mapping3x3", 0x2974, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_copy(call->words[0] + 8, call->words[1], 0x24);
}

static int ats_glue_cl_set_font_by_id(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0], font = call->words[1];
    const uint32 bad_font = (uint32)(int32_t)-8796;
    uint32 current;
    if (!cfp_get(style + 0x40, &current))
        return 0;
    call->words[0] = bad_font;
    if (!font)
        return 1;

    uint32 object;
    if (!cfp_private(reference, 0x3020, &font, 1, &object))
        return 0;
    if (!object) {
        if (font == current && (!cfp_write(style + 0x40, 0) || !ats_glue_virtual(call, 0x18, &style, 1, NULL)))
            return 0;
        return cfp_write(style + 0x44, 0);
    }

    bool success = true;
    uint32 status = 0;
    if (font != current) {
        Byte explicit_scaler;
        success = toolbox_utils_read_byte(style + 0x4c, &explicit_scaler);
        if (success && !explicit_scaler) {
            uint32 format = 0;
            success = cfp_private(reference, 0x3038, &object, 1, &format);
            const uint32 args[] = {format, style + 0x48};
            if (success)
                success = cfp_private(reference, 0x3050, args, NELEM(args), &status);
        }
        if (success && status != 2) {
            uint32 count;
            success = cfp_private(reference, 0x3320, &object, 1, &count) && cfp_write(style + 0x9c, count) &&
                      cfp_write(style + 0x40, font) && ats_glue_invalidate_attributes(reference, style);
        }
    }
    call->words[0] = status == 2 ? (uint32)(int32_t)-8806 : 0;
    return cfp_private(reference, 0x3068, &object, 1, NULL) && success && cfp_write(style + 0x44, 0);
}

static int ats_glue_cl_set_font(const ROMlib_carbon_reference* reference, const ROMlib_carbon_ppc_frame* caller,
                                uint32 style, uint32 font, uint32* status)
{
    const uint32 args[] = {style, font};
    uint32 vtable, vector;
    if (!cfp_get(style, &vtable) || !vtable || !cfp_get(vtable + 0x24, &vector))
        return 0;
    if (!cfp_is_original_callback(reference, vector, 0x68, 0x1c98))
        return ats_glue_virtual(caller, 0x24, args, NELEM(args), status);
    ROMlib_carbon_ppc_frame font_call = *caller;
    memcpy(font_call.words, args, sizeof(args));
    if (!ats_glue_cl_set_font_by_id(reference, &font_call))
        return 0;
    *status = font_call.words[0];
    return 1;
}

static int ats_glue_cl_initialize_font(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0], toc = US_TO_SYN68K(reference->toc);
    const uint32 default_id = toc + 0x2b0;
    uint32 initialized, font, status = 1;
    Byte cached;
    if (!cfp_get(toc - 0x2c, &initialized) || !toolbox_utils_read_byte(initialized, &cached))
        return 0;
    if (cached) {
        if (!cfp_get(default_id, &font) || !ats_glue_cl_set_font(reference, call, style, font, &status))
            return 0;
        if (status) {
            if (!cfp_write(default_id, 0) || !ats_glue_write_byte(initialized, 0) ||
                !ats_glue_virtual(call, 0x18, &style, 1, NULL))
                return 0;
        }
    }
    else {
        uint32 font_family_support;
        if (!cfp_get(toc - 0xbc, &font_family_support))
            return 0;
        if (!font_family_support) {
            uint16 family;
            uint32 match = 0, object;
            if (!toolbox_utils_read_half(0x984, &family))
                return 0;
            const uint32 args[] = {(int16)family, 0, US_TO_SYN68K(&match)};
            if (!cfp_private(reference, 0x3260, args, NELEM(args), &object))
                return 0;
            if (object) {
                const bool found = cfp_private(reference, 0x31e8, &object, 1, &font);
                if (!cfp_private(reference, 0x3068, &object, 1, NULL) || !found ||
                    !ats_glue_cl_set_font(reference, call, style, font, &status))
                    return 0;
            }
        }
        else {
            for (int family = 1; family >= 0 && status; --family) {
                uint32 found = 0, instance_style = 0;
                const uint32 args[] = {family, 0, US_TO_SYN68K(&found), US_TO_SYN68K(&instance_style)};
                if (!cfp_private(reference, 0x3278, args, NELEM(args), &status))
                    return 0;
                if (!status && !ats_glue_cl_set_font(reference, call, style, CLC(found), &status))
                    return 0;
            }
        }

        if (status) {
            ROMlib_carbon_ppc_frame name_call = *call;
            name_call.words[1] = toc + 0x3e8;
            name_call.words[2] = 1;
            uint32 vtable, vector;
            if (!cfp_get(style, &vtable) || !vtable || !cfp_get(vtable + 0x28, &vector))
                return 0;
            if (cfp_is_original_callback(reference, vector, 0x70, 0xb60)) {
                if (!ats_glue_set_font_by_name(reference, &name_call))
                    return 0;
            }
            else if (!ats_glue_virtual(call, 0x28, name_call.words, 3, NULL))
                return 0;
        }
        if ((!font_family_support || !status) &&
            (!cfp_get(style + 0x40, &font) || !ats_glue_write_byte(initialized, 1) || !cfp_write(default_id, font)))
            return 0;
    }
    const uint32 encoding[] = {style, 1, 0, UINT32_MAX};
    return cfp_write(style + 0x4e, 0) && ats_glue_virtual(call, 0x4c, encoding, NELEM(encoding), NULL);
}

static int ats_glue_cl_init_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    const uint32 style = call->words[0];
    uint16 system_size;
    uint32 matrix;
    if (!toolbox_utils_read_half(0xba8, &system_size) || !ats_glue_identity_matrix(reference, &matrix))
        return 0;
    if (!cfp_write(style + 4, 1) || !cfp_write(style + 8, (uint32)system_size << 16) ||
        !ats_glue_copy(style + 0xc, matrix, 0x24) || !cfp_write(style + 0x30, 0x480000) ||
        !cfp_write(style + 0x34, 0x480000) || !cfp_write(style + 0x38, 0x10000) || !cfp_write(style + 0x3c, 0x10000) ||
        !cfp_clear(style + 0x40, 0xd) || !cfp_clear(style + 0x5e, 0x56) || !cfp_write(style + 0x7c, 0x80000000))
        return 0;

    uint32 vtable, vector;
    if (!cfp_get(style, &vtable) || !vtable || !cfp_get(vtable + 0x18, &vector))
        return 0;
    return cfp_is_original_callback(reference, vector, 0x50, 0x1968) ? ats_glue_cl_initialize_font(reference, call)
                                                                     : ats_glue_virtual(call, 0x18, &style, 1, NULL);
}

static int ats_glue_cl_construct_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       bool named)
{
    const uint32 style = call->words[0], vtable = US_TO_SYN68K(reference->toc) + 0x2bc;
    ROMlib_carbon_ppc_frame name_call = *call;
    return cfp_write(style, vtable) && ats_glue_cl_init_style(reference, call) &&
           (!named || ats_glue_set_font_by_name(reference, &name_call));
}

static int ats_glue_cl_clean_style(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                   bool destroy)
{
    const uint32 style = call->words[0];
    const uint16 fields[] = {0x98, 0xb0, 0xa8, 0x90, 0x94};
    for (unsigned index = 0; index < NELEM(fields); ++index) {
        uint32 storage;
        if (!cfp_get(style + fields[index], &storage) || !ats_glue_free(reference, storage))
            return 0;
    }
    return destroy || ats_glue_virtual(call, 0x14, &style, 1, NULL);
}

static int
carbon_ats_glue_cl_SetPriorityJustOverrides__8ATSStyleFPC30ATSJustWidthDeltaEntryOverride(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference(
        "SetPriorityJustOverrides__8ATSStyleFPC30ATSJustWidthDeltaEntryOverride", 0x27c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_priority_overrides(&reference, call, 0x94);
}

static int carbon_ats_glue_cl_GetPriorityJustOverrides__8ATSStyleCFPP30ATSJustWidthDeltaEntryOverride(
    ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference(
        "GetPriorityJustOverrides__8ATSStyleCFPP30ATSJustWidthDeltaEntryOverride", 0x28b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 overrides;
    return !call->words[1] || (cfp_get(call->words[0] + 0x94, &overrides) && cfp_write(call->words[1], overrides));
}

static int carbon_ats_glue_cl_ATSInitialize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("ATSInitialize", 0x83c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 zone = call->words[0];
    if (zone && !cfp_write(US_TO_SYN68K(reference.toc) + 0x66c, zone))
        return 0;
    call->words[0] = zone ? 0 : 5;
    return 1;
}

static int carbon_ats_glue_cl_ATSDisposeStrikeDescription(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("ATSDisposeStrikeDescription", 0x818, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_free(&reference, call->words[0]);
}

static int carbon_ats_glue_cl_ComputeQDStyle__8ATSStyleFP15StrikeTransform(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        ats_glue_carbon_reference("ComputeQDStyle__8ATSStyleFP15StrikeTransform", 0x1b80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_compute_qd_style(&reference, call);
}

static int carbon_ats_glue_cl_InitStyleObject__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("InitStyleObject__8ATSStyleFv", 0xa18, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_init_style(&reference, call);
}

static int carbon_ats_glue_cl___ct__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__ct__8ATSStyleFv", 0xb24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_construct_style(&reference, call, false);
}

static int carbon_ats_glue_cl___ct__8ATSStyleFPcUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__ct__8ATSStyleFPcUl", 0xc40, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_construct_style(&reference, call, true);
}

static int carbon_ats_glue_cl___dt__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__dt__8ATSStyleFv", 0xca4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_clean_style(&reference, call, true);
}

static int carbon_ats_glue_cl_CleanStyleObject__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("CleanStyleObject__8ATSStyleFv", 0x18c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_clean_style(&reference, call, false);
}

static int carbon_ats_glue_cl_SetFont__8ATSStyleFPcUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetFont__8ATSStyleFPcUl", 0xb60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_set_font_by_name(&reference, call);
}

static int carbon_ats_glue_cl_SetFont__8ATSStyleFUl(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("SetFont__8ATSStyleFUl", 0x1c98, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_set_font_by_id(&reference, call);
}

static int carbon_ats_glue_cl_InitializeFont__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("InitializeFont__8ATSStyleFv", 0x1968, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_glue_cl_initialize_font(&reference, call);
}

static int carbon_ats_glue_cl___as__8ATSStyleFRC8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__as__8ATSStyleFRC8ATSStyle", 0xd94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0], source = call->words[1];
    if (destination == source)
        return 1;
    if (!ats_glue_virtual(call, 0x10, &destination, 1, NULL) || !ats_glue_copy(destination + 4, source + 4, 0x49) ||
        !ats_glue_copy(destination + 0x4e, source + 0x4e, 0x42) || !ats_glue_copy(destination + 0x9c, source + 0x9c, 8))
        return 0;

    const struct {
        uint16 slot, count, pointer;
        bool short_count;
    } arrays[] = {{0x40, 0xac, 0xb0, false}, {0x48, 0xa4, 0xa8, false}, {0x58, 0x66, 0x90, true}};

    for (unsigned index = 0; index < NELEM(arrays); ++index) {
        uint32 args[] = {destination, 0, 0};
        if (!ats_glue_array_count(source + arrays[index].count, arrays[index].short_count, &args[1]) ||
            !cfp_get(source + arrays[index].pointer, &args[2]) ||
            !ats_glue_virtual(call, arrays[index].slot, args, NELEM(args), NULL))
            return 0;
    }
    uint32 args[] = {destination, 0};
    return cfp_get(source + 0x94, &args[1]) && ats_glue_virtual(call, 0x5c, args, NELEM(args), NULL) &&
           ats_glue_invalidate_attributes(&reference, destination);
}

static int carbon_ats_glue_cl___eq__8ATSStyleFR8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__eq__8ATSStyleFR8ATSStyle", 0xf3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 unequal;
    if (!ats_glue_virtual(call, 0xc, call->words, 2, &unequal))
        return 0;
    call->words[0] = unequal == 0;
    return 1;
}

static int carbon_ats_glue_cl___ne__8ATSStyleFR8ATSStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("__ne__8ATSStyleFR8ATSStyle", 0x1798, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 left, right;
    if (!ats_glue_attributes(&reference, call->words[0], &left) ||
        !ats_glue_attributes(&reference, call->words[1], &right))
        return 0;
    uint32 left_checksum, right_checksum;
    if (left && right &&
        (!cfp_private(&reference, 0x3290, &right, 1, &right_checksum) ||
         !cfp_private(&reference, 0x3290, &left, 1, &left_checksum)))
        return 0;
    call->words[0] = !left || !right || left_checksum != right_checksum;
    return 1;
}

static int ats_glue_add_attribute(const ROMlib_carbon_reference* reference, uint32 group, uint32 tag, uint32 length,
                                  uint32 source, uint32* output)
{
    uint32 value;
    const uint32 args[] = {group, tag, length, source};
    if (!cfp_private(reference, reference->code_size == 0x3424 ? 0x3110 : 0x2c98, args, NELEM(args), &value) || !value)
        return 0;
    if (output)
        *output = value;
    return 1;
}

static int ats_glue_prepare_group(const ROMlib_carbon_reference* reference, uint32 group, uint32 kind)
{
    const uint32 args[] = {group, kind};
    return cfp_private(reference, reference->code_size == 0x3424 ? 0x30f8 : 0x2c80, args, NELEM(args), NULL);
}

static uint64_t ats_glue_attribute_span(uint32 size)
{
    return 8 + (((uint64_t)size + 3) & ~UINT64_C(3));
}

static int ats_glue_ATSNewStrikeDescription(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon ? ats_glue_carbon_reference("ATSNewStrikeDescription", 0x4f0, call, &reference)
                                   : ats_glue_companion_reference("ATSNewStrikeDescription", 0x4f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 zone = call->words[0], font = call->words[2], variations = call->words[3];
    const uint32 variation_data = call->words[4], transform = call->words[5], overrides = call->words[6];
    uint32 scaler = CL(call->words[1]), strike = 0;
    call->words[0] = 0;
    if (!scaler) {
        uint32 object;
        if (!cfp_private(&reference, carbon ? 0x3020 : 0x2ba8, &font, 1, &object))
            return 0;
        if (!object)
            return 1;

        uint32 format = 0, status = 0;
        uint32 request[] = {0, US_TO_SYN68K(&scaler)};
        bool ready = cfp_private(&reference, carbon ? 0x3038 : 0x2bc0, &object, 1, &format);
        if (ready) {
            request[0] = format;
            ready = cfp_private(&reference, carbon ? 0x3050 : 0x2bd8, request, NELEM(request), &status);
        }
        if (!cfp_private(&reference, carbon ? 0x3068 : 0x2bf0, &object, 1, NULL) || !ready)
            return 0;
        if (status)
            return 1;
    }

    const uint32 kinds[] = {TICK("sclr"), TICK("font"), TICK("tran"), TICK("vari")};
    const uint32 sizes[] = {4, 4, 0x3c, variations <= UINT32_MAX / 8 ? variations * 8 : 0};
    const uint32 encoded_font = CL(font);
    const uint32 inputs[] = {US_TO_SYN68K(&scaler), US_TO_SYN68K(&encoded_font), transform, variation_data};
    bool supplied[4] = {0};
    uint64_t capacity = 16 + ats_glue_attribute_span(4) * 2 + ats_glue_attribute_span(0x3c);
    _Alignas(8) uint32 iteration[4] = {0}, tag_word = 0, size_word = 0;
    const uint32 iterator = US_TO_SYN68K(iteration);
    const uint32 start[] = {overrides, iterator};
    const uint32 advance[] = {iterator, US_TO_SYN68K(&tag_word), US_TO_SYN68K(&size_word)};
    uint32 count = 0;
    if (overrides) {
        if (!cfp_private(&reference, carbon ? 0x3098 : 0x2c20, start, NELEM(start), &count))
            return 0;
        for (uint32 index = 0; index < count; ++index) {
            if (!cfp_private(&reference, carbon ? 0x30b0 : 0x2c38, advance, NELEM(advance), NULL))
                return 0;
            const uint32 tag = CL(tag_word);
            for (unsigned slot = 0; slot < NELEM(kinds); ++slot)
                if (tag == kinds[slot])
                    supplied[slot] = true;
            if (tag != kinds[0] && tag != kinds[1] && tag != kinds[2])
                capacity += ats_glue_attribute_span(CL(size_word));
            if (capacity > INT32_MAX)
                return 1;
        }
    }
    if (variations && !supplied[3]) {
        if (!sizes[3])
            return 1;
        capacity += ats_glue_attribute_span(sizes[3]);
    }
    if (capacity > INT32_MAX)
        return 1;
    const uint32 alloc[] = {zone, (uint32)capacity, 0};
    if (!cfp_private(&reference, carbon ? 0x30e0 : 0x2c68, alloc, NELEM(alloc), &strike))
        return 0;
    if (!strike)
        return 1;

    bool ready = ats_glue_prepare_group(&reference, strike, TICK("strk"));
    for (unsigned slot = 0; ready && slot < NELEM(kinds); ++slot)
        if (!supplied[slot] && (slot < 3 || variations))
            ready = ats_glue_add_attribute(&reference, strike, kinds[slot], sizes[slot], inputs[slot], NULL);
    if (ready && count) {
        uint32 second_count;
        ready = cfp_private(&reference, carbon ? 0x3098 : 0x2c20, start, NELEM(start), &second_count) &&
                second_count == count;
        for (uint32 index = 0; ready && index < count; ++index) {
            uint32 value;
            ready = cfp_private(&reference, carbon ? 0x30b0 : 0x2c38, advance, NELEM(advance), &value) &&
                    ats_glue_add_attribute(&reference, strike, CL(tag_word), CL(size_word), value, NULL);
        }
    }
    if (!ready || !cfp_private(&reference, carbon ? 0x3128 : 0x2cb0, &strike, 1, NULL)) {
        ats_glue_free(&reference, strike);
        return 0;
    }
    call->words[0] = strike;
    return 1;
}

static int ats_glue_ATSAllocNewGlyphRecs(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference reference;
    const int disposition = carbon ? ats_glue_carbon_reference("ATSAllocNewGlyphRecs", 0x384, call, &reference)
                                   : ats_glue_companion_reference("ATSAllocNewGlyphRecs", 0x384, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 text = call->words[0], runs = call->words[1], stride = call->words[2], zone = call->words[3];
    const uint32 output = call->words[4];
    call->words[0] = 5;
    if (!text || !runs || stride < 0x1c || !zone || !output)
        return 1;
    uint32 count;
    if (runs > UINT32_MAX - 4 || !cfp_get(runs, &count) || count > (UINT32_MAX - runs - 4) / 8 ||
        (count && !ROMlib_carbon_try_guest_memory(runs + 4, count * 8, 0)) ||
        !ROMlib_carbon_try_guest_memory(output, 0x1c, 1))
        return 0;

    uint32 position = text;
    uint64_t total = 0;
    for (uint32 index = 0; index < count; ++index) {
        const uint32 entry = runs + 4 + index * 8;
        uint32 bytes, style, attributes, glyphs;
        if (!cfp_get(entry, &bytes) || !cfp_get(entry + 4, &style) || bytes > UINT32_MAX - position ||
            !ats_glue_virtual(call, carbon ? 0x100 : 0xfc, &style, 1, &attributes) || !attributes)
            return 0;
        const uint32 measure[] = {position, bytes, attributes};
        if (!cfp_private(&reference, 0, measure, NELEM(measure), &glyphs))
            return 0;
        position += bytes;
        total += glyphs;
        if (total > INT32_MAX / stride) {
            call->words[0] = 3;
            return 1;
        }
    }
    const uint32 args[] = {zone, (uint32)total * stride, 1};
    uint32 records;
    if (!cfp_private(&reference, carbon ? 0x30e0 : 0x2c68, args, NELEM(args), &records) ||
        !cfp_write(output + 0xc, records))
        return 0;
    if (!records) {
        call->words[0] = 3;
        return 1;
    }
    if (!cfp_write(output, (uint32)total) || !cfp_write(output + 8, stride)) {
        ats_glue_free(&reference, records);
        cfp_write(output + 0xc, 0);
        return 0;
    }
    const uint32 populate[] = {text, runs, output};
    uint32 status;
    if (!cfp_private(&reference, 0x2b4, populate, NELEM(populate), &status) || !cfp_write(output + 0x18, 0)) {
        ats_glue_free(&reference, records);
        cfp_write(output + 0xc, 0);
        return 0;
    }
    if (status && !cfp_private(&reference, carbon ? 0x3140 : 0x2cc8, &output, 1, NULL))
        return 0;
    call->words[0] = status;
    return 1;
}

static int carbon_ats_glue_ATSNewStrikeDescription(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_ATSNewStrikeDescription(call, false);
}

static int carbon_ats_glue_cl_ATSNewStrikeDescription(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_ATSNewStrikeDescription(call, true);
}

static int carbon_ats_glue_ATSAllocNewGlyphRecs(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_ATSAllocNewGlyphRecs(call, false);
}

static int carbon_ats_glue_cl_ATSAllocNewGlyphRecs(ROMlib_carbon_ppc_frame* call)
{
    return ats_glue_ATSAllocNewGlyphRecs(call, true);
}

static int ats_glue_cl_compute_attributes(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* caller,
                                          uint32 style)
{
    if (!cfp_private(reference, 0x108c, &style, 1, NULL))
        return 0;
    Byte quickdraw;
    uint16 override_count;
    uint32 size, features, variations, available, color, run_flags, priority, font, alternate, after_shift;
    if (!toolbox_utils_read_byte(style + 0x65, &quickdraw) || !toolbox_utils_read_half(style + 0x66, &override_count) ||
        !cfp_get(style + 8, &size) || !cfp_get(style + 0x40, &font) || !cfp_get(style + 0x44, &alternate) ||
        !cfp_get(style + 0x68, &run_flags) || !cfp_get(style + 0x70, &after_shift) ||
        !cfp_get(style + 0x94, &priority) || !cfp_get(style + 0x9c, &available) || !cfp_get(style + 0xa0, &color) ||
        !cfp_get(style + 0xa4, &features) || !cfp_get(style + 0xac, &variations))
        return 0;
    if (features > INT32_MAX / 4 || variations > INT32_MAX / 8 || available > INT32_MAX / 8)
        return 0;
    if (available < variations && !cfp_write(style + 0x9c, variations))
        return 0;
    const uint32 multiply[] = {((quickdraw & 0x40) != 0 ? 0x10000 : 0) - ((quickdraw & 0x20) != 0 ? 0x10000 : 0), size};
    uint32 shift;
    if (!cfp_private(reference, 0x3230, multiply, NELEM(multiply), &shift))
        return 0;
    const uint32 divide[] = {shift, 0xc0000};
    if (!cfp_private(reference, 0x3248, divide, NELEM(divide), &shift))
        return 0;

    const uint64_t strike_size = 16 + ats_glue_attribute_span(4) * 2 + ats_glue_attribute_span(0x3c) +
                                 ats_glue_attribute_span((available < variations ? variations : available) * 8);
    const bool colored = (color & 4) != 0;
    uint64_t layout_size = 16 + ats_glue_attribute_span(0xc) + ats_glue_attribute_span(1) + ats_glue_attribute_span(4) +
                           ats_glue_attribute_span(0x1c) + ats_glue_attribute_span(8) + ats_glue_attribute_span(0x1e) +
                           (colored ? ats_glue_attribute_span(6) : 0);
    if (features)
        layout_size += ats_glue_attribute_span(features * 4);
    if (run_flags)
        layout_size += ats_glue_attribute_span(4);
    if (override_count)
        layout_size += ats_glue_attribute_span((uint32)override_count * 0x16);
    if (priority)
        layout_size += ats_glue_attribute_span(0x50);
    if (strike_size + layout_size + 8 > INT32_MAX)
        return 0;

    uint32 group;
    if (!ats_glue_allocate(reference, (uint32)(layout_size + strike_size + 8), false, &group) ||
        !cfp_write(style + 0x98, group))
        return 0;
    if (!group)
        return 1;
    _Alignas(8) Byte transform[0x3c], metrics[0x20] = {0};
    const uint32 transform_args[] = {style, US_TO_SYN68K(transform)};
    uint32 strike = 0, array;
    bool ok = ats_glue_prepare_group(reference, group, TICK("LLsl")) &&
              ats_glue_virtual(caller, 0x1c, transform_args, NELEM(transform_args), NULL) &&
              ats_glue_add_attribute(reference, group, TICK("strk"), (uint32)strike_size, 0, &strike) &&
              cfp_clear(strike, (uint32)strike_size) && ats_glue_prepare_group(reference, strike, TICK("strk")) &&
              ats_glue_add_attribute(reference, strike, TICK("sclr"), 4, style + 0x48, NULL) &&
              ats_glue_add_attribute(reference, strike, TICK("font"), 4, style + (alternate ? 0x44 : 0x40), NULL) &&
              ats_glue_add_attribute(reference, strike, TICK("tran"), 0x3c, transform_args[1], NULL);
    if (ok && variations)
        ok = cfp_get(style + 0xb0, &array) &&
             ats_glue_add_attribute(reference, strike, TICK("vari"), variations * 8, array, NULL);
    ok = ok && cfp_private(reference, 0x3128, &strike, 1, NULL) &&
         ats_glue_add_attribute(reference, group, TICK("enco"), 0xc, style + 0x52, NULL) &&
         (!colored || ats_glue_add_attribute(reference, group, TICK("tcol"), 6, style + 0x5e, NULL)) &&
         ats_glue_add_attribute(reference, group, TICK("qdsl"), 1, style + 0x65, NULL) &&
         ats_glue_add_attribute(reference, group, TICK("cmap"), 4, style + 0x4e, NULL);
    if (ok && features)
        ok = cfp_get(style + 0xa8, &array) &&
             ats_glue_add_attribute(reference, group, TICK("LLrf"), features * 4, array, NULL);
    if (ok && run_flags)
        ok = ats_glue_add_attribute(reference, group, TICK("LLrc"), 4, style + 0x68, NULL);
    if (ok && override_count)
        ok = cfp_get(style + 0x90, &array) &&
             ats_glue_add_attribute(reference, group, TICK("LLjo"), (uint32)override_count * 0x16, array, NULL);
    if (ok && priority)
        ok = ats_glue_add_attribute(reference, group, TICK("LLpo"), 0x50, priority, NULL);
    if (ok && cfp_write(style + 0x70, after_shift + shift)) {
        ok = ats_glue_add_attribute(reference, group, TICK("LLpf"), 0x1c, style + 0x6c, NULL);
        ok = cfp_write(style + 0x70, after_shift) && ok;
    }
    else
        ok = false;
    const uint32 measure[] = {strike, US_TO_SYN68K(metrics), (run_flags >> 30) & 1, alternate ? alternate : font};
    if (ok && cfp_private(reference, 0x85c, measure, NELEM(measure), NULL) &&
        ats_glue_add_attribute(reference, group, TICK("LLjf"), 8, style + 0x88, NULL) &&
        cfp_private(reference, 0x3128, &group, 1, NULL))
        return 1;
    ats_glue_free(reference, group);
    cfp_write(style + 0x98, 0);
    return 0;
}

static int carbon_ats_glue_cl_ComputeAttributes__8ATSStyleFv(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_glue_carbon_reference("ComputeAttributes__8ATSStyleFv", 0x12bc, call, &reference);
    return disposition == 1 ? ats_glue_cl_compute_attributes(&reference, call, call->words[0]) : disposition == 2;
}

#endif
