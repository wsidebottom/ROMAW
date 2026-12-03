/*+===================================================================
  File:      dictionary_registry.h

  Summary:   Manages classic Dictionary Manager file registrations.

  Classes:   None.

  Functions: Static DictionaryMgrLib registry and iterator exports.

  Origin:    Dictionary.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DICTIONARY_REGISTRY_H
#define ROMAW_CARBON_DICTIONARY_REGISTRY_H

enum {
    dcm_registry_param = -7100,
    dcm_not_dictionary = -7101,
    dcm_bad_dictionary = -7102,
    dcm_permission = -7103,
    dcm_not_open = -7104,
    dcm_busy = -7105,
    dcm_no_field_tag = -7113,
    dcm_no_method = -7122,
    dcm_bad_property = -7119,
    dcm_iteration_complete = -7126,
    dcm_registry_overflow = -7127,
};

typedef struct dcm_registered_file {
    struct dcm_registered_file* next;
    FSSpec spec;
    uint32_t identifier;
    Str63 method;
    uint32_t opens;
    uint32_t writer;
} dcm_registered_file;

typedef struct dcm_registry_iterator {
    struct dcm_registry_iterator* next;
    uint32_t token;
    size_t count;
    size_t cursor;
    uint32_t ids[];
} dcm_registry_iterator;

static dcm_registered_file* dcm_files;
static dcm_registry_iterator* dcm_iterators;
static uint32_t dcm_file_serial = 0xee000000;
static uint32_t dcm_iterator_serial = 0xef000000;

static int dcm_registry_saved(ROMlib_carbon_ppc_frame* call, const char* name, int32_t error)
{
    ROMlib_carbon_reference original;
    const uint32_t prefix = call->words[0] >> 24;
    if (prefix != 0xee && prefix != 0xef && prefix != 0xe9 && prefix != 0xe8 && ROMlib_carbon_load_reference("DictionaryMgrLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, error);
}

static dcm_registered_file** dcm_file_slot(uint32_t identifier)
{
    dcm_registered_file** link = &dcm_files;
    while (*link && (*link)->identifier != identifier)
        link = &(*link)->next;
    return link;
}

static dcm_registered_file* dcm_find_spec(const FSSpec* spec)
{
    for (dcm_registered_file* entry = dcm_files; entry; entry = entry->next)
        if (entry->spec.vRefNum == spec->vRefNum && entry->spec.parID == spec->parID &&
            EqualString(entry->spec.name, (StringPtr)spec->name, FALSE, TRUE))
            return entry;
    return NULL;
}

static OSErr dcm_dictionary_header(FSSpec* spec, Str63 method)
{
    INTEGER refnum;
    OSErr status = C_FSpOpenDF(spec, fsRdPerm, &refnum);
    if (status)
        return status;
    const int16_t file = CW(refnum);
    LONGINT length = 0;
    status = GetEOF(file, &length);
    Byte header[76];
    LONGINT amount = sizeof header;
    if (!status)
        status = FSRead(file, &amount, (Ptr)header);
    FSClose(file);
    if (status && status != eofErr)
        return status;
    if (amount < sizeof header || font_read32(header) != TICK("dict"))
        return dcm_not_dictionary;
    const uint32_t size = font_read32(header + 8);
    if (font_read32(header + 4) != 2 || length < 0 || size < sizeof header || size > (uint32_t)length ||
        !header[12] || header[12] > 63)
        return dcm_bad_dictionary;
    memcpy(method, header + 12, header[12] + 1);
    return noErr;
}

static int dcm_dictionary_from_file(ROMlib_carbon_ppc_frame* call, bool add)
{
    const FSSpec* input = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *input, 0) : NULL;
    Byte* output = font_output(call->words[1], 4);
    if (!input || !output || input->name[0] >= sizeof input->name)
        return font_result(call, dcm_registry_param);
    FSSpec spec = *input;
    font_store32(output, 0);
    dcm_registered_file* entry = dcm_find_spec(&spec);
    if (entry) {
        font_store32(output, entry->identifier);
        return font_result(call, noErr);
    }
    const char* name = add ? "DCMRegisterDictionaryFile" : "DCMGetDictionaryIDFromFile";
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("DictionaryMgrLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (!add)
        return font_result(call, dcm_not_dictionary);

    Str63 method = {0};
    const OSErr status = dcm_dictionary_header(&spec, method);
    if (status)
        return font_result(call, status);
    entry = dcm_file_serial < 0xeeffffff ? malloc(sizeof *entry) : NULL;
    if (!entry)
        return font_result(call, memFullErr);
    *entry = (dcm_registered_file){.next = dcm_files, .spec = spec, .identifier = ++dcm_file_serial};
    memcpy(entry->method, method, sizeof method);
    dcm_files = entry;
    font_store32(output, entry->identifier);
    return font_result(call, noErr);
}

static int carbon_DCMRegisterDictionaryFile(ROMlib_carbon_ppc_frame* call)
{
    return dcm_dictionary_from_file(call, true);
}

static int carbon_DCMGetDictionaryIDFromFile(ROMlib_carbon_ppc_frame* call)
{
    return dcm_dictionary_from_file(call, false);
}

static int carbon_DCMGetFileFromDictionaryID(ROMlib_carbon_ppc_frame* call)
{
    const dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!entry)
        return dcm_registry_saved(call, "DCMGetFileFromDictionaryID", dcm_not_dictionary);
    FSSpec* output = font_output(call->words[1], sizeof *output);
    if (!output)
        return font_result(call, dcm_registry_param);
    *output = entry->spec;
    return font_result(call, noErr);
}

static int carbon_DCMUnregisterDictionary(ROMlib_carbon_ppc_frame* call)
{
    dcm_registered_file** link = dcm_file_slot(call->words[0]);
    if (!*link)
        return dcm_registry_saved(call, "DCMUnregisterDictionary", dcm_not_dictionary);
    dcm_registered_file* entry = *link;
    if (entry->opens)
        return font_result(call, dcm_busy);
    *link = entry->next;
    for (dcm_registry_iterator* iterator = dcm_iterators; iterator; iterator = iterator->next) {
        for (size_t i = 0; i < iterator->count; ++i)
            if (iterator->ids[i] == entry->identifier) {
                if (i < iterator->cursor)
                    --iterator->cursor;
                --iterator->count;
                memmove(iterator->ids + i, iterator->ids + i + 1,
                        (iterator->count - i) * sizeof *iterator->ids);
                break;
            }
    }
    free(entry);
    return font_result(call, noErr);
}

static OSErr dcm_file_permission(FSSpec spec, uint16_t* permission)
{
    CInfoPBRec catalog = {0};
    PP_RAW(catalog.hFileInfo.ioNamePtr) = (StringPtr)RM((Ptr)spec.name);
    catalog.hFileInfo.ioVRefNum = spec.vRefNum;
    catalog.hFileInfo.ioDirID = spec.parID;
    const OSErr status = PBGetCatInfo(&catalog, FALSE);
    if (!status)
        *permission = !(catalog.hFileInfo.ioFlAttrib & 1);
    return status;
}

static int carbon_DCMSetDictionaryProperty(ROMlib_carbon_ppc_frame* call)
{
    dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!entry)
        return dcm_registry_saved(call, "DCMSetDictionaryProperty", dcm_not_dictionary);
    if (call->words[1] != TICK("perm"))
        return font_result(call, dcm_bad_property);
    const Byte* input = call->words[3] && call->words[2] == 2 ?
        ROMlib_carbon_try_guest_memory(call->words[3], 2, 0) : NULL;
    if (!input || font_read16(input) > 1)
        return font_result(call, dcm_registry_param);
    if (entry->writer)
        return font_result(call, dcm_busy);
    return font_result(call, font_read16(input) ? C_FSpRstFLock(&entry->spec) : C_FSpSetFLock(&entry->spec));
}

static int carbon_DCMGetDictionaryProperty(ROMlib_carbon_ppc_frame* call)
{
    const dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!entry)
        return dcm_registry_saved(call, "DCMGetDictionaryProperty", dcm_not_dictionary);
    const Byte* data = entry->method + 1;
    uint32_t length = entry->method[0];
    Byte encoded[2];
    if (call->words[1] == TICK("perm")) {
        uint16_t permission;
        const OSErr status = dcm_file_permission(entry->spec, &permission);
        if (status)
            return font_result(call, status);
        font_store16(encoded, permission);
        data = encoded;
        length = sizeof encoded;
    }
    else if (call->words[1] != TICK("amtd"))
        return font_result(call, dcm_bad_property);
    Byte* actual = font_output(call->words[3], 4);
    if (!actual)
        return font_result(call, dcm_registry_param);
    font_store32(actual, length);
    if (call->words[2] < length)
        return font_result(call, dcm_registry_overflow);
    Byte* output = font_output(call->words[4], length);
    if (!output)
        return font_result(call, dcm_registry_param);
    memcpy(output, data, length);
    return font_result(call, noErr);
}

static int carbon_DCMGetDictionaryPropertyList(ROMlib_carbon_ppc_frame* call)
{
    if (!*dcm_file_slot(call->words[0]))
        return dcm_registry_saved(call, "DCMGetDictionaryPropertyList", dcm_not_dictionary);
    Byte* count = font_output(call->words[2], 4);
    if (!count)
        return font_result(call, dcm_registry_param);
    font_store32(count, 2);
    if (call->words[1] < 2)
        return font_result(call, dcm_registry_overflow);
    Byte* property = font_output(call->words[3], 8);
    if (!property)
        return font_result(call, dcm_registry_param);
    font_store32(property, TICK("amtd"));
    font_store32(property + 4, TICK("perm"));
    return font_result(call, noErr);
}

static dcm_registry_iterator** dcm_iterator_slot(uint32_t token)
{
    dcm_registry_iterator** link = &dcm_iterators;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static dcm_registry_iterator* dcm_new_iterator(size_t count)
{
    if (count > (SIZE_MAX - sizeof(dcm_registry_iterator)) / sizeof(uint32_t) ||
        dcm_iterator_serial == 0xefffffff)
        return NULL;
    dcm_registry_iterator* iterator = malloc(sizeof *iterator + count * sizeof *iterator->ids);
    if (iterator) {
        *iterator = (dcm_registry_iterator){.next = dcm_iterators, .token = ++dcm_iterator_serial, .count = count};
        dcm_iterators = iterator;
    }
    return iterator;
}

static int dcm_create_dictionary_iterator(ROMlib_carbon_ppc_frame* call, const char* name)
{
    ROMlib_carbon_reference original;
    if (!dcm_files && ROMlib_carbon_load_reference("DictionaryMgrLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    Byte* output = font_output(call->words[0], 4);
    if (!output)
        return font_result(call, dcm_registry_param);
    size_t count = 0;
    for (const dcm_registered_file* entry = dcm_files; entry; entry = entry->next)
        ++count;
    dcm_registry_iterator* iterator = dcm_new_iterator(count);
    if (!iterator)
        return font_result(call, memFullErr);
    for (const dcm_registered_file* entry = dcm_files; entry; entry = entry->next)
        iterator->ids[--count] = entry->identifier;
    font_store32(output, iterator->token);
    return font_result(call, noErr);
}

static int carbon_DCMCreateDictionaryIterator(ROMlib_carbon_ppc_frame* call)
{
    return dcm_create_dictionary_iterator(call, "DCMCreateDictionaryIterator");
}

static int carbon_DCMCreateDictionaryIteratorInternal(ROMlib_carbon_ppc_frame* call)
{
    return dcm_create_dictionary_iterator(call, "DCMCreateDictionaryIteratorInternal");
}

static int carbon_DCMCountObjectIterator(ROMlib_carbon_ppc_frame* call)
{
    const dcm_registry_iterator* iterator = *dcm_iterator_slot(call->words[0]);
    return iterator ? font_result(call, iterator->count) : dcm_registry_saved(call, "DCMCountObjectIterator", 0);
}

static int carbon_DCMIterateObject(ROMlib_carbon_ppc_frame* call)
{
    dcm_registry_iterator* iterator = *dcm_iterator_slot(call->words[0]);
    if (!iterator)
        return dcm_registry_saved(call, "DCMIterateObject", dcm_registry_param);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, dcm_registry_param);
    if (iterator->cursor == iterator->count)
        return font_result(call, dcm_iteration_complete);
    font_store32(output, iterator->ids[iterator->cursor++]);
    return font_result(call, noErr);
}

static int carbon_DCMResetObjectIterator(ROMlib_carbon_ppc_frame* call)
{
    dcm_registry_iterator* iterator = *dcm_iterator_slot(call->words[0]);
    if (!iterator)
        return dcm_registry_saved(call, "DCMResetObjectIterator", dcm_registry_param);
    iterator->cursor = 0;
    return font_result(call, noErr);
}

static int carbon_DCMDisposeObjectIterator(ROMlib_carbon_ppc_frame* call)
{
    dcm_registry_iterator** link = dcm_iterator_slot(call->words[0]);
    if (!*link)
        return dcm_registry_saved(call, "DCMDisposeObjectIterator", dcm_registry_param);
    dcm_registry_iterator* iterator = *link;
    *link = iterator->next;
    free(iterator);
    return font_result(call, noErr);
}


/* Version of the native manager's public API. */
static int carbon_DCMLibraryVersion(ROMlib_carbon_ppc_frame* call)
{
    call->words[0] = 0x00010000;
    return 1;
}

#endif
