#ifndef ROMAW_CARBON_QUICKTIME_STREAM_STATUS_H
#define ROMAW_CARBON_QUICKTIME_STREAM_STATUS_H

enum { qts_status_registry = 0x4b08 };

static int quicktime_stream_status_lookup(ROMlib_carbon_ppc_frame* call, const char* name,
                                          uint32_t entry, uint32_t* record,
                                          ROMlib_carbon_reference* provider)
{
    if (!call->words[0]) {
        *record = 0;
        return 1;
    }

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &reference))
        return 0;

    if (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
        reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size ||
        !quicktime_stream_find_record(&reference, qts_status_registry, call->words[0], 4, record))
        return ROMlib_carbon_invoke_frame(reference.function, call) ? 2 : 0;

    if (provider)
        *provider = reference;
    return 1;
}

static int carbon_QTSStatusHGetClip(ROMlib_carbon_ppc_frame* call)
{
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHGetClip", 0xf26c, &record, NULL);
    if (lookup != 1)
        return lookup == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x37e, 0);
    uint8_t* output = ROMlib_carbon_try_guest_memory(call->words[1], 4, 1);
    OSErr status;
    if (!state || !output || !quicktime_stream_copy_region(quicktime_stream_read_word(state + 0x37a),
                                                           output, &status))
        return 0;
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

/* The provider keeps two packed, unaligned fields in most of these records.
   The graphics mode's RGBColor output is optional. */
static int quicktime_stream_status_get(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                       unsigned offset, unsigned first_size, unsigned second_size,
                                       bool second_optional)
{
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, name, entry, &record, NULL);
    if (lookup != 1)
        return lookup == 2;
    if (!record) {
        call->words[0] = second_optional ? (uint32_t)(int32_t)paramErr : 0;
        return 1;
    }

    const bool copy_second = second_size && (call->words[2] || !second_optional);
    const unsigned bytes = first_size ? first_size + (copy_second ? second_size : 0) : 4;
    const uint8_t* source = ROMlib_carbon_try_guest_memory(record, offset + bytes, 0);
    if (!source)
        return 0;

    /* A zero-size first output denotes the count returned in r3. */
    if (!first_size) {
        call->words[0] = quicktime_stream_read_word(source + offset);
        return 1;
    }

    void* first = ROMlib_carbon_try_guest_memory(call->words[1], first_size, 1);
    void* second = copy_second ? ROMlib_carbon_try_guest_memory(call->words[2], second_size, 1) : NULL;
    if (!first || (copy_second && !second))
        return 0;
    memmove(first, source + offset, first_size);
    if (second)
        memmove(second, source + offset + first_size, second_size);
    call->words[0] = 0;
    return 1;
}

#define QTS_STATUS_GET(name, entry, offset, first, second, optional)                          \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                  \
    {                                                                                        \
        return quicktime_stream_status_get(call, #name, entry, offset, first, second, optional); \
    }

QTS_STATUS_GET(QTSStatusHGetFlags, 0xd1f0, 0x2a, 4, 0, false)
QTS_STATUS_GET(QTSStatusHGetNumPresentations, 0xe93c, 0x1e, 0, 0, false)
QTS_STATUS_GET(QTSStatusHGetGWorld, 0xf14c, 0x372, 4, 4, false)
QTS_STATUS_GET(QTSStatusHGetMatrix, 0xf388, 0x34e, 36, 0, false)
QTS_STATUS_GET(QTSStatusHGetDimensions, 0xf49c, 0x346, 4, 4, false)
QTS_STATUS_GET(QTSStatusHGetGraphicsMode, 0xf598, 0x37e, 2, 6, true)
QTS_STATUS_GET(QTSStatusHGetVolumes, 0xf670, 0x386, 2, 2, false)

#undef QTS_STATUS_GET

static void quicktime_stream_status_store_short(void* output, uint32_t value)
{
    const uint16_t word = CW((uint16_t)value);
    memcpy(output, &word, sizeof word);
}

/* The refresh worker is only needed when the record has a secondary
   renderer and the newly derived mode disables the direct drawing path. */
static bool quicktime_stream_status_update_mode(const ROMlib_carbon_reference* provider,
                                                uint32_t record, uint8_t* state)
{
    uint16_t mode_be;
    memcpy(&mode_be, state + 0x37e, sizeof mode_be);
    const int16_t mode = (int16_t)(CW(mode_be) & ~0x40);
    const uint32_t flags = quicktime_stream_read_word(state + 0x2a);
    const bool base_mode = mode == 0 || mode == 4;
    const bool direct = quicktime_stream_read_word(state + 0x39a) ||
                        (base_mode ? !(flags & 5) : (flags & 5) != 5);
    state[0x286] = direct;
    uint32_t ignored;
    return direct || !quicktime_stream_read_word(state + 0x288) ||
           cfp_private(provider, 0xeca0, &record, 1, &ignored);
}

static int carbon_QTSStatusHSetFlags(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHSetFlags", 0xcfb4, &record, &provider);
    if (lookup != 1)
        return lookup == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    const uint32_t mask = call->words[2];
    /* These bits create or dispose drawing state, or notify presentations. */
    if (mask & 0x10004)
        return ROMlib_carbon_invoke_frame(provider.function, call);
    uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x39e, 1);
    if (!state)
        return 0;
    const uint32_t previous = quicktime_stream_read_word(state + 0x2a);
    quicktime_stream_write_word(state + 0x2a, (previous & ~mask) | (call->words[1] & mask));
    if (!quicktime_stream_status_update_mode(&provider, record, state))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHSetSendDataProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHSetSendDataProc", 0xd370, &record, &provider);
    if (lookup != 1)
        return lookup == 2;
    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0x3a2, 1) : NULL;
    const void* procedure = ROMlib_carbon_try_guest_memory(call->words[1], 12, 0);
    if (!state || !procedure)
        return 0;
    memmove(state + 0x396, procedure, 12);
    if (!quicktime_stream_status_update_mode(&provider, record, state))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHSetGraphicsMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHSetGraphicsMode", 0xf4f0, &record, &provider);
    if (lookup != 1)
        return lookup == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x39e, 1);
    const void* color = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 6, 0) : NULL;
    if (!state || (call->words[2] && !color))
        return 0;
    const uint32_t renderer = quicktime_stream_read_word(state + 0x288);
    uint8_t* render_state = renderer ? ROMlib_carbon_try_guest_memory(renderer, 0x9c, 1) : NULL;
    if (renderer && !render_state)
        return 0;

    quicktime_stream_status_store_short(state + 0x37e, call->words[1]);
    if (color)
        memmove(state + 0x380, color, 6);
    if (render_state) {
        quicktime_stream_status_store_short(render_state + 0x94, call->words[1]);
        if (color)
            memmove(render_state + 0x96, color, 6);
    }
    if (!quicktime_stream_status_update_mode(&provider, record, state))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHSetVolumes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHSetVolumes", 0xf610, &record, &provider);
    if (lookup != 1)
        return lookup == 2;
    if (record) {
        uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x38a, 1);
        if (!state)
            return 0;
        if (quicktime_stream_read_word(state + 0x2a2))
            return ROMlib_carbon_invoke_frame(provider.function, call);
        quicktime_stream_status_store_short(state + 0x386, call->words[2]);
        quicktime_stream_status_store_short(state + 0x388, call->words[1]);
        quicktime_stream_status_store_short(state + 0x2f8, call->words[1]);
        quicktime_stream_status_store_short(state + 0x2fa, call->words[2]);
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHGetIndPresentation(ROMlib_carbon_ppc_frame* call)
{
    uint32_t record;
    const int lookup = quicktime_stream_status_lookup(call, "QTSStatusHGetIndPresentation", 0xe970, &record, NULL);
    if (lookup != 1)
        return lookup == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x22, 0);
    if (!state)
        return 0;
    const uint32_t count = quicktime_stream_read_word(state + 0x1e);
    const uint32_t index = call->words[1] == INT32_MAX ? count : call->words[1];
    if (!index || index > count) {
        call->words[0] = (uint32_t)(int32_t)-0x151a;
        return 1;
    }

    const uint32_t handle = quicktime_stream_read_word(state + 0x0a);
    const uint32_t stride = quicktime_stream_read_word(state + 0x1a);
    const void* master = ROMlib_carbon_try_guest_memory(handle, 4, 0);
    if (!master)
        return 0;
    const uint32_t base = quicktime_stream_read_word(master);
    const uint64_t address = (uint64_t)base + (uint64_t)(index - 1) * stride;
    if (!base || address > UINT32_MAX || stride > UINT32_MAX - address)
        return 0;
    if (stride) {
        const void* item = ROMlib_carbon_try_guest_memory((uint32_t)address, stride, 0);
        void* output = ROMlib_carbon_try_guest_memory(call->words[2], stride, 1);
        if (!item || !output)
            return 0;
        memmove(output, item, stride);
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSGetConductorPresentation(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSGetConductorPresentation";
    ROMlib_carbon_reference provider;
    uint32_t record;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &provider))
        return 0;
    if (provider.code_offset != 0xc2ac || provider.code_size != qts_lookup_code_size ||
        provider.toc_offset != 0 || provider.toc_size != qts_lookup_toc_size ||
        !quicktime_stream_find_record(&provider, qts_presentation_registry, call->words[0], 8, &record))
        return ROMlib_carbon_invoke_frame(provider.function, call);
    call->words[0] = 0;
    if (record) {
        const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 8, 0);
        if (!state)
            return 0;
        call->words[0] = quicktime_stream_read_word(state + 4);
    }
    return 1;
}

static int carbon_QTSPresSetStatusFlags(ROMlib_carbon_ppc_frame* call)
{
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, "QTSPresSetStatusFlags", 0x99d4,
                                               qts_lookup_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (!status) {
        const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0xc6, 0);
        if (!state)
            return 0;
        const uint32_t handler = quicktime_stream_read_word(state + 0xc2);
        if (handler) {
            call->words[0] = handler;
            return carbon_QTSStatusHSetFlags(call);
        }
    }
    call->words[0] = status;
    return 1;
}

typedef enum {
    qts_status_set_gworld,
    qts_status_set_matrix,
    qts_status_set_dimensions,
    qts_status_invalidate,
    qts_status_get_picture,
} qts_status_render_operation;

static int quicktime_stream_status_render(ROMlib_carbon_ppc_frame* call, const char* name,
                                          uint32_t entry, qts_status_render_operation operation)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, name, entry, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x37a, 1);
    if (!state)
        return 0;
    uint32_t status;
    switch (operation) {
    case qts_status_invalidate:
        state[0x2e] = 1;
        /* Fall through to the renderer update shared with picture retrieval. */
    case qts_status_get_picture: {
        if (!cfp_private(&provider, 0xeb4c, &record, 1, NULL))
            return 0;
        const uint32_t arguments[] = {record + 0x2a2, call->words[1]};
        return cfp_private(&provider, operation == qts_status_invalidate ? 0x10030 : 0x10824,
                           arguments, NELEM(arguments), &call->words[0]);
    }
    case qts_status_set_gworld: {
        uint32_t port = call->words[1], device = call->words[2];
        if (!port) {
            HIDDEN_CGrafPtr current_port;
            HIDDEN_GDHandle current_device;
            GetGWorld(&current_port, &current_device);
            port = quicktime_stream_read_word(&current_port);
            device = quicktime_stream_read_word(&current_device);
        }
        const uint32_t arguments[] = {record, port, device};
        return cfp_private(&provider, 0xee18, arguments, NELEM(arguments), &call->words[0]);
    }
    case qts_status_set_matrix: {
        const void* matrix = ROMlib_carbon_try_guest_memory(call->words[1], 36, 0);
        if (!matrix)
            return 0;
        memmove(state + 0x34e, matrix, 36);
        break;
    }
    case qts_status_set_dimensions:
        quicktime_stream_write_word(state + 0x346, call->words[1]);
        quicktime_stream_write_word(state + 0x34a, call->words[2]);
        quicktime_stream_write_word(state + 0x2b8, call->words[1]);
        quicktime_stream_write_word(state + 0x2bc, call->words[2]);
        state[0x2b3] = 1;
        break;
    }

    const uint32_t bounds[] = {record, record + 0x294};
    if (!cfp_private(&provider, 0xe378, bounds, NELEM(bounds), NULL))
        return 0;
    const uint32_t world[] = {record, quicktime_stream_read_word(state + 0x372),
                              quicktime_stream_read_word(state + 0x376)};
    if (!cfp_private(&provider, 0xee18, world, NELEM(world), &status))
        return 0;
    if (operation == qts_status_set_matrix && !(int16_t)status &&
        !cfp_private(&provider, 0xefe8, &record, 1, NULL))
        return 0;
    call->words[0] = status;
    return 1;
}

#define QTS_STATUS_RENDER(name, entry, operation)                                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                             \
    {                                                                                   \
        return quicktime_stream_status_render(call, #name, entry, operation);           \
    }

QTS_STATUS_RENDER(QTSStatusHInvalidateRegion, 0xdd60, qts_status_invalidate)
QTS_STATUS_RENDER(QTSStatusHSetGWorld, 0xf0d4, qts_status_set_gworld)
QTS_STATUS_RENDER(QTSStatusHSetMatrix, 0xf2b8, qts_status_set_matrix)
QTS_STATUS_RENDER(QTSStatusHSetDimensions, 0xf408, qts_status_set_dimensions)
QTS_STATUS_RENDER(QTSStatusHGetPicture, 0xf6c4, qts_status_get_picture)

#undef QTS_STATUS_RENDER

static int carbon_QTSStatusHSetClip(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHSetClip", 0xf1a0, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x39e, 1);
    if (!state)
        return 0;
    uint8_t* clip = state + 0x37a;
    OSErr status;
    if (!quicktime_stream_copy_region(0, clip, NULL) ||
        !quicktime_stream_copy_region(call->words[1], clip, &status))
        return 0;
    if (!status && !quicktime_stream_read_word(state + 0x39a)) {
        const uint32_t renderer = quicktime_stream_read_word(state + 0x288);
        const uint32_t arguments[] = {renderer ? renderer : record + 0x2a2, call->words[1]};
        if (!cfp_private(&provider, renderer ? 0x17f48 : 0x10740, arguments, NELEM(arguments), NULL))
            return 0;
    }
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

static int carbon_QTSStatusHIdle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHIdle", 0xddc8, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (!record) {
        call->words[0] = 0;
        return 1;
    }

    const uint32_t request = call->words[1];
    _Alignas(8) uint32_t now[2] = {0, 0};
    _Alignas(4) uint32_t result = 0;
    uint32_t arguments[] = {record, US_TO_SYN68K(now), 0, US_TO_SYN68K(&result)};
    if (request) {
        const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x2a0, 0);
        const uint8_t* timing = ROMlib_carbon_try_guest_memory(request, 20, 1);
        if (!state || !timing)
            return 0;
        const uint32_t compare[] = {request + 4, quicktime_stream_read_word(state + 0x29c)};
        uint32_t ready;
        if (!cfp_private(&provider, 0xf950, compare, NELEM(compare), &ready))
            return 0;
        if (!(uint8_t)ready) {
            call->words[0] = ready;
            return 1;
        }
        arguments[1] = request + 4;
        arguments[2] = quicktime_stream_read_word(timing + 12);
        arguments[3] = request + 16;
    }
    return cfp_private(&provider, 0xde60, arguments, NELEM(arguments), &call->words[0]);
}

static int carbon_QTSStatusHDisposeHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHDisposeHandler", 0xced0, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (record) {
        uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x394, 1);
        if (!state || !quicktime_stream_copy_region(0, state + 0x37a, NULL))
            return 0;
        const uint32_t address = quicktime_stream_read_word(state + 0x390);
        if (address) {
            Ptr storage = ROMlib_carbon_try_guest_memory(address, 1, 0);
            if (!storage)
                return 0;
            DisposPtr(storage);
        }
        if (!quicktime_stream_unlink_record(&provider, qts_status_registry, record) ||
            !cfp_private(&provider, 0xcf24, &record, 1, NULL))
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHRemovePresentation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHRemovePresentation", 0xe754, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (record) {
        const uint32_t unlink[] = {record, call->words[1]};
        const uint32_t detach[] = {call->words[1], 0, 0};
        if (!cfp_private(&provider, 0xe7e8, unlink, NELEM(unlink), NULL) ||
            !cfp_private(&provider, 0x9884, detach, NELEM(detach), NULL))
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHRemoveAllPresentations(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHRemoveAllPresentations", 0xe8a8, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (record) {
        _Alignas(4) uint8_t iterator[16] = {0};
        _Alignas(4) uint32_t presentation;
        const uint32_t list = record + 0xa, cursor = US_TO_SYN68K(iterator);
        const uint32_t open[] = {cursor, list, 0};
        if (!cfp_private(&provider, 0x18bc0, open, NELEM(open), NULL))
            return 0;
        const uint32_t next[] = {cursor, US_TO_SYN68K(&presentation)};
        uint32_t found;
        bool ok;
        while ((ok = cfp_private(&provider, 0x18cfc, next, NELEM(next), &found)) && (uint8_t)found) {
            const uint32_t detach[] = {CL(presentation), 0, 0};
            if (!cfp_private(&provider, 0x9884, detach, NELEM(detach), NULL)) {
                ok = false;
                break;
            }
        }
        if (!cfp_private(&provider, 0x18c48, &cursor, 1, NULL) || !ok ||
            !cfp_private(&provider, 0x18b58, &list, 1, NULL))
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHSetPresentation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHSetPresentation", 0xe678, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (!record) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    const uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x2a0, 0);
    if (!state)
        return 0;
    if (!quicktime_stream_read_word(state + 0x1e) &&
        !cfp_private(&provider, 0xe9e8, &record, 1, NULL))
        return 0;
    const uint32_t attach[] = {call->words[1], call->words[0], 0};
    if (!cfp_private(&provider, 0x9884, attach, NELEM(attach), NULL))
        return 0;
    const uint32_t enable[] = {call->words[1], !(quicktime_stream_read_word(state + 0x2a) & 0x10000)};
    _Alignas(4) uint32_t presentation = CL(call->words[1]);
    const uint32_t append[] = {record + 0xa, US_TO_SYN68K(&presentation)};
    const uint32_t info[] = {call->words[1], 0, TICK("elst"), record + 0x29c};
    if (!cfp_private(&provider, 0x9a40, enable, NELEM(enable), NULL) ||
        !cfp_private(&provider, 0x18984, append, NELEM(append), NULL) ||
        !cfp_private(&provider, 0x9438, info, NELEM(info), NULL) ||
        !cfp_private(&provider, 0xea60, &record, 1, NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSStatusHSetCurrentStatus(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHSetCurrentStatus", 0xdab4, &record, &provider);
    if (mode != 1)
        return mode == 2;
    uint32_t result = 0;
    if (record) {
        uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x238, 1);
        if (!state)
            return 0;
        for (unsigned line = 0; line < 2; ++line) {
            const uint32_t code = call->words[1 + line * 2], text = call->words[2 + line * 2];
            const uint8_t* length = text ? ROMlib_carbon_try_guest_memory(text, 1, 0) : NULL;
            if (text && !length)
                return 0;
            const bool custom = length && *length;
            if (custom)
                quicktime_stream_write_word(state + 0x230 + line * 4, code);
            const uint32_t arguments[] = {record, custom ? text : code, line};
            if (!cfp_private(&provider, custom ? 0xdbd0 : 0xdb70, arguments, NELEM(arguments), &result))
                return 0;
        }
    }
    call->words[0] = result;
    return 1;
}

static int carbon_QTSStatusHSetInfo(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = (uint32_t)(int32_t)-0x1518;
    return 1;
}

static int carbon_QTSStatusHGetInfo(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t selector = call->words[1];
    if (selector != TICK("mstd") && selector != TICK("nstd") && selector != TICK("ssng"))
        return carbon_QTSStatusHSetInfo(call);

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSStatusHGetInfo", 0xd238, &provider);
    if (mode != 1)
        return mode == 2;
    if (selector == TICK("ssng")) {
        const uint32_t arguments[] = {call->words[2], 1, 1};
        if (!cfp_private(&provider, 0xd6ac, arguments, NELEM(arguments), NULL))
            return 0;
        call->words[0] = 0;
        return 1;
    }

    const uint32_t arguments[] = {call->words[0], selector == TICK("mstd") ?
                                 (uint32_t)(int32_t)-0x473b : (uint32_t)(int32_t)-0x473a,
                                 call->words[2]};
    return cfp_private(&provider, 0xd2dc, arguments, NELEM(arguments), &call->words[0]);
}

static bool quicktime_stream_status_initialize(const ROMlib_carbon_reference* provider, uint32_t record,
                                               uint8_t* state, uint32_t flags, uint32_t* status)
{
    const uint32_t render = record + 0x2a2;
    const uint32_t list[] = {record + 0xa, 4, 1};
    const uint32_t preference = US_TO_SYN68K((const uint8_t*)provider->toc + 0x1d5c);
    uint32_t id, font;
    quicktime_stream_write_word(state + 0x34e, 0x10000);
    quicktime_stream_write_word(state + 0x35e, 0x10000);
    quicktime_stream_write_word(state + 0x36e, 0x40000000);
    quicktime_stream_status_store_short(state + 0x37e, 0x40);
    for (unsigned offset = 0x380; offset <= 0x384; offset += 2)
        quicktime_stream_status_store_short(state + offset, 0x8000);
    quicktime_stream_status_store_short(state + 0x386, 0x100);
    quicktime_stream_status_store_short(state + 0x388, 0x100);

    if (!quicktime_stream_next_local_id(provider, &id))
        return false;
    quicktime_stream_write_word(state + 4, id);
    if (!cfp_private(provider, 0x184a8, list, NELEM(list), status))
        return false;
    if ((int16_t)*status)
        return true;
    state[8] = 1;
    if (!cfp_private(provider, 0xfa20, &render, 1, status))
        return false;
    if ((int16_t)*status)
        return true;
    state[0x2a1] = 1;
    if (!cfp_private(provider, 0x17618, &preference, 1, &font))
        return false;
    state[0x2a0] = !(uint8_t)font;

    const uint32_t update[] = {record, flags, UINT32_MAX};
    if (!cfp_private(provider, 0xd00c, update, NELEM(update), status))
        return false;
    if ((int16_t)*status)
        return true;

    const uint32_t create = 1;
    uint32_t registry;
    if (!cfp_private(provider, qts_status_registry, &create, 1, &registry))
        return false;
    if (!registry) {
        *status = (uint32_t)(int32_t)paramErr;
        return true;
    }
    void* head = ROMlib_carbon_try_guest_memory(registry, 4, 1);
    if (!head)
        return false;
    quicktime_stream_write_word(state, quicktime_stream_read_word(head));
    quicktime_stream_write_word(head, record);
    quicktime_stream_write_word(state + 0x3a6, 9999);
    return true;
}

static int carbon_QTSStatusHNewHandler(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSStatusHNewHandler", 0xccc0, &provider);
    if (mode != 1)
        return mode == 2;
    void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    if (!output)
        return 0;

    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = 0x3aa;
    allocation.words[1] = qts_clear_memory;
    allocation.words[2] = 0;
    if (!carbon_QTSNewPtr(&allocation))
        return 0;
    const uint32_t record = allocation.words[0];
    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0x3aa, 1) : NULL;
    uint32_t status = (uint32_t)(int32_t)MemError();
    if (!state && !status)
        status = (uint32_t)(int32_t)memFullErr;
    const bool handled = status || quicktime_stream_status_initialize(&provider, record, state, call->words[0], &status);
    if (!handled || (int16_t)status) {
        if (state)
            DisposPtr((Ptr)state);
        quicktime_stream_write_word(output, 0);
    } else {
        quicktime_stream_write_word(output, quicktime_stream_read_word(state + 4));
    }
    call->words[0] = status;
    return handled;
}

static int carbon_QTSStatusHSetCurrentError(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    uint32_t record;
    const int mode = quicktime_stream_status_lookup(call, "QTSStatusHSetCurrentError", 0xdca8, &record, &provider);
    if (mode != 1)
        return mode == 2;
    if (!record) {
        call->words[0] = 0;
        return 1;
    }

    uint8_t* state = ROMlib_carbon_try_guest_memory(record, 0x27c, 1);
    if (!state)
        return 0;
    quicktime_stream_write_word(state + 0x238, call->words[1]);
    state[0x2e] = 1;
    uint32_t result;
    const uint32_t address = record + 0x23c;
    if (call->words[2]) {
        const uint32_t arguments[] = {address, call->words[2], 63};
        if (!cfp_private(&provider, 0x1706c, arguments, NELEM(arguments), &result))
            return 0;
    } else {
        const uint32_t arguments[] = {call->words[1], 63, address, 0};
        if (!cfp_private(&provider, 0x14e0, arguments, NELEM(arguments), &result))
            return 0;
        if (!(uint8_t)result)
            state[0x23c] = 0;
    }
    const uint32_t renderer = record + 0x2a2;
    if (quicktime_stream_read_word(state + 0x238) && !cfp_private(&provider, 0xffd4, &renderer, 1, &result))
        return 0;
    call->words[0] = result;
    return 1;
}

#endif
