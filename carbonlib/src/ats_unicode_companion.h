/*+===================================================================
  File:      ats_unicode_companion.h

  Summary:   Native System 9 ATSUnicodeLib operations.

  Classes:   None.

  Functions: Private ATSUnicodeLib PowerPC frame handlers.

  Origin:    System 9 ATSUnicodeLib fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATS_UNICODE_COMPANION_H
#define ROMAW_CARBON_ATS_UNICODE_COMPANION_H

#include "atsu.h"

static int ats_unicode_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                           ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ATSUnicodeLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x1a834 && reference->toc &&
        reference->toc_offset == 0x2bc && reference->toc_size == 0x6ea4)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int ats_unicode_result(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static int carbon_ats_unicode_ATSUCreateMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCreateMemorySetting", 0x6058, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint16 kind = call->words[0];
    const uint32 configuration = call->words[1], output = call->words[2];
    if (!output || !ROMlib_carbon_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 allocation_context, allocator;
    if (!cfp_get(toc - 0xb4, &allocation_context))
        return 0;
    if (kind == 1) {
        if (!cfp_private(&reference, 0x19ed8, &allocation_context, 1, &allocator))
            return 0;
    }
    else {
        uint32 custom[] = {allocation_context, 0, 0, 0, 0, 0};
        switch (kind) {
        case 0:
            custom[3] = toc + 0x324;
            if (!cfp_get(toc - 0xc0, &custom[2]) || !cfp_get(toc - 0xb8, &custom[4]))
                return 0;
            break;
        case 2:
            if (!configuration || !cfp_get(configuration, &custom[1]) || !custom[1])
                return ats_unicode_result(call, paramErr);
            custom[3] = toc + 0x33c;
            if (!cfp_get(toc - 0xa4, &custom[2]) || !cfp_get(toc - 0xa0, &custom[4]))
                return 0;
            break;
        case 3:
            if (!configuration || !cfp_get(configuration, &custom[2]) || !cfp_get(configuration + 4, &custom[3]) ||
                !cfp_get(configuration + 8, &custom[4]) || !cfp_get(configuration + 12, &custom[1]) || !custom[2] ||
                !custom[3] || !custom[4])
                return ats_unicode_result(call, paramErr);
            break;
        default:
            return ats_unicode_result(call, paramErr);
        }
        if (!cfp_private(&reference, 0x19ef0, custom, NELEM(custom), &allocator))
            return 0;
    }
    if (!allocator)
        return ats_unicode_result(call, memFullErr);
    uint32 pool = 0, setting = 0;
    const uint32 make_pool[] = {allocation_context, allocator, 0x800};
    const uint32 allocate[] = {allocator, 8, 1};
    int completed = cfp_private(&reference, 0x19f08, make_pool, NELEM(make_pool), &pool);
    if (completed && pool)
        completed = cfp_private(&reference, 0x19f20, allocate, NELEM(allocate), &setting);
    if (completed && setting && cfp_write(setting, allocator) && cfp_write(setting + 4, pool) &&
        cfp_write(output, setting))
        return ats_unicode_result(call, noErr);
    if (setting)
        completed = cfp_private(&reference, 0x19e30, &setting, 1, NULL) && completed;
    if (pool)
        completed = cfp_private(&reference, 0x19e48, &pool, 1, NULL) && completed;
    return cfp_private(&reference, 0x19e48, &allocator, 1, NULL) && completed && ats_unicode_result(call, memFullErr);
}

static int carbon_ats_unicode_ATSUSetCurrentMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUSetCurrentMemorySetting", 0x61f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 setting = call->words[0];
    if (!setting)
        return ats_unicode_result(call, paramErr);
    uint32 allocator;
    return cfp_get(setting, &allocator) && cfp_write(US_TO_SYN68K(reference.toc) + 0x5a8, setting) &&
           cfp_private(&reference, 0x19f38, &allocator, 1, NULL) && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUGetCurrentMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetCurrentMemorySetting", 0x623c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return cfp_get(US_TO_SYN68K(reference.toc) + 0x5a8, &call->words[0]);
}

static int carbon_ats_unicode_ATSUDisposeMemorySetting(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUDisposeMemorySetting", 0x6248, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 setting = call->words[0];
    if (!setting)
        return ats_unicode_result(call, paramErr);
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 current_address, current, allocator, pool;
    if (!cfp_get(toc - 0xb0, &current_address) || !cfp_get(current_address, &current) ||
        !cfp_get(setting, &allocator) || !cfp_get(setting + 4, &pool))
        return 0;
    return (current != setting || cfp_write(current_address, 0)) &&
           cfp_private(&reference, 0x19e30, &setting, 1, NULL) &&
           (!pool || cfp_private(&reference, 0x19e48, &pool, 1, NULL)) &&
           (!allocator || cfp_private(&reference, 0x19e48, &allocator, 1, NULL)) && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUGetFontFallbacks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetFontFallbacks", 0x41dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 toc = US_TO_SYN68K(reference.toc);
    uint32 source, count;
    if (!cfp_get(toc - 0xd0, &source) || !cfp_get(source, &count))
        return 0;
    if (call->words[2]) {
        uint32 method_address;
        if (!cfp_get(toc - 0xc8, &method_address))
            return 0;
        const void* method = ROMlib_carbon_guest_memory(method_address, 2, 0);
        void* output = ROMlib_carbon_guest_memory(call->words[2], 2, 1);
        if (!method || !output)
            return 0;
        memcpy(output, method, 2);
    }
    if (call->words[3] && !cfp_write(call->words[3], count))
        return 0;
    if (count > call->words[0])
        count = call->words[0];
    if (!count)
        return ats_unicode_result(call, noErr);
    if (!call->words[1] || count > UINT32_MAX / 4)
        return ats_unicode_result(call, paramErr);
    if (!cfp_get(toc - 0xcc, &source) || !cfp_get(source, &source))
        return 0;
    const void* fonts = ROMlib_carbon_guest_memory(source, count * 4, 0);
    void* output = ROMlib_carbon_guest_memory(call->words[1], count * 4, 1);
    if (!fonts || !output)
        return 0;
    memmove(output, fonts, count * 4);
    return ats_unicode_result(call, noErr);
}

static int ats_unicode_count_fonts(const ROMlib_carbon_reference* reference, uint32* count)
{
    return cfp_private(reference, 0x3c24, NULL, 0, NULL) && cfp_private(reference, 0x19fb0, NULL, 0, count);
}

static int ats_unicode_font_is_scalable(const ROMlib_carbon_reference* reference, uint32 format, bool* usable)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 cached_format;
    Byte cached;
    if (!cfp_get(toc + 0x5a0, &cached_format))
        return 0;
    if (format == cached_format) {
        if (!toolbox_utils_read_byte(toc + 0x6e78, &cached))
            return 0;
        *usable = !cached;
        return 1;
    }
    if (format == T(0xa5, 'k', 'b', 'd') || format == T(0xa5, 'l', 's', 't')) {
        *usable = false;
        return 1;
    }
    uint32 scaler = 0, status;
    const uint32 lookup[] = {format, US_TO_SYN68K(&scaler)};
    if (!cfp_private(reference, 0x1a010, lookup, NELEM(lookup), &status) || !cfp_write(toc + 0x5a0, format))
        return 0;
    Byte* unavailable = ROMlib_carbon_guest_memory(toc + 0x6e78, 1, 1);
    if (!unavailable)
        return 0;
    *unavailable = status != 0;
    *usable = !*unavailable;
    return 1;
}

static int ats_unicode_refresh_font_counts(const ROMlib_carbon_reference* reference, uint32* count, uint32* filtered)
{
    const uint32 toc = US_TO_SYN68K(reference->toc);
    uint32 records_address, complete_address, records = 0;
    if (!ats_unicode_count_fonts(reference, count) || !cfp_get(toc - 0xd8, &records_address) ||
        !cfp_get(toc - 0xd4, &complete_address))
        return 0;
    *filtered = 0;
    for (uint32 index = 0; index < *count; ++index) {
        const uint32 ordinal = index + 1;
        uint32 font;
        if (!cfp_private(reference, 0x19fc8, &ordinal, 1, &font))
            return 0;
        if (!font)
            break;
        uint32 format;
        bool usable;
        int ok = cfp_private(reference, 0x19ff8, &font, 1, &format) &&
                 ats_unicode_font_is_scalable(reference, format, &usable);
        if (ok && !usable) {
            ++*filtered;
            if (format == T(0xa5, 'l', 's', 't'))
                ok = cfp_private(reference, 0x19fe0, &font, 1, &records);
        }
        if (!cfp_private(reference, 0x19f80, &font, 1, NULL) || !ok)
            return 0;
    }
    Byte* complete = ROMlib_carbon_guest_memory(complete_address, 1, 1);
    if (!complete || !cfp_write(toc + 0x59c, *filtered) || !cfp_write(records_address, records))
        return 0;
    *complete = 1;
    return 1;
}

static int carbon_ats_unicode_ATSUFontCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUFontCount", 0x4274, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    if (!output)
        return ats_unicode_result(call, paramErr);
    uint32 count, filtered;
    return ats_unicode_refresh_font_counts(&reference, &count, &filtered) && cfp_write(output, count - filtered) &&
           ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUGetFontIDs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetFontIDs", 0x42cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], capacity = call->words[1], count_output = call->words[2];
    if ((!output && !count_output) || capacity > UINT32_MAX / 4 ||
        (output && capacity && !ROMlib_carbon_guest_memory(output, capacity * 4, 1)))
        return ats_unicode_result(call, paramErr);
    uint32 count, filtered;
    if (!ats_unicode_refresh_font_counts(&reference, &count, &filtered))
        return 0;
    if (output) {
        uint32 written = 0;
        for (uint32 index = 0; index < count && written < capacity; ++index) {
            const uint32 ordinal = index + 1;
            uint32 font;
            if (!cfp_private(&reference, 0x19fc8, &ordinal, 1, &font))
                return 0;
            if (!font)
                continue;
            uint32 id, checked = 0;
            bool usable = false;
            int valid =
                cfp_private(&reference, 0x19fe0, &font, 1, &id) && cfp_private(&reference, 0x19f68, &id, 1, &checked);
            if (valid && checked) {
                uint32 format;
                valid = cfp_private(&reference, 0x19ff8, &checked, 1, &format) &&
                        ats_unicode_font_is_scalable(&reference, format, &usable);
                valid = cfp_private(&reference, 0x19f80, &checked, 1, NULL) && valid;
            }
            if (!cfp_private(&reference, 0x19f80, &font, 1, NULL) || !valid)
                return 0;
            if (usable && !cfp_write(output + 4 * written++, id))
                return 0;
        }
    }
    return (!count_output || cfp_write(count_output, count - filtered)) && ats_unicode_result(call, noErr);
}

static int ats_unicode_virtual(uint32 object, unsigned slot, const uint32* arguments, unsigned count, uint32* result)
{
    uint32 table, vector;
    return cfp_get(object, &table) && table && cfp_get(table + slot, &vector) && vector &&
           cfp_callback(vector, arguments, count, result);
}

static int ats_unicode_read_short(uint32 address, uint16* value)
{
    const void* data = ROMlib_carbon_guest_memory(address, 2, 0);
    if (!data)
        return 0;
    memcpy(value, data, 2);
    *value = CW(*value);
    return 1;
}

static int32 ats_unicode_layout_status(uint32 layout, bool needs_text)
{
    uint16 signature;
    Byte has_text;
    if (!layout)
        return paramErr;
    if (!ats_unicode_read_short(layout + 8, &signature) || signature != 0x4e95)
        return -0x2256;
    if (needs_text && (!toolbox_utils_read_byte(layout + 0xe, &has_text) || !has_text))
        return -0x2256;
    return noErr;
}

static int ats_unicode_lock_layout(const ROMlib_carbon_reference* reference, uint32 layout, bool needs_text,
                                   int32* status)
{
    *status = ats_unicode_layout_status(layout, needs_text);
    if (*status)
        return 1;
    uint32 lock_status;
    if (!cfp_private(reference, 0x17da0, &layout, 1, &lock_status))
        return 0;
    *status = lock_status;
    return 1;
}

static int ats_unicode_unlock_layout(const ROMlib_carbon_reference* reference, uint32 layout)
{
    return cfp_private(reference, 0x17e68, &layout, 1, NULL);
}

static int ats_unicode_new_layout(const ROMlib_carbon_reference* reference, uint32 output, uint32 original,
                                  int32* status)
{
    if (!output || !ROMlib_carbon_guest_memory(output, 4, 1)) {
        *status = paramErr;
        return 1;
    }
    uint32 layout;
    const uint32 size = 0xac;
    if (!cfp_private(reference, 0x5ed8, &size, 1, &layout))
        return 0;
    if (!layout) {
        *status = memFullErr;
        return cfp_write(output, 0);
    }
    const uint32 initialize[] = {layout, original};
    if (!cfp_private(reference, original ? 0xdca4 : 0xdbd4, initialize, original ? 2 : 1, NULL))
        return 0;
    *status = noErr;
    return cfp_write(output, layout);
}

static int carbon_ats_unicode_ATSUCreateTextLayout(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCreateTextLayout", 0x4cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int32 status;
    return ats_unicode_new_layout(&reference, call->words[0], 0, &status) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUCreateAndCopyTextLayout(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCreateAndCopyTextLayout", 0x720, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], output = call->words[1];
    if (!output || !ROMlib_carbon_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);
    int32 status;
    if (!ats_unicode_lock_layout(&reference, source, false, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    const int created = ats_unicode_new_layout(&reference, output, source, &status);
    return ats_unicode_unlock_layout(&reference, source) && created && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUDisposeTextLayout(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUDisposeTextLayout", 0x9a0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    const int32 status = ats_unicode_layout_status(layout, false);
    if (status)
        return ats_unicode_result(call, status);
    const uint32 dispose[] = {layout, 1};
    return ats_unicode_virtual(layout, 0, dispose, NELEM(dispose), NULL) && ats_unicode_result(call, noErr);
}

static int ats_unicode_set_text(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference, uint32 layout,
                                bool handle, uint32* status)
{
    const uint32 source = call->words[1], start = call->words[2], length = call->words[3], count = call->words[4];
    uint32 data = source;
    if ((handle && source && !cfp_get(source, &data)) || !data || start > count || length > count - start) {
        *status = (uint32)(int32)paramErr;
        return 1;
    }
    int32 lock_status;
    if (!ats_unicode_lock_layout(reference, layout, false, &lock_status))
        return 0;
    if (lock_status) {
        *status = lock_status;
        return 1;
    }
    const uint32 set[] = {layout, source, start, length, count};
    const int updated = cfp_private(reference, handle ? 0xe62c : 0xe594, set, NELEM(set), status);
    return ats_unicode_unlock_layout(reference, layout) && updated;
}

static int ats_unicode_set_text_location(const char* name, uint32 offset, bool handle, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 status;
    return ats_unicode_set_text(call, &reference, call->words[0], handle, &status) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUSetTextPointerLocation(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_set_text_location("ATSUSetTextPointerLocation", 0x56c, false, call);
}

static int carbon_ats_unicode_ATSUSetTextHandleLocation(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_set_text_location("ATSUSetTextHandleLocation", 0x7c8, true, call);
}

static int ats_unicode_create_with_text(const char* name, uint32 offset, bool handle, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], start = call->words[1], length = call->words[2], count = call->words[3];
    const uint32 styles = call->words[4], style_lengths = call->words[5], style_refs = call->words[6];
    const uint32 output = call->words[7];
    uint32 data = source;
    if (!output || (styles && (!style_lengths || !style_refs)) || (handle && source && !cfp_get(source, &data)) ||
        (data && (start > count || length > count - start)))
        return ats_unicode_result(call, paramErr);

    int32 created;
    if (!ats_unicode_new_layout(&reference, output, 0, &created))
        return 0;
    if (created || !data)
        return ats_unicode_result(call, created);
    uint32 layout, status;
    if (!cfp_get(output, &layout))
        return 0;
    ROMlib_carbon_ppc_frame binding = {.words = {layout, source, start, length, count}};
    if (!ats_unicode_set_text(&binding, &reference, layout, handle, &status))
        return 0;
    if (!status && styles) {
        const uint32 apply[] = {layout, start, length, styles, style_lengths, style_refs};
        if (!cfp_private(&reference, 0x278, apply, NELEM(apply), &status))
            return 0;
    }
    return ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUCreateTextLayoutWithTextPtr(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_create_with_text("ATSUCreateTextLayoutWithTextPtr", 0x624, false, call);
}

static int carbon_ats_unicode_ATSUCreateTextLayoutWithTextHandle(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_create_with_text("ATSUCreateTextLayoutWithTextHandle", 0x88c, true, call);
}

static int ats_unicode_layout_refcon(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], parameter = call->words[1];
    if (!set && !parameter)
        return ats_unicode_result(call, paramErr);
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, false, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 value;
    const int accessed =
        set ? cfp_write(layout + 0xa, parameter) : cfp_get(layout + 0xa, &value) && cfp_write(parameter, value);
    return ats_unicode_unlock_layout(&reference, layout) && accessed && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUSetTextLayoutRefCon(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_layout_refcon("ATSUSetTextLayoutRefCon", 0xad4, true, call);
}

static int carbon_ats_unicode_ATSUGetTextLayoutRefCon(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_layout_refcon("ATSUGetTextLayoutRefCon", 0xb5c, false, call);
}

static int32 ats_unicode_style_status(uint32 style)
{
    uint16 signature;
    if (!style)
        return paramErr;
    return ats_unicode_read_short(style + 0xb0, &signature) && signature == 0x4e95 ? noErr : -0x2257;
}

static int ats_unicode_new_style(const ROMlib_carbon_reference* reference, uint32 output, uint32 original,
                                 ROMlib_carbon_ppc_frame* call)
{
    if (!output || !ROMlib_carbon_guest_memory(output, 4, 1))
        return ats_unicode_result(call, paramErr);
    const uint32 bytes = 0xc8;
    uint32 style;
    if (!cfp_private(reference, 0x5ed8, &bytes, 1, &style))
        return 0;
    if (!style)
        return cfp_write(output, 0) && ats_unicode_result(call, memFullErr);

    const uint32 initialize[] = {style, original};
    if (!cfp_private(reference, original ? 0x8198 : 0x8114, initialize, original ? 2 : 1, NULL))
        return 0;
    if (!cfp_write(output, style))
        return 0;
    if (original)
        return ats_unicode_result(call, noErr);
    return ats_unicode_virtual(style, 0x108, &style, 1, &call->words[0]);
}

static int carbon_ats_unicode_ATSUCreateStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCreateStyle", 0x2af8, call, &reference);
    return disposition == 1 ? ats_unicode_new_style(&reference, call->words[0], 0, call) : disposition == 2;
}

static int carbon_ats_unicode_ATSUCreateAndCopyStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCreateAndCopyStyle", 0x2ba4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 status = ats_unicode_style_status(call->words[0]);
    return status ? ats_unicode_result(call, status)
                  : ats_unicode_new_style(&reference, call->words[1], call->words[0], call);
}

static int carbon_ats_unicode_ATSUDisposeStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUDisposeStyle", 0x2c4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const int32 status = ats_unicode_style_status(style);
    if (status)
        return ats_unicode_result(call, status);
    const uint32 dispose[] = {style, 1};
    return ats_unicode_virtual(style, 0x104, dispose, NELEM(dispose), NULL) && ats_unicode_result(call, noErr);
}

static int ats_unicode_style_refcon(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], parameter = call->words[1];
    if (!set && !parameter)
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_style_status(style);
    if (status)
        return ats_unicode_result(call, status);
    uint32 value;
    const int accessed =
        set ? cfp_write(style + 0xb2, parameter) : cfp_get(style + 0xb2, &value) && cfp_write(parameter, value);
    return accessed && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUSetStyleRefCon(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_style_refcon("ATSUSetStyleRefCon", 0x2cd8, true, call);
}

static int carbon_ats_unicode_ATSUGetStyleRefCon(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_style_refcon("ATSUGetStyleRefCon", 0x2d60, false, call);
}

static int carbon_ats_unicode_ATSUStyleIsEmpty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUStyleIsEmpty", 0x3200, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    Byte* output = call->words[1] ? ROMlib_carbon_guest_memory(call->words[1], 1, 1) : NULL;
    if (!output)
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_style_status(style);
    if (status)
        return ats_unicode_result(call, status);
    Byte flags;
    uint32 features, variations, attributes, custom_attributes;
    if (!cfp_get(style + 0xbc, &features) || !toolbox_utils_read_byte(style + 0xba, &flags) ||
        !cfp_get(style + 0xb6, &variations) || !cfp_get(style + 0xa4, &attributes) ||
        !cfp_get(style + 0x9c, &custom_attributes))
        return 0;
    *output = !(flags || features || variations || attributes || custom_attributes);
    return ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUCompareStyles(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCompareStyles", 0x2df8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 left = call->words[0], right = call->words[1];
    void* output = call->words[2] ? ROMlib_carbon_guest_memory(call->words[2], 2, 1) : NULL;
    if (!output)
        return ats_unicode_result(call, paramErr);
    int32 status = ats_unicode_style_status(left);
    if (!status)
        status = ats_unicode_style_status(right);
    if (status)
        return ats_unicode_result(call, status);
    const uint32 compare[] = {left, right};
    const unsigned slots[] = {0x110, 0x118, 0x11c};
    const unsigned matches[] = {2, 3, 1};
    uint16 result = 0;
    for (unsigned index = 0; index < NELEM(slots); ++index) {
        uint32 same;
        if (!ats_unicode_virtual(left, slots[index], compare, NELEM(compare), &same))
            return 0;
        if (same) {
            result = CW((uint16)matches[index]);
            break;
        }
    }
    memcpy(output, &result, sizeof(result));
    return ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUClearStyle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUClearStyle", 0x3158, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0];
    const int32 status = ats_unicode_style_status(style);
    if (status)
        return ats_unicode_result(call, status);
    _Alignas(8) Byte defaults[0xc8];
    const uint32 temporary = US_TO_SYN68K(defaults);
    uint32 constructed;
    if (!cfp_private(&reference, 0x8114, &temporary, 1, &constructed))
        return 0;
    const uint32 copy[] = {style, constructed};
    const int cleared = cfp_private(&reference, 0x8438, copy, NELEM(copy), NULL) &&
                        ats_unicode_virtual(style, 0x108, &style, 1, &call->words[0]);
    return cfp_private(&reference, 0x8270, &temporary, 1, NULL) && cleared;
}

static int carbon_ats_unicode_ATSUGetTextLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetTextLocation", 0xc84, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    const unsigned slots[] = {4, 0x10, 0x12, 0x16, 0x1a};
    int read = 1;
    for (unsigned index = 0; index < NELEM(slots) && read; ++index) {
        const uint32 address = call->words[index + 1];
        if (!address)
            continue;
        if (index == 1) {
            Byte* output = ROMlib_carbon_guest_memory(address, 1, 1);
            read = output && toolbox_utils_read_byte(layout + slots[index], output);
        }
        else {
            uint32 value;
            read = cfp_get(layout + slots[index], &value) && cfp_write(address, value);
        }
    }
    return ats_unicode_unlock_layout(&reference, layout) && read && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUTextMoved(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUTextMoved", 0xeec, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], replacement = call->words[1];
    if (!replacement)
        return ats_unicode_result(call, paramErr);
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    Byte handle;
    const int updated =
        toolbox_utils_read_byte(layout + 0x10, &handle) && (handle || cfp_write(layout + 4, replacement));
    return ats_unicode_unlock_layout(&reference, layout) && updated &&
           ats_unicode_result(call, handle ? paramErr : noErr);
}

static int ats_unicode_edit_text(const char* name, uint32 offset, bool remove, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 first = call->words[1], length = call->words[2];
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 range_start, range_length, result = (uint32)-0x2258;
    int edited = cfp_get(layout + 0x12, &range_start) && cfp_get(layout + 0x16, &range_length);
    if (edited) {
        if (first == UINT32_MAX)
            first = range_start;
        if (remove && length == UINT32_MAX)
            length = range_length - first;
        if (first >= range_start && first - range_start <= range_length &&
            (!remove || length <= range_length - (first - range_start))) {
            const uint32 change[] = {layout, first, length};
            edited = cfp_private(&reference, remove ? 0xe718 : 0xe9c0, change, NELEM(change), &result);
        }
    }
    return ats_unicode_unlock_layout(&reference, layout) && edited && ats_unicode_result(call, result);
}

static int carbon_ats_unicode_ATSUTextInserted(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_edit_text("ATSUTextInserted", 0xe10, false, call);
}

static int carbon_ats_unicode_ATSUTextDeleted(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_edit_text("ATSUTextDeleted", 0xd38, true, call);
}

static int carbon_ats_unicode_ATSUClearLayoutCache(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUClearLayoutCache", 0x9fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    uint32 position = call->words[1];
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 first, length, result = (uint32)-0x2258;
    int cleared = cfp_get(layout + 0x12, &first) && cfp_get(layout + 0x16, &length);
    if (cleared) {
        if (position == UINT32_MAX)
            position = first;
        if (position >= first && position - first <= length) {
            const uint32 invalidate[] = {layout, position};
            cleared = cfp_private(&reference, 0xe528, invalidate, NELEM(invalidate), &result);
        }
    }
    return ats_unicode_unlock_layout(&reference, layout) && cleared && ats_unicode_result(call, result);
}

static int ats_unicode_transient_matching(const char* name, uint32 offset, bool set, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0], parameter = call->words[1];
    int32 status;
    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    int updated = 1;
    if (set) {
        Byte* value = ROMlib_carbon_guest_memory(layout + 0xf, 1, 1);
        updated = value != NULL;
        if (value && *value != (Byte)parameter) {
            *value = (Byte)parameter;
            const uint32 invalidate[] = {layout, 0};
            updated = cfp_private(&reference, 0xdf68, invalidate, NELEM(invalidate), NULL);
        }
    }
    else if (parameter) {
        Byte* value = ROMlib_carbon_guest_memory(parameter, 1, 1);
        updated = value && toolbox_utils_read_byte(layout + 0xf, value);
    }
    return ats_unicode_unlock_layout(&reference, layout) && updated && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUSetTransientFontMatching(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_transient_matching("ATSUSetTransientFontMatching", 0x29a8, true, call);
}

static int carbon_ats_unicode_ATSUGetTransientFontMatching(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_transient_matching("ATSUGetTransientFontMatching", 0x2a4c, false, call);
}

static int ats_unicode_bump_style(const ROMlib_carbon_reference* reference, uint32 style)
{
    const uint32 counter = US_TO_SYN68K(reference->toc) + 0x584;
    uint32 generation;
    if (!cfp_get(counter, &generation))
        return 0;
    return cfp_write(counter, generation + 1) && cfp_write(style + 0xac, generation + 1);
}

static int carbon_ats_unicode_ATSUClearAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUClearAttributes", 0x3568, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], count = call->words[1], tags = call->words[2];
    const int32 invalid = ats_unicode_style_status(style);
    if (invalid)
        return ats_unicode_result(call, invalid);
    uint32 status = 0;
    if (count == UINT32_MAX) {
        if (!cfp_private(&reference, 0xbbb0, &style, 1, NULL))
            return 0;
    }
    else if (tags && count) {
        if (count > UINT32_MAX / 4 || !ROMlib_carbon_guest_memory(tags, count * 4, 0))
            return ats_unicode_result(call, paramErr);
        for (uint32 index = 0; index < count && !status; ++index) {
            uint32 tag;
            if (!cfp_get(tags + index * 4, &tag))
                return 0;
            const uint32 clear[] = {style, tag};
            if (!cfp_private(&reference, 0xb6c8, clear, NELEM(clear), &status))
                return 0;
        }
        if (!cfp_private(&reference, 0x1a220, &style, 1, NULL))
            return 0;
    }
    return ats_unicode_bump_style(&reference, style) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUSetAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUSetAttributes", 0x3360, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], count = call->words[1], tags = call->words[2], sizes = call->words[3],
                 values = call->words[4];
    if (!tags || !sizes || !values || count > UINT32_MAX / 4 ||
        (count &&
         (!ROMlib_carbon_guest_memory(tags, count * 4, 0) || !ROMlib_carbon_guest_memory(sizes, count * 4, 0) ||
          !ROMlib_carbon_guest_memory(values, count * 4, 0))))
        return ats_unicode_result(call, paramErr);
    const int32 invalid = ats_unicode_style_status(style);
    if (invalid)
        return ats_unicode_result(call, invalid);
    const uint32 workers[] = {0xa584, 0xa774};
    for (unsigned pass = 0; pass < NELEM(workers); ++pass) {
        for (uint32 index = 0; index < count; ++index) {
            uint32 attribute[] = {style, 0, 0, 0}, status;
            if (!cfp_get(tags + index * 4, &attribute[1]) || !cfp_get(values + index * 4, &attribute[2]) ||
                !cfp_get(sizes + index * 4, &attribute[3]) ||
                !cfp_private(&reference, workers[pass], attribute, NELEM(attribute), &status))
                return 0;
            if (status)
                return ats_unicode_result(call, status);
        }
    }
    return ats_unicode_result(call, noErr);
}

static int ats_unicode_style_attribute(const ROMlib_carbon_reference* reference, const uint32* arguments,
                                       uint32* status)
{
    const uint32 style = arguments[0], tag = arguments[1], capacity = arguments[2], output = arguments[3],
                 actual = arguments[4];
    const uint32 font_id = 0x105, point_size = 0x106;
    if (tag != font_id && tag != point_size) {
        const uint32 get[] = {style, tag, output, capacity, actual};
        return cfp_private(reference, 0x9514, get, NELEM(get), status);
    }
    *status = 0;
    uint32 value;
    if (tag == font_id) {
        if (!ats_unicode_virtual(style, 0x84, &style, 1, &value))
            return 0;
    }
    else {
        uint32 size = 0;
        const uint32 get[] = {style, US_TO_SYN68K(&size)};
        if (!ats_unicode_virtual(style, 0x88, get, NELEM(get), NULL))
            return 0;
        value = CL(size);
    }
    if (capacity < 4)
        *status = (uint32)-0x225e;
    else if ((output && !cfp_write(output, value)) || (actual && !cfp_write(actual, 4)))
        return 0;
    uint32 fields;
    if (!cfp_get(style + 0xbc, &fields))
        return 0;
    if (!(fields & (tag == font_id ? 1 : 2)))
        *status = (uint32)-0x2261;
    return 1;
}

static int carbon_ats_unicode_ATSUGetAttribute(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetAttribute", 0x3428, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int32 invalid = ats_unicode_style_status(call->words[0]);
    if (invalid)
        return ats_unicode_result(call, invalid);
    uint32 status;
    return ats_unicode_style_attribute(&reference, call->words, &status) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUGetAllAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetAllAttributes", 0x34b8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], entries = call->words[1], capacity = call->words[2], actual = call->words[3];
    if (!actual || (capacity && !entries) || capacity > UINT16_MAX)
        return ats_unicode_result(call, paramErr);
    const int32 invalid = ats_unicode_style_status(style);
    if (invalid)
        return ats_unicode_result(call, invalid);
    uint32 custom, fields, count = 0;
    Byte flags;
    if (!cfp_get(style + 0xb6, &custom) || !cfp_get(style + 0xbc, &fields) ||
        !toolbox_utils_read_byte(style + 0xba, &flags) ||
        (custom && !cfp_private(&reference, 0x1a178, &custom, 1, &count)))
        return 0;
    count += __builtin_popcount(fields) + __builtin_popcount(flags);
    if (!cfp_write(actual, count))
        return 0;
    const uint32 limit = capacity < count ? capacity : count;
    if (limit && !ROMlib_carbon_guest_memory(entries, limit * 8, 1))
        return 0;
    for (uint32 index = 0; index < limit; ++index) {
        const uint32 get[] = {style, index, entries + index * 8};
        if (!cfp_private(&reference, 0x8ec4, get, NELEM(get), NULL))
            return 0;
    }
    return ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUCopyAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCopyAttributes", 0x2f30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], target = call->words[1];
    int32 invalid = ats_unicode_style_status(source);
    if (!invalid)
        invalid = ats_unicode_style_status(target);
    if (invalid || source == target)
        return ats_unicode_result(call, invalid);
    uint32 source_flags, target_flags, locator, source_locator, source_collection, target_collection;
    uint16 script, override_flags;
    Byte decorations;
    if (!cfp_get(source + 0xbc, &source_flags) || !cfp_get(target + 0xbc, &target_flags) ||
        !cfp_get(target + 0xc2, &locator) || !cfp_get(source + 0xc2, &source_locator) ||
        !cfp_get(source + 0xb6, &source_collection) || !cfp_get(target + 0xb6, &target_collection) ||
        !ats_unicode_read_short(source + 0xc6, &script) || !ats_unicode_read_short(source + 0xc0, &override_flags) ||
        !toolbox_utils_read_byte(source + 0xba, &decorations))
        return 0;
    uint32 copied_collection = 0;
    if (source_collection) {
        if (!cfp_private(&reference, 0x1a130, &source_collection, 1, &copied_collection))
            return 0;
        if (!copied_collection)
            return ats_unicode_result(call, memFullErr);
    }
    const uint32 assign[] = {target, source};
    if (!cfp_private(&reference, 0x1a118, assign, NELEM(assign), NULL)) {
        if (copied_collection)
            cfp_private(&reference, 0x1a160, &copied_collection, 1, NULL);
        return 0;
    }
    const uint32 locator_slot = target + 0xc2, borrowed = 1u << 21;
    if ((locator && !(target_flags & borrowed) && !cfp_private(&reference, 0x1a148, &locator_slot, 1, NULL)) ||
        (target_collection && !cfp_private(&reference, 0x1a160, &target_collection, 1, NULL)))
        return 0;
    Byte* face = ROMlib_carbon_guest_memory(target + 0xba, 1, 1);
    void* script_output = ROMlib_carbon_guest_memory(target + 0xc6, 2, 1);
    void* flags_output = ROMlib_carbon_guest_memory(target + 0xc0, 2, 1);
    if (!face || !script_output || !flags_output)
        return 0;
    *face = decorations;
    script = CW(script);
    override_flags = CW(override_flags);
    memcpy(script_output, &script, 2);
    memcpy(flags_output, &override_flags, 2);
    return cfp_write(locator_slot, (source_flags & borrowed) ? source_locator : 0) &&
           cfp_write(target + 0xbc, source_flags) && cfp_write(target + 0xb6, copied_collection) &&
           ats_unicode_bump_style(&reference, target) && ats_unicode_result(call, noErr);
}

static int ats_unicode_line_offset(uint32 layout, uint32* position, uint32* status)
{
    uint32 first, length;
    if (!cfp_get(layout + 0x12, &first) || !cfp_get(layout + 0x16, &length))
        return 0;
    if (*position == UINT32_MAX)
        *position = first == UINT32_MAX ? length - 1 : first;
    *status = *position < first || *position - first > length ? (uint32)-0x2258 : 0;
    return 1;
}

static int ats_unicode_get_control_data(uint32 controls, uint32 tag, uint32 capacity, uint32 output, uint32 actual,
                                        uint32* status)
{
    const Byte offsets[] = {8, 0x20, 0x24, 0xc, 0x10, 4, 0x14, 0x18, 0x1c, 0x26, 0x28};
    const Byte sizes[] = {4, 4, 1, 4, 4, 0x80, 4, 4, 4, 2, 4};
    if (!tag || tag > NELEM(offsets)) {
        *status = (uint32)-0x225f;
        return 1;
    }
    const uint32 size = sizes[tag - 1];
    if (actual && !cfp_write(actual, size))
        return 0;
    if (capacity < size) {
        *status = (uint32)-0x225e;
        return 1;
    }
    uint32 flags;
    if (!cfp_get(controls, &flags))
        return 0;
    *status = flags & (1u << (tag - 1)) ? 0 : (uint32)-0x2261;
    if (!output)
        return 1;
    uint32 data = controls + offsets[tag - 1];
    if (tag == 6 && !cfp_get(data, &data))
        return 0;
    void* destination = ROMlib_carbon_guest_memory(output, size, 1);
    if (!destination)
        return 0;
    if ((tag == 6 && !data) || (tag == 11 && !(flags & (1u << 10)))) {
        memset(destination, 0, size);
        return 1;
    }
    const void* source = ROMlib_carbon_guest_memory(data, size, 0);
    if (!source)
        return 0;
    memmove(destination, source, size);
    return 1;
}

static int ats_unicode_list_controls(uint32 controls, uint32 output, uint32 capacity, uint32 count_output,
                                     uint32* status)
{
    const Byte sizes[] = {4, 4, 1, 4, 4, 0x80, 4, 4, 4, 2, 4};
    uint32 flags, count = 0;
    if (!count_output) {
        *status = (uint32)(int32)paramErr;
        return 1;
    }
    if (!cfp_get(controls, &flags))
        return 0;
    for (unsigned index = 0; index < NELEM(sizes); ++index) {
        if (!(flags & (1u << index)))
            continue;
        if (output && count < capacity) {
            const uint32 row = output + count * 8;
            if (!cfp_write(row, index + 1) || !cfp_write(row + 4, sizes[index]))
                return 0;
        }
        ++count;
    }
    return cfp_write(count_output, count);
}

static int ats_unicode_query_controls(const char* name, uint32 offset, bool per_line, bool all,
                                      ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    int32 lock_status;
    if (!ats_unicode_lock_layout(&reference, layout, per_line, &lock_status))
        return 0;
    if (lock_status)
        return ats_unicode_result(call, lock_status);
    uint32 status = 0, line = per_line ? call->words[1] : UINT32_MAX;
    int queried = !per_line || ats_unicode_line_offset(layout, &line, &status);
    if (queried && !status) {
        uint32 controls;
        const uint32 get[] = {layout, line, 1, 0};
        queried = cfp_private(&reference, 0xf710, get, NELEM(get), &controls);
        if (queried && controls) {
            const uint32* parameters = call->words + (per_line ? 2 : 1);
            if (all)
                queried = ats_unicode_list_controls(controls, parameters[0], parameters[1], parameters[2], &status);
            else
                queried = ats_unicode_get_control_data(controls, parameters[0], parameters[1], parameters[2],
                                                       parameters[3], &status);
        }
        else if (queried)
            status = (uint32)-0x2256;
    }
    return ats_unicode_unlock_layout(&reference, layout) && queried && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUGetLayoutControl(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_query_controls("ATSUGetLayoutControl", 0x10f4, false, false, call);
}

static int carbon_ats_unicode_ATSUGetLineControl(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_query_controls("ATSUGetLineControl", 0x14e4, true, false, call);
}

static int carbon_ats_unicode_ATSUGetAllLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_query_controls("ATSUGetAllLayoutControls", 0x1188, false, true, call);
}

static int carbon_ats_unicode_ATSUGetAllLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_query_controls("ATSUGetAllLineControls", 0x15c8, true, true, call);
}

static int ats_unicode_copy_layout_control_record(const ROMlib_carbon_reference* reference, uint32 target,
                                                  uint32 source, uint32* status)
{
    const void* data = ROMlib_carbon_guest_memory(source + 0x1e, 0x2c, 0);
    void* destination = ROMlib_carbon_guest_memory(target + 0x1e, 0x2c, 1);
    uint32 flags, original_tabs, replacement_tabs;
    if (!data || !destination || !cfp_get(source + 0x1e, &flags) || !cfp_get(source + 0x22, &original_tabs) ||
        !cfp_get(target + 0x22, &replacement_tabs))
        return 0;
    if (original_tabs && (flags & 0x20)) {
        const void* tab_data = ROMlib_carbon_guest_memory(original_tabs, 0x80, 0);
        if (!tab_data)
            return 0;
        if (!replacement_tabs) {
            const uint32 allocate[] = {0x80, 1};
            if (!cfp_private(reference, 0x5e10, allocate, NELEM(allocate), &replacement_tabs))
                return 0;
            if (!replacement_tabs) {
                *status = (uint32)(int32)memFullErr;
                return 1;
            }
        }
        void* tabs = ROMlib_carbon_guest_memory(replacement_tabs, 0x80, 1);
        if (!tabs)
            return 0;
        memmove(tabs, tab_data, 0x80);
    }
    else if (replacement_tabs) {
        if (!cfp_private(reference, 0x59bc, &replacement_tabs, 1, NULL))
            return 0;
        replacement_tabs = 0;
    }
    memmove(destination, data, 0x2c);
    return cfp_write(target + 0x22, replacement_tabs);
}

static int ats_unicode_copy_controls(const char* name, uint32 offset, bool per_line, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], target = call->words[per_line ? 2 : 1];
    int32 lock_status;
    if (!ats_unicode_lock_layout(&reference, source, per_line, &lock_status))
        return 0;
    if (lock_status)
        return ats_unicode_result(call, lock_status);
    uint32 status = 0, source_line = call->words[1], target_line = call->words[3];
    int copied = !per_line || ats_unicode_line_offset(source, &source_line, &status);
    bool target_locked = false;
    if (copied && !status) {
        if (source == target && per_line)
            lock_status = 0;
        else {
            copied = ats_unicode_lock_layout(&reference, target, per_line, &lock_status);
            target_locked = copied && !lock_status;
        }
        status = lock_status;
    }
    if (copied && !status) {
        if (per_line) {
            copied = ats_unicode_line_offset(target, &target_line, &status);
            const uint32 copy[] = {target, source, source_line, target_line};
            if (copied && !status)
                copied = cfp_private(&reference, 0x169b4, copy, NELEM(copy), &status);
        }
        else
            copied = ats_unicode_copy_layout_control_record(&reference, target, source, &status);
    }
    const int unlocked = !target_locked || ats_unicode_unlock_layout(&reference, target);
    return ats_unicode_unlock_layout(&reference, source) && unlocked && copied && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUCopyLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_copy_controls("ATSUCopyLayoutControls", 0xfa4, false, call);
}

static int carbon_ats_unicode_ATSUCopyLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_copy_controls("ATSUCopyLineControls", 0x1298, true, call);
}

static int ats_unicode_invalidate_line(const ROMlib_carbon_reference* reference, uint32 layout, uint32 position)
{
    uint32 line = 0;
    if (position != UINT32_MAX) {
        uint32 index, records;
        const uint32 find[] = {layout, position, 1};
        if (!cfp_private(reference, 0xe470, find, NELEM(find), &index) || !cfp_get(layout + 0x88, &records) || !records)
            return 0;
        line = records + index * 0x6c;
    }
    const uint32 invalidate[] = {layout, line};
    return cfp_private(reference, 0xdf68, invalidate, NELEM(invalidate), NULL);
}

static int ats_unicode_change_control_values(const ROMlib_carbon_reference* reference, uint32 layout, uint32 position,
                                             uint32 count, const uint32* parameters, bool clear, uint32* status)
{
    const Byte offsets[] = {8, 0x20, 0x24, 0xc, 0x10, 4, 0x14, 0x18, 0x1c};
    const uint32 lookup[] = {layout, position, 1, 0};
    uint32 controls, fields;
    if (!cfp_private(reference, 0xf710, lookup, NELEM(lookup), &controls) || !cfp_get(controls, &fields))
        return 0;
    bool changed = false;
    for (uint32 index = 0; index < count; ++index) {
        const uint32 offset = index * 4;
        uint32 tag, value_address = 0, value = 0, prior;
        if (!cfp_get(parameters[1] + offset, &tag))
            return 0;
        if (!clear && !cfp_get(parameters[3] + offset, &value_address))
            return 0;
        const uint32 mask = 1u << (tag - 1);
        if (clear && !(fields & mask))
            continue;
        if (tag == 3) {
            Byte* field = ROMlib_carbon_guest_memory(controls + offsets[tag - 1], 1, 1);
            Byte byte = 0;
            if (!field || (!clear && !toolbox_utils_read_byte(value_address, &byte)))
                return 0;
            changed |= clear || byte != *field;
            *field = byte;
            fields = clear ? fields & ~mask : fields | mask;
        }
        else {
            const uint32 address = controls + offsets[tag - 1];
            if (!cfp_get(address, &prior) || (!clear && !cfp_get(value_address, &value)))
                return 0;
            bool present = !clear;
            if (tag == 1 && value == 0)
                present = false;
            if (tag == 8 || tag == 9) {
                if (clear)
                    value = 0x7fffffff;
                present = value != 0x7fffffff;
            }
            else
                changed |= (clear && (fields & mask)) || value != prior;
            if (!cfp_write(address, value))
                return 0;
            fields = present ? fields | mask : fields & ~mask;
        }
        if (!cfp_write(controls, fields))
            return 0;
    }
    *status = 0;
    return !changed || ats_unicode_invalidate_line(reference, layout, position);
}

static int ats_unicode_change_controls(const char* name, uint32 offset, bool per_line, bool clear,
                                       ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 layout = call->words[0];
    const uint32* parameters = call->words + (per_line ? 2 : 1);
    const uint32 count = parameters[0];
    const int32 invalid = ats_unicode_layout_status(layout, per_line);
    if (invalid)
        return ats_unicode_result(call, invalid);
    if (clear && count == UINT32_MAX)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (count > UINT32_MAX / 4 || (count && (!parameters[1] || (!clear && (!parameters[2] || !parameters[3])))))
        return ats_unicode_result(call, paramErr);
    for (uint32 index = 0; index < count; ++index) {
        uint32 tag;
        if (!cfp_get(parameters[1] + index * 4, &tag))
            return 0;
        if (!tag || tag > 9 || tag == 2 || tag == 6 || (per_line && (tag == 3 || tag == 7)))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (!clear) {
            uint32 size, data, status;
            if (!cfp_get(parameters[2] + index * 4, &size) || !cfp_get(parameters[3] + index * 4, &data))
                return 0;
            if (!data || size != (tag == 3 ? 1 : 4))
                return ROMlib_carbon_invoke_frame(reference.function, call);
            const uint32 validate[] = {layout, tag, size, data};
            if (!cfp_private(&reference, 0x1689c, validate, NELEM(validate), &status))
                return 0;
            if (status)
                return ats_unicode_result(call, status);
        }
    }
    int32 lock_status;
    if (!ats_unicode_lock_layout(&reference, layout, per_line, &lock_status))
        return 0;
    if (lock_status)
        return ats_unicode_result(call, lock_status);
    uint32 status = 0, position = per_line ? call->words[1] : UINT32_MAX;
    int updated = !per_line || ats_unicode_line_offset(layout, &position, &status);
    if (updated && !status && count)
        updated = ats_unicode_change_control_values(&reference, layout, position, count, parameters, clear, &status);
    return ats_unicode_unlock_layout(&reference, layout) && updated && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUSetLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_change_controls("ATSUSetLayoutControls", 0x1060, false, false, call);
}

static int carbon_ats_unicode_ATSUSetLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_change_controls("ATSUSetLineControls", 0x1400, true, false, call);
}

static int carbon_ats_unicode_ATSUClearLayoutControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_change_controls("ATSUClearLayoutControls", 0x1214, false, true, call);
}

static int carbon_ats_unicode_ATSUClearLineControls(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_change_controls("ATSUClearLineControls", 0x16a4, true, true, call);
}

enum ats_unicode_font_operation {
    ats_unicode_count_types,
    ats_unicode_get_types,
    ats_unicode_count_selectors,
    ats_unicode_get_selectors,
    ats_unicode_feature_name,
    ats_unicode_count_tracks,
    ats_unicode_get_track,
    ats_unicode_count_axes,
    ats_unicode_get_axis,
    ats_unicode_axis_name,
    ats_unicode_count_instances,
    ats_unicode_get_instance,
    ats_unicode_instance_name
};

typedef struct {
    const uint8* bytes;
    uint32 size;
} ATSUnicodeFontTable;

static const uint8* ats_unicode_font_slice(const ATSUnicodeFontTable* table, uint64_t offset, uint32 size)
{
    if (!table->bytes || offset > table->size || size > table->size - offset)
        return NULL;
    return table->bytes + offset;
}

static uint16 ats_unicode_sfnt_short(const uint8* bytes)
{
    return ((uint16)bytes[0] << 8) | bytes[1];
}

static uint32 ats_unicode_sfnt_word(const uint8* bytes)
{
    return ((uint32)ats_unicode_sfnt_short(bytes) << 16) | ats_unicode_sfnt_short(bytes + 2);
}

static int ats_unicode_font_output(uint32 address, uint32 value)
{
    return !address || cfp_write(address, value);
}

static int ats_unicode_font_copy(uint32 address, const uint8* bytes, uint32 length)
{
    if (!address || !length)
        return 1;
    void* output = ROMlib_carbon_guest_memory(address, length, 1);
    if (!output)
        return 0;
    memmove(output, bytes, length);
    return 1;
}

static int ats_unicode_font_features(enum ats_unicode_font_operation operation, const ATSUnicodeFontTable* table,
                                     const uint32* args, int32* status, uint32* copied_selectors)
{
    const uint8* header = ats_unicode_font_slice(table, 0, 12);
    const uint32 count = header ? ats_unicode_sfnt_short(header + 4) : 0;
    const uint8* features = ats_unicode_font_slice(table, 12, 12 * count);
    *status = paramErr;
    if (table->bytes && (!header || !features))
        return 1;
    if (operation == ats_unicode_count_types || operation == ats_unicode_get_types) {
        *status = noErr;
        if (operation == ats_unicode_count_types)
            return cfp_write(args[1], count);
        const uint32 copied = args[1] < count ? args[1] : count;
        if (args[2] && copied) {
            uint8* output = ROMlib_carbon_guest_memory(args[2], 2 * copied, 1);
            if (!output)
                return 0;
            for (uint32 i = 0; i < copied; ++i)
                memcpy(output + 2 * i, features + 12 * i, 2);
        }
        return ats_unicode_font_output(args[3], count);
    }
    if (!table->bytes && operation == ats_unicode_get_selectors) {
        *status = noErr;
        return ats_unicode_font_output(args[5], 0);
    }
    if (!table->bytes && operation == ats_unicode_count_selectors) {
        *status = noErr;
        return cfp_write(args[2], 0);
    }
    for (uint32 i = 0; i < count; ++i) {
        const uint8* feature = features + 12 * i;
        if (ats_unicode_sfnt_short(feature) != (uint16)args[1])
            continue;
        const uint32 selectors = ats_unicode_sfnt_short(feature + 2);
        if (operation == ats_unicode_count_selectors) {
            *status = noErr;
            return cfp_write(args[2], selectors);
        }
        if (operation == ats_unicode_get_selectors) {
            const uint32 copied = args[2] < selectors ? args[2] : selectors;
            if (args[6]) {
                uint8* exclusive = ROMlib_carbon_guest_memory(args[6], 1, 1);
                if (!exclusive)
                    return 0;
                *exclusive = (ats_unicode_sfnt_short(feature + 8) & 0x8000) != 0;
            }
            if (!ats_unicode_font_output(args[5], selectors))
                return 0;
            if (args[3] && copied) {
                const uint8* list = ats_unicode_font_slice(table, ats_unicode_sfnt_word(feature + 4), 4 * copied);
                uint8* output = ROMlib_carbon_guest_memory(args[3], 2 * copied, 1);
                if (!list)
                    return 1;
                if (!output)
                    return 0;
                for (uint32 j = 0; j < copied; ++j)
                    memcpy(output + 2 * j, list + 4 * j, 2);
            }
            *copied_selectors = copied;
            *status = noErr;
            return 1;
        }
        uint16 selector = args[2];
        if (selector == UINT16_MAX) {
            *status = noErr;
            return cfp_write(args[3], ats_unicode_sfnt_short(feature + 10));
        }
        if (!(ats_unicode_sfnt_short(feature + 8) & 0x8000))
            selector &= ~1;
        const uint8* names = ats_unicode_font_slice(table, ats_unicode_sfnt_word(feature + 4), 4 * selectors);
        if (!names)
            return 1;
        for (uint32 j = 0; j < selectors; ++j) {
            if (ats_unicode_sfnt_short(names + 4 * j) == selector) {
                *status = noErr;
                return cfp_write(args[3], ats_unicode_sfnt_short(names + 4 * j + 2));
            }
        }
        *status = -0x2261;
    }
    return 1;
}

static int ats_unicode_font_tracks(enum ats_unicode_font_operation operation, const ATSUnicodeFontTable* table,
                                   const uint32* args, int32* status)
{
    const uint8* slot = ats_unicode_font_slice(table, 6 + 2 * (uint16)args[1], 2);
    const uint32 offset = slot ? ats_unicode_sfnt_short(slot) : 0;
    const uint8* header = offset ? ats_unicode_font_slice(table, offset, 8) : NULL;
    const uint32 count = header ? ats_unicode_sfnt_short(header) : 0;
    *status = paramErr;
    if (operation == ats_unicode_count_tracks) {
        if ((!slot && table->bytes) || (offset && !header))
            return 1;
        *status = noErr;
        return cfp_write(args[2], count);
    }
    if (args[2] >= count)
        return 1;
    const uint8* track = ats_unicode_font_slice(table, offset + 8 + 8 * args[2], 8);
    if (!track)
        return 1;
    *status = noErr;
    return ats_unicode_font_output(args[3], ats_unicode_sfnt_word(track)) &&
           ats_unicode_font_output(args[4], ats_unicode_sfnt_short(track + 4));
}

static int ats_unicode_font_variations(enum ats_unicode_font_operation operation, const ATSUnicodeFontTable* table,
                                       const uint32* args, int32* status)
{
    const uint8* header = ats_unicode_font_slice(table, 0, 16);
    const uint32 axes = header ? ats_unicode_sfnt_short(header + 8) : 0;
    const uint32 instances = header ? ats_unicode_sfnt_short(header + 12) : 0;
    *status = paramErr;
    if (table->bytes && !header)
        return 1;
    if (operation == ats_unicode_count_axes || operation == ats_unicode_count_instances) {
        *status = noErr;
        return cfp_write(args[1], operation == ats_unicode_count_axes ? axes : instances);
    }
    if (!header)
        return 1;
    if (operation == ats_unicode_get_axis) {
        if (args[1] >= axes)
            return 1;
        const uint8* axis = ats_unicode_font_slice(table, 16 + 20 * args[1], 20);
        if (!axis)
            return 1;
        *status = noErr;
        return ats_unicode_font_output(args[2], ats_unicode_sfnt_word(axis)) &&
               ats_unicode_font_output(args[3], ats_unicode_sfnt_word(axis + 4)) &&
               ats_unicode_font_output(args[4], ats_unicode_sfnt_word(axis + 12)) &&
               ats_unicode_font_output(args[5], ats_unicode_sfnt_word(axis + 8));
    }
    if (operation == ats_unicode_axis_name) {
        for (uint32 i = 0; i < axes; ++i) {
            const uint8* axis = ats_unicode_font_slice(table, 16 + 20 * i, 20);
            if (!axis)
                return 1;
            if (ats_unicode_sfnt_word(axis) == args[1]) {
                *status = noErr;
                return cfp_write(args[2], (int16)ats_unicode_sfnt_short(axis + 18));
            }
        }
        *status = -0x2261;
        return 1;
    }
    const uint32 copied = args[2] < axes ? args[2] : axes;
    if (operation == ats_unicode_get_instance) {
        if (!ats_unicode_font_output(args[5], axes))
            return 0;
        if (args[3] && copied) {
            uint8* tags = ROMlib_carbon_guest_memory(args[3], 4 * copied, 1);
            if (!tags)
                return 0;
            for (uint32 i = 0; i < copied; ++i) {
                const uint8* axis = ats_unicode_font_slice(table, 16 + 20 * i, 20);
                if (!axis)
                    return 1;
                memcpy(tags + 4 * i, axis, 4);
            }
        }
    }
    if (args[1] >= instances)
        return 1;
    const uint64_t offset = ats_unicode_sfnt_short(header + 4) + (uint64_t)axes * ats_unicode_sfnt_short(header + 10) +
                            (uint64_t)args[1] * ats_unicode_sfnt_short(header + 14);
    const uint32 size = operation == ats_unicode_instance_name ? 2 : 4 + 4 * copied;
    const uint8* instance = ats_unicode_font_slice(table, offset, size);
    if (!instance)
        return 1;
    *status = noErr;
    if (operation == ats_unicode_instance_name)
        return cfp_write(args[2], (int16)ats_unicode_sfnt_short(instance));
    return ats_unicode_font_copy(args[4], instance + 4, 4 * copied);
}

static int ats_unicode_font_defaults(const ROMlib_carbon_reference* reference, const uint32* args, uint32 copied,
                                      bool carbon)
{
    if (!copied || !args[4])
        return 1;
    uint8* flags = ROMlib_carbon_guest_memory(args[4], copied, 1);
    if (!flags)
        return 0;
    memset(flags, 0, copied);
    if (!args[3])
        return 1;
    const uint32 default_table = carbon ? 0x44a8 : 0x3e34;
    uint32 defaults;
    const uint32 query[] = {args[0], 0};
    if (!cfp_private(reference, default_table, query, NELEM(query), &defaults))
        return 0;
    if ((int32)defaults <= 0)
        return 1;
    if (defaults > UINT32_MAX / 4)
        return 0;
    uint32 size = 4 * defaults, address;
    if (!cfp_private(reference, carbon ? 0x667c : 0x5ed8, &size, 1, &address))
        return 0;
    if (!address)
        return 1;
    const uint32 read[] = {args[0], address};
    int ok = cfp_private(reference, default_table, read, NELEM(read), NULL);
    const uint8* settings = ROMlib_carbon_guest_memory(address, size, 0);
    const uint8* selectors = ROMlib_carbon_guest_memory(args[3], 2 * copied, 0);
    if (ok && settings && selectors) {
        for (uint32 i = 0; i < defaults; ++i) {
            const uint8* feature = settings + 4 * i;
            if (ats_unicode_sfnt_short(feature) != (uint16)args[1])
                continue;
            for (uint32 j = 0; j < copied; ++j) {
                if (ats_unicode_sfnt_short(feature + 2) == ats_unicode_sfnt_short(selectors + 2 * j))
                    flags[j] = 1;
            }
        }
    }
    return cfp_private(reference, carbon ? 0x6734 : 0x5f90, &address, 1, NULL) && ok && settings && selectors;
}

static int ats_unicode_font_metadata_body(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                          enum ats_unicode_font_operation operation, bool carbon)
{
    ROMlib_carbon_reference length_query;
    if (!ROMlib_carbon_probe_reference("FontObjects", "FOGetFontTable", &length_query) ||
        length_query.code_offset != 0x5dc0)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    const uint32* args = call->words;
    uint32 outputs;
    switch (operation) {
    case ats_unicode_count_types:
    case ats_unicode_count_axes:
    case ats_unicode_count_instances:
        outputs = args[1];
        break;
    case ats_unicode_count_tracks:
    case ats_unicode_count_selectors:
    case ats_unicode_axis_name:
    case ats_unicode_instance_name:
        outputs = args[2];
        break;
    case ats_unicode_get_types:
        outputs = args[2] | args[3];
        break;
    case ats_unicode_get_selectors:
        outputs = args[3] | args[4] | args[5] | args[6];
        break;
    case ats_unicode_feature_name:
        outputs = args[3];
        break;
    case ats_unicode_get_instance:
        outputs = args[3] | args[4] | args[5];
        break;
    case ats_unicode_get_axis:
        outputs = args[2] | args[3] | args[4] | args[5];
        break;
    default:
        outputs = 1;
        break;
    }
    const int tracking = operation == ats_unicode_count_tracks || operation == ats_unicode_get_track;
    const int features = operation <= ats_unicode_feature_name;
    if (!outputs || (tracking && (uint16)args[1] > 1))
        return ats_unicode_result(call, paramErr);
    if (operation == ats_unicode_get_track &&
        (!ats_unicode_font_output(args[3], 0) || !ats_unicode_font_output(args[4], 0)))
        return 0;
    if (carbon && (operation == ats_unicode_count_types || operation == ats_unicode_count_axes ||
                   operation == ats_unicode_count_instances || operation == ats_unicode_count_selectors ||
                   operation == ats_unicode_count_tracks) && !cfp_write(outputs, 0))
        return 0;
    uint32 font;
    if (!cfp_private(reference, carbon ? 0x305d8 : 0x19f68, args, 1, &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    _Alignas(4) uint32 length = 0;
    const uint32 tag = features ? T('f', 'e', 'a', 't') : tracking ? T('t', 'r', 'a', 'k') : T('f', 'v', 'a', 'r');
    const uint32 read_size[] = {font, tag, 0, 0, 0, US_TO_SYN68K(&length)};
    uint32 size_status, address = 0, copied_selectors = 0;
    int ok = ROMlib_carbon_invoke_callback(length_query.function, read_size, NELEM(read_size), &size_status);
    if (ok) {
        const uint32 find[] = {font, tag};
        ok = cfp_private(reference, carbon ? 0x30638 : 0x1a0b8, find, NELEM(find), &address);
    }
    int32 status = paramErr;
    if (ok && (!address || (!size_status && CL(length)))) {
        const ATSUnicodeFontTable table = {address ? ROMlib_carbon_try_guest_memory(address, CL(length), 0) : NULL,
                                           CL(length)};
        if (!address || table.bytes) {
            if (features)
                ok = ats_unicode_font_features(operation, &table, args, &status, &copied_selectors);
            else if (tracking)
                ok = ats_unicode_font_tracks(operation, &table, args, &status);
            else
                ok = ats_unicode_font_variations(operation, &table, args, &status);
        }
    }
    if (address) {
        const uint32 release[] = {font, address};
        ok = cfp_private(reference, carbon ? 0x30650 : 0x1a0d0, release, NELEM(release), NULL) && ok;
    }
    if (!cfp_private(reference, carbon ? 0x30608 : 0x19f80, &font, 1, NULL) || !ok)
        return 0;
    if (status == noErr && operation == ats_unicode_get_selectors &&
        !ats_unicode_font_defaults(reference, args, copied_selectors, carbon))
        return 0;
    return ats_unicode_result(call, status);
}

static int ats_unicode_font_metadata(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                     enum ats_unicode_font_operation operation)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    return disposition == 1 ? ats_unicode_font_metadata_body(call, &reference, operation, false) : disposition == 2;
}

#define ATS_UNICODE_FONT_ENTRY(name, entry, operation)                   \
    static int carbon_ats_unicode_##name(ROMlib_carbon_ppc_frame* call)  \
    {                                                                    \
        return ats_unicode_font_metadata(call, #name, entry, operation); \
    }
ATS_UNICODE_FONT_ENTRY(ATSUCountFontFeatureTypes, 0x4624, ats_unicode_count_types)
ATS_UNICODE_FONT_ENTRY(ATSUGetFontFeatureTypes, 0x46cc, ats_unicode_get_types)
ATS_UNICODE_FONT_ENTRY(ATSUCountFontFeatureSelectors, 0x47f4, ats_unicode_count_selectors)
ATS_UNICODE_FONT_ENTRY(ATSUGetFontFeatureNameCode, 0x4b60, ats_unicode_feature_name)
ATS_UNICODE_FONT_ENTRY(ATSUCountFontTracking, 0x4cd0, ats_unicode_count_tracks)
ATS_UNICODE_FONT_ENTRY(ATSUGetIndFontTracking, 0x4dc4, ats_unicode_get_track)
ATS_UNICODE_FONT_ENTRY(ATSUCountFontVariations, 0x4f18, ats_unicode_count_axes)
ATS_UNICODE_FONT_ENTRY(ATSUGetIndFontVariation, 0x4fc0, ats_unicode_get_axis)
ATS_UNICODE_FONT_ENTRY(ATSUGetFontVariationNameCode, 0x5104, ats_unicode_axis_name)
ATS_UNICODE_FONT_ENTRY(ATSUCountFontInstances, 0x51f8, ats_unicode_count_instances)
ATS_UNICODE_FONT_ENTRY(ATSUGetFontInstance, 0x52a0, ats_unicode_get_instance)
ATS_UNICODE_FONT_ENTRY(ATSUGetFontInstanceNameCode, 0x542c, ats_unicode_instance_name)
#undef ATS_UNICODE_FONT_ENTRY

static int carbon_ats_unicode_ATSUGetFontFeatureSelectors(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_font_metadata(call, "ATSUGetFontFeatureSelectors", 0x48d8, ats_unicode_get_selectors);
}

static int carbon_ats_unicode_ATSUFONDtoFontID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUFONDtoFontID", 0x4494, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[2];
    if (!output || !cfp_write(output, 0))
        return ats_unicode_result(call, paramErr);
    uint16 style = 0;
    const uint32 find[] = {(int16)call->words[0], (uint8)call->words[1], output, US_TO_SYN68K(&style)};
    uint32 status, font;
    if (!cfp_private(&reference, 0x1a028, find, NELEM(find), &status) || !cfp_get(output, &font))
        return 0;
    if (status || !font)
        return ats_unicode_result(call, -0x225c);
    return ats_unicode_result(call, (int16)CW(style) == (uint8)call->words[1] ? noErr : -0x225b);
}

static int carbon_ats_unicode_ATSUFontIDtoFOND(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUFontIDtoFOND", 0x4528, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[1])
        return ats_unicode_result(call, paramErr);
    if (!call->words[0])
        return ats_unicode_result(call, -0x225c);
    uint8* output = call->words[2] ? ROMlib_carbon_guest_memory(call->words[2], 1, 1) : NULL;
    if (call->words[2] && !output)
        return 0;
    uint32 font;
    if (!cfp_private(&reference, 0x19f68, call->words, 1, &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    uint16 style = 0;
    const uint32 find[] = {font, call->words[1], US_TO_SYN68K(&style)};
    uint32 status;
    const int ok = cfp_private(&reference, 0x1a040, find, NELEM(find), &status);
    if (ok && !status && output)
        *output = CW(style);
    return cfp_private(&reference, 0x19f80, &font, 1, NULL) && ok && ats_unicode_result(call, status ? -0x225b : noErr);
}

static int carbon_ats_unicode_ATSUCountFontNames(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCountFontNames", 0x550c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!call->words[1])
        return ats_unicode_result(call, paramErr);
    uint32 font, count;
    if (!cfp_private(&reference, 0x19f68, call->words, 1, &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    const int ok = cfp_private(&reference, 0x1a058, &font, 1, &count) && cfp_write(call->words[1], count);
    return cfp_private(&reference, 0x19f80, &font, 1, NULL) && ok && ats_unicode_result(call, noErr);
}

static int ats_unicode_copy_font_name(const ROMlib_carbon_reference* reference, uint32 font, uint32 ordinal,
                                      uint32 length, uint32 capacity, uint32 output, uint32* status, bool carbon)
{
    *status = noErr;
    if (!capacity)
        return 1;
    uint32 target = output;
    const int truncate = length > capacity;
    if (truncate && !cfp_private(reference, carbon ? 0x667c : 0x5ed8, &length, 1, &target))
        return 0;
    if (!target) {
        *status = memFullErr;
        return 1;
    }
    const uint32 get[] = {font, ordinal, 0, 0, 0, 0, target};
    int ok = cfp_private(reference, carbon ? 0x307b8 : 0x1a070, get, NELEM(get), NULL);
    if (truncate) {
        if (ok) {
            const uint8* bytes = ROMlib_carbon_guest_memory(target, capacity, 0);
            ok = bytes && ats_unicode_font_copy(output, bytes, capacity);
        }
        ok = cfp_private(reference, carbon ? 0x6734 : 0x5f90, &target, 1, NULL) && ok;
    }
    return ok;
}

static int ats_unicode_font_name_body(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* reference,
                                     bool find, bool carbon)
{
    uint32 extra;
    if (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &extra))
        return 0;
    const uint32* args = call->words;
    const uint32 capacity = args[find ? 5 : 2], output = args[find ? 6 : 3];
    const uint32 out_length = args[find ? 7 : 4];
    const uint32 metadata = find ? extra : args[5] | args[6] | args[7] | extra;
    if ((output && !capacity) || !(output | out_length | metadata))
        return ats_unicode_result(call, paramErr);
    uint32 font;
    if (!cfp_private(reference, carbon ? 0x305d8 : 0x19f68, args, 1, &font))
        return 0;
    if (!font)
        return ats_unicode_result(call, -0x225c);
    uint32 ordinal = args[1] + 1, length;
    int ok;
    if (find) {
        const uint32 search[] = {font, args[1], args[2], args[3], args[4], 0, US_TO_SYN68K(&ordinal)};
        ok = cfp_private(reference, carbon ? 0x307d0 : 0x1a088, search, NELEM(search), &length);
        ordinal = CL(ordinal);
    }
    else {
        const uint32 query[] = {font, ordinal, args[5], args[6], args[7], extra, 0};
        ok = cfp_private(reference, carbon ? 0x307b8 : 0x1a070, query, NELEM(query), &length);
    }
    uint32 status = find ? -0x2261 : paramErr;
    if (ok && (carbon || find || length))
        ok = ats_unicode_font_output(out_length, length);
    if (ok && length) {
        status = noErr;
        if (find)
            ok = ats_unicode_font_output(extra, ordinal - 1);
        if (ok && output)
            ok = ats_unicode_copy_font_name(reference, font, ordinal, length, capacity, output, &status, carbon);
    }
    return cfp_private(reference, carbon ? 0x30608 : 0x19f80, &font, 1, NULL) && ok && ats_unicode_result(call, status);
}

static int ats_unicode_get_font_name(ROMlib_carbon_ppc_frame* call, int find)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(find ? "ATSUFindFontName" : "ATSUGetIndFontName",
                                                            find ? 0x56bc : 0x5594, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return ats_unicode_font_name_body(call, &reference, find, false);
}

static int carbon_ats_unicode_ATSUGetIndFontName(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_get_font_name(call, 0);
}

static int carbon_ats_unicode_ATSUFindFontName(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_get_font_name(call, 1);
}

static int ats_unicode_can_match_font(const ROMlib_carbon_reference* reference, uint32 font, int* match)
{
    uint32 format, last_format, skip_address;
    *match = 0;
    const uint32 toc = US_TO_SYN68K(reference->toc);
    if (!cfp_private(reference, 0x19ff8, &font, 1, &format) || !cfp_get(toc + 0x5a0, &last_format) ||
        !cfp_get(toc - 0xe0, &skip_address))
        return 0;
    uint8* skip = ROMlib_carbon_guest_memory(skip_address, 1, 1);
    if (!skip)
        return 0;
    if (format != last_format) {
        if (format == 0xa56b6264 || format == 0xa56c7374)
            return 1;
        uint32 scaler, status;
        const uint32 query[] = {format, US_TO_SYN68K(&scaler)};
        if (!cfp_private(reference, 0x1a010, query, NELEM(query), &status) || !cfp_write(toc + 0x5a0, format))
            return 0;
        *skip = status != noErr;
    }
    *match = !*skip;
    return 1;
}

static int carbon_ats_unicode_ATSUFindFontFromName(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUFindFontFromName", 0x57dc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[6] || !cfp_write(args[6], 0))
        return ats_unicode_result(call, paramErr);
    for (uint32 i = 1; i; ++i) {
        uint32 font;
        if (!cfp_private(&reference, 0x19fc8, &i, 1, &font))
            return 0;
        if (!font)
            break;
        int eligible;
        int ok = ats_unicode_can_match_font(&reference, font, &eligible);
        uint32 found = 0;
        if (ok && eligible) {
            uint32 match;
            const uint32 search[] = {font, args[2], args[3], args[4], args[5], args[1], args[0]};
            ok = cfp_private(&reference, 0x1a0a0, search, NELEM(search), &match);
            if (ok && match)
                ok = cfp_private(&reference, 0x19fe0, &font, 1, &found);
        }
        if (!cfp_private(&reference, 0x19f80, &font, 1, NULL) || !ok)
            return 0;
        if (found)
            return cfp_write(args[6], found) && ats_unicode_result(call, noErr);
    }
    return ats_unicode_result(call, -0x225c);
}

static int ats_unicode_layout_range(uint32 layout, uint32* position, uint32* count, int32* status)
{
    uint32 start, length;
    if (!cfp_get(layout + 0x12, &start) || !cfp_get(layout + 0x16, &length))
        return 0;
    if (*position == UINT32_MAX) {
        *position = start;
        if (!count && start == UINT32_MAX)
            *position = length - 1;
    }
    if (count && *count == UINT32_MAX)
        *count = length - *position;
    const uint32_t span = count ? *count : 0;
    *status =
        (*position < start || (uint64_t)*position + span > (uint64_t)start + length || span > length) ? -0x2258 : noErr;
    return 1;
}

static void ats_unicode_layout_origin(uint32* x, uint32* y)
{
    if (*x != UINT32_MAX && *y != UINT32_MAX)
        return;
    Point pen = {0};
    GetPen(&pen);
    if (*x == UINT32_MAX)
        *x = (uint32)CW(pen.h) << 16;
    if (*y == UINT32_MAX)
        *y = (uint32)CW(pen.v) << 16;
}

static int ats_unicode_valid_highlight_region(uint32 handle)
{
    uint32 region;
    uint16 top, left, bottom, right;
    return handle && cfp_get(handle, &region) && region && region <= UINT32_MAX - 10 &&
           ats_unicode_read_short(region + 2, &top) && ats_unicode_read_short(region + 4, &left) &&
           ats_unicode_read_short(region + 6, &bottom) && ats_unicode_read_short(region + 8, &right) &&
           (int16)top <= (int16)bottom && (int16)left <= (int16)right;
}

static int ats_unicode_layout_operation(const char* name, uint32 entry, uint32 worker, unsigned count,
                                        unsigned position, unsigned length, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 args[8];
    memcpy(args, call->words, sizeof(args));
    const uint32 layout = args[0];
    int32 status;
    if (entry == 0x15c && (status = ats_unicode_style_status(args[1])))
        return ats_unicode_result(call, status);
    if ((entry == 0x1e3c && !ats_unicode_valid_highlight_region(args[5])) || (entry == 0x1f80 && !args[3]))
        return ats_unicode_result(call, paramErr);

    if (!ats_unicode_lock_layout(&reference, layout, true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);

    int ok = !position || ats_unicode_layout_range(layout, &args[position], length ? &args[length] : NULL, &status);
    if (ok && !status) {
        switch (entry) {
        case 0x1854:
            status = ats_unicode_style_status(args[3]);
            break;
        case 0x196c:
        case 0x1b50:
            ats_unicode_layout_origin(&args[3], &args[4]);
            break;
        case 0x1c54:
        case 0x1d48:
        case 0x1e3c:
            ats_unicode_layout_origin(&args[1], &args[2]);
            break;
        case 0x1f80: {
            uint32 offset;
            ok = cfp_get(args[3], &offset) && ats_unicode_layout_range(layout, &offset, &(uint32){0}, &status);
            if (!ok)
                break;
            if (!status) {
                ok = cfp_write(args[3], offset);
                ats_unicode_layout_origin(&args[1], &args[2]);
            }
            break;
        }
        case 0x207c:
            args[2] = (uint8)args[2];
            break;
        case 0x2160:
        case 0x2238:
            args[4] = args[3];
            args[3] = (uint16)args[2];
            args[2] = args[1];
            args[1] = entry == 0x2238;
            count = 5;
            break;
        case 0x2310:
        case 0x2430: {
            static const uint32 right[] = {0x1166c, 0x11cc4, 0x126ac};
            static const uint32 left[] = {0x11388, 0x11948, 0x12038};
            const uint16 step = args[2];
            worker = step < NELEM(left) ? (entry == 0x2310 ? right[step] : left[step]) : 0;
            args[2] = args[3];
            count = 3;
            break;
        }
        case 0x2550:
            args[3] = (uint8)args[3];
            break;
        case 0x262c:
            args[2] = args[1];
            args[3] = 0;
            count = 4;
            break;
        }
        if (ok && !status && worker) {
            uint32 result;
            ok = cfp_private(&reference, worker, args, count, &result);
            if (ok)
                status = result;
        }
    }
    return ats_unicode_unlock_layout(&reference, layout) && ok && ats_unicode_result(call, status);
}

#define ATS_UNICODE_LAYOUT_ENTRY(name, entry, worker, count, position, length)                    \
    static int carbon_ats_unicode_##name(ROMlib_carbon_ppc_frame* call)                           \
    {                                                                                             \
        return ats_unicode_layout_operation(#name, entry, worker, count, position, length, call); \
    }
ATS_UNICODE_LAYOUT_ENTRY(ATSUIdle, 0xbf0, 0xe58c, 1, 0, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUSetRunStyle, 0x15c, 0xeb94, 4, 2, 3)
ATS_UNICODE_LAYOUT_ENTRY(ATSUGetRunStyle, 0x1778, 0xecdc, 5, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUGetContinuousAttributes, 0x1854, 0xedbc, 4, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUDrawText, 0x196c, 0x12e04, 5, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUMeasureText, 0x1a60, 0x13960, 7, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUMeasureTextImage, 0x1b50, 0x12fd8, 6, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUHighlightText, 0x1c54, 0x143fc, 5, 3, 4)
ATS_UNICODE_LAYOUT_ENTRY(ATSUUnhighlightText, 0x1d48, 0x144f0, 5, 3, 4)
ATS_UNICODE_LAYOUT_ENTRY(ATSUGetTextHighlight, 0x1e3c, 0x13b94, 6, 3, 4)
ATS_UNICODE_LAYOUT_ENTRY(ATSUPositionToOffset, 0x1f80, 0x14544, 6, 0, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUOffsetToPosition, 0x207c, 0x1474c, 6, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUNextCursorPosition, 0x2160, 0x112e4, 4, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUPreviousCursorPosition, 0x2238, 0x112e4, 4, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSURightwardCursorPosition, 0x2310, 0x0, 4, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSULeftwardCursorPosition, 0x2430, 0x0, 4, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUBreakLine, 0x2550, 0x15a10, 5, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUSetSoftLineBreak, 0x262c, 0x15630, 2, 1, 0)
ATS_UNICODE_LAYOUT_ENTRY(ATSUGetSoftLineBreaks, 0x2700, 0x164e4, 6, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUClearSoftLineBreaks, 0x27e8, 0x16600, 3, 1, 2)
ATS_UNICODE_LAYOUT_ENTRY(ATSUMatchFontsToText, 0x28c0, 0x14ec0, 6, 1, 2)
#undef ATS_UNICODE_LAYOUT_ENTRY

static int ats_unicode_style_settings(uint32 style, bool variation, bool carbon, uint32* count,
                                      const uint8** records)
{
    uint32 raw_count = 0, raw_address = 0;
    const uint32 query[] = {style, US_TO_SYN68K(&raw_count), US_TO_SYN68K(&raw_address)};
    const uint32 slot = (variation ? 0x90 : 0x98) + (carbon ? 4 : 0);
    if (!ats_unicode_virtual(style, slot, query, NELEM(query), NULL))
        return 0;
    *count = CL(raw_count);
    const uint32 stride = variation ? 8 : 4;
    if (*count > UINT32_MAX / stride)
        return 0;
    *records = *count ? ROMlib_carbon_guest_memory(CL(raw_address), *count * stride, 0) : NULL;
    return !*count || *records;
}

static int ats_unicode_get_style_settings(ROMlib_carbon_ppc_frame* call, bool variation, bool all, bool carbon)
{
    const uint32* args = call->words;
    if (variation && !all && !args[2])
        return ats_unicode_result(call, paramErr);
    uint32 count;
    const uint8* bytes;
    if (!ats_unicode_style_settings(args[0], variation, carbon, &count, &bytes))
        return 0;
    if (!all && variation) {
        for (uint32 i = 0; i < count; ++i) {
            if (ats_unicode_sfnt_word(bytes + i * 8) == args[1])
                return cfp_write(args[2], ats_unicode_sfnt_word(bytes + i * 8 + 4)) && ats_unicode_result(call, noErr);
        }
        return cfp_write(args[2], 0) && ats_unicode_result(call, -0x2261);
    }
    const uint32 width = variation ? 4 : 2, stride = 2 * width;
    if (!all) {
        if (args[1] >= count)
            return ats_unicode_result(call, paramErr);
        const uint8* pair = bytes + args[1] * stride;
        return ats_unicode_font_copy(args[2], pair, width) && ats_unicode_font_copy(args[3], pair + width, width) &&
               ats_unicode_result(call, noErr);
    }
    if (!ats_unicode_font_output(args[4], count))
        return 0;
    const uint32 copied = args[1] < count ? args[1] : count;
    if (copied) {
        uint8* first = args[2] ? ROMlib_carbon_guest_memory(args[2], copied * width, 1) : NULL;
        uint8* second = args[3] ? ROMlib_carbon_guest_memory(args[3], copied * width, 1) : NULL;
        if ((args[2] && !first) || (args[3] && !second))
            return 0;
        for (uint32 i = 0; i < copied; ++i) {
            const uint8* pair = bytes + i * stride;
            if (first)
                memmove(first + i * width, pair, width);
            if (second)
                memmove(second + i * width, pair + width, width);
        }
    }
    return ats_unicode_result(call, noErr);
}

static int ats_unicode_read_style_settings(const char* name, uint32 entry, bool variation, bool all,
                                           ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (variation && !all && !call->words[2])
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_style_status(call->words[0]);
    return status ? ats_unicode_result(call, status) : ats_unicode_get_style_settings(call, variation, all, false);
}

static int carbon_ats_unicode_ATSUGetFontFeature(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_read_style_settings("ATSUGetFontFeature", 0x3690, false, false, call);
}

static int carbon_ats_unicode_ATSUGetAllFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_read_style_settings("ATSUGetAllFontFeatures", 0x3718, false, true, call);
}

static int carbon_ats_unicode_ATSUGetFontVariationValue(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_read_style_settings("ATSUGetFontVariationValue", 0x38d8, true, false, call);
}

static int carbon_ats_unicode_ATSUGetAllFontVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_read_style_settings("ATSUGetAllFontVariations", 0x3968, true, true, call);
}

static int ats_unicode_set_style_settings(const char* name, uint32 entry, bool variation, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 count = args[1], width = variation ? 4 : 2;
    if (!args[2] || !args[3])
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_style_status(args[0]);
    if (status)
        return ats_unicode_result(call, status);
    if (!count)
        return ats_unicode_result(call, noErr);
    if (count > UINT32_MAX / width || (!variation && count > UINT16_MAX))
        return ats_unicode_result(call, paramErr);
    const uint8* first = ROMlib_carbon_guest_memory(args[2], count * width, 0);
    const uint8* second = ROMlib_carbon_guest_memory(args[3], count * width, 0);
    if (!first || !second)
        return 0;
    uint32 result = noErr;
    for (uint32 i = 0; i < count; ++i) {
        if (variation) {
            uint32 pair[2];
            memcpy(&pair[0], first + i * width, width);
            memcpy(&pair[1], second + i * width, width);
            const uint32 set[] = {args[0], US_TO_SYN68K(pair)};
            if (!cfp_private(&reference, 0xc0a8, set, NELEM(set), &result))
                return 0;
            if (result)
                break;
        }
        else {
            const uint32 set[] = {args[0], ats_unicode_sfnt_short(first + i * width),
                                  ats_unicode_sfnt_short(second + i * width)};
            if (!cfp_private(&reference, 0xbc80, set, NELEM(set), &result))
                return 0;
        }
    }
    return (!variation || ats_unicode_bump_style(&reference, args[0])) && ats_unicode_result(call, result);
}

static int carbon_ats_unicode_ATSUSetFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_set_style_settings("ATSUSetFontFeatures", 0x35e8, false, call);
}

static int carbon_ats_unicode_ATSUSetVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_set_style_settings("ATSUSetVariations", 0x3830, true, call);
}

static int ats_unicode_remove_style_setting(const ROMlib_carbon_reference* reference, uint32 style, uint32 key,
                                            bool variation)
{
    const uint32 field = variation ? 0xa4 : 0x9c, stride = variation ? 8 : 4;
    uint32 count, address;
    if (!cfp_get(style + field, &count) || count > UINT32_MAX / stride)
        return 0;
    if (!count)
        return 1;
    if (!cfp_get(style + field + 4, &address))
        return 0;
    uint8* bytes = ROMlib_carbon_guest_memory(address, count * stride, 1);
    if (!bytes)
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        uint8* record = bytes + stride * i;
        if (ats_unicode_sfnt_word(record) != key)
            continue;
        if (count == 1) {
            const uint32 clear[] = {style, 0, 0};
            return ats_unicode_virtual(style, variation ? 0x40 : 0x48, clear, NELEM(clear), NULL);
        }
        memmove(record, record + stride, (count - i - 1) * stride);
        return cfp_write(style + field, count - 1) && cfp_private(reference, 0x1a220, &style, 1, NULL);
    }
    return 1;
}

static int ats_unicode_clear_style_settings(const char* name, uint32 entry, bool variation,
                                            ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 style = args[0], count = args[1], width = variation ? 4 : 2;
    int32 status = ats_unicode_style_status(style);
    if (status)
        return ats_unicode_result(call, status);
    if (count == UINT32_MAX) {
        const uint32 clear[] = {style, 0, 0};
        if (!ats_unicode_virtual(style, variation ? 0x40 : 0x48, clear, NELEM(clear), NULL))
            return 0;
    }
    else if (!variation && (!args[2] || !args[3] || count > UINT16_MAX))
        status = paramErr;
    else if (count && args[2]) {
        if (count > UINT32_MAX / width)
            return ats_unicode_result(call, paramErr);
        const uint8* keys = ROMlib_carbon_guest_memory(args[2], count * width, 0);
        const uint8* selectors = !variation ? ROMlib_carbon_guest_memory(args[3], count * width, 0) : NULL;
        if (!keys || (!variation && !selectors))
            return 0;
        for (uint32 i = 0; i < count; ++i) {
            const uint32 key = variation ? ats_unicode_sfnt_word(keys + i * width)
                                         : ((uint32)ats_unicode_sfnt_short(keys + i * width) << 16) |
                                               ats_unicode_sfnt_short(selectors + i * width);
            if (!ats_unicode_remove_style_setting(&reference, style, key, variation))
                return 0;
        }
    }
    return ats_unicode_bump_style(&reference, style) && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUClearFontFeatures(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_clear_style_settings("ATSUClearFontFeatures", 0x37a8, false, call);
}

static int carbon_ats_unicode_ATSUClearFontVariations(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_clear_style_settings("ATSUClearFontVariations", 0x39f8, true, call);
}

static int ats_unicode_style_handle(const char* name, uint32 entry, bool copy, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 style = call->words[0], address = call->words[1];
    uint32 data_address;
    if (!address || !cfp_get(address, &data_address) || !data_address)
        return ats_unicode_result(call, paramErr);
    const int32 style_error = ats_unicode_style_status(style);
    if (style_error)
        return ats_unicode_result(call, style_error);

    Handle handle = (Handle)SYN68K_TO_US(address);
    if (copy) {
        uint32 required;
        if (!cfp_private(&reference, 0xaefc, &style, 1, &required))
            return 0;
        if (required < 16 || required > INT32_MAX)
            return ats_unicode_result(call, memFullErr);
        SetHandleSize(handle, required);
        const OSErr error = MemError();
        if (error)
            return ats_unicode_result(call, error);
    }
    const Size size = GetHandleSize(handle);
    if (size < 16)
        return ats_unicode_result(call, -0x2260);
    const SignedByte state = HGetState(handle);
    HLock(handle);
    const OSErr lock_error = MemError();
    if (lock_error)
        return ats_unicode_result(call, lock_error);

    uint32 status = noErr, required;
    int ok = cfp_get(address, &data_address);
    const uint8* bytes = ok ? ROMlib_carbon_guest_memory(data_address, size, copy) : NULL;
    ok = bytes != NULL;
    if (ok) {
        if (!copy && !ROMlib_carbon_atsu_style_archive_extent(bytes, size, &required))
            status = -0x2260;
        else {
            uint32 cursor = CL(data_address);
            const uint32 transfer[] = {style, US_TO_SYN68K(&cursor)};
            ok = cfp_private(&reference, copy ? 0xb0fc : 0xc29c, transfer, NELEM(transfer), &status);
        }
    }
    HSetState(handle, state);
    return ok && ats_unicode_result(call, status);
}

static int carbon_ats_unicode_ATSUCopyToHandle(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_style_handle("ATSUCopyToHandle", 0x3a78, true, call);
}

static int carbon_ats_unicode_ATSUPasteFromHandle(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_style_handle("ATSUPasteFromHandle", 0x3b5c, false, call);
}

static int carbon_ats_unicode_ATSUCalculateBaselineDeltas(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUCalculateBaselineDeltas", 0x32a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    if (!args[2] || args[1] >= 32)
        return ats_unicode_result(call, paramErr);
    const int32 status = ats_unicode_style_status(args[0]);
    if (status)
        return ats_unicode_result(call, status);
    uint32 attributes, result;
    if (!ats_unicode_virtual(args[0], 0xfc, args, 1, &attributes))
        return 0;
    const uint32 query[] = {attributes, args[1], args[2]};
    return cfp_private(&reference, 0x19f50, query, NELEM(query), &result) &&
           ats_unicode_result(call, result ? -0x2261 : noErr);
}

static int carbon_ats_unicode_ATSUGetGlyphBounds(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUGetGlyphBounds", 0x3a8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint16 edge = args[5];
    if (edge > 2)
        return ats_unicode_result(call, paramErr);
    uint32 actual_count;
    if (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &actual_count))
        return 0;
    int32 status;
    if (!ats_unicode_lock_layout(&reference, args[0], true, &status))
        return 0;
    if (status)
        return ats_unicode_result(call, status);
    uint32 bounds[] = {args[0], args[3], args[4], args[1], args[2], edge, args[6], args[7], actual_count};
    int ok = ats_unicode_layout_range(args[0], &bounds[1], &bounds[2], &status);
    if (ok && !status) {
        uint32 result;
        ok = cfp_private(&reference, 0x13228, bounds, NELEM(bounds), &result);
        if (ok)
            status = result;
    }
    return ats_unicode_unlock_layout(&reference, args[0]) && ok && ats_unicode_result(call, status);
}

static int ats_unicode_merge_style(const char* name, uint32 entry, bool underwrite, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], target = call->words[1];
    const int32 source_error = ats_unicode_style_status(source);
    const int32 target_error = source_error ? source_error : ats_unicode_style_status(target);
    if (target_error)
        return ats_unicode_result(call, target_error);

    uint32 features, variations, collection, flags;
    Byte controls;
    if (!cfp_get(source + 0x9c, &features) || !cfp_get(source + 0xa4, &variations) ||
        !cfp_get(source + 0xb6, &collection) || !cfp_get(source + 0xbc, &flags) ||
        !toolbox_utils_read_byte(source + 0xba, &controls))
        return 0;
    if (!(features | variations | collection | flags | controls))
        return ats_unicode_result(call, noErr);
    if (!underwrite) {
        const uint32 merge[] = {target, source};
        return cfp_private(&reference, 0xc664, merge, NELEM(merge), NULL) && ats_unicode_result(call, noErr);
    }

    _Alignas(16) Byte temporary[0xc8] = {0};
    const uint32 merged = US_TO_SYN68K(temporary);
    const uint32 copy[] = {merged, source};
    if (!cfp_private(&reference, 0x8198, copy, NELEM(copy), NULL))
        return 0;
    const uint32 preserve[] = {merged, target};
    const uint32 assign[] = {target, merged};
    const int ok = cfp_private(&reference, 0xc664, preserve, NELEM(preserve), NULL) &&
                   cfp_private(&reference, 0x8438, assign, NELEM(assign), NULL) &&
                   ats_unicode_bump_style(&reference, target);
    return cfp_private(&reference, 0x8270, &merged, 1, NULL) && ok && ats_unicode_result(call, noErr);
}

static int carbon_ats_unicode_ATSUOverwriteAttributes(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_merge_style("ATSUOverwriteAttributes", 0x2fe8, false, call);
}

static int carbon_ats_unicode_ATSUUnderwriteAttributes(ROMlib_carbon_ppc_frame* call)
{
    return ats_unicode_merge_style("ATSUUnderwriteAttributes", 0x30a0, true, call);
}

static int carbon_ats_unicode_ATSUSetFontFallbacks(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = ats_unicode_companion_reference("ATSUSetFontFallbacks", 0x3ff0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 count = call->words[0];
    const uint32 source = call->words[1], toc = US_TO_SYN68K(reference.toc);
    uint16 method = call->words[2];
    if (method > 3 || (count && !source) || count > INT32_MAX / 4)
        return ats_unicode_result(call, paramErr);
    if (!count && method >= 2)
        method -= 2;
    if (method < 2)
        count = 0;

    const uint8* fonts = count ? ROMlib_carbon_guest_memory(source, count * 4, 0) : NULL;
    if (count && !fonts)
        return 0;
    for (uint32 i = 0; i < count; ++i) {
        const uint32 id = ats_unicode_sfnt_word(fonts + 4 * i);
        uint32 font;
        if (!cfp_private(&reference, 0x19f68, &id, 1, &font))
            return 0;
        if (!font)
            return ats_unicode_result(call, paramErr);
        if (!cfp_private(&reference, 0x19f80, &font, 1, NULL))
            return 0;
    }

    uint32 previous, method_address;
    if (!cfp_get(toc + 0x58c, &previous) || !cfp_get(toc - 0xc8, &method_address) ||
        !ROMlib_carbon_guest_memory(method_address, 2, 1))
        return 0;
    uint32 replacement = 0;
    if (count) {
        const uint32 allocate[] = {count * 4, 0};
        if (!cfp_private(&reference, 0x5e10, allocate, NELEM(allocate), &replacement))
            return 0;
        if (!replacement)
            return ats_unicode_result(call, memFullErr);
        if (!ats_unicode_font_copy(replacement, fonts, count * 4)) {
            cfp_private(&reference, 0x59bc, &replacement, 1, NULL);
            return 0;
        }
    }
    if (!cfp_private(&reference, 0x18d3c, NULL, 0, NULL)) {
        if (replacement)
            cfp_private(&reference, 0x59bc, &replacement, 1, NULL);
        return 0;
    }
    if (!cfp_write(toc + 0x58c, replacement) || !cfp_write(toc + 0x588, count) ||
        !toolbox_utils_write_half(method_address, method))
        return 0;
    return (!previous || cfp_private(&reference, 0x59bc, &previous, 1, NULL)) && ats_unicode_result(call, noErr);
}

#endif
