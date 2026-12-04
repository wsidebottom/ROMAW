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

static int font_manager_companion_resource_flags(void)
{
    return font_manager_companion_byte(0xb9e, 1) && font_manager_companion_byte(0xb9f, 0);
}

static int font_manager_companion_portion(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                          bool line)
{
    const int32 length = (int32)call->words[1];
    const Point unit = {1, 1};
    const Point numerator = line ? font_manager_companion_point(call->words[3]) : unit;
    const Point denominator = line ? font_manager_companion_point(call->words[4]) : unit;
    if (!font_manager_companion_standard_port(false) || !font_manager_companion_roman_script() ||
        !font_manager_companion_positive_scale(numerator, denominator))
        return ROMlib_carbon_invoke_frame(reference->function, call);
    if (length <= 0) {
        call->words[0] = 0;
        return 1;
    }
    Ptr text = ROMlib_carbon_guest_memory(call->words[0], length, 0);
    if (!text)
        return 0;
    call->words[0] = (uint32)C_PortionLine(text, length, line ? (INTEGER)call->words[2] : 0, numerator, denominator);
    return 1;
}

static int font_manager_companion_bitmap_metrics(const ROMlib_carbon_reference* reference)
{
    if (!font_manager_companion_standard_port(false) || !font_manager_companion_roman_script())
        return 0;
    _Alignas(8) INTEGER family = PORT_TX_FONT_X(thePort);
    const uint32 normalize[] = {US_TO_SYN68K(&family), 0};
    if (!cfp_private(reference, 0x2b0ac, normalize, NELEM(normalize), NULL))
        return 0;
    _Alignas(8) Byte modes[2] = {0, 0};
    const uint32 arguments[] = {(int32)CW(family), US_TO_SYN68K(modes), US_TO_SYN68K(modes + 1)};
    return cfp_private(reference, 0x2b10c, arguments, NELEM(arguments), NULL) && !modes[0] && !modes[1];
}

static int carbon_font_manager___GetFontName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__GetFontName", 0x5c9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) INTEGER family = CW((INTEGER)call->words[0]);
    const uint32 args[] = {US_TO_SYN68K(&family), 0};
    if (!cfp_private(&reference, 0x2b0ac, args, NELEM(args), NULL))
        return 0;
    if (!font_manager_companion_resource_flags())
        return 0;
    Handle font = C_GetResource(TICK("FOND"), CW(family));
    if (!font && CW(family) <= 0x1ff) {
        if (!font_manager_companion_resource_flags())
            return 0;
        const uint16 id = (uint16)CW(family);
        font = C_GetResource(TICK("FONT"), (INTEGER)(id << 7));
    }

    Str255 name = {0};
    if (font) {
        if (!font_manager_companion_resource_flags())
            return 0;
        C_GetResInfo(font, NULL, NULL, name);
    }
    Byte* output = ROMlib_carbon_guest_memory(call->words[1], (size_t)name[0] + 1, 1);
    if (!output)
        return 0;
    memcpy(output, name, (size_t)name[0] + 1);
    return 1;
}

static int carbon_font_manager_X_PortionLine(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_PortionLine", 0x1f53c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_portion(call, &reference, true);
}

static int carbon_font_manager_X_PortionText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("X_PortionText", 0x1f574, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return font_manager_companion_portion(call, &reference, false);
}

static int carbon_font_manager_NQDMeasureText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDMeasureText", 0x1f71c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[0];
    if (length <= 0) {
        void* output = ROMlib_carbon_guest_memory(call->words[2], 2 * sizeof(INTEGER), 1);
        if (!output)
            return 0;
        memset(output, 0, 2 * sizeof(INTEGER));
        return 1;
    }
    if (!font_manager_companion_bitmap_metrics(&reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = ROMlib_carbon_guest_memory(call->words[1], (size_t)length, 0);
    Ptr positions = ROMlib_carbon_guest_memory(call->words[2], ((size_t)length + 1) * sizeof(INTEGER), 1);
    if (!text || !positions)
        return 0;
    C_MeasureText(length, text, positions);
    return 1;
}

static int carbon_font_manager_NQDGetFontInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDGetFontInfo", 0x686c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_bitmap_metrics(&reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    FontInfo* output = ROMlib_carbon_guest_memory(call->words[0], sizeof *output, 1);
    if (!output)
        return 0;
    C_GetFontInfo(output);
    return 1;
}

static int carbon_font_manager___FontMetrics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__FontMetrics", 0x6a60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!font_manager_companion_bitmap_metrics(&reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    FMetricRec* output = ROMlib_carbon_guest_memory(call->words[0], sizeof *output, 1);
    if (!output)
        return 0;
    C_FontMetrics(output);
    return 1;
}

static int carbon_font_manager_NQDStdTxMeas(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDStdTxMeas", 0x1c7e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const INTEGER length = (INTEGER)call->words[0];
    if (length < 0 || !font_manager_companion_bitmap_metrics(&reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    Ptr text = length ? ROMlib_carbon_guest_memory(call->words[1], (size_t)length, 0) : NULL;
    Point* numerator = ROMlib_carbon_guest_memory(call->words[2], sizeof *numerator, 1);
    Point* denominator = ROMlib_carbon_guest_memory(call->words[3], sizeof *denominator, 1);
    FontInfo* output = call->words[4] ? ROMlib_carbon_guest_memory(call->words[4], sizeof *output, 1) : NULL;
    if ((length && !text) || !numerator || !denominator || (call->words[4] && !output))
        return 0;
    call->words[0] = (int32)C_StdTxMeas(length, text, numerator, denominator, output);
    return 1;
}

static int carbon_font_manager_NQDCharExtra(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("NQDCharExtra", 0x1d42c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!thePort)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!(((const Byte*)thePort)[6] & 0x80))
        return 1;

    _Alignas(8) INTEGER family = PORT_TX_FONT_X(thePort);
    _Alignas(8) INTEGER size = PORT_TX_SIZE_X(thePort);
    const uint32 normalize[] = {US_TO_SYN68K(&family), US_TO_SYN68K(&size)};
    if (!cfp_private(&reference, 0x2b0ac, normalize, NELEM(normalize), NULL))
        return 0;
    _Alignas(8) Byte modes[2] = {0, 0};
    const uint32 font_mode[] = {(int32)CW(family), US_TO_SYN68K(modes), US_TO_SYN68K(modes + 1)};
    if (!cfp_private(&reference, 0x2b10c, font_mode, NELEM(font_mode), NULL))
        return 0;
    const int16 point_size = CW(size);
    if (point_size <= 0)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const int32 extra = modes[0] || modes[1] ? (int32)call->words[0] / point_size : 0;
    const int32 bounded = extra > 0x7ffff ? 0x7ffff : extra < -0x7ffff ? -0x7ffff : extra;
    const int16 packed_extra = (int16)(bounded >= 0 ? bounded / 16 : (bounded - 15) / 16);
    ((CGrafPtr)thePort)->chExtra = CW(packed_extra);
    return 1;
}

static int16 font_manager_companion_fond_word(const Byte* bytes)
{
    return (int16)(((uint16)bytes[0] << 8) | bytes[1]);
}

static int carbon_font_manager___RealFont(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = font_manager_companion_reference("__RealFont", 0x5eac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if ((int16)call->words[1] < 0) {
        call->words[0] = 0;
        return 1;
    }

    _Alignas(8) INTEGER family = CW((int16)call->words[0]);
    _Alignas(8) INTEGER size = CW((int16)call->words[1]);
    const uint32 normalize[] = {US_TO_SYN68K(&family), US_TO_SYN68K(&size)};
    if (!cfp_private(&reference, 0x2b0ac, normalize, NELEM(normalize), NULL))
        return 0;

    // Keep the original FOND lookup order, including multiple resource maps.
    const uint32* top_map = ROMlib_carbon_guest_memory(0xa50, sizeof(*top_map), 0);
    if (!top_map)
        return 0;
    _Alignas(8) uint32 map_cursor = *top_map;
    _Alignas(8) INTEGER home = 0;
    const uint32 lookup[] = {(int32)CW(family), US_TO_SYN68K(&map_cursor), US_TO_SYN68K(&home)};
    bool matched = false;
    for (;;) {
        const uint32 previous_map = map_cursor;
        uint32 address;
        if (!cfp_private(&reference, 0x2b2a4, lookup, NELEM(lookup), &address))
            return 0;
        if (!address || matched)
            break;
        if (map_cursor == previous_map)
            return ROMlib_carbon_invoke_frame(reference.function, call);

        Handle fond = ROMlib_carbon_try_guest_memory(address, sizeof(HIDDEN_Ptr), 0);
        if (!fond)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        const INTEGER saved_memerr = MemErr;
        const Size bytes = GetHandleSize(fond);
        MemErr = saved_memerr;
        uint32 data_address;
        memcpy(&data_address, fond, sizeof(data_address));
        const Byte* data = bytes >= 0x36 ? ROMlib_carbon_try_guest_memory(CL(data_address), (size_t)bytes, 0) : NULL;
        if (!data)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        const int16 last_association = font_manager_companion_fond_word(data + 0x34);
        if (last_association < 0 || last_association >= (bytes - 0x36) / 6)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        const Byte* association = data + 0x36;
        for (int index = 0; index <= last_association; ++index, association += 6) {
            const int16 strike_size = font_manager_companion_fond_word(association);
            if (strike_size == CW(size)) {
                matched = true;
                break;
            }
            if (strike_size == 0 || strike_size == -1) {
                const uint16 sfnt = (uint16)font_manager_companion_fond_word(association + 4);
                const uint32 font_key = ((uint32)sfnt << 16) | (uint32)(int32)CW(home);
                uint32 minimum;
                if (!cfp_private(&reference, 0x2b0c4, &font_key, 1, &minimum))
                    return 0;
                if ((int32)minimum <= CW(size)) {
                    matched = true;
                    break;
                }
            }
        }
    }
    call->words[0] = matched;
    return 1;
}

static int carbon_font_manager_fs_OpenFonts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("fs_OpenFonts", 0x6f88, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    void* storage = ROMlib_carbon_guest_memory(call->words[0], 36, 1);
    void* requirements = ROMlib_carbon_guest_memory(call->words[1], 32, 1);
    if (!storage || !requirements)
        return 0;
    const uint32 sizes[8] = {CL(0x33c), CL(0x404), CL(0x834)};
    memset(storage, 0, 36);
    memcpy(requirements, sizes, sizeof sizes);
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager_fs_Initialize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("fs_Initialize", 0x6fe4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 input = call->words[0];
    uint32 state, workspace;
    if (!input || !cfp_get(input + 4, &state) || !state || !cfp_get(input + 8, &workspace) || !workspace ||
        !ROMlib_carbon_guest_memory(state, 0x1a4, 1) || !ROMlib_carbon_guest_memory(workspace, 0x834, 1))
        return 0;
    if (!cfp_write(state + 0x20, input + 4) || !cfp_private(&ref, 0x177ec, &workspace, 1, NULL) ||
        !toolbox_utils_write_half(state + 0x1a2, 1))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager_fs_SizeOfOutlines(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("fs_SizeOfOutlines", 0x7af8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 state;
    uint16 flags, count;
    if (!call->words[0] || !cfp_get(call->words[0] + 4, &state) || !state ||
        !toolbox_utils_read_half(state + 0x1a2, &flags))
        return 0;
    if ((flags & 0x37) != 0x37) {
        call->words[0] = 0x1005;
        return 1;
    }
    if (!call->words[1] || !toolbox_utils_read_half(state + 0xcc, &count))
        return 0;
    uint32 size = 0;
    if ((int16)count > 0) {
        uint32 blocks, outline_offset, outline_block;
        uint16 end_point;
        if (!cfp_get(state + 0x20, &blocks) || !blocks || !cfp_get(blocks + 0xc, &outline_block) || !outline_block ||
            !cfp_get(state + 0x60, &outline_offset) ||
            !toolbox_utils_read_half(outline_block + outline_offset + 2 * (count - 1), &end_point))
            return 0;
        size = 0x5a + 4 * (uint32)count + 9 * (int32)(int16)end_point;
    }
    if (!cfp_write(call->words[1] + 0x62, size))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager___LowestPPEM(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("__LowestPPEM", 0x5e4c, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    Handle font = call->words[0] ? ROMlib_carbon_guest_memory(call->words[0], sizeof(HIDDEN_Ptr), 0) : NULL;
    if (!font)
        return 0;
    INTEGER resource_id = 0;
    C_GetResInfo(font, &resource_id, NULL, NULL);
    const uint32 key = (uint32)(uint16)CW(resource_id) << 16 | (uint32)(int32)C_HomeResFile(font);
    return cfp_private(&ref, 0x2b0c4, &key, 1, &call->words[0]);
}

static int carbon_font_manager___IsOutline(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("__IsOutline", 0xebb4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 status, handle, state;
    if (!cfp_private(&ref, 0x2b31c, call->words, 2, &status) || !cfp_get(0xb2a, &handle) ||
        !cfp_private(&ref, 0x2b334, &handle, 1, NULL))
        return 0;
    call->words[0] = 0;
    if (status || !handle)
        return 1;
    if (!cfp_get(handle, &state))
        return 0;
    if (!state)
        return 1;
    const Byte* outline = ROMlib_carbon_guest_memory(state + 0x436, 1, 0);
    if (!outline)
        return 0;
    call->words[0] = *outline != 0;
    return 1;
}

static int carbon_font_manager___FlushFonts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("__FlushFonts", 0x6c04, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 handle, cache;
    const uint32 all = UINT32_MAX;
    if (!cfp_get(0xb2a, &handle) || !cfp_get(US_TO_SYN68K(ref.toc) - 0x320, &cache) || !cache ||
        !cfp_private(&ref, 0x2b3c4, &handle, 1, NULL) || !cfp_write(0xb2a, handle) || !cfp_write(0xb4c, all) ||
        !toolbox_utils_write_half(cache + 0x10, UINT16_MAX) || !toolbox_utils_write_half(cache + 0x12, UINT16_MAX) ||
        !cfp_private(&ref, 0x2b934, &all, 1, NULL) || !cfp_private(&ref, 0x2b43c, NULL, 0, NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager_RegisterFontsInFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("RegisterFontsInFile", 0xbed8, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 registration[] = {(int16)call->words[0], 0};
    if (!cfp_private(&ref, 0x2bcf4, registration, NELEM(registration), NULL) ||
        !cfp_private(&ref, 0xbdbc, registration, 1, NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_font_manager_UnregisterFontsInFile(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("UnregisterFontsInFile", 0xbf1c, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 file = (int16)call->words[0];
    return cfp_private(&ref, 0x2b3dc, &file, 1, NULL) && cfp_private(&ref, 0x2bd0c, &file, 1, NULL) &&
           cfp_private(&ref, 0xaaf0, &file, 1, &call->words[0]);
}

enum { font_scaler_outline_ready = 0x37, font_scaler_bad_state = 0x1005, font_scaler_bad_archive = 0x1600 };

static int font_scaler_result(ROMlib_carbon_ppc_frame* call, uint32 status)
{
    call->words[0] = status;
    return 1;
}

static int font_scaler_outline_state(uint32 input, uint32* state, uint16* flags)
{
    return input && cfp_get(input + 4, state) && *state && toolbox_utils_read_half(*state + 0x1a2, flags);
}

static int font_scaler_archive_check(uint32 archive, uint32* size)
{
    uint32 signature;
    Byte marker;
    return archive && cfp_get(archive, &signature) && signature == 0xa1986689 && cfp_get(archive + 4, size) &&
           *size >= 0x51 && *size <= UINT32_MAX - archive && ROMlib_carbon_guest_memory(archive, *size, 0) &&
           toolbox_utils_read_byte(archive + *size - 1, &marker) && marker == 0xa5;
}

static int carbon_font_manager_fs_SaveOutlines(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("fs_SaveOutlines", 0x7b64, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0], output = call->words[1];
    uint32 state;
    uint16 flags, contours;
    if (!font_scaler_outline_state(input, &state, &flags))
        return 0;
    if ((flags & font_scaler_outline_ready) != font_scaler_outline_ready)
        return font_scaler_result(call, font_scaler_bad_state);
    if (!toolbox_utils_read_half(state + 0xcc, &contours))
        return 0;
    if ((int16)contours <= 0)
        return font_scaler_result(call, 0);

    uint32 fragments, fragment, archive, offsets[5];
    const uint32 pointer_offsets[] = {0x5c, 0x60, 0x74, 0x78, 0x7c};
    if (!output || !ROMlib_carbon_guest_memory(output, 0x34, 0) || !cfp_get(input + 0x34, &archive) || !archive ||
        !cfp_get(state + 0x20, &fragments) || !fragments || !cfp_get(fragments + 0xc, &fragment) || !fragment)
        return 0;
    for (unsigned i = 0; i < NELEM(offsets); ++i)
        if (!cfp_get(state + pointer_offsets[i], &offsets[i]))
            return 0;

    uint16 last_point;
    if (!toolbox_utils_read_half(fragment + offsets[1] + 2 * (contours - 1), &last_point) || (int16)last_point < -1)
        return font_scaler_result(call, font_scaler_bad_archive);
    const uint32 points = (int16)last_point + 1;
    const uint32 size = 0x51 + 4 * (uint32)contours + 9 * points;
    Byte* data = ROMlib_carbon_guest_memory(archive, size, 1);
    if (!data)
        return 0;
    uint32 header[19] = {CL(0xa1986689), CL(size)};
    const uint32 output_offsets[] = {0x14, 0x18, 0x1c, 0x24, 0x28, 0x2c, 0x30};
    for (unsigned i = 0; i < NELEM(output_offsets); ++i) {
        uint32 field;
        if (!cfp_get(output + output_offsets[i], &field))
            return 0;
        header[2 + i] = CL(field);
    }
    const uint32 state_offsets[] = {0xee, 0xec, 0xe0, 0xe2, 0xe4, 0xe6, 0xe8, 0xea};
    for (unsigned i = 0; i < NELEM(state_offsets); ++i) {
        uint16 field;
        if (!toolbox_utils_read_half(state + state_offsets[i], &field))
            return 0;
        header[9 + i] = CL(i >= 2 && i <= 5 ? (int32)(int16)field : (uint32)field);
    }
    uint32 transform, scan;
    if (!cfp_get(state + 0x1a4, &transform) || !cfp_get(state + 0x22c, &scan))
        return 0;
    header[17] = CL(transform);
    header[18] = CL(scan);
    const uint32 lengths[] = {2 * contours, 2 * contours, 4 * points, 4 * points, points};
    const void* sources[NELEM(offsets)];
    for (unsigned i = 0; i < NELEM(sources); ++i) {
        sources[i] = lengths[i] ? ROMlib_carbon_guest_memory(fragment + offsets[i], lengths[i], 0) : NULL;
        if (lengths[i] && !sources[i])
            return 0;
    }
    memcpy(data, header, sizeof header);
    const uint16 encoded = CW(contours);
    memcpy(data + 0x4c, &encoded, sizeof encoded);
    uint32 cursor = 0x4e;
    for (unsigned i = 0; i < NELEM(sources); ++i) {
        if (lengths[i])
            memmove(data + cursor, sources[i], lengths[i]);
        cursor += lengths[i] + (i == 1 ? 2 : 0);
    }
    data[size - 1] = 0xa5;
    return toolbox_utils_write_half(state + 0x1a2, font_scaler_outline_ready) && font_scaler_result(call, 0);
}

static int carbon_font_manager_fs_RestoreOutlines(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("fs_RestoreOutlines", 0x7d9c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0], output = call->words[1];
    uint32 state, archive, size;
    uint16 flags;
    if (!font_scaler_outline_state(input, &state, &flags))
        return 0;
    if (!(flags & 1))
        return font_scaler_result(call, font_scaler_bad_state);
    if (!cfp_get(input + 0x34, &archive) || !font_scaler_archive_check(archive, &size))
        return font_scaler_result(call, font_scaler_bad_archive);
    if (!output || !ROMlib_carbon_guest_memory(output, 0x62, 1))
        return 0;

    const uint32 output_offsets[] = {0x14, 0x18, 0x1c, 0x24, 0x28, 0x2c, 0x30};
    for (unsigned i = 0; i < NELEM(output_offsets); ++i)
        if (!cfp_move(output + output_offsets[i], archive + 8 + 4 * i, 4))
            return 0;
    const uint32 scan_offsets[] = {0x24, 0x30, 0x2c, 0x38, 0x34};
    for (unsigned i = 0; i < NELEM(scan_offsets); ++i)
        if (!cfp_move(output + 0x58 + 2 * i, archive + scan_offsets[i] + 2, 2))
            return 0;
    return cfp_write(output + 0x54, 0) && toolbox_utils_write_half(state + 0x1a2, font_scaler_outline_ready) &&
           font_manager_companion_byte(state + 0x197, 1) && font_scaler_result(call, 0);
}

static int carbon_font_manager_FontObjectForQDFontRequest(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("FontObjectForQDFontRequest", 0xea7c, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[2];
    const Byte request = call->words[1];
    _Alignas(8) uint32 scratch[2] = {0};
    const uint32 prepare[] = {(int16)call->words[0], request, US_TO_SYN68K(scratch), US_TO_SYN68K(scratch + 1)};
    uint32 error, object = 0, properties = 8;
    if (!cfp_private(&ref, 0x2b34c, prepare, NELEM(prepare), &error))
        return 0;
    if (!error) {
        uint32 handle, state, key, type;
        Byte face;
        if (!cfp_get(0xb2a, &handle) || !handle || !cfp_get(handle, &state) || !state ||
            !cfp_get(state + 0x69a, &key) || !cfp_get(state + 0x68e, &type) ||
            !toolbox_utils_read_byte(state + 0x6a7, &face))
            return 0;
        const uint32 lookup[] = {(int16)key, key, type};
        uint16 old_family, family;
        if (!cfp_private(&ref, 0x2b874, lookup, NELEM(lookup), &object) || !cfp_get(handle, &state) || !state ||
            !toolbox_utils_read_half(state + 0x41c, &old_family) || !toolbox_utils_read_half(state + 0x648, &family))
            return 0;
        properties = old_family != family;
        if (face != request)
            properties |= (face & (Byte)~request) ? 4 : 2;
    }
    return (!output || cfp_write(output, properties)) && font_scaler_result(call, object);
}

static int carbon_font_manager_QDFontFromFontObject(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("QDFontFromFontObject", 0xb8f0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 encoded_key = 0;
    const uint32 info[] = {call->words[0], 0, US_TO_SYN68K(&encoded_key)};
    Byte* resource_load = ROMlib_carbon_guest_memory(0xa5e, 1, 1);
    if (!resource_load || !call->words[1] || !call->words[2] || !ROMlib_carbon_guest_memory(call->words[1], 2, 1) ||
        !ROMlib_carbon_guest_memory(call->words[2], 1, 1))
        return 0;
    const Byte original_load = *resource_load;
    const int16 original_map = C_CurResFile();
    if (!cfp_private(&ref, 0x2bc7c, info, NELEM(info), NULL))
        return 0;
    const uint32 key = CL(encoded_key);
    const int16 font_id = key >> 16;
    C_UseResFile((int16)key);
    *resource_load = 0;
    const Handle exists = C_Get1Resource(TICK("sfnt"), font_id);
    const Handle alternative = exists ? NULL : C_Get1Resource(TICK("afnt"), font_id);
    *resource_load = 1;
    int32 result = -1;
    if (exists || alternative) {
        const int16 count = C_Count1Resources(TICK("FOND"));
        for (int i = count; i > 0 && result == -1; --i) {
            Handle family = C_Get1IndResource(TICK("FOND"), i);
            uint32 extent;
            const uint32 address = US_TO_SYN68K_CHECK0(family);
            if (!address || !cfp_handle_data(address, &extent, 0) || extent < 0x36)
                continue;
            uint32 data;
            uint16 last;
            if (!cfp_get(address, &data) || !data || !toolbox_utils_read_half(data + 0x34, &last))
                continue;
            const int entries = (int16)last + 1;
            for (int j = 0; j < entries && (uint32)(0x36 + (j + 1) * 6) <= extent; ++j) {
                const uint32 entry = data + 0x36 + j * 6;
                uint16 size, id;
                if (!toolbox_utils_read_half(entry, &size) || !toolbox_utils_read_half(entry + 4, &id) ||
                    (int16)size > 0)
                    break;
                if ((int16)id == font_id) {
                    Byte face;
                    if (toolbox_utils_read_byte(entry + 3, &face) &&
                        font_manager_companion_byte(call->words[2], face)) {
                        C_GetResInfo(family, ROMlib_carbon_guest_memory(call->words[1], 2, 1), NULL, NULL);
                        result = C_ResError();
                    }
                    break;
                }
            }
        }
    }
    C_UseResFile(original_map);
    *resource_load = original_load;
    return font_scaler_result(call, result);
}

static int carbon_font_manager_StandardGlyphs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("StandardGlyphs", 0x2aacc, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 request = call->words[0], toc = US_TO_SYN68K(ref.toc);
    uint32 slot, client, scratch;
    if (!request || !ROMlib_carbon_guest_memory(request, 0x34, 0) || !cfp_get(toc - 0x30, &slot) || !slot ||
        !cfp_get(slot, &scratch) || !cfp_get(toc - 0x2c, &client))
        return 0;
    if (!scratch) {
        const uint32 setup[] = {client, toc + 0x1c98, TICK("UIS ")};
        const uint32 create[] = {client, 0};
        if (!cfp_private(&ref, 0x2bea4, setup, NELEM(setup), NULL) ||
            !cfp_private(&ref, 0x2bebc, create, NELEM(create), &scratch) || !cfp_write(slot, scratch))
            return 0;
        if (!scratch)
            return font_scaler_result(call, -108);
    }

    _Alignas(8) uint32 glyphs[21] = {[2] = CL(0x1c), [5] = CL(0x20000)};
    _Alignas(8) uint32 origin[2];
    const uint32 glyph_address = US_TO_SYN68K(glyphs);
    const uint32 restore[] = {request, scratch, 0, glyph_address};
    uint32 status;
    if (!cfp_private(&ref, 0x2bed4, restore, NELEM(restore), &status))
        return 0;
    bool drawn = true;
    if (!status) {
        uint32 format;
        drawn = cfp_get(request + 0x30, &format) && cfp_move(US_TO_SYN68K(origin), request + 0x14, sizeof origin);
        if (drawn) {
            const uint32 draw[] = {glyph_address, 0, CL(glyphs[0]), format, US_TO_SYN68K(origin)};
            drawn = cfp_private(&ref, 0x26c18, draw, NELEM(draw), &status);
        }
    }
    const bool released = cfp_private(&ref, 0x2beec, &glyph_address, 1, NULL);
    return drawn && released && font_scaler_result(call, status);
}

static int carbon_font_manager_QDGetImageBoundingBox(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("QDGetImageBoundingBox", 0x2aa74, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    uint32 flags;
    if (!args[0] || !cfp_get(args[0] + 0x14, &flags))
        return 0;
    if (flags & 0x20000) {
        const uint32 transformed[] = {args[0], 0, args[1], args[2], args[3], args[4]};
        return cfp_private(&ref, 0x2aee4, transformed, NELEM(transformed), &call->words[0]);
    }
    const uint32 regular[] = {args[0], args[1], args[2], args[4]};
    return cfp_private(&ref, 0x29e68, regular, NELEM(regular), &call->words[0]);
}

static int carbon_font_manager_NotifyFontManager(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("NotifyFontManager", 0x62a0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32* args = call->words;
    const uint32 operation = args[6], type = args[1], id = (int16)args[2], file = (int16)args[3];
    if (operation > 4)
        return 1;
    const uint32 register_args[] = {file, 0};
    if (operation == 0)
        return cfp_private(&ref, 0x2bcf4, register_args, NELEM(register_args), &call->words[0]);
    if (operation == 1 && type != TICK("FOND"))
        return 1;
    if (operation >= 2 && type == TICK("sfnt")) {
        const uint32 key = (id << 16) | file;
        if (!cfp_private(&ref, 0x2b934, &key, 1, NULL))
            return 0;
    }
    const uint32 changed[] = {id, file, type};
    return cfp_private(&ref, 0x2b3f4, changed, NELEM(changed), &call->words[0]) &&
           (operation != 4 || cfp_private(&ref, 0x2bcf4, register_args, NELEM(register_args), &call->words[0]));
}

static int carbon_font_manager___InitFonts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("__InitFonts", 0x5fec, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    Byte initialize;
    if (!toolbox_utils_read_byte(0xd42, &initialize))
        return 0;
    if (!initialize)
        return font_scaler_result(call, 0);
    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 table, settings, driver, scaler_flag, trap_address;
    const uint32 get_trap[] = {0xa901, 1};
    if (!cfp_get(toc - 0x340, &table) || !table || !cfp_get(toc - 0x348, &driver) ||
        !cfp_get(toc - 0x344, &scaler_flag) || !cfp_get(toc - 0x33c, &settings) || !settings ||
        !cfp_get(settings, &settings) || !font_manager_companion_byte(0xa63, 0) ||
        !font_manager_companion_byte(0xbf4, 0) || !font_manager_companion_byte(0x987, 12) ||
        !cfp_move(0x9b2, table, 28) || !cfp_private(&ref, 0x2b784, get_trap, NELEM(get_trap), &trap_address) ||
        !cfp_write(0x8e0, trap_address))
        return 0;
    uint16 driver_ref;
    const uint32 open[] = {driver, US_TO_SYN68K(&driver_ref)};
    uint32 status;
    Byte flags;
    if (!cfp_private(&ref, 0x2b79c, open, NELEM(open), &status) || !toolbox_utils_read_byte(0x15e, &flags) ||
        (status && !(flags & 0x80) && (!scaler_flag || !font_manager_companion_byte(scaler_flag, 1))))
        return 0;

    _Alignas(8) uint32 request[4] = {CL(12), 0, CL(settings), CL(settings)};
    const uint32 swap = US_TO_SYN68K(request);
    uint32 output, bitmap, address, top;
    if (!cfp_private(&ref, 0x2b7b4, &swap, 1, &output) || !output || !cfp_get(output + 2, &bitmap) || !bitmap ||
        !cfp_get(bitmap, &address) || !cfp_get(0x2ae, &top))
        return 0;
    if (address < top) {
        uint32 find[] = {TICK("FONT"), 12};
        if (!cfp_private(&ref, 0x2b7cc, find, NELEM(find), &bitmap))
            return 0;
        if (!bitmap) {
            find[0] = TICK("NFNT");
            if (!cfp_private(&ref, 0x2b7cc, find, NELEM(find), &bitmap))
                return 0;
        }
    }
    return cfp_write(0x980, bitmap) && font_manager_companion_byte(0xd42, 0) && font_scaler_result(call, bitmap);
}

static int carbon_font_manager_QDTextINIT(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("QDTextINIT", 0x1d5b4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 previous, system, expansion, routine[] = {0, 0x3f1, 1}, descriptor;
    if (!cfp_get(0x2b6, &expansion) || !expansion || !cfp_get(toc - 0x80, &routine[0]) ||
        !cfp_private(&ref, 0x2bd6c, NULL, 0, &previous) || !cfp_private(&ref, 0x2bd84, NULL, 0, &system) ||
        !cfp_private(&ref, 0x2bd9c, &system, 1, NULL))
        return 0;
    const bool installed =
        cfp_private(&ref, 0x2bdb4, routine, NELEM(routine), &descriptor) && cfp_write(expansion + 0x2da, descriptor);
    if (!cfp_private(&ref, 0x2bd9c, &previous, 1, NULL) || !installed)
        return 0;

    const uint32 create_device[] = {0, (uint32)-1};
    const uint32 no_device = 25;
    uint32 device_slot, device, region, gd, pixmap_handle, pixmap, calculation[] = {0, 0x808};
    if (!cfp_get(toc - 0xb4, &device_slot) || !device_slot ||
        !cfp_private(&ref, 0x2bdcc, create_device, NELEM(create_device), &device) || !cfp_write(device_slot, device))
        return 0;
    if (!device && !cfp_private(&ref, 0x2b664, &no_device, 1, NULL))
        return 0;
    if (!cfp_private(&ref, 0x2bde4, NULL, 0, &region) || !cfp_write(toc + 0x40c4, region))
        return 0;
    if (!region && !cfp_private(&ref, 0x2b664, &no_device, 1, NULL))
        return 0;
    if (!device || !region || !cfp_get(device, &gd) || !gd || !cfp_get(gd + 0x16, &pixmap_handle) || !pixmap_handle ||
        !cfp_get(pixmap_handle, &pixmap) || !pixmap || !cfp_get(pixmap + 0x2a, &calculation[0]) ||
        !cfp_private(&ref, 0x2bdfc, calculation, NELEM(calculation), NULL))
        return 0;

    uint32 colors, contents, color_template, zero_buffer;
    const uint32 color_table_size = 24;
    if (!cfp_private(&ref, 0x2be14, &color_table_size, 1, &colors) || !colors || !cfp_write(toc + 0x21b8, colors) ||
        !cfp_get(colors, &contents) || !contents || !cfp_get(toc - 0x88, &color_template) || !color_template ||
        !cfp_get(toc - 0x94, &zero_buffer))
        return 0;
    return cfp_write(contents, 1) && toolbox_utils_write_half(contents + 4, 0x8000) &&
           toolbox_utils_write_half(contents + 6, 1) && cfp_move(contents + 0xa, toc + 0x1490, 6) &&
           toolbox_utils_write_half(contents + 0x10, 1) && cfp_move(contents + 0x12, color_template, 6) &&
           font_manager_companion_byte(0x903, 0) && font_manager_companion_byte(0x986, 0) && cfp_write(0xdc4, 0) &&
           cfp_clear(zero_buffer, 0x1f04);
}

static int carbon_font_manager_QDPositionDeviceGlyphs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("QDPositionDeviceGlyphs", 0x2a36c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 layout = args[0], output = args[3];
    uint32 count, flags = 0;
    if (!layout || !output || !cfp_get(layout, &count) || (count && !cfp_get(layout + 0x2c, &flags)))
        return 0;
    if (!count || (flags & 0x01000000))
        return cfp_clear(output, 8) && font_scaler_result(call, 0);

    uint32 format, status, angle;
    if (!cfp_private(&ref, 0x24e0c, &layout, 1, NULL) || !cfp_get(US_TO_SYN68K(ref.toc) + 0x1db0, &format))
        return 0;
    const uint32 position[] = {layout, args[1], output, format, 0x9ffc};
    if (!cfp_private(&ref, 0x28508, position, NELEM(position), &status) || !cfp_get(layout + 0x28, &angle))
        return 0;
    if (status || !angle)
        return font_scaler_result(call, status);
    const Rect* measured = ROMlib_carbon_guest_memory(output, sizeof(Rect), 0);
    if (!measured)
        return 0;
    const int16 top = CW(measured->top), left = CW(measured->left);
    const int16 bottom = CW(measured->bottom), right = CW(measured->right);
    Rect rotated;
    if (angle == (uint32)-0x5a0000)
        rotated = (Rect){CW(left), CW(-bottom), CW(right), CW(-top)};
    else if (angle == 0x5a0000)
        rotated = (Rect){CW(-right), CW(top), CW(-left), CW(bottom)};
    else if (angle == 0xb40000 || angle == (uint32)-0xb40000)
        rotated = (Rect){CW(-bottom), CW(-right), CW(-top), CW(-left)};
    else {
        const uint32 exact[] = {layout, args[1], 0, count, args[2], output};
        return cfp_private(&ref, 0x2aee4, exact, NELEM(exact), &call->words[0]);
    }
    void* destination = ROMlib_carbon_guest_memory(output, sizeof(Rect), 1);
    if (!destination)
        return 0;
    memcpy(destination, &rotated, sizeof rotated);
    return font_scaler_result(call, 0);
}

static int carbon_font_manager_RenderGlyphRecordArray(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("RenderGlyphRecordArray", 0x2abd0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32* args = call->words;
    const uint32 layout = args[0], toc = US_TO_SYN68K(ref.toc);
    uint32 graphics, port, procs = 0, picture_proc, exp, default_proc;
    uint16 version;
    if (!layout || !cfp_private(&ref, 0x2b6dc, NULL, 0, &graphics) || !graphics || !cfp_get(graphics + 0xca, &port) ||
        !port || !toolbox_utils_read_half(port + 6, &version) || ((int16)version < 0 && !cfp_get(port + 0x68, &procs)))
        return 0;
    if (procs) {
        if (!cfp_get(procs + 0x3c, &picture_proc) || !cfp_get(0x2b6, &exp) || !exp ||
            !cfp_get(exp + 0x2da, &default_proc))
            return 0;
        if (picture_proc != default_proc) {
            const uint32 slot = toc + 0x1c20;
            uint32 allocator, client;
            if (!cfp_get(slot, &allocator))
                return 0;
            if (!allocator) {
                if (!cfp_get(toc - 0x2c, &client))
                    return 0;
                const uint32 setup[] = {client, toc + 0x1c98, TICK("UIS ")};
                const uint32 create[] = {client, 0};
                if (!cfp_private(&ref, 0x2bea4, setup, NELEM(setup), NULL) ||
                    !cfp_private(&ref, 0x2bebc, create, NELEM(create), &allocator) || !cfp_write(slot, allocator))
                    return 0;
                if (!allocator)
                    return font_scaler_result(call, -108);
            }
            _Alignas(8) Rect measured;
            uint32 rectangle = args[4], status;
            if (!rectangle) {
                rectangle = US_TO_SYN68K(&measured);
                const uint32 bounds[] = {layout, 0, args[1], args[2], args[3], rectangle};
                if (!cfp_private(&ref, 0x2aee4, bounds, NELEM(bounds), &status))
                    return 0;
                if (status)
                    return font_scaler_result(call, status);
            }
            const Rect* bounds = ROMlib_carbon_guest_memory(rectangle, sizeof(Rect), 0);
            if (!bounds)
                return 0;
            _Alignas(8) uint32 fixed[] = {
                CL((uint32)CW(bounds->left) << 16),
                CL((uint32)CW(bounds->top) << 16),
                CL((uint32)CW(bounds->right) << 16),
                CL((uint32)CW(bounds->bottom) << 16),
            };
            uint32 stream = 0;
            const uint32 flatten[] = {layout,  0xc, args[5],   US_TO_SYN68K(fixed),
                                      0x10000, 0,   allocator, US_TO_SYN68K(&stream)};
            if (!cfp_private(&ref, 0x24e0c, &layout, 1, NULL) ||
                !cfp_private(&ref, 0x2bf04, flatten, NELEM(flatten), &status))
                return 0;
            stream = CL(stream);
            if (!stream)
                return font_scaler_result(call, status ? status : -108);
            uint32 emit[] = {stream, 0};
            const bool emitted = cfp_private(&ref, 0x2bf1c, &stream, 1, &emit[1]) &&
                                 cfp_private(&ref, 0x2af14, emit, NELEM(emit), &status);
            const bool released = cfp_private(&ref, 0x2bf34, &stream, 1, NULL);
            return emitted && released && font_scaler_result(call, status);
        }
    }
    uint32 features = args[3], status;
    if (features & 1) {
        if (!cfp_private(&ref, 0x24e0c, &layout, 1, NULL))
            return 0;
    }
    else {
        features |= 1;
        if (!cfp_private(&ref, 0x24f48, &layout, 1, &status))
            return 0;
        if (status)
            return font_scaler_result(call, status);
        uint32 angle, width;
        if (!cfp_get(layout + 0x28, &angle))
            return 0;
        const uint32 position[] = {layout, 0, features, US_TO_SYN68K(&width)};
        if (!angle) {
            if (!cfp_private(&ref, 0x2aefc, position, NELEM(position), &status))
                return 0;
            if (status)
                return font_scaler_result(call, status);
        }
    }
    const uint32 draw[] = {layout, args[1], args[2], features, args[5]};
    return cfp_private(&ref, 0x26c18, draw, NELEM(draw), &call->words[0]);
}


static int carbon_font_manager_FetchFontInfo(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("FetchFontInfo", 0x67ac, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    enum { font_error = 0x998 };
    const uint32 output = call->words[3];
    uint32 scale_slot, scale;
    if (!output || !ROMlib_carbon_try_guest_memory(output, 8, 1) ||
        !cfp_get(US_TO_SYN68K(ref.toc) - 0x32c, &scale_slot) || !scale_slot || !cfp_get(scale_slot, &scale))
        return 0;
    uint16 request[8] = {CW(call->words[0]), CW(call->words[1]), CW((uint8)call->words[2] << 8), 0,
                         CW(scale >> 16), CW(scale), CW(scale >> 16), CW(scale)};
    const uint32 swap = US_TO_SYN68K(request);
    uint16 error;
    if (!cfp_private(&ref, 0x2b7b4, &swap, 1, NULL) || !toolbox_utils_read_half(font_error, &error))
        return 0;
    if (error)
        return cfp_clear(output, 8) && font_scaler_result(call, (int16)error);

    uint32 handle, globals;
    if (!cfp_get(0xb2a, &handle) || !handle || !cfp_get(handle, &globals) || !globals ||
        globals > UINT32_MAX - 0x638)
        return 0;
    _Alignas(8) Byte temporary[16] = {0};
    const uint32 measure[] = {globals + 0x638, font_error, output, US_TO_SYN68K(temporary)};
    const uint32 finish[] = {US_TO_SYN68K(temporary), output};
    return cfp_private(&ref, 0x66d0, measure, NELEM(measure), NULL) &&
           cfp_private(&ref, 0x2b124, finish, NELEM(finish), NULL) &&
           toolbox_utils_read_half(font_error, &error) && font_scaler_result(call, (int16)error);
}

static bool font_manager_fond_allows_renumbering(uint32 handle)
{
    uint32 size;
    const Byte* data = cfp_handle_data(handle, &size, 0);
    if (!data || size < 0x32)
        return false;
    uint32 offset;
    memcpy(&offset, data + 0x2e, sizeof offset);
    offset = CL(offset);
    if (!offset || offset > size - 6)
        return false;
    uint16 count;
    memcpy(&count, data + offset + 4, sizeof count);
    count = CW(count);
    for (unsigned i = 0; i < count && i * 16 + 16 <= size - offset; ++i) {
        uint32 tag;
        memcpy(&tag, data + offset + i * 16 + 12, sizeof tag);
        if (CL(tag) == TICK("fdnm"))
            return true;
    }
    return false;
}

static int carbon_font_manager_FontRenumberingAllowed(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = font_manager_companion_reference("FontRenumberingAllowed", 0x6428, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const int16 previous = CurResFile(), file = call->words[0];
    UseResFile(file);
    uint32 map_handle, map = 0, following = 0;
    bool found = false;
    if (cfp_get(0xa50, &map_handle)) {
        for (unsigned i = 0; map_handle && i < 4096; ++i) {
            uint16 number;
            if (!cfp_get(map_handle, &map) || !map || map > UINT32_MAX - 0x15 ||
                !toolbox_utils_read_half(map + 0x14, &number) || !cfp_get(map + 0x10, &following))
                break;
            if ((int16)number == file || !following) {
                found = true;
                break;
            }
            map_handle = following;
        }
    }
    if (!found || !cfp_write(map + 0x10, 0)) {
        UseResFile(previous);
        return font_scaler_result(call, 0);
    }
    const BOOLEAN old_load = ResLoad;
    SetResLoad(TRUE);
    bool allowed = true;
    for (int index = 1; index <= INT16_MAX; ++index) {
        Handle family = Get1IndResource(TICK("FOND"), index);
        if (!family || ResError())
            break;
        uint16 id = 0;
        GetResInfo(family, (INTEGER*)&id, NULL, NULL);
        Byte requires_name = 0;
        const uint32 classify[] = {(uint32)(int32)(int16)CW(id), 0, US_TO_SYN68K(&requires_name)};
        if (!cfp_private(&ref, 0x2b10c, classify, NELEM(classify), NULL) ||
            (requires_name && !font_manager_fond_allows_renumbering(US_TO_SYN68K(family)))) {
            allowed = false;
            break;
        }
    }
    const bool restored = cfp_get(map_handle, &map) && map && cfp_write(map + 0x10, following);
    UseResFile(previous);
    SetResLoad(old_load);
    return restored && font_scaler_result(call, allowed);
}

#endif
