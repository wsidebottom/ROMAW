/*+===================================================================
  File:      script_companion.h

  Summary:   Native Script Manager entries for the System 9 ScriptUtils fragment.

  Classes:   None.

  Functions: Private ScriptUtils PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 ScriptUtils PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SCRIPT_COMPANION_H
#define ROMAW_CARBON_SCRIPT_COMPANION_H

static int script_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                      ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ScriptUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x116a4 && reference->toc &&
        reference->toc_offset == 0x324 && reference->toc_size == 0x73c)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

enum script_companion_result {
    script_result_void,
    script_result_byte,
    script_result_short,
    script_result_long,
};

struct script_companion_operation {
    uint32 default_worker;
    uint32 builtin_worker;
    uint32 selector;
    uint32 procedure;
    unsigned count;
    unsigned short_arguments;
    enum script_companion_result result;
    bool explicit_script;
    bool pass_script_record;
    uint32 missing_result;
};

static int script_companion_script(const ROMlib_carbon_reference* reference, bool explicit_script, int16_t requested,
                                   uint32* script, uint32* record, uint16* flags)
{
    const uint32 argument = (int32_t)requested;
    if (!cfp_private(reference, explicit_script ? 0x178c : 0x10658, &argument, explicit_script, script))
        return 0;
    *flags = 0;
    uint32 globals;
    return cfp_get(0xba0, &globals) && globals && cfp_get(globals + 0x72 + 4 * *script, record) &&
           (!*script || toolbox_utils_read_half(*record + 0x12, flags));
}

static int script_companion_dispatch(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                     const struct script_companion_operation* operation)
{
    uint32 script, record;
    uint16 flags;
    if (!script_companion_script(reference, operation->explicit_script,
                                 operation->explicit_script ? call->words[operation->count] : 0, &script, &record,
                                 &flags))
        return 0;
    uint32 args[12];
    const bool use_default = !script || (flags & 0x40);
    const bool use_callback = !use_default && (flags & 2);
    unsigned count = operation->count;
    for (unsigned i = 0; i < count; ++i) {
        uint32 argument;
        if (!ROMlib_carbon_frame_word(call, i, &argument))
            return 0;
        args[i] = operation->short_arguments & (1u << i) ? (int32_t)(int16_t)argument : argument;
    }
    uint32 result;
    if (use_callback) {
        _Alignas(8) uint32 callback = 0, context = 0;
        const uint32 lookup[] = {script, operation->selector, US_TO_SYN68K(&callback), US_TO_SYN68K(&context)};
        if (!cfp_private(reference, 0x1678, lookup, NELEM(lookup), NULL))
            return 0;
        if (!CL(callback))
            result = operation->missing_result;
        else {
            args[count++] = CL(context);
            memmove(args + 2, args, count * sizeof *args);
            args[0] = CL(callback);
            args[1] = operation->procedure;
            if (!cfp_private(reference, 0x106e8, args, count + 2, &result))
                return 0;
        }
    }
    else {
        uint32 worker =
            !use_default && operation->builtin_worker ? operation->builtin_worker : operation->default_worker;
        if ((worker == 0x10700 || worker == 0x10748))
            args[1] = (uint16)args[1];
        if (worker == 0x104bc)
            args[1] = (int32_t)(int16_t)args[1];
        if (operation->pass_script_record)
            args[count++] = record;
        if (!cfp_private(reference, worker, args, count, &result))
            return 0;
    }
    if (operation->result != script_result_void) {
        if (operation->result == script_result_short)
            result = (int32_t)(int16_t)result;
        else if (operation->result == script_result_byte)
            result = (Byte)result;
        call->words[0] = result;
    }
    return 1;
}

static int carbon_script___CharByte(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CharByte", 0xfac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10700, 0, 0x82060010, 0xee0, 2, 0x2, script_result_short, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___CharacterByteType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CharacterByteType", 0x1090, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10700, 0, 0x82060010, 0xee0, 2, 0x2, script_result_short, true, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___CharType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CharType", 0x117c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10748, 0, 0x82060012, 0xee0, 2, 0x2, script_result_short, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___CharacterType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CharacterType", 0x1260, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10748, 0, 0x82060012, 0xee0, 2, 0x2, script_result_short, true, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___ParseTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__ParseTable", 0x134c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10760, 0, 0x82040022, 0x3d0, 1, 0x0, script_result_byte, false, false, 1};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___FillParseTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FillParseTable", 0x1414, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10760, 0, 0x82040022, 0x3d0, 1, 0x0, script_result_byte, true, false, 1};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___DrawJust(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__DrawJust", 0x3628, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x690c, 0xfa14, 0x8008001e, 0x3ac0, 3, 0x6, script_result_void, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___DrawJustified(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__DrawJustified", 0x3730, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6840, 0xf894, 0x80160032, 0xfefc0, 6, 0x8, script_result_void, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___MeasureJust(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__MeasureJust", 0x3870, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6b24, 0xfce8, 0x800c0020, 0xfac0, 4, 0x6, script_result_void, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___MeasureJustified(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__MeasureJustified", 0x398c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6958, 0xfad0, 0x801a0034, 0x3fbfc0, 7, 0x10, script_result_void, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___Char2Pixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__Char2Pixel", 0x3ae8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6798, 0xff7c, 0x820c0016, 0x3aae0, 5, 0x1e, script_result_short, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___CharToPixel(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CharToPixel", 0x3c1c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6644, 0xfd5c, 0x821c0030, 0xfebfe0, 8, 0x30, script_result_short, false, true, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___Pixel2Char(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__Pixel2Char", 0x3da4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x65e0, 0x1028c, 0x820e0014, 0x3eae0, 5, 0xe, script_result_short, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___PixelToChar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__PixelToChar", 0x3ed8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x630c, 0xfff8, 0x8222002e, 0x3fbffe0, 9, 0x40, script_result_short, false, true, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___HiliteText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__HiliteText", 0x4084, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x67ec, 0x10328, 0x800e001c, 0x3eac0, 5, 0xe, script_result_void, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___PortionText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__PortionText", 0x41b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6c04, 0x104bc, 0x84080024, 0xff0, 2, 0x0, script_result_long, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___PortionLine(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__PortionLine", 0x42ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6b70, 0x10398, 0x84120036, 0x3fbf0, 5, 0x4, script_result_long, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___VisibleLength(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__VisibleLength", 0x4f9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x6c44, 0x10500, 0x84080028, 0xff0, 2, 0x0, script_result_long, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___Transliterate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__Transliterate", 0x5098, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10778, 0, 0x820e0018, 0xfbe0, 4, 0x4, script_result_short, false, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int carbon_script___TransliterateText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__TransliterateText", 0x5198, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    static const struct script_companion_operation operation = {
        0x10778, 0, 0x820e0018, 0xfbe0, 4, 0x4, script_result_short, true, false, 0};
    return script_companion_dispatch(&reference, call, &operation);
}

static int script_companion_font_family(int16_t family, uint32* script)
{
    uint16 actual = family;
    if ((family == 0 || family == 1) && !toolbox_utils_read_half(family == 1 ? 0x984 : 0xba6, &actual))
        return 0;
    const int16_t encoded = (uint16)(actual - 0x4000);
    *script = encoded < 0 ? 0 : ((uint16)encoded >> 9) + 1;
    return 1;
}

static int script_companion_port_font(const ROMlib_carbon_reference* reference, uint32* font)
{
    Byte use_system;
    uint32 quickdraw;
    *font = 0;
    if (!toolbox_utils_read_byte(0x8f3, &use_system) || !cfp_get(0x904, &quickdraw))
        return 0;
    if (use_system || !quickdraw)
        return 1;
    _Alignas(8) uint32 port = 0;
    const uint32 output = US_TO_SYN68K(&port);
    uint16 family;
    if (!cfp_private(reference, 0x109e8, &output, 1, NULL) || !toolbox_utils_read_half(CL(port) + 0x44, &family))
        return 0;
    *font = (int32_t)(int16_t)family;
    return 1;
}

static int script_companion_enabled(uint32 globals, uint32 script, bool* enabled)
{
    uint32 record;
    Byte active = 0;
    if (!cfp_get(globals + 0x72 + script * 4, &record) || (record && !toolbox_utils_read_byte(record + 4, &active)))
        return 0;
    *enabled = active != 0;
    return 1;
}

static int script_companion_font_script(int16_t family, bool international, uint32* result)
{
    uint32 globals, script;
    if (!cfp_get(0xba0, &globals) || !script_companion_font_family(family, &script))
        return 0;
    Byte* flags = ROMlib_carbon_guest_memory(globals + 6, 4, 1);
    if (!flags)
        return 0;
    flags[2] = flags[3] = 0;
    uint16 system;
    if (!toolbox_utils_read_half(globals + 0x26, &system))
        return 0;
    bool enabled;
    if (!script || script == 32) {
        const bool force = script == 32 ? international && flags[1] : flags[0] || (international && flags[1]);
        if (!force) {
            *result = 0;
            return 1;
        }
        flags[2] = UINT8_MAX;
    }
    else if (!international || script != system) {
        if (international && flags[1])
            flags[2] = UINT8_MAX;
        else {
            if (!script_companion_enabled(globals, script, &enabled))
                return 0;
            if (enabled) {
                *result = script;
                return 1;
            }
            flags[3] = UINT8_MAX;
        }
    }
    if (!script_companion_enabled(globals, system, &enabled))
        return 0;
    if (!enabled) {
        if (international)
            flags[3] = UINT8_MAX;
        flags[2] = 0;
    }
    *result = enabled ? system : 0;
    return 1;
}

static int script_companion_word_breaks(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                        int16_t requested)
{
    const uint32 text = call->words[0], table = call->words[4], output = call->words[5];
    const int16_t length = call->words[1], position = call->words[2];
    const Byte leading = call->words[3];
    const uint32 argument = (int32_t)requested;
    uint32 script;
    if (!cfp_private(reference, 0x178c, &argument, 1, &script))
        return 0;
    if (!script && !table) {
        INTEGER* offsets = ROMlib_carbon_guest_memory(output, 6 * sizeof *offsets, 1);
        Ptr bytes = length > 0 ? ROMlib_carbon_guest_memory(text, length, 0) : NULL;
        if (!offsets || (length > 0 && !bytes))
            return 0;
        _Alignas(16) INTEGER bounds[6];
        C_FindWord(bytes, length, position, leading != 0, NULL, bounds);
        memcpy(offsets, bounds, sizeof bounds);
        return 1;
    }
    const uint32 args[] = {text, (int32_t)length, (int32_t)position, leading, table, output, argument};
    return cfp_private(reference, 0x1908, args, NELEM(args), NULL);
}

static int script_companion_truncate(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                     uint32 text, uint32 length, int16_t where)
{
    uint32 script;
    if (!cfp_private(reference, 0x107d8, NULL, 0, &script))
        return 0;
    const uint32 args[] = {(uint32)(uint16)call->words[0] << 16, text, length, (int32_t)where, script};
    return cfp_private(reference, 0xba8c, args, NELEM(args), &call->words[0]);
}

static int carbon_script___Font2RealScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__Font2RealScript", 0x2058, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 script;
    if (!script_companion_font_family(call->words[0], &script))
        return 0;
    call->words[0] = script;
    return 1;
}

static int carbon_script___RealScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__RealScript", 0x2100, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte use_system;
    if (!toolbox_utils_read_byte(0x8f3, &use_system))
        return 0;
    if (use_system) {
        uint32 globals;
        uint16 system;
        if (!cfp_get(0xba0, &globals) || !toolbox_utils_read_half(globals + 0x26, &system))
            return 0;
        call->words[0] = (int32_t)(int16_t)system;
        return 1;
    }
    uint32 font;
    return script_companion_port_font(&reference, &font) && cfp_private(&reference, 0x106a0, &font, 1, &call->words[0]);
}

static int carbon_script___FontToScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FontToScript", 0x2144, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return script_companion_font_script(call->words[0], false, &call->words[0]);
}

static int carbon_script___FontScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FontScript", 0x223c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 font;
    return script_companion_port_font(&reference, &font) && cfp_private(&reference, 0x10670, &font, 1, &call->words[0]);
}

static int carbon_script___IntlScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__IntlScript", 0x2268, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 font;
    return script_companion_port_font(&reference, &font) && script_companion_font_script(font, true, &call->words[0]);
}

static int carbon_script___ScriptToRange(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__ScriptToRange", 0x24a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t requested = call->words[0];
    uint32 script = (int32_t)requested;
    if (requested == -1) {
        const uint32 variable = 0x12;
        if (!cfp_private(&reference, 0x10790, &variable, 1, &script))
            return 0;
    }
    else if (requested == -2 || requested == -3) {
        if (!cfp_private(&reference, 0x10d60, &script, 1, &script))
            return 0;
    }
    if (!(int16_t)script)
        call->words[0] = 0x3fff;
    else {
        const uint16 first = script * 512 + 0x3e00;
        const uint16 last = first + 0x1ff;
        call->words[0] = ((uint32)first << 16) | last;
    }
    return 1;
}

static int carbon_script___FindWord(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FindWord", 0x1cf0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return script_companion_word_breaks(&reference, call, -2);
}

static int carbon_script___NFindWord(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__NFindWord", 0x1d20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return script_companion_word_breaks(&reference, call, -2);
}

static int carbon_script___FindWordBreaks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FindWordBreaks", 0x1d50, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return script_companion_word_breaks(&reference, call, call->words[6]);
}

static int carbon_script___TruncString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__TruncString", 0xbd00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 buffer = call->words[1];
    Byte length;
    if (!toolbox_utils_read_byte(buffer, &length))
        return 0;
    _Alignas(8) uint32 size = CL(length);
    if (!script_companion_truncate(&reference, call, buffer + 1, US_TO_SYN68K(&size), call->words[2]))
        return 0;
    Byte* output = ROMlib_carbon_guest_memory(buffer, 1, 1);
    if (!output)
        return 0;
    *output = CL(size);
    return 1;
}

static int carbon_script___TruncText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__TruncText", 0xbd60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[2];
    uint16 length;
    if (!toolbox_utils_read_half(output, &length))
        return 0;
    _Alignas(8) uint32 size = CL((int32_t)(int16_t)length);
    return script_companion_truncate(&reference, call, call->words[1], US_TO_SYN68K(&size), call->words[3]) &&
           toolbox_utils_write_half(output, CL(size));
}

static int carbon_script___FindScriptRun(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FindScriptRun", 0x1f84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 script, table;
    if (!cfp_private(&reference, 0x10658, NULL, 0, &script) || !cfp_private(&reference, 0x1d80, &script, 1, &table))
        return 0;
    const uint32 text = call->words[0], length = call->words[1], consumed = call->words[2];
    if (table) {
        const uint32 args[] = {text, length, consumed, table};
        return cfp_private(&reference, 0x10688, args, NELEM(args), &call->words[0]);
    }
    _Alignas(8) uint32 callback = 0, context = 0;
    const uint32 lookup[] = {script, 0x820c0026, US_TO_SYN68K(&callback), US_TO_SYN68K(&context)};
    if (!cfp_private(&reference, 0x1678, lookup, NELEM(lookup), NULL))
        return 0;
    call->words[0] = 0;
    if (CL(callback)) {
        const uint32 args[] = {CL(callback), 0x3fe0, text, length, consumed, CL(context)};
        if (!cfp_private(&reference, 0x106e8, args, NELEM(args), &call->words[0]))
            return 0;
        call->words[0] = (int32_t)(int16_t)call->words[0];
    }
    return 1;
}

static int carbon_script___CleanupScriptApp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__CleanupScriptApp", 0xcd28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals, state;
    call->words[0] = 0;
    if (!cfp_get(0x2b6, &globals) || !cfp_get(globals + 0x178, &state))
        return 0;
    if (!state || state == UINT32_MAX)
        return 1;
    return cfp_private(&reference, 0x10970, &state, 1, NULL) && cfp_get(0x2b6, &globals) &&
           cfp_write(globals + 0x178, 0);
}

static int carbon_script___FindCharInSet(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__FindCharInSet", 0xcaf0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0], set = call->words[2], parse = call->words[3];
    const int32_t length = call->words[1];
    Byte set_size;
    call->words[0] = UINT32_MAX;
    if (!toolbox_utils_read_byte(set, &set_size))
        return 0;
    if (length <= 0 || !set_size)
        return 1;
    const Byte* bytes = ROMlib_carbon_guest_memory(text, length, 0);
    const Byte* choices = ROMlib_carbon_guest_memory(set + 1, set_size, 0);
    if (!bytes || !choices)
        return 0;
    for (int32_t offset = 0; offset < length;) {
        Byte kind;
        if (!toolbox_utils_read_byte(parse + (int8_t)bytes[offset], &kind))
            return 0;
        for (unsigned candidate = 0; candidate < set_size;) {
            Byte choice_kind;
            if (!toolbox_utils_read_byte(parse + (int8_t)choices[candidate], &choice_kind))
                return 0;
            if (kind == choice_kind && bytes[offset] == choices[candidate] &&
                (!kind ||
                 (offset + 1 < length && candidate + 1 < set_size && bytes[offset + 1] == choices[candidate + 1]))) {
                call->words[0] = offset;
                return 1;
            }
            candidate += choice_kind == 1 ? 2 : 1;
        }
        offset += kind == 1 ? 2 : 1;
    }
    return 1;
}

struct script_companion_field {
    Byte offset;
    Byte size;
};

static const struct script_companion_field script_companion_manager_fields[] = {
    {0, 2},    {2, 2},    {4, 1},    {5, 1},    {6, 1},    {7, 1},    {8, 1},
    {9, 1},    {0x16, 4}, {0x26, 2}, {0x28, 2}, {0x2a, 2}, {0x34, 2}, {0x3c, 2},
    {0x36, 4}, {0xa, 4},  {0xe, 4},  {0x3a, 2}, {0x5a, 1}, {0, 0},    {0x5c, 2},
};

static int carbon_script___GetScriptManagerVariable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__GetScriptManagerVariable", 0x2548, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint16 selector = call->words[0];
    call->words[0] = 0;
    if (selector > 0x2a || (selector & 1))
        return 1;
    if (selector == 0x2a)
        return cfp_private(&reference, 0x2508, NULL, 0, &call->words[0]);
    if (selector == 0x26) {
        uint32 process;
        return cfp_get(0x2b6, &process) && process && cfp_get(process + 0xe, &call->words[0]);
    }
    uint32 globals;
    if (!cfp_get(0xba0, &globals) || !globals)
        return 0;
    const uint32 index = selector / 2, address = globals + script_companion_manager_fields[index].offset;
    if (script_companion_manager_fields[index].size == 4)
        return cfp_get(address, &call->words[0]);
    if (script_companion_manager_fields[index].size == 2) {
        uint16 value;
        if (!toolbox_utils_read_half(address, &value))
            return 0;
        call->words[0] = value;
    }
    else {
        Byte value;
        if (!toolbox_utils_read_byte(address, &value))
            return 0;
        call->words[0] = value;
    }
    return 1;
}

static bool script_companion_write_field(uint32 base, struct script_companion_field field, uint32 value)
{
    if (field.size == 4)
        return cfp_write(base + field.offset, value);
    if (field.size == 2)
        return toolbox_utils_write_half(base + field.offset, (uint16)value);
    Byte* output = ROMlib_carbon_guest_memory(base + field.offset, 1, 1);
    if (!output)
        return false;
    *output = (Byte)value;
    return true;
}

static int carbon_script___SetScriptManagerVariable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__SetScriptManagerVariable", 0x2770, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 globals;
    if (!cfp_get(0xba0, &globals) || !globals)
        return 0;
    const uint16 selector = call->words[0];
    const uint32 value = call->words[1];
    if ((selector & 1) || selector > 0x2a) {
        call->words[0] = (uint32)-1;
        return 1;
    }

    uint32 process = 0;
    if (selector == 0x26 && (!cfp_get(0x2b6, &process) || !process))
        return 0;
    uint16 generation;
    if (!toolbox_utils_read_half(globals + 2, &generation) || !toolbox_utils_write_half(globals + 2, generation + 1))
        return 0;
    if (selector == 0x2a) {
        call->words[0] = (uint32)-1;
        return 1;
    }
    if (selector == 0x26) {
        if (!cfp_write(process + 0xe, value))
            return 0;
    }
    else if (!script_companion_write_field(globals, script_companion_manager_fields[selector / 2], value))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int script_companion_variable(ROMlib_carbon_ppc_frame* call, bool write)
{
    const char* name = write ? "__SetScriptVariable" : "__GetScriptVariable";
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference(name, write ? 0x3568 : 0x3104, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    _Alignas(8) uint16 script = CW((uint16)call->words[0]);
    _Alignas(8) uint32 record = 0, globals = 0;
    const uint32 lookup[] = {US_TO_SYN68K(&script), US_TO_SYN68K(&record), US_TO_SYN68K(&globals)};
    uint32 found;
    if (!cfp_private(&reference, 0x293c, lookup, NELEM(lookup), &found))
        return 0;
    if (!found) {
        call->words[0] = write ? (uint32)-2 : 0;
        return 1;
    }

    const int selector = (int16)call->words[1];
    if (selector < 0 || (selector >= 0x2e && selector <= 0x4c)) {
        _Alignas(8) uint32 callback = 0, context = 0;
        const uint32 locate[] = {(int32)(int16)CW(script), write ? 0x8208000e : 0x8404000c, US_TO_SYN68K(&callback),
                                 US_TO_SYN68K(&context)};
        if (!cfp_private(&reference, 0x1678, locate, NELEM(locate), NULL))
            return 0;
        call->words[0] = 0;
        if (CL(callback)) {
            uint32 arguments[] = {CL(callback),    write ? 0x3ea0 : 0xeb0, locate[0],
                                  (int32)selector, call->words[2],         CL(context)};
            if (!write)
                arguments[4] = CL(context);
            uint32 result;
            if (!cfp_private(&reference, 0x106e8, arguments, write ? 6 : 5, &result))
                return 0;
            call->words[0] = write ? (int32)(int16)result : result;
        }
        return 1;
    }

    static const struct script_companion_field fields[] = {
        [0x00 / 2] = {0, 2},    [0x02 / 2] = {2, 2},    [0x04 / 2] = {4, 1},    [0x06 / 2] = {5, 1},
        [0x08 / 2] = {6, 1},    [0x0a / 2] = {7, 1},    [0x0c / 2] = {8, 2},    [0x0e / 2] = {0xa, 2},
        [0x10 / 2] = {0xc, 2},  [0x12 / 2] = {0xe, 2},  [0x14 / 2] = {0x10, 2}, [0x16 / 2] = {0x12, 2},
        [0x18 / 2] = {0x14, 2}, [0x1a / 2] = {0x16, 2}, [0x1c / 2] = {0x18, 2}, [0x1e / 2] = {0x1a, 2},
        [0x20 / 2] = {0x1c, 2}, [0x22 / 2] = {0x1e, 2}, [0x24 / 2] = {0x20, 4}, [0x26 / 2] = {0x24, 4},
        [0x28 / 2] = {0x28, 4}, [0x2a / 2] = {0x2c, 4}, [0x2c / 2] = {0x30, 4}, [0x4e / 2] = {0x48, 4},
        [0x50 / 2] = {0x4c, 4}, [0x52 / 2] = {0x50, 4}, [0x54 / 2] = {0x54, 4}, [0x56 / 2] = {0x58, 4},
        [0x58 / 2] = {0x5c, 4}, [0x5a / 2] = {0x62, 1}, [0x5c / 2] = {0x63, 1},
    };
    const uint32 base = CL(record);
    if (!write && selector == 0x64) {
        const uint32 arguments[] = {CL(globals), base};
        return cfp_private(&reference, 0x2a30, arguments, NELEM(arguments), &call->words[0]);
    }
    if (selector & 1 || (size_t)selector / 2 >= NELEM(fields) || !fields[selector / 2].size) {
        call->words[0] = write ? (uint32)-1 : 0;
        return 1;
    }
    const struct script_companion_field field = fields[selector / 2];
    if (write) {
        if (!script_companion_write_field(base, field, call->words[2]))
            return 0;
        call->words[0] = 0;
        return 1;
    }
    if (field.size == 4)
        return cfp_get(base + field.offset, &call->words[0]);
    if (field.size == 2) {
        uint16 value;
        if (!toolbox_utils_read_half(base + field.offset, &value))
            return 0;
        call->words[0] = value;
    }
    else {
        Byte value;
        if (!toolbox_utils_read_byte(base + field.offset, &value))
            return 0;
        call->words[0] = value;
    }
    return 1;
}

static int carbon_script___GetScriptVariable(ROMlib_carbon_ppc_frame* call)
{
    return script_companion_variable(call, false);
}

static int carbon_script___SetScriptVariable(ROMlib_carbon_ppc_frame* call)
{
    return script_companion_variable(call, true);
}

static int script_companion_match_key(const ROMlib_carbon_reference* reference, const uint16* key_codes, size_t count,
                                      Byte character, uint32* match)
{
    const uint32 selector = 0x26;
    *match = 0;
    for (size_t index = 0; index < count && !*match; ++index) {
        uint32 layout;
        if (!cfp_private(reference, 0x10790, &selector, 1, &layout))
            return 0;
        _Alignas(8) uint32 dead_key = 0;
        const uint32 arguments[] = {layout, key_codes[index], US_TO_SYN68K(&dead_key)};
        uint32 translated;
        if (!cfp_private(reference, 0x107c0, arguments, NELEM(arguments), &translated))
            return 0;
        *match = (Byte)translated == character;
    }
    return 1;
}

static int carbon_script___TestLetter(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__TestLetter", 0x47c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) Byte keys[16] = {0};
    const uint32 map_address = US_TO_SYN68K(keys);
    if (!cfp_private(&reference, 0x10d48, &map_address, 1, NULL))
        return 0;
    keys[6] &= 0x7f;
    keys[7] &= 0x80;
    for (unsigned index = 0; index < 8; ++index) {
        unsigned bits = keys[index];
        if (bits) {
            unsigned key = index * 8;
            while ((bits >>= 1) != 0)
                ++key;
            const uint16 codes[] = {(uint16)key, (uint16)(key | 0x100)};
            return script_companion_match_key(&reference, codes, NELEM(codes), (Byte)call->words[0], &call->words[0]);
        }
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_script___IsCmdChar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__IsCmdChar", 0x4860, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 message;
    uint16 modifiers;
    if (!cfp_get(call->words[0] + 2, &message) || !toolbox_utils_read_half(call->words[0] + 14, &modifiers))
        return 0;
    const uint16 actual = (modifiers & 0xff00) | ((message >> 8) & 0xff);
    const uint16 uncommanded = actual & ~0x100;
    const uint16 toggled_shift = uncommanded ^ 0x200;
    const uint16 codes[] = {actual, uncommanded, toggled_shift, (uint16)(toggled_shift | 0x100)};
    return script_companion_match_key(&reference, codes, NELEM(codes), (Byte)call->words[1], &call->words[0]);
}

static int carbon_script___GetFormatOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__GetFormatOrder", 0x4e58, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int first = (int16)call->words[1], last = (int16)call->words[2];
    if (first < 0 || last < first)
        return 1;
    if (last == INT16_MAX)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool right_to_left = (Byte)call->words[3] != 0;
    const unsigned count = last - first + 1;
    Byte* order = ROMlib_carbon_guest_memory(call->words[0], count * sizeof(uint16), 1);
    if (!order)
        return 0;
    unsigned run = 0;
    bool in_run = false;
    for (unsigned index = 0; index < count; ++index) {
        const uint16 item = CW((uint16)(first + index));
        const unsigned destination = right_to_left ? count - 1 - index : index;
        memcpy(order + destination * sizeof(item), &item, sizeof(item));
        const uint32 arguments[] = {call->words[4], 0x390, first + index, call->words[5]};
        uint32 direction;
        if (!cfp_private(&reference, 0x106e8, arguments, NELEM(arguments), &direction))
            return 0;
        if ((Byte)direction != (Byte)call->words[3]) {
            if (!in_run)
                run = index;
            in_run = true;
        }
        if (in_run && ((Byte)direction == (Byte)call->words[3] || index + 1 == count)) {
            unsigned end = (Byte)direction == (Byte)call->words[3] ? index - 1 : index;
            // The array grows in the base direction. Reverse each opposite-direction run.
            for (unsigned begin = run; begin < end; ++begin, --end) {
                const unsigned left = right_to_left ? count - 1 - begin : begin;
                const unsigned right = right_to_left ? count - 1 - end : end;
                uint16 temp;
                memcpy(&temp, order + left * sizeof(temp), sizeof(temp));
                memcpy(order + left * sizeof(temp), order + right * sizeof(temp), sizeof(temp));
                memcpy(order + right * sizeof(temp), &temp, sizeof(temp));
            }
            in_run = false;
        }
    }
    return 1;
}

static bool script_companion_run_half(uint32 address, uint16* value)
{
    const Byte* bytes = ROMlib_carbon_try_guest_memory(address, 2, 0);
    if (!bytes)
        return false;
    *value = (uint16)((bytes[0] << 8) | bytes[1]);
    return true;
}

static bool script_companion_run_byte(uint32 address, int* value)
{
    const Byte* bytes = ROMlib_carbon_try_guest_memory(address, 1, 0);
    if (!bytes)
        return false;
    *value = (int8_t)*bytes;
    return true;
}

static bool script_companion_run_class(const Byte* text, uint32 length, uint32* cursor, uint32 classes,
                                       uint32 auxiliary, int16 auxiliary_default, int* category)
{
    *category = 0;
    if (*cursor == length)
        return true;
    if (!script_companion_run_byte(classes + text[(*cursor)++], category))
        return false;
    if (*category >= 0)
        return true;
    if (*cursor == length) {
        *category = 0;
        return true;
    }

    const unsigned lead = -*category;
    const Byte trail = text[(*cursor)++];
    uint16 offset;
    if (!(lead & 1))
        return script_companion_run_half(auxiliary + lead, &offset) &&
               script_companion_run_byte(auxiliary + offset + trail, category);
    *category = auxiliary_default;
    if (auxiliary_default < 0) {
        if (!script_companion_run_half(auxiliary - auxiliary_default + lead - 1, &offset))
            return false;
        *category = (int16)offset;
    }
    return true;
}

static int carbon_script___NFindScriptRun(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__NFindScriptRun", 0x1e44, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[3];
    if (!table) {
        call->words[0] = 0;
        return 1;
    }
    uint16 offsets[4], auxiliary_default;
    for (unsigned index = 0; index < NELEM(offsets); ++index) {
        if (!script_companion_run_half(table + 6 + 2 * index, &offsets[index]))
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    const uint32 classes = table + (int16)offsets[0], auxiliary = table + (int16)offsets[1];
    const uint32 states = table + (int16)offsets[2], results = table + (int16)offsets[3];
    if (!script_companion_run_half(auxiliary, &auxiliary_default))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32 length = (int32)call->words[1] > 0 ? call->words[1] : 0;
    const Byte* text = length ? ROMlib_carbon_try_guest_memory(call->words[0], length, 0) : NULL;
    if (length && !text)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    uint32 cursor = 0, mark = 0;
    unsigned state = 0;
    bool marked = false, end_states[64] = {false};
    for (;;) {
        const uint32 start = cursor;
        if (cursor == length) {
            if (end_states[state / 2])
                return ROMlib_carbon_report_failure("Script run table has no terminating transition");
            end_states[state / 2] = true;
        }
        int category, transition;
        uint16 row;
        if (!script_companion_run_class(text, length, &cursor, classes, auxiliary, (int16)auxiliary_default,
                                        &category) ||
            !script_companion_run_half(states + state, &row) ||
            !script_companion_run_byte(states + row + category, &transition))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (transition < 0) {
            mark = start;
            marked = true;
        }
        state = (Byte)((Byte)transition << 1);
        if (state & 0x80)
            break;
    }
    uint16 script;
    if (!marked || !script_companion_run_half(results + (state & 0x7f), &script))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!cfp_write(call->words[2], (int32)(int16)mark))
        return 0;
    call->words[0] = (int32)(int16)script;
    return 1;
}

static int carbon_script___InitScriptApp(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__InitScriptApp", 0xcc7c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, template_address;
    if (!cfp_get(0x2b6, &process) || !process || !cfp_get(process + 0x160, &template_address))
        return 0;
    call->words[0] = 0;
    if (!template_address)
        return 1;
    uint32 bytes;
    if (!cfp_private(&reference, 0x10928, &template_address, 1, &bytes))
        return 0;
    if (!bytes)
        return 1;
    if (bytes > INT32_MAX - 0x30)
        return 0;
    const void* source = ROMlib_carbon_guest_memory(template_address, bytes, 0);
    void* slot = ROMlib_carbon_guest_memory(process + 0x178, sizeof(uint32), 1);
    if (!source || !slot)
        return 0;

    const uint32 size = bytes + 0x30;
    uint32 handle;
    if (!cfp_private(&reference, 0x109b8, &size, 1, &handle))
        return 0;
    if (!handle)
        return 1;
    uint32 data;
    if (!cfp_get(handle, &data))
        return 0;
    Byte* state = ROMlib_carbon_guest_memory(data, size, 1);
    if (!state)
        return 0;
    const uint32 raw_handle = CL(handle);
    memcpy(slot, &raw_handle, sizeof(raw_handle));
    memmove(state + 0x30, source, bytes);
    memset(state + 0x24, 0xff, sizeof(uint32));
    return 1;
}

static int carbon_script___AddScriptFonts(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__AddScriptFonts", 0xcbe0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 process, globals, scripts;
    uint16 count;
    if (!cfp_get(0x2b6, &process) || !process || !cfp_get(process + 0x160, &scripts) ||
        !toolbox_utils_read_half(scripts, &count) || !cfp_get(0xba0, &globals) || !globals)
        return 0;
    for (unsigned index = 0; index < count; ++index) {
        uint16 script;
        uint32 record, callback;
        if (!toolbox_utils_read_half(scripts + 2 + index * 14, &script) ||
            !cfp_get(globals + 0x72 + (int32)(int16)script * 4, &record) || !record ||
            !cfp_get(record + 0x6c, &callback))
            return 0;
        if (callback) {
            const uint32 arguments[] = {callback, 0x80};
            if (!cfp_private(&reference, 0x106e8, arguments, NELEM(arguments), NULL))
                return 0;
        }
    }
    call->words[0] = 0;
    return 1;
}

static uint32 script_companion_script_bit(uint16 script)
{
    const unsigned shift = script & 63;
    return shift < 32 ? UINT32_C(1) << shift : 0;
}

static int carbon_script___KeyScriptEnable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__KeyScriptEnable", 0xb224, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int count = (int16)call->words[0];
    const uint32 scripts = call->words[1];
    _Alignas(8) uint32 allowed = 1;
    _Alignas(8) Byte allow_unicode = 0;
    for (int index = 0; index < count; ++index) {
        uint16 script;
        if (!toolbox_utils_read_half(scripts + index * 2, &script))
            return 0;
        if (script == 0x7e) {
            const uint32 arguments[] = {0x7e, 4};
            uint32 enabled;
            if (!cfp_private(&reference, 0x10898, arguments, NELEM(arguments), &enabled))
                return 0;
            allow_unicode |= enabled != 0;
        }
        else
            allowed |= script_companion_script_bit(script);
    }
    uint32 process, handle;
    if (!cfp_get(0x2b6, &process) || !process || !cfp_get(process + 0x178, &handle))
        return 0;
    if (!handle || handle == UINT32_MAX)
        return 1;
    uint32 state;
    if (!cfp_get(handle, &state))
        return 0;
    Byte* restriction = ROMlib_carbon_guest_memory(state + 0x20, 8, 1);
    if (!restriction)
        return 0;
    allowed = CL(allowed);
    restriction[0] = 2;
    restriction[3] = allow_unicode;
    memcpy(restriction + 4, &allowed, sizeof(allowed));

    uint32 globals;
    if (!cfp_get(0xba0, &globals) || !globals)
        return 0;
    const uint32 update_menu[] = {2, US_TO_SYN68K(&allowed), US_TO_SYN68K(&allow_unicode)};
    if (!cfp_private(&reference, 0xa7c4, update_menu, NELEM(update_menu), NULL))
        return 0;
    uint16 keyboard;
    if (!cfp_get(0xba0, &globals) || !globals || !toolbox_utils_read_half(globals + 0x2a, &keyboard))
        return 0;
    if (keyboard == 0x7e ? allow_unicode : (CL(allowed) & script_companion_script_bit(keyboard)) != 0)
        return 1;

    uint16 preferred;
    if (!toolbox_utils_read_half(globals + 0x26, &preferred))
        return 0;
    const uint32 select_keyboard[] = {
        (CL(allowed) & script_companion_script_bit(preferred)) ? (int32)(int16)preferred : 0, 0};
    return cfp_private(&reference, 0xa258, select_keyboard, NELEM(select_keyboard), NULL);
}

static int carbon_script_KeyEventMatchesMenuItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("KeyEventMatchesMenuItem", 0x43dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 script = call->words[0];
    const uint32 menu_key = call->words[1];
    const uint32 required = call->words[2] & ~UINT32_C(0xff);
    const uint16 key = call->words[3];
    _Alignas(8) uint32 event_key = CL(call->words[4]);
    const uint32 actual = call->words[5] & ~UINT32_C(0xff);

    uint32 selector;
    if (script == UINT32_MAX) {
        selector = 0x12;
        if (!cfp_private(&reference, 0x10790, &selector, 1, &script))
            return 0;
    }
    call->words[0] = 0;
    if ((actual & required) != required)
        return 1;
    if (menu_key > 0x7f) {
        uint32 keyboard_script;
        selector = 0x16;
        if (!cfp_private(&reference, 0x10790, &selector, 1, &keyboard_script))
            return 0;
        if (script != keyboard_script)
            return 1;
    }
    const uint32 lowercase[] = {US_TO_SYN68K(&event_key), sizeof(event_key), (int32)(int16)script};
    if (!cfp_private(&reference, 0x107a8, lowercase, NELEM(lowercase), NULL))
        return 0;
    const uint32 lowered = CL(event_key);
    if (lowered == menu_key && required == actual) {
        call->words[0] = 1;
        return 1;
    }
    if (lowered < 0x20 || lowered == 0x7f || key > 0x7f)
        return 1;

    uint32 layout;
    uint16 version;
    selector = 0x26;
    if (!cfp_private(&reference, 0x10790, &selector, 1, &layout) || !toolbox_utils_read_half(layout, &version))
        return 0;
    const bool command = (required & 0x100) != 0, shift = (required & 0x200) != 0;
    const bool standard_command_layout = (version & 0xff00) == 0xe00;
    const uint16 variants[] = {(uint16)(key | (actual & ~UINT32_C(0x100))), (uint16)(key | (actual & ~UINT32_C(0x200))),
                               (uint16)(key | (actual & ~required))};
    const bool enabled[] = {command && !standard_command_layout, shift, !command || !standard_command_layout};
    for (unsigned index = 0; index < NELEM(variants); ++index) {
        if (enabled[index]) {
            _Alignas(8) uint32 dead_key = 0;
            const uint32 arguments[] = {layout, variants[index], US_TO_SYN68K(&dead_key)};
            uint32 translated;
            if (!cfp_private(&reference, 0x107c0, arguments, NELEM(arguments), &translated))
                return 0;
            if ((uint16)translated == menu_key) {
                call->words[0] = 1;
                return 1;
            }
        }
    }
    return 1;
}

#endif
