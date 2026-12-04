/*+===================================================================
  File:      glyphs_cache_companion.h

  Summary:   System 9 GlyphsCache vector lookup and lock operations.

  Origin:    System 9 GlyphsCache fragment.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_GLYPHS_CACHE_COMPANION_H
#define ROMAW_CARBON_GLYPHS_CACHE_COMPANION_H

static int glyphs_cache_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                  ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("GlyphsCache", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x3954 && reference->toc &&
        reference->toc_offset == 0xb0 && reference->toc_size == 0x2c0)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int glyphs_cache_adjust(uint32 address, uint32 amount)
{
    uint32 value;
    return cfp_get(address, &value) && cfp_write(address, value + amount);
}

static int glyphs_cache_get_state(const ROMlib_carbon_reference* reference, uint32* state, uint32* vectors)
{
    uint32 state_slot;
    const uint32 toc = US_TO_SYN68K(reference->toc);
    return cfp_get(toc - 0x58, &state_slot) && state_slot && cfp_get(state_slot, state) && *state &&
           cfp_get(toc + 0x2b0, vectors);
}

static int carbon_glyphs_cache_GetGlyphVectorSpecs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("GetGlyphVectorSpecs", 0x794, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 state, vectors, entry, bitmap = 0;
    if (!glyphs_cache_get_state(&reference, &state, &vectors) || !vectors ||
        !cfp_get(vectors + 36u * (uint16)call->words[0] + 0x40, &entry) ||
        (call->words[1] && (!entry || !cfp_get(entry + 4, &bitmap))))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!glyphs_cache_adjust(state + 0x58, 1))
        return 0;
    const bool wrote = (!call->words[2] || cfp_write(call->words[2], entry + 8)) &&
                       (!call->words[1] || cfp_write(call->words[1], bitmap + 8));
    return glyphs_cache_adjust(state + 0x58, UINT32_MAX) && wrote;
}

static int carbon_glyphs_cache_ValidGlyphVectorIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("ValidGlyphVectorIndex", 0x4fc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 index = call->words[0], output = call->words[1];
    uint32 state, vectors, count = 0, active = 0, locked = 0, busy = 0, generation = 0;
    if (!glyphs_cache_get_state(&reference, &state, &vectors) ||
        (index && (!vectors || !cfp_get(vectors + 0x20, &count))))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool in_range = index && (uint16)index < count;
    const uint32 entry = vectors + 36u * (uint16)index + 0x24;
    if (in_range && (!cfp_get(entry, &active) || !cfp_get(entry + 8, &locked) || !cfp_get(entry + 0xc, &busy) ||
                     !cfp_get(entry + 0x20, &generation)))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const bool available = !active && !locked && !busy;
    const bool valid = in_range && generation == index >> 16;
    const bool restore = in_range && available && !valid && output && (generation & 0x8000) &&
                         (generation & 0x3fff) == (index >> 16 & 0x3fff);
    if (restore)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (!glyphs_cache_adjust(state + 0x58, 1))
        return 0;
    bool changed;
    if (valid) {
        changed = (!available || cfp_write(entry + 0x14, UINT32_MAX)) && glyphs_cache_adjust(entry + 8, 1);
    }
    else {
        changed = !output || cfp_write(output, 0);
    }
    if (!glyphs_cache_adjust(state + 0x58, UINT32_MAX) || !changed)
        return 0;
    call->words[0] = valid;
    return 1;
}

static int carbon_glyphs_cache_ReleaseGlyphVectorLock(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("ReleaseGlyphVectorLock", 0xb20, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 state, vectors, active, locked, busy, generation;
    const uint32 index = (uint16)call->words[0];
    if (!glyphs_cache_get_state(&reference, &state, &vectors) || !vectors)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 entry = vectors + 36u * index + 0x24;
    if (!cfp_get(entry, &active) || !cfp_get(entry + 8, &locked) || !cfp_get(entry + 0xc, &busy) ||
        !cfp_get(entry + 0x20, &generation) || !glyphs_cache_adjust(state + 0x58, 1))
        return 0;

    --locked;
    bool released = cfp_write(entry + 8, locked);
    if (released && !active && !locked && !busy) {
        uint32 serial;
        released = glyphs_cache_adjust(entry + 0xc, 1) && glyphs_cache_adjust(state + 0x20, 1) &&
                   cfp_get(vectors + 0x14, &serial) && cfp_write(vectors + 0x14, serial + 1) &&
                   cfp_write(entry + 0x14, serial + 1) && glyphs_cache_adjust(state + 0x20, UINT32_MAX);
        if (released) {
            released = generation & 0x4000 ? cfp_private(&reference, 0x171c, &index, 1, NULL)
                                           : glyphs_cache_adjust(entry + 0xc, UINT32_MAX);
        }
    }
    return glyphs_cache_adjust(state + 0x58, UINT32_MAX) && released;
}

static int carbon_glyphs_cache_PurgeGlyphVectorIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("PurgeGlyphVectorIndex", 0xc4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 state, vectors, count;
    if (!glyphs_cache_get_state(&reference, &state, &vectors))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    if (!vectors || !call->words[0])
        return 1;
    const uint32 index = (uint16)call->words[0];
    if (!cfp_get(vectors + 0x18, &count))
        return 0;
    if (index >= count)
        return 1;

    const uint32 entry = vectors + 36u * index + 0x24;
    uint32 active, locked, busy, generation;
    if (!cfp_get(entry, &active) || !cfp_get(entry + 8, &locked) || !cfp_get(entry + 0xc, &busy) ||
        !cfp_get(entry + 0x20, &generation) || !glyphs_cache_adjust(state + 0x58, 1))
        return 0;
    const bool purged = (generation & 0x8000) || active || locked || busy ||
                        (glyphs_cache_adjust(entry + 0xc, 1) && cfp_private(&reference, 0x171c, &index, 1, NULL));
    return glyphs_cache_adjust(state + 0x58, UINT32_MAX) && purged;
}

static int glyphs_cache_find_address(uint32 glyphs, uint16 glyph, uint32 missing, uint32* address)
{
    uint16 height;
    if (!toolbox_utils_read_half(glyphs + 0x28, &height))
        return 0;
    uint32 node = glyphs + 0x2c;
    for (int32 level = height; level >= 0;) {
        uint32 next, key;
        if (!cfp_get(node + 8 + 4u * level, &next) || !next || !cfp_get(next, &key))
            return 0;
        if (key < glyph) {
            if (next == node)
                return 0;
            node = next;
        }
        else if (key == glyph) {
            return cfp_get(next + 4, address);
        }
        else {
            --level;
        }
    }
    *address = glyph == UINT16_MAX ? missing : 0;
    return 1;
}

static int carbon_glyphs_cache_GetGlyphAddresses(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("GetGlyphAddresses", 0x800, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 count_pointer = call->words[1], input = call->words[2], input_stride = call->words[3];
    const uint32 output = call->words[4], output_stride = call->words[5];
    uint32 state, vectors, glyphs, count;
    if (!count_pointer || !cfp_get(count_pointer, &count) || !glyphs_cache_get_state(&reference, &state, &vectors) ||
        !vectors)
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32 entry = vectors + 36u * (uint16)call->words[0] + 0x24;
    if (!cfp_get(entry + 0x18, &glyphs) || !glyphs ||
        (count && (!input || !output || input == UINT32_MAX || output > UINT32_MAX - 3 ||
                   (uint64_t)(count - 1) * input_stride > UINT32_MAX - input - 1 ||
                   (uint64_t)(count - 1) * output_stride > UINT32_MAX - output - 3)))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    /* The saved implementation populates missing glyphs in the cache. Check
       every glyph before changing guest state so that path can still run. */
    for (uint32 i = 0; i < count; ++i) {
        uint16 glyph;
        uint32 address;
        const uint32 target = output + i * output_stride;
        if (!toolbox_utils_read_half(input + i * input_stride, &glyph) ||
            !glyphs_cache_find_address(glyphs, glyph, target, &address) || !address ||
            !ROMlib_carbon_try_guest_memory(target, sizeof(uint32), 1))
            return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    if (!glyphs_cache_adjust(state + 0x58, 1))
        return 0;
    bool wrote = true;
    for (uint32 i = 0; i < count && wrote; ++i) {
        uint16 glyph;
        uint32 address;
        const uint32 target = output + i * output_stride;
        wrote = toolbox_utils_read_half(input + i * input_stride, &glyph) &&
                glyphs_cache_find_address(glyphs, glyph, target, &address) && cfp_write(target, address);
    }
    if (!glyphs_cache_adjust(state + 0x58, UINT32_MAX) || !wrote)
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_glyphs_cache_GetGlyphVectorIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = glyphs_cache_reference("GetGlyphVectorIndex", 0x270, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(reference.toc);
    const uint32 group = call->words[0], request = call->words[1], output = call->words[2];
    uint32 initialized, state, vectors, maintenance, checksums;
    if (!group || !output || !cfp_get(toc + 0x44, &initialized) || !initialized ||
        !glyphs_cache_get_state(&reference, &state, &vectors) || !vectors || !cfp_get(state + 0x80, &maintenance) ||
        maintenance > 10 || !cfp_get(toc + 0x2b8, &checksums))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32 checksum;
    _Alignas(16) uint32 scratch[3] = {0};
    const uint32 hit = US_TO_SYN68K(&scratch[0]), match = US_TO_SYN68K(&scratch[1]);
    const uint32 index = US_TO_SYN68K(&scratch[2]);
    if (!cfp_import(&reference, 0x3804, "AttributeGroup", "AGGetChecksum", &group, 1, &checksum) ||
        !glyphs_cache_adjust(state + 0x70, 1))
        return 0;
    const uint32 search[] = {checksum, checksums, hit};
    uint32 found;
    if (!cfp_private(&reference, 0, search, NELEM(search), &found) || !glyphs_cache_adjust(state + 0x58, 1))
        return 0;

    uint32 status;
    bool success;
    if (found) {
        const uint32 find[] = {group, CL(scratch[0]), match};
        uint32 matched;
        success = glyphs_cache_adjust(state + 0x48, 1) && glyphs_cache_adjust(state + 0x70, UINT32_MAX) &&
                  cfp_private(&reference, 0x5c, find, NELEM(find), &matched);
        if (success && matched) {
            const uint32 lookup[] = {request, CL(scratch[1]), index};
            success = cfp_private(&reference, 0x160, lookup, NELEM(lookup), &status);
        }
        else if (success) {
            const uint32 create[] = {CL(scratch[1]), group, request, index};
            success = cfp_private(&reference, 0x21b8, create, NELEM(create), &status);
        }
    }
    else {
        const uint32 create[] = {checksum, group, request, index};
        success = cfp_private(&reference, 0x2394, create, NELEM(create), &status);
    }

    if (success && !status) {
        const uint16 slot = CL(scratch[2]);
        uint32 current, active, locked, busy, generation;
        success = cfp_get(toc + 0x2b0, &current) && current;
        if (success) {
            const uint32 entry = current + 36u * slot + 0x24;
            success = cfp_get(entry, &active) && cfp_get(entry + 8, &locked) && cfp_get(entry + 0xc, &busy) &&
                      cfp_get(entry + 0x20, &generation) && cfp_write(entry + 8, locked + 1) &&
                      (active || locked || busy || cfp_write(entry + 0x14, UINT32_MAX)) &&
                      cfp_write(output, (generation << 16) | slot);
        }
    }
    if (!glyphs_cache_adjust(state + 0x58, UINT32_MAX) || !success)
        return 0;
    call->words[0] = status;
    return 1;
}

#endif
