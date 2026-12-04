/*+===================================================================
  File:      ats_streaming_companion.h

  Summary:   Native ATS glyph stream lifetime and style access for both classic providers.

  Classes:   None.

  Functions: Private ATSStreaming and ATSStreaming.CL PowerPC frame handlers.

  Origin:    System 9 ATSStreaming and CarbonLib 1.4 ATSStreaming.CL disassembly.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_ATS_STREAMING_COMPANION_H
#define ROMAW_CARBON_ATS_STREAMING_COMPANION_H

static int ats_stream_reference(const char* name, uint32 offset, bool carbon, ROMlib_carbon_ppc_frame* call,
                                ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference(carbon ? "ATSStreaming.CL" : "ATSStreaming", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == (carbon ? 0x78bc : 0x75e4) && ref->toc &&
        ref->toc_offset == (carbon ? 0x100 : 0xfc) && ref->toc_size == (carbon ? 0x240 : 0x1f0))
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int ats_stream_result(ROMlib_carbon_ppc_frame* call, uint32 value)
{
    call->words[0] = value;
    return 1;
}

static int carbon_ats_stream_ATSDataStreamSize(ROMlib_carbon_ppc_frame* call)
{
    const uint32 address = call->words[0];
    if (!address)
        return ats_stream_result(call, 0);
    return address <= UINT32_MAX - 7 && cfp_get(address + 4, &call->words[0]);
}

static int ats_stream_free_glyphs(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* ref, bool carbon)
{
    const uint32 input = call->words[0], free_entry = carbon ? 0x74a0 : 0x71c8;
    if (!input)
        return ats_stream_result(call, -3);
    uint32 count, stride, array;
    if (input > UINT32_MAX - 15 || !cfp_get(input, &count) || !cfp_get(input + 8, &stride) ||
        !cfp_get(input + 12, &array))
        return 0;
    if (!array)
        return ats_stream_result(call, 0);
    if (stride < 24)
        return ats_stream_result(call, -4);
    if (count > 4096 || (uint64)array + (uint64)count * stride > UINT32_MAX)
        return ROMlib_carbon_invoke_frame(ref->function, call);

    /* Some runs share storage. Clear duplicates before releasing the array. */
    for (uint32 i = 0; i < count; ++i) {
        uint32 block;
        if (!cfp_get(array + i * stride, &block))
            return 0;
        if (!block)
            continue;
        if (!cfp_import(ref, free_entry, "ATSSupport", "ATSFree", &block, 1, NULL))
            return 0;
        for (uint32 j = i + 1; j < count; ++j) {
            uint32 next;
            if (!cfp_get(array + j * stride, &next) || (next == block && !cfp_write(array + j * stride, 0)))
                return 0;
        }
    }
    return cfp_import(ref, free_entry, "ATSSupport", "ATSFree", &array, 1, NULL) && ats_stream_result(call, 0);
}

static int ats_stream_attribute(const ROMlib_carbon_reference* ref, bool carbon, uint32 style, uint32 tag, uint32 size,
                                uint32* output)
{
    const uint32 args[] = {style, tag, size};
    return cfp_import(ref, carbon ? 0x74e8 : 0x72a0, "AttributeGroup", "AGFindAttribute", args, NELEM(args), output);
}

static int ats_stream_font_id(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* ref, bool carbon)
{
    const uint32 style = call->words[0];
    if (!style)
        return carbon ? ats_stream_result(call, 0) : ROMlib_carbon_invoke_frame(ref->function, call);
    uint32 strike, font;
    if (!ats_stream_attribute(ref, carbon, style, TICK("strk"), 0, &strike))
        return 0;
    if (!strike)
        return ats_stream_result(call, -10);
    if (!ats_stream_attribute(ref, carbon, strike, TICK("font"), 0, &font))
        return 0;
    return font ? cfp_get(font, &call->words[0]) : ats_stream_result(call, 0);
}

static int ats_stream_variations(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* ref, bool carbon)
{
    const uint32 style = call->words[0], count = call->words[1];
    if (!style)
        return carbon ? ats_stream_result(call, 0) : ROMlib_carbon_invoke_frame(ref->function, call);
    if (!count || !ROMlib_carbon_try_guest_memory(count, 4, 1))
        return 0;
    uint32 strike, variations = 0, size = 0;
    if (!ats_stream_attribute(ref, carbon, style, TICK("strk"), 0, &strike) ||
        (strike && !ats_stream_attribute(ref, carbon, strike, TICK("vari"), US_TO_SYN68K(&size), &variations)))
        return 0;
    return cfp_write(count, CL(size) / 8) && ats_stream_result(call, variations);
}

static int ats_stream_transform(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* ref, bool carbon)
{
    const uint32 style = call->words[0], output = call->words[1];
    if (!style || !output)
        return carbon ? ats_stream_result(call, paramErr) : ROMlib_carbon_invoke_frame(ref->function, call);
    uint32 strike, transform;
    if (!ats_stream_attribute(ref, carbon, style, TICK("strk"), 0, &strike))
        return 0;
    if (!strike)
        return ats_stream_result(call, -10);
    if (!ats_stream_attribute(ref, carbon, strike, TICK("tran"), 0, &transform))
        return 0;
    return transform ? cfp_move(output, transform, 60) && ats_stream_result(call, 0) : ats_stream_result(call, -9);
}

static int ats_stream_package_glyphs(ROMlib_carbon_ppc_frame* call, const ROMlib_carbon_reference* ref, bool carbon)
{
    const uint32 rect = call->words[4], toc = US_TO_SYN68K(ref->toc);
    uint32 coordinates[4];
    if (!rect || rect > UINT32_MAX - 15)
        return 0;
    for (unsigned i = 0; i < NELEM(coordinates); ++i)
        if (!cfp_get(rect + 4 * i, &coordinates[i]))
            return 0;
    if ((int32)coordinates[2] <= (int32)coordinates[0] || (int32)coordinates[3] <= (int32)coordinates[1])
        return ats_stream_result(call, 0);

    uint32 connection = toc + 0xdc, quicktime, mode;
    if ((!carbon && !cfp_get(toc - 4, &connection)) || !connection ||
        !cfp_get(toc - (carbon ? 0x50 : 0x4c), &quicktime) || !cfp_write(connection, 0))
        return 0;

    uint32 status = 0;
    if (!quicktime) {
        uint32 library, main = 0;
        Byte error[256] = {0};
        if (!cfp_get(toc - 8, &library))
            return 0;
        const uint32 open[] = {library, TICK("pwpc"), 1, connection, US_TO_SYN68K(&main), US_TO_SYN68K(error)};
        if (!cfp_private(ref, carbon ? 0x7548 : 0x7210, open, NELEM(open), &status))
            return 0;
        if ((int16)status)
            return cfp_write(connection, 0) && ats_stream_result(call, (int16)status);
    }
    uint32 packet = 0;
    bool ok = cfp_get(toc + (carbon ? 0xc0 : 0x5c), &mode);
    if (ok) {
        const uint32 flatten[] = {call->words[1], call->words[2] | 13, call->words[3], rect,
                                  call->words[5], call->words[6],      mode,           US_TO_SYN68K(&packet)};
        ok = cfp_private(ref, carbon ? 0x7440 : 0x7168, flatten, NELEM(flatten), &status);
    }
    if (ok && !status) {
        const uint32 data = CL(packet), arguments[] = {call->words[0], data};
        ok = cfp_private(ref, carbon ? 0x7054 : 0x6d7c, arguments, NELEM(arguments), &status);
        if (data)
            ok = cfp_import(ref, carbon ? 0x74a0 : 0x71c8, "ATSSupport", "ATSFree", &data, 1, NULL) && ok;
    }
    uint32 open;
    if (!cfp_get(connection, &open))
        return 0;
    if (open)
        ok = cfp_private(ref, carbon ? 0x7560 : 0x7228, &connection, 1, NULL) && ok;
    return ok && ats_stream_result(call, status);
}

#define ATS_STREAM_VARIANTS(name, worker, classic_offset, carbon_offset)                        \
    static int carbon_ats_stream_##name(ROMlib_carbon_ppc_frame* call)                          \
    {                                                                                           \
        ROMlib_carbon_reference ref;                                                            \
        const int disposition = ats_stream_reference(#name, classic_offset, false, call, &ref); \
        return disposition == 1 ? worker(call, &ref, false) : disposition == 2;                 \
    }                                                                                           \
    static int carbon_ats_stream_cl_##name(ROMlib_carbon_ppc_frame* call)                       \
    {                                                                                           \
        ROMlib_carbon_reference ref;                                                            \
        const int disposition = ats_stream_reference(#name, carbon_offset, true, call, &ref);   \
        return disposition == 1 ? worker(call, &ref, true) : disposition == 2;                  \
    }

ATS_STREAM_VARIANTS(ATSFreeUnFlattenedGlyphRecs, ats_stream_free_glyphs, 0x683c, 0x6ab4)
ATS_STREAM_VARIANTS(ATSGetFontIDFromStyle, ats_stream_font_id, 0x694c, 0x6bc4)
ATS_STREAM_VARIANTS(ATSGetVariationsFromStyle, ats_stream_variations, 0x69cc, 0x6c54)
ATS_STREAM_VARIANTS(ATSGetTransformPtrFromStyle, ats_stream_transform, 0x6a4c, 0x6cf4)
ATS_STREAM_VARIANTS(PackageATSGlyphsForCodec, ats_stream_package_glyphs, 0x7030, 0x7304)

#undef ATS_STREAM_VARIANTS

#endif
