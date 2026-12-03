/*+===================================================================
  File:      dictionary_access.h

  Summary:   Implements ROMAW dictionary creation and access.

  Classes:   None.

  Functions: Static DictionaryMgrLib access-method exports.

  Origin:    Dictionary.h from Universal Interfaces 3.4.2 and native
             Apple Event descriptor flattening.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_DICTIONARY_ACCESS_H
#define ROMAW_CARBON_DICTIONARY_ACCESS_H

enum {
    dcm_native_method = 0xe9000001,
    dcm_native_schema_header = 100,
};

typedef struct dcm_record_store dcm_record_store;

typedef struct dcm_open_file {
    struct dcm_open_file* next;
    dcm_registered_file* entry;
    uint32_t token;
    int16_t write_file;
    dcm_record_store* changes;
} dcm_open_file;

static void dcm_free_record_store(dcm_record_store* store);
static OSErr dcm_commit_records(dcm_open_file* open);

static const Byte dcm_method_name[] = {5, 'R', 'O', 'M', 'A', 'W'};
static dcm_open_file* dcm_open_files;
static uint32_t dcm_open_serial = dcm_native_method;

static bool dcm_native_file(const dcm_registered_file* entry)
{
    return entry && entry->method[0] == dcm_method_name[0] &&
           !memcmp(entry->method, dcm_method_name, sizeof dcm_method_name);
}

static dcm_open_file** dcm_open_slot(uint32_t token)
{
    dcm_open_file** link = &dcm_open_files;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static int carbon_DCMGetAccessMethodIDFromName(ROMlib_carbon_ppc_frame* call)
{
    const Byte* name = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], 1, 0) : NULL;
    if (!name || name[0] > 63 || !ROMlib_carbon_try_guest_memory(call->words[0], name[0] + 1, 0))
        return font_result(call, dcm_registry_param);
    if (!EqualString((StringPtr)name, (StringPtr)dcm_method_name, FALSE, TRUE))
        return dcm_registry_saved(call, "DCMGetAccessMethodIDFromName", dcm_no_method);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, dcm_registry_param);
    font_store32(output, dcm_native_method);
    return font_result(call, noErr);
}

static int carbon_DCMCreateAccessMethodIterator(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("DictionaryMgrLib", "DCMCreateAccessMethodIterator", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    Byte* output = font_output(call->words[0], 4);
    if (!output)
        return font_result(call, dcm_registry_param);
    dcm_registry_iterator* iterator = dcm_new_iterator(1);
    if (!iterator)
        return font_result(call, memFullErr);
    iterator->ids[0] = dcm_native_method;
    font_store32(output, iterator->token);
    return font_result(call, noErr);
}

static OSErr dcm_read_native_schema(const dcm_registered_file* entry, AEDesc* schema)
{
    FSSpec spec = entry->spec;
    INTEGER number;
    OSErr status = C_FSpOpenDF(&spec, fsRdPerm, &number);
    if (status)
        return status;
    const int16_t file = CW(number);
    Byte header[dcm_native_schema_header];
    LONGINT amount = sizeof header;
    status = FSRead(file, &amount, (Ptr)header);
    if (!status && (amount != sizeof header || font_read32(header + 76) != TICK("rmdc") ||
                    font_read32(header + 80) != 1))
        status = dcm_bad_dictionary;
    if (!status && schema) {
        const uint32_t length = font_read32(header + 96);
        LONGINT eof = 0;
        status = GetEOF(file, &eof);
        if (!status && (eof < dcm_native_schema_header || length < 16 ||
                        length > (uint32_t)(eof - dcm_native_schema_header)))
            status = dcm_bad_dictionary;
        Ptr flat = !status ? NewPtr(length) : NULL;
        if (!status && !flat)
            status = memFullErr;
        if (!status) {
            amount = length;
            status = FSRead(file, &amount, flat);
            if (!status && (amount != (LONGINT)length || font_read32((Byte*)flat + 12) != length - 16))
                status = dcm_bad_dictionary;
            if (!status) {
                ROMlib_carbon_ppc_frame request = {.words = {US_TO_SYN68K(flat), US_TO_SYN68K(schema)}};
                ROMlib_carbon_AEUnflattenDesc(&request);
                status = (int16_t)request.words[0];
                if (!status && DESC_TYPE(schema) != typeAEList) {
                    C_AEDisposeDesc(schema);
                    status = dcm_bad_dictionary;
                }
            }
        }
        if (flat)
            DisposPtr(flat);
    }
    FSClose(file);
    return status;
}

static OSErr dcm_write_exact(int16_t file, Ptr bytes, LONGINT size)
{
    LONGINT amount = size;
    const OSErr status = FSWrite(file, &amount, bytes);
    return status ? status : amount == size ? noErr : ioErr;
}

static OSErr dcm_create_native(const FSSpec* requested, const AEDesc* schema, uint32_t script, uint32_t invisible,
                              uint32_t capacity, uint32_t* identifier)
{
    if (requested->name[0] >= sizeof requested->name || !requested->name[0] || DESC_TYPE(schema) != typeAEList)
        return dcm_registry_param;

    ROMlib_carbon_ppc_frame operation = {.words = {US_TO_SYN68K(schema)}};
    ROMlib_carbon_AESizeOfFlattenedDesc(&operation);
    const uint32_t size = operation.words[0];
    if (size < 16 || size > INT32_MAX - dcm_native_schema_header)
        return dcm_bad_dictionary;
    dcm_registered_file* entry = dcm_file_serial < 0xeeffffff ? calloc(1, sizeof *entry) : NULL;
    if (!entry)
        return memFullErr;
    Ptr flat = NewPtr(size);
    if (!flat) {
        free(entry);
        return memFullErr;
    }
    operation = (ROMlib_carbon_ppc_frame){.words = {US_TO_SYN68K(schema), US_TO_SYN68K(flat), size, 0}};
    ROMlib_carbon_AEFlattenDesc(&operation);
    OSErr status = (int16_t)operation.words[0];

    FSSpec spec = *requested;
    bool created = false;
    if (!status) {
        status = C_FSpCreate(&spec, TICK("RMAW"), TICK("dict"), (int16_t)script);
        created = !status;
    }
    if (!status) {
        INTEGER refnum;
        status = C_FSpOpenDF(&spec, fsWrPerm, &refnum);
        if (!status) {
            const int16_t file = CW(refnum);
            Byte header[dcm_native_schema_header] = {0};
            font_store32(header, TICK("dict"));
            font_store32(header + 4, 2);
            font_store32(header + 8, dcm_native_schema_header);
            memcpy(header + 12, dcm_method_name, sizeof dcm_method_name);
            font_store32(header + 76, TICK("rmdc"));
            font_store32(header + 80, 1);
            font_store32(header + 84, script);
            font_store32(header + 88, invisible != 0);
            font_store32(header + 92, capacity);
            font_store32(header + 96, size);
            status = dcm_write_exact(file, (Ptr)header, sizeof header);
            if (!status)
                status = dcm_write_exact(file, flat, size);
            const OSErr close = FSClose(file);
            if (!status)
                status = close;
        }
    }
    DisposPtr(flat);
    if (status) {
        if (created)
            C_FSpDelete(&spec);
        free(entry);
        return status;
    }
    entry->spec = spec;
    entry->identifier = ++dcm_file_serial;
    memcpy(entry->method, dcm_method_name, sizeof dcm_method_name);
    entry->next = dcm_files;
    dcm_files = entry;
    *identifier = entry->identifier;
    return noErr;
}

static int carbon_DCMNewDictionary(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[0] != dcm_native_method)
        return dcm_registry_saved(call, "DCMNewDictionary", dcm_no_method);
    const FSSpec* spec = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *spec, 0) : NULL;
    const AEDesc* schema = call->words[3] ? ROMlib_carbon_try_guest_memory(call->words[3], sizeof *schema, 0) : NULL;
    Byte* output = font_output(call->words[6], 4);
    if (!spec || !schema || !output)
        return font_result(call, dcm_registry_param);
    uint32_t identifier = 0;
    const OSErr status = dcm_create_native(spec, schema, call->words[2], call->words[4], call->words[5], &identifier);
    font_store32(output, identifier);
    return font_result(call, status);
}

static int carbon_DCMDeriveNewDictionary(ROMlib_carbon_ppc_frame* call)
{
    const dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, "DCMDeriveNewDictionary", dcm_not_dictionary);
    const FSSpec* spec = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *spec, 0) : NULL;
    Byte* output = font_output(call->words[5], 4);
    if (!spec || !output)
        return font_result(call, dcm_registry_param);
    _Alignas(8) AEDesc schema = {CLC(typeNull), {0}};
    OSErr status = dcm_read_native_schema(entry, &schema);
    uint32_t identifier = 0;
    if (!status)
        status = dcm_create_native(spec, &schema, call->words[2], call->words[3], call->words[4], &identifier);
    C_AEDisposeDesc(&schema);
    font_store32(output, identifier);
    return font_result(call, status);
}

static int carbon_DCMDeleteDictionary(ROMlib_carbon_ppc_frame* call)
{
    dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, "DCMDeleteDictionary", dcm_not_dictionary);
    if (entry->opens)
        return font_result(call, dcm_busy);
    const OSErr status = C_FSpDelete(&entry->spec);
    return status ? font_result(call, status) : carbon_DCMUnregisterDictionary(call);
}

static int carbon_DCMOpenDictionary(ROMlib_carbon_ppc_frame* call)
{
    dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, "DCMOpenDictionary", dcm_not_dictionary);
    Byte* output = font_output(call->words[3], 4);
    if (!output || call->words[1])
        return font_result(call, dcm_registry_param);
    font_store32(output, 0);
    const OSErr status = dcm_read_native_schema(entry, NULL);
    if (status)
        return font_result(call, status);
    dcm_open_file* open = dcm_open_serial < 0xe9ffffff ? calloc(1, sizeof *open) : NULL;
    if (!open)
        return font_result(call, memFullErr);
    *open = (dcm_open_file){.next = dcm_open_files, .entry = entry, .token = ++dcm_open_serial};
    dcm_open_files = open;
    ++entry->opens;
    font_store32(output, open->token);
    return font_result(call, noErr);
}

static int carbon_DCMCloseDictionary(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file** link = dcm_open_slot(call->words[0]);
    if (!*link)
        return dcm_registry_saved(call, "DCMCloseDictionary", dcm_not_open);
    dcm_open_file* open = *link;
    OSErr status = noErr;
    if (open->entry->writer == open->token) {
        status = FSClose(open->write_file);
        open->entry->writer = 0;
    }
    dcm_free_record_store(open->changes);
    --open->entry->opens;
    *link = open->next;
    free(open);
    return font_result(call, status);
}

static int carbon_DCMGetDictionaryIDFromRef(ROMlib_carbon_ppc_frame* call)
{
    const dcm_open_file* open = *dcm_open_slot(call->words[0]);
    return open ? font_result(call, open->entry->identifier) : dcm_registry_saved(call, "DCMGetDictionaryIDFromRef", 0);
}

static int carbon_DCMGetDictionaryWriteAccess(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMGetDictionaryWriteAccess", dcm_not_open);
    if (open->entry->writer == open->token)
        return font_result(call, noErr);
    if (open->entry->writer)
        return font_result(call, dcm_busy);
    uint16_t permission;
    const OSErr lookup = dcm_file_permission(open->entry->spec, &permission);
    if (lookup || !permission)
        return font_result(call, lookup ? lookup : dcm_permission);
    INTEGER number;
    const OSErr status = C_FSpOpenDF(&open->entry->spec, fsRdWrPerm, &number);
    if (!status) {
        open->write_file = CW(number);
        open->entry->writer = open->token;
    }
    return font_result(call, status);
}

static int carbon_DCMReleaseDictionaryWriteAccess(ROMlib_carbon_ppc_frame* call)
{
    dcm_open_file* open = *dcm_open_slot(call->words[0]);
    if (!open)
        return dcm_registry_saved(call, "DCMReleaseDictionaryWriteAccess", dcm_not_open);
    if (open->entry->writer != open->token)
        return font_result(call, dcm_permission);
    const OSErr committed = (uint8_t)call->words[1] && open->changes ? dcm_commit_records(open) : noErr;
    if (committed)
        return font_result(call, committed);
    dcm_free_record_store(open->changes);
    open->changes = NULL;
    const OSErr status = FSClose(open->write_file);
    open->entry->writer = 0;
    open->write_file = 0;
    return font_result(call, status);
}

static int carbon_DCMGetDictionaryFieldInfo(ROMlib_carbon_ppc_frame* call)
{
    const dcm_registered_file* entry = *dcm_file_slot(call->words[0]);
    if (!dcm_native_file(entry))
        return dcm_registry_saved(call, "DCMGetDictionaryFieldInfo", dcm_not_dictionary);
    AEDesc* output = font_output(call->words[2], sizeof *output);
    if (!output)
        return font_result(call, dcm_registry_param);
    _Alignas(8) AEDesc schema = {CLC(typeNull), {0}};
    OSErr status = dcm_read_native_schema(entry, &schema);
    LONGINT count = 0;
    if (!status)
        status = C_AECountItems(&schema, &count);
    bool found = false;
    for (LONGINT i = 1; !status && i <= count && !found; ++i) {
        _Alignas(8) AEDesc item = {CLC(typeNull), {0}};
        AEKeyword keyword;
        status = C_AEGetNthDesc(&schema, i, typeAERecord, &keyword, &item);
        if (!status) {
            _Alignas(8) uint32_t tag = 0, type = 0;
            ROMlib_carbon_ppc_frame request = {
                .words = {US_TO_SYN68K(&item), US_TO_SYN68K(&tag), US_TO_SYN68K(&type)},
            };
            ROMlib_carbon_DCMGetFieldTagAndType(&request);
            status = (int16_t)request.words[0];
            if (!status && CL(tag) == call->words[1]) {
                *output = item;
                found = true;
            }
        }
        if (!found)
            C_AEDisposeDesc(&item);
    }
    C_AEDisposeDesc(&schema);
    return font_result(call, status ? status : found ? noErr : dcm_no_field_tag);
}

#endif
