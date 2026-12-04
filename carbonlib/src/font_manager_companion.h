/*+===================================================================
  File:      font_manager_companion.h

  Summary:   Native System 9 FontManager and QuickDraw text operations.

  Classes:   None.

  Functions: Private FontManager PowerPC frame handlers.

  Origin:    System 9 FontManager fragment and ROMAW QuickDraw and Font Manager.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_FONT_MANAGER_COMPANION_H
#define ROMAW_CARBON_FONT_MANAGER_COMPANION_H

static int font_manager_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                            ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("FontManager", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x2cad0 && reference->toc &&
        reference->toc_offset == 0x878 && reference->toc_size == 0x84d8)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int font_manager_companion_byte(uint32 address, Byte value)
{
    Byte* output = ROMlib_carbon_guest_memory(address, 1, 1);
    if (!output)
        return 0;
    *output = value;
    return 1;
}

static int font_manager_companion_outline_options(ROMlib_carbon_ppc_frame* call, Byte mask, bool write)
{
    Byte* options = ROMlib_carbon_guest_memory(0x938, 1, write);
    if (!options)
        return 0;
    if (write) {
        if ((Byte)call->words[0])
            *options |= mask;
        else
            *options &= (Byte)~mask;
    }
    else
        call->words[0] = (*options & mask) != 0;
    return 1;
}

static int carbon_font_manager_FastFixMul(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("FastFixMul", 0x2160, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int64_t product = (int64_t)(int32_t)call->words[0] * (int32_t)call->words[1];
    const int64_t result = (product + 0x8000) >> 16;
    call->words[0] = result > INT32_MAX ? INT32_MAX : result < INT32_MIN ? (uint32)INT32_MIN : (uint32)result;
    return 1;
}

static int carbon_font_manager___SetFScaleDisable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__SetFScaleDisable", 0x5c20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_byte(0xa63, (Byte)call->words[0]);
}

static int carbon_font_manager___SetFractEnable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__SetFractEnable", 0x5c28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_byte(0xbf4, (Byte)call->words[0]);
}

static int carbon_font_manager___SetOutlinePreferred(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__SetOutlinePreferred", 0xeb4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_outline_options(call, 0x20, true);
}

static int carbon_font_manager___GetOutlinePreferred(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__GetOutlinePreferred", 0xeb74, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_outline_options(call, 0x20, false);
}

static int carbon_font_manager___SetPreserveGlyph(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__SetPreserveGlyph", 0xeb80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_outline_options(call, 0x10, true);
}

static int carbon_font_manager___GetPreserveGlyph(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__GetPreserveGlyph", 0xeba8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_outline_options(call, 0x10, false);
}

static int carbon_font_manager_NQDTextFont(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDTextFont", 0x1d3c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    C_TextFont((int16_t)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDTextMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDTextMode", 0x1d3f8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    C_TextMode((int16_t)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDTextSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDTextSize", 0x1d500, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    C_TextSize((int16_t)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDSpaceExtra(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDSpaceExtra", 0x1d54c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    C_SpaceExtra((int32_t)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDTextFace(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDTextFace", 0x1d580, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    C_TextFace((Byte)call->words[0]);
    return 1;
}

static bool font_manager_companion_standard_port(bool draw)
{
    return thePort && !PORT_GRAF_PROCS(thePort) && (!draw || !PORT_PIC_SAVE(thePort)) && C_FontScript() == 0;
}

static int carbon_font_manager___GetFNum(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__GetFNum", 0x612c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* length = ROMlib_carbon_guest_memory(call->words[0], 1, 0);
    if (!length)
        return 0;
    StringPtr name = ROMlib_carbon_guest_memory(call->words[0], (size_t)*length + 1, 0);
    void* output = ROMlib_carbon_guest_memory(call->words[1], sizeof(INTEGER), 1);
    if (!name || !output)
        return 0;

    INTEGER family = 0;
    Handle font = C_GetNamedResource(TICK("FOND"), name);
    if (font)
        C_GetResInfo(font, &family, NULL, NULL);
    else {
        font = C_GetNamedResource(TICK("FONT"), name);
        if (font) {
            C_GetResInfo(font, &family, NULL, NULL);
            family = CW((INTEGER)(CW(family) >> 7));
        }
    }
    memcpy(output, &family, sizeof family);
    return 1;
}

static int carbon_font_manager_NQDDrawChar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDDrawChar", 0x1c9bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_standard_port(true))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    C_DrawChar((CHAR)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDDrawString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDDrawString", 0x1ca44, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_standard_port(true))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const Byte* length = ROMlib_carbon_guest_memory(call->words[0], 1, 0);
    if (!length)
        return 0;
    StringPtr string = ROMlib_carbon_guest_memory(call->words[0], (size_t)*length + 1, 0);
    if (!string)
        return 0;
    C_DrawString(string);
    return 1;
}

static int carbon_font_manager_NQDDrawText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDDrawText", 0x1cae8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_standard_port(true))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const INTEGER count = (INTEGER)call->words[2];
    if (count <= 0)
        return 1;
    Ptr text = ROMlib_carbon_guest_memory(call->words[0] + (int32)(int16_t)call->words[1], (size_t)count, 0);
    if (!text)
        return 0;
    C_DrawText(text, 0, count);
    return 1;
}

static int carbon_font_manager_NQDTextWidth(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDTextWidth", 0x1d354, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER count = (INTEGER)call->words[2];
    if (count <= 0) {
        call->words[0] = 0;
        return 1;
    }
    if (!font_manager_companion_standard_port(false))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0] + call->words[1], (size_t)count, 0);
    if (!text)
        return 0;
    call->words[0] = (int32)C_TextWidth(text, 0, count);
    return 1;
}

static int carbon_font_manager_NQDCharWidth(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDCharWidth", 0x1d378, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_standard_port(false))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = (int32)C_CharWidth((CHAR)call->words[0]);
    return 1;
}

static int carbon_font_manager_NQDStringWidth(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDStringWidth", 0x1d3a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* length = ROMlib_carbon_guest_memory(call->words[0], 1, 0);
    if (!length)
        return 0;
    if (!*length) {
        call->words[0] = 0;
        return 1;
    }
    if (!font_manager_companion_standard_port(false))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    StringPtr string = ROMlib_carbon_guest_memory(call->words[0], (size_t)*length + 1, 0);
    if (!string)
        return 0;
    call->words[0] = (int32)C_StringWidth(string);
    return 1;
}

static Byte* font_manager_companion_antialias_size(const ROMlib_carbon_reference* reference, bool write)
{
    return ROMlib_carbon_guest_memory(US_TO_SYN68K(reference->toc) + 0x130c, sizeof(INTEGER), write);
}

static int carbon_font_manager_SetAntiAliasedTextEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("SetAntiAliasedTextEnabled", 0xf49c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* flags = ROMlib_carbon_guest_memory(0x15e, 1, 1);
    Byte* threshold = font_manager_companion_antialias_size(&reference, true);
    if (!flags || !threshold)
        return 0;

    const bool enabled = (Byte)call->words[0] != 0;
    INTEGER minimum_size = (INTEGER)call->words[1];
    if ((int)((*flags & 2) == 0) == (Byte)call->words[0] && (int)minimum_size == font_read16(threshold)) {
        call->words[0] = C_SetAntiAliasedTextEnabled(enabled, minimum_size);
        return 1;
    }
    if (minimum_size <= 0 || minimum_size > 128)
        minimum_size = 12;
    font_store16(threshold, minimum_size);
    *flags = enabled ? *flags & (Byte)~2 : *flags | 2;
    call->words[0] = C_SetAntiAliasedTextEnabled(enabled, minimum_size);
    return 1;
}

static int carbon_font_manager_IsAntiAliasedTextEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("IsAntiAliasedTextEnabled", 0xf714, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const Byte* flags = ROMlib_carbon_guest_memory(0x15e, 1, 0);
    if (!flags)
        return 0;
    if (call->words[0]) {
        const Byte* threshold = font_manager_companion_antialias_size(&reference, false);
        Byte* output = ROMlib_carbon_guest_memory(call->words[0], sizeof(INTEGER), 1);
        if (!threshold || !output)
            return 0;
        memcpy(output, threshold, sizeof(INTEGER));
    }
    call->words[0] = (*flags & 2) == 0;
    return 1;
}

static int carbon_font_manager_NQDStdText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDStdText", 0x1c6ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER count = (INTEGER)call->words[0];
    if (count <= 0)
        return 1;
    if (!font_manager_companion_standard_port(true) || !call->words[2] || !call->words[3])
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[1], (size_t)count, 0);
    if (!text)
        return 0;

    const Point numerator = {.v = (INTEGER)(call->words[2] >> 16), .h = (INTEGER)call->words[2]};
    const Point denominator = {.v = (INTEGER)(call->words[3] >> 16), .h = (INTEGER)call->words[3]};
    if (!denominator.h || !denominator.v || numerator.h <= 0 || numerator.v <= 0)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    C_StdText(count, text, numerator, denominator);
    QDErr_H = CWC(noErr);
    return 1;
}

static bool font_manager_companion_roman_script(void)
{
    ROMlib_carbon_reference script_reference;
    uint32 script, record;
    uint16 flags;
    return ROMlib_carbon_load_reference("ScriptUtils", "__VisibleLength", &script_reference) &&
           script_reference.code_offset == 0x4f9c && script_reference.code_size == 0x116a4 &&
           script_reference.toc_offset == 0x324 && script_reference.toc_size == 0x73c &&
           script_companion_script(&script_reference, false, 0, &script, &record, &flags) &&
           (!script || (flags & 0x40));
}

static Point font_manager_companion_point(uint32 packed)
{
    return (Point){.v = (INTEGER)(packed >> 16), .h = (INTEGER)packed};
}

static bool font_manager_companion_positive_scale(Point numerator, Point denominator)
{
    return numerator.h > 0 && numerator.v > 0 && denominator.h > 0 && denominator.v > 0;
}

static int carbon_font_manager_X_VisibleLength(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_VisibleLength", 0x1f518, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    int32 length = (int32)call->words[1];
    if (length <= 0) {
        call->words[0] = 0;
        return 1;
    }
    const Byte* text = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    if (!text)
        return 0;
    int32 nonbreaking_end = 0;
    while (length > 0) {
        const Byte character = text[--length];
        if (character == ' ' || character == '\r' || character == '\t' || character == 0)
            nonbreaking_end = 0;
        else if (character == 0xca) {
            if (!nonbreaking_end)
                nonbreaking_end = length + 1;
        }
        else if (character > ' ') {
            call->words[0] = nonbreaking_end ? nonbreaking_end : length + 1;
            return 1;
        }
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager_X_HiliteText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_HiliteText", 0x1f4e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const int length = (int16_t)call->words[1];
    const int first = (int16_t)call->words[2], last = (int16_t)call->words[3];
    const INTEGER ranges[6] = {CW(MIN(MAX(first, 0), length)), CW(MIN(MAX(last, 0), length))};
    void* output = ROMlib_carbon_guest_memory(call->words[4], sizeof ranges, 1);
    if (!output)
        return 0;
    memcpy(output, ranges, sizeof ranges);
    return 1;
}

static int carbon_font_manager_X_GetFormatOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_GetFormatOrder", 0x1f598, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return carbon_GetFormatOrder(call);
}

static int carbon_font_manager_X_DrawJust(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_DrawJust", 0x1f378, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[1], slop = (INTEGER)call->words[2];
    if (!font_manager_companion_standard_port(true) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (length <= 0)
        return 1;
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    if (!text)
        return 0;
    const Point unit = {1, 1};
    C_DrawJustified(text, length, (Fixed)slop * 65536, 0, unit, unit);
    return 1;
}

static int carbon_font_manager_X_DrawJustified(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_DrawJustified", 0x1f340, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 length = (int32)call->words[1];
    const Point numerator = font_manager_companion_point(call->words[4]);
    const Point denominator = font_manager_companion_point(call->words[5]);
    if (length <= 0 || length > INT16_MAX || !font_manager_companion_positive_scale(numerator, denominator) ||
        !font_manager_companion_standard_port(true) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    if (!text)
        return 0;
    C_DrawJustified(text, length, (Fixed)call->words[2], (INTEGER)call->words[3], numerator, denominator);
    return 1;
}

static int carbon_font_manager_X_MeasureJust(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_MeasureJust", 0x1f3dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[1], slop = (INTEGER)call->words[2];
    if (length < 0 || !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    Ptr positions = ROMlib_carbon_guest_memory(call->words[3], ((size_t)length + 1) * sizeof(INTEGER), 1);
    if (!text || !positions)
        return 0;
    const Point unit = {1, 1};
    C_NMeasureJust(text, length, (Fixed)slop * 65536, positions, 0, unit, unit);
    return 1;
}

static int carbon_font_manager_X_MeasureJustified(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_MeasureJustified", 0x1f3a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 length = (int32)call->words[1];
    const Point numerator = font_manager_companion_point(call->words[5]);
    const Point denominator = font_manager_companion_point(call->words[6]);
    if (length < 0 || length > INT16_MAX || !font_manager_companion_positive_scale(numerator, denominator) ||
        !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    Ptr positions = ROMlib_carbon_guest_memory(call->words[3], ((size_t)length + 1) * sizeof(INTEGER), 1);
    if (!text || !positions)
        return 0;
    C_NMeasureJust(text, length, (Fixed)call->words[2], positions, (INTEGER)call->words[4], numerator, denominator);
    return 1;
}

static int carbon_font_manager_X_CharToPixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_CharToPixel", 0x1f408, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 length = (int32)call->words[1];
    const Point numerator = font_manager_companion_point(call->words[6]);
    const Point denominator = font_manager_companion_point(call->words[7]);
    if (length < 0 || length > INT16_MAX || !font_manager_companion_positive_scale(numerator, denominator) ||
        !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    if (!text)
        return 0;
    call->words[0] = (int32)C_CharToPixel(text, length, (Fixed)call->words[2], (int32)call->words[3],
                                          (INTEGER)call->words[4], (INTEGER)call->words[5], numerator, denominator);
    return 1;
}

static int carbon_font_manager_X_Char2Pixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_Char2Pixel", 0x1f444, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[1], slop = (INTEGER)call->words[2];
    if (length < 0 || !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    if (!text)
        return 0;
    const Point unit = {1, 1};
    call->words[0] = (int32)C_CharToPixel(text, length, (Fixed)slop * 65536, (INTEGER)call->words[3],
                                          (INTEGER)call->words[4], 0, unit, unit);
    return 1;
}

static int carbon_font_manager_X_PixelToChar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_PixelToChar", 0x1f478, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 scale_denominator;
    if (!ROMlib_carbon_frame_word(call, 8, &scale_denominator))
        return 0;
    const int32 length = (int32)call->words[1];
    const Point numerator = font_manager_companion_point(call->words[7]);
    const Point denominator = font_manager_companion_point(scale_denominator);
    if (length < 0 || length > INT16_MAX || !font_manager_companion_positive_scale(numerator, denominator) ||
        !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    Boolean* edge = ROMlib_carbon_guest_memory(call->words[4], sizeof(Boolean), 1);
    void* remaining = ROMlib_carbon_guest_memory(call->words[5], sizeof(Fixed), 1);
    if (!text || !edge || !remaining)
        return 0;
    Fixed width = 0;
    call->words[0] = (int32)C_PixelToChar(text, length, (Fixed)call->words[2], (Fixed)call->words[3], edge, &width,
                                          (INTEGER)call->words[6], numerator, denominator);
    memcpy(remaining, &width, sizeof width);
    return 1;
}

static int carbon_font_manager_X_Pixel2Char(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_Pixel2Char", 0x1f4b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[1], slop = (INTEGER)call->words[2];
    if (length < 0 || !font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length ? (size_t)length : 1, 0);
    Boolean* edge = ROMlib_carbon_guest_memory(call->words[4], sizeof(Boolean), 1);
    if (!text || !edge)
        return 0;
    const Point unit = {1, 1};
    Fixed remaining;
    call->words[0] = (int32)C_PixelToChar(text, length, (Fixed)slop * 65536, (Fixed)(INTEGER)call->words[3] * 65536,
                                          edge, &remaining, 0, unit, unit);
    return 1;
}

#endif
