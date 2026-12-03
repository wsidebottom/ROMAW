/*+===================================================================
  File:      find_by_content.h

  Summary:   Implements Find by Content sessions, volume selection and text summarization.

  Classes:   None.

  Functions: Static Find by Content export implementations.

  Origin:    FindByContent.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_FIND_BY_CONTENT_H
#define ROMAW_CARBON_FIND_BY_CONTENT_H

#include "rsys/file.h"

typedef struct {
    FSSpec spec;
    uint32_t matched;
    float score;
    Byte* words;
    size_t words_size;
    uint32_t word_count;
    uint32_t word_limit;
} fbc_hit;

typedef struct fbc_session {
    struct fbc_session* next;
    uint32_t token;
    int16_t* volumes;
    uint16_t count;
    fbc_hit* hits;
    size_t hit_count;
} fbc_session;

enum {
    fbc_no_indexes = -30501,
    fbc_alloc_failed = -30502,
    fbc_bad_param = -30503,
    fbc_index_not_found = -30518,
    fbc_no_session = -30519,
    fbc_canceled = -30521,
    fbc_illegal_change = -30526,
    fbc_summary_canceled = -30529,
    fbc_no_hit = -30532,
};

static fbc_session* fbc_sessions;
static uint32_t fbc_serial = 0xed000000;

static fbc_session** fbc_find(uint32_t token)
{
    fbc_session** link = &fbc_sessions;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static int fbc_saved(const char* name, ROMlib_carbon_ppc_frame* call, OSErr status)
{
    ROMlib_carbon_reference original;
    if ((call->words[0] >> 24) != 0xed && ROMlib_carbon_load_reference("Find by Content", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, status);
}

static int fbc_create(ROMlib_carbon_ppc_frame* call, uint32_t output, const fbc_session* clone)
{
    Byte* address = font_output(output, 4);
    if (!address)
        return font_result(call, fbc_bad_param);
    font_store32(address, 0);
    fbc_session* session = fbc_serial < 0xedffffff ? calloc(1, sizeof *session) : NULL;
    if (!session)
        return font_result(call, fbc_alloc_failed);
    if (clone && clone->count) {
        session->volumes = malloc(clone->count * sizeof *session->volumes);
        if (!session->volumes) {
            free(session);
            return font_result(call, fbc_alloc_failed);
        }
        memcpy(session->volumes, clone->volumes, clone->count * sizeof *session->volumes);
        session->count = clone->count;
    }
    session->token = ++fbc_serial;
    session->next = fbc_sessions;
    fbc_sessions = session;
    font_store32(address, session->token);
    return font_result(call, noErr);
}

static int carbon_FBCCreateSearchSession(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("Find by Content", "FBCCreateSearchSession", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return fbc_create(call, call->words[0], NULL);
}

static int carbon_FBCCloneSearchSession(ROMlib_carbon_ppc_frame* call)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    return session ? fbc_create(call, call->words[1], session) : fbc_saved("FBCCloneSearchSession", call, fbc_no_session);
}

static void fbc_free_hits(fbc_hit* hits, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        free(hits[i].words);
    free(hits);
}

static int carbon_FBCDestroySearchSession(ROMlib_carbon_ppc_frame* call)
{
    fbc_session** link = fbc_find(call->words[0]);
    if (!*link)
        return fbc_saved("FBCDestroySearchSession", call, fbc_no_session);
    fbc_session* session = *link;
    *link = session->next;
    free(session->volumes);
    fbc_free_hits(session->hits, session->hit_count);
    free(session);
    return font_result(call, noErr);
}

static OSErr fbc_volume_info(int16_t volume, int16_t index, HParamBlockRec* info)
{
    memset(info, 0, sizeof *info);
    info->volumeParam.ioVRefNum = CW(volume);
    info->volumeParam.ioVolIndex = CW(index);
    return PBHGetVInfo(info, FALSE);
}

static bool fbc_remote(int16_t volume)
{
    HParamBlockRec block = {0};
    getvolparams_info_t parameters = {0};
    block.ioParam.ioVRefNum = CW(volume);
    PP_ASSIGN(block.ioParam.ioBuffer, (Ptr)&parameters);
    block.ioParam.ioReqCount = CL(sizeof parameters);
    return !PBHGetVolParms(&block, FALSE) && CL(parameters.vMServerAdr) != 0;
}

static int carbon_FBCVolumeIsRemote(ROMlib_carbon_ppc_frame* call)
{
    HParamBlockRec info;
    const int16_t volume = call->words[0];
    if (!volume || fbc_volume_info(volume, 0, &info))
        return fbc_saved("FBCVolumeIsRemote", call, 0);
    return font_result(call, fbc_remote(CW(info.volumeParam.ioVRefNum)));
}

static uint16_t fbc_volume_index(const fbc_session* session, int16_t volume)
{
    uint16_t index = 0;
    while (index < session->count && session->volumes[index] != volume)
        ++index;
    return index;
}

static OSErr fbc_append_volume(fbc_session* session, int16_t volume)
{
    if (fbc_volume_index(session, volume) < session->count)
        return noErr;
    if (session->count == UINT16_MAX)
        return fbc_alloc_failed;
    int16_t* volumes = realloc(session->volumes, ((size_t)session->count + 1) * sizeof *volumes);
    if (!volumes)
        return fbc_alloc_failed;
    session->volumes = volumes;
    volumes[session->count++] = volume;
    return noErr;
}

static void fbc_replace_volumes(fbc_session* session, const fbc_session* replacement)
{
    free(session->volumes);
    session->volumes = replacement->volumes;
    session->count = replacement->count;
}

static int carbon_FBCSetSessionVolumes(ROMlib_carbon_ppc_frame* call)
{
    fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCSetSessionVolumes", call, fbc_no_session);
    if (session->hit_count)
        return font_result(call, fbc_illegal_change);
    const uint16_t count = call->words[2];
    const Byte* input = count ? ROMlib_carbon_guest_memory(call->words[1], (size_t)count * 2, 0) : NULL;
    if (count && !input)
        return font_result(call, fbc_bad_param);
    fbc_session replacement = {0};
    for (uint16_t i = 0; i < count; ++i) {
        HParamBlockRec info;
        const int16_t volume = font_read16(input + i * 2);
        OSErr status = volume ? fbc_volume_info(volume, 0, &info) : nsvErr;
        if (!status)
            status = fbc_append_volume(&replacement, CW(info.volumeParam.ioVRefNum));
        if (status) {
            free(replacement.volumes);
            return font_result(call, status);
        }
    }
    fbc_replace_volumes(session, &replacement);
    return font_result(call, noErr);
}

static int carbon_FBCAddAllVolumesToSession(ROMlib_carbon_ppc_frame* call)
{
    fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCAddAllVolumesToSession", call, fbc_no_session);
    if (session->hit_count)
        return font_result(call, fbc_illegal_change);
    fbc_session replacement = {0};
    OSErr status = noErr;
    for (uint16_t i = 0; i < session->count && !status; ++i)
        status = fbc_append_volume(&replacement, session->volumes[i]);
    const bool remote = (uint8_t)call->words[1] != 0;
    for (int index = 1; index <= INT16_MAX && !status; ++index) {
        HParamBlockRec info;
        const OSErr lookup = fbc_volume_info(0, index, &info);
        if (lookup) {
            if (lookup != nsvErr)
                status = lookup;
            break;
        }
        const int16_t volume = CW(info.volumeParam.ioVRefNum);
        if (remote || !fbc_remote(volume))
            status = fbc_append_volume(&replacement, volume);
    }
    if (status) {
        free(replacement.volumes);
        return font_result(call, status);
    }
    fbc_replace_volumes(session, &replacement);
    return font_result(call, noErr);
}

static int fbc_update_volume(ROMlib_carbon_ppc_frame* call, bool add)
{
    fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved(add ? "FBCAddVolumeToSession" : "FBCRemoveVolumeFromSession", call, fbc_no_session);
    if (session->hit_count)
        return font_result(call, fbc_illegal_change);
    const int16_t requested = call->words[1];
    if (add) {
        HParamBlockRec info;
        const OSErr status = requested ? fbc_volume_info(requested, 0, &info) : nsvErr;
        return font_result(call, status ? status : fbc_append_volume(session, CW(info.volumeParam.ioVRefNum)));
    }
    const uint16_t index = fbc_volume_index(session, requested);
    if (index == session->count)
        return font_result(call, nsvErr);
    --session->count;
    memmove(session->volumes + index, session->volumes + index + 1,
            (session->count - index) * sizeof *session->volumes);
    return font_result(call, noErr);
}

static int carbon_FBCAddVolumeToSession(ROMlib_carbon_ppc_frame* call)
{
    return fbc_update_volume(call, true);
}

static int carbon_FBCRemoveVolumeFromSession(ROMlib_carbon_ppc_frame* call)
{
    return fbc_update_volume(call, false);
}

static int carbon_FBCGetSessionVolumeCount(ROMlib_carbon_ppc_frame* call)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCGetSessionVolumeCount", call, fbc_no_session);
    Byte* count = font_output(call->words[1], 2);
    if (!count)
        return font_result(call, fbc_bad_param);
    font_store16(count, session->count);
    return font_result(call, noErr);
}

static int carbon_FBCGetSessionVolumes(ROMlib_carbon_ppc_frame* call)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCGetSessionVolumes", call, fbc_no_session);
    Byte* count = font_output(call->words[2], 2);
    if (!count)
        return font_result(call, fbc_bad_param);
    const uint16_t capacity = font_read16(count);
    const uint16_t copied = capacity < session->count ? capacity : session->count;
    Byte* output = copied ? font_output(call->words[1], (size_t)copied * 2) : NULL;
    if (copied && !output)
        return font_result(call, fbc_bad_param);
    for (uint16_t i = 0; i < copied; ++i)
        font_store16(output + i * 2, session->volumes[i]);
    font_store16(count, copied);
    return font_result(call, noErr);
}

typedef struct {
    uint32_t callback;
    uint32_t context;
} fbc_progress;

static fbc_progress fbc_progress_callback;
static uint32_t fbc_heap_reservation;

static int fbc_invoke_saved_setting(const char* name, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    return !ROMlib_carbon_load_reference("Find by Content", name, &original) ||
           ROMlib_carbon_invoke_frame(original.function, call);
}

static int carbon_FBCSetCallback(ROMlib_carbon_ppc_frame* call)
{
    fbc_progress_callback = (fbc_progress){call->words[0], call->words[1]};
    return fbc_invoke_saved_setting("FBCSetCallback", call);
}

static int carbon_FBCSetHeapReservation(ROMlib_carbon_ppc_frame* call)
{
    fbc_heap_reservation = call->words[0];
    return fbc_invoke_saved_setting("FBCSetHeapReservation", call);
}

static int fbc_notify(const fbc_progress* progress, const ROMlib_carbon_ppc_frame* caller, unsigned phase, float fraction)
{
    if (!progress->callback)
        return 0;
    void* callback = ROMlib_carbon_guest_memory(progress->callback, 2, 0);
    if (!callback)
        return -1;
    ROMlib_carbon_ppc_frame callback_frame = *caller;
    const double argument = fraction;
    callback_frame.words[0] = phase;
    memcpy(&callback_frame.words[1], &fraction, sizeof fraction);
    callback_frame.words[2] = progress->context;
    memcpy(&callback_frame.floating[0], &argument, sizeof argument);
    if (!ROMlib_carbon_invoke_frame(callback, &callback_frame))
        return -1;
    return (uint8_t)callback_frame.words[0] != 0;
}

typedef struct {
    size_t begin, end;
    uint32_t score;
    bool selected;
} fbc_sentence;

enum { fbc_term_bins = 1024 };

static bool fbc_word_byte(Byte value)
{
    return (value >= 'A' && value <= 'Z') || (value >= 'a' && value <= 'z') ||
           (value >= '0' && value <= '9') || value >= 0x80;
}

static bool fbc_space(Byte value)
{
    return value == ' ' || value == '\t' || value == '\r' || value == '\n';
}

static uint32_t fbc_terms(const Byte* text, size_t length, uint32_t* histogram, bool count)
{
    uint64_t score = 0;
    uint32_t words = 0;
    for (size_t i = 0; i < length;) {
        if (!fbc_word_byte(text[i])) {
            ++i;
            continue;
        }
        const size_t begin = i;
        uint32_t hash = UINT32_C(2166136261);
        while (i < length && fbc_word_byte(text[i])) {
            const Byte value = text[i++];
            hash = (hash ^ (value >= 'A' && value <= 'Z' ? value + 32 : value)) * UINT32_C(16777619);
        }
        if (i - begin < 3)
            continue;
        const uint32_t bin = hash % fbc_term_bins;
        if (count)
            ++histogram[bin];
        else
            score += histogram[bin];
        ++words;
    }
    return words ? (uint32_t)(score / words) : 0;
}

static bool fbc_sentence_boundary(const Byte* text, size_t offset, size_t length)
{
    const Byte value = text[offset];
    if (value == '\r' || value == '\n')
        return true;
    return (value == '.' || value == '!' || value == '?') &&
           (offset + 1 == length || fbc_space(text[offset + 1]));
}

static size_t fbc_sentences(const Byte* text, size_t length, fbc_sentence* sentences, uint32_t* vocabulary)
{
    size_t count = 0, begin = 0;
    while (begin < length) {
        while (begin < length && fbc_space(text[begin]))
            ++begin;
        if (begin == length)
            break;
        size_t end = begin;
        while (end < length && !fbc_sentence_boundary(text, end, length))
            ++end;
        if (end < length && !fbc_space(text[end]))
            ++end;
        if (sentences)
            sentences[count] = (fbc_sentence){begin, end, fbc_terms(text + begin, end - begin, vocabulary, false), false};
        ++count;
        begin = end;
    }
    return count;
}

static int fbc_score_order(const void* left, const void* right)
{
    const fbc_sentence* a = left;
    const fbc_sentence* b = right;
    if (a->score != b->score)
        return a->score > b->score ? -1 : 1;
    return (a->begin > b->begin) - (a->begin < b->begin);
}

static int fbc_document_order(const void* left, const void* right)
{
    const fbc_sentence* a = left;
    const fbc_sentence* b = right;
    return (a->begin > b->begin) - (a->begin < b->begin);
}

static int carbon_FBCSummarize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("Find by Content", "FBCSummarize", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);

    const size_t length = call->words[1];
    const Byte* text = length ? ROMlib_carbon_guest_memory(call->words[0], length, 0) : NULL;
    Byte* output_size = font_output(call->words[3], 4);
    Byte* output_count = font_output(call->words[4], 4);
    if ((length && !text) || !output_size || !output_count)
        return font_result(call, fbc_bad_param);
    const size_t capacity = font_read32(output_size);
    const uint32_t requested = font_read32(output_count);
    Byte* output = capacity ? font_output(call->words[2], capacity) : NULL;
    if (capacity && !output)
        return font_result(call, fbc_bad_param);
    if (fbc_heap_reservation && (uint32_t)FreeMem() < fbc_heap_reservation)
        return font_result(call, fbc_alloc_failed);

    const fbc_progress progress = fbc_progress_callback;
    int canceled = fbc_notify(&progress, call, 9, 0);
    if (canceled)
        return font_result(call, canceled < 0 ? fbc_bad_param : fbc_summary_canceled);

    const size_t count = fbc_sentences(text, length, NULL, NULL);
    fbc_sentence* sentences = count ? calloc(count, sizeof *sentences) : NULL;
    const size_t buffer_size = capacity < length ? capacity : length;
    Byte* buffer = buffer_size ? malloc(buffer_size) : NULL;
    if ((count && !sentences) || (buffer_size && !buffer)) {
        free(sentences);
        free(buffer);
        return font_result(call, fbc_alloc_failed);
    }

    size_t used = 0;
    uint32_t selected = 0;
    if (count) {
        uint32_t vocabulary[fbc_term_bins] = {0};
        fbc_terms(text, length, vocabulary, true);
        fbc_sentences(text, length, sentences, vocabulary);
        qsort(sentences, count, sizeof *sentences, fbc_score_order);
        for (size_t i = 0; i < count && selected < requested; ++i) {
            const size_t needed = sentences[i].end - sentences[i].begin + (selected != 0);
            if (needed <= buffer_size - used) {
                sentences[i].selected = true;
                used += needed;
                ++selected;
            }
        }
        qsort(sentences, count, sizeof *sentences, fbc_document_order);
        used = 0;
        for (size_t i = 0; i < count; ++i)
            if (sentences[i].selected) {
                if (used)
                    buffer[used++] = ' ';
                const size_t size = sentences[i].end - sentences[i].begin;
                memcpy(buffer + used, text + sentences[i].begin, size);
                used += size;
            }
    }
    free(sentences);
    canceled = fbc_notify(&progress, call, 9, 1);
    if (!canceled) {
        if (used)
            memcpy(output, buffer, used);
        font_store32(output_size, used);
        font_store32(output_count, selected);
    }
    free(buffer);
    return font_result(call, canceled ? canceled < 0 ? fbc_bad_param : fbc_summary_canceled : noErr);
}

typedef struct {
    const Byte* text;
    size_t length;
    bool matched;
} fbc_query_word;

typedef struct {
    fbc_query_word* words;
    size_t word_count;
    fbc_hit* hits;
    size_t count, capacity, limit;
    uint32_t word_limit;
} fbc_query;

typedef struct fbc_directory {
    struct fbc_directory* parent;
    uint32_t id;
    int index;
} fbc_directory;

static Byte fbc_fold(Byte value)
{
    return value >= 'A' && value <= 'Z' ? value + ('a' - 'A') : value;
}

static bool fbc_equal_word(const Byte* a, const Byte* b, size_t size)
{
    for (size_t i = 0; i < size; ++i)
        if (fbc_fold(a[i]) != fbc_fold(b[i]))
            return false;
    return true;
}

static bool fbc_word_extent(const Byte* text, size_t length, size_t* offset, size_t* start)
{
    while (*offset < length && !fbc_word_byte(text[*offset]))
        ++*offset;
    *start = *offset;
    while (*offset < length && fbc_word_byte(text[*offset]))
        ++*offset;
    return *offset != *start;
}

static OSErr fbc_parse_query(const Byte* text, size_t length, fbc_query* query)
{
    size_t offset = 0, begin;
    while (fbc_word_extent(text, length, &offset, &begin))
        ++query->word_count;
    if (!query->word_count)
        return fbc_bad_param;
    query->words = calloc(query->word_count, sizeof *query->words);
    if (!query->words)
        return fbc_alloc_failed;
    offset = 0;
    query->word_count = 0;
    while (fbc_word_extent(text, length, &offset, &begin)) {
        const size_t size = offset - begin;
        size_t index = 0;
        while (index < query->word_count &&
               (query->words[index].length != size || !fbc_equal_word(query->words[index].text, text + begin, size)))
            ++index;
        if (index == query->word_count)
            query->words[query->word_count++] = (fbc_query_word){text + begin, size, false};
    }
    return noErr;
}

static OSErr fbc_save_matched_words(const fbc_query* query, fbc_hit* hit)
{
    size_t bytes = 0;
    size_t end = 0;
    while (end < query->word_count && hit->word_count < query->word_limit) {
        const fbc_query_word* word = &query->words[end++];
        if (word->matched) {
            bytes += word->length + 1;
            ++hit->word_count;
        }
    }
    if (!bytes)
        return noErr;
    hit->words = malloc(bytes);
    if (!hit->words)
        return fbc_alloc_failed;
    hit->words_size = bytes;
    Byte* output = hit->words;
    for (size_t i = 0; i < end; ++i) {
        const fbc_query_word* word = &query->words[i];
        if (word->matched) {
            memcpy(output, word->text, word->length);
            output += word->length;
            *output++ = 0;
        }
    }
    return noErr;
}

static OSErr fbc_save_hit(fbc_query* query, const FSSpec* spec, uint32_t matched)
{
    if (!matched || !query->limit)
        return noErr;
    size_t weakest = 0;
    for (size_t i = 0; i < query->count; ++i) {
        if (query->hits[i].spec.vRefNum == spec->vRefNum && query->hits[i].spec.parID == spec->parID &&
            query->hits[i].spec.name[0] == spec->name[0] &&
            fbc_equal_word(query->hits[i].spec.name + 1, spec->name + 1, spec->name[0]))
            return noErr;
        if (query->hits[i].matched <= query->hits[weakest].matched)
            weakest = i;
    }
    const bool replace = query->count == query->limit;
    if (replace && matched <= query->hits[weakest].matched)
        return noErr;
    if (!replace && query->count == query->capacity) {
        size_t capacity = query->capacity ? query->capacity * 2 : 8;
        if (capacity > query->limit)
            capacity = query->limit;
        fbc_hit* hits = realloc(query->hits, capacity * sizeof *hits);
        if (!hits)
            return fbc_alloc_failed;
        query->hits = hits;
        query->capacity = capacity;
    }
    fbc_hit item = {
        .spec = *spec, .matched = matched, .score = (float)matched / query->word_count, .word_limit = query->word_limit,
    };
    const OSErr status = fbc_save_matched_words(query, &item);
    if (status)
        return status;
    if (replace) {
        free(query->hits[weakest].words);
        query->hits[weakest] = item;
    }
    else
        query->hits[query->count++] = item;
    return noErr;
}

static OSErr fbc_scan_document(fbc_query* query, const FSSpec* spec, uint32_t size)
{
    if (!size || size > INT32_MAX)
        return noErr;
    FSSpec open_spec = *spec;
    INTEGER file;
    if (C_FSpOpenDF(&open_spec, fsRdPerm, &file))
        return noErr;
    Byte* text = malloc(size);
    if (!text) {
        FSClose(CW(file));
        return fbc_alloc_failed;
    }
    LONGINT amount = size;
    const OSErr status = FSRead(CW(file), &amount, (Ptr)text);
    FSClose(CW(file));
    uint32_t matched = 0;
    if ((!status || status == eofErr) && amount > 0) {
        for (size_t i = 0; i < query->word_count; ++i)
            query->words[i].matched = false;
        size_t offset = 0, begin;
        while (matched < query->word_count && fbc_word_extent(text, amount, &offset, &begin)) {
            const size_t word_size = offset - begin;
            for (size_t i = 0; i < query->word_count; ++i) {
                fbc_query_word* word = &query->words[i];
                if (!word->matched && word->length == word_size && fbc_equal_word(word->text, text + begin, word_size)) {
                    word->matched = true;
                    ++matched;
                    break;
                }
            }
        }
    }
    free(text);
    return fbc_save_hit(query, spec, matched);
}

static OSErr fbc_catalog(int16_t encoded_volume, uint32_t encoded_parent, int16_t index, Str255 name, CInfoPBRec* block)
{
    *block = (CInfoPBRec){0};
    block->hFileInfo.ioVRefNum = encoded_volume;
    block->hFileInfo.ioDirID = encoded_parent;
    block->hFileInfo.ioFDirIndex = CW(index);
    PP_ASSIGN(block->hFileInfo.ioNamePtr, (StringPtr)name);
    return PBGetCatInfo(block, FALSE);
}

static OSErr fbc_volume_index_catalog(int16_t volume, CInfoPBRec* file)
{
    enum { volume_root_id = 2 };
    HParamBlockRec info;
    const OSErr status = fbc_volume_info(volume, 0, &info);
    if (status)
        return status;

    Str255 folder = {22, 'T', 'h', 'e', 'F', 'i', 'n', 'd', 'B', 'y', 'C', 'o', 'n', 't', 'e', 'n', 't',
                    'F', 'o', 'l', 'd', 'e', 'r'};
    static const Byte leaf[] = {21, 'T', 'h', 'e', 'F', 'i', 'n', 'd', 'B', 'y', 'C', 'o', 'n', 't', 'e', 'n', 't',
                               'I', 'n', 'd', 'e', 'x'};
    Str255 name;
    CInfoPBRec directory;
    const int16_t ref = info.volumeParam.ioVRefNum;
    if (!fbc_catalog(ref, CLC(volume_root_id), 0, folder, &directory) &&
        (directory.dirInfo.ioFlAttrib & ATTRIB_ISADIR)) {
        memcpy(name, leaf, sizeof leaf);
        if (!fbc_catalog(ref, directory.dirInfo.ioDrDirID, 0, name, file) &&
            !(file->hFileInfo.ioFlAttrib & ATTRIB_ISADIR) &&
            (file->hFileInfo.ioFlLgLen || file->hFileInfo.ioFlRLgLen))
            return noErr;
    }
    memcpy(name, leaf, sizeof leaf);
    if (!fbc_catalog(ref, CLC(volume_root_id), 0, name, file) &&
        !(file->hFileInfo.ioFlAttrib & ATTRIB_ISADIR) &&
        (file->hFileInfo.ioFlLgLen || file->hFileInfo.ioFlRLgLen))
        return noErr;
    return fbc_index_not_found;
}

static int carbon_FBCVolumeIsIndexed(ROMlib_carbon_ppc_frame* call)
{
    CInfoPBRec file;
    const OSErr status = fbc_volume_index_catalog((int16_t)call->words[0], &file);
    return status ? fbc_saved("FBCVolumeIsIndexed", call, 0) : font_result(call, 1);
}

static int fbc_index_metadata(ROMlib_carbon_ppc_frame* call, const char* name, bool size)
{
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    CInfoPBRec file;
    const OSErr status = fbc_volume_index_catalog((int16_t)call->words[0], &file);
    if (status)
        return fbc_saved(name, call, status);
    const uint64_t allocation = (uint64_t)(uint32_t)CL(file.hFileInfo.ioFlPyLen) +
                                (uint32_t)CL(file.hFileInfo.ioFlRPyLen);
    const uint32_t value = size ? MIN(allocation, UINT32_MAX) : CL(file.hFileInfo.ioFlMdDat);
    font_store32(output, value);
    return font_result(call, noErr);
}

static int carbon_FBCVolumeIndexPhysicalSize(ROMlib_carbon_ppc_frame* call)
{
    return fbc_index_metadata(call, "FBCVolumeIndexPhysicalSize", true);
}

static int carbon_FBCVolumeIndexTimeStamp(ROMlib_carbon_ppc_frame* call)
{
    return fbc_index_metadata(call, "FBCVolumeIndexTimeStamp", false);
}

static bool fbc_text_file(const CInfoPBRec* block, const Str255 name)
{
    return CL(block->hFileInfo.ioFlFndrInfo.fdType) == TICK("TEXT") ||
           (name[0] >= 4 && fbc_equal_word(name + name[0] - 3, (const Byte*)".txt", 4));
}

static OSErr fbc_scan_directory(fbc_query* query, int16_t volume, uint32_t directory)
{
    fbc_directory root = {.id = directory, .index = 1};
    fbc_directory* current = &root;
    OSErr status = noErr;
    while (current && !status) {
        Str255 name = {0};
        CInfoPBRec block;
        if (current->index > INT16_MAX || fbc_catalog(volume, current->id, current->index++, name, &block)) {
            fbc_directory* previous = current;
            current = current->parent;
            if (previous != &root)
                free(previous);
            continue;
        }
        if (block.hFileInfo.ioFlAttrib & ATTRIB_ISADIR) {
            fbc_directory* child = malloc(sizeof *child);
            if (!child)
                status = fbc_alloc_failed;
            else {
                *child = (fbc_directory){current, block.dirInfo.ioDrDirID, 1};
                current = child;
            }
        }
        else if (fbc_text_file(&block, name)) {
            FSSpec spec = {.vRefNum = volume, .parID = current->id};
            if (name[0] < sizeof spec.name) {
                memcpy(spec.name, name, name[0] + 1);
                status = fbc_scan_document(query, &spec, CL(block.hFileInfo.ioFlLgLen));
            }
        }
    }
    while (current && current != &root) {
        fbc_directory* previous = current;
        current = current->parent;
        free(previous);
    }
    return status;
}

static OSErr fbc_scan_target(fbc_query* query, const FSSpec* target)
{
    Str255 name = {0};
    CInfoPBRec block;
    if (target->name[0] >= sizeof target->name)
        return fbc_bad_param;
    memcpy(name, target->name, target->name[0] + 1);
    const OSErr status = fbc_catalog(target->vRefNum, target->parID, 0, name, &block);
    if (status)
        return status;
    if (block.hFileInfo.ioFlAttrib & ATTRIB_ISADIR)
        return fbc_scan_directory(query, target->vRefNum, block.dirInfo.ioDrDirID);
    return fbc_text_file(&block, name) ? fbc_scan_document(query, target, CL(block.hFileInfo.ioFlLgLen)) : noErr;
}

static int fbc_hit_order(const void* left, const void* right)
{
    const fbc_hit* a = left;
    const fbc_hit* b = right;
    if (a->matched != b->matched)
        return a->matched > b->matched ? -1 : 1;
    return memcmp(&a->spec, &b->spec, sizeof a->spec);
}

static OSErr fbc_scan_scope(fbc_query* query, const fbc_session* session, const FSSpec* targets, uint32_t count)
{
    OSErr status = noErr;
    if (count) {
        for (uint32_t i = 0; i < count && !status; ++i)
            status = fbc_scan_target(query, &targets[i]);
    }
    else {
        for (uint16_t i = 0; i < session->count && !status; ++i)
            status = fbc_scan_directory(query, CW(session->volumes[i]), CLC(2));
    }
    return status;
}

static void fbc_publish_hits(fbc_session* session, fbc_query* query)
{
    if (query->count > 1)
        qsort(query->hits, query->count, sizeof *query->hits, fbc_hit_order);
    fbc_free_hits(session->hits, session->hit_count);
    session->hits = query->hits;
    session->hit_count = query->count;
}

static int carbon_FBCDoQuerySearch(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t token = call->words[0];
    fbc_session* session = *fbc_find(token);
    if (!session)
        return fbc_saved("FBCDoQuerySearch", call, fbc_no_session);
    if (fbc_heap_reservation && (uint32_t)FreeMem() < fbc_heap_reservation)
        return font_result(call, fbc_alloc_failed);
    const fbc_progress progress = fbc_progress_callback;
    int canceled = fbc_notify(&progress, call, 6, 0); /* kFBCphSearching */
    if (canceled)
        return font_result(call, canceled < 0 ? fbc_bad_param : fbc_canceled);
    session = *fbc_find(token);
    if (!session)
        return font_result(call, fbc_no_session);
    const uint32_t target_count = call->words[3];
    if (!target_count && !session->count)
        return font_result(call, fbc_no_indexes);
    const FSSpec* targets = target_count ?
        ROMlib_carbon_guest_memory(call->words[2], (size_t)target_count * sizeof *targets, 0) : NULL;
    const Byte* text = ROMlib_carbon_guest_memory(call->words[1], 1, 0);
    if (!text || (target_count && !targets))
        return font_result(call, fbc_bad_param);
    size_t length = 0;
    for (uint32_t address = call->words[1];; ++address) {
        const Byte* next = ROMlib_carbon_guest_memory(address, 1, 0);
        if (!next || address == UINT32_MAX)
            return font_result(call, fbc_bad_param);
        if (!*next)
            break;
        ++length;
    }
    text = length ? ROMlib_carbon_guest_memory(call->words[1], length, 0) : NULL;
    if (!text)
        return font_result(call, fbc_bad_param);
    fbc_query query = {.limit = call->words[4], .word_limit = call->words[5]};
    OSErr status = fbc_parse_query(text, length, &query);
    if (!status)
        status = fbc_scan_scope(&query, session, targets, target_count);
    free(query.words);
    if (!status) {
        canceled = fbc_notify(&progress, call, 6, 1);
        if (canceled)
            status = canceled < 0 ? fbc_bad_param : fbc_canceled;
        session = *fbc_find(token);
        if (!status && !session)
            status = fbc_no_session;
    }
    if (status) {
        fbc_free_hits(query.hits, query.count);
        return font_result(call, status);
    }
    fbc_publish_hits(session, &query);
    return font_result(call, noErr);
}

static int carbon_FBCGetHitCount(ROMlib_carbon_ppc_frame* call)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCGetHitCount", call, fbc_no_session);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, fbc_bad_param);
    font_store32(output, session->hit_count);
    return font_result(call, noErr);
}

static int fbc_get_hit(ROMlib_carbon_ppc_frame* call, bool document)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved(document ? "FBCGetHitDocument" : "FBCGetHitScore", call, fbc_no_session);
    const uint32_t index = call->words[1];
    if (index >= session->hit_count)
        return font_result(call, fbc_no_hit);
    const fbc_hit* hit = &session->hits[index];
    Byte* output = font_output(call->words[2], document ? sizeof hit->spec : sizeof hit->score);
    if (!output)
        return font_result(call, fbc_bad_param);
    if (document)
        memcpy(output, &hit->spec, sizeof hit->spec);
    else {
        uint32_t bits;
        memcpy(&bits, &hit->score, sizeof bits);
        font_store32(output, bits);
    }
    return font_result(call, noErr);
}

static int carbon_FBCGetHitDocument(ROMlib_carbon_ppc_frame* call)
{
    return fbc_get_hit(call, true);
}

static int carbon_FBCGetHitScore(ROMlib_carbon_ppc_frame* call)
{
    return fbc_get_hit(call, false);
}

static int carbon_FBCReleaseSessionHits(ROMlib_carbon_ppc_frame* call)
{
    fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved("FBCReleaseSessionHits", call, fbc_no_session);
    fbc_free_hits(session->hits, session->hit_count);
    session->hits = NULL;
    session->hit_count = 0;
    return font_result(call, noErr);
}

typedef struct fbc_word_list {
    struct fbc_word_list* next;
    Ptr storage;
    uint32_t count;
} fbc_word_list;

static fbc_word_list* fbc_word_lists;

typedef struct {
    const Byte* text;
    size_t length, frequency, order;
} fbc_topic;

static int fbc_topic_lexical(const void* left, const void* right)
{
    const fbc_topic* a = left;
    const fbc_topic* b = right;
    const size_t common = a->length < b->length ? a->length : b->length;
    for (size_t i = 0; i < common; ++i) {
        const Byte x = fbc_fold(a->text[i]), y = fbc_fold(b->text[i]);
        if (x != y)
            return (int)x - y;
    }
    return (a->length > b->length) - (a->length < b->length);
}

static int fbc_topic_rank(const void* left, const void* right)
{
    const fbc_topic* a = left;
    const fbc_topic* b = right;
    if (a->frequency != b->frequency)
        return a->frequency > b->frequency ? -1 : 1;
    return (a->order > b->order) - (a->order < b->order);
}

static OSErr fbc_read_topics(const fbc_hit* hit, Byte** words, size_t* size, uint32_t* count)
{
    if (!hit->word_limit)
        return noErr;
    FSSpec spec = hit->spec;
    INTEGER file;
    OSErr status = C_FSpOpenDF(&spec, fsRdPerm, &file);
    if (status)
        return status;
    LONGINT amount = 0;
    status = GetEOF(CW(file), &amount);
    const LONGINT capacity = amount;
    Byte* data = !status && amount > 0 ? malloc(amount) : NULL;
    if (!status && amount > 0)
        status = data ? FSRead(CW(file), &amount, (Ptr)data) : fbc_alloc_failed;
    FSClose(CW(file));
    if (status && status != eofErr) {
        free(data);
        return status;
    }
    if (amount <= 0 || !data || amount > capacity) {
        free(data);
        return noErr;
    }

    size_t total = 0, offset = 0, start;
    while (fbc_word_extent(data, amount, &offset, &start))
        if (offset - start >= 3)
            ++total;
    if (!total) {
        free(data);
        return noErr;
    }
    fbc_topic* topics = calloc(total, sizeof *topics);
    if (!topics) {
        free(data);
        return fbc_alloc_failed;
    }
    offset = 0;
    size_t used = 0;
    while (fbc_word_extent(data, amount, &offset, &start))
        if (offset - start >= 3)
            topics[used++] = (fbc_topic){data + start, offset - start, 1, start};
    qsort(topics, used, sizeof *topics, fbc_topic_lexical);

    size_t distinct = 0;
    for (size_t i = 0; i < used;) {
        fbc_topic representative = topics[i++];
        while (i < used && !fbc_topic_lexical(&representative, &topics[i])) {
            if (topics[i].order < representative.order) {
                representative.order = topics[i].order;
                representative.text = topics[i].text;
            }
            ++representative.frequency;
            ++i;
        }
        topics[distinct++] = representative;
    }
    qsort(topics, distinct, sizeof *topics, fbc_topic_rank);
    *count = distinct < hit->word_limit ? distinct : hit->word_limit;
    size_t bytes = 0;
    for (uint32_t i = 0; i < *count; ++i)
        bytes += topics[i].length + 1;
    *words = malloc(bytes);
    if (*words) {
        Byte* output = *words;
        for (uint32_t i = 0; i < *count; ++i) {
            memcpy(output, topics[i].text, topics[i].length);
            output += topics[i].length;
            *output++ = 0;
        }
        *size = bytes;
    }
    free(topics);
    free(data);
    return *words ? noErr : fbc_alloc_failed;
}

static OSErr fbc_publish_word_list(const Byte* text, size_t size, uint32_t count, Byte* count_out, Byte* list_out)
{
    if (!count)
        return noErr;
    const size_t index_size = (size_t)count * 4;
    if (index_size > INT32_MAX || size > INT32_MAX - index_size)
        return fbc_alloc_failed;
    fbc_word_list* list = malloc(sizeof *list);
    if (!list)
        return fbc_alloc_failed;
    list->storage = NewPtr(index_size + size);
    if (!list->storage) {
        free(list);
        return fbc_alloc_failed;
    }
    const uint32_t address = US_TO_SYN68K(list->storage);
    Byte* contents = (Byte*)list->storage + index_size;
    memcpy(contents, text, size);
    for (uint32_t i = 0; i < count; ++i) {
        font_store32((Byte*)list->storage + i * 4, US_TO_SYN68K(contents));
        contents += strlen((const char*)contents) + 1;
    }
    list->count = count;
    list->next = fbc_word_lists;
    fbc_word_lists = list;
    font_store32(count_out, count);
    font_store32(list_out, address);
    return noErr;
}

static int fbc_get_words(ROMlib_carbon_ppc_frame* call, bool topics)
{
    const fbc_session* session = *fbc_find(call->words[0]);
    if (!session)
        return fbc_saved(topics ? "FBCGetTopicWords" : "FBCGetMatchedWords", call, fbc_no_session);
    Byte* count_out = font_output(call->words[2], 4);
    Byte* list_out = font_output(call->words[3], 4);
    if (!count_out || !list_out)
        return font_result(call, fbc_bad_param);
    font_store32(count_out, 0);
    font_store32(list_out, 0);
    const uint32_t index = call->words[1];
    if (index >= session->hit_count)
        return font_result(call, fbc_no_hit);
    const fbc_hit* hit = &session->hits[index];
    if (!topics)
        return font_result(call, fbc_publish_word_list(hit->words, hit->words_size, hit->word_count, count_out, list_out));

    Byte* words = NULL;
    uint32_t count = 0;
    size_t size = 0;
    OSErr status = fbc_read_topics(hit, &words, &size, &count);
    if (!status)
        status = fbc_publish_word_list(words, size, count, count_out, list_out);
    free(words);
    return font_result(call, status);
}

static int carbon_FBCGetMatchedWords(ROMlib_carbon_ppc_frame* call)
{
    return fbc_get_words(call, false);
}

static int carbon_FBCGetTopicWords(ROMlib_carbon_ppc_frame* call)
{
    return fbc_get_words(call, true);
}

static int carbon_FBCDestroyWordList(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0];
    if (!address && !call->words[1])
        return font_result(call, noErr);
    fbc_word_list** link = &fbc_word_lists;
    while (*link && US_TO_SYN68K((*link)->storage) != address)
        link = &(*link)->next;
    if (!*link)
        return fbc_saved("FBCDestroyWordList", call, fbc_bad_param);
    fbc_word_list* list = *link;
    if (list->count != call->words[1])
        return font_result(call, fbc_bad_param);
    *link = list->next;
    DisposPtr(list->storage);
    free(list);
    return font_result(call, noErr);
}

static OSErr fbc_append_example(const FSSpec* document, Byte** terms, size_t* length, uint32_t limit)
{
    const fbc_hit hit = {.spec = *document, .word_limit = limit < 8 ? 8 : limit};
    Byte* words = NULL;
    size_t size = 0;
    uint32_t count = 0;
    OSErr status = fbc_read_topics(&hit, &words, &size, &count);
    if (!status && size) {
        Byte* resized = size <= SIZE_MAX - *length ? realloc(*terms, *length + size) : NULL;
        if (!resized)
            status = fbc_alloc_failed;
        else {
            memcpy(resized + *length, words, size);
            *terms = resized;
            *length += size;
        }
    }
    free(words);
    return status;
}

static OSErr fbc_example_query(fbc_session* session, Byte* terms, size_t length, const FSSpec* targets,
                               uint32_t target_count, uint32_t max_hits, uint32_t max_words)
{
    if (!target_count && !session->count)
        return fbc_no_indexes;
    fbc_query query = {.limit = max_hits, .word_limit = max_words};
    OSErr status = fbc_parse_query(terms, length, &query);
    if (!status)
        status = fbc_scan_scope(&query, session, targets, target_count);
    free(query.words);
    if (status)
        fbc_free_hits(query.hits, query.count);
    else
        fbc_publish_hits(session, &query);
    return status;
}

static int carbon_FBCDoExampleSearch(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t token = call->words[0];
    fbc_session* session = *fbc_find(token);
    if (!session)
        return fbc_saved("FBCDoExampleSearch", call, fbc_no_session);
    const uint32_t example_count = call->words[2], target_count = call->words[4];
    const Byte* examples = example_count ?
        ROMlib_carbon_guest_memory(call->words[1], (size_t)example_count * 4, 0) : NULL;
    const FSSpec* targets = target_count ?
        ROMlib_carbon_guest_memory(call->words[3], (size_t)target_count * sizeof *targets, 0) : NULL;
    if (!examples || (target_count && !targets))
        return font_result(call, fbc_bad_param);

    Byte* terms = NULL;
    size_t length = 0;
    OSErr status = noErr;
    for (uint32_t i = 0; i < example_count && !status; ++i) {
        const uint32_t index = font_read32(examples + (size_t)i * 4);
        status = index < session->hit_count
                     ? fbc_append_example(&session->hits[index].spec, &terms, &length, call->words[6])
                     : fbc_no_hit;
    }
    if (!status)
        status = fbc_example_query(session, terms, length, targets, target_count, call->words[5], call->words[6]);
    free(terms);
    return font_result(call, status);
}

static int carbon_FBCBlindExampleSearch(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("Find by Content", "FBCBlindExampleSearch", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    const uint32_t example_count = call->words[1], target_count = call->words[3];
    const FSSpec* examples = example_count ?
        ROMlib_carbon_guest_memory(call->words[0], (size_t)example_count * sizeof *examples, 0) : NULL;
    const FSSpec* targets = target_count ?
        ROMlib_carbon_guest_memory(call->words[2], (size_t)target_count * sizeof *targets, 0) : NULL;
    uint32_t result;
    if (!ROMlib_carbon_frame_word(call, 8, &result))
        return font_result(call, fbc_bad_param);
    Byte* output = font_output(result, 4);
    if (!output)
        return font_result(call, fbc_bad_param);
    font_store32(output, 0);
    if (!examples || (target_count && !targets))
        return font_result(call, fbc_bad_param);
    const uint32_t max_hits = call->words[4], max_words = call->words[5];
    const bool include_remote = (uint8_t)call->words[7] != 0;

    Byte* terms = NULL;
    size_t length = 0;
    OSErr status = noErr;
    for (uint32_t i = 0; i < example_count && !status; ++i)
        status = fbc_append_example(&examples[i], &terms, &length, max_words);
    if (status) {
        free(terms);
        return font_result(call, status);
    }

    _Alignas(8) uint32_t temporary = 0;
    fbc_create(call, US_TO_SYN68K(&temporary), NULL);
    const uint32_t token = CL(temporary);
    fbc_session* session = *fbc_find(token);
    if (!session) {
        free(terms);
        return 1;
    }
    if (!target_count && (uint8_t)call->words[6]) {
        ROMlib_carbon_ppc_frame parameters = *call;
        parameters.words[0] = token;
        parameters.words[1] = include_remote;
        carbon_FBCAddAllVolumesToSession(&parameters);
        status = (int16_t)parameters.words[0];
    }
    else if (!target_count) {
        for (uint32_t i = 0; i < example_count && !status; ++i) {
            const int16_t volume = CW(examples[i].vRefNum);
            if (include_remote || !fbc_remote(volume))
                status = fbc_append_volume(session, volume);
        }
    }
    if (!status)
        status = fbc_example_query(session, terms, length, targets, target_count, max_hits, max_words);
    free(terms);
    if (status) {
        ROMlib_carbon_ppc_frame dispose = {.words = {token}};
        carbon_FBCDestroySearchSession(&dispose);
    }
    else
        font_store32(output, token);
    return font_result(call, status);
}

#endif
