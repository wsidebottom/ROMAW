/*+===================================================================
  File:      layout_core_companion.h

  Summary:   Classic LayoutCore layout passes and record ownership.

  Classes:   None.

  Functions: Private LayoutCore PowerPC frame handlers.

  Origin:    Classic and Carbon LayoutCore fragments and the ATSSupport allocator.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LAYOUT_CORE_COMPANION_H
#define ROMAW_CARBON_LAYOUT_CORE_COMPANION_H

static int layout_core_reference(const char* name, uint32 offset, bool carbon, ROMlib_carbon_ppc_frame* call,
                                 ROMlib_carbon_reference* ref)
{
    const char* library = carbon ? "LayoutCore.CL" : "LayoutCore";
    if (!ROMlib_carbon_load_reference(library, name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == (carbon ? 0x109d8 : 0xf978) && ref->toc &&
        ref->toc_offset == (carbon ? 0x10c : 0xfc) && ref->toc_size == (carbon ? 0x978 : 0x94c))
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int layout_core_result(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static int layout_core_LLCHitTest(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference("LLCHitTest", carbon ? 0x30f4 : 0x3110, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 x, y, flags = 0;
    if (!call->words[0] || !call->words[1] || !cfp_get(call->words[1], &x) || !cfp_get(call->words[1] + 4, &y) ||
        (y && !cfp_get(call->words[0] + 0x2c, &flags)))
        return 0;
    _Alignas(8) Point rounded;
    rounded.h = CW(((int32)(x + 0x8000) >> 16) + 1);
    rounded.v = CW((int32)(y + 0x8000) >> 16);
    const uint32 arguments[] = {call->words[0], US_TO_SYN68K(&rounded), call->words[2]};
    return cfp_private(&ref, y && (flags & 0x08000000) ? (carbon ? 0x256c : 0x25a8) : (carbon ? 0x22f4 : 0x2334),
                       arguments, NELEM(arguments), NULL) &&
           layout_core_result(call, 0);
}

static int layout_core_LLCDisposeLayout(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference("LLCDisposeLayout", carbon ? 0x104f8 : 0xf4b0, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 layout, positions, glyphs;
    const uint32 slot = call->words[0];
    if (!slot || !cfp_get(slot, &layout))
        return 0;
    if (!layout)
        return 1;
    if (!cfp_get(layout, &positions) || !cfp_get(layout + 4, &glyphs))
        return 0;
    return cfp_private(&ref, carbon ? 0xa2d4 : 0xa1c4, &positions, 1, NULL) &&
           cfp_private(&ref, carbon ? 0xa2d4 : 0xa1c4, &glyphs, 1, NULL) &&
           cfp_private(&ref, carbon ? 0xa2d4 : 0xa1c4, &layout, 1, NULL) && cfp_write(slot, 0);
}

static int layout_core_LLCFreeGlyphRecs(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference("LLCFreeGlyphRecs", carbon ? 0x10550 : 0xf508, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 base = call->words[0];
    if (!base)
        return layout_core_result(call, 0);
    const uint32 layout_slot = base + 0x18;
    uint32 layout, records, released;
    uint16 count;
    if (!cfp_get(layout_slot, &layout) || !cfp_get(base + 0x1c, &records) ||
        !toolbox_utils_read_half(base + 0x20, &count))
        return 0;
    if (layout && !cfp_private(&ref, carbon ? 0x10694 : 0xf64c, &layout_slot, 1, NULL))
        return 0;
    if (records) {
        if (count && !ROMlib_carbon_guest_memory(records, (size_t)count * 8, 1))
            return 0;
        for (uint32 i = 0; i < count; ++i) {
            const uint32 field = records + i * 8;
            uint32 record, flags;
            if (!cfp_get(field, &record) || !cfp_get(field + 4, &flags))
                return 0;
            if (record && (flags & 0x80000000)) {
                if (!cfp_private(&ref, carbon ? 0x107cc : 0xf6dc, &record, 1, &released))
                    return 0;
                if (!released)
                    return layout_core_result(call, -11);
                if (!cfp_write(field, 0))
                    return 0;
            }
        }
        if (!cfp_private(&ref, carbon ? 0x107cc : 0xf6dc, &records, 1, &released))
            return 0;
        if (!released)
            return layout_core_result(call, -11);
        if (!cfp_write(base + 0x1c, 0) || !toolbox_utils_write_half(base + 0x20, 0))
            return 0;
    }

    for (uint32 field = 0x10; field >= 0xc; field -= 4) {
        uint32 address;
        if (!cfp_get(base + field, &address))
            return 0;
        if (address) {
            if (!cfp_private(&ref, carbon ? 0x107cc : 0xf6dc, &address, 1, &released))
                return 0;
            if (!released)
                return layout_core_result(call, -11);
            if (!cfp_write(base + field, 0))
                return 0;
        }
    }
    return layout_core_result(call, 0);
}

enum layout_core_pass {
    layout_morph,
    layout_positions,
    layout_kerning,
    layout_tracking,
    layout_baselines,
    layout_shifts
};

static int layout_core_release_pass(const ROMlib_carbon_reference* ref, uint32 scratch, bool release_temporary,
                                    bool release_streams)
{
    const bool carbon = ref->code_size == 0x109d8;
    const uint32 free_offset = carbon ? 0xa2d4 : 0xa1c4;
    uint32 temporary = 0, runs, glyphs;
    uint16 count;
    if ((release_temporary && !cfp_get(scratch + 0x18, &temporary)) || !cfp_get(scratch + 4, &runs) ||
        !cfp_get(scratch + 8, &glyphs) || !toolbox_utils_read_half(scratch + 0x10, &count))
        return 0;
    const uint32 registry[] = {glyphs, count};
    return (!release_temporary || cfp_private(ref, free_offset, &temporary, 1, NULL)) &&
           cfp_private(ref, carbon ? 0x10074 : 0xefdc, registry, NELEM(registry), NULL) &&
           (!release_streams ||
            (cfp_private(ref, free_offset, &runs, 1, NULL) && cfp_private(ref, free_offset, &glyphs, 1, NULL)));
}

static int layout_core_apply_pass(const char* name, uint32 offset, bool carbon, enum layout_core_pass pass,
                                  ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference(name, offset, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 layout = call->words[0], layout_slot = layout + 0x18;
    uint32 records, status = 0;
    if (!layout || !cfp_get(layout_slot, &records) || !ROMlib_carbon_guest_memory(layout_slot, 4, 1))
        return 0;

    _Alignas(8) Byte state[0x58] = {0};
    const uint32 scratch = US_TO_SYN68K(state);
    if (records) {
        if (pass == layout_morph) {
            if (!cfp_private(&ref, carbon ? 0x10694 : 0xf64c, &layout_slot, 1, NULL))
                return 0;
        }
        else {
            uint32 reusable;
            const uint32 resume[] = {layout_slot, scratch};
            if (!cfp_private(&ref, carbon ? 0x1046c : 0xf424, &records, 1, &reusable) ||
                (reusable && !cfp_private(&ref, carbon ? 0x103c4 : 0xf37c, resume, NELEM(resume), NULL)))
                return 0;
        }
    }
    if (!cfp_write(scratch, layout))
        return 0;
    if ((pass == layout_positions || pass == layout_baselines) && !cfp_write(scratch + 0x20, call->words[1]))
        return 0;
    if (pass == layout_morph && !cfp_write(scratch + (carbon ? 0x20 : 0x1c), call->words[1]))
        return 0;

    const uint32 arguments[] = {scratch, 0};
    if (!cfp_private(&ref, carbon ? 0xfef0 : 0xee58, arguments, 1, &status))
        return 0;
    const bool release_temporary = status == 0;
    if (!status) {
        const bool prepares_positions = pass == layout_positions || pass == layout_shifts;
        if (!cfp_private(&ref, prepares_positions ? (carbon ? 0xfc0c : 0xeb74) : (carbon ? 0xf548 : 0xe4b0), arguments,
                         prepares_positions ? 1 : 2, &status))
            return 0;
    }
    const uint32 classic_steps[] = {0xc1b4, 0xc364, 0xc508, 0xc690};
    const uint32 carbon_steps[] = {0xd25c, 0xd40c, 0xd5b0, 0xd738};
    const uint32* steps = carbon ? carbon_steps : classic_steps;
    if (!status) {
        if (pass == layout_morph) {
            _Alignas(8) Byte morph_state[16] = {0};
            const uint32 apply[] = {scratch, US_TO_SYN68K(morph_state)};
            if (!cfp_private(&ref, carbon ? 0x979c : 0x96a4, apply, NELEM(apply), &status))
                return 0;
        }
        else if (pass == layout_positions) {
            if (!cfp_private(&ref, carbon ? 0x10258 : 0xf210, arguments, 1, NULL))
                return 0;
            for (unsigned i = 0; i < NELEM(classic_steps) && !status; ++i)
                if (!cfp_private(&ref, steps[i], arguments, 1, &status))
                    return 0;
            if (status && !cfp_private(&ref, carbon ? 0x102c0 : 0xf278, arguments, 1, NULL))
                return 0;
        }
        else {
            if (!cfp_private(&ref, steps[pass - layout_kerning], arguments, 1, &status))
                return 0;
        }
    }
    if (!layout_core_release_pass(&ref, scratch, release_temporary, status != 0))
        return 0;
    if (!status) {
        uint32 updated;
        if (!cfp_private(&ref, carbon ? 0x10328 : 0xf2e0, arguments, 1, &updated) || !cfp_write(layout_slot, updated))
            return 0;
    }
    return layout_core_result(call, status);
}

static int carbon_layout_core_LLCApplyMorph(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyMorph", 0x9b0c, false, layout_morph, call);
}

static int carbon_layout_core_LLCApplyPositions(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyPositions", 0x9c44, false, layout_positions, call);
}

static int carbon_layout_core_LLCApplyKerning(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyKerning", 0xc8e8, false, layout_kerning, call);
}

static int carbon_layout_core_LLCApplyTracking(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyTracking", 0xca2c, false, layout_tracking, call);
}

static int carbon_layout_core_LLCApplyBaselines(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyBaselines", 0xcb70, false, layout_baselines, call);
}

static int carbon_layout_core_LLCApplyImposedStreamShifts(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyImposedStreamShifts", 0xccbc, false, layout_shifts, call);
}

static int layout_core_LLCGetBaselineDeltas(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference("LLCGetBaselineDeltas", carbon ? 0x8ac : 0x8ac, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 group = call->words[0], baseline = call->words[1], output = call->words[2];
    if (!group || !output || baseline >= 32 || !ROMlib_carbon_guest_memory(output, 32 * 4, 1))
        return layout_core_result(call, -10);
    uint32 identifier, font, units, style, transformation, table = 0, status = 0;
    if (!cfp_private(&ref, 0x108, &group, 1, &identifier) ||
        !cfp_private(&ref, carbon ? 0x1073c : 0xf6f4, &identifier, 1, &font))
        return 0;
    if (!font)
        return layout_core_result(call, -1);

    bool completed = cfp_private(&ref, carbon ? 0x10754 : 0xf70c, &font, 1, &units);
    if (completed && (units << 16) == 0)
        status = (uint32)-8;
    if (completed && !status) {
        const uint32 find_style[] = {group, TICK("strk"), 0};
        completed = cfp_private(&ref, carbon ? 0x1076c : 0xf724, find_style, NELEM(find_style), &style);
        if (completed && style) {
            const uint32 find_transform[] = {style, TICK("tran"), 0};
            const uint32 find_table[] = {font, TICK("bsln")};
            completed =
                cfp_private(&ref, carbon ? 0x1076c : 0xf724, find_transform, NELEM(find_transform), &transformation);
            if (completed && (!carbon || transformation))
                completed = cfp_private(&ref, carbon ? 0x10784 : 0xf73c, find_table, NELEM(find_table), &table);
            uint32 version;
            if (completed && table) {
                completed = cfp_get(table, &version);
                if (completed && (int32)version <= 0x10000) {
                    _Alignas(8) uint32 deltas[32] = {0};
                    _Alignas(8) Byte work[0x10] = {0};
                    const uint32 scratch = US_TO_SYN68K(work);
                    const uint32 compute[] = {table, units << 16, transformation ? transformation : group,
                                              US_TO_SYN68K(deltas), scratch};
                    completed =
                        cfp_write(scratch + 6, style) && cfp_private(&ref, 0x71c, compute, NELEM(compute), &status);
                    if (completed && !status) {
                        const uint32 origin = CL(deltas[baseline]);
                        for (unsigned i = 0; completed && i < NELEM(deltas); ++i)
                            completed = cfp_write(output + i * 4, CL(deltas[i]) - origin);
                    }
                }
            }
        }
    }
    const uint32 release[] = {font, table};
    const bool released = !table || cfp_private(&ref, carbon ? 0x1079c : 0xf754, release, NELEM(release), NULL);
    const bool unlocked = cfp_private(&ref, carbon ? 0x107b4 : 0xf76c, &font, 1, NULL);
    return completed && released && unlocked && layout_core_result(call, status);
}

static int layout_core_LLCGetTrapezoids(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition = layout_core_reference("LLCGetTrapezoids", carbon ? 0x2c04 : 0x2c20, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    uint32 count, stride, records;
    if (!args[0] || !args[8] || !toolbox_utils_write_half(args[8], 0))
        return 0;
    const uint32 first = args[1] < args[2] ? args[1] : args[2];
    const uint32 last = args[1] < args[2] ? args[2] : args[1];
    if (first == last)
        return layout_core_result(call, 0);
    if (!cfp_get(args[0], &count) || !cfp_get(args[0] + 8, &stride) || !cfp_get(args[0] + 0xc, &records) ||
        (count && (!records || stride < 12 || count > UINT32_MAX / stride ||
                   !ROMlib_carbon_guest_memory(records, count * stride, 0))))
        return 0;

    uint32 trapezoid[] = {args[0], (uint16)args[3], args[4], args[5], args[6], args[7], args[8], 0, 0};
    uint32 status = 0, begin = UINT32_MAX;
    for (uint32 i = 0; i < count; ++i) {
        uint32 location, flags;
        if (!cfp_get(records + i * stride + 4, &flags) || !cfp_get(records + i * stride + 8, &location))
            return 0;
        const uint32 end = location + ((flags & 0x4000) ? 2 : 1);
        if (location >= first && end <= last) {
            if (begin == UINT32_MAX)
                begin = i;
        }
        else if (begin != UINT32_MAX) {
            trapezoid[7] = begin;
            trapezoid[8] = i;
            if (!cfp_private(&ref, carbon ? 0x2890 : 0x28c8, trapezoid, NELEM(trapezoid), &status))
                return 0;
            if (status)
                return layout_core_result(call, status);
            begin = UINT32_MAX;
        }
    }
    if (begin != UINT32_MAX) {
        trapezoid[7] = begin;
        trapezoid[8] = count;
        if (!cfp_private(&ref, carbon ? 0x2890 : 0x28c8, trapezoid, NELEM(trapezoid), &status))
            return 0;
    }
    return layout_core_result(call, status);
}

static int layout_core_LLCCharOffsetToPosition(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        layout_core_reference("LLCCharOffsetToPosition", carbon ? 0x3170 : 0x318c, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 layout = args[0], split = args[5], primary = args[6], secondary = args[7];
    const bool full_height = (Byte)args[3] != 0;
    uint32 flags;
    if (!layout || !cfp_get(layout + 0x2c, &flags) || !ROMlib_carbon_guest_memory(split, 1, 1) ||
        !ROMlib_carbon_guest_memory(primary, 12, 1) || !ROMlib_carbon_guest_memory(secondary, 12, 1))
        return 0;

    _Alignas(8) uint32 caret_indices[2] = {0};
    const uint32 glyphs[] = {layout, args[1], !(flags & 0x40000000), US_TO_SYN68K(caret_indices),
                             US_TO_SYN68K(caret_indices + 1)};
    if (!cfp_private(&ref, carbon ? 0x106ac : 0xf664, glyphs, NELEM(glyphs), NULL))
        return 0;
    const bool differs = caret_indices[0] != caret_indices[1];
    const uint32 destinations[] = {primary, secondary};
    for (unsigned i = 0; i < (differs ? 2U : 1U); ++i) {
        const uint32 destination = destinations[i];
        if (full_height && (!cfp_write(destination + 4, 0) || !cfp_write(destination + 8, 0x10000)))
            return 0;
        const uint32 measure[] = {layout, CL(caret_indices[i]), 0x7fffffff, full_height ? 0 : destination + 4,
                                  (Byte)args[2] ? 2 : 0};
        uint32 position;
        if (!cfp_private(&ref, carbon ? 0x1d2c : 0x1d6c, measure, NELEM(measure), &position) ||
            !cfp_write(destination, position))
            return 0;
    }
    if (!differs && !cfp_move(secondary, primary, 12))
        return 0;
    Byte* split_output = ROMlib_carbon_guest_memory(split, 1, 1);
    if (!split_output)
        return 0;
    *split_output = differs;
    return layout_core_result(call, 0);
}

static int layout_core_LLCOffsetToGlyphOnRight(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference ref;
    const int disposition =
        layout_core_reference("LLCOffsetToGlyphOnRight", carbon ? 0x2d5c : 0x2d78, carbon, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32* args = call->words;
    const uint32 layout = args[0];
    uint32 flags, maximum, count, stride, record;
    if (!layout || !cfp_get(layout + 0x2c, &flags) || !cfp_get(layout + 0x40, &maximum) || !cfp_get(layout, &count) ||
        !cfp_get(layout + 8, &stride) || !cfp_get(layout + 0xc, &record) ||
        (count && (!record || stride < 12 || count > UINT32_MAX / stride ||
                   !ROMlib_carbon_guest_memory(record, count * stride, 0))))
        return 0;

    const uint32 location = args[1] < maximum ? args[1] : maximum;
    const bool right_to_left = (flags & 0x40000000) != 0;

    struct {
        uint32 glyph;
        bool after, forward;
    } candidates[2];

    unsigned found = 0;
    for (uint32 i = 0; found < 2 && i < count; ++i, record += stride) {
        uint32 bits, start;
        uint16 glyph;
        if (!toolbox_utils_read_half(record, &glyph) || !cfp_get(record + 4, &bits) || !cfp_get(record + 8, &start))
            return 0;
        if (glyph != UINT16_MAX && (bits & 0x00130020))
            continue;
        const uint32 end = start + ((bits & 0x4000) ? 2 : 1);
        const bool reverse = (bits & 0x0800) != 0;
        const uint32 left = reverse ? end : start, right = reverse ? start : end;
        if (left != location && right != location)
            continue;
        _Alignas(8) uint32 group[2] = {0};
        const uint32 cluster[] = {record, stride, i, count, US_TO_SYN68K(group), US_TO_SYN68K(group + 1)};
        if (!cfp_private(&ref, carbon ? 0x27dc : 0x2814, cluster, NELEM(cluster), NULL))
            return 0;
        const bool single = CL(group[0]) == i && CL(group[1]) == i;
        candidates[found].glyph = single ? i : CL(group[location == left ? 0 : 1]);
        candidates[found].after = single ? location == right : location != left;
        candidates[found].forward = !reverse;
        ++found;
    }
    if (found == 1 && (!location || location == maximum)) {
        candidates[1].glyph = (!location && right_to_left) || (location && !right_to_left) ? count : UINT32_MAX;
        candidates[1].after = !location && !right_to_left;
        candidates[1].forward = right_to_left;
        found = 2;
    }
    if (found != 2)
        return layout_core_result(call, -9);
    const unsigned first = candidates[0].glyph <= candidates[1].glyph ? 0 : 1;
    const unsigned second = 1 - first;
    const uint32 first_glyph = candidates[first].glyph, second_glyph = candidates[second].glyph;
    const bool after_first = candidates[first].after, after_second = candidates[second].after;
    if (second_glyph == first_glyph + 1 && after_first && !after_second)
        return cfp_write(args[3], second_glyph) && cfp_write(args[4], second_glyph) && layout_core_result(call, 0);
    const bool forward_first = candidates[first].forward;
    const bool swap =
        forward_first != candidates[second].forward ? forward_first == !right_to_left : after_first != (Byte)args[2];
    const uint32 first_position = first_glyph + after_first, second_position = second_glyph + after_second;
    return cfp_write(args[3], swap ? second_position : first_position) &&
           cfp_write(args[4], swap ? first_position : second_position) && layout_core_result(call, 0);
}

static int carbon_layout_core_LLCHitTest(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCHitTest(call, false);
}

static int carbon_layout_core_cl_LLCHitTest(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCHitTest(call, true);
}

static int carbon_layout_core_LLCDisposeLayout(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCDisposeLayout(call, false);
}

static int carbon_layout_core_cl_LLCDisposeLayout(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCDisposeLayout(call, true);
}

static int carbon_layout_core_LLCFreeGlyphRecs(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCFreeGlyphRecs(call, false);
}

static int carbon_layout_core_cl_LLCFreeGlyphRecs(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCFreeGlyphRecs(call, true);
}

static int carbon_layout_core_LLCGetBaselineDeltas(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCGetBaselineDeltas(call, false);
}

static int carbon_layout_core_cl_LLCGetBaselineDeltas(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCGetBaselineDeltas(call, true);
}

static int carbon_layout_core_LLCGetTrapezoids(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCGetTrapezoids(call, false);
}

static int carbon_layout_core_cl_LLCGetTrapezoids(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCGetTrapezoids(call, true);
}

static int carbon_layout_core_LLCCharOffsetToPosition(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCCharOffsetToPosition(call, false);
}

static int carbon_layout_core_cl_LLCCharOffsetToPosition(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCCharOffsetToPosition(call, true);
}

static int carbon_layout_core_LLCOffsetToGlyphOnRight(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCOffsetToGlyphOnRight(call, false);
}

static int carbon_layout_core_cl_LLCOffsetToGlyphOnRight(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_LLCOffsetToGlyphOnRight(call, true);
}

static int carbon_layout_core_cl_LLCApplyMorph(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyMorph", 0x9c10, true, layout_morph, call);
}

static int carbon_layout_core_cl_LLCApplyPositions(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyPositions", 0x9d48, true, layout_positions, call);
}

static int carbon_layout_core_cl_LLCApplyKerning(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyKerning", 0xd990, true, layout_kerning, call);
}

static int carbon_layout_core_cl_LLCApplyTracking(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyTracking", 0xdad4, true, layout_tracking, call);
}

static int carbon_layout_core_cl_LLCApplyBaselines(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyBaselines", 0xdc18, true, layout_baselines, call);
}

static int carbon_layout_core_cl_LLCApplyImposedStreamShifts(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_pass("LLCApplyImposedStreamShifts", 0xdd64, true, layout_shifts, call);
}

static int layout_core_free_scratch(const ROMlib_carbon_reference* reference, uint32 scratch, unsigned field)
{
    const uint32 free_offset = reference->code_size == 0x109d8 ? 0xa2d4 : 0xa1c4;
    uint32 allocation;
    return cfp_get(scratch + field, &allocation) &&
           (!allocation || cfp_private(reference, free_offset, &allocation, 1, NULL));
}

static int layout_core_copy_controls(uint32 inputs, uint32 scratch)
{
    const unsigned fields[] = {0x20, 0x24, 0x2c, 0x30, 0x1c};
    for (unsigned index = 0; index < NELEM(fields); ++index) {
        uint32 value;
        if (!cfp_get(inputs + index * 4, &value) || !cfp_write(scratch + fields[index], value))
            return 0;
    }
    return 1;
}

static int layout_core_build_text(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference reference;
    const int disposition = layout_core_reference("LLCLayoutText", carbon ? 0x9ef4 : 0x9df0, carbon, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 layout = call->words[0], results = layout + 0x18;
    uint32 old_results;
    if (!layout || !cfp_get(results, &old_results) || !ROMlib_carbon_try_guest_memory(results, 4, 1))
        return 0;
    if (old_results && !cfp_private(&reference, carbon ? 0x10694 : 0xf64c, &results, 1, NULL))
        return 0;

    _Alignas(8) Byte state[0x58] = {0}, morph[0x10] = {0}, justifier[0x10] = {0};
    Byte retry = 0, font_flags = 0;
    const uint32 scratch = US_TO_SYN68K(state);
    if (!cfp_write(scratch, layout))
        return 0;
    if (carbon) {
        if (!layout_core_copy_controls(call->words[1], scratch) || !cfp_write(scratch + 0x28, call->words[2]) ||
            !cfp_write(scratch + 0x34, call->words[3]))
            return 0;
    }
    else {
        const unsigned fields[] = {0x20, 0x24, 0x28, 0x2c, 0x1c, 0x30};
        for (unsigned index = 0; index < NELEM(fields); ++index)
            if (!cfp_write(scratch + fields[index], call->words[index + 1]))
                return 0;
    }

    uint32 status = 0;
    bool ok = cfp_private(&reference, carbon ? 0xfef0 : 0xee58, &scratch, 1, &status);
    const bool owns_temporary = ok && !status;
    if (ok && !status) {
        const uint32 args[] = {scratch, 0};
        ok = cfp_private(&reference, carbon ? 0xf548 : 0xe4b0, args, NELEM(args), &status);
    }
    if (ok && !status) {
        const uint32 args[] = {scratch, US_TO_SYN68K(morph)};
        ok = cfp_private(&reference, carbon ? 0x979c : 0x96a4, args, NELEM(args), &status);
    }
    if (ok && !status)
        ok = cfp_private(&reference, carbon ? 0x10258 : 0xf210, &scratch, 1, NULL);

    const uint32 measure[] = {US_TO_SYN68K(justifier), scratch, US_TO_SYN68K(&font_flags)};
    const uint32 carbon_positions[] = {0xd25c, 0xd40c, 0xd5b0, 0xd738};
    const uint32 classic_positions[] = {0xc1b4, 0xc364, 0xc508, 0xc690};
    const uint32* positions = carbon ? carbon_positions : classic_positions;
    for (unsigned attempts = 0; ok && !status; ++attempts) {
        if (attempts == 0x10000) {
            status = (uint32)-10;
            break;
        }
        ok = cfp_private(&reference, carbon ? 0xfc0c : 0xeb74, &scratch, 1, &status);
        if (!ok || status)
            break;
        ok = cfp_private(&reference, carbon ? 0x100e0 : 0xf098, measure, 1, NULL) &&
             cfp_private(&reference, carbon ? 0xe134 : 0xd080, measure, NELEM(measure), &status);
        uint32 flags;
        if (!ok || status || !(ok = cfp_get(layout + 0x14, &flags)))
            break;
        for (unsigned step = 0; ok && !status && step < NELEM(carbon_positions); ++step)
            if (step != 2 || !(flags & 0x00100000))
                ok = cfp_private(&reference, positions[step], &scratch, 1, &status);
        if (!ok || status)
            break;
        const uint32 justify[] = {scratch, US_TO_SYN68K(&retry), font_flags};
        ok = cfp_private(&reference, carbon ? 0x10188 : 0xf140, &scratch, 1, NULL) &&
             cfp_private(&reference, carbon ? 0x4c2c : 0x4c60, justify, NELEM(justify), &status);
        if (!ok || status || !retry)
            break;
        ok = cfp_private(&reference, carbon ? 0x102c0 : 0xf278, &scratch, 1, NULL);
        if (!retry)
            break;
    }
    if (ok && !status)
        ok = cfp_private(&reference, carbon ? 0x1c84 : 0x1cc4, &scratch, 1, NULL) &&
             cfp_private(&reference, carbon ? 0x9508 : 0x939c, &scratch, 1, NULL);
    const bool freed_extra = layout_core_free_scratch(&reference, scratch, carbon ? 0x38 : 0x34);
    const bool cleaned = layout_core_release_pass(&reference, scratch, owns_temporary, true);
    return ok && freed_extra && cleaned && layout_core_result(call, status);
}

static int layout_core_apply_justification(ROMlib_carbon_ppc_frame* call, bool carbon)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        layout_core_reference("LLCApplyJustification", carbon ? 0x98c4 : 0x97cc, carbon, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 layout = call->words[0], results = layout + 0x18;
    const uint32 dimensions = call->words[carbon ? 5 : 7];
    uint32 result_flag = call->words[6];
    if (!carbon && (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &result_flag)))
        return 0;
    const unsigned adjust_field = carbon ? 0x38 : 0x34;
    uint32 current, status = 0;
    if (!layout || !result_flag || !cfp_get(results, &current) || !ROMlib_carbon_try_guest_memory(results, 4, 1) ||
        (dimensions && !ROMlib_carbon_try_guest_memory(dimensions, 0x12, 1)) ||
        (carbon && !ROMlib_carbon_try_guest_memory(call->words[1], 0x14, 0)))
        return 0;
    _Alignas(8) Byte state[0x58] = {0}, justifier[0x10] = {0};
    Byte font_flags = 0, rerun = 0;
    const uint32 scratch = US_TO_SYN68K(state), dimension_slot = scratch + adjust_field + 4;
    if (current) {
        uint32 reusable;
        const uint32 resume[] = {results, scratch};
        if (!cfp_private(&reference, carbon ? 0x1046c : 0xf424, &current, 1, &reusable) ||
            (reusable && !cfp_private(&reference, carbon ? 0x103c4 : 0xf37c, resume, NELEM(resume), NULL)))
            return 0;
    }
    if (!cfp_write(scratch, layout))
        return 0;
    if (carbon) {
        if (!layout_core_copy_controls(call->words[1], scratch) || !cfp_write(scratch + 0x28, call->words[2]) ||
            !cfp_write(scratch + 0x34, call->words[3]) || !cfp_write(scratch + 0x38, call->words[4]))
            return 0;
    }
    else {
        const unsigned fields[] = {0x24, 0x28, 0x2c, 0x1c, 0x30, 0x34};
        for (unsigned index = 0; index < NELEM(fields); ++index)
            if (!cfp_write(scratch + fields[index], call->words[index + 1]))
                return 0;
    }
    if ((dimensions && !cfp_move(dimension_slot, dimensions, 0x12)) ||
        !toolbox_utils_write_half(dimension_slot + 0x10, 0))
        return 0;

    bool ok = cfp_private(&reference, carbon ? 0xfef0 : 0xee58, &scratch, 1, &status);
    uint32 adjustment = 0;
    if (ok && !status)
        ok = cfp_get(scratch + adjust_field, &adjustment);
    const bool external_adjustment = adjustment != 0;
    const uint32 prepare[] = {US_TO_SYN68K(justifier), scratch, US_TO_SYN68K(&font_flags)};
    if (ok && !status)
        ok = cfp_private(&reference, carbon ? 0x100e0 : 0xf098, prepare, 1, NULL) &&
             cfp_private(&reference, carbon ? 0xe134 : 0xd080, prepare, NELEM(prepare), &status);
    if (ok && !status) {
        const uint32 justify[] = {scratch, result_flag, font_flags};
        ok = cfp_private(&reference, carbon ? 0xfc0c : 0xeb74, &scratch, 1, &status);
        if (ok && !status) {
            ok = cfp_private(&reference, carbon ? 0x10188 : 0xf140, &scratch, 1, NULL) &&
                 cfp_private(&reference, carbon ? 0x4c2c : 0x4c60, justify, NELEM(justify), &status);
            if (ok && status)
                ok = cfp_private(&reference, carbon ? 0x101f0 : 0xf1a8, &scratch, 1, NULL);
        }
    }
    if (ok && !status) {
        uint32 options;
        ok = toolbox_utils_read_byte(result_flag, &rerun) && cfp_get(scratch + 0x1c, &options);
        if (ok && rerun)
            ok = cfp_private(&reference, carbon ? 0x102c0 : 0xf278, &scratch, 1, NULL);
        else if (ok) {
            const uint32 finalize = (options & 1) ? 0x164c : (carbon ? 0x1c84 : 0x1cc4);
            uint32 updated;
            ok = cfp_private(&reference, finalize, &scratch, 1, NULL) &&
                 cfp_private(&reference, carbon ? 0x10328 : 0xf2e0, &scratch, 1, &updated) &&
                 cfp_write(results, updated);
        }
        if (ok && dimensions)
            ok = cfp_move(dimensions, dimension_slot, 0x12);
    }
    const bool adjustment_freed = external_adjustment || layout_core_free_scratch(&reference, scratch, adjust_field);
    const bool cleaned = layout_core_release_pass(&reference, scratch, true, !ok || status || !rerun);
    if (ok && !status) {
        uint32 updated;
        if (!rerun && (!cfp_write(scratch + 4, 0) || !cfp_write(scratch + 8, 0)))
            return 0;
        ok = cfp_private(&reference, carbon ? 0x10328 : 0xf2e0, &scratch, 1, &updated) && cfp_write(results, updated);
    }
    return ok && adjustment_freed && cleaned && layout_core_result(call, status);
}

static int carbon_layout_core_LLCLayoutText(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_build_text(call, false);
}

static int carbon_layout_core_cl_LLCLayoutText(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_build_text(call, true);
}

static int carbon_layout_core_LLCApplyJustification(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_justification(call, false);
}

static int carbon_layout_core_cl_LLCApplyJustification(ROMlib_carbon_ppc_frame* call)
{
    return layout_core_apply_justification(call, true);
}

#endif
