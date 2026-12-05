/*+===================================================================
  File:      language_morphemes.h

  Summary:   Builds native Language Analysis token and morpheme results.

  Classes:   None.

  Functions: Static LanguageAnalysisMgrLib text analysis exports.

  Origin:    LanguageAnalysis.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LANGUAGE_MORPHEMES_H
#define ROMAW_CARBON_LANGUAGE_MORPHEMES_H

#include "rsys/host_names.h"

enum {
    la_no_morpheme = -6989,
    la_invalid_partial_range = -6990,
    la_text_overflow = -6991,
    la_buffer_header = 12,
    la_buffer_record = 20,
};

typedef struct la_lexicon {
    struct la_lexicon* next;
    dcm_record_store store;
} la_lexicon;

static void la_free_lexicon(la_lexicon* lexicon)
{
    while (lexicon) {
        la_lexicon* next = lexicon->next;
        dcm_clear_records(&lexicon->store);
        free(lexicon);
        lexicon = next;
    }
}

static OSErr la_read_lexicon(const la_environment* environment, la_lexicon** result)
{
    la_lexicon** tail = result;
    for (const la_dictionary* dictionary = environment->dictionaries; dictionary; dictionary = dictionary->next) {
        dcm_registered_file* file = *dcm_file_slot(dictionary->id);
        if (!dcm_native_file(file))
            continue;
        la_lexicon* item = calloc(1, sizeof *item);
        if (!item)
            return memFullErr;
        *tail = item;
        const OSErr status = dcm_read_committed(file, &item->store);
        if (status)
            return status;
        tail = &item->next;
    }
    return noErr;
}

static uint32_t la_dictionary_length(const la_lexicon* lexicon, const uint16_t* source, uint32_t remaining)
{
    uint32_t longest = 0;
    for (; lexicon; lexicon = lexicon->next)
        for (const dcm_record* record = lexicon->store.first; record; record = record->next) {
            const uint32_t size = record->key_size / 2;
            if ((record->tag == TICK("yomi") || record->tag == TICK("word")) && !(record->key_size & 1) &&
                size > longest && size <= remaining && !memcmp(record->key, source, record->key_size))
                longest = size;
        }
    return longest;
}

enum la_character_kind { la_punctuation, la_space, la_word, la_hiragana, la_katakana, la_ideograph };

static enum la_character_kind la_classify(uint16_t ch)
{
    if (ch == 0x20 || ch == 0x3000 || (ch >= 9 && ch <= 13))
        return la_space;
    if (ch >= 0x3040 && ch <= 0x309f)
        return la_hiragana;
    if ((ch >= 0x30a0 && ch <= 0x30ff) || (ch >= 0xff66 && ch <= 0xff9f))
        return la_katakana;
    if (ch >= 0x3400 && ch <= 0x9fff)
        return la_ideograph;
    if ((ch >= 'A' && ch <= 'Z') || (ch >= 'a' && ch <= 'z') || (ch >= '0' && ch <= '9') ||
        (ch >= 0xc0 && ch <= 0x2af))
        return la_word;
    return la_punctuation;
}

static uint32_t la_token_length(const la_environment* environment, const la_lexicon* lexicon,
                                const uint16_t* text, uint32_t remaining)
{
    const uint32_t match = la_dictionary_length(lexicon, text, remaining);
    const la_learning_item* learned = la_find_learned(environment, text, remaining);
    if (learned && learned->reading_length >= match)
        return learned->reading_length;
    if (match)
        return match;
    const uint16_t first = CW(text[0]);
    const enum la_character_kind kind = la_classify(first);
    if (kind == la_punctuation)
        return first >= 0xd800 && first <= 0xdbff && remaining > 1 &&
                       CW(text[1]) >= 0xdc00 && CW(text[1]) <= 0xdfff ? 2 : 1;
    uint32_t size = 1;
    while (size < remaining && la_classify(CW(text[size])) == kind &&
           !la_dictionary_length(lexicon, text + size, remaining - size) &&
           !la_find_learned(environment, text + size, remaining - size))
        ++size;
    return size;
}

static OSErr la_segment(const la_environment* environment, const uint16_t* text, uint32_t length,
                        la_token** result, uint32_t* count)
{
    *count = 0;
    *result = NULL;
    if (!length)
        return noErr;
    la_token* tokens = calloc(length, sizeof *tokens);
    if (!tokens)
        return memFullErr;
    la_lexicon* lexicon = NULL;
    const OSErr status = la_read_lexicon(environment, &lexicon);
    if (!status)
        for (uint32_t offset = 0; offset < length;) {
            const uint32_t size = la_token_length(environment, lexicon, text + offset, length - offset);
            tokens[(*count)++] = (la_token){offset, size};
            offset += size;
        }
    la_free_lexicon(lexicon);
    if (status)
        free(tokens);
    else
        *result = tokens;
    return status;
}

static const uint16_t* la_text_input(uint32_t address, uint32_t length)
{
    return address && length <= INT32_MAX / 2 ?
        ROMlib_carbon_try_guest_memory(address, (size_t)length * 2, 0) : NULL;
}

static OSErr la_put_scalar(AERecord* record, uint32_t tag, const void* data, Size size)
{
    AEDesc value = {CLC(typeNull), {0}};
    OSErr status = C_AECreateDesc(tag, (Ptr)data, size, &value);
    if (!status)
        status = C_AEPutKeyDesc(record, tag, &value);
    C_AEDisposeDesc(&value);
    return status;
}

static OSErr la_make_path(const la_environment* environment, const uint16_t* text, const la_token* tokens, uint32_t count, AEDesc* result)
{
    AEDesc path = {CLC(typeNull), {0}}, morphemes = {CLC(typeNull), {0}};
    OSErr status = C_AECreateList(NULL, 0, TRUE, &path);
    if (!status)
        status = C_AECreateList(NULL, 0, FALSE, &morphemes);
    for (uint32_t i = 0; i < count && !status; ++i) {
        AEDesc morpheme = {CLC(typeNull), {0}}, metadata = {CLC(typeNull), {0}}, homographs = {CLC(typeNull), {0}};
        AEDesc homograph = {CLC(typeNull), {0}}, word = {CLC(typeNull), {0}};
        const la_token* token = &tokens[i];
        const uint32_t range[] = {CL(token->offset), CL(token->length)};
        const uint32_t pos = 0;
        status = C_AECreateList(NULL, 0, FALSE, &morpheme);
        if (!status)
            status = C_AECreateList(NULL, 0, TRUE, &metadata);
        if (!status)
            status = la_put_scalar(&metadata, TICK("lamt"), range, sizeof range);
        if (!status)
            status = la_put_scalar(&metadata, TICK("lamc"), &pos, sizeof pos);
        if (!status)
            status = C_AEPutDesc(&morpheme, 0, &metadata);
        if (!status)
            status = C_AECreateList(NULL, 0, FALSE, &homographs);
        if (!status)
            status = C_AECreateList(NULL, 0, FALSE, &homograph);
        if (!status) {
            uint32_t length = token->length;
            const uint16_t* converted = la_converted_word(environment, text + token->offset, &length);
            status = C_AECreateDesc(TICK("utxt"), (Ptr)converted, length * 2, &word);
        }
        if (!status)
            status = C_AEPutDesc(&homograph, 0, &word);
        if (!status)
            status = C_AEPutDesc(&homographs, 0, &homograph);
        if (!status)
            status = C_AEPutDesc(&morpheme, 0, &homographs);
        if (!status)
            status = C_AEPutDesc(&morphemes, 0, &morpheme);
        C_AEDisposeDesc(&word);
        C_AEDisposeDesc(&homograph);
        C_AEDisposeDesc(&homographs);
        C_AEDisposeDesc(&metadata);
        C_AEDisposeDesc(&morpheme);
    }
    if (!status)
        status = C_AEPutKeyDesc(&path, TICK("lmfn"), &morphemes);
    C_AEDisposeDesc(&morphemes);
    if (!status)
        *result = path;
    else
        C_AEDisposeDesc(&path);
    return status;
}

static void la_reset_context(la_context* context)
{
    free(context->text);
    free(context->tokens);
    la_free_learning(context->feedback);
    context->feedback = NULL;
    context->text = NULL;
    context->tokens = NULL;
    context->length = 0;
    context->count = 0;
}

static int carbon_LAResetAnalysis(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAResetAnalysis", la_invalid_path);
    la_reset_context(context);
    return font_result(call, noErr);
}

static int la_continuous_analysis(ROMlib_carbon_ppc_frame* call, la_context* context,
                                  const uint16_t* input, uint32_t length)
{
    Byte* modified = font_output(call->words[6], 1);
    if ((length && !input) || !modified || call->words[4] || call->words[5])
        return font_result(call, paramErr);
    const uint32_t previous = (uint8_t)call->words[3] ? context->length : 0;
    if (length > INT32_MAX / 2 - previous)
        return font_result(call, la_text_overflow);
    const uint32_t total = previous + length;
    uint16_t* text = total ? malloc((size_t)total * 2) : NULL;
    if (total && !text)
        return font_result(call, memFullErr);
    if (previous)
        memcpy(text, context->text, (size_t)previous * 2);
    if (length)
        memcpy(text + previous, input, (size_t)length * 2);
    la_token* tokens;
    uint32_t count;
    const OSErr status = la_segment(context->environment, text, total, &tokens, &count);
    if (status)
        free(text);
    else {
        *modified = total != context->length || (total && memcmp(text, context->text, (size_t)total * 2));
        la_learning_item* feedback = previous ? context->feedback : NULL;
        if (previous)
            context->feedback = NULL;
        la_reset_context(context);
        context->feedback = feedback;
        context->text = text;
        context->length = total;
        context->tokens = tokens;
        context->count = count;
    }
    return font_result(call, status);
}

static OSErr la_legacy_text(uint32_t address, uint32_t length, uint16_t** result)
{
    *result = NULL;
    if (!length)
        return noErr;
    if (length > INT32_MAX / 2)
        return la_text_overflow;
    const Byte* input = address ? ROMlib_carbon_try_guest_memory(address, length, 0) : NULL;
    if (!input)
        return paramErr;
    uint16_t* converted = malloc((size_t)length * sizeof *converted);
    if (!converted)
        return memFullErr;
    for (uint32_t i = 0; i < length; ++i)
        converted[i] = CW(ROMlib_macroman_character_to_unicode(input[i]));
    *result = converted;
    return noErr;
}

static int carbon_LAContinuousMorphemeAnalysis(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAContinuousMorphemeAnalysis", la_invalid_path);
    const uint32_t length = call->words[2];
    return la_continuous_analysis(call, context, la_text_input(call->words[1], length), length);
}

static int carbon_LAContinuousMorphemeAnalysisPriv(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAContinuousMorphemeAnalysisPriv", la_invalid_path);
    const uint32_t length = call->words[2];
    uint16_t* text;
    const OSErr status = la_legacy_text(call->words[1], length, &text);
    if (status)
        return font_result(call, status);
    const int result = la_continuous_analysis(call, context, text, length);
    free(text);
    return result;
}

static int la_get_morphemes(ROMlib_carbon_ppc_frame* call, const char* name)
{
    const la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, name, la_invalid_path);
    AEDesc* output = font_output(call->words[1], sizeof *output);
    if (!output)
        return font_result(call, paramErr);
    if (!context->count)
        return font_result(call, la_no_morpheme);
    return font_result(call, la_make_path(context->environment, context->text, context->tokens, context->count, output));
}

static int carbon_LAGetMorphemes(ROMlib_carbon_ppc_frame* call)
{
    return la_get_morphemes(call, "LAGetMorphemes");
}

static int carbon_LAGetMorphemesPriv(ROMlib_carbon_ppc_frame* call)
{
    return la_get_morphemes(call, "LAGetMorphemesPriv");
}

static int carbon_LAShiftMorphemes(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAShiftMorphemes", la_invalid_path);
    Byte* length = font_output(call->words[3], 4);
    AEDesc* output = call->words[2] ? font_output(call->words[2], sizeof *output) : NULL;
    uint32_t count = call->words[1] ? call->words[1] : context->count;
    if (!length || (call->words[2] && !output) || count > context->count)
        return font_result(call, paramErr);
    if (!count)
        return font_result(call, la_no_morpheme);
    const OSErr status = output ? la_make_path(context->environment, context->text, context->tokens, count, output) : noErr;
    if (!status) {
        const la_token* last = &context->tokens[count - 1];
        const uint32_t shifted = last->offset + last->length;
        context->length -= shifted;
        context->count -= count;
        memmove(context->text, context->text + shifted, (size_t)context->length * 2);
        memmove(context->tokens, context->tokens + count, context->count * sizeof *context->tokens);
        for (uint32_t i = 0; i < context->count; ++i)
            context->tokens[i].offset -= shifted;
        while (context->feedback && context->feedback->offset < shifted) {
            la_learning_item* removed = context->feedback;
            context->feedback = removed->next;
            free(removed);
        }
        for (la_learning_item* item = context->feedback; item; item = item->next)
            item->offset -= shifted;
        font_store32(length, shifted);
    }
    return font_result(call, status);
}

static OSErr la_append_partial_morpheme(const la_environment* environment, AEDesc* pool, const uint16_t* text, const la_token* token)
{
    AEDesc morpheme = {CLC(typeNull), {0}}, homographs = {CLC(typeNull), {0}}, homograph = {CLC(typeNull), {0}};
    const uint32_t range[] = {CL(token->offset * 2), CL(token->length * 2)};
    uint16_t part_of_speech = 0;
    OSErr status = C_AECreateList(NULL, 0, TRUE, &morpheme);
    if (!status)
        status = la_put_scalar(&morpheme, TICK("lamt"), range, sizeof range);
    if (!status)
        status = C_AEPutKeyPtr(&morpheme, TICK("lamc"), TICK("shor"), (Ptr)&part_of_speech, sizeof part_of_speech);
    if (!status)
        status = C_AECreateList(NULL, 0, FALSE, &homographs);
    if (!status)
        status = C_AECreateList(NULL, 0, TRUE, &homograph);
    if (!status) {
        uint32_t length = token->length;
        const uint16_t* converted = la_converted_word(environment, text + token->offset, &length);
        status = C_AEPutKeyPtr(&homograph, TICK("ktxt"), TICK("utxt"), (Ptr)converted, length * 2);
    }
    if (!status)
        status = C_AEPutDesc(&homographs, 0, &homograph);
    if (!status)
        status = C_AEPutKeyDesc(&morpheme, TICK("lmfh"), &homographs);
    if (!status)
        status = C_AEPutDesc(pool, 0, &morpheme);
    C_AEDisposeDesc(&homograph);
    C_AEDisposeDesc(&homographs);
    C_AEDisposeDesc(&morpheme);
    return status;
}

static OSErr la_partial_bundle(const la_environment* environment, const uint16_t* text, uint32_t length, const la_token* tokens, uint32_t count,
                                AEDesc* output)
{
    AEDesc bundle = {CLC(typeNull), {0}}, morphemes = {CLC(typeNull), {0}};
    AEDesc path = {CLC(typeNull), {0}}, paths = {CLC(typeNull), {0}}, indices = {CLC(typeNull), {0}};
    OSErr status = C_AECreateList(NULL, 0, FALSE, &morphemes);
    if (!status)
        status = C_AECreateList(NULL, 0, FALSE, &indices);
    for (uint32_t i = 0; i < count && !status; ++i) {
        uint32_t index = CL(i + 1);
        status = la_append_partial_morpheme(environment, &morphemes, text, &tokens[i]);
        if (!status)
            status = C_AEPutPtr(&indices, 0, TICK("long"), (Ptr)&index, sizeof index);
    }
    if (!status)
        status = C_AECreateList(NULL, 0, FALSE, &paths);
    if (!status)
        status = C_AECreateList(NULL, 0, TRUE, &path);
    if (!status)
        status = C_AEPutKeyDesc(&path, TICK("lmfn"), &indices);
    if (!status)
        status = C_AEPutKeyPtr(&path, TICK("eval"), TICK("long"), (Ptr)&(uint32_t){0}, 4);
    if (!status)
        status = C_AEPutDesc(&paths, 0, &path);
    if (!status)
        status = C_AECreateList(NULL, 0, TRUE, &bundle);
    if (!status)
        status = C_AEPutKeyPtr(&bundle, TICK("ktxt"), TICK("utxt"), (Ptr)text, length * 2);
    if (!status)
        status = C_AEPutKeyDesc(&bundle, TICK("lmfp"), &paths);
    if (!status)
        status = C_AEPutKeyDesc(&bundle, TICK("lmfn"), &morphemes);
    C_AEDisposeDesc(&morphemes);
    C_AEDisposeDesc(&indices);
    C_AEDisposeDesc(&path);
    C_AEDisposeDesc(&paths);
    if (!status)
        *output = bundle;
    else
        C_AEDisposeDesc(&bundle);
    return status;
}

/* The private ABI uses UTF-16 byte ranges and passes five words to the
   filter. The native analyzer currently produces one candidate path. */
static int carbon_LAReanalyzePartially(ROMlib_carbon_ppc_frame* call)
{
    const la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAReanalyzePartially", la_invalid_path);
    const uint32_t start = call->words[1] / 2, length = call->words[2] / 2;
    AEDesc* output = font_output(call->words[6], sizeof *output);
    if (!output)
        return font_result(call, paramErr);
    if (((call->words[1] | call->words[2]) & 1) || start >= context->length ||
        length > context->length - start)
        return font_result(call, la_invalid_partial_range);
    if (!length || !call->words[3]) {
        *output = (AEDesc){CLC(typeNull), {0}};
        return font_result(call, la_invalid_partial_range);
    }
    void* filter = call->words[4] ? ROMlib_carbon_try_guest_memory(call->words[4], 8, 0) : NULL;
    if (call->words[4] && !filter)
        return font_result(call, paramErr);
    /* A guest callback may reset or close the context. Keep a snapshot
       for this operation and validate the result address after callbacks. */
    uint16_t* text = malloc((size_t)length * sizeof *text);
    if (!text)
        return font_result(call, memFullErr);
    memcpy(text, context->text + start, (size_t)length * sizeof *text);
    la_token* tokens;
    uint32_t count, state = 0;
    OSErr status = la_segment(context->environment, text, length, &tokens, &count);
    AEDesc bundle = {CLC(typeNull), {0}};
    if (!status)
        status = la_partial_bundle(context->environment, text, length, tokens, count, &bundle);
    free(text);
    for (uint32_t i = 0; filter && !status && i < count; ++i) {
        const uint32_t args[] = {(start + tokens[i].offset) * 2, state, tokens[i].length * 2, 0, call->words[5]};
        if (!ROMlib_carbon_invoke_callback(filter, args, NELEM(args), &state)) {
            free(tokens);
            C_AEDisposeDesc(&bundle);
            return 0;
        }
        state = (uint16_t)state;
        if (state == UINT16_MAX)
            status = la_invalid_partial_range;
    }
    output = font_output(call->words[6], sizeof *output);
    if (!output)
        status = paramErr;
    if (!status)
        *output = bundle;
    else {
        if (output)
            *output = (AEDesc){CLC(typeNull), {0}};
        C_AEDisposeDesc(&bundle);
    }
    free(tokens);
    return font_result(call, status);
}

static int la_morpheme_analysis(ROMlib_carbon_ppc_frame* call, const la_context* context,
                                const uint16_t* text, uint32_t length)
{
    AEDesc* output = font_output(call->words[6], sizeof *output);
    if ((length && !text) || !output || call->words[3] || call->words[4])
        return font_result(call, paramErr);
    la_token* tokens;
    uint32_t count;
    OSErr status = la_segment(context->environment, text, length, &tokens, &count);
    AEDesc path = {CLC(typeNull), {0}}, paths = {CLC(typeNull), {0}}, bundle = {CLC(typeNull), {0}};
    if (!status && call->words[5])
        status = la_make_path(context->environment, text, tokens, count, &path);
    if (!status)
        status = C_AECreateList(NULL, 0, FALSE, &paths);
    if (!status && call->words[5])
        status = C_AEPutDesc(&paths, 0, &path);
    if (!status)
        status = C_AECreateList(NULL, 0, TRUE, &bundle);
    if (!status)
        status = C_AEPutKeyDesc(&bundle, TICK("lmfp"), &paths);
    C_AEDisposeDesc(&path);
    C_AEDisposeDesc(&paths);
    free(tokens);
    if (!status)
        *output = bundle;
    else
        C_AEDisposeDesc(&bundle);
    return font_result(call, status);
}

static int carbon_LAMorphemeAnalysis(ROMlib_carbon_ppc_frame* call)
{
    const la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAMorphemeAnalysis", la_invalid_path);
    const uint32_t length = call->words[2];
    return la_morpheme_analysis(call, context, la_text_input(call->words[1], length), length);
}

static int carbon_LAMorphemeAnalysisPriv(ROMlib_carbon_ppc_frame* call)
{
    const la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAMorphemeAnalysisPriv", la_invalid_path);
    const uint32_t length = call->words[2];
    uint16_t* text;
    const OSErr status = la_legacy_text(call->words[1], length, &text);
    if (status)
        return font_result(call, status);
    const int result = la_morpheme_analysis(call, context, text, length);
    free(text);
    return result;
}

static int carbon_LATextToMorphemes(ROMlib_carbon_ppc_frame* call)
{
    const la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LATextToMorphemes", la_invalid_path);
    const uint32_t encoding = call->words[1], length = call->words[2], capacity = call->words[4];
    const bool unicode = encoding >= 0x100 && encoding <= 0x103;
    uint32_t address;
    if ((!unicode && encoding) || (unicode && (length & 1)) || call->words[6] ||
        !ROMlib_carbon_frame_word(call, 8, &address))
        return font_result(call, paramErr);
    const Byte* input = length && call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], length, 0) : NULL;
    Byte* accepted = font_output(call->words[7], 4);
    Byte* output = font_output(address, capacity);
    if ((length && !input) || !accepted || !output || capacity < la_buffer_header)
        return font_result(call, paramErr);
    const uint32_t units = unicode ? length / 2 : length;
    uint16_t* text = units ? malloc((size_t)units * 2) : NULL;
    if (units && !text)
        return font_result(call, memFullErr);
    if (unicode && length)
        memcpy(text, input, length);
    else
        for (uint32_t i = 0; i < units; ++i)
            text[i] = CW(ROMlib_macroman_character_to_unicode(input[i]));

    la_token* tokens;
    uint32_t count;
    const OSErr status = la_segment(context->environment, text, units, &tokens, &count);
    free(text);
    if (status)
        return font_result(call, status);
    const uint32_t width = unicode ? 2 : 1;
    if (count && !(call->words[5] & 1) && tokens[count - 1].offset + tokens[count - 1].length == units)
        --count;
    uint32_t copied = 0, processed = 0;
    for (; copied < count; ++copied) {
        const uint32_t end = (tokens[copied].offset + tokens[copied].length) * width;
        if ((uint64_t)la_buffer_header + ((uint64_t)copied + 1) * la_buffer_record + end > capacity)
            break;
        processed = end;
    }
    const size_t text_offset = la_buffer_header + (size_t)copied * la_buffer_record;
    if (processed)
        memmove(output + text_offset, input, processed);
    for (uint32_t i = 0; i < copied; ++i) {
        const uint32_t offset = tokens[i].offset * width, size = tokens[i].length * width;
        Byte* record = output + la_buffer_header + (size_t)i * la_buffer_record;
        font_store32(record, size);
        font_store32(record + 4, call->words[3] + offset);
        font_store32(record + 8, size);
        font_store32(record + 12, address + text_offset + offset);
        font_store32(record + 16, 0);
    }
    font_store32(output, copied);
    font_store32(output + 4, processed);
    font_store32(output + 8, processed);
    font_store32(accepted, processed);
    free(tokens);
    return font_result(call, copied < count ? la_text_overflow : noErr);
}

static int carbon_LAAddNewWord(ROMlib_carbon_ppc_frame* call)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LAAddNewWord", la_no_environment);
    const FSSpec* spec = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *spec, 0) : NULL;
    const AEDesc* data = dcm_record_descriptor(call->words[2]);
    if (!spec || spec->name[0] >= sizeof spec->name || !data || DESC_TYPE(data) != typeAERecord)
        return font_result(call, paramErr);
    const dcm_registered_file* dictionary = dcm_find_spec(spec);
    if (!dcm_native_file(dictionary) || !*la_dictionary_slot(environment, dictionary->identifier))
        return font_result(call, la_dictionary_not_open);

    AEDesc reading = {CLC(typeNull), {0}};
    OSErr status = C_AEGetKeyDesc((AERecord*)data, TICK("yomi"), TICK("utxt"), &reading);
    const Size length = status ? 0 : ROMlib_carbon_get_desc_data_size(&reading);
    if (!status && (length <= 0 || (length & 1)))
        status = dcm_bad_key;
    Ptr key = !status ? NewPtr(length) : NULL;
    if (!status)
        status = key ? ROMlib_carbon_get_desc_data(&reading, key, length) : memFullErr;
    C_AEDisposeDesc(&reading);

    _Alignas(8) uint32_t reference = 0, identity = 0;
    if (!status) {
        ROMlib_carbon_ppc_frame begin = {.words = {dictionary->identifier, 0, 0, US_TO_SYN68K(&reference)}};
        carbon_DCMOpenDictionary(&begin);
        status = (int16_t)begin.words[0];
    }
    const uint32_t token = CL(reference);
    if (!status) {
        ROMlib_carbon_ppc_frame lock = {.words = {token, 0}};
        carbon_DCMGetDictionaryWriteAccess(&lock);
        status = (int16_t)lock.words[0];
        if (!status) {
            ROMlib_carbon_ppc_frame add = {
                .words = {token, TICK("yomi"), length, US_TO_SYN68K(key), 0, call->words[2], US_TO_SYN68K(&identity)},
            };
            carbon_DCMAddRecord(&add);
            status = (int16_t)add.words[0];
            ROMlib_carbon_ppc_frame finish = {.words = {token, status == noErr}};
            carbon_DCMReleaseDictionaryWriteAccess(&finish);
            if (!status)
                status = (int16_t)finish.words[0];
        }
    }
    if (token) {
        ROMlib_carbon_ppc_frame close = {.words = {token}};
        carbon_DCMCloseDictionary(&close);
        if (!status)
            status = (int16_t)close.words[0];
    }
    if (key)
        DisposPtr(key);
    return font_result(call, status);
}

#endif
