#ifndef ROMAW_CARBON_QUICKTIME_STREAM_MODULES_H
#define ROMAW_CARBON_QUICKTIME_STREAM_MODULES_H

enum { qts_module_registry = 0x4b48, qts_unknown_link = -0x151a };

static bool quicktime_stream_module_word(uint32_t base, unsigned offset, uint32_t* result)
{
    if (!base || offset > UINT32_MAX - base)
        return false;
    const void* word = ROMlib_carbon_try_guest_memory(base + offset, 4, 0);
    if (!word)
        return false;
    *result = quicktime_stream_read_word(word);
    return true;
}

static bool quicktime_stream_module_link(uint32_t registry, uint32_t id, uint32_t* link)
{
    *link = 0;
    if (!id)
        return true;
    const unsigned index = id & 0xffff;
    uint32_t count;
    if (!quicktime_stream_module_word(registry, 0, &count))
        return false;
    if (index >= count)
        return true;
    uint32_t page;
    return quicktime_stream_module_word(registry, 12 + (index >> 8) * 4, &page) &&
           quicktime_stream_module_word(page, (index & 255) * 4, link);
}

static bool quicktime_stream_module_find_stream(uint32_t registry, uint32_t id, uint32_t* stream)
{
    uint32_t head;
    return quicktime_stream_module_word(registry, 0x8c, &head) &&
           quicktime_stream_walk_records(head, id, 4, stream);
}

static int quicktime_stream_module_result(ROMlib_carbon_ppc_frame* call, OSErr result)
{
    call->words[0] = (uint32_t)(int32_t)result;
    return 1;
}

typedef enum {
    qts_module_get_reference,
    qts_module_set_reference,
    qts_module_other_end,
    qts_module_component,
    qts_module_next_end,
} qts_module_link_operation;

static int quicktime_stream_module_operation(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                              qts_module_link_operation operation)
{
    const bool next = operation == qts_module_next_end;
    const bool set = operation == qts_module_set_reference;
    const unsigned output_size = operation == qts_module_other_end || next ? 12 : 4;
    void* output = NULL;
    if (!set) {
        const uint32_t address = call->words[next ? 2 : 1];
        if (!address)
            return quicktime_stream_module_result(call, paramErr);
        output = ROMlib_carbon_try_guest_memory(address, output_size, 1);
        if (!output)
            return 0;
    }

    ROMlib_carbon_reference provider;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &provider))
        return 0;
    if (provider.code_offset != entry || provider.code_size != qts_lookup_code_size ||
        provider.toc_offset != 0 || provider.toc_size != qts_lookup_toc_size)
        return ROMlib_carbon_invoke_frame(provider.function, call);

    if (operation == qts_module_component)
        quicktime_stream_write_word(output, 0);

    const uint32_t create = 0;
    uint32_t registry;
    if (!cfp_private(&provider, qts_module_registry, &create, 1, &registry))
        return 0;
    if (!registry)
        return quicktime_stream_module_result(call, memFullErr);

    uint32_t link;
    if (next && !call->words[1]) {
        uint32_t stream;
        if (!quicktime_stream_module_find_stream(registry, call->words[0], &stream))
            return 0;
        if (!stream)
            return quicktime_stream_module_result(call, paramErr);
        uint32_t active;
        if (!quicktime_stream_module_word(stream, 8, &active) ||
            !quicktime_stream_module_word(stream, 12, &link))
            return 0;
        if (!active)
            return quicktime_stream_module_result(call, paramErr);
    } else {
        if (!quicktime_stream_module_link(registry, call->words[next ? 1 : 0], &link))
            return 0;
        if (!link)
            return quicktime_stream_module_result(call, next ? paramErr : qts_unknown_link);
        if (next && !quicktime_stream_module_word(link, 0, &link))
            return 0;
    }
    if (!link)
        return quicktime_stream_module_result(call, paramErr);

    if (set) {
        uint8_t* state = ROMlib_carbon_try_guest_memory(link, 16, 1);
        if (!state)
            return 0;
        quicktime_stream_write_word(state + 12, call->words[1]);
    } else if (operation == qts_module_get_reference || operation == qts_module_component) {
        uint32_t value;
        if (operation == qts_module_component && !quicktime_stream_module_word(link, 24, &link))
            return 0;
        if (!quicktime_stream_module_word(link, operation == qts_module_component ? 4 : 12, &value))
            return 0;
        quicktime_stream_write_word(output, value);
    } else {
        if (!next && !quicktime_stream_module_word(link, 20, &link))
            return 0;
        const uint8_t* peer = link ? ROMlib_carbon_try_guest_memory(link, 16, 0) : NULL;
        if (!peer)
            return 0;
        memmove(output, peer + 4, 12);
    }
    return quicktime_stream_module_result(call, noErr);
}

#define QTS_MODULE_LINK(name, entry, operation)                                    \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                        \
    {                                                                              \
        return quicktime_stream_module_operation(call, #name, entry, operation);   \
    }

QTS_MODULE_LINK(QTSModGetNextLinkEnd, 0x11eac, qts_module_next_end)
QTS_MODULE_LINK(QTSModSetLinkEndRefCon, 0x11fd8, qts_module_set_reference)
QTS_MODULE_LINK(QTSModGetLinkEndRefCon, 0x12054, qts_module_get_reference)
QTS_MODULE_LINK(QTSModGetOtherLinkEnd, 0x120e4, qts_module_other_end)
QTS_MODULE_LINK(QTSModGetComponent, 0x12188, qts_module_component)

#undef QTS_MODULE_LINK

/* Return 2 if the original provider already handled a layout mismatch. */
static int quicktime_stream_module_registry(ROMlib_carbon_ppc_frame* call, const char* name,
                                            uint32_t entry, uint32_t* registry)
{
    ROMlib_carbon_reference provider;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &provider))
        return 0;
    if (provider.code_offset != entry || provider.code_size != qts_lookup_code_size ||
        provider.toc_offset != 0 || provider.toc_size != qts_lookup_toc_size)
        return ROMlib_carbon_invoke_frame(provider.function, call) ? 2 : 0;
    const uint32_t create = 0;
    return cfp_private(&provider, qts_module_registry, &create, 1, registry);
}

static int carbon_QTSModGetNumLinkEnds(ROMlib_carbon_ppc_frame* call)
{
    uint32_t registry, stream;
    const int lookup = quicktime_stream_module_registry(call, "QTSModGetNumLinkEnds", 0x11e10, &registry);
    if (lookup != 1)
        return lookup == 2;
    if (!registry)
        return quicktime_stream_module_result(call, noErr);
    if (!quicktime_stream_module_find_stream(registry, call->words[0], &stream))
        return 0;
    if (!stream)
        return quicktime_stream_module_result(call, noErr);

    const uint32_t type = call->words[1];
    if (!type)
        return quicktime_stream_module_word(stream, 8, &call->words[0]);

    uint32_t current;
    if (!quicktime_stream_module_word(stream, 12, &current))
        return 0;
    uint32_t checkpoint = current, count = 0;
    size_t interval = 1, steps = 0;
    while (current) {
        uint32_t item_type;
        if (!quicktime_stream_module_word(current, 8, &item_type) ||
            !quicktime_stream_module_word(current, 0, &current))
            return 0;
        count += item_type == type;
        if (current == checkpoint)
            return 0;
        if (++steps == interval) {
            checkpoint = current;
            interval *= 2;
            steps = 0;
        }
    }
    call->words[0] = count;
    return 1;
}

static bool quicktime_stream_module_target(uint32_t peer, uint32_t* component)
{
    uint32_t module;
    return quicktime_stream_module_word(peer, 24, &module) &&
           quicktime_stream_module_word(module, 4, component);
}

static int quicktime_stream_module_receive(ROMlib_carbon_ppc_frame* call, uint32_t peer,
                                           uint32_t component, unsigned first, bool data,
                                           uint32_t payload, uint32_t* status)
{
    ROMlib_carbon_ppc_frame request = *call;
    request.words[0] = component;
    request.words[1] = peer + 4;
    request.words[2] = payload;
    if (!data) {
        request.words[3] = call->words[first + 1];
        request.words[4] = call->words[first + 2];
    }
    if (!(data ? carbon_qtstream_component_QTSSMRcvData(&request) :
                 carbon_qtstream_component_QTSSMRcvControl(&request)))
        return 0;
    *status = request.words[0];
    return 1;
}

static int quicktime_stream_module_release_message(ROMlib_carbon_ppc_frame* call, uint32_t address)
{
    ROMlib_carbon_ppc_frame release = *call;
    release.words[0] = address;
    return carbon_QTSFreeMessage(&release);
}

static int quicktime_stream_module_send(ROMlib_carbon_ppc_frame* call, const char* name,
                                        uint32_t entry, bool data)
{
    uint32_t registry;
    const int lookup = quicktime_stream_module_registry(call, name, entry, &registry);
    if (lookup != 1)
        return lookup == 2;

    OSErr error = registry ? qts_unknown_link : memFullErr;
    uint32_t link = 0;
    if (registry && !quicktime_stream_module_link(registry, call->words[0], &link))
        return 0;
    if (link) {
        uint32_t peer, module, component;
        if (!quicktime_stream_module_word(link, 20, &peer) ||
            !quicktime_stream_module_word(link, 24, &module))
            return 0;
        if (peer && module) {
            if (!quicktime_stream_module_target(peer, &component))
                return 0;
            if (component)
                return quicktime_stream_module_receive(call, peer, component, 1, data,
                                                       call->words[1], &call->words[0]);
        }
    }
    if (data && !quicktime_stream_module_release_message(call, call->words[1]))
        return 0;
    return quicktime_stream_module_result(call, error);
}

static int quicktime_stream_module_send_type(ROMlib_carbon_ppc_frame* call, const char* name,
                                             uint32_t entry, bool data)
{
    uint32_t registry, stream;
    const int lookup = quicktime_stream_module_registry(call, name, entry, &registry);
    if (lookup != 1)
        return lookup == 2;
    if (!registry)
        return quicktime_stream_module_result(call, memFullErr);
    if (!quicktime_stream_module_find_stream(registry, call->words[0], &stream))
        return 0;
    if (!stream)
        return quicktime_stream_module_result(call, qts_unknown_link);

    uint32_t current, count;
    if (!quicktime_stream_module_word(stream, 8, &count) ||
        !quicktime_stream_module_word(stream, 12, &current))
        return 0;
    if (data && !count) {
        if (!quicktime_stream_module_release_message(call, call->words[2]))
            return 0;
        return quicktime_stream_module_result(call, noErr);
    }

    uint32_t checkpoint = current, status = 0;
    size_t interval = 1, steps = 0;
    bool delivered = false;
    while (current) {
        uint32_t type, peer;
        if (!quicktime_stream_module_word(current, 8, &type) ||
            !quicktime_stream_module_word(current, 20, &peer))
            return 0;
        if (type == call->words[1] && peer) {
            uint32_t component, payload = call->words[2];
            if (!quicktime_stream_module_target(peer, &component))
                return 0;
            if (data && delivered) {
                ROMlib_carbon_ppc_frame copy = *call;
                _Alignas(4) uint32_t duplicate = 0;
                copy.words[0] = payload;
                copy.words[1] = 0;
                copy.words[2] = US_TO_SYN68K(&duplicate);
                if (!carbon_QTSDuplicateMessage(&copy))
                    return 0;
                if ((int16_t)copy.words[0])
                    return quicktime_stream_module_result(call, (int16_t)copy.words[0]);
                payload = CL(duplicate);
            }
            if (!quicktime_stream_module_receive(call, peer, component, 2, data, payload, &status))
                return 0;
            delivered |= !data || !status;
        }
        if (!quicktime_stream_module_word(current, 0, &current) || (current && current == checkpoint))
            return 0;
        if (++steps == interval) {
            checkpoint = current;
            interval *= 2;
            steps = 0;
        }
    }
    call->words[0] = !data && !delivered ? (uint32_t)(int32_t)-0x1518 : status;
    return 1;
}

static int carbon_QTSModSendData(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_module_send(call, "QTSModSendData", 0x11888, true);
}

static int carbon_QTSModSendControl(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_module_send(call, "QTSModSendControl", 0x11a88, false);
}

static int carbon_QTSModSendDataToLinkEndType(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_module_send_type(call, "QTSModSendDataToLinkEndType", 0x11980, true);
}

static int carbon_QTSModSendControlToLinkEndType(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_module_send_type(call, "QTSModSendControlToLinkEndType", 0x11b6c, false);
}

static int carbon_QTSModCreateStream(ROMlib_carbon_ppc_frame* call)
{
    enum { descriptor_size = 0x1c };
    const uint32_t base = call->words[0], count = call->words[1];
    if (!base || !count || count > (UINT32_MAX - base) / descriptor_size)
        return quicktime_stream_module_result(call, paramErr);

    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSModCreateStream", 0x110e8, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t create = 1;
    uint32_t registry;
    if (!cfp_private(&provider, qts_module_registry, &create, 1, &registry))
        return 0;
    if (!registry)
        return quicktime_stream_module_result(call, paramErr);

    uint8_t* descriptors = ROMlib_carbon_try_guest_memory(base, (size_t)count * descriptor_size, 1);
    if (!descriptors)
        return 0;
    for (uint32_t i = 0; i < count; ++i)
        memset(descriptors + i * descriptor_size + 4, 0, 12);

    uint32_t status;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t descriptor = base + i * descriptor_size;
        const uint32_t arguments[] = {registry, descriptor, descriptor + 12};
        if (!cfp_private(&provider, 0x10e04, arguments, NELEM(arguments), &status))
            return 0;
        if (status) {
            call->words[0] = status;
            return 1;
        }
    }

    for (uint32_t i = 1; i < count; ++i) {
        uint8_t* current = descriptors + i * descriptor_size;
        uint8_t* previous = current - descriptor_size;
        _Alignas(4) uint32_t outbound = 0, inbound = 0;
        const uint32_t arguments[] = {registry, quicktime_stream_read_word(previous + 12),
                                     quicktime_stream_read_word(current + 12),
                                     US_TO_SYN68K(&outbound), US_TO_SYN68K(&inbound)};
        if (!cfp_private(&provider, 0x11248, arguments, NELEM(arguments), &status))
            return 0;
        if (status) {
            call->words[0] = status;
            return 1;
        }
        uint32_t id;
        if (!quicktime_stream_module_word(CL(outbound), 4, &id))
            return 0;
        quicktime_stream_write_word(previous + 8, id);
        if (!quicktime_stream_module_word(CL(inbound), 4, &id))
            return 0;
        quicktime_stream_write_word(current + 4, id);
    }
    return quicktime_stream_module_result(call, noErr);
}

enum { qts_module_idle_capacity = 100 };

static bool quicktime_stream_idle_module(ROMlib_carbon_ppc_frame* call, uint32_t module,
                                        uint32_t incoming, Handle visited)
{
    uint32_t component;
    if (!quicktime_stream_module_word(module, 4, &component))
        return false;
    uint8_t* entries = (uint8_t*)STARH(visited);
    const uint32_t count = quicktime_stream_read_word(entries);
    if (count >= qts_module_idle_capacity)
        return true;
    for (uint32_t i = 0; i < count; ++i) {
        if (quicktime_stream_read_word(entries + 8 + i * 4) == component)
            return true;
    }

    ROMlib_carbon_ppc_frame request = *call;
    request.words[0] = component;
    if (!carbon_qtstream_component_QTSSMIdle(&request))
        return false;
    entries = (uint8_t*)STARH(visited);
    if (!quicktime_stream_module_word(module, 4, &component))
        return false;
    quicktime_stream_write_word(entries + 8 + count * 4, component);
    quicktime_stream_write_word(entries, count + 1);

    uint32_t link;
    if (!quicktime_stream_module_word(module, 12, &link))
        return false;
    uint32_t checkpoint = link;
    size_t interval = 1, steps = 0;
    while (link) {
        uint32_t next;
        if (!quicktime_stream_module_word(link, 0, &next))
            return false;
        if (link != incoming) {
            uint32_t peer, neighbor;
            if (!quicktime_stream_module_word(link, 20, &peer) ||
                !quicktime_stream_module_word(peer, 24, &neighbor) ||
                !quicktime_stream_idle_module(call, neighbor, peer, visited))
                return false;
        }
        link = next;
        if (link && link == checkpoint)
            return false;
        if (++steps == interval) {
            checkpoint = link;
            interval *= 2;
            steps = 0;
        }
    }
    return true;
}

static int carbon_QTSModIdleStream(ROMlib_carbon_ppc_frame* call)
{
    uint32_t registry, stream;
    const int mode = quicktime_stream_module_registry(call, "QTSModIdleStream", 0x11c44, &registry);
    if (mode != 1)
        return mode == 2;
    if (!registry)
        return quicktime_stream_module_result(call, noErr);
    if (!quicktime_stream_module_find_stream(registry, call->words[0], &stream))
        return 0;
    if (!stream)
        return quicktime_stream_module_result(call, noErr);

    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = 8 + 4 * qts_module_idle_capacity;
    allocation.words[1] = 1;
    allocation.words[2] = 0;
    if (!carbon_QTSNewHandle(&allocation))
        return 0;
    if (!allocation.words[0])
        return quicktime_stream_module_result(call, noErr);
    Handle visited = ROMlib_carbon_try_guest_memory(allocation.words[0], 4, 0);
    if (!visited)
        return 0;
    quicktime_stream_write_word((uint8_t*)STARH(visited) + 4, qts_module_idle_capacity);
    const bool done = quicktime_stream_idle_module(call, stream, 0, visited);
    DisposHandle(visited);
    return done && quicktime_stream_module_result(call, noErr);
}

static int carbon_QTSModInsertModule(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSModInsertModule", 0x115c8, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t create = 0;
    uint32_t registry, link, peer;
    if (!cfp_private(&provider, qts_module_registry, &create, 1, &registry))
        return 0;
    if (!registry)
        return quicktime_stream_module_result(call, memFullErr);
    if (!quicktime_stream_module_link(registry, call->words[1], &link))
        return 0;
    if (!link)
        return quicktime_stream_module_result(call, qts_unknown_link);
    if (!quicktime_stream_module_word(link, 20, &peer))
        return 0;
    if (!peer)
        return quicktime_stream_module_result(call, qts_unknown_link);

    _Alignas(4) uint32_t inserted = 0, toward_link = 0, toward_peer = 0;
    const uint32_t arguments[] = {registry, call->words[0], US_TO_SYN68K(&inserted)};
    uint32_t status;
    if (!cfp_private(&provider, 0x10e04, arguments, NELEM(arguments), &status))
        return 0;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint32_t link_type, peer_type;
    if (!quicktime_stream_module_word(link, 8, &link_type) ||
        !quicktime_stream_module_word(peer, 8, &peer_type))
        return 0;
    const uint32_t first[] = {registry, CL(inserted), link_type, US_TO_SYN68K(&toward_peer)};
    const uint32_t second[] = {registry, CL(inserted), peer_type, US_TO_SYN68K(&toward_link)};
    if (!cfp_private(&provider, 0x1095c, first, NELEM(first), &status) ||
        (!status && !cfp_private(&provider, 0x1095c, second, NELEM(second), &status)))
        return 0;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint8_t* original = ROMlib_carbon_try_guest_memory(link, 24, 1);
    uint8_t* remote = ROMlib_carbon_try_guest_memory(peer, 24, 1);
    uint8_t* left = ROMlib_carbon_try_guest_memory(CL(toward_link), 24, 1);
    uint8_t* right = ROMlib_carbon_try_guest_memory(CL(toward_peer), 24, 1);
    if (!original || !remote || !left || !right)
        return 0;
    quicktime_stream_write_word(original + 20, CL(toward_link));
    quicktime_stream_write_word(left + 20, link);
    quicktime_stream_write_word(remote + 20, CL(toward_peer));
    quicktime_stream_write_word(right + 20, peer);
    return quicktime_stream_module_result(call, noErr);
}

static int carbon_QTSModRemoveModule(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSModRemoveModule", 0x116ec, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t create = 0;
    uint32_t registry, module, count;
    if (!cfp_private(&provider, qts_module_registry, &create, 1, &registry))
        return 0;
    if (!registry)
        return quicktime_stream_module_result(call, memFullErr);
    if (!quicktime_stream_module_find_stream(registry, call->words[0], &module))
        return 0;
    if (!module)
        return quicktime_stream_module_result(call, qts_unknown_link);
    if (!quicktime_stream_module_word(module, 8, &count))
        return 0;
    if (count > 2)
        return ROMlib_carbon_invoke_frame(provider.function, call);
    if (count == 2) {
        uint32_t left, right, left_type, right_type, left_peer, right_peer;
        if (!quicktime_stream_module_word(module, 12, &left) ||
            !quicktime_stream_module_word(left, 0, &right) ||
            !quicktime_stream_module_word(left, 8, &left_type) ||
            !quicktime_stream_module_word(right, 8, &right_type))
            return 0;
        if ((left_type ^ right_type) & 0x80000000u)
            return ROMlib_carbon_invoke_frame(provider.function, call);
        if (!quicktime_stream_module_word(left, 20, &left_peer) ||
            !quicktime_stream_module_word(right, 20, &right_peer))
            return 0;
        uint8_t* first = ROMlib_carbon_try_guest_memory(left, 24, 1);
        uint8_t* second = ROMlib_carbon_try_guest_memory(right, 24, 1);
        uint8_t* first_peer = left_peer ? ROMlib_carbon_try_guest_memory(left_peer, 24, 1) : NULL;
        uint8_t* second_peer = right_peer ? ROMlib_carbon_try_guest_memory(right_peer, 24, 1) : NULL;
        if (!first || !second || !first_peer || !second_peer)
            return 0;
        quicktime_stream_write_word(first_peer + 20, right_peer);
        quicktime_stream_write_word(second_peer + 20, left_peer);
        quicktime_stream_write_word(first + 20, 0);
        quicktime_stream_write_word(second + 20, 0);
    }
    const uint32_t arguments[] = {registry, module, call->words[1]};
    return cfp_private(&provider, 0x10f98, arguments, NELEM(arguments), NULL) &&
           quicktime_stream_module_result(call, noErr);
}

static int carbon_QTSModDestroyStream(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference provider;
    const int mode = quicktime_stream_buffer_reference(call, "QTSModDestroyStream", 0x11320, &provider);
    if (mode != 1)
        return mode == 2;
    const uint32_t create = 0;
    uint32_t registry, link;
    if (!cfp_private(&provider, qts_module_registry, &create, 1, &registry))
        return 0;
    if (!registry)
        return quicktime_stream_module_result(call, noErr);
    if (!quicktime_stream_module_link(registry, call->words[0], &link))
        return 0;
    if (!link)
        return quicktime_stream_module_result(call, noErr);

    uint32_t module, component = 0;
    const bool recursive = call->words[1] & 1;
    if (!quicktime_stream_module_word(link, 24, &module) ||
        (!recursive && !quicktime_stream_module_word(module, 4, &component)))
        return 0;

    ROMlib_carbon_ppc_frame allocation = *call;
    allocation.words[0] = 8 + 4 * qts_module_idle_capacity;
    allocation.words[1] = qts_clear_memory;
    allocation.words[2] = 0;
    if (!carbon_QTSNewHandle(&allocation))
        return 0;
    if (!allocation.words[0])
        return quicktime_stream_module_result(call, noErr);
    Handle visited = ROMlib_carbon_try_guest_memory(allocation.words[0], 4, 0);
    if (!visited)
        return 0;
    uint8_t* entries = (uint8_t*)STARH(visited);
    quicktime_stream_write_word(entries + 4, qts_module_idle_capacity);
    if (!recursive) {
        quicktime_stream_write_word(entries, 1);
        quicktime_stream_write_word(entries + 8, component);
    }
    const uint32_t arguments[] = {registry, recursive ? module : link, call->words[1], allocation.words[0]};
    const bool done = cfp_private(&provider, recursive ? 0x114ac : 0x11438, arguments, NELEM(arguments), NULL);
    DisposHandle(visited);
    return done && quicktime_stream_module_result(call, noErr);
}

#endif
