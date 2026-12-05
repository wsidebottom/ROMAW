/*+===================================================================
  File:      language_learning.h

  Summary:   Stages Language Analysis feedback and learns confirmed words.

  Origin:    Japanese Analysis plug-in feedback and confirmation routines.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LANGUAGE_LEARNING_H
#define ROMAW_CARBON_LANGUAGE_LEARNING_H

static const la_learning_item* la_find_learned(const la_environment* environment,
                                               const uint16_t* text, uint32_t available)
{
    const la_learning_item* best = NULL;
    for (const la_learning_item* item = environment->learned; item; item = item->next)
        if (item->reading_length <= available && (!best || item->reading_length > best->reading_length) &&
            !memcmp(item->text, text, item->reading_length * sizeof *text))
            best = item;
    return best;
}

static const uint16_t* la_converted_word(const la_environment* environment,
                                         const uint16_t* text, uint32_t* length)
{
    const la_learning_item* learned = la_find_learned(environment, text, *length);
    if (!learned || learned->reading_length != *length)
        return text;
    *length = learned->word_length;
    return learned->text + learned->reading_length;
}

static OSErr la_feedback_fields(AEDesc* morpheme, uint32_t range[2], AEDesc* word)
{
    const bool native_list = DESC_TYPE(morpheme) == typeAEList;
    AEDesc metadata = {CLC(typeNull), {0}}, homographs = {CLC(typeNull), {0}}, homograph = {CLC(typeNull), {0}};
    AEKeyword key;
    DescType type;
    Size size;
    OSErr status = noErr;
    if (native_list)
        status = C_AEGetNthDesc(morpheme, 1, typeAERecord, &key, &metadata);
    if (!status)
        status = C_AEGetKeyPtr(native_list ? &metadata : morpheme, TICK("lamt"), TICK("lamt"), &type,
                               (Ptr)range, 8, &size);
    if (!status && CL(size) != 8)
        status = la_invalid_path;
    if (!status)
        status = native_list ? C_AEGetNthDesc(morpheme, 2, typeAEList, &key, &homographs)
                             : C_AEGetKeyDesc(morpheme, TICK("lmfh"), typeAEList, &homographs);
    if (!status)
        status = C_AEGetNthDesc(&homographs, 1, native_list ? typeAEList : typeAERecord, &key, &homograph);
    if (!status)
        status = native_list ? C_AEGetNthDesc(&homograph, 1, TICK("utxt"), &key, word)
                             : C_AEGetKeyDesc(&homograph, TICK("ktxt"), TICK("utxt"), word);
    C_AEDisposeDesc(&homograph);
    C_AEDisposeDesc(&homographs);
    C_AEDisposeDesc(&metadata);
    return status;
}

static OSErr la_read_feedback_item(const la_context* context, AEDesc* morpheme, uint32_t base,
                                  la_learning_item** result)
{
    uint32_t range[2] = {0};
    AEDesc word = {CLC(typeNull), {0}};
    OSErr status = la_feedback_fields(morpheme, range, &word);
    uint32_t offset = CL(range[0]), length = CL(range[1]);
    if (DESC_TYPE(morpheme) != typeAEList) {
        if ((offset | length) & 1)
            status = la_invalid_path;
        offset /= 2;
        length /= 2;
    }
    if (!status && (!length || offset > context->length - base || length > context->length - base - offset))
        status = la_invalid_path;
    offset += base;
    const size_t byte_length = (size_t)length * sizeof(uint16_t);
    const Size bytes = status ? 0 : ROMlib_carbon_get_desc_data_size(&word);
    if (!status && (bytes <= 0 || (bytes & 1)))
        status = la_invalid_path;

    la_learning_item* item = NULL;
    if (!status) {
        item = malloc(sizeof *item + (size_t)byte_length + (size_t)bytes);
        if (!item)
            status = memFullErr;
    }
    if (!status) {
        *item = (la_learning_item){.offset = offset, .reading_length = length, .word_length = (uint32_t)bytes / 2};
        memcpy(item->text, context->text + offset, byte_length);
        status = ROMlib_carbon_get_desc_data(&word, (Ptr)(item->text + length), bytes);
    }
    C_AEDisposeDesc(&word);
    if (status)
        free(item);
    else
        *result = item;
    return status;
}

/* Like the plug-in, keep ranges sorted and discard conflicting learning
   paths that cross an existing range from its interior. */
static void la_merge_feedback(la_context* context, la_learning_item* pending, uint32_t operation)
{
    if (!pending && !operation) {
        la_free_learning(context->feedback);
        context->feedback = NULL;
        return;
    }
    la_learning_item** position = &context->feedback;
    while (pending) {
        la_learning_item* item = pending;
        pending = pending->next;
        while (*position && (*position)->offset < item->offset) {
            if ((*position)->offset + (*position)->reading_length > item->offset) {
                la_free_learning(context->feedback);
                context->feedback = NULL;
                free(item);
                la_free_learning(pending);
                return;
            }
            position = &(*position)->next;
        }
        if (*position && (*position)->offset == item->offset && (*position)->reading_length == item->reading_length &&
            (operation == 0 || operation == 2)) {
            if (!operation) {
                la_learning_item* removed = *position;
                *position = removed->next;
                free(removed);
            }
            free(item);
            continue;
        }
        while (*position && (*position)->offset < item->offset + item->reading_length) {
            la_learning_item* removed = *position;
            *position = removed->next;
            free(removed);
        }
        item->next = *position;
        *position = item;
        position = &item->next;
    }
}

static int carbon_LAFeedbackPath(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAFeedbackPath", la_invalid_path);
    const uint32_t operation = call->words[1], base = call->words[2] / 2;
    AERecord* path = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], sizeof *path, 0) : NULL;
    if ((call->words[2] & 1) || base > context->length || (call->words[3] && !path))
        return font_result(call, la_invalid_path);
    int32_t count = 0;
    AEDesc morphemes = {CLC(typeNull), {0}};
    OSErr status = path ? C_AEGetKeyDesc(path, TICK("lmfn"), typeAEList, &morphemes) : noErr;
    if (!status && path)
        status = C_AECountItems(&morphemes, &count);
    la_learning_item* pending = NULL;
    la_learning_item** tail = &pending;
    uint32_t previous_end = base;
    const int32_t items = CL(count);
    for (int32_t i = 0; i < items && !status; ++i) {
        AEDesc morpheme = {CLC(typeNull), {0}};
        AEKeyword key;
        status = C_AEGetNthDesc(&morphemes, i + 1, typeWildCard, &key, &morpheme);
        if (!status)
            status = la_read_feedback_item(context, &morpheme, base, tail);
        C_AEDisposeDesc(&morpheme);
        if (!status) {
            if ((*tail)->offset < previous_end)
                status = la_invalid_path;
            previous_end = (*tail)->offset + (*tail)->reading_length;
            tail = &(*tail)->next;
        }
    }
    C_AEDisposeDesc(&morphemes);
    if (status)
        la_free_learning(pending);
    else
        la_merge_feedback(context, pending, operation);
    return font_result(call, status);
}

static int carbon_LAConfirmMorpheme(ROMlib_carbon_ppc_frame* call)
{
    la_context* context = *la_context_slot(call->words[0]);
    if (!context)
        return la_saved(call, "LAConfirmMorpheme", la_invalid_path);
    while (context->feedback) {
        la_learning_item* item = context->feedback;
        context->feedback = item->next;
        la_learning_item** position = &context->environment->learned;
        while (*position && ((*position)->reading_length != item->reading_length ||
               memcmp((*position)->text, item->text, item->reading_length * sizeof *item->text)))
            position = &(*position)->next;
        if (*position) {
            la_learning_item* replaced = *position;
            *position = replaced->next;
            free(replaced);
        }
        item->next = context->environment->learned;
        context->environment->learned = item;
    }
    return font_result(call, noErr);
}

#endif
