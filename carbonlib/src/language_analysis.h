/*+===================================================================
  File:      language_analysis.h

  Summary:   Implements native Language Analysis environments and contexts.

  Classes:   None.

  Functions: Static LanguageAnalysisMgrLib environment and dictionary exports.

  Origin:    LanguageAnalysis.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LANGUAGE_ANALYSIS_H
#define ROMAW_CARBON_LANGUAGE_ANALYSIS_H

enum {
    la_native_environment = 0xe7000001,
    la_environment_busy = -6985,
    la_no_environment = -6986,
    la_duplicate_environment = -6987,
    la_invalid_path = -6988,
    la_dictionary_not_open = -6992,
    la_property_error = -6999,
};

typedef struct la_dictionary {
    struct la_dictionary* next;
    uint32_t id;
    int32_t weight;
} la_dictionary;

typedef struct la_learning_item {
    struct la_learning_item* next;
    uint32_t offset;
    uint32_t reading_length;
    uint32_t word_length;
    uint16_t text[];
} la_learning_item;

typedef struct la_environment {
    struct la_environment* next;
    la_dictionary* dictionaries;
    la_learning_item* learned;
    uint32_t token;
    size_t contexts;
    AERecord properties;
    Str63 name;
} la_environment;

typedef struct {
    uint32_t offset;
    uint32_t length;
} la_token;

typedef struct la_context {
    struct la_context* next;
    la_environment* environment;
    la_learning_item* feedback;
    uint32_t token;
    uint16_t* text;
    uint32_t length;
    la_token* tokens;
    uint32_t count;
} la_context;

static la_environment la_default = {
    .token = la_native_environment,
    .name = {19, 'R', 'O', 'M', 'A', 'W', ' ', 'T', 'e', 'x', 't', ' ', 'A', 'n', 'a', 'l', 'y', 's', 'i', 's'},
};
static uint32_t la_environment_serial = la_native_environment;
static uint32_t la_context_serial = 0xe6000000;
static la_context* la_contexts;

static int la_saved(ROMlib_carbon_ppc_frame* call, const char* name, int32_t missing)
{
    ROMlib_carbon_reference original;
    const uint32_t prefix = call->words[0] >> 24;
    if (prefix != 0xe7 && prefix != 0xe6 && ROMlib_carbon_load_reference("LanguageAnalysisMgrLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, missing);
}

static la_environment* la_find_environment(uint32_t token)
{
    for (la_environment* environment = &la_default; environment; environment = environment->next)
        if (environment->token == token)
            return environment;
    return NULL;
}

static la_environment* la_named_environment(const Byte* name)
{
    for (la_environment* environment = &la_default; environment; environment = environment->next)
        if (EqualString(environment->name, (StringPtr)name, FALSE, TRUE))
            return environment;
    return NULL;
}

static const Byte* la_name(uint32_t address)
{
    const Byte* name = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    return name && name[0] && name[0] <= 63 ? ROMlib_carbon_try_guest_memory(address, name[0] + 1u, 0) : NULL;
}

static int carbon_LAGetEnvironmentList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (!la_default.next && ROMlib_carbon_load_reference("LanguageAnalysisMgrLib", "LAGetEnvironmentList", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    Byte* count = font_output(call->words[1], 4);
    if (!count)
        return font_result(call, paramErr);
    uint32_t total = 0;
    for (const la_environment* environment = &la_default; environment; environment = environment->next)
        ++total;
    const uint32_t capacity = call->words[0] < total ? call->words[0] : total;
    Byte* list = capacity ? font_output(call->words[2], (size_t)capacity * 4) : NULL;
    if (capacity && !list)
        return font_result(call, paramErr);
    const la_environment* environment = &la_default;
    for (uint32_t i = 0; i < capacity; ++i, environment = environment->next)
        font_store32(list + i * 4, environment->token);
    font_store32(count, total);
    return font_result(call, noErr);
}

static int carbon_LAGetEnvironmentName(ROMlib_carbon_ppc_frame* call)
{
    const la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LAGetEnvironmentName", la_no_environment);
    const size_t length = environment->name[0] + 1;
    Byte* output = font_output(call->words[1], length);
    if (!output)
        return font_result(call, paramErr);
    memcpy(output, environment->name, length);
    return font_result(call, noErr);
}

static int carbon_LAGetEnvironmentRef(ROMlib_carbon_ppc_frame* call)
{
    const Byte* name = la_name(call->words[0]);
    Byte* output = font_output(call->words[1], 4);
    if (!name || !output)
        return font_result(call, paramErr);
    const la_environment* environment = la_named_environment(name);
    if (!environment)
        return la_saved(call, "LAGetEnvironmentRef", la_no_environment);
    font_store32(output, environment->token);
    return font_result(call, noErr);
}

static void la_free_learning(la_learning_item* item)
{
    while (item) {
        la_learning_item* next = item->next;
        free(item);
        item = next;
    }
}

static void la_free_dictionaries(la_dictionary* list)
{
    while (list) {
        la_dictionary* next = list->next;
        free(list);
        list = next;
    }
}

static int carbon_LACreateCustomEnvironment(ROMlib_carbon_ppc_frame* call)
{
    const la_environment* base = la_find_environment(call->words[0]);
    if (!base)
        return la_saved(call, "LACreateCustomEnvironment", la_no_environment);
    const Byte* name = la_name(call->words[1]);
    Byte* output = font_output(call->words[3], 4);
    if (!name || !output)
        return font_result(call, paramErr);
    if ((uint8_t)call->words[2])
        return font_result(call, la_property_error);
    if (la_named_environment(name))
        return font_result(call, la_duplicate_environment);
    la_environment* environment = la_environment_serial < 0xe7ffffff ? calloc(1, sizeof *environment) : NULL;
    if (!environment)
        return font_result(call, memFullErr);
    la_dictionary** tail = &environment->dictionaries;
    for (const la_dictionary* entry = base->dictionaries; entry; entry = entry->next) {
        la_dictionary* copy = malloc(sizeof *copy);
        if (!copy) {
            la_free_dictionaries(environment->dictionaries);
            free(environment);
            return font_result(call, memFullErr);
        }
        *copy = (la_dictionary){.id = entry->id, .weight = entry->weight};
        *tail = copy;
        tail = &copy->next;
    }
    if (HIDDEN_RAW(base->properties.dataHandle)) {
        const OSErr status = C_AEDuplicateDesc((AEDesc*)&base->properties, &environment->properties);
        if (status) {
            la_free_dictionaries(environment->dictionaries);
            free(environment);
            return font_result(call, status);
        }
    }
    memcpy(environment->name, name, name[0] + 1u);
    environment->token = ++la_environment_serial;
    environment->next = la_default.next;
    la_default.next = environment;
    font_store32(output, environment->token);
    return font_result(call, noErr);
}

static int carbon_LADeleteCustomEnvironment(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[0] == la_native_environment)
        return font_result(call, la_environment_busy);
    la_environment** link = &la_default.next;
    while (*link && (*link)->token != call->words[0])
        link = &(*link)->next;
    if (!*link)
        return la_saved(call, "LADeleteCustomEnvironment", la_no_environment);
    la_environment* environment = *link;
    if (environment->contexts)
        return font_result(call, la_environment_busy);
    *link = environment->next;
    if (HIDDEN_RAW(environment->properties.dataHandle))
        C_AEDisposeDesc(&environment->properties);
    la_free_dictionaries(environment->dictionaries);
    la_free_learning(environment->learned);
    free(environment);
    return font_result(call, noErr);
}

static int carbon_LAGetEnvironmentProperty(ROMlib_carbon_ppc_frame* call)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LAGetEnvironmentProperty", la_no_environment);
    AEDesc* output = font_output(call->words[2], sizeof *output);
    if (!output || !call->words[1])
        return font_result(call, paramErr);
    if (!HIDDEN_RAW(environment->properties.dataHandle))
        return font_result(call, la_property_error);

    AEDesc value = {CLC(typeNull), {0}};
    const OSErr status = C_AEGetKeyDesc(&environment->properties, call->words[1], typeWildCard, &value);
    if (!status)
        *output = value;
    return font_result(call, status == errAEDescNotFound ? la_property_error : status);
}

static int carbon_LASetEnvironmentProperty(ROMlib_carbon_ppc_frame* call)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LASetEnvironmentProperty", la_no_environment);
    AEDesc* input = call->words[2] ? ROMlib_carbon_try_guest_memory(call->words[2], sizeof *input, 0) : NULL;
    Byte* detail = call->words[3] ? font_output(call->words[3], 4) : NULL;
    if (!input || !call->words[1] || (call->words[3] && !detail))
        return font_result(call, paramErr);

    AERecord properties = {CLC(typeNull), {0}};
    OSErr status = HIDDEN_RAW(environment->properties.dataHandle)
                       ? C_AEDuplicateDesc(&environment->properties, &properties)
                       : C_AECreateList(NULL, 0, TRUE, &properties);
    if (!status)
        status = C_AEPutKeyDesc(&properties, call->words[1], input);
    if (!status) {
        if (HIDDEN_RAW(environment->properties.dataHandle))
            C_AEDisposeDesc(&environment->properties);
        environment->properties = properties;
    }
    else if (HIDDEN_RAW(properties.dataHandle)) {
        C_AEDisposeDesc(&properties);
    }
    if (detail)
        font_store32(detail, status);
    return font_result(call, status);
}

static la_context** la_context_slot(uint32_t token)
{
    la_context** link = &la_contexts;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static int la_open_context(ROMlib_carbon_ppc_frame* call, const char* name, bool require_output)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, name, la_no_environment);
    Byte* output = call->words[1] ? font_output(call->words[1], 4) : NULL;
    if (!output)
        return font_result(call, (require_output || call->words[1]) ? paramErr : noErr);
    la_context* context = la_context_serial < 0xe6ffffff ? calloc(1, sizeof *context) : NULL;
    if (!context)
        return font_result(call, memFullErr);
    *context = (la_context){.next = la_contexts, .environment = environment, .token = ++la_context_serial};
    la_contexts = context;
    ++environment->contexts;
    font_store32(output, context->token);
    return font_result(call, noErr);
}

static int carbon_LAOpenAnalysisContext(ROMlib_carbon_ppc_frame* call)
{
    return la_open_context(call, "LAOpenAnalysisContext", true);
}

static int carbon_LAOpenContext(ROMlib_carbon_ppc_frame* call)
{
    return la_open_context(call, "LAOpenContext", false);
}

static int la_close_context(ROMlib_carbon_ppc_frame* call, const char* name)
{
    la_context** link = la_context_slot(call->words[0]);
    if (!*link)
        return la_saved(call, name, la_invalid_path);
    la_context* context = *link;
    *link = context->next;
    --context->environment->contexts;
    free(context->text);
    free(context->tokens);
    la_free_learning(context->feedback);
    free(context);
    return font_result(call, noErr);
}

static int carbon_LACloseAnalysisContext(ROMlib_carbon_ppc_frame* call)
{
    return la_close_context(call, "LACloseAnalysisContext");
}

static int carbon_LACloseContext(ROMlib_carbon_ppc_frame* call)
{
    return la_close_context(call, "LACloseContext");
}

static la_dictionary** la_dictionary_slot(la_environment* environment, uint32_t id)
{
    la_dictionary** link = &environment->dictionaries;
    while (*link && (*link)->id != id)
        link = &(*link)->next;
    return link;
}

static int la_update_dictionary(ROMlib_carbon_ppc_frame* call, bool add)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, add ? "LAOpenDictionary" : "LACloseDictionary", la_no_environment);
    const FSSpec* spec = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *spec, 0) : NULL;
    if (!spec || spec->name[0] >= sizeof spec->name)
        return font_result(call, paramErr);
    const dcm_registered_file* file = dcm_find_spec(spec);
    if (!dcm_native_file(file))
        return font_result(call, la_dictionary_not_open);
    la_dictionary** link = la_dictionary_slot(environment, file->identifier);
    if (add) {
        if (!*link) {
            link = &environment->dictionaries;
            while (*link && (*link)->weight >= 0)
                link = &(*link)->next;
            la_dictionary* entry = calloc(1, sizeof *entry);
            if (!entry)
                return font_result(call, memFullErr);
            entry->id = file->identifier;
            entry->next = *link;
            *link = entry;
        }
    }
    else {
        if (!*link)
            return font_result(call, la_dictionary_not_open);
        la_dictionary* entry = *link;
        *link = entry->next;
        free(entry);
    }
    return font_result(call, noErr);
}

static int carbon_LAOpenDictionary(ROMlib_carbon_ppc_frame* call)
{
    return la_update_dictionary(call, true);
}

/* The Japanese Analysis plug-in decodes ladw (signed weight) and ladf
   (FSSpec), then updates the current environment in descending weight order. */
static int carbon_LAOpenDictionaryPriv(ROMlib_carbon_ppc_frame* call)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LAOpenDictionaryPriv", la_no_environment);

    AERecord* property = (AERecord*)dcm_record_descriptor(call->words[1]);
    if (!property || DESC_TYPE(property) != typeAERecord)
        return font_result(call, paramErr);

    uint32_t guest_weight;
    FSSpec spec;
    DescType type;
    Size size;
    OSErr status = C_AEGetKeyPtr(property, TICK("ladw"), TICK("long"), &type,
                                 (Ptr)&guest_weight, sizeof guest_weight, &size);
    if (status)
        return font_result(call, status);
    if (CL(size) != sizeof guest_weight)
        return font_result(call, paramErr);
    status = C_AEGetKeyPtr(property, TICK("ladf"), TICK("fss "), &type, (Ptr)&spec, sizeof spec, &size);
    if (status)
        return font_result(call, status);
    if (CL(size) != sizeof spec || spec.name[0] >= sizeof spec.name)
        return font_result(call, paramErr);
    const dcm_registered_file* file = dcm_find_spec(&spec);
    if (!dcm_native_file(file))
        return font_result(call, la_dictionary_not_open);

    la_dictionary** existing = la_dictionary_slot(environment, file->identifier);
    la_dictionary* entry = *existing;
    if (entry)
        *existing = entry->next;
    else {
        entry = malloc(sizeof *entry);
        if (!entry)
            return font_result(call, memFullErr);
    }
    entry->id = file->identifier;
    entry->weight = (int32_t)CL(guest_weight);
    la_dictionary** position = &environment->dictionaries;
    while (*position && (*position)->weight > entry->weight)
        position = &(*position)->next;
    entry->next = *position;
    *position = entry;
    return font_result(call, noErr);
}

static int carbon_LACloseDictionary(ROMlib_carbon_ppc_frame* call)
{
    return la_update_dictionary(call, false);
}

static int carbon_LAListAvailableDictionaries(ROMlib_carbon_ppc_frame* call)
{
    la_environment* environment = la_find_environment(call->words[0]);
    if (!environment)
        return la_saved(call, "LAListAvailableDictionaries", la_no_environment);
    Byte* count = font_output(call->words[2], 4);
    if (!count)
        return font_result(call, paramErr);
    uint32_t total = 0;
    for (const dcm_registered_file* entry = dcm_files; entry; entry = entry->next)
        if (dcm_native_file(entry))
            ++total;
    const uint32_t capacity = call->words[1] < total ? call->words[1] : total;
    FSSpec* specs = capacity ? font_output(call->words[3], (size_t)capacity * sizeof *specs) : NULL;
    Byte* opened = capacity && call->words[4] ? font_output(call->words[4], capacity) : NULL;
    if (capacity && (!specs || (call->words[4] && !opened)))
        return font_result(call, paramErr);
    uint32_t offset = 0;
    for (const dcm_registered_file* entry = dcm_files; entry && offset < capacity; entry = entry->next)
        if (dcm_native_file(entry)) {
            specs[offset] = entry->spec;
            if (opened)
                opened[offset] = *la_dictionary_slot(environment, entry->identifier) != NULL;
            ++offset;
        }
    font_store32(count, total);
    return font_result(call, noErr);
}


/* Version of the native manager's public API. */
static int carbon_LALibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = 0x00010000;
    return 1;
}

#endif
