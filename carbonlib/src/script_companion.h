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

static int carbon_script___GetScriptManagerVariable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = script_companion_reference("__GetScriptManagerVariable", 0x2548, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    static const struct {
        Byte offset;
        Byte size;
    } fields[] = {
        {0, 2},    {2, 2},    {4, 1},    {5, 1},    {6, 1},    {7, 1},    {8, 1},
        {9, 1},    {0x16, 4}, {0x26, 2}, {0x28, 2}, {0x2a, 2}, {0x34, 2}, {0x3c, 2},
        {0x36, 4}, {0xa, 4},  {0xe, 4},  {0x3a, 2}, {0x5a, 1}, {0, 0},    {0x5c, 2},
    };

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
    const uint32 index = selector / 2, address = globals + fields[index].offset;
    if (fields[index].size == 4)
        return cfp_get(address, &call->words[0]);
    if (fields[index].size == 2) {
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

#endif
