/*+===================================================================
  File:      compare_companion.h

  Summary:   Native International collation entries for the System 9 StringCompare fragment.

  Classes:   None.

  Functions: Private StringCompare PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 StringCompare PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_COMPARE_COMPANION_H
#define ROMAW_CARBON_COMPARE_COMPANION_H

static int compare_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                       ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("StringCompare", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x2aec && reference->toc &&
        reference->toc_offset == 0x94 && reference->toc_size == 0x104)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int compare_companion_lookup(const ROMlib_carbon_reference* reference, uint16 number, int16_t script,
                                    int16_t resource_file, uint32* handle)
{
    _Alignas(8) uint32 output = 0;
    const uint32 args[] = {number, (int32_t)script, (int32_t)resource_file, US_TO_SYN68K(&output)};
    if (!cfp_private(reference, 0x21c4, args, NELEM(args), NULL))
        return 0;
    *handle = CL(output);
    return 1;
}

static int compare_companion_magnitude(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       bool explicit_resource, bool insensitive, bool prefix)
{
    const uint32 left = call->words[0], right = call->words[1];
    const uint32 left_size = (int32_t)(int16_t)call->words[2], right_size = (int32_t)(int16_t)call->words[3];
    uint32 handle = explicit_resource ? call->words[4] : 0;
    call->words[0] = 0;
    if (handle) {
        uint32 data, error = 0;
        if (!cfp_get(handle, &data))
            return 0;
        if (!data &&
            (!cfp_private(reference, 0x284c, &handle, 1, NULL) || !cfp_private(reference, 0x28c4, NULL, 0, &error)))
            return 0;
        if (error)
            handle = 0;
    }
    if (!handle && !cfp_private(reference, 0x144, &handle, 1, &handle))
        return 0;
    if (!handle)
        return 1;
    uint32 table;
    uint16 raw_offset;
    if (!cfp_get(handle, &table) || !toolbox_utils_read_half(table + 0x28, &raw_offset))
        return 0;
    if (raw_offset) {
        _Alignas(8) uint16 output = 0;
        const uint32 args[] = {table + (int16_t)raw_offset,
                               insensitive ? 0 : 0xc00,
                               left,
                               left_size,
                               right,
                               right_size,
                               US_TO_SYN68K(&output),
                               0};
        uint32 error;
        if (!cfp_private(reference, 0x454, args, NELEM(args), &error))
            return 0;
        if (!error) {
            const int result = (int16_t)CW(output);
            call->words[0] = insensitive                 ? (result < 0 ? UINT32_MAX : result > 0)
                             : result < -1 || result > 1 ? 0
                             : result == -1 && !prefix   ? 1
                                                         : result;
            return 1;
        }
    }
    uint32 routine;
    if (!cfp_get(US_TO_SYN68K(reference->toc) - 12, &routine))
        return 0;
    const uint32 args[] = {routine, 0x5ebe0, left, right, left_size, right_size, handle, insensitive, prefix};
    if (!cfp_private(reference, 0x29e4, args, NELEM(args), &call->words[0]))
        return 0;
    call->words[0] = (int32_t)(int16_t)call->words[0];
    return 1;
}

static int compare_companion_script_rank(const ROMlib_carbon_reference* reference, int16_t script, uint32 table,
                                         int32_t* rank)
{
    int32_t resolved = script;
    *rank = 0;
    if (script == -1)
        return 1;
    if (script == -2) {
        const uint32 args = (int32_t)script;
        uint32 actual;
        if (!cfp_private(reference, 0x2a44, &args, 1, &actual))
            return 0;
        resolved = (int32_t)actual;
    }
    uint16 last, value;
    *rank = INT16_MAX;
    if (resolved < 0)
        return 1;
    if (!toolbox_utils_read_half(table, &last))
        return 0;
    if (resolved > (int16_t)last)
        return 1;
    if (!toolbox_utils_read_half(table + 4 + (uint32)resolved * 4, &value))
        return 0;
    *rank = (int16_t)value;
    return 1;
}

static int compare_companion_text_order(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                        bool system_resource)
{
    const uint32 left = call->words[0], right = call->words[1];
    const int32_t first_script = (int16_t)call->words[4], second_script = (int16_t)call->words[5];
    const uint32 script[] = {first_script, second_script};
    if (!cfp_private(reference, 0x27bc, script, NELEM(script), &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    const uint32 language[] = {(int32_t)(int16_t)call->words[6], first_script, (int32_t)(int16_t)call->words[7],
                               second_script};
    if (!cfp_private(reference, 0x1314, language, NELEM(language), &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    uint32 handle;
    const uint32 lookup[] = {2, first_script, system_resource ? UINT32_MAX : 0};
    if (!cfp_private(reference, 0x27ec, lookup, NELEM(lookup), &handle))
        return 0;
    const uint32 text[] = {left, right, (int32_t)(int16_t)call->words[2], (int32_t)(int16_t)call->words[3], handle};
    return cfp_private(reference, 0x2804, text, NELEM(text), &call->words[0]);
}

static int compare_companion_string_order(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call)
{
    Byte left, right;
    if (!toolbox_utils_read_byte(call->words[0], &left) || !toolbox_utils_read_byte(call->words[1], &right))
        return 0;
    uint32 args[8] = {call->words[0] + 1, call->words[1] + 1, left, right};
    for (unsigned argument = 4; argument < NELEM(args); ++argument)
        args[argument] = (int32_t)(int16_t)call->words[argument - 2];
    return cfp_private(reference, 0x281c, args, NELEM(args), &call->words[0]);
}

static int compare_companion_type_clear(uint32 record)
{
    return cfp_write(record, 0) && cfp_clear(record + 6, 1);
}

static int compare_companion_clear_cache(const ROMlib_carbon_reference* reference, bool system_cache)
{
    _Alignas(8) uint32 table = 0;
    _Alignas(8) uint16 count = 0;
    const uint32 args[] = {US_TO_SYN68K(&table), US_TO_SYN68K(&count)};
    uint32 present;
    if (!cfp_private(reference, system_cache ? 0x1e6c : 0x1e18, args, NELEM(args), &present))
        return 0;
    if (system_cache ? !CL(table) : !present)
        return 1;
    for (int index = 0; index < (int16_t)CW(count); ++index) {
        const uint32 entry = CL(table) + 2 + index * 14;
        if (!toolbox_utils_write_half(entry, UINT16_MAX) || !toolbox_utils_write_half(entry + 6, UINT16_MAX))
            return 0;
    }
    return 1;
}

static int carbon_compare___IUScriptOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUScriptOrder", 0x101c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16_t first = call->words[0], second = call->words[1];
    call->words[0] = 0;
    if (first == second)
        return 1;
    uint32 globals, table;
    int32_t a, b;
    if (!cfp_get(0x2b6, &globals) || !cfp_get(globals + 0x164, &table) ||
        !compare_companion_script_rank(&reference, first, table, &a) ||
        !compare_companion_script_rank(&reference, second, table, &b))
        return 0;
    call->words[0] = a < b ? UINT32_MAX : a > b;
    return 1;
}

static int carbon_compare___ScriptOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__ScriptOrder", 0x10c8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {(int32_t)(int16_t)call->words[0], (int32_t)(int16_t)call->words[1]};
    return cfp_private(&reference, 0x27bc, args, NELEM(args), &call->words[0]);
}

static int carbon_compare___IULangOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IULangOrder", 0x147c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {(int32_t)(int16_t)call->words[0], 0x7fff, (int32_t)(int16_t)call->words[1], 0x7fff};
    return cfp_private(&reference, 0x1314, args, NELEM(args), &call->words[0]);
}

static int carbon_compare___LanguageOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__LanguageOrder", 0x14ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {(int32_t)(int16_t)call->words[0], (int32_t)(int16_t)call->words[1]};
    return cfp_private(&reference, 0x27d4, args, NELEM(args), &call->words[0]);
}

static int carbon_compare___IUTextOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUTextOrder", 0x14d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_text_order(&reference, call, false);
}

static int carbon_compare___IUTextOrderSys(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUTextOrderSys", 0x168c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_text_order(&reference, call, true);
}

static int carbon_compare___TextOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__TextOrder", 0x15a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 args[8] = {call->words[0], call->words[1]};
    for (unsigned i = 2; i < NELEM(args); ++i)
        args[i] = (int32_t)(int16_t)call->words[i];
    return cfp_private(&reference, 0x281c, args, NELEM(args), &call->words[0]);
}

static int carbon_compare___IUStringOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUStringOrder", 0x15e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_string_order(&reference, call);
}

static int carbon_compare___StringOrder(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__StringOrder", 0x1638, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_string_order(&reference, call);
}

static int carbon_compare___IUGetItlScript(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUGetItlScript", 0x22b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_lookup(&reference, call->words[0], call->words[1], call->words[2], &call->words[0]);
}

static int carbon_compare___GetIntlResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__GetIntlResource", 0x22f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 kind = call->words[0], forcing = 0x0a, system = 0x12;
    uint32 forced, script;
    if (!cfp_private(&reference, 0x2864, &forcing, 1, &forced) ||
        !(forced ? cfp_private(&reference, 0x2864, &system, 1, &script)
                 : cfp_private(&reference, 0x287c, NULL, 0, &script)))
        return 0;
    return compare_companion_lookup(&reference, kind, script, 0, &call->words[0]);
}

static int carbon_compare___GetIntlResourceTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__GetIntlResourceTable", 0x2360, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle_out = call->words[2], offset_out = call->words[3], length_out = call->words[4];
    const uint32 table = (uint16)call->words[1];
    if (!cfp_write(handle_out, 0) || !cfp_write(offset_out, 0) || !cfp_write(length_out, 0))
        return 0;
    static const uint16 kinds[] = {2, 2, 4, 4, 4};
    static const uint16 offsets[] = {0x16, 0x18, 0x24, 0x20, 0x28};
    static const uint16 lengths[] = {0x36, 0x38, 0x3c, 0x3a, 0x3e};
    if (table >= NELEM(kinds))
        return 1;
    uint32 handle, data, offset;
    if (!compare_companion_lookup(&reference, kinds[table], call->words[0], 0, &handle))
        return 0;
    if (!handle)
        return 1;
    if (!cfp_get(handle, &data))
        return 0;
    if (!data)
        return 1;
    uint16 length, short_offset;
    if (kinds[table] == 4) {
        if (!cfp_get(data + offsets[table], &offset))
            return 0;
    }
    else {
        if (!toolbox_utils_read_half(data + offsets[table], &short_offset))
            return 0;
        offset = short_offset;
    }
    return toolbox_utils_read_half(data + lengths[table], &length) && cfp_write(offset_out, offset) &&
           cfp_write(length_out, length) && cfp_write(handle_out, handle);
}

static int carbon_compare___ClearIntlResourceCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__ClearIntlResourceCache", 0x24e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_clear_cache(&reference, false);
}

static int carbon_compare___IUClearCacheSys(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUClearCacheSys", 0x2520, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_clear_cache(&reference, true);
}

static int carbon_compare___IsMetric(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IsMetric", 0x2734, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 kind = 0;
    uint32 handle, data;
    call->words[0] = 0;
    if (!cfp_private(&reference, 0x2834, &kind, 1, &handle))
        return 0;
    if (!handle)
        return 1;
    if (!cfp_get(handle, &data))
        return 0;
    if (!data && (!cfp_private(&reference, 0x284c, &handle, 1, NULL) || !cfp_get(handle, &data)))
        return 0;
    Byte metric;
    if (data) {
        if (!toolbox_utils_read_byte(data + 0x1d, &metric))
            return 0;
        call->words[0] = metric != 0;
    }
    return 1;
}

static int carbon_compare___TypeSelectClear(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__TypeSelectClear", 0x175c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_type_clear(call->words[0]);
}

static int carbon_compare___TypeSelectNewKey(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__TypeSelectNewKey", 0x1770, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 event = call->words[0], record = call->words[1];
    uint16 what;
    call->words[0] = 0;
    if (!toolbox_utils_read_half(event, &what))
        return 0;
    if (what != 3)
        return 1;
    uint16 modifiers;
    Byte character;
    if (!toolbox_utils_read_half(event + 14, &modifiers) || !toolbox_utils_read_byte(event + 5, &character))
        return 0;
    if ((modifiers & 0x100) || character == 8 || character == 0x1b)
        return compare_companion_type_clear(record);
    uint16 threshold;
    uint32 when, previous;
    if (!toolbox_utils_read_half(0x18e, &threshold) || !cfp_get(event + 6, &when) || !cfp_get(record, &previous))
        return 0;
    if (when - previous > 2u * (threshold > 60 ? 60 : threshold) && !compare_companion_type_clear(record))
        return 0;
    const uint32 keyboard = 0x16, system = 0x12;
    uint32 script;
    if (!cfp_private(&reference, 0x2864, &keyboard, 1, &script) ||
        (!(int16_t)script && !cfp_private(&reference, 0x2864, &system, 1, &script)))
        return 0;
    uint16 saved_script;
    Byte length;
    if (!toolbox_utils_read_byte(record + 6, &length) || !toolbox_utils_read_half(record + 4, &saved_script))
        return 0;
    if (length && saved_script != (uint16)script) {
        if (!compare_companion_type_clear(record))
            return 0;
        length = 0;
    }
    if (!length && !toolbox_utils_write_half(record + 4, script))
        return 0;
    if (length >= 63)
        return 1;
    Byte* bytes = ROMlib_carbon_guest_memory(record + 6, length + 2, 1);
    if (!bytes || !cfp_write(record, when))
        return 0;
    bytes[0] = length + 1;
    bytes[length + 1] = character;
    call->words[0] = 1;
    return 1;
}

static int carbon_compare___TypeSelectCompare(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__TypeSelectCompare", 0x18d8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 record = call->words[0], text = call->words[2];
    const int32_t script = (int16_t)call->words[1];
    uint16 record_script;
    if (!toolbox_utils_read_half(record + 4, &record_script))
        return 0;
    const uint32 order[] = {(int32_t)(int16_t)record_script, script};
    if (!cfp_private(&reference, 0x29b4, order, NELEM(order), &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    Byte a, b;
    if (!toolbox_utils_read_byte(record + 6, &a) || !toolbox_utils_read_byte(text, &b))
        return 0;
    if (a == b) {
        if (!a)
            return 1;
        const void* first = ROMlib_carbon_guest_memory(record + 7, a, 0);
        const void* second = ROMlib_carbon_guest_memory(text + 1, b, 0);
        if (!first || !second)
            return 0;
        if (!memcmp(first, second, a))
            return 1;
    }
    const uint32 itl[] = {2, script, UINT32_MAX};
    uint32 handle;
    if (!cfp_private(&reference, 0x27ec, itl, NELEM(itl), &handle))
        return 0;
    if (!handle)
        return 1;
    const uint32 compare[] = {record + 7, text + 1, a, b, handle};
    return cfp_private(&reference, 0x29cc, compare, NELEM(compare), &call->words[0]);
}

static int carbon_compare___IUMagIDString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagIDString", 0x0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, false, false, false);
}

static int carbon_compare___IUMagIDPString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagIDPString", 0x38, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, true, false, false);
}

static int carbon_compare___IUMagString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagString", 0x6c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, false, true, false);
}

static int carbon_compare___IUMagPString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagPString", 0xa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, true, true, false);
}

static int carbon_compare___IUMagWString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagWString", 0xd8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, false, false, true);
}

static int carbon_compare___IUMagWPString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__IUMagWPString", 0x110, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return compare_companion_magnitude(&reference, call, true, false, true);
}

struct compare_companion_type_item {
    bool available;
    int16_t script;
    uint32 string;
};

static int compare_companion_type_item(const ROMlib_carbon_reference* reference, uint32 callback, uint32 context,
                                       int index, struct compare_companion_type_item* item)
{
    _Alignas(8) uint16 script = 0;
    _Alignas(8) uint32 string = 0;
    const uint32 args[] = {callback, 0x3f90, (uint32)index, US_TO_SYN68K(&script), US_TO_SYN68K(&string), context};
    uint32 present;
    if (!cfp_private(reference, 0x29e4, args, NELEM(args), &present))
        return 0;
    *item = (struct compare_companion_type_item){present != 0, (int16_t)CW(script), CL(string)};
    return 1;
}

static int compare_companion_type_copy(ROMlib_type_select_record* destination,
                                       const struct compare_companion_type_item* item)
{
    Byte length;
    if (!toolbox_utils_read_byte(item->string, &length))
        return 0;
    if (length > sizeof destination->keys - 1)
        length = sizeof destination->keys - 1;
    if (!cfp_move(US_TO_SYN68K(destination->keys + 1), item->string + 1, length))
        return 0;
    destination->script = CW(item->script);
    destination->keys[0] = length;
    return 1;
}

static bool compare_companion_type_matches(int order, int mode)
{
    return order == mode || (!mode && order > 0);
}

static int compare_companion_restore_resource_file(const ROMlib_carbon_reference* reference, uint32 file,
                                                   uint32 duplicate, uint32 original)
{
    const int restored = cfp_private(reference, 0x28dc, &file, 1, NULL);
    return (duplicate == original || cfp_private(reference, 0x299c, &duplicate, 1, NULL)) && restored;
}

static int carbon_compare___TypeSelectFindItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__TypeSelectFindItem", 0x1a48, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 record = call->words[0], callback = call->words[3], context = call->words[4];
    const int count = (int16_t)call->words[1];
    int mode = (int16_t)call->words[2];
    int first = 0, last = 0, best = 0;
    _Alignas(8) ROMlib_type_select_record preferred = {0};
    const uint32 preferred_address = US_TO_SYN68K(&preferred);
    for (int index = 1; index <= count; ++index) {
        struct compare_companion_type_item item;
        if (!compare_companion_type_item(&reference, callback, context, index, &item))
            return 0;
        if (!item.available)
            break;
        if (!item.string)
            continue;
        if (!first)
            first = index;
        last = index;
        const uint32 compare[] = {record, (int32_t)item.script, item.string};
        uint32 order;
        if (!cfp_private(&reference, 0x29fc, compare, NELEM(compare), &order))
            return 0;
        if (!compare_companion_type_matches(-(int16_t)order, mode))
            continue;
        if (best) {
            const uint32 ordered[] = {preferred_address + 6, item.string, (int32_t)(int16_t)CW(preferred.script),
                                      (int32_t)item.script,  (uint32)-7,  (uint32)-7};
            if (!cfp_private(&reference, 0x2a14, ordered, NELEM(ordered), &order))
                return 0;
            if (!compare_companion_type_matches((int16_t)order, mode))
                continue;
        }
        if (!compare_companion_type_copy(&preferred, &item))
            return 0;
        best = index;
    }
    Byte length;
    if (!toolbox_utils_read_byte(record + 6, &length))
        return 0;
    if ((length && best) || !first) {
        call->words[0] = best;
        return 1;
    }

    const int initial = mode > 0 ? first : last;
    if (mode <= 0)
        mode = -1;
    struct compare_companion_type_item item;
    if (!compare_companion_type_item(&reference, callback, context, initial, &item))
        return 0;
    if (!item.available || !item.string) {
        call->words[0] = best;
        return 1;
    }
    if (!compare_companion_type_copy(&preferred, &item))
        return 0;
    best = initial;
    for (int index = first; index <= count; ++index) {
        if (!compare_companion_type_item(&reference, callback, context, index, &item))
            return 0;
        if (!item.available)
            break;
        if (!item.string)
            continue;
        const uint32 compare[] = {preferred_address, (int32_t)item.script, item.string};
        uint32 order;
        if (!cfp_private(&reference, 0x29fc, compare, NELEM(compare), &order))
            return 0;
        if (compare_companion_type_matches((int16_t)order, mode)) {
            if (!compare_companion_type_copy(&preferred, &item))
                return 0;
            best = index;
        }
    }
    call->words[0] = best;
    return 1;
}

static int carbon_compare___SetIntlResource(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = compare_companion_reference("__SetIntlResource", 0x255c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 file = (int32_t)(int16_t)call->words[0], id = (int32_t)(int16_t)call->words[1];
    const uint32 resource = call->words[2];
    _Alignas(8) uint32 copy = CL(resource);
    const uint32 output = US_TO_SYN68K(&copy);
    uint32 status;
    if (!cfp_private(&reference, 0x2894, &output, 1, &status))
        return 0;
    if (status)
        return 1;

    const uint32 duplicate = CL(copy);
    uint32 previous;
    if (!cfp_private(&reference, 0x28ac, NULL, 0, &previous) || !cfp_private(&reference, 0x28c4, NULL, 0, &status))
        return 0;
    if (status)
        return duplicate == resource || cfp_private(&reference, 0x299c, &duplicate, 1, NULL);
    if (!cfp_private(&reference, 0x28dc, &file, 1, NULL) || !cfp_private(&reference, 0x28c4, NULL, 0, &status))
        return 0;
    if (status)
        return duplicate == resource || cfp_private(&reference, 0x299c, &duplicate, 1, NULL);

    const uint32 type = UINT32_C(0x494e544c);
    const uint32 lookup[] = {type, id};
    uint32 old_resource;
    _Alignas(8) Byte name[256] = {0};
    if (!cfp_private(&reference, 0x28f4, lookup, NELEM(lookup), &old_resource) ||
        !cfp_private(&reference, 0x28c4, NULL, 0, &status))
        return 0;
    if (!status && old_resource) {
        _Alignas(8) uint32 old_type;
        _Alignas(8) uint16 old_id;
        const uint32 info[] = {old_resource, US_TO_SYN68K(&old_id), US_TO_SYN68K(&old_type), US_TO_SYN68K(name)};
        if (!cfp_private(&reference, 0x290c, info, NELEM(info), NULL) ||
            !cfp_private(&reference, 0x2924, &old_resource, 1, NULL) ||
            !cfp_private(&reference, 0x28c4, NULL, 0, &status))
            return 0;
        if (status)
            return compare_companion_restore_resource_file(&reference, previous, duplicate, resource);
    }
    const Byte saved_length = name[0];
    name[0] = 0;
    const uint32 add[] = {duplicate, type, id, US_TO_SYN68K(name)};
    if (!cfp_private(&reference, 0x293c, add, NELEM(add), NULL) || !cfp_private(&reference, 0x28c4, NULL, 0, &status))
        return 0;
    if (status) {
        if (old_resource) {
            name[0] = saved_length;
            const uint32 restore[] = {old_resource, type, id, US_TO_SYN68K(name)};
            if (!cfp_private(&reference, 0x293c, restore, NELEM(restore), NULL))
                return 0;
        }
        return compare_companion_restore_resource_file(&reference, previous, duplicate, resource);
    }
    const uint32 writable[] = {duplicate, 0x20};
    const int updated =
        cfp_private(&reference, 0x2954, writable, NELEM(writable), NULL) &&
        cfp_private(&reference, 0x28c4, NULL, 0, NULL) && cfp_private(&reference, 0x296c, &duplicate, 1, NULL) &&
        cfp_private(&reference, 0x28c4, NULL, 0, NULL) && cfp_private(&reference, 0x2984, &file, 1, NULL) &&
        cfp_private(&reference, 0x28c4, NULL, 0, NULL);
    return cfp_private(&reference, 0x28dc, &previous, 1, NULL) && updated;
}

#endif
