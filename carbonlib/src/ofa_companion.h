/*+===================================================================
  File:      ofa_companion.h

  Summary:   Native System 9 Open Font Architecture scaler and streaming operations.

  Classes:   None.

  Functions: Private OFAServices PowerPC frame handlers.

  Origin:    System 9 OFAServices PEF argument, attribute group and streaming layouts.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_OFA_COMPANION_H
#define ROMAW_CARBON_OFA_COMPANION_H

static int ofa_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call, ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("OFAServices", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x2820 && ref->toc && ref->toc_offset == 0x6c &&
        ref->toc_size == 0x140)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int ofa_result(ROMlib_carbon_ppc_frame* call, uint32 result)
{
    call->words[0] = result;
    return 1;
}

static int ofa_scaler_info(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool info)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 registry;
    if (!cfp_private(&ref, 0x105c, NULL, 0, &registry))
        return 0;
    if (!registry)
        return ofa_result(call, 20);
    const uint32 args[] = {registry, call->words[0]};
    uint32 record, result = 2;
    bool completed = cfp_private(&ref, info ? 0x1030 : 0xf1c, args, NELEM(args), &record);
    if (completed && record) {
        result = 0;
        if (info) {
            const uint32 attributes = record + 0x10;
            uint32 length;
            completed = cfp_private(&ref, 0x265c, &attributes, 1, &length) &&
                        (!call->words[1] || cfp_write(call->words[1], length)) &&
                        (!call->words[2] || cfp_move(call->words[2], attributes, length));
        }
        else {
            uint32 scaler;
            completed = cfp_get(record, &scaler) && cfp_write(call->words[1], scaler);
        }
    }
    return cfp_private(&ref, 0x10d0, &registry, 1, NULL) && completed && ofa_result(call, result);
}

static int carbon_ofa_OFAFindScalerForFormat(ROMlib_carbon_ppc_frame* call)
{
    return ofa_scaler_info(call, "OFAFindScalerForFormat", 0x15d8, false);
}

static int carbon_ofa_OFAGetScalerInfo(ROMlib_carbon_ppc_frame* call)
{
    return ofa_scaler_info(call, "OFAGetScalerInfo", 0x1658, true);
}

static int carbon_ofa_OFAMapDestination(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAMapDestination", 0x1710, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 destination = call->words[0];
    uint32 address, length;
    return destination && destination <= UINT32_MAX - 4 && cfp_get(destination + 4, &address) &&
           cfp_write(call->words[1], address) &&
           (!call->words[2] || (cfp_get(destination, &length) && cfp_write(call->words[2], length))) &&
           ofa_result(call, 0);
}

static int carbon_ofa_OFASendGeneralMessage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFASendGeneralMessage", 0xd04, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0];
    uint32 length, result;
    if (!cfp_private(&ref, 0x265c, &input, 1, &length))
        return 0;
    const uint32 args[] = {4, input, length, input, call->words[1], call->words[2]};
    return cfp_private(&ref, 0x11d4, args, NELEM(args), &result) && ofa_result(call, result);
}

static int ofa_stream_state(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, unsigned operation)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 stream, state, result = 0;
    if (!cfp_get(call->words[0], &stream) || !stream || stream > UINT32_MAX - 0x14 || !cfp_get(stream, &state))
        return 0;
    switch (operation) {
    case 0:
        if (state)
            return ofa_result(call, 9);
        return cfp_write(stream, 1) && ofa_result(call, 0);
    case 1:
        if (state != 1)
            return ofa_result(call, 9);
        return cfp_write(stream + 4, call->words[1]) && cfp_write(stream + 8, call->words[2]) && cfp_write(stream, 2) &&
               ofa_result(call, 0);
    case 2: {
        if (!state)
            return ofa_result(call, 9);
        uint32 target, context;
        if (!cfp_get(stream + 0xc, &target) || !cfp_get(stream + 0x10, &context) || !target)
            return 0;
        const uint32 args[] = {context, call->words[1], call->words[2]};
        return cfp_callback(target, args, NELEM(args), &result) && ofa_result(call, result);
    }
    default:
        return cfp_write(stream + 0x14, call->words[1]) && cfp_write(stream, 0) && ofa_result(call, call->words[1]);
    }
}

static int carbon_ofa_OFACreateStreamingTask(ROMlib_carbon_ppc_frame* call)
{
    return ofa_stream_state(call, "OFACreateStreamingTask", 0x23e0, 1);
}

static int carbon_ofa_OFAStartStreaming(ROMlib_carbon_ppc_frame* call)
{
    return ofa_stream_state(call, "OFAStartStreaming", 0x2410, 0);
}

static int carbon_ofa_OFAStreamData(ROMlib_carbon_ppc_frame* call)
{
    return ofa_stream_state(call, "OFAStreamData", 0x2438, 2);
}

static int carbon_ofa_OFAEndStreaming(ROMlib_carbon_ppc_frame* call)
{
    return ofa_stream_state(call, "OFAEndStreaming", 0x247c, 3);
}

static int ofa_query(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32* request, unsigned first,
                     unsigned second)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 first_output = call->words[first];
    const uint32 second_output = second ? call->words[second] : 0;
    if (!first_output || !ROMlib_carbon_guest_memory(first_output, 4, 1) ||
        (second && (!second_output || !ROMlib_carbon_guest_memory(second_output, 4, 1))))
        return 0;

    _Alignas(8) Byte attributes[0x198] = {0};
    const uint32 group = US_TO_SYN68K(attributes);
    request[11] = group;
    uint32 result;
    if (!cfp_private(&ref, 0x17fc, request, 12, &result))
        return 0;
    if (result)
        return ofa_result(call, result);
    uint32 values[2] = {0};
    const uint32 query[] = {call->words[0], group, second ? 8 : 4, second ? US_TO_SYN68K(values) : first_output};
    bool completed = cfp_private(&ref, 0x12c4, query, NELEM(query), &result);
    if (second && completed)
        completed = cfp_write(first_output, CL(values[0])) && cfp_write(second_output, CL(values[1]));
    return cfp_private(&ref, 0x139c, &group, 1, NULL) && completed && ofa_result(call, result);
}

static int carbon_ofa_OFAFlatteningSizeQuery(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {7, call->words[0], call->words[1], call->words[2]};
    return ofa_query(call, "OFAFlatteningSizeQuery", 0x1a5c, request, 3, 0);
}

static int carbon_ofa_OFAFlatteningRequiredFontsQuery(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {8, call->words[0], 0, 0, call->words[2]};
    return ofa_query(call, "OFAFlatteningRequiredFontsQuery", 0x1af8, request, 1, 0);
}

static int carbon_ofa_OFAStreamPSSizeQuery(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {10, call->words[0], call->words[3], call->words[4], 0, 0, call->words[1], call->words[2]};
    return ofa_query(call, "OFAStreamPSSizeQuery", 0x1cc4, request, 1, 5);
}

static int carbon_ofa_OFAStreamPSPrereqQuery(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {11, call->words[0], 0, 0, call->words[3], 0, call->words[1]};
    return ofa_query(call, "OFAStreamPSPrereqQuery", 0x1d74, request, 1, 2);
}

static int carbon_ofa_OFAStreamPSVariationQuery(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {12, call->words[0], 0, 0, 0, 0, call->words[1], call->words[2]};
    return ofa_query(call, "OFAStreamPSVariationQuery", 0x1e24, request, 1, 3);
}

static int ofa_download(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32* request,
                        unsigned output_word, uint32 callback, uint32 context)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    if (output_word && !ROMlib_carbon_guest_memory(call->words[output_word], 4, 1))
        return 0;
    uint32 allocator, stream;
    if (!cfp_get(US_TO_SYN68K(ref.toc) + 0x138, &allocator))
        return 0;
    const uint32 allocate[] = {allocator, 0x18, 1};
    if (!cfp_private(&ref, 0x26bc, allocate, NELEM(allocate), &stream))
        return 0;
    if (!stream)
        return ofa_result(call, 20);

    _Alignas(8) Byte buffer[0x198] = {0};
    const uint32 attributes = US_TO_SYN68K(buffer);
    uint32 raw_stream = CL(stream);
    request[10] = US_TO_SYN68K(&raw_stream);
    request[11] = attributes;
    uint32 result;
    bool completed = cfp_private(&ref, 0x17fc, request, 12, &result);
    if (completed && !result) {
        uint32 values[2] = {0};
        const uint32 query[] = {call->words[0], attributes, output_word ? 8 : 0,
                                output_word ? US_TO_SYN68K(values) : 0};
        completed = cfp_private(&ref, 0x12c4, query, NELEM(query), &result) &&
                    (!output_word || cfp_write(call->words[output_word], CL(values[0])));
        if (completed && !result) {
            uint32 state;
            completed = cfp_get(stream, &state);
            if (completed && state == 2) {
                uint32 task, task_argument;
                completed = cfp_write(stream + 0xc, callback) && cfp_write(stream + 0x10, context) &&
                            cfp_get(stream + 4, &task) && cfp_get(stream + 8, &task_argument) && task &&
                            cfp_callback(task, &task_argument, 1, NULL) && cfp_get(stream + 0x14, &result);
            }
        }
        completed = cfp_private(&ref, 0x139c, &attributes, 1, NULL) && completed;
    }
    return cfp_private(&ref, 0x26d4, &stream, 1, NULL) && completed && ofa_result(call, result);
}

static int carbon_ofa_OFAFlatteningDownload(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {9, call->words[0], call->words[1], call->words[2]};
    return ofa_download(call, "OFAFlatteningDownload", 0x1b94, request, 0, call->words[4], call->words[3]);
}

static int carbon_ofa_OFAStreamPSPrereqItem(ROMlib_carbon_ppc_frame* call)
{
    uint32 index = CL(call->words[3]);
    uint32 request[12] = {13, call->words[0], 0, 0, 0, US_TO_SYN68K(&index), call->words[1], call->words[2]};
    return ofa_download(call, "OFAStreamPSPrereqItem", 0x1ed4, request, 1, call->words[5], call->words[4]);
}

static int carbon_ofa_OFAStreamPSVariationOperator(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {14, call->words[0], 0, 0, 0, 0, call->words[1]};
    return ofa_download(call, "OFAStreamPSVariationOperator", 0x2010, request, 1, call->words[3], call->words[2]);
}

static int carbon_ofa_OFAStreamPSEncoding(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {15, call->words[0], call->words[3], call->words[4], 0, 0, call->words[1], 0, call->words[2]};
    return ofa_download(call, "OFAStreamPSEncoding", 0x2144, request, 1, call->words[6], call->words[5]);
}

static int carbon_ofa_OFAStreamPSDownload(ROMlib_carbon_ppc_frame* call)
{
    uint32 request[12] = {(Byte)call->words[3] ? 17 : 16,
                          call->words[0],
                          call->words[6],
                          call->words[7],
                          0,
                          0,
                          call->words[1],
                          call->words[2],
                          call->words[4],
                          call->words[5]};
    uint32 context, callback;
    if (!call->stack || call->stack > UINT32_MAX - 0x3c || !cfp_get(call->stack + 0x38, &context) ||
        !cfp_get(call->stack + 0x3c, &callback))
        return 0;
    return ofa_download(call, "OFAStreamPSDownload", 0x2284, request, 1, callback, context);
}

typedef struct {
    uint32 tag;
    uint32 length;
    uint32 data;
} ofa_attribute;

enum { ofa_group_length = UINT32_MAX };

static int ofa_render_request(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, uint32 strike,
                              ofa_attribute* attributes, unsigned count, unsigned reserve, uint32 output,
                              uint32 output_size)
{
    if (count > 5)
        return 0;
    uint32 sizes[6] = {count};
    for (unsigned index = 0; index < count; ++index) {
        ofa_attribute* attribute = &attributes[index];
        if (attribute->length == ofa_group_length && !cfp_private(ref, 0x265c, &attribute->data, 1, &attribute->length))
            return 0;
        sizes[index + 1] = attribute->length;
    }
    uint32 capacity;
    if (!cfp_private(ref, 0x2674, sizes, count + 1, &capacity))
        return 0;
    _Alignas(8) Byte storage[0x198] = {0};
    const uint32 group = US_TO_SYN68K(storage);
    const uint32 allocate[] = {group, capacity};
    uint32 result;
    if (!cfp_private(ref, 0x1330, allocate, NELEM(allocate), &result))
        return 0;
    if (result)
        return ofa_result(call, result);
    uint32 destination;
    bool completed = cfp_get(group + 0x190, &destination) && destination;
    const uint32 prepare[] = {destination, reserve};
    if (completed)
        completed = cfp_private(ref, 0x268c, prepare, NELEM(prepare), NULL);
    for (unsigned index = 0; completed && index < count; ++index) {
        const ofa_attribute* attribute = &attributes[index];
        const uint32 add[] = {destination, attribute->tag, attribute->length, attribute->data};
        completed = cfp_private(ref, 0x26a4, add, NELEM(add), NULL);
    }
    const uint32 render[] = {strike, group, output_size, output};
    if (completed)
        completed = cfp_private(ref, 0x1258, render, NELEM(render), &result);
    return cfp_private(ref, 0x139c, &group, 1, NULL) && completed && ofa_result(call, result);
}

static int carbon_ofa_OFAGetStrikeSpecs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAGetStrikeSpecs", 0x314, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result = 0, supplied;
    const uint32 native[] = {call->words[0], call->words[1], call->words[2], US_TO_SYN68K(&result)};
    if (!cfp_private(&ref, 0x1c0, native, NELEM(native), &supplied))
        return 0;
    if (supplied)
        return ofa_result(call, CL(result));
    uint32 selector = CL(call->words[0]);
    ofa_attribute attrs[] = {{TICK("mnkr"), 4, US_TO_SYN68K(&selector)},
                             {TICK("strk"), ofa_group_length, call->words[1]}};
    return ofa_render_request(&ref, call, call->words[1], attrs, NELEM(attrs), 1, call->words[2], 0x38);
}

static int carbon_ofa_OFAGetGlyphDataSpecs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAGetGlyphDataSpecs", 0x664, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result = 0, supplied, selector = CL(call->words[0]);
    const uint32 native[] = {call->words[0], call->words[1], call->words[2], call->words[3], US_TO_SYN68K(&result)};
    if (!cfp_private(&ref, 0x4e8, native, NELEM(native), &supplied))
        return 0;
    if (supplied)
        return ofa_result(call, CL(result));
    ofa_attribute attrs[] = {{TICK("mnkr"), 4, US_TO_SYN68K(&selector)},
                             {TICK("strk"), ofa_group_length, call->words[1]},
                             {TICK("gdta"), ofa_group_length, call->words[2]}};
    return ofa_render_request(&ref, call, call->words[1], attrs, NELEM(attrs), 4, call->words[3], 8);
}

static int carbon_ofa_OFAGetGlyphData(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAGetGlyphData", 0x928, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result = 0, supplied, selector = CL(call->words[0]);
    uint32 native[8];
    memcpy(native, call->words, 7 * sizeof *native);
    native[7] = US_TO_SYN68K(&result);
    if (!cfp_private(&ref, 0x7b0, native, NELEM(native), &supplied))
        return 0;
    if (supplied)
        return ofa_result(call, CL(result));
    const uint32 count = call->words[3];
    if (count > (UINT32_MAX - 4) / 4)
        return 0;
    ofa_attribute attrs[] = {{TICK("mnkr"), 4, US_TO_SYN68K(&selector)},
                             {TICK("strk"), ofa_group_length, call->words[1]},
                             {TICK("gdta"), ofa_group_length, call->words[2]},
                             {TICK("gary"), count * 2, call->words[4]},
                             {TICK("dest"), 0x14, call->words[6]}};
    return ofa_render_request(&ref, call, call->words[1], attrs, NELEM(attrs), 5, call->words[5], count * 4 + 4);
}

static int carbon_ofa_OFAGetQuickDrawMetrics(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAGetQuickDrawMetrics", 0xac8, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    ofa_attribute attrs[] = {{TICK("strk"), ofa_group_length, call->words[0]}, {TICK("qdmi"), 0x114, call->words[1]}};
    return ofa_render_request(&ref, call, call->words[0], attrs, NELEM(attrs), 3, call->words[3], call->words[2]);
}

static int carbon_ofa_OFAKernGlyphs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAKernGlyphs", 0xbac, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 count = call->words[3];
    if (count > UINT32_MAX / 2)
        return 0;
    uint32 selector = CL(call->words[0]);
    ofa_attribute attrs[] = {{TICK("mnkr"), 4, US_TO_SYN68K(&selector)},
                             {TICK("strk"), ofa_group_length, call->words[1]},
                             {TICK("kern"), 8, call->words[2]},
                             {TICK("gary"), count * 2, call->words[4]},
                             {TICK("dest"), 0x14, call->words[5]}};
    return ofa_render_request(&ref, call, call->words[1], attrs, NELEM(attrs), 6, call->words[6], 4);
}

static int carbon_ofa_OFAFontRenderingQuery(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAFontRenderingQuery", 0xd5c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 count = call->words[1];
    if (count > UINT32_MAX / 8)
        return 0;
    ofa_attribute attrs[] = {{TICK("strk"), ofa_group_length, call->words[0]},
                             {TICK("requ"), count * 8, call->words[2]}};
    return ofa_render_request(&ref, call, call->words[0], attrs, NELEM(attrs), 0x12, call->words[3], count * 4);
}

static int carbon_ofa_OFALoadScalers(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFALoadScalers", 0x2494, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint16 volume = 0;
    uint32 directory = 0, result;
    const uint32 find[] = {(uint32)(int32)-32768, TICK("extn"), 0, US_TO_SYN68K(&volume), US_TO_SYN68K(&directory)};
    if (!cfp_private(&ref, 0x2704, find, NELEM(find), &result))
        return 0;
    if (!result) {
        uint32 callback, type = CL(TICK("sclr"));
        if (!cfp_get(US_TO_SYN68K(ref.toc) - 4, &callback) || !callback)
            return 0;
        const uint32 scan[] = {(int16)CW(volume), CL(directory), US_TO_SYN68K(&type), 1, callback, 0};
        if (!cfp_private(&ref, 0x271c, scan, NELEM(scan), &result))
            return 0;
    }
    return ofa_result(call, result);
}

static int carbon_ofa_OFARegisterStrike(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFARegisterStrike", 0xd0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result = 0, supplied;
    const uint32 native[] = {call->words[0], call->words[1], US_TO_SYN68K(&result)};
    if (!cfp_private(&ref, 0, native, NELEM(native), &supplied))
        return 0;
    if (supplied)
        return ofa_result(call, CL(result));
    ofa_attribute attrs[] = {{TICK("strk"), ofa_group_length, call->words[0]}};
    return ofa_render_request(&ref, call, call->words[0], attrs, NELEM(attrs), 0, call->words[1], 4);
}

static int carbon_ofa_OFAGetFontSpecs(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFAGetFontSpecs", 0x42c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    ofa_attribute attrs[] = {{TICK("strk"), ofa_group_length, call->words[0]}};
    return ofa_render_request(&ref, call, call->words[0], attrs, NELEM(attrs), 2, call->words[1], 0xa);
}

static int carbon_ofa_OFARegisterScaler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFARegisterScaler", 0x13d0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[3], attributes = call->words[2];
    if (!output || !ROMlib_carbon_guest_memory(output, 16, 1) || !cfp_clear(output, 16) || !cfp_write(output, 0x10000))
        return 0;

    uint32 registry;
    if (!cfp_private(&ref, 0x105c, NULL, 0, &registry))
        return 0;
    if (!registry)
        return ofa_result(call, 20);
    const uint32 lookup[] = {registry, call->words[0]};
    uint32 existing, result = 0;
    bool completed = cfp_private(&ref, 0x1030, lookup, NELEM(lookup), &existing);
    if (completed && existing)
        result = 2;
    if (completed && !result && attributes) {
        const uint32 find[] = {attributes, TICK("aver"), 0};
        uint32 version, value;
        completed = cfp_private(&ref, 0x2734, find, NELEM(find), &version) && (!version || cfp_get(version, &value));
        if (completed && version && (int32_t)value < 0x10000)
            result = 2;
    }
    if (completed && !result) {
        uint32 record;
        completed = cfp_private(&ref, 0xe44, call->words, 3, &record);
        if (completed && record) {
            uint32 count, head;
            completed = cfp_get(registry + 8, &count) && cfp_get(registry + 0xc, &head) &&
                        cfp_write(record + 0xc, head) && cfp_write(registry + 0xc, record) &&
                        cfp_write(registry + 8, count + 1);
        }
    }
    return cfp_private(&ref, 0x10d0, &registry, 1, NULL) && completed && ofa_result(call, result);
}

static int carbon_ofa_OFADeRegisterScaler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = ofa_reference("OFADeRegisterScaler", 0x1508, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 registry;
    if (!cfp_private(&ref, 0x105c, NULL, 0, &registry))
        return 0;
    if (!registry)
        return ofa_result(call, 20);
    uint32 link = registry + 0xc;
    uint32 record, count;
    bool completed = cfp_get(registry + 8, &count) && cfp_get(link, &record);
    for (uint32 index = 0; completed && record && index < count; ++index) {
        uint32 scaler, cookie;
        completed = cfp_get(record, &scaler) && cfp_get(record + 8, &cookie);
        if (!completed)
            break;
        if (scaler == call->words[0] && cookie == call->words[1]) {
            uint32 next;
            completed = cfp_get(record + 0xc, &next) && cfp_write(link, next) && cfp_write(registry + 8, count - 1) &&
                        cfp_private(&ref, 0xef0, &record, 1, NULL);
            break;
        }
        link = record + 0xc;
        completed = cfp_get(link, &record);
    }
    return cfp_private(&ref, 0x10d0, &registry, 1, NULL) && completed && ofa_result(call, 0);
}

#endif
