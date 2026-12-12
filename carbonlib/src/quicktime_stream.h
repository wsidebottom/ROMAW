/*+===================================================================
  File:      quicktime_stream.h

  Summary:   Native QuickTime streaming record operations.

  Origin:    QTStreamLib from Mac OS 9.2.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_QUICKTIME_STREAM_H
#define ROMAW_CARBON_QUICKTIME_STREAM_H

#include "Gestalt.h"

static int quicktime_stream_fallback(const char* name, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    return ROMlib_carbon_load_reference("QTStreamLib", name, &reference) &&
           ROMlib_carbon_invoke_frame(reference.function, call);
}

static uint32_t quicktime_stream_read_word(const void* address)
{
    uint32_t word;
    memcpy(&word, address, sizeof word);
    return CL(word);
}

static void quicktime_stream_write_word(void* destination, uint32_t word)
{
    word = CL(word);
    memcpy(destination, &word, sizeof word);
}

static int carbon_QTSMessageLength(ROMlib_carbon_ppc_frame* call)
{
    uint32_t node = call->words[0];
    uint32_t checkpoint = node;
    uint32_t length = 0;
    size_t interval = 1;
    size_t steps = 0;

    while (node) {
        const uint8_t* message = ROMlib_carbon_try_guest_memory(node, 20, 0);
        if (!message)
            return quicktime_stream_fallback("QTSMessageLength", call);

        length += quicktime_stream_read_word(message + 16) - quicktime_stream_read_word(message + 12);
        node = quicktime_stream_read_word(message + 8);

        /* A repeated link cannot occur in a valid message chain. */
        if (node && node == checkpoint) {
            call->words[0] = 0;
            return 1;
        }
        if (++steps == interval) {
            checkpoint = node;
            interval *= 2;
            steps = 0;
        }
    }

    call->words[0] = length;
    return 1;
}

static int carbon_QTSStreamBufferDataInfo(ROMlib_carbon_ppc_frame* call)
{
    const uint8_t* buffer = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 48, 0) : NULL;
    uint8_t* start = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
    uint8_t* length = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!buffer || (call->words[1] && !start) || (call->words[2] && !length))
        return quicktime_stream_fallback("QTSStreamBufferDataInfo", call);
    if (!start && !length)
        return 1;

    const uint32_t address = quicktime_stream_read_word(buffer + 44);
    const uint8_t* range = address ? ROMlib_carbon_try_guest_memory(address, 8, 0) : NULL;
    if (!range)
        return quicktime_stream_fallback("QTSStreamBufferDataInfo", call);

    if (start)
        quicktime_stream_write_word(start, quicktime_stream_read_word(range + 4));
    if (length)
        quicktime_stream_write_word(length, quicktime_stream_read_word(range + 4) - quicktime_stream_read_word(range));
    return 1;
}

static int carbon_QTSStatHelperResetIter(ROMlib_carbon_ppc_frame* call)
{
    /* The Classic statistics helper record uses two-byte alignment. */
    const uint32_t helper = call->words[0];
    uint8_t* record = helper ? ROMlib_carbon_try_guest_memory(helper, 42, 1) : NULL;
    if (!record)
        return quicktime_stream_fallback("QTSStatHelperResetIter", call);

    memset(record + 26, 0, 16);
    call->words[0] = 0;
    return 1;
}

enum {
    qts_clear_memory = 1,
    qts_no_temporary_memory = 2,
    qts_prefer_temporary_memory = 4,
    qts_no_system_memory = 8,
    qts_prefer_system_memory = 16,
    qts_used_temporary_memory = 1,
    qts_used_system_memory = 2,
    qts_application_heap_reserve = 0x19000,
    qts_minimum_temporary_heap = 0x10000,
};

static bool quicktime_stream_application_has_room(uint32_t bytes)
{
    return bytes <= INT32_MAX && (uint32_t)FreeMem() > bytes + qts_application_heap_reserve;
}

static int quicktime_stream_allocated(ROMlib_carbon_ppc_frame* call, const void* block)
{
    if (!block && MemError() == noErr)
        ROMlib_carbon_LMSetMemErr(memFullErr);
    call->words[0] = block ? US_TO_SYN68K(block) : 0;
    return 1;
}

static Ptr quicktime_stream_system_pointer(Size bytes, bool clear, void* output)
{
    Ptr block = _NewPtr_flags(bytes, TRUE, clear);
    if (!block)
        return NULL;

    ROMlib_carbon_ppc_frame reserve = {0};
    if (!carbon_os_companion_EnoughSystemHeapSlop(&reserve) || !reserve.words[0]) {
        DisposPtr(block);
        ROMlib_carbon_LMSetMemErr(memFullErr);
        return NULL;
    }
    if (output)
        quicktime_stream_write_word(output, qts_used_system_memory);
    return block;
}

static int carbon_QTSNewPtr(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t bytes = call->words[0];
    const uint32_t flags = call->words[1];
    void* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (call->words[2] && !output)
        return quicktime_stream_fallback("QTSNewPtr", call);
    if (output)
        quicktime_stream_write_word(output, 0);
    if (bytes > INT32_MAX)
        return quicktime_stream_allocated(call, NULL);

    const bool clear = (flags & qts_clear_memory) != 0;
    Ptr block = flags & qts_prefer_system_memory ? quicktime_stream_system_pointer(bytes, clear, output) : NULL;
    if (!block && quicktime_stream_application_has_room(bytes))
        block = _NewPtr_flags(bytes, FALSE, clear);
    if (!block && !(flags & (qts_no_system_memory | qts_prefer_system_memory)))
        block = quicktime_stream_system_pointer(bytes, clear, output);
    return quicktime_stream_allocated(call, block);
}

static Handle quicktime_stream_temporary_handle(Size bytes, bool clear, void* output)
{
    if (TempFreeMem() <= qts_minimum_temporary_heap)
        return NULL;

    OSErr error = 0;
    Handle block = TempNewHandle(bytes, &error);
    if (block && clear && bytes) {
        HLock(block);
        memset(STARH(block), 0, bytes);
        HUnlock(block);
    }
    if (block && output)
        quicktime_stream_write_word(output, qts_used_temporary_memory);
    return block;
}

static int carbon_QTSNewHandle(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t bytes = call->words[0];
    const uint32_t flags = call->words[1];
    void* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (call->words[2] && !output)
        return quicktime_stream_fallback("QTSNewHandle", call);
    if (output)
        quicktime_stream_write_word(output, 0);
    if (bytes > INT32_MAX)
        return quicktime_stream_allocated(call, NULL);

    LONGINT attributes = 0;
    const bool temporary = !Gestalt(gestaltOSAttr, &attributes) && ((uint32_t)CL(attributes) & 0x20);
    const bool clear = (flags & qts_clear_memory) != 0;
    Handle block = temporary && (flags & qts_prefer_temporary_memory) ?
                       quicktime_stream_temporary_handle(bytes, clear, output) : NULL;
    if (!block && quicktime_stream_application_has_room(bytes))
        block = _NewHandle_flags(bytes, FALSE, clear);
    if (!block && temporary && !(flags & qts_no_temporary_memory))
        block = quicktime_stream_temporary_handle(bytes, clear, output);
    return quicktime_stream_allocated(call, block);
}


enum {
    qts_lookup_ready_presentation = 0xbdb4,
    qts_lookup_presentation = 0xbe90,
    qts_lookup_stream_owner = 0xbf30,
    qts_presentation_registry = 0x4ac8,
    qts_no_presentation_component = -0x1519,
    qts_lookup_code_size = 0x27c18,
    qts_lookup_toc_size = 0x3bc8,
};

static bool quicktime_stream_unlink_record(const ROMlib_carbon_reference* provider, uint32_t worker, uint32_t address)
{
    const uint32_t create = 0;
    uint32_t registry;
    if (!cfp_private(provider, worker, &create, 1, &registry))
        return false;
    if (!registry)
        return true;

    void* link = ROMlib_carbon_try_guest_memory(registry, 4, 1);
    if (!link)
        return false;
    uint32_t current = quicktime_stream_read_word(link), checkpoint = current;
    size_t interval = 1, steps = 0;
    while (current) {
        void* node = ROMlib_carbon_try_guest_memory(current, 4, 1);
        if (!node)
            return false;
        const uint32_t next = quicktime_stream_read_word(node);
        if (current == address) {
            quicktime_stream_write_word(link, next);
            return true;
        }
        link = node;
        current = next;
        if (current && current == checkpoint)
            return false;
        if (++steps == interval) {
            checkpoint = current;
            interval *= 2;
            steps = 0;
        }
    }
    return true;
}

static bool quicktime_stream_walk_records(uint32_t current, uint32_t id,
                                          unsigned key_offset, uint32_t* record)
{
    uint32_t checkpoint = current;
    size_t interval = 1;
    size_t steps = 0;
    *record = 0;
    while (current) {
        const uint8_t* item = ROMlib_carbon_try_guest_memory(current, key_offset + 4, 0);
        if (!item)
            return false;
        if (quicktime_stream_read_word(item + key_offset) == id) {
            *record = current;
            return true;
        }
        current = quicktime_stream_read_word(item);
        if (current && current == checkpoint)
            return true;
        if (++steps == interval) {
            checkpoint = current;
            interval *= 2;
            steps = 0;
        }
    }
    return true;
}

static bool quicktime_stream_find_record(const ROMlib_carbon_reference* reference, uint32_t worker,
                                         uint32_t id, unsigned key_offset, uint32_t* record)
{
    const uint32_t create = 0;
    uint32_t registry;
    if (!cfp_private(reference, worker, &create, 1, &registry))
        return false;
    const uint8_t* head = registry ? ROMlib_carbon_try_guest_memory(registry, 4, 0) : NULL;
    if (registry && !head)
        return false;

    return quicktime_stream_walk_records(head ? quicktime_stream_read_word(head) : 0, id,
                                         key_offset, record);
}

static bool quicktime_stream_find_presentation(const ROMlib_carbon_reference* reference, uint32_t id,
                                               bool require_component, uint32_t* record, uint32_t* status)
{
    if (!quicktime_stream_find_record(reference, qts_presentation_registry, id, 4, record))
        return false;
    *status = (uint32_t)(int32_t)paramErr;
    if (*record) {
        const uint8_t* item = ROMlib_carbon_try_guest_memory(*record, 12, 0);
        if (!item)
            return false;
        *status = require_component && !quicktime_stream_read_word(item + 8) ?
                      (uint32_t)(int32_t)qts_no_presentation_component : 0;
    }
    return true;
}

static int quicktime_stream_lookup(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                  uint32_t worker, uint32_t* record, uint32_t* status)
{
    *record = 0;
    if (!call->words[0]) {
        *status = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &reference))
        return 0;
    if (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
        reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size)
        return ROMlib_carbon_invoke_frame(reference.function, call) ? 2 : 0;

    if (worker != qts_lookup_stream_owner) {
        if (quicktime_stream_find_presentation(&reference, call->words[0], worker == qts_lookup_ready_presentation,
                                               record, status))
            return 1;
        return ROMlib_carbon_invoke_frame(reference.function, call) ? 2 : 0;
    }

    _Alignas(4) uint32_t result = 0;
    const uint32_t arguments[] = {call->words[0], US_TO_SYN68K(&result)};
    if (!cfp_private(&reference, worker, arguments, NELEM(arguments), status))
        return 0;
    *status = (uint32_t)(int32_t)(int16_t)*status;
    *record = CL(result);
    return 1;
}

static int quicktime_stream_get_field(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                     uint32_t worker, uint32_t field, bool direct)
{
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, worker, &record, &status);
    if (lookup != 1)
        return lookup == 2;

    uint32_t value = 0;
    if (!status) {
        const void* source = ROMlib_carbon_try_guest_memory(record, field + 4, 0);
        if (!source)
            return quicktime_stream_fallback(name, call);
        value = quicktime_stream_read_word((const uint8_t*)source + field);
        if (!direct) {
            void* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
            if (!output)
                return quicktime_stream_fallback(name, call);
            quicktime_stream_write_word(output, value);
        }
    }
    call->words[0] = direct ? value : status;
    return 1;
}

#define QTS_FIELD_READER(name, entry, worker, field, direct)                               \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                     \
        return quicktime_stream_get_field(call, #name, entry, worker, field, direct);       \
    }

QTS_FIELD_READER(QTSGetStreamPresentation, 0xb1cc, qts_lookup_stream_owner, 4, true)
QTS_FIELD_READER(QTSPresGetNumStreams, 0xb11c, qts_lookup_presentation, 0x24, true)
QTS_FIELD_READER(QTSPresGetTimeBase, 0x92a4, qts_lookup_ready_presentation, 0x44, false)
QTS_FIELD_READER(QTSPresGetTimeScale, 0x92e8, qts_lookup_ready_presentation, 0x48, false)
QTS_FIELD_READER(QTSPresGetFlags, 0x9260, qts_lookup_ready_presentation, 0x40, false)
QTS_FIELD_READER(QTSPresGetStatusHandler, 0x9990, qts_lookup_presentation, 0xc2, false)
QTS_FIELD_READER(QTSPresGetConductor, 0xc268, qts_lookup_presentation, 8, true)
QTS_FIELD_READER(QTSPresGetPreferredRate, 0xb27c, qts_lookup_ready_presentation, 0x9e, false)

#undef QTS_FIELD_READER

static int quicktime_stream_notification(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry, bool write)
{
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;

    if (!status) {
        uint8_t* presentation = ROMlib_carbon_try_guest_memory(record, 0x3c, write);
        if (!presentation)
            return quicktime_stream_fallback(name, call);
        if (write) {
            quicktime_stream_write_word(presentation + 0x34, call->words[1]);
            quicktime_stream_write_word(presentation + 0x38, call->words[2]);
        } else {
            void* procedure = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 4, 1) : NULL;
            void* reference = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
            if (!procedure || !reference)
                return quicktime_stream_fallback(name, call);
            quicktime_stream_write_word(procedure, quicktime_stream_read_word(presentation + 0x34));
            quicktime_stream_write_word(reference, quicktime_stream_read_word(presentation + 0x38));
        }
    }
    call->words[0] = status;
    return 1;
}

static int carbon_QTSPresGetNotificationProc(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_notification(call, "QTSPresGetNotificationProc", 0x9758, false);
}

static int carbon_QTSPresSetNotificationProc(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_notification(call, "QTSPresSetNotificationProc", 0x9704, true);
}


static int carbon_QTSPresGetIndStream(ROMlib_carbon_ppc_frame* call)
{
    uint32_t record, status;
    const char* name = "QTSPresGetIndStream";
    const int lookup = quicktime_stream_lookup(call, name, 0xb160, qts_lookup_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;

    uint32_t stream = 0;
    if (!status) {
        const uint8_t* list = ROMlib_carbon_try_guest_memory(record, 0x28, 0);
        if (!list)
            return quicktime_stream_fallback(name, call);
        const uint32_t length = quicktime_stream_read_word(list + 0x24);
        const uint32_t index = call->words[1] == INT32_MAX ? length : call->words[1];
        if (index > 0 && index <= length) {
            const uint32_t handle = quicktime_stream_read_word(list + 0x10);
            const uint32_t stride = quicktime_stream_read_word(list + 0x20);
            const uint8_t* master = handle ? ROMlib_carbon_try_guest_memory(handle, 4, 0) : NULL;
            const uint32_t table = master ? quicktime_stream_read_word(master) : 0;
            const uint64_t offset = (uint64_t)(index - 1) * stride;
            if (!table || stride != 4 || offset > UINT32_MAX - table)
                return quicktime_stream_fallback(name, call);
            const uint8_t* element = ROMlib_carbon_try_guest_memory(table + (uint32_t)offset, 4, 0);
            if (!element)
                return quicktime_stream_fallback(name, call);
            stream = quicktime_stream_read_word(element);
        }
    }
    call->words[0] = stream;
    return 1;
}


enum quicktime_stream_component_lookup {
    qts_component_presentation,
    qts_component_stream,
    qts_component_count,
};

static int quicktime_stream_send_component(ROMlib_carbon_ppc_frame* call, uint32_t component,
                                           int16_t selector, uint64_t layout, bool count)
{
    ROMlib_carbon_ppc_frame message = *call;
    message.words[0] = component;
    const int handled = carbon_component_message(&message, selector, layout);
    if (handled)
        call->words[0] = count ? message.words[0] : (uint32_t)(int32_t)(int16_t)message.words[0];
    return handled;
}

static int quicktime_stream_component(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                      int16_t selector, uint64_t layout, enum quicktime_stream_component_lookup kind)
{
    const uint32_t id = call->words[0], stream = call->words[1];
    const bool check_stream = kind != qts_component_presentation && stream;
    uint32_t record = 0, status = paramErr;
    int lookup = 1;
    if (check_stream) {
        ROMlib_carbon_reference reference;
        if (!ROMlib_carbon_load_reference("QTStreamLib", name, &reference))
            return 0;
        if (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
            reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size)
            return ROMlib_carbon_invoke_frame(reference.function, call);

        _Alignas(4) uint32_t result = 0;
        const uint32_t arguments[] = {id, stream, US_TO_SYN68K(&result)};
        if (!cfp_private(&reference, 0xbe00, arguments, NELEM(arguments), &status))
            return 0;
        record = CL(result);
    }
    else
        lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;

    if ((int16_t)status) {
        call->words[0] = kind == qts_component_count ? 0 : (uint32_t)(int32_t)(int16_t)status;
        return 1;
    }

    const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 12, 0) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    if (!ROMlib_component_can_dispatch(component))
        return quicktime_stream_fallback(name, call);

    return quicktime_stream_send_component(call, component, selector, layout, kind == qts_component_count);
}

static int quicktime_stream_state(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                  int16_t selector, uint64_t layout, uint32_t field, unsigned first_size,
                                  unsigned second_size, bool set)
{
    if (call->words[1])
        return quicktime_stream_component(call, name, entry, selector, layout, qts_component_stream);

    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, field + first_size + second_size, set) : NULL;
    if (!state)
        return quicktime_stream_fallback(name, call);
    if (set) {
        const uint32_t component = quicktime_stream_read_word(state + 8);
        if (!ROMlib_component_can_dispatch(component))
            return quicktime_stream_fallback(name, call);
        state[field] = (uint8_t)call->words[2];
        return quicktime_stream_send_component(call, component, selector, layout, false);
    }

    void* first = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], first_size, 1) : NULL;
    void* second = second_size && call->words[3] ?
                       ROMlib_carbon_try_guest_memory(call->words[3], second_size, 1) : NULL;
    if (!first || (second_size && !second))
        return quicktime_stream_fallback(name, call);
    memmove(first, state + field, first_size);
    if (second_size)
        memmove(second, state + field + first_size, second_size);
    call->words[0] = 0;
    return 1;
}

#define CARBON_QTS_STATE(name, offset, index, selector, layout, field, first, second, set)                   \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                                  \
    {                                                                                                       \
        return quicktime_stream_state(call, #name, offset, selector, layout, field, first, second, set);    \
    }
#define CARBON_QTS_COMPONENT(name, offset, index, selector, layout, lookup)                               \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                               \
    {                                                                                                    \
        return quicktime_stream_component(call, #name, offset, selector, layout, qts_component_##lookup); \
    }
#include "quicktime_stream_components.h"
#undef CARBON_QTS_COMPONENT
#undef CARBON_QTS_STATE


enum quicktime_stream_render_value {
    qts_render_words,
    qts_render_matrix,
    qts_render_color,
    qts_render_volumes,
};

static int quicktime_stream_set_rendering(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                          int16_t selector, uint64_t layout, uint32_t field,
                                          enum quicktime_stream_render_value value)
{
    if (call->words[1])
        return quicktime_stream_component(call, name, entry, selector, layout, qts_component_stream);

    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0xc7, 1) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    /* The original also updates an auxiliary presenter when it is active. */
    if (!state || (state[0xc6] && quicktime_stream_read_word(state + 0xc2)) ||
        !ROMlib_component_can_dispatch(component))
        return quicktime_stream_fallback(name, call);

    if (value == qts_render_words) {
        quicktime_stream_write_word(state + field, call->words[2]);
        quicktime_stream_write_word(state + field + 4, call->words[3]);
    }
    else if (value == qts_render_volumes) {
        const uint16_t channels[] = {CW((uint16_t)call->words[2]), CW((uint16_t)call->words[3])};
        memcpy(state + field, channels, sizeof channels);
    }
    else {
        const bool matrix = value == qts_render_matrix;
        const uint32_t address = call->words[matrix ? 2 : 3];
        const size_t size = matrix ? 36 : 6;
        const void* input = address ? ROMlib_carbon_try_guest_memory(address, size, 0) : NULL;
        if (!input)
            return quicktime_stream_fallback(name, call);
        if (!matrix) {
            const uint16_t mode = CW((uint16_t)call->words[2]);
            memcpy(state + field, &mode, sizeof mode);
            field += sizeof mode;
        }
        memmove(state + field, input, size);
    }

    return quicktime_stream_send_component(call, component, selector, layout, false);
}

#define QTS_RENDER_SETTER(name, entry, selector, layout, field, value)                                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                                  \
    {                                                                                                       \
        return quicktime_stream_set_rendering(call, #name, entry, selector, layout, field, qts_render_##value); \
    }

QTS_RENDER_SETTER(QTSPresSetDimensions, 0xb9a4, 0x706, 0444, 0x4c, words)
QTS_RENDER_SETTER(QTSPresSetMatrix, 0xb804, 0x704, 044, 0x54, matrix)
QTS_RENDER_SETTER(QTSPresSetGWorld, 0xb570, 0x700, 0444, 0x78, words)
QTS_RENDER_SETTER(QTSPresSetGraphicsMode, 0xbaf8, 0x708, 0424, 0x84, color)
QTS_RENDER_SETTER(QTSPresSetVolumes, 0xbc60, 0x800, 0422, 0x8c, volumes)

#undef QTS_RENDER_SETTER

static int quicktime_stream_set_playback(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                         bool flags)
{
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    const uint32_t field = flags ? 0x40 : 0x9e;
    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, field + 4, 1) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    if (!ROMlib_component_can_dispatch(component))
        return quicktime_stream_fallback(name, call);

    ROMlib_carbon_ppc_frame message = *call;
    const uint32_t value = call->words[1];
    if (flags) {
        const uint32_t mask = call->words[2];
        quicktime_stream_write_word(state + field, (quicktime_stream_read_word(state + field) & ~mask) | (value & mask));
        message.words[1] = 0;
        if (!quicktime_stream_send_component(&message, component, 0x516, 04, false))
            return 0;
        call->words[0] = 0;
        return 1;
    }

    if (!quicktime_stream_send_component(&message, component, 0x509, 044, true))
        return 0;
    if (!message.words[0]) {
        ROMlib_carbon_reference reference;
        uint32_t updated = 0;
        if (ROMlib_carbon_probe_reference("QTStreamLib", name, &reference) && reference.code_offset == entry &&
            reference.code_size == qts_lookup_code_size && reference.toc_offset == 0 &&
            reference.toc_size == qts_lookup_toc_size &&
            quicktime_stream_find_presentation(&reference, call->words[0], true, &updated, &status) &&
            !status && updated == record) {
            state = ROMlib_carbon_try_guest_memory(updated, field + 4, 1);
            if (state)
                quicktime_stream_write_word(state + field, value);
        }
    }
    call->words[0] = (uint32_t)(int32_t)(int16_t)message.words[0];
    return 1;
}

static int carbon_QTSPresSetFlags(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_set_playback(call, "QTSPresSetFlags", 0x91d4, true);
}

static int carbon_QTSPresSetPreferredRate(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_set_playback(call, "QTSPresSetPreferredRate", 0xb210, false);
}


static int quicktime_stream_worker(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                   uint32_t worker, const uint32_t* arguments, unsigned count)
{
    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &reference))
        return 0;
    if (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
        reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    uint32_t result;
    if (!cfp_private(&reference, worker, arguments, count, &result))
        return 0;
    call->words[0] = (uint32_t)(int32_t)(int16_t)result;
    return 1;
}

static int quicktime_stream_construct(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                      uint32_t type, uint32_t data, uint32_t data_extent, const uint8_t* params,
                                      uint32_t destination)
{
    uint8_t* output = destination ? ROMlib_carbon_try_guest_memory(destination, 4, 1) : NULL;
    if (!output || !params) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    const uint32_t flags = quicktime_stream_read_word(params + 8);
    if (!(flags & 0x30000)) {
        quicktime_stream_write_word(output, 0);
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_load_reference("QTStreamLib", name, &reference))
        return 0;
    if (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
        reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size)
        return ROMlib_carbon_invoke_frame(reference.function, call);

    if (!cfp_native_frame(carbon_quicktime_trap_EnterMovies, NULL, 0, NULL))
        return 0;
    quicktime_stream_write_word(output, 0);
    _Alignas(4) uint32_t result = 0;
    const uint32_t create[] = {US_TO_SYN68K(&result), flags};
    uint32_t status;
    if (!cfp_private(&reference, 0x7b5c, create, NELEM(create), &status))
        return 0;
    const uint32_t record = CL(result);
    uint32_t id = 0;
    if (!(int16_t)status) {
        uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0x112, 1) : NULL;
        if (!state)
            status = memFullErr;
        else {
            id = quicktime_stream_read_word(state + 4);
            quicktime_stream_write_word(state + 0x34, quicktime_stream_read_word(params + 20));
            quicktime_stream_write_word(state + 0x38, quicktime_stream_read_word(params + 24));
            const uint32_t defaults = record + 0x4c;
            if (!cfp_private(&reference, 0x3cac, &defaults, 1, NULL))
                return 0;

            const uint32_t edits = quicktime_stream_read_word(params + 4);
            const uint32_t edit_args[] = {edits, record + 0x10e};
            if (edits && !cfp_private(&reference, 0x17990, edit_args, NELEM(edit_args), &status))
                return 0;

            if (!(int16_t)status) {
                const uint32_t media = quicktime_stream_read_word(params + 16);
                const uint32_t media_args[] = {media, defaults};
                if ((media && !cfp_private(&reference, 0x1995c, media_args, NELEM(media_args), NULL)) ||
                    !cfp_private(&reference, 0xc060, &record, 1, NULL))
                    return 0;
                const uint32_t scale = quicktime_stream_read_word(params + 12);
                if (scale)
                    quicktime_stream_write_word(state + 0x48, scale);
                quicktime_stream_write_word(state + 0x40, flags);
                const uint32_t attach[] = {record, type, data, data_extent, flags};
                if (!cfp_private(&reference, 0x7dec, attach, NELEM(attach), &status))
                    return 0;
                const uint32_t finished[] = {record, 0};
                if (!(int16_t)status && !cfp_private(&reference, 0x8a8c, finished, NELEM(finished), NULL))
                    return 0;
            }
        }
    }
    if (!(int16_t)status)
        quicktime_stream_write_word(output, id);
    else if (record) {
        const uint32_t cleanup[] = {record, 0};
        if (!cfp_private(&reference, 0xc0a8, cleanup, NELEM(cleanup), NULL) ||
            !cfp_private(&reference, 0x88fc, &record, 1, NULL))
            return 0;
    }
    call->words[0] = (uint32_t)(int32_t)(int16_t)status;
    return 1;
}

static int carbon_QTSNewPresentationFromData(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[3];
    const uint8_t* params = address ? ROMlib_carbon_try_guest_memory(address, 28, 0) : NULL;
    return quicktime_stream_construct(call, "QTSNewPresentationFromData", 0x79c4, call->words[0], call->words[1],
                                      call->words[2], params, call->words[4]);
}

static int carbon_QTSNewPresentation(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    const uint8_t* input = address ? ROMlib_carbon_try_guest_memory(address, 36, 0) : NULL;
    if (!input) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    _Alignas(32) uint32_t params[7] = {CL(1)};
    memcpy(params + 1, input + 12, 24);
    _Alignas(8) uint32_t extent[] = {0, CL(quicktime_stream_read_word(input + 8))};
    return quicktime_stream_construct(call, "QTSNewPresentation", 0x791c, quicktime_stream_read_word(input),
                                      quicktime_stream_read_word(input + 4), US_TO_SYN68K(extent),
                                      (const uint8_t*)params, call->words[1]);
}

static int carbon_QTSNewPresentationFromFile(ROMlib_carbon_ppc_frame* call)
{
    _Alignas(8) uint32_t location[] = {0, CL(70)};
    const uint32_t address = call->words[1];
    const uint8_t* params = address ? ROMlib_carbon_try_guest_memory(address, 28, 0) : NULL;
    return quicktime_stream_construct(call, "QTSNewPresentationFromFile", 0x7878, TICK("fspc"), call->words[0],
                                      US_TO_SYN68K(location), params, call->words[2]);
}

static int carbon_QTSNewPresentationFromDataRef(ROMlib_carbon_ppc_frame* call)
{
    _Alignas(16) uint32_t location[] = {0, CL(8), CL(call->words[1]), CL(call->words[0])};
    const uint32_t address = US_TO_SYN68K(location);
    const uint32_t params_address = call->words[2];
    const uint8_t* params = params_address ? ROMlib_carbon_try_guest_memory(params_address, 28, 0) : NULL;
    return quicktime_stream_construct(call, "QTSNewPresentationFromDataRef", 0x78c8, TICK("dref"), address + 8,
                                      address, params, call->words[3]);
}

static int carbon_QTSPresPreroll(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[0]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    _Alignas(8) uint32_t time[] = {0, CL(call->words[2])};
    const uint32_t arguments[] = {call->words[0], call->words[1], US_TO_SYN68K(time), call->words[3], call->words[4]};
    return quicktime_stream_worker(call, "QTSPresPreroll", 0xab80, 0xabb4, arguments, NELEM(arguments));
}

static int quicktime_stream_skip_to(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry, bool wide)
{
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0x4c, 0) : NULL;
    const uint8_t* source = wide && call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 8, 0) : NULL;
    if (!state || (wide && !source))
        return quicktime_stream_fallback(name, call);
    const uint32_t high = wide ? quicktime_stream_read_word(source) : 0;
    const uint32_t low = wide ? quicktime_stream_read_word(source + 4) : call->words[1];
    const uint32_t time_base = quicktime_stream_read_word(state + 0x44);
    const uint32_t scale = quicktime_stream_read_word(state + 0x48);
    _Alignas(16) uint32_t time_record[] = {CL(high), CL(low), CL(scale), CL(time_base)};
    const uint32_t address = US_TO_SYN68K(time_record);

    ROMlib_carbon_ppc_frame request = {.words = {time_base, address}};
    if ((int32_t)high < 0 && !carbon_quicktime_trap_SetTimeBaseStartTime(&request))
        return 0;
    request.words[0] = time_base;
    request.words[1] = address;
    if (!carbon_quicktime_trap_SetTimeBaseTime(&request))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_QTSPresSkipTo(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_skip_to(call, "QTSPresSkipTo", 0xaf64, false);
}

static int carbon_QTSPresSkipTo64(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_skip_to(call, "QTSPresSkipTo64", 0xaf98, true);
}

static int carbon_QTSPresNewStream(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t arguments[] = {
        call->words[0], call->words[1], call->words[2], call->words[3], 0, call->words[4], call->words[5],
    };
    return quicktime_stream_worker(call, "QTSPresNewStream", 0xc31c, 0xc348, arguments, NELEM(arguments));
}

static int carbon_QTSDisposeStream(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSDisposeStream";
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, 0xc470, qts_lookup_stream_owner, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }
    const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 12, 0) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    if (!ROMlib_component_can_dispatch(component))
        return quicktime_stream_fallback(name, call);

    ROMlib_carbon_ppc_frame message = *call;
    message.words[1] = call->words[0];
    message.words[2] = call->words[1];
    if (!quicktime_stream_send_component(&message, component, 0x510, 044, false))
        return 0;
    call->words[0] = message.words[0];
    return 1;
}

static int carbon_QTSPresSettingsDialog(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_ppc_frame message = *call;
    message.words[5] = 0;
    message.words[6] = 0;
    const int handled = quicktime_stream_component(&message, "QTSPresSettingsDialog", 0xc858, 0x904, 0444444,
                                                    qts_component_stream);
    if (handled)
        call->words[0] = message.words[0];
    return handled;
}


static bool quicktime_stream_copy_region(uint32_t source, uint8_t* slot, OSErr* status)
{
    OSErr result = noErr;
    uint32_t destination = quicktime_stream_read_word(slot);
    const RgnHandle input = source ? ROMlib_carbon_try_guest_memory(source, 4, 0) : NULL;
    RgnHandle output = destination ? ROMlib_carbon_try_guest_memory(destination, 4, 0) : NULL;
    if ((source && !input) || (destination && !output))
        return false;

    if (status)
        *status = noErr;
    if (!input) {
        if (output) {
            DisposeRgn(output);
            quicktime_stream_write_word(slot, 0);
        }
        return true;
    }
    if (!output) {
        output = NewRgn();
        if (!output) {
            if (status)
                *status = memFullErr;
            return true;
        }
        destination = US_TO_SYN68K(output);
        quicktime_stream_write_word(slot, destination);
    }
    CopyRgn(input, output);
    result = MemError();
    if (result) {
        DisposeRgn(output);
        quicktime_stream_write_word(slot, 0);
    }
    if (status)
        *status = result;
    return true;
}

static int quicktime_stream_clip(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry, bool set)
{
    const uint16_t selector = set ? 0x702 : 0x703;
    if (call->words[1])
        return quicktime_stream_component(call, name, entry, selector, 044, qts_component_stream);

    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, entry, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, set ? 0xc7 : 0x84, set) : NULL;
    if (!state)
        return quicktime_stream_fallback(name, call);
    if (set) {
        const uint32_t component = quicktime_stream_read_word(state + 8);
        if ((state[0xc6] && quicktime_stream_read_word(state + 0xc2)) || !ROMlib_component_can_dispatch(component))
            return quicktime_stream_fallback(name, call);
        if (!quicktime_stream_copy_region(call->words[2], state + 0x80, NULL))
            return quicktime_stream_fallback(name, call);
        return quicktime_stream_send_component(call, component, selector, 044, false);
    }

    uint8_t* output = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], 4, 1) : NULL;
    if (!output || !quicktime_stream_copy_region(quicktime_stream_read_word(state + 0x80), output, NULL))
        return quicktime_stream_fallback(name, call);
    call->words[0] = noErr;
    return 1;
}

static int carbon_QTSPresSetClip(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_clip(call, "QTSPresSetClip", 0xb6c4, true);
}

static int carbon_QTSPresGetClip(ROMlib_carbon_ppc_frame* call)
{
    return quicktime_stream_clip(call, "QTSPresGetClip", 0xb774, false);
}

static int carbon_QTSPresInvalidateRegion(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSPresInvalidateRegion";
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, 0xa7e0, qts_lookup_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0xc6, 0) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    if (!state || quicktime_stream_read_word(state + 0xc2) || !ROMlib_component_can_dispatch(component))
        return quicktime_stream_fallback(name, call);

    if (!quicktime_stream_send_component(call, component, 0x518, 04, true))
        return 0;
    switch (call->words[0]) {
    case 0x80008002:
    case (uint32_t)(int32_t)-0x7fff:
    case (uint32_t)(int32_t)-0x1518:
    case (uint32_t)(int32_t)-0x805: call->words[0] = noErr; break;
    default: call->words[0] = (uint32_t)(int32_t)(int16_t)call->words[0]; break;
    }
    return 1;
}

static int carbon_QTSDisposePresentation(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t id = call->words[0];
    if (!id)
        return 1;

    const char* name = "QTSDisposePresentation";
    uint32_t record, status;
    const int lookup = quicktime_stream_lookup(call, name, 0x8850, qts_lookup_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (status) {
        call->words[0] = status;
        return 1;
    }

    const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 12, 0) : NULL;
    const uint32_t component = state ? quicktime_stream_read_word(state + 8) : 0;
    if (!state || (component && !ROMlib_component_can_dispatch(component)))
        return quicktime_stream_fallback(name, call);

    ROMlib_carbon_reference reference;
    if (!ROMlib_carbon_probe_reference("QTStreamLib", name, &reference) || reference.code_offset != 0x8850 ||
        reference.code_size != qts_lookup_code_size || reference.toc_offset != 0 ||
        reference.toc_size != qts_lookup_toc_size)
        return quicktime_stream_fallback(name, call);

    if (component) {
        if (!quicktime_stream_send_component(call, component, 0x517, 04, true))
            return 0;
        uint32_t current = 0;
        if (!quicktime_stream_find_presentation(&reference, id, false, &current, &status))
            return 0;
        if (status || current != record) {
            call->words[0] = noErr;
            return 1;
        }
    }

    const uint32_t arguments[] = {record, 1};
    if (!cfp_private(&reference, 0xc0a8, arguments, NELEM(arguments), NULL))
        return 0;
    call->words[0] = noErr;
    return 1;
}


/* The 9.2.2 public init/term routines return noErr. The CFM fragment
   initializer owns setup. Three older entry points return the provider's
   unsupported-operation status in this release. */
static int quicktime_stream_classic_status(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t entry,
                                           int16_t status)
{
    ROMlib_carbon_reference reference;
    if (ROMlib_carbon_load_reference("QTStreamLib", name, &reference) &&
        (reference.code_offset != entry || reference.code_size != qts_lookup_code_size ||
         reference.toc_offset != 0 || reference.toc_size != qts_lookup_toc_size))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = (uint32_t)(int32_t)status;
    return 1;
}

#define QTS_CLASSIC_STATUS(name, entry, status)                                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                            \
    {                                                                                 \
        return quicktime_stream_classic_status(call, #name, entry, status);            \
    }

QTS_CLASSIC_STATUS(InitializeQTS, 0x3d8c, noErr)
QTS_CLASSIC_STATUS(TerminateQTS, 0x3d94, noErr)
QTS_CLASSIC_STATUS(QTSPresGetSettings, 0xc904, -0x151d)
QTS_CLASSIC_STATUS(QTSPresSetSettings, 0xc8fc, -0x151d)
QTS_CLASSIC_STATUS(QTSNewSourcer, 0xc6b4, -0x151d)

#undef QTS_CLASSIC_STATUS


static int carbon_QTSPresGetInfo(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSPresGetInfo";
    const uint32_t type = call->words[2];
    if ((!call->words[0] && type == TICK("satm")) || type == TICK("mstd") || type == TICK("nstd") ||
        type == TICK("iatm"))
        return quicktime_stream_fallback(name, call);
    if (type != TICK("elst"))
        return quicktime_stream_component(call, name, 0x9438, 0x514, 0444, qts_component_stream);

    uint32_t record, status;
    if (call->words[1] || !call->words[0]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    const int lookup = quicktime_stream_lookup(call, name, 0x9438, qts_lookup_ready_presentation, &record, &status);
    if (lookup != 1)
        return lookup == 2;
    if (!status) {
        const uint8_t* state = record ? ROMlib_carbon_try_guest_memory(record, 0x112, 0) : NULL;
        uint8_t* output = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], 4, 1) : NULL;
        if (!state || !output)
            return quicktime_stream_fallback(name, call);
        quicktime_stream_write_word(output, quicktime_stream_read_word(state + 0x10e));
    }
    call->words[0] = status;
    return 1;
}

static int carbon_QTSPresSetInfo(ROMlib_carbon_ppc_frame* call)
{
    const char* name = "QTSPresSetInfo";
    const uint32_t type = call->words[2];
    if (!call->words[0] && !call->words[1]) {
        call->words[0] = (uint32_t)(int32_t)paramErr;
        return 1;
    }
    if (type == TICK("elst") || type == TICK("logi"))
        return quicktime_stream_fallback(name, call);
    return quicktime_stream_component(call, name, 0x932c, 0x513, 0444, qts_component_stream);
}

#endif
