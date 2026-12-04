/*+===================================================================
  File:      printing_dictionary_methods.h

  Summary:   Guest PMDictionary and PMMutableDictionary virtual methods.

  Origin:    CarbonLib 1.4, private dictionary methods at 0x962d8 through
             0x96e48 and data tables at 0xe8c0 and 0xe8d8.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_PRINTING_DICTIONARY_METHODS_H
#define ROMAW_CARBON_PRINTING_DICTIONARY_METHODS_H

/* Both classes share the object, allocator and lock layouts. The object
   points at the first method, four bytes past the exported table. */
typedef struct {
    uint32_t object;
    uint32_t storage;
    uint32_t dictionary;
    uint32_t allocator;
    uint32_t mutex;
} print_dictionary;

static bool print_dictionary_read(uint32_t object, print_dictionary* record)
{
    record->object = object;
    return object && object <= UINT32_MAX - 4 && cfp_get(object + 4, &record->storage) && record->storage &&
           record->storage <= UINT32_MAX - 12 && cfp_get(record->storage + 4, &record->dictionary) &&
           cfp_get(record->storage + 8, &record->allocator) && cfp_get(record->storage + 12, &record->mutex) &&
           record->mutex;
}

static bool print_dictionary_lock_call(const print_dictionary* record, uint32_t offset)
{
    uint32_t methods, method;
    return cfp_get(record->mutex, &methods) && methods && cfp_get(methods + offset, &method) && method &&
           cfp_callback(method, &record->mutex, 1, NULL);
}

static bool print_dictionary_lock(print_dictionary* record, uint32_t object)
{
    if (!print_dictionary_read(object, record) || !print_dictionary_lock_call(record, 12))
        return false;
    print_dictionary refreshed;
    if (print_dictionary_read(object, &refreshed)) {
        *record = refreshed;
        return true;
    }
    print_dictionary_lock_call(record, 20);
    return false;
}

static bool print_dictionary_release_cf(uint32_t value)
{
    return !value || cfp_call("CFRelease", &value, 1, NULL);
}

static bool print_dictionary_free(uint32_t pointer)
{
    ROMlib_carbon_reference free_entry;
    return ROMlib_carbon_load_reference("StdCLib", "free", &free_entry) &&
           ROMlib_carbon_invoke_callback(free_entry.function, &pointer, 1, NULL);
}

static int print_dictionary_destroy(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t object = call->words[0];
    if (!object)
        return print_result(call, 0);

    print_dictionary record;
    if (!print_dictionary_lock(&record, object))
        return 0;
    uint32_t references;
    const bool ready = cfp_get(record.storage, &references) && !references;
    if (!print_dictionary_lock_call(&record, 20) || !ready)
        return 0;

    uint32_t methods, release;
    if (!cfp_get(record.mutex, &methods) || !methods || !cfp_get(methods + 8, &release) || !release ||
        !print_dictionary_release_cf(record.dictionary) || !cfp_write(record.storage + 4, 0) ||
        !print_dictionary_release_cf(record.allocator) || !cfp_write(record.storage + 8, 0))
        return 0;
    const uint32_t arguments[] = {record.mutex, record.storage + 12};
    return cfp_callback(release, arguments, NELEM(arguments), NULL) && print_dictionary_free(record.storage) &&
           (!(call->words[1] & 1) || print_dictionary_free(object)) && print_result(call, object);
}

static int print_dictionary_retain(ROMlib_carbon_ppc_frame* call)
{
    print_dictionary record;
    if (!print_dictionary_lock(&record, call->words[0]))
        return 0;
    uint32_t references;
    const bool retained = cfp_get(record.storage, &references) && references < INT32_MAX &&
                          cfp_write(record.storage, references + 1) &&
                          cfp_call("CFRetain", &record.dictionary, 1, NULL);
    return print_dictionary_lock_call(&record, 20) && retained && print_result(call, references + 1);
}

static int print_dictionary_release(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t object = call->words[0], holder = call->words[1];
    uint32_t held;
    if (holder && (!cfp_get(holder, &held) || held != object))
        return 0;

    print_dictionary record;
    if (!print_dictionary_lock(&record, object))
        return 0;
    uint32_t references;
    const bool released = cfp_get(record.storage, &references) && (int32_t)references > 0 &&
                          cfp_write(record.storage, references - 1) && print_dictionary_release_cf(record.dictionary);
    if (!print_dictionary_lock_call(&record, 20) || !released || (holder && !cfp_write(holder, 0)))
        return 0;

    if (references == 1) {
        uint32_t methods, destroy;
        const uint32_t arguments[] = {object, 1};
        if (!cfp_get(object, &methods) || !methods || !cfp_get(methods, &destroy) || !destroy ||
            !cfp_callback(destroy, arguments, NELEM(arguments), NULL))
            return 0;
    }
    return print_result(call, references - 1);
}

static bool print_dictionary_replace(const print_dictionary* record, uint32_t value)
{
    return print_dictionary_release_cf(record->dictionary) && cfp_write(record->storage + 4, value);
}

static int print_dictionary_set(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t source = call->words[1];
    if (!source)
        return 0;
    print_dictionary record;
    if (!print_dictionary_lock(&record, call->words[0]))
        return 0;
    const bool replaced = record.dictionary == source ||
                          (print_dictionary_replace(&record, source) && cfp_call("CFRetain", &source, 1, NULL));
    return print_dictionary_lock_call(&record, 20) && replaced;
}

static bool print_dictionary_type(uint32_t value)
{
    uint32_t type, dictionary_type;
    return value && cfp_call("CFGetTypeID", &value, 1, &type) &&
           cfp_call("CFDictionaryGetTypeID", NULL, 0, &dictionary_type) && type == dictionary_type;
}

static int print_dictionary_load(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[1])
        return 0;
    print_dictionary record;
    if (!print_dictionary_lock(&record, call->words[0]))
        return 0;
    uint32_t value = 0;
    const uint32_t arguments[] = {record.allocator, call->words[1], 0, 0};
    bool loaded = cfp_call("CFPropertyListCreateFromXMLData", arguments, NELEM(arguments), &value);
    if (loaded && print_dictionary_type(value))
        loaded = print_dictionary_replace(&record, value);
    else {
        print_dictionary_release_cf(value);
        loaded = false;
    }
    return print_dictionary_lock_call(&record, 20) && loaded;
}

static int print_mutable_dictionary_copy(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[1])
        return 0;
    print_dictionary record;
    if (!print_dictionary_lock(&record, call->words[0]))
        return 0;
    uint32_t copy = 0;
    const uint32_t arguments[] = {record.allocator, 0, call->words[1]};
    const bool created = cfp_call("CFDictionaryCreateMutableCopy", arguments, NELEM(arguments), &copy);
    const bool unlocked = print_dictionary_lock_call(&record, 20);
    ROMlib_carbon_ppc_frame assign = {.words = {record.object, copy}};
    const bool stored = created && unlocked && copy && print_dictionary_set(&assign);
    return print_dictionary_release_cf(copy) && stored;
}

static int print_mutable_dictionary_load(ROMlib_carbon_ppc_frame* call)
{
    if (!call->words[1])
        return 0;
    const uint32_t object = call->words[0];
    print_dictionary record;
    if (!print_dictionary_lock(&record, object))
        return 0;
    uint32_t value = 0, copy = 0;
    const uint32_t arguments[] = {record.allocator, call->words[1], 2, 0};
    const bool parsed = cfp_call("CFPropertyListCreateFromXMLData", arguments, NELEM(arguments), &value);
    bool completed = print_dictionary_lock_call(&record, 20) && parsed && print_dictionary_type(value) &&
                     print_dictionary_lock(&record, object);
    if (completed) {
        const uint32_t convert[] = {record.allocator, 0, value};
        completed = print_dictionary_replace(&record, 0) &&
                    cfp_call("CFDictionaryCreateMutableCopy", convert, NELEM(convert), &copy) &&
                    cfp_write(record.storage + 4, copy) && copy;
        completed = print_dictionary_lock_call(&record, 20) && completed;
    }
    return print_dictionary_release_cf(value) && completed;
}

#endif
