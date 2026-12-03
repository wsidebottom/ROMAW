/*+===================================================================
  File:      dictionary_records.h

  Summary:   Stores and retrieves records in native ROMAW dictionaries.

  Classes:   None.

  Functions: Static DictionaryMgrLib record exports.

  Origin:    Dictionary.h from Universal Interfaces 3.4.2 and the
             ROMAW dictionary access method.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DICTIONARY_RECORDS_H
#define ROMAW_CARBON_DICTIONARY_RECORDS_H

enum {
    dcm_missing_record = -7108,
    dcm_duplicate_record = -7109,
    dcm_bad_key = -7115,
    dcm_journal_header_size = 16,
    dcm_record_header_size = 16,
};

typedef struct dcm_record {
    struct dcm_record* next;
    uint32_t id, tag, key_size;
    AEDesc data;
    Byte key[];
} dcm_record;

struct dcm_record_store {
    dcm_record* first;
    uint32_t next_id;
    uint32_t count;
    LONGINT start;
    LONGINT end;
};

static void dcm_free_record(dcm_record* record)
{
    C_AEDisposeDesc(&record->data);
    free(record);
}

static void dcm_clear_records(dcm_record_store* store)
{
    while (store->first) {
        dcm_record* record = store->first;
        store->first = record->next;
        dcm_free_record(record);
    }
    store->count = 0;
}

static void dcm_free_record_store(dcm_record_store* store)
{
    if (store) {
        dcm_clear_records(store);
        free(store);
    }
}

static OSErr dcm_read_exact(int16_t file, Ptr bytes, LONGINT length)
{
    LONGINT amount = length;
    const OSErr status = FSRead(file, &amount, bytes);
    return status ? status : amount == length ? noErr : eofErr;
}

static OSErr dcm_decode_record(const Byte* bytes, uint32_t length, dcm_record** result, uint32_t* consumed)
{
    if (length < dcm_record_header_size)
        return dcm_bad_dictionary;
    const uint32_t key_size = font_read32(bytes + 8), flat_size = font_read32(bytes + 12);
    if (key_size > length - dcm_record_header_size || flat_size < 16 ||
        flat_size > length - dcm_record_header_size - key_size)
        return dcm_bad_dictionary;
    const Byte* flat = bytes + dcm_record_header_size + key_size;
    if (font_read32(flat) != TICK("dle2") || font_read32(flat + 12) != flat_size - 16)
        return dcm_bad_dictionary;
    dcm_record* record = calloc(1, sizeof *record + key_size);
    if (!record)
        return memFullErr;
    record->id = font_read32(bytes);
    record->tag = font_read32(bytes + 4);
    record->key_size = key_size;
    memcpy(record->key, bytes + dcm_record_header_size, key_size);
    record->data = (AEDesc){CLC(typeNull), {0}};
    _Alignas(8) AEDesc data = {CLC(typeNull), {0}};
    ROMlib_carbon_ppc_frame request = {.words = {US_TO_SYN68K(flat), US_TO_SYN68K(&data)}};
    ROMlib_carbon_AEUnflattenDesc(&request);
    OSErr status = (int16_t)request.words[0];
    if (!status && DESC_TYPE(&data) != typeAERecord && DESC_TYPE(&data) != typeAEList)
        status = dcm_bad_dictionary;
    if (status) {
        C_AEDisposeDesc(&data);
        free(record);
        return status;
    }
    record->data = data;
    *result = record;
    *consumed = dcm_record_header_size + key_size + flat_size;
    return noErr;
}

static OSErr dcm_parse_snapshot(dcm_record_store* store, const Byte* bytes, uint32_t length, uint32_t count,
                                uint32_t next_id)
{
    if (length < 4 || font_read32(bytes + length - 4) != TICK("done"))
        return dcm_bad_dictionary;
    dcm_record_store snapshot = {.next_id = next_id};
    dcm_record** tail = &snapshot.first;
    uint32_t offset = 0;
    OSErr status = noErr;
    for (uint32_t i = 0; i < count && !status; ++i) {
        uint32_t consumed;
        status = dcm_decode_record(bytes + offset, length - 4 - offset, tail, &consumed);
        if (!status) {
            offset += consumed;
            ++snapshot.count;
            tail = &(*tail)->next;
        }
    }
    if (!status && offset != length - 4)
        status = dcm_bad_dictionary;
    if (status)
        dcm_clear_records(&snapshot);
    else {
        dcm_clear_records(store);
        *store = snapshot;
    }
    return status;
}

static OSErr dcm_load_records(int16_t file, dcm_record_store* store)
{
    LONGINT eof;
    OSErr status = GetEOF(file, &eof);
    if (status)
        return status;
    Byte header[dcm_native_schema_header];
    if ((status = SetFPos(file, fsFromStart, 0)) ||
        (status = dcm_read_exact(file, (Ptr)header, sizeof header)))
        return status;
    if (eof < dcm_native_schema_header || font_read32(header + 76) != TICK("rmdc") || font_read32(header + 80) != 1 ||
        font_read32(header + 96) > (uint32_t)(eof - dcm_native_schema_header))
        return dcm_bad_dictionary;
    LONGINT cursor = dcm_native_schema_header + font_read32(header + 96);
    store->start = cursor;
    store->end = cursor;
    while (eof - cursor >= dcm_journal_header_size) {
        Byte journal[dcm_journal_header_size];
        if ((status = SetFPos(file, fsFromStart, cursor)) ||
            (status = dcm_read_exact(file, (Ptr)journal, sizeof journal)))
            return status;
        const uint32_t length = font_read32(journal + 4);
        if (font_read32(journal) != TICK("rcds") || length < dcm_journal_header_size + 4 ||
            length > (uint32_t)(eof - cursor))
            break;
        const uint32_t payload = length - sizeof journal;
        Ptr block = NewPtr(payload);
        if (!block)
            return memFullErr;
        status = dcm_read_exact(file, block, payload);
        if (!status)
            status = dcm_parse_snapshot(store, (const Byte*)block, payload,
                                        font_read32(journal + 8), font_read32(journal + 12));
        DisposPtr(block);
        if (status)
            return status;
        store->start = cursor;
        cursor += length;
        store->end = cursor;
    }
    return noErr;
}

static uint32_t dcm_flat_size(const AEDesc* desc)
{
    _Alignas(8) AEDesc descriptor = *desc;
    ROMlib_carbon_ppc_frame request = {.words = {US_TO_SYN68K(&descriptor)}};
    ROMlib_carbon_AESizeOfFlattenedDesc(&request);
    return request.words[0];
}

static OSErr dcm_commit_records(dcm_open_file* open)
{
    const dcm_record_store* store = open->changes;
    uint64_t size = dcm_journal_header_size + 4;
    for (const dcm_record* record = store->first; record; record = record->next) {
        const uint32_t flat = dcm_flat_size(&record->data);
        if (!flat)
            return dcm_bad_dictionary;
        size += (uint64_t)dcm_record_header_size + record->key_size + flat;
    }
    if (size > INT32_MAX - store->end)
        return dcm_registry_overflow;
    Ptr buffer = NewPtr(size);
    if (!buffer)
        return memFullErr;
    Byte* bytes = (Byte*)buffer;
    font_store32(bytes, TICK("rcds"));
    font_store32(bytes + 4, size);
    font_store32(bytes + 8, store->count);
    font_store32(bytes + 12, store->next_id);
    Byte* output = bytes + dcm_journal_header_size;
    OSErr status = noErr;
    for (const dcm_record* record = store->first; record && !status; record = record->next) {
        const uint32_t flat = dcm_flat_size(&record->data);
        font_store32(output, record->id);
        font_store32(output + 4, record->tag);
        font_store32(output + 8, record->key_size);
        font_store32(output + 12, flat);
        memcpy(output + dcm_record_header_size, record->key, record->key_size);
        output += dcm_record_header_size + record->key_size;
        _Alignas(8) AEDesc descriptor = record->data;
        ROMlib_carbon_ppc_frame request = {
            .words = {US_TO_SYN68K(&descriptor), US_TO_SYN68K(output), flat, 0},
        };
        ROMlib_carbon_AEFlattenDesc(&request);
        status = (int16_t)request.words[0];
        output += flat;
    }
    if (!status) {
        font_store32(output, TICK("done"));
        const int16_t file = open->write_file;
        status = SetEOF(file, store->end);
        if (!status)
            status = SetFPos(file, fsFromStart, store->end);
        if (!status) {
            status = dcm_write_exact(file, buffer, (LONGINT)size);
            if (status)
                SetEOF(file, store->end);
        }
    }
    DisposPtr(buffer);
    return status;
}

static OSErr dcm_read_committed(dcm_registered_file* entry, dcm_record_store* store)
{
    const dcm_open_file* writer = *dcm_open_slot(entry->writer);
    if (writer)
        return dcm_load_records(writer->write_file, store);
    INTEGER number;
    OSErr status = C_FSpOpenDF(&entry->spec, fsRdPerm, &number);
    if (status)
        return status;
    status = dcm_load_records(CW(number), store);
    FSClose(CW(number));
    return status;
}

static OSErr dcm_write_store(dcm_open_file* open)
{
    if (open->entry->writer != open->token)
        return dcm_permission;
    if (open->changes)
        return noErr;
    dcm_record_store* store = calloc(1, sizeof *store);
    if (!store)
        return memFullErr;
    const OSErr status = dcm_load_records(open->write_file, store);
    if (status)
        dcm_free_record_store(store);
    else
        open->changes = store;
    return status;
}

static const dcm_record_store* dcm_read_store(dcm_open_file* open, dcm_record_store* scratch, OSErr* status)
{
    if (open->changes) {
        *status = noErr;
        return open->changes;
    }
    *status = dcm_read_committed(open->entry, scratch);
    return *status ? NULL : scratch;
}

static bool dcm_record_matches(const dcm_record* record, uint32_t tag, const Byte* key, uint32_t size, uint32_t id)
{
    return (!id || record->id == id) && (tag == typeWildCard || record->tag == tag) &&
           ((!size && id) || (record->key_size == size && (!size || !memcmp(key, record->key, size))));
}

static dcm_record** dcm_record_slot(dcm_record** link, uint32_t tag, const Byte* key, uint32_t size, uint32_t id)
{
    while (*link && !dcm_record_matches(*link, tag, key, size, id))
        link = &(*link)->next;
    return link;
}

static const dcm_record* dcm_find_record(const dcm_record_store* store, uint32_t tag, const Byte* key,
                                        uint32_t size, uint32_t id)
{
    for (const dcm_record* record = store->first; record; record = record->next)
        if (dcm_record_matches(record, tag, key, size, id))
            return record;
    return NULL;
}

static const Byte* dcm_key(const ROMlib_carbon_ppc_frame* call)
{
    const uint32_t size = call->words[2];
    return size && call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], size, 0) : NULL;
}

static const AEDesc* dcm_record_descriptor(uint32_t address)
{
    const AEDesc* descriptor = address ? ROMlib_carbon_try_guest_memory(address, sizeof *descriptor, 0) : NULL;
    return descriptor && (DESC_TYPE(descriptor) == typeAERecord || DESC_TYPE(descriptor) == typeAEList) ? descriptor : NULL;
}

static int carbon_DCMAddRecord(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMAddRecord", dcm_not_open);
    const Byte* key = dcm_key(call);
    const uint32_t size = call->words[2], tag = call->words[1];
    Byte* output = font_output(call->words[6], 4);
    const bool check_only = (uint8_t)call->words[4] != 0;
    const AEDesc* descriptor = dcm_record_descriptor(call->words[5]);
    if (!key || !output || tag == typeWildCard || (!check_only && !descriptor))
        return font_result(call, dcm_bad_key);

    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store;
    if (check_only)
        store = dcm_read_store(open, &scratch, &status);
    else {
        status = dcm_write_store(open);
        store = open->changes;
    }
    if (!status && dcm_find_record(store, tag, key, size, 0))
        status = dcm_duplicate_record;
    dcm_clear_records(&scratch);
    if (status || check_only) {
        font_store32(output, 0);
        return font_result(call, status);
    }

    dcm_record_store* editable = open->changes;
    dcm_record* record = editable->next_id < UINT32_MAX ? calloc(1, sizeof *record + size) : NULL;
    if (!record)
        return font_result(call, memFullErr);
    status = C_AEDuplicateDesc((AEDesc*)descriptor, &record->data);
    if (status) {
        free(record);
        return font_result(call, status);
    }
    record->id = ++editable->next_id;
    record->tag = tag;
    record->key_size = size;
    memcpy(record->key, key, size);
    dcm_record** link = &editable->first;
    while (*link)
        link = &(*link)->next;
    *link = record;
    ++editable->count;
    font_store32(output, record->id);
    return font_result(call, noErr);
}

static int carbon_DCMDeleteRecord(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMDeleteRecord", dcm_not_open);
    const Byte* key = dcm_key(call);
    if (call->words[2] && !key)
        return font_result(call, dcm_bad_key);
    const OSErr status = dcm_write_store(open);
    if (status)
        return font_result(call, status);
    dcm_record** link = dcm_record_slot(&open->changes->first, call->words[1], key, call->words[2], call->words[4]);
    if (!*link)
        return font_result(call, dcm_missing_record);
    dcm_record* record = *link;
    *link = record->next;
    --open->changes->count;
    dcm_free_record(record);
    return font_result(call, noErr);
}

static int carbon_DCMCountRecord(ROMlib_carbon_ppc_frame* call)
{
    dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, "DCMCountRecord", dcm_not_dictionary);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, dcm_registry_param);
    dcm_record_store store = {0};
    const OSErr status = dcm_read_committed(entry, &store);
    if (!status)
        font_store32(output, store.count);
    dcm_clear_records(&store);
    return font_result(call, status);
}

static int carbon_DCMSetFieldData(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMSetFieldData", dcm_not_open);
    const Byte* key = dcm_key(call);
    const AEDesc* replacement = dcm_record_descriptor(call->words[5]);
    if ((call->words[2] && !key) || !replacement)
        return font_result(call, dcm_registry_param);
    OSErr status = dcm_write_store(open);
    if (status)
        return font_result(call, status);
    dcm_record* record = *dcm_record_slot(&open->changes->first, call->words[1], key, call->words[2], call->words[4]);
    if (!record)
        return font_result(call, dcm_missing_record);
    AEDesc data = {CLC(typeNull), {0}};
    status = C_AEDuplicateDesc((AEDesc*)replacement, &data);
    if (!status) {
        C_AEDisposeDesc(&record->data);
        record->data = data;
    }
    return font_result(call, status);
}

static OSErr dcm_copy_fields(const AEDesc* data, const Byte* tags, uint32_t count, AEDesc* output)
{
    if (!count)
        return C_AEDuplicateDesc((AEDesc*)data, output);
    OSErr status = C_AECreateList(NULL, 0, TRUE, output);
    for (uint32_t i = 0; i < count && !status; ++i) {
        const uint32_t tag = font_read32(tags + (size_t)i * 4);
        AEDesc value = {CLC(typeNull), {0}};
        status = C_AEGetKeyDesc((AERecord*)data, tag, typeWildCard, &value);
        if (!status)
            status = C_AEPutKeyDesc(output, tag, &value);
        C_AEDisposeDesc(&value);
    }
    return status;
}

static int carbon_DCMGetFieldData(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMGetFieldData", dcm_not_open);
    const Byte* key = dcm_key(call);
    const uint32_t count = call->words[5];
    const Byte* tags = count && call->words[6] ?
        ROMlib_carbon_try_guest_memory(call->words[6], (size_t)count * 4, 0) : NULL;
    AEDesc* output = font_output(call->words[7], sizeof *output);
    if ((call->words[2] && !key) || (count && !tags) || !output)
        return font_result(call, dcm_registry_param);
    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store = dcm_read_store(open, &scratch, &status);
    const dcm_record* record =
        store ? dcm_find_record(store, call->words[1], key, call->words[2], call->words[4]) : NULL;
    if (!status && !record)
        status = dcm_missing_record;
    AEDesc result = {CLC(typeNull), {0}};
    if (!status)
        status = dcm_copy_fields(&record->data, tags, count, &result);
    if (!status)
        *output = result;
    else
        C_AEDisposeDesc(&result);
    dcm_clear_records(&scratch);
    return font_result(call, status);
}

typedef struct dcm_record_iterator {
    struct dcm_record_iterator* next;
    dcm_record_store matches;
    const dcm_record* cursor;
    uint32_t token;
} dcm_record_iterator;

static dcm_record_iterator* dcm_searches;
static uint32_t dcm_search_serial = 0xe8000000;

static OSErr dcm_key_output(const dcm_record* record, uint32_t capacity, uint32_t actual_address,
                            uint32_t key_address, uint32_t id_address)
{
    if (!record)
        return dcm_missing_record;
    Byte* actual = font_output(actual_address, 4);
    Byte* identity = font_output(id_address, 4);
    if (!actual || !identity)
        return dcm_registry_param;
    font_store32(actual, record->key_size);
    if (record->key_size > capacity)
        return dcm_registry_overflow;
    Byte* key = record->key_size ? font_output(key_address, record->key_size) : NULL;
    if (record->key_size && !key)
        return dcm_registry_param;
    if (key)
        memcpy(key, record->key, record->key_size);
    font_store32(identity, record->id);
    return noErr;
}

static bool dcm_match_tag(const dcm_record* record, uint32_t tag)
{
    return tag == typeWildCard || record->tag == tag;
}

static int carbon_DCMGetRecordSequenceNumber(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMGetRecordSequenceNumber", dcm_not_open);
    const Byte* key = dcm_key(call);
    Byte* output = font_output(call->words[5], 4);
    if ((call->words[2] && !key) || !output)
        return font_result(call, dcm_registry_param);
    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store = dcm_read_store(open, &scratch, &status);
    if (!status) {
        status = dcm_missing_record;
        uint32_t sequence = 0;
        for (const dcm_record* record = store->first; record; record = record->next)
            if (dcm_match_tag(record, call->words[1])) {
                ++sequence;
                if (dcm_record_matches(record, call->words[1], key, call->words[2], call->words[4])) {
                    font_store32(output, sequence);
                    status = noErr;
                    break;
                }
            }
    }
    dcm_clear_records(&scratch);
    return font_result(call, status);
}

static int carbon_DCMGetNthRecord(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMGetNthRecord", dcm_not_open);
    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store = dcm_read_store(open, &scratch, &status);
    if (!status) {
        const dcm_record* selected = NULL;
        uint32_t position = 0;
        for (const dcm_record* record = store->first; record; record = record->next)
            if (dcm_match_tag(record, call->words[1]) && ++position == call->words[2]) {
                selected = record;
                break;
            }
        status = dcm_key_output(selected, call->words[3], call->words[4], call->words[5], call->words[6]);
    }
    dcm_clear_records(&scratch);
    return font_result(call, status);
}

static const dcm_record* dcm_neighbor(const dcm_record_store* store, uint32_t tag, const Byte* key, uint32_t size,
                                      uint32_t id, bool previous)
{
    const bool start = !id && !size;
    const dcm_record* last = NULL;
    bool take_next = start && !previous;
    for (const dcm_record* record = store->first; record; record = record->next) {
        if (!dcm_match_tag(record, tag))
            continue;
        if (take_next)
            return record;
        if (!start && dcm_record_matches(record, tag, key, size, id)) {
            if (previous)
                return last;
            take_next = true;
        }
        last = record;
    }
    return start && previous ? last : NULL;
}

static int dcm_adjacent_record(ROMlib_carbon_ppc_frame* call, bool previous)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, previous ? "DCMGetPrevRecord" : "DCMGetNextRecord", dcm_not_open);
    const Byte* key = dcm_key(call);
    uint32_t id_output;
    if ((call->words[2] && !key) || !ROMlib_carbon_frame_word(call, 8, &id_output))
        return font_result(call, dcm_registry_param);
    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store = dcm_read_store(open, &scratch, &status);
    if (!status) {
        const dcm_record* record =
            dcm_neighbor(store, call->words[1], key, call->words[2], call->words[4], previous);
        status = dcm_key_output(record, call->words[5], call->words[6], call->words[7], id_output);
    }
    dcm_clear_records(&scratch);
    return font_result(call, status);
}

static int carbon_DCMGetNextRecord(ROMlib_carbon_ppc_frame* call)
{
    return dcm_adjacent_record(call, false);
}

static int carbon_DCMGetPrevRecord(ROMlib_carbon_ppc_frame* call)
{
    return dcm_adjacent_record(call, true);
}

enum {
    dcm_method_exact = 0x3d202020,
    dcm_method_prefix = 0x62677774,
    dcm_method_contains = 0x636f6e74,
    dcm_method_suffix = 0x656e6473,
    dcm_method_forward = 0x66747269,
    dcm_method_backward = 0x62747269,
    dcm_bad_find_method = -7118,
};

static bool dcm_find_match(const dcm_record* record, const Byte* key, uint32_t size, uint32_t method)
{
    if (method == dcm_method_forward || method == dcm_method_backward)
        return size >= record->key_size &&
               !memcmp(key + (method == dcm_method_backward ? size - record->key_size : 0),
                       record->key, record->key_size);
    if (size > record->key_size)
        return false;
    switch (method) {
    case dcm_method_exact:
        return size == record->key_size && !memcmp(record->key, key, size);
    case dcm_method_prefix:
        return !memcmp(record->key, key, size);
    case dcm_method_suffix:
        return !memcmp(record->key + record->key_size - size, key, size);
    case dcm_method_contains:
        for (uint32_t offset = 0; offset <= record->key_size - size; ++offset)
            if (!memcmp(record->key + offset, key, size))
                return true;
        break;
    }
    return false;
}

static dcm_record_iterator** dcm_search_slot(uint32_t identifier)
{
    dcm_record_iterator** link = &dcm_searches;
    while (*link && (*link)->token != identifier)
        link = &(*link)->next;
    return link;
}

static OSErr dcm_snapshot_match(const dcm_record* record, const Byte* tags, uint32_t count, dcm_record** output)
{
    dcm_record* snapshot = calloc(1, sizeof *snapshot + record->key_size);
    if (!snapshot)
        return memFullErr;
    snapshot->id = record->id;
    snapshot->tag = record->tag;
    snapshot->key_size = record->key_size;
    snapshot->data = (AEDesc){CLC(typeNull), {0}};
    memcpy(snapshot->key, record->key, record->key_size);
    const OSErr status = count ? dcm_copy_fields(&record->data, tags, count, &snapshot->data) : noErr;
    if (status)
        dcm_free_record(snapshot);
    else
        *output = snapshot;
    return status;
}

static int carbon_DCMFindRecords(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMFindRecords", dcm_not_open);
    uint32_t limit, address;
    if (!ROMlib_carbon_frame_word(call, 8, &limit) || !ROMlib_carbon_frame_word(call, 9, &address))
        return font_result(call, dcm_registry_param);
    Byte* output = font_output(address, 4);
    const Byte* key = dcm_key(call);
    const uint32_t method = call->words[4], count = call->words[5], size = call->words[2];
    const Byte* tags = count && call->words[6] ?
        ROMlib_carbon_try_guest_memory(call->words[6], (size_t)count * 4, 0) : NULL;
    if (!output || !key || (count && !tags))
        return font_result(call, dcm_registry_param);
    font_store32(output, 0);
    if (method != dcm_method_exact && method != dcm_method_prefix && method != dcm_method_suffix &&
        method != dcm_method_contains && method != dcm_method_forward && method != dcm_method_backward)
        return font_result(call, dcm_bad_find_method);
    dcm_record_iterator* iterator = dcm_search_serial < 0xe8ffffff ? calloc(1, sizeof *iterator) : NULL;
    if (!iterator)
        return font_result(call, memFullErr);

    dcm_record_store scratch = {0};
    OSErr status;
    const dcm_record_store* store = dcm_read_store(open, &scratch, &status);
    if (!status) {
        uint32_t skip = call->words[7];
        dcm_record** tail = &iterator->matches.first;
        for (const dcm_record* record = store->first;
             record && !status && (!limit || iterator->matches.count < limit); record = record->next) {
            if (!dcm_match_tag(record, call->words[1]) || !dcm_find_match(record, key, size, method))
                continue;
            if (skip) {
                --skip;
                continue;
            }
            status = dcm_snapshot_match(record, tags, count, tail);
            if (!status) {
                ++iterator->matches.count;
                tail = &(*tail)->next;
            }
        }
    }
    dcm_clear_records(&scratch);
    if (status) {
        dcm_clear_records(&iterator->matches);
        free(iterator);
        return font_result(call, status);
    }
    iterator->cursor = iterator->matches.first;
    iterator->token = ++dcm_search_serial;
    iterator->next = dcm_searches;
    dcm_searches = iterator;
    font_store32(output, iterator->token);
    return font_result(call, noErr);
}

static int carbon_DCMCountRecordIterator(ROMlib_carbon_ppc_frame* call)
{
    const dcm_record_iterator* iterator = *dcm_search_slot(call->words[0]);
    return iterator ? font_result(call, iterator->matches.count) : dcm_registry_saved(call, "DCMCountRecordIterator", 0);
}

static int carbon_DCMIterateFoundRecord(ROMlib_carbon_ppc_frame* call)
{
    dcm_record_iterator* iterator = *dcm_search_slot(call->words[0]);
    if (!iterator)
        return dcm_registry_saved(call, "DCMIterateFoundRecord", dcm_registry_param);
    if (!iterator->cursor)
        return font_result(call, dcm_iteration_complete);
    AEDesc* output = call->words[5] ? font_output(call->words[5], sizeof *output) : NULL;
    if (call->words[5] && !output)
        return font_result(call, dcm_registry_param);
    OSErr status = dcm_key_output(iterator->cursor, call->words[1], call->words[2], call->words[3], call->words[4]);
    if (!status && output)
        status = C_AEDuplicateDesc((AEDesc*)&iterator->cursor->data, output);
    if (!status)
        iterator->cursor = iterator->cursor->next;
    return font_result(call, status);
}

static OSErr dcm_iterate_fast_field(const dcm_record* record, uint32_t index, uint32_t capacity,
                                   uint32_t destination, uint32_t* field_type, uint32_t* size)
{
    AEDesc field = {CLC(typeNull), {0}};
    AEKeyword keyword;
    OSErr status = C_AEGetNthDesc((AEDescList*)&record->data, index + 1, typeWildCard, &keyword, &field);
    if (!status) {
        Handle storage = MR(HIDDEN_RAW(field.dataHandle));
        *size = storage ? GetHandleSize(storage) : 0;
        *field_type = CL(keyword);
        const size_t bytes = MIN(*size, capacity);
        Byte* output = bytes ? font_output(destination, bytes) : NULL;
        if (bytes && !output)
            status = dcm_registry_param;
        else if (bytes)
            memcpy(output, STARH(storage), bytes);
    }
    C_AEDisposeDesc(&field);
    return status;
}

static int carbon_DCMIterateFoundRecordFast(ROMlib_carbon_ppc_frame* call)
{
    dcm_record_iterator* iterator = *dcm_search_slot(call->words[0]);
    if (!iterator)
        return dcm_registry_saved(call, "DCMIterateFoundRecordFast", dcm_registry_param);
    const dcm_record* record = iterator->cursor;
    if (!record)
        return font_result(call, dcm_iteration_complete);
    uint32_t buffers_address, identity_address;
    if (!ROMlib_carbon_frame_word(call, 8, &buffers_address) ||
        !ROMlib_carbon_frame_word(call, 9, &identity_address))
        return font_result(call, dcm_registry_param);

    int32_t stored_count = 0;
    if (CL(record->data.descriptorType) != typeNull) {
        const OSErr status = C_AECountItems((AEDescList*)&record->data, &stored_count);
        if (status)
            return font_result(call, status);
        stored_count = CL(stored_count);
    }
    const uint32_t count = MIN(call->words[4], (uint32_t)stored_count);
    const uint32_t key_bytes = MIN(call->words[1], record->key_size);
    const uint64_t array_bytes = (uint64_t)count * 4;
    if (array_bytes > UINT32_MAX)
        return font_result(call, dcm_registry_param);
    Byte* key = key_bytes ? font_output(call->words[3], key_bytes) : NULL;
    Byte* actual = call->words[2] ? font_output(call->words[2], 4) : NULL;
    Byte* identity = identity_address ? font_output(identity_address, 4) : NULL;
    const Byte* sizes = count && call->words[5] ? ROMlib_carbon_try_guest_memory(call->words[5], array_bytes, 0) : NULL;
    const Byte* buffers = count && buffers_address ? ROMlib_carbon_try_guest_memory(buffers_address, array_bytes, 0) : NULL;
    Byte* types = count && call->words[6] ? font_output(call->words[6], array_bytes) : NULL;
    Byte* written = count && call->words[7] ? font_output(call->words[7], array_bytes) : NULL;
    if ((key_bytes && !key) || (call->words[2] && !actual) || (identity_address && !identity) ||
        (count && ((call->words[5] && !sizes) || (buffers_address && !buffers) ||
                   (call->words[6] && !types) || (call->words[7] && !written))))
        return font_result(call, dcm_registry_param);

    for (uint32_t i = 0; i < count; ++i) {
        const size_t offset = (size_t)i * 4;
        uint32_t type, size;
        const OSErr status = dcm_iterate_fast_field(record, i, sizes && buffers ? font_read32(sizes + offset) : 0,
                                                  buffers ? font_read32(buffers + offset) : 0, &type, &size);
        if (status)
            return font_result(call, status);
        if (types)
            font_store32(types + offset, type);
        if (written)
            font_store32(written + offset, size);
    }
    if (key_bytes)
        memcpy(key, record->key, key_bytes);
    if (actual)
        font_store32(actual, record->key_size);
    if (identity)
        font_store32(identity, record->id);
    iterator->cursor = record->next;
    return font_result(call, noErr);
}

static int carbon_DCMDisposeRecordIterator(ROMlib_carbon_ppc_frame* call)
{
    dcm_record_iterator** link = dcm_search_slot(call->words[0]);
    if (!*link)
        return dcm_registry_saved(call, "DCMDisposeRecordIterator", dcm_registry_param);
    dcm_record_iterator* iterator = *link;
    *link = iterator->next;
    dcm_clear_records(&iterator->matches);
    free(iterator);
    return font_result(call, noErr);
}

static OSErr dcm_replace_file_bytes(int16_t file, Ptr replacement, LONGINT length, Ptr original, LONGINT old_length)
{
    OSErr status = SetFPos(file, fsFromStart, 0);
    if (!status) {
        status = dcm_write_exact(file, replacement, length);
        if (!status && length != old_length)
            status = SetEOF(file, length);
        if (status && !SetFPos(file, fsFromStart, 0) && !dcm_write_exact(file, original, old_length))
            SetEOF(file, old_length);
    }
    return status;
}

static OSErr dcm_compact_file(dcm_registered_file* entry, uint32_t extra, bool reorganize)
{
    INTEGER number;
    OSErr status = C_FSpOpenDF(&entry->spec, fsRdWrPerm, &number);
    if (status)
        return status;
    const int16_t file = CW(number);
    dcm_record_store store = {0};
    status = dcm_load_records(file, &store);
    LONGINT old_size = 0;
    if (!status)
        status = GetEOF(file, &old_size);
    Ptr original = !status ? NewPtr(old_size) : NULL;
    if (!status && !original)
        status = memFullErr;
    if (!status)
        status = SetFPos(file, fsFromStart, 0);
    if (!status)
        status = dcm_read_exact(file, original, old_size);

    Ptr replacement = NULL;
    if (!status) {
        const uint32_t schema_size = font_read32((const Byte*)original + 96);
        const LONGINT prefix_size = dcm_native_schema_header + schema_size;
        const LONGINT snapshot_size = store.end - store.start;
        const LONGINT length = prefix_size + snapshot_size;
        if (reorganize && extra > UINT32_MAX - store.count)
            status = dcm_registry_overflow;
        else {
            replacement = NewPtr(length);
            if (!replacement)
                status = memFullErr;
            else {
                memcpy(replacement, original, prefix_size);
                if (snapshot_size)
                    memcpy(replacement + prefix_size, original + store.start, snapshot_size);
                if (reorganize)
                    font_store32((Byte*)replacement + 92, store.count + extra);
                status = dcm_replace_file_bytes(file, replacement, length, original, old_size);
            }
        }
    }
    if (replacement)
        DisposPtr(replacement);
    if (original)
        DisposPtr(original);
    dcm_clear_records(&store);
    const OSErr close = FSClose(file);
    return status ? status : close;
}

static int dcm_maintenance_progress(uint32_t procedure, uint16_t percent, uint32_t user)
{
    if (!procedure)
        return 0;
    ROMlib_carbon_ppc_frame params = {.words = {1, percent, user}};
    uint32_t result = 0;
    if (!ROMlib_carbon_invoke_pascal(procedure, 0xe50, &params, &result))
        return -1;
    return (uint8_t)result != 0;
}

static int dcm_maintain_dictionary(ROMlib_carbon_ppc_frame* call, bool reorganize)
{
    const uint32_t token = call->words[0];
    dcm_registered_file* entry = *dcm_file_slot(token);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, reorganize ? "DCMReorganizeDictionary" : "DCMCompactDictionary",
                                  dcm_not_dictionary);
    if (entry->opens)
        return font_result(call, dcm_busy);
    const uint32_t callback = call->words[reorganize ? 2 : 1], user = call->words[reorganize ? 3 : 2];
    const int progress = dcm_maintenance_progress(callback, 0, user);
    if (progress)
        return font_result(call, progress < 0 ? dcm_registry_param : userCanceledErr);
    entry = *dcm_file_slot(token);
    if (!entry || entry->opens)
        return font_result(call, entry ? dcm_busy : dcm_not_dictionary);
    const OSErr status = dcm_compact_file(entry, reorganize ? call->words[1] : 0, reorganize);
    if (!status)
        dcm_maintenance_progress(callback, 100, user);
    return font_result(call, status);
}

static int carbon_DCMCompactDictionary(ROMlib_carbon_ppc_frame* call)
{
    return dcm_maintain_dictionary(call, false);
}

static int carbon_DCMReorganizeDictionary(ROMlib_carbon_ppc_frame* call)
{
    return dcm_maintain_dictionary(call, true);
}

#endif
