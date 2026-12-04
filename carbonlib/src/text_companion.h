/*+===================================================================
  File:      text_companion.h

  Summary:   Native Text utility entries for the System 9 TextUtils fragment.

  Classes:   None.

  Functions: Private TextUtils PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 TextUtils PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TEXT_COMPANION_H
#define ROMAW_CARBON_TEXT_COMPANION_H

static int text_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                    ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("TextUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3c20 && reference->toc &&
        reference->toc_offset == 0x88 && reference->toc_size == 0x264)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int text_companion_convert_byte(const ROMlib_carbon_reference* reference, Byte* value, bool strip, bool upper)
{
    if (strip && *value >= 0x80 && *value <= 0xd8 &&
        !toolbox_utils_read_byte((US_TO_SYN68K(reference->toc) + 0x150) + *value - 0x80, value))
        return 0;
    if (upper && *value >= 0x60 && *value <= 0xcf)
        return toolbox_utils_read_byte((US_TO_SYN68K(reference->toc) + 0xe0) + *value - 0x60, value);
    return 1;
}

static int text_companion_upper(const ROMlib_carbon_reference* reference, uint32 address, uint16 length, bool strip)
{
    if (!length)
        return 1;
    Byte* bytes = ROMlib_carbon_guest_memory(address, length, 1);
    if (!bytes)
        return 0;
    for (uint32 index = 0; index < length; ++index)
        if (!text_companion_convert_byte(reference, &bytes[index], strip, true))
            return 0;
    return 1;
}

static int text_companion_weight(const ROMlib_carbon_reference* reference, Byte byte, uint16* weight)
{
    if (byte >= 0x80 && byte <= 0xd8) {
        uint32 table;
        return cfp_get(US_TO_SYN68K(reference->toc) - 4, &table) &&
               toolbox_utils_read_half(table + 2 * (byte - 0x80), weight);
    }
    if (byte == 0x60)
        *weight = 0x6100;
    else if (byte >= 0x61 && byte <= 0x7a)
        *weight = ((byte - 0x20) << 8) | 0x80;
    else
        *weight = byte << 8;
    return 1;
}

static int text_companion_compare(const ROMlib_carbon_reference* reference, uint32 first, uint32 second,
                                  uint32 first_size, uint32 second_size, bool case_sensitive, bool accent_sensitive,
                                  uint32* result)
{
    const uint32 common_size = first_size < second_size ? first_size : second_size;
    *result = first_size == second_size ? 0 : first_size < second_size ? UINT32_MAX : 1;
    if (!common_size)
        return 1;
    const Byte* left = ROMlib_carbon_guest_memory(first, common_size, 0);
    const Byte* right = ROMlib_carbon_guest_memory(second, common_size, 0);
    if (!left || !right)
        return 0;
    for (uint32 index = 0; index < common_size; ++index) {
        Byte a = left[index], b = right[index];
        if (a == b)
            continue;
        uint16 x, y;
        if (!text_companion_convert_byte(reference, &a, !accent_sensitive, !case_sensitive) ||
            !text_companion_convert_byte(reference, &b, !accent_sensitive, !case_sensitive) ||
            !text_companion_weight(reference, a, &x) || !text_companion_weight(reference, b, &y))
            return 0;
        if (x != y) {
            *result = x < y ? UINT32_MAX : 1;
            break;
        }
    }
    return 1;
}

static int text_companion_compare_pascal(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                         bool equality)
{
    const uint32 first = call->words[0], second = call->words[1];
    Byte a, b;
    if (!toolbox_utils_read_byte(first, &a) || !toolbox_utils_read_byte(second, &b))
        return 0;
    if (equality && a != b) {
        call->words[0] = 0;
        return 1;
    }
    uint32 ordering;
    if (!text_companion_compare(reference, first + 1, second + 1, a, b, (Byte)call->words[2], (Byte)call->words[3],
                                &ordering))
        return 0;
    call->words[0] = equality ? ordering == 0 : ordering;
    return 1;
}

static int text_companion_compare_glue(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       bool equality)
{
    const uint32 options = call->words[0];
    const uint32 first_size = (int32_t)(int16_t)(call->words[3] >> 16);
    const uint32 second_size = (int32_t)(int16_t)call->words[3];
    if (equality && first_size != second_size) {
        call->words[0] = 1;
        return 1;
    }
    uint32 ordering;
    if (!text_companion_compare(reference, call->words[1], call->words[2], first_size, second_size,
                                (options & 0x400) != 0, (options & 0x200) == 0, &ordering))
        return 0;
    call->words[0] = equality ? ordering != 0 : ordering;
    return 1;
}

static int text_companion_transform(const ROMlib_carbon_reference* reference, uint32 text, int16_t length,
                                    int16_t script, uint16 operation, uint32* result)
{
    *result = 0;
    if (length <= 0)
        return 1;
    uint32 value;
    if (script >= 0) {
        const uint32 enabled[] = {(uint32)script, 4};
        if (!cfp_private(reference, 0x3b78, enabled, NELEM(enabled), &value))
            return 0;
        if (!value) {
            *result = UINT32_MAX;
            return 1;
        }
    }
    else if (script == -1 || script == -2) {
        const uint32 variable = 0x12;
        if (!cfp_private(reference, script == -1 ? 0x3b90 : 0x3a40, &variable, script == -1, &value))
            return 0;
        script = (int16_t)value;
    }
    else {
        *result = UINT32_MAX;
        return 1;
    }
    const uint32 flags[] = {(int32_t)script, 0x16};
    if (!cfp_private(reference, 0x3b78, flags, NELEM(flags), &value))
        return 0;
    const uint32 args[] = {text, (uint32)length, (int32_t)script, operation};
    return cfp_private(reference, (value & 2) ? 0xb10 : 0xba4, args, NELEM(args), result);
}

static int carbon_text___NewString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__NewString", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[0], &length))
        return 0;
    _Alignas(8) uint32 handle = 0;
    const uint32 args[] = {call->words[0], US_TO_SYN68K(&handle), length + 1u};
    uint32 error;
    if (!cfp_private(&reference, 0x39c8, args, NELEM(args), &error))
        return 0;
    call->words[0] = error ? 0 : CL(handle);
    return 1;
}

static int carbon_text___SetString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__SetString", 0x50, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[1], &length))
        return 0;
    const uint32 args[] = {call->words[1], call->words[0], length + 1u};
    return cfp_private(&reference, 0x39f8, args, NELEM(args), NULL);
}

static int carbon_text___GetString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__GetString", 0x88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {UINT32_C(0x53545220), (int32_t)(int16_t)call->words[0]};
    return cfp_private(&reference, 0x39e0, args, NELEM(args), &call->words[0]);
}

static int carbon_text___EqualString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__EqualString", 0x530, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_pascal(&reference, call, true);
}

static int carbon_text___RelString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__RelString", 0x604, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_pascal(&reference, call, false);
}

static int carbon_text___CmpStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__CmpStringGlue", 0x58c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_glue(&reference, call, true);
}

static int carbon_text___RelStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__RelStringGlue", 0x648, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_compare_glue(&reference, call, false);
}

static int carbon_text___UprText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UprText", 0x920, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_upper(&reference, call->words[0], call->words[1], false);
}

static int carbon_text___UpperString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UpperString", 0x9ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    return toolbox_utils_read_byte(call->words[0], &length) &&
           text_companion_upper(&reference, call->words[0] + 1, length, !(Byte)call->words[1]);
}

static int carbon_text___UprStringGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UprStringGlue", 0x1048, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_upper(&reference, call->words[1], call->words[2], (call->words[0] & 0x200) != 0);
}

static int carbon_text___LowerTextGlue(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerTextGlue", 0xe20, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[1], call->words[2], -2, call->words[0] & 0x600,
                                    &call->words[0]);
}

static int carbon_text___LowerUpperStripDiacText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerUpperStripDiacText", 0xfb4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t operation = call->words[3];
    if (operation < 0 || operation > 0x600 || (operation & 0x1ff))
        return 1;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], operation,
                                    &call->words[0]);
}

static int carbon_text___ReplaceText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__ReplaceText", 0x14bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte length;
    if (!toolbox_utils_read_byte(call->words[2], &length))
        return 0;
    if (!length) {
        call->words[0] = 0;
        return 1;
    }
    const uint32 source = call->words[0], replacement = call->words[1];
    uint32 source_size, replacement_size, script;
    if (!cfp_private(&reference, 0x3a10, &source, 1, &source_size) ||
        !cfp_private(&reference, 0x3a28, NULL, 0, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    if (!cfp_private(&reference, 0x3a10, &replacement, 1, &replacement_size) ||
        !cfp_private(&reference, 0x3a28, NULL, 0, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    if (!cfp_private(&reference, 0x3a40, NULL, 0, &script))
        return 0;
    const uint32 args[] = {source, source_size, call->words[2] + 1, length, replacement, replacement_size, script};
    return cfp_private(&reference, replacement_size > length ? 0x1338 : 0x11e8, args, NELEM(args), &call->words[0]);
}

static int carbon_text___LowerText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowerText", 0xe54, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0, &call->words[0]);
}

static int carbon_text___StripText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripText", 0xe80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x200, &call->words[0]);
}

static int carbon_text___UpperText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UpperText", 0xeac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x400, &call->words[0]);
}

static int carbon_text___StripUpperText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripUpperText", 0xed8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], -2, 0x600, &call->words[0]);
}

static int carbon_text___LowercaseText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__LowercaseText", 0xf04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0, &call->words[0]);
}

static int carbon_text___UppercaseText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UppercaseText", 0xf30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x400, &call->words[0]);
}

static int carbon_text___StripDiacritics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__StripDiacritics", 0xf5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x200, &call->words[0]);
}

static int carbon_text___UppercaseStripDiacritics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__UppercaseStripDiacritics", 0xf88, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_transform(&reference, call->words[0], call->words[1], call->words[2], 0x600, &call->words[0]);
}

static int text_companion_key_modifiers(uint32 layout, uint16* key)
{
    uint32 script, handle = 0;
    if (!cfp_get(0xba0, &script))
        return 0;
    if (!script || script == UINT32_MAX)
        return 1;
    if (!cfp_get(script + 0x176, &handle))
        return 0;
    if (!handle)
        return 1;
    uint32 process, active_layout;
    if (!cfp_get(0x2b6, &process) || !cfp_get(process + 0xe, &active_layout))
        return 0;
    if (layout != active_layout)
        return 1;
    uint32 entries;
    uint16 count;
    Byte keyboard;
    if (!cfp_get(handle, &entries) || !toolbox_utils_read_half(entries, &count) ||
        !toolbox_utils_read_byte(0x21e, &keyboard))
        return 0;
    for (unsigned index = 0; index < count; ++index) {
        const uint32 entry = entries + 2 + index * 8;
        uint16 device, match, mask, rewrite;
        if (!toolbox_utils_read_half(entry, &device) || !toolbox_utils_read_half(entry + 2, &match) ||
            !toolbox_utils_read_half(entry + 4, &mask))
            return 0;
        if (device != keyboard || (*key & mask) != match)
            continue;
        if (!toolbox_utils_read_half(entry + 6, &rewrite))
            return 0;
        *key = (*key & ~mask) | (rewrite & mask);
        break;
    }
    return 1;
}

static int text_companion_dead_definition(uint32 layout, Byte table, Byte key, uint32* definition, uint16* pairs)
{
    uint16 tables, count;
    if (!toolbox_utils_read_half(layout + 0x102, &tables))
        return 0;
    uint32 address = layout + 0x104 + tables * 128u;
    if (address < layout || !toolbox_utils_read_half(address, &count))
        return 0;
    address += 2;
    for (unsigned index = 0; index < count; ++index) {
        Byte entry_table, entry_key;
        if (!toolbox_utils_read_byte(address, &entry_table) || !toolbox_utils_read_byte(address + 1, &entry_key) ||
            !toolbox_utils_read_half(address + 2, pairs))
            return 0;
        if (entry_table == table && entry_key == key) {
            *definition = address;
            return 1;
        }
        const uint32 next = address + 6 + 2 * (uint32)*pairs;
        if (next <= address)
            return 0;
        address = next;
    }
    *definition = 0;
    return 1;
}

static int text_companion_dead_result(uint32 layout, uint32 pending, Byte translated, uint32* output)
{
    const uint32 state = layout + pending + 0x104;
    uint16 pairs;
    if (state < layout || !toolbox_utils_read_half(state, &pairs))
        return 0;
    for (unsigned index = 0; index < pairs; ++index) {
        const uint32 address = state + 2 + index * 2;
        Byte base;
        if (!toolbox_utils_read_byte(address, &base))
            return 0;
        if (base == translated) {
            Byte combined;
            if (!toolbox_utils_read_byte(address + 1, &combined))
                return 0;
            *output = combined;
            return 1;
        }
    }
    uint16 accent;
    if (!toolbox_utils_read_half(state + 2 + pairs * 2u, &accent))
        return 0;
    *output = ((uint32)accent << 16) | translated;
    return 1;
}

static int carbon_text___KeyTranslate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__KeyTranslate", 0x15c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], state_address = call->words[2];
    uint16 key = call->words[1];
    if (!text_companion_key_modifiers(layout, &key))
        return 0;
    const Byte scan_code = key & 0x7f;
    const bool released = (key & 0x80) != 0;
    Byte table, translated;
    if (!toolbox_utils_read_byte(layout + 2 + (key >> 8), &table) ||
        !toolbox_utils_read_byte(layout + 0x104 + 128u * table + scan_code, &translated))
        return 0;
    call->words[0] = translated;
    if (translated) {
        uint32 pending;
        if (released)
            return 1;
        if (!cfp_get(state_address, &pending))
            return 0;
        return !pending || (cfp_write(state_address, 0) &&
                            text_companion_dead_result(layout, pending, translated, &call->words[0]));
    }

    uint32 definition;
    uint16 pairs;
    if (!text_companion_dead_definition(layout, table, scan_code, &definition, &pairs))
        return 0;
    if (!definition)
        return 1;
    uint16 unmatched;
    if (released) {
        if (!toolbox_utils_read_half(definition + 4 + 2u * pairs, &unmatched))
            return 0;
        call->words[0] = unmatched;
        return 1;
    }
    uint16 carried = 0;
    uint32 pending;
    if (!cfp_get(state_address, &pending))
        return 0;
    if (pending) {
        const uint32 old_state = layout + pending + 0x104;
        uint16 old_pairs;
        if (old_state < layout || !toolbox_utils_read_half(old_state, &old_pairs) ||
            !toolbox_utils_read_half(old_state + 2 + 2u * old_pairs, &carried))
            return 0;
    }
    if (pairs) {
        call->words[0] = carried;
        return cfp_write(state_address, definition - layout - 0x102);
    }
    if (!toolbox_utils_read_half(definition + 4, &unmatched))
        return 0;
    call->words[0] = ((uint32)carried << 16) | (int32_t)(int16_t)unmatched;
    return cfp_write(state_address, 0);
}

static bool text_companion_double_byte_script(int16_t script)
{
    return script == 1 || script == 2 || script == 3 || script == 25;
}

static int text_companion_script_record(int16_t script, uint32* record)
{
    uint32 globals;
    if (!cfp_get(0xba0, &globals))
        return 0;
    *record = 0;
    return !globals || cfp_get(globals + 0x72 + script * 4, record);
}

static int text_companion_byte_role(uint32 record, uint32 address, int8_t* role)
{
    Byte byte, kind;
    if (!toolbox_utils_read_byte(address, &byte) || !toolbox_utils_read_byte(record + 0x160 + byte, &kind))
        return 0;
    *role = (int8_t)kind;
    return 1;
}

static int text_companion_byte_type(uint32 record, uint32 text, uint16 offset, uint32* result)
{
    int8_t current;
    if (!text_companion_byte_role(record, text + offset, &current))
        return 0;
    *result = current == -1 ? UINT32_MAX : 0;
    if (!offset || current == 1)
        return 1;
    unsigned lead_count = 0;
    while (lead_count < offset) {
        int8_t previous;
        if (!text_companion_byte_role(record, text + offset - lead_count - 1, &previous))
            return 0;
        if (previous != -1)
            break;
        ++lead_count;
    }
    *result = (lead_count & 1) ? 1 : current ? UINT32_MAX : 0;
    return 1;
}

static int text_companion_character_table(uint32 data, uint32 text, uint32* result)
{
    uint16 sections;
    if (!toolbox_utils_read_half(data + 4, &sections))
        return 0;
    *result = 0;
    for (unsigned index = 0; index < sections; ++index) {
        const uint32 descriptor = data + 0xc + index * 16;
        uint32 kind;
        if (!cfp_get(descriptor, &kind))
            return 0;
        if (kind != UINT32_C(0x63747970))
            continue;
        uint32 offset;
        Byte initial;
        uint16 category;
        if (!cfp_get(descriptor + 8, &offset) || !toolbox_utils_read_byte(text, &initial) ||
            !toolbox_utils_read_half(data + offset + 2 * initial, &category))
            return 0;
        if (category & 0xf0) {
            Byte terminal;
            const uint32 suffix = ((uint32)(int32_t)(int16_t)category << 1) & 0x01fffe00;
            if (!toolbox_utils_read_byte(text + 1, &terminal) ||
                !toolbox_utils_read_half(data + offset + suffix + 2 * terminal, &category))
                return 0;
        }
        *result = (int32_t)(int16_t)category;
        break;
    }
    return 1;
}

static int carbon_text_TUCharacterByteType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("TUCharacterByteType", 0x17e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0];
    const uint16 offset = call->words[1];
    const int16_t script = call->words[2];
    call->words[0] = 0;
    if (!text_companion_double_byte_script(script))
        return 1;
    uint32 record;
    return text_companion_script_record(script, &record) &&
           (!record || text_companion_byte_type(record, text, offset, &call->words[0]));
}

static int carbon_text_TUCharacterType(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("TUCharacterType", 0x1a28, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0];
    uint16 offset = call->words[1];
    const int16_t script = call->words[2];
    uint32 record;
    call->words[0] = 0;
    if (!text_companion_script_record(script, &record))
        return 0;
    if (!record)
        return 1;
    if (!text_companion_double_byte_script(script)) {
        const uint32 classify[] = {text, offset, record};
        return cfp_private(&reference, 0x1940, classify, NELEM(classify), &call->words[0]);
    }
    uint32 resource, data;
    if (!cfp_get(record + 0x260, &resource))
        return 0;
    if (!resource)
        return 1;
    if (!cfp_get(resource, &data))
        return 0;
    if (!data && (!cfp_private(&reference, 0x3a58, &resource, 1, NULL) || !cfp_get(resource, &data)))
        return 0;
    if (!data)
        return 1;
    uint32 state;
    if (!cfp_private(&reference, 0x3a70, &resource, 1, &state) || !cfp_private(&reference, 0x3a88, &resource, 1, NULL))
        return 0;
    uint32 role;
    int ok = text_companion_byte_type(record, text, offset, &role);
    if (ok && role == 1)
        --offset;
    if (ok)
        ok = cfp_get(resource, &data) && text_companion_character_table(data, text + offset, &call->words[0]);
    const uint32 restore[] = {resource, state};
    return cfp_private(&reference, 0x3aa0, restore, NELEM(restore), NULL) && ok;
}

static int carbon_text_TUFillParseTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("TUFillParseTable", 0x1bdc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    const int16_t script = call->words[1];
    Byte* destination = ROMlib_carbon_guest_memory(output, 256, 1);
    if (!destination)
        return 0;
    uint32 record = 0;
    if (text_companion_double_byte_script(script) && !text_companion_script_record(script, &record))
        return 0;
    if (!record)
        memset(destination, 0, 256);
    else {
        const Byte* classes = ROMlib_carbon_guest_memory(record + 0x160, 256, 0);
        if (!classes)
            return 0;
        for (unsigned index = 0; index < 256; ++index)
            destination[index] = classes[index] == UINT8_MAX;
    }
    call->words[0] = 1;
    return 1;
}

static int text_companion_munger(const ROMlib_carbon_reference* reference, uint32 handle, int32_t start, uint32 search,
                                 int32_t search_size, uint32 replacement, int32_t replacement_size, int32_t end,
                                 int32_t spare, uint32* result)
{
    uint32 physical;
    if (!cfp_private(reference, 0x3a10, &handle, 1, &physical))
        return 0;
    if (!end)
        end = physical;
    *result = UINT32_MAX;
    if ((int32_t)physical < 0 || start < 0 || end < start || (uint32)end > physical || replacement_size < 0 ||
        spare < 0)
        return 1;

    const bool insertion = search_size == 0;
    if (search_size < 0)
        search_size = end - start;
    if (search_size > end - start)
        return 1;

    uint32 base;
    if (!cfp_get(handle, &base))
        return 0;
    int32_t position = start;
    if (search_size && search) {
        const void* needle = ROMlib_carbon_guest_memory(search, search_size, 0);
        const Byte* source = ROMlib_carbon_guest_memory(base + start, end - start, 0);
        if (!needle || !source)
            return 0;
        const int32_t last = end - search_size;
        for (; position <= last; ++position) {
            if (!memcmp(source + (position - start), needle, search_size))
                break;
        }
        if (position > last)
            return 1;
        if (!replacement) {
            *result = position;
            return 1;
        }
    }

    *result = position;
    if (!replacement_size && insertion)
        return 1;
    const int64_t logical = (int64_t)end - search_size + replacement_size;
    if (logical + spare > INT32_MAX)
        return 1;
    const bool resize =
        replacement_size != search_size && ((int32_t)physical < logical || (int32_t)physical - logical > spare);
    const int32_t move_size = end - position - search_size;
    const uint32 first = base + position;
    Byte* saved = NULL;
    if (replacement_size && replacement && (uint64)replacement + replacement_size > base &&
        (uint64)base + physical > replacement) {
        const void* source = ROMlib_carbon_guest_memory(replacement, replacement_size, 0);
        if (!source)
            return 0;
        saved = malloc(replacement_size);
        if (!saved)
            return 1;
        memcpy(saved, source, replacement_size);
    }

    bool ok = true;
    if (replacement_size < search_size && move_size)
        ok = cfp_move(first + replacement_size, first + search_size, move_size);
    if (ok && resize) {
        const uint32 args[] = {handle, (uint32)(logical + spare)};
        uint32 error;
        ok = cfp_private(reference, 0x3ad0, args, NELEM(args), NULL);
        if (ok && replacement_size) {
            ok = cfp_private(reference, 0x3a28, NULL, 0, &error);
            if (ok && error) {
                free(saved);
                return 1;
            }
        }
        if (ok)
            ok = cfp_get(handle, &base);
    }
    const uint32 destination = base + position;
    if (ok && replacement_size > search_size && move_size)
        ok = cfp_move(destination + replacement_size, destination + search_size, move_size);
    if (ok && replacement_size) {
        if (saved) {
            void* output = ROMlib_carbon_guest_memory(destination, replacement_size, 1);
            ok = output != NULL;
            if (output)
                memcpy(output, saved, replacement_size);
        }
        else
            ok = cfp_move(destination, replacement, replacement_size);
    }
    free(saved);
    if (ok)
        *result = position + replacement_size;
    return ok;
}

static int carbon_text___Munger(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__Munger", 0x4b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_munger(&reference, call->words[0], call->words[1], call->words[2], call->words[3],
                                 call->words[4], call->words[5], 0, 0, &call->words[0]);
}

static int carbon_text___XMunger(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = text_companion_reference("__XMunger", 0x4e0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return text_companion_munger(&reference, call->words[2], call->words[3], call->words[4], call->words[5],
                                 call->words[6], call->words[7], call->words[0], call->words[1], &call->words[0]);
}

#endif
