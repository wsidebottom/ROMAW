/*+===================================================================
  File:      speech_grammar_archive.h

  Summary:   Persists native Speech Recognition language-object graphs.

  Classes:   None.

  Functions: Static SpeechRecognitionLib handle and file archive exports.

  Origin:    SpeechRecognition.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_SPEECH_GRAMMAR_ARCHIVE_H
#define ROMAW_CARBON_SPEECH_GRAMMAR_ARCHIVE_H

enum {
    sr_archive_header = 16,
    sr_archive_node = 28,
    sr_archive_bad = -5133,
};

static bool sr_archive_kind(uint32_t kind)
{
    return kind == sr_model || kind == sr_path || kind == sr_phrase || kind == sr_word;
}

static OSErr sr_archive_order(sr_object* root, sr_object*** order_out, uint32_t* count_out, size_t* size_out)
{
    for (sr_object* object = sr_objects; object; object = object->next) {
        object->marked = false;
        object->archive_id = 0;
    }
    root->marked = true;
    size_t bytes = sr_archive_header;
    uint32_t count = 0;
    bool changed;
    do {
        changed = false;
        for (sr_object* object = sr_objects; object; object = object->next) {
            if (!object->marked || object->archive_id)
                continue;
            object->archive_id = UINT32_MAX;
            ++count;
            const uint64_t extent = (uint64_t)sr_archive_node + object->length + (uint64_t)object->count * 4;
            if (extent > INT32_MAX - bytes)
                return sr_archive_bad;
            bytes += extent;
            for (size_t i = 0; i < object->count; ++i) {
                object->items[i]->marked = true;
                changed = true;
            }
        }
    } while (changed);

    sr_object** order = calloc(count, sizeof *order);
    if (!order)
        return memFullErr;
    uint32_t next = 0;
    do {
        changed = false;
        for (sr_object* object = sr_objects; object; object = object->next) {
            if (object->archive_id != UINT32_MAX)
                continue;
            size_t i = 0;
            while (i < object->count && object->items[i]->archive_id != UINT32_MAX)
                ++i;
            if (i == object->count) {
                order[next++] = object;
                object->archive_id = next;
                changed = true;
            }
        }
    } while (changed && next < count);
    if (next != count || order[count - 1] != root) {
        free(order);
        return sr_cycle;
    }
    *order_out = order;
    *count_out = count;
    *size_out = bytes;
    return noErr;
}

static OSErr sr_archive_encode(sr_object* root, Byte** result, size_t* length)
{
    if (!sr_archive_kind(root->kind))
        return paramErr;
    sr_object** order;
    uint32_t count;
    size_t size;
    const OSErr status = sr_archive_order(root, &order, &count, &size);
    if (status)
        return status;
    Byte* archive = malloc(size);
    if (!archive) {
        free(order);
        return memFullErr;
    }
    font_store32(archive, TICK("rmsg"));
    font_store32(archive + 4, 1);
    font_store32(archive + 8, size);
    font_store32(archive + 12, count);
    Byte* cursor = archive + sr_archive_header;
    for (uint32_t i = 0; i < count; ++i) {
        const sr_object* object = order[i];
        font_store32(cursor, object->kind);
        font_store32(cursor + 4, object->length);
        font_store32(cursor + 8, object->refcon);
        font_store32(cursor + 12, object->count);
        font_store32(cursor + 16, object->rejection);
        font_store32(cursor + 20,
                     object->enabled | (object->optional << 1) | (object->repeatable << 2) | (object->rejectable << 3));
        font_store32(cursor + 24, 0);
        cursor += sr_archive_node;
        if (object->length)
            memcpy(cursor, object->text, object->length);
        cursor += object->length;
        for (size_t child = 0; child < object->count; ++child, cursor += 4)
            font_store32(cursor, object->items[child]->archive_id);
    }
    free(order);
    *result = archive;
    *length = size;
    return noErr;
}

static OSErr sr_archive_decode(uint32_t system, const Byte* archive, size_t size, uint32_t* identity)
{
    if (size < sr_archive_header || font_read32(archive) != TICK("rmsg") || font_read32(archive + 4) != 1 ||
        font_read32(archive + 8) != size)
        return sr_archive_bad;
    const uint32_t count = font_read32(archive + 12);
    if (!count || count > (size - sr_archive_header) / sr_archive_node)
        return sr_archive_bad;
    sr_object** order = calloc(count, sizeof *order);
    if (!order)
        return memFullErr;

    size_t offset = sr_archive_header;
    uint32_t created = 0;
    OSErr status = noErr;
    while (created < count && !status) {
        if (size - offset < sr_archive_node) {
            status = sr_archive_bad;
            break;
        }
        const Byte* node = archive + offset;
        const uint32_t kind = font_read32(node), length = font_read32(node + 4), children = font_read32(node + 12);
        const uint32_t rejection = font_read32(node + 16), flags = font_read32(node + 20);
        offset += sr_archive_node;
        if (!sr_archive_kind(kind) || (kind == sr_word && children) || rejection > 100 || (flags & ~15u) ||
            length > size - offset || children > (size - offset - length) / 4) {
            status = sr_archive_bad;
            break;
        }

        sr_object* object;
        status = sr_new_from_bytes(system, kind, archive + offset, length, &object);
        if (status)
            break;
        const uint32_t index = created;
        order[created++] = object;
        object->refcon = font_read32(node + 8);
        object->rejection = rejection;
        object->enabled = flags & 1;
        object->optional = (flags >> 1) & 1;
        object->repeatable = (flags >> 2) & 1;
        object->rejectable = (flags >> 3) & 1;
        offset += length;
        object->items = children ? calloc(children, sizeof *object->items) : NULL;
        if (children && !object->items)
            status = memFullErr;
        for (uint32_t i = 0; i < children && !status; ++i, offset += 4) {
            const uint32_t child = font_read32(archive + offset);
            if (!child || child > index || order[child - 1]->references == UINT32_MAX ||
                (kind == sr_phrase && order[child - 1]->kind != sr_word))
                status = sr_archive_bad;
            else {
                sr_object* item = order[child - 1];
                ++item->references;
                object->items[object->count++] = item;
            }
        }
    }
    if (!status && offset != size)
        status = sr_archive_bad;
    for (uint32_t i = 0; i + 1 < created && !status; ++i)
        if (order[i]->references == 1)
            status = sr_archive_bad;
    if (!status)
        *identity = order[created - 1]->token;
    for (uint32_t i = 0; i < created; ++i)
        if (status || i + 1 < created)
            --order[i]->references;
    sr_collect();
    free(order);
    return status;
}

static OSErr sr_archive_put_file(int16_t file, Byte* archive, LONGINT size)
{
    LONGINT position, eof;
    OSErr status = GetFPos(file, &position);
    if (!status)
        status = GetEOF(file, &eof);
    if (status)
        return status;
    if (position < 0 || size > INT32_MAX - position)
        return paramErr;

    const LONGINT overlap = position < eof ? (size < eof - position ? size : eof - position) : 0;
    Ptr saved = overlap ? NewPtr(overlap) : NULL;
    if (overlap && !saved)
        return memFullErr;
    if (saved) {
        LONGINT length = overlap;
        status = FSRead(file, &length, saved);
        if (!status && length != overlap)
            status = eofErr;
        const OSErr rewind = SetFPos(file, fsFromStart, position);
        if (!status)
            status = rewind;
    }
    if (!status) {
        LONGINT amount = size;
        status = FSWrite(file, &amount, (Ptr)archive);
        if (!status && amount != size)
            status = ioErr;
        if (status && !SetFPos(file, fsFromStart, position)) {
            if (saved) {
                LONGINT length = overlap;
                FSWrite(file, &length, saved);
            }
            SetEOF(file, eof);
            SetFPos(file, fsFromStart, position);
        }
    }
    if (saved)
        DisposPtr(saved);
    return status;
}

static OSErr sr_archive_from_file(uint32_t system, int16_t file, uint32_t* identity)
{
    LONGINT position, eof;
    OSErr status = GetFPos(file, &position);
    if (!status)
        status = GetEOF(file, &eof);
    if (status)
        return status;
    Byte header[sr_archive_header];
    LONGINT amount = sizeof header;
    status = FSRead(file, &amount, (Ptr)header);
    if (status || amount != sizeof header) {
        SetFPos(file, fsFromStart, position);
        return status ? status : sr_archive_bad;
    }
    const uint32_t size = font_read32(header + 8);
    if (font_read32(header) != TICK("rmsg") || position < 0 || eof < position || size < sizeof header ||
        size > (uint32_t)(eof - position)) {
        SetFPos(file, fsFromStart, position);
        return sr_archive_bad;
    }
    Byte* archive = malloc(size);
    if (!archive) {
        SetFPos(file, fsFromStart, position);
        return memFullErr;
    }
    memcpy(archive, header, sizeof header);
    amount = size - sizeof header;
    if (amount)
        status = FSRead(file, &amount, (Ptr)(archive + sizeof header));
    if (!status && amount != (LONGINT)(size - sizeof header))
        status = sr_archive_bad;
    if (!status)
        status = sr_archive_decode(system, archive, size, identity);
    free(archive);
    if (status)
        SetFPos(file, fsFromStart, position);
    return status;
}

static int sr_archive_put(ROMlib_carbon_ppc_frame* call, bool file)
{
    sr_object* object = sr_find(call->words[0]);
    if (!object)
        return sr_saved(file ? "SRPutLanguageObjectIntoDataFile" : "SRPutLanguageObjectIntoHandle", call, sr_released);
    Handle handle = !file ? font_output(call->words[1], sizeof *handle) : NULL;
    if (!file && !handle)
        return font_result(call, paramErr);
    Byte* archive = NULL;
    size_t size = 0;
    OSErr status = sr_archive_encode(object, &archive, &size);
    if (!status) {
        if (file)
            status = sr_archive_put_file((int16_t)call->words[1], archive, size);
        else {
            SetHandleSize(handle, size);
            status = MemError();
            if (!status)
                memcpy(STARH(handle), archive, size);
        }
    }
    free(archive);
    return font_result(call, status);
}

static int sr_archive_get(ROMlib_carbon_ppc_frame* call, bool file)
{
    const sr_object* system = sr_find(call->words[0]);
    if (!system)
        return sr_saved(file ? "SRNewLanguageObjectFromDataFile" : "SRNewLanguageObjectFromHandle", call, sr_bad_system);
    if (system->kind != sr_system)
        return font_result(call, sr_bad_system);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);

    uint32_t identity = 0;
    OSErr status;
    if (file)
        status = sr_archive_from_file(system->token, (int16_t)call->words[2], &identity);
    else {
        Handle handle = font_output(call->words[2], sizeof *handle);
        const Size length = handle && STARH(handle) ? GetHandleSize(handle) : 0;
        if (length < sr_archive_header)
            status = sr_archive_bad;
        else {
            const SignedByte flags = HGetState(handle);
            HLock(handle);
            status = sr_archive_decode(system->token, (const Byte*)STARH(handle), length, &identity);
            HSetState(handle, flags);
        }
    }
    font_store32(output, identity);
    return font_result(call, status);
}

static int carbon_SRPutLanguageObjectIntoHandle(ROMlib_carbon_ppc_frame* call)
{
    return sr_archive_put(call, false);
}

static int carbon_SRPutLanguageObjectIntoDataFile(ROMlib_carbon_ppc_frame* call)
{
    return sr_archive_put(call, true);
}

static int carbon_SRNewLanguageObjectFromHandle(ROMlib_carbon_ppc_frame* call)
{
    return sr_archive_get(call, false);
}

static int carbon_SRNewLanguageObjectFromDataFile(ROMlib_carbon_ppc_frame* call)
{
    return sr_archive_get(call, true);
}

#endif
