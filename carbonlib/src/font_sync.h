/*+===================================================================
  File:      font_sync.h

  Summary:   FontSync references backed by snapshots of guest sfnt resources.

  Classes:   None.

  Functions: FontSync PowerPC frame adapters and reference cleanup.

  Origin:    Universal Interfaces 3.4.2, Mac OS 9 FontSyncLib and AttributeGroup, and the ROMAW Font Manager.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_FONT_SYNC_H
#define ROMAW_CARBON_FONT_SYNC_H

#include "OSUtil.h"
#include "font_access.h"
#include "attribute_group.h"
#include <stdlib.h>

enum {
    fns_invalid_reference = -29580,
    fns_invalid_profile_file = -29582,
    fns_bad_profile_version = -29583,
    fns_duplicate_reference = -29584,
    fns_bad_reference_version = -29581,
    fns_mismatch = -29585,
    fns_insufficient_data = -29586,
    fns_bad_flattened_reference = -29587,
    fns_default_options = 0x3ff,
    fns_name_not_found = -29589,
    fns_name_index_out_of_range = -190,
    fns_reference_version_legacy = 1,
    fns_reference_version = 2,
};

typedef struct fns_reference {
    struct fns_reference* next;
    uint32_t token, length, version;
    uint16_t script, style;
    bool has_wire_family, has_format;
    uint32_t format;
    uint32_t fond_length, wire_length;
    Byte* fond;
    Byte* wire_names;
    Byte* encoded;
    uint32_t encoded_length, created;
    uint32_t wire_name_offset, wire_name_length, wire_name_count;
    Byte family_name[256];
    Byte sfnt[];
} fns_reference;

typedef struct {
    const Byte* records;
    const Byte* strings;
    uint32_t count, string_bytes;
} fns_name_table;

enum { fns_profile_prefix_size = 16, fns_profile_directory_size = 204 };

typedef struct fns_profile {
    struct fns_profile* next;
    uint32_t token, directory_offset;
    int16_t file;
    bool writable;
    Byte directory[fns_profile_directory_size];
} fns_profile;

static fns_profile* fns_profiles;
static uint32_t fns_profile_serial = 0xf6000000;


static fns_reference* fns_references;
static uint32_t fns_serial = 0xf5000000;

static int fns_fallback(ROMlib_carbon_ppc_frame* call, const char* export_name, int32_t unavailable)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("FontSyncLib", export_name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, unavailable);
}

static int carbon_FNSEnabled(ROMlib_carbon_ppc_frame* call)
{
    FSSpec spec = {0};
    INTEGER volume;
    LONGINT directory;
    if (C_FindFolder(kOnSystemDisk, kPreferencesFolderType, TRUE, &volume, &directory))
        return fns_fallback(call, "FNSEnabled", 0);
    spec.vRefNum = volume;
    spec.parID = directory;

    Str255 name;
    for (int index = 1; index <= INT16_MAX; ++index) {
        CInfoPBRec catalog = {0};
        PP_ASSIGN(catalog.hFileInfo.ioNamePtr, (StringPtr)name);
        catalog.hFileInfo.ioVRefNum = spec.vRefNum;
        catalog.hFileInfo.ioDirID = spec.parID;
        catalog.hFileInfo.ioFDirIndex = CW(index);
        if (PBGetCatInfo(&catalog, FALSE))
            break;
        if ((catalog.hFileInfo.ioFlAttrib & 0x10) ||
            CL(catalog.hFileInfo.ioFlFndrInfo.fdType) != TICK("pref") ||
            CL(catalog.hFileInfo.ioFlFndrInfo.fdCreator) != TICK("fnsc"))
            continue;
        if (name[0] >= sizeof spec.name)
            break;
        memcpy(spec.name, name, name[0] + 1);
        INTEGER refnum;
        if (C_FSpOpenDF(&spec, fsRdPerm, &refnum))
            break;
        const int16_t file = CW(refnum);
        Byte preferences[10];
        LONGINT length = sizeof preferences;
        const OSErr status = FSRead(file, &length, preferences);
        FSClose(file);
        if (!status && length == sizeof preferences && font_read16(preferences) == 1)
            return font_result(call, preferences[4]);
        break;
    }
    return fns_fallback(call, "FNSEnabled", 0);
}

static int carbon_FNSSysInfoGet(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("FontSyncLib", "FNSSysInfoGet", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);

    const uint32_t address = call->words[0];
    uint32_t version;
    if (!address || !cfp_get(address, &version) || version != 1)
        return 1;
    Byte* info = font_output(address, 26);
    if (!info)
        return 0;
    font_store32(info + 4, 0);
    font_store32(info + 8, fns_reference_version);
    font_store32(info + 12, fns_reference_version);
    /* The native backend currently provides references and matching. */
    font_store32(info + 16, 0);
    font_store32(info + 20, 0);
    font_store16(info + 24, 0x0200);
    return 1;
}

static uint32_t fns_current_reference_version(const ROMlib_carbon_ppc_frame* caller)
{
    _Alignas(16) Byte info[28] = {0};
    font_store32(info, 1);
    ROMlib_carbon_ppc_frame request = *caller;
    request.words[0] = US_TO_SYN68K(info);
    if (carbon_FNSSysInfoGet(&request)) {
        const uint32_t version = font_read32(info + 8);
        if (version == fns_reference_version_legacy || version == fns_reference_version)
            return version;
    }
    return fns_reference_version;
}

static bool fns_native_token(uint32_t token)
{
    return (token & UINT32_C(0xff000000)) == UINT32_C(0xf5000000);
}

static int fns_reference_fallback(ROMlib_carbon_ppc_frame* call, const char* export_name)
{
    if (fns_native_token(call->words[0]))
        return font_result(call, fns_invalid_reference);
    return fns_fallback(call, export_name, fns_invalid_reference);
}

static fns_reference** fns_find_reference(uint32_t token)
{
    fns_reference** link = &fns_references;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static void fns_free_reference(fns_reference* ref)
{
    free(ref->encoded);
    free(ref->wire_names);
    free(ref->fond);
    free(ref);
}

void ROMlib_carbon_font_sync_reset(void)
{
    font_object_reset();
    while (fns_profiles) {
        fns_profile* profile = fns_profiles;
        fns_profiles = profile->next;
        FSClose(profile->file);
        free(profile);
    }
    while (fns_references) {
        fns_reference* ref = fns_references;
        fns_references = ref->next;
        fns_free_reference(ref);
    }
}

typedef struct {
    const Byte* names;
    uint32_t names_length, format;
    bool has_format;
} fns_wire_fields;

/* The flattened header precedes an AttributeGroup of aligned, tagged records. */
static bool fns_wire_attributes(const Byte* group, uint32_t extent, fns_wire_fields* fields)
{
    static const uint32_t tags[] = {
        T('n', 'a', 'm', 'e'),
        T('g', 'l', 'y', 'f'),
        T('m', 't', 'x', ' '),
        T('f', 'f', 'm', 'x'),
        T('b', 'm', ' ', ' '),
        T('n', 'f', 'n', 't'),
        T('e', 'n', 'c', ' '),
        T('p', 'r', 'e', 'n'),
        T('a', 'l', 'a', 'y'),
        T('k', 'e', 'r', 'n'),
        T('f', 'k', 'r', 'n'),
        T('w', 'l', 'a', 'y'),
        T('f', 'm', 't', ' '),
        T('f', 'n', 's', 'r'),
    };
    if (extent < 16)
        return false;
    const uint32_t length = font_read32(group + 4);
    const uint32_t count = font_read32(group + 12);
    if (length < 16 || length > extent || (length & 3) || count > (length - 16) / 8)
        return false;
    uint32_t offset = 16;
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t size, payload;
        if (!ag_record(group, length, offset, &size, &payload))
            return false;
        const uint32_t tag = font_read32(group + offset);
        size_t slot = 0;
        while (slot < sizeof tags / sizeof *tags && tags[slot] != tag)
            ++slot;
        if (slot == sizeof tags / sizeof *tags)
            return false;
        if (slot == 0 && !fields->names) {
            fields->names = group + offset + 8;
            fields->names_length = payload;
        }
        if (tag == TICK("fmt ") && !fields->has_format && payload == 4) {
            fields->format = font_read32(group + offset + 8);
            fields->has_format = true;
        }
        offset += size;
    }
    return offset == length;
}

static bool fns_cache_wire_names(fns_reference* ref, const Byte* names, uint32_t length)
{
    if (length < 16)
        return true;
    const uint32_t count = font_read16(names + 14);
    if (!count || count > (length - 16) / 10)
        return true;
    const uint32_t strings = 16 + count * 10;
    for (uint32_t i = 0; i < count; ++i) {
        const Byte* record = names + 16 + i * 10;
        const uint32_t offset = font_read16(record);
        if (offset < strings || offset > length || font_read16(record + 2) > length - offset)
            return true;
    }
    ref->wire_names = malloc(count * 12);
    if (!ref->wire_names)
        return false;
    for (uint32_t i = 0; i < count; ++i) {
        const Byte* record = names + 16 + i * 10;
        Byte* sfnt = ref->wire_names + i * 12;
        font_store16(sfnt, record[5]);
        font_store16(sfnt + 2, font_read16(record + 6));
        font_store16(sfnt + 4, font_read16(record + 8));
        font_store16(sfnt + 6, record[4]);
        font_store16(sfnt + 8, font_read16(record + 2));
        font_store16(sfnt + 10, font_read16(record));
    }
    ref->wire_name_length = length;
    ref->wire_name_count = count;
    return true;
}


static int32_t fns_decode_reference(const Byte* bytes, uint32_t extent, fns_reference** decoded)
{
    if (!bytes || extent <= 16 || font_read32(bytes) != extent) {
        return fns_bad_flattened_reference;
    }
    const uint32_t version = font_read32(bytes + 4);
    if (version != fns_reference_version_legacy && version != fns_reference_version) {
        return fns_bad_reference_version;
    }
    fns_wire_fields fields = {0};
    if (!fns_wire_attributes(bytes + 16, extent - 16, &fields)) {
        return fns_invalid_reference;
    }
    const uint32_t wire_length = 16 + font_read32(bytes + 20);
    fns_reference* ref = NULL;
    if (wire_length <= SIZE_MAX - sizeof *ref)
        ref = calloc(1, sizeof *ref + wire_length);
    if (!ref) {
        return memFullErr;
    }
    memcpy(ref->sfnt, bytes, wire_length);
    font_store32(ref->sfnt, wire_length);
    ref->wire_length = wire_length;
    ref->version = version;
    ref->style = bytes[12];
    ref->format = fields.format;
    ref->has_format = fields.has_format;
    const Byte* names = fields.names;
    const uint32_t names_length = fields.names_length;
    if (names_length >= 14) {
        const uint32_t offset = font_read16(names + 8), length = names[10];
        if (offset <= names_length && length <= names_length - offset) {
            ref->has_wire_family = true;
            ref->family_name[0] = length;
            memcpy(ref->family_name + 1, names + offset, length);
            ref->script = font_read16(names + 12);
        }
    }
    if (names) {
        ref->wire_name_offset = (uint32_t)(names - bytes);
        if (!fns_cache_wire_names(ref, names, names_length)) {
            fns_free_reference(ref);
            return memFullErr;
        }
    }
    *decoded = ref;
    return noErr;
}

static int32_t fns_publish_reference(fns_reference* ref, Byte* output)
{
    if (fns_serial >= 0xf5ffffff) {
        fns_free_reference(ref);
        return memFullErr;
    }
    ref->token = ++fns_serial;
    ref->next = fns_references;
    fns_references = ref;
    font_store32(output, ref->token);
    return noErr;
}


static int carbon_FNSReferenceUnflatten(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t address = call->words[0], extent = call->words[1];
    Byte* output = font_output(call->words[2], 4);
    if (!address || !output)
        return font_result(call, paramErr);
    fns_reference* ref = NULL;
    int32_t status = fns_decode_reference(font_output(address, extent), extent, &ref);
    if (!status)
        status = fns_publish_reference(ref, output);
    if (status)
        font_store32(output, 0);
    if (status == fns_bad_reference_version)
        return fns_fallback(call, "FNSReferenceUnflatten", status);
    return font_result(call, status);
}


static bool fns_open_names(const carbon_font_resource* font, fns_name_table* names)
{
    uint32_t offset, length;
    if (!font_sfnt_table(font, TICK("name"), &offset, &length) || length < 6)
        return false;
    const Byte* table = font->bytes + offset;
    const uint32_t count = font_read16(table + 2), strings = font_read16(table + 4);
    if (count > (length - 6) / 12 || strings < 6 + count * 12 || strings > length)
        return false;
    *names = (fns_name_table){table + 6, table + strings, count, length - strings};
    return true;
}

static bool font_object_names(uint32_t object, fns_name_table* names)
{
    carbon_font_resource resource;
    return font_object_resource(object, &resource) && fns_open_names(&resource, names);
}

static const Byte* font_object_name_bytes(const fns_name_table* names, const Byte* record, uint32_t* length)
{
    *length = font_read16(record + 8);
    const uint32_t offset = font_read16(record + 10);
    if (offset > names->string_bytes || *length > names->string_bytes - offset)
        return NULL;
    return names->strings + offset;
}

static bool font_object_name_field(const Byte* record, unsigned offset, int16_t requested, uint16_t mask)
{
    return requested == -1 || (font_read16(record + offset) & mask) == ((uint16_t)requested & mask);
}

static bool font_object_name_matches(const Byte* record, const uint32_t* criteria, uint16_t language_mask)
{
    return font_object_name_field(record, 6, criteria[0], UINT16_MAX) &&
           font_object_name_field(record, 0, criteria[1], UINT16_MAX) &&
           font_object_name_field(record, 2, criteria[2], UINT16_MAX) &&
           font_object_name_field(record, 4, criteria[3], language_mask);
}

static int carbon_FOGetName(ROMlib_carbon_ppc_frame* call)
{
    if (!font_is_native(call->words[0]))
        return font_object_reference(call, "FOGetName", 0);
    fns_name_table names;
    const uint32_t index = call->words[1];
    if (!index || !font_object_names(call->words[0], &names) || index > names.count)
        return font_result(call, 0);

    const Byte* record = names.records + (index - 1) * 12;
    uint32_t length;
    const Byte* bytes = font_object_name_bytes(&names, record, &length);
    void* destination = font_output(call->words[6], length);
    if (!bytes || (call->words[6] && length && !destination))
        return font_result(call, 0);

    const unsigned positions[] = {6, 0, 2, 4};
    for (unsigned i = 0; i < sizeof positions / sizeof positions[0]; ++i)
        font_store32(font_output(call->words[2 + i], 4), font_read16(record + positions[i]));
    if (destination && length)
        memmove(destination, bytes, length);
    return font_result(call, length);
}

static int carbon_FOFindName(ROMlib_carbon_ppc_frame* call)
{
    if (!font_is_native(call->words[0]))
        return font_object_reference(call, "FOFindName", 0);
    fns_name_table names;
    if (!font_object_names(call->words[0], &names))
        return font_result(call, 0);

    for (uint32_t index = 0; index < names.count; ++index) {
        const Byte* record = names.records + index * 12;
        if (!font_object_name_matches(record, call->words + 1, UINT16_MAX))
            continue;
        uint32_t length;
        const Byte* bytes = font_object_name_bytes(&names, record, &length);
        void* destination = font_output(call->words[5], length);
        if (!bytes || (call->words[5] && length && !destination))
            return font_result(call, 0);
        font_store32(font_output(call->words[6], 4), index + 1);
        if (destination && length)
            memmove(destination, bytes, length);
        return font_result(call, length);
    }
    return font_result(call, 0);
}

static int carbon_FOMatchName(ROMlib_carbon_ppc_frame* call)
{
    if (!font_is_native(call->words[0]))
        return font_object_reference(call, "FOMatchName", 0);
    const uint32_t requested_length = call->words[5];
    const Byte* requested = font_output(call->words[6], requested_length);
    fns_name_table names;
    if ((requested_length && !requested) || !font_object_names(call->words[0], &names))
        return font_result(call, 0);

    for (uint32_t index = 0; index < names.count; ++index) {
        const Byte* record = names.records + index * 12;
        if (!font_object_name_matches(record, call->words + 1, 0xff))
            continue;
        uint32_t length;
        const Byte* bytes = font_object_name_bytes(&names, record, &length);
        if (bytes && length == requested_length && (!length || !memcmp(bytes, requested, length)))
            return font_result(call, index + 1);
    }
    return font_result(call, 0);
}

static bool fns_reference_names(const fns_reference* ref, fns_name_table* names)
{
    if (ref->wire_length) {
        if (!ref->wire_names)
            return false;
        *names = (fns_name_table){ref->wire_names, ref->sfnt + ref->wire_name_offset, ref->wire_name_count,
                                  ref->wire_name_length};
        return true;
    }
    const carbon_font_resource font = {.bytes = ref->sfnt, .length = ref->length};
    return fns_open_names(&font, names);
}

static uint32_t fns_name_crc(const Byte* bytes, uint32_t length)
{
    uint32_t crc = 0;
    for (uint32_t index = 0; index < length; ++index) {
        crc ^= (uint32_t)bytes[index] << 24;
        for (unsigned bit = 0; bit < 8; ++bit)
            crc = (crc << 1) ^ ((crc >> 31) * UINT32_C(0x04c11db7));
    }
    return ~crc;
}

static int32_t fns_encode_reference(fns_reference* ref)
{
    fns_name_table names;
    if (!fns_reference_names(ref, &names) ||
        names.count > (UINT16_MAX - 16) / 10)
        return fns_insufficient_data;

    const uint32_t strings = 16 + names.count * 10;
    uint32_t length = strings + ref->family_name[0];
    for (uint32_t index = 0; index < names.count; ++index) {
        const Byte* entry = names.records + index * 12;
        const uint32_t size = font_read16(entry + 8), offset = font_read16(entry + 10);
        if (font_read16(entry) > UINT8_MAX || font_read16(entry + 6) > UINT8_MAX ||
            offset > names.string_bytes || size > names.string_bytes - offset ||
            length > UINT16_MAX || size > UINT16_MAX - length)
            return fns_insufficient_data;
        length += size;
    }
    const uint32_t padded = (length + 3) & ~UINT32_C(3);
    const uint32_t wire_length = 40 + padded + (ref->has_format ? 12 : 0);
    Byte* wire = calloc(1, wire_length);
    if (!wire)
        return memFullErr;
    font_store32(wire, wire_length);
    font_store32(wire + 4, ref->version);
    font_store32(wire + 8, ref->created);
    wire[12] = (Byte)ref->style;

    Byte* group = wire + 16;
    font_store32(group, T('f', 'n', 's', 'r'));
    font_store32(group + 4, wire_length - 16);
    const uint32_t attributes = ref->has_format ? 2 : 1;
    font_store32(group + 12, attributes);
    font_store32(group + 16, T('n', 'a', 'm', 'e'));
    font_store32(group + 20, ((padded - length) << 30) | ((padded + 8) >> 2));
    Byte* payload = group + 24;
    font_store16(payload + 8, strings);
    payload[10] = ref->family_name[0];
    font_store16(payload + 12, ref->script);
    font_store16(payload + 14, names.count);
    memcpy(payload + strings, ref->family_name + 1, ref->family_name[0]);
    uint32_t cursor = strings + ref->family_name[0];
    for (uint32_t index = 0; index < names.count; ++index) {
        const Byte* entry = names.records + index * 12;
        Byte* record = payload + 16 + index * 10;
        const uint32_t size = font_read16(entry + 8);
        font_store16(record, cursor);
        font_store16(record + 2, size);
        record[4] = (Byte)font_read16(entry + 6);
        record[5] = (Byte)font_read16(entry);
        font_store16(record + 6, font_read16(entry + 2));
        font_store16(record + 8, font_read16(entry + 4));
        memcpy(payload + cursor, names.strings + font_read16(entry + 10), size);
        cursor += size;
    }
    font_store32(payload, fns_name_crc(payload, length));
    if (ref->has_format) {
        Byte* format = payload + padded;
        font_store32(format, TICK("fmt "));
        font_store32(format + 4, 3);
        font_store32(format + 8, ref->format);
    }

    ag_store_checksum(group, wire_length - 16);
    ref->encoded = wire;
    ref->encoded_length = wire_length;
    return noErr;
}

static int fns_flatten_reference(ROMlib_carbon_ppc_frame* call, bool size_only)
{
    fns_reference* ref = *fns_find_reference(call->words[0]);
    if (!ref)
        return fns_reference_fallback(call, size_only ? "FNSReferenceFlattenedSize" : "FNSReferenceFlatten");
    const uint32_t size_address = call->words[size_only ? 1 : 2];
    const uint32_t output_address = size_only ? 0 : call->words[1];
    Byte* size = font_output(size_address, 4);
    if ((size_address && !size) || (!output_address && !size))
        return font_result(call, paramErr);
    if (!ref->wire_length && !ref->encoded) {
        const int32_t status = fns_encode_reference(ref);
        if (status)
            return font_result(call, status);
    }
    const uint32_t length = ref->wire_length ? ref->wire_length : ref->encoded_length;
    Byte* output = font_output(output_address, length);
    if (output_address && !output)
        return font_result(call, paramErr);
    if (size)
        font_store32(size, length);
    if (output)
        memcpy(output, ref->wire_length ? ref->sfnt : ref->encoded, length);
    return font_result(call, noErr);
}

static int carbon_FNSReferenceFlattenedSize(ROMlib_carbon_ppc_frame* call)
{
    return fns_flatten_reference(call, true);
}

static int carbon_FNSReferenceFlatten(ROMlib_carbon_ppc_frame* call)
{
    return fns_flatten_reference(call, false);
}


static int fns_create(ROMlib_carbon_ppc_frame* call, uint32_t font, uint32_t version, uint32_t output,
                      uint32_t style_address, const char* original)
{
    const uint32_t current_version = fns_current_reference_version(call);
    if (version && version != current_version)
        return fns_fallback(call, original, fns_bad_reference_version);
    carbon_font_variant shape;
    carbon_font_resource resource;
    fns_name_table names;
    if (!font_is_native(font) || !font_find_native(font, &shape, &resource) || shape.size ||
        !fns_open_names(&resource, &names))
        return fns_fallback(call, original, fns_invalid_reference);
    if (!font_output(output, 4))
        return font_result(call, paramErr);

    fns_reference* ref = fns_serial < 0xf5ffffff ? calloc(1, sizeof *ref + (size_t)resource.length) : NULL;
    if (!ref)
        return font_result(call, memFullErr);
    ref->length = resource.length;
    ref->version = current_version;
    ref->style = shape.style;
    ref->format = font_sfnt_format(resource.bytes);
    ref->has_format = true;
    LONGINT created;
    GetDateTime(&created);
    ref->created = CL(created);
    memcpy(ref->sfnt, resource.bytes, ref->length);
    const int16_t family = (int16_t)(font >> 8);
    carbon_font_resource fond;
    unsigned associations;
    if (font_family_associations(family, &fond, &associations)) {
        ref->fond = malloc(fond.length);
        if (!ref->fond) {
            fns_free_reference(ref);
            return font_result(call, memFullErr);
        }
        memcpy(ref->fond, fond.bytes, fond.length);
        ref->fond_length = fond.length;
    }
    ref->script = family < 0x4000 ? 0 : 1 + (family - 0x4000) / 512;
    _Alignas(16) Byte family_name[256] = {0};
    ROMlib_carbon_ppc_frame lookup = *call;
    lookup.words[0] = (uint16_t)family;
    lookup.words[1] = US_TO_SYN68K(family_name);
    if (carbon_FMGetFontFamilyName(&lookup) && !lookup.words[0])
        memcpy(ref->family_name, family_name, family_name[0] + 1);

    void* address = font_output(output, 4);
    void* style = font_output(style_address, 2);
    if (!address || (style_address && !style)) {
        fns_free_reference(ref);
        return font_result(call, paramErr);
    }
    ref->token = ++fns_serial;
    ref->next = fns_references;
    fns_references = ref;
    font_store32(address, ref->token);
    font_store16(style, ref->style);
    return font_result(call, noErr);
}

static int carbon_FNSReferenceCreate(ROMlib_carbon_ppc_frame* call)
{
    return fns_create(call, call->words[0], call->words[1], call->words[2], 0, "FNSReferenceCreate");
}

static int carbon_FNSReferenceCreateFromFamily(ROMlib_carbon_ppc_frame* call)
{
    _Alignas(16) uint32_t font = 0;
    _Alignas(16) uint16_t style = 0;
    const uint32_t* args = call->words;
    ROMlib_carbon_ppc_frame lookup = {
        .words = {args[0], args[1], US_TO_SYN68K(&font), US_TO_SYN68K(&style)},
    };
    if (!carbon_FMGetFontFromFontFamilyInstance(&lookup) || lookup.words[0] || !font_is_native(CL(font)))
        return fns_fallback(call, "FNSReferenceCreateFromFamily", fns_invalid_reference);
    void* style_output = font_output(args[4], 2);
    if (args[4] && !style_output)
        return font_result(call, paramErr);

    if (args[3])
        return fns_create(call, CL(font), args[2], args[3], args[4], "FNSReferenceCreateFromFamily");
    if (args[2] && args[2] != fns_current_reference_version(call))
        return fns_fallback(call, "FNSReferenceCreateFromFamily", fns_bad_reference_version);
    font_store16(style_output, CW(style));
    return font_result(call, noErr);
}

static int carbon_FNSReferenceDispose(ROMlib_carbon_ppc_frame* call)
{
    fns_reference** link = fns_find_reference(call->words[0]);
    if (!*link)
        return fns_reference_fallback(call, "FNSReferenceDispose");
    fns_reference* ref = *link;
    *link = ref->next;
    fns_free_reference(ref);
    return font_result(call, noErr);
}

static int carbon_FNSReferenceGetVersion(ROMlib_carbon_ppc_frame* call)
{
    const fns_reference* ref = *fns_find_reference(call->words[0]);
    if (!ref)
        return fns_reference_fallback(call, "FNSReferenceGetVersion");
    void* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    font_store32(output, ref->version);
    return font_result(call, noErr);
}

static int carbon_FNSReferenceGetFamilyInfo(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const fns_reference* ref = *fns_find_reference(args[0]);
    if (!ref)
        return fns_reference_fallback(call, "FNSReferenceGetFamilyInfo");
    const size_t length = ref->family_name[0] + 1;
    void* name = font_output(args[1], length);
    void* script = font_output(args[2], 2);
    void* style = font_output(args[3], 2);
    if ((!name && !script && !style) || (args[1] && !name) || (args[2] && !script) || (args[3] && !style))
        return font_result(call, paramErr);
    if (ref->wire_length && !ref->has_wire_family)
        return font_result(call, fns_insufficient_data);
    if (name && length == 1 && !ref->has_wire_family)
        return font_result(call, fns_mismatch);
    if (name)
        memcpy(name, ref->family_name, length);
    font_store16(script, ref->script);
    font_store16(style, ref->style);
    return font_result(call, noErr);
}

static int carbon_FNSReferenceCountNames(ROMlib_carbon_ppc_frame* call)
{
    const fns_reference* ref = *fns_find_reference(call->words[0]);
    if (!ref)
        return fns_reference_fallback(call, "FNSReferenceCountNames");
    void* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    fns_name_table names;
    if (!fns_reference_names(ref, &names) || !names.count)
        return font_result(call, fns_mismatch);
    font_store32(output, names.count);
    return font_result(call, noErr);
}

static int fns_copy_name(ROMlib_carbon_ppc_frame* call, const fns_name_table* names, const Byte* entry,
                         uint32_t capacity, uint32_t address, uint32_t length_address)
{
    const uint32_t length = font_read16(entry + 8), offset = font_read16(entry + 10);
    if (offset > names->string_bytes || length > names->string_bytes - offset)
        return font_result(call, fns_mismatch);
    const uint32_t copy = MIN(capacity, length);
    void* data = address && copy ? font_output(address, copy) : NULL;
    void* actual = font_output(length_address, 4);
    if ((address && copy && !data) || (length_address && !actual))
        return font_result(call, paramErr);
    if (data)
        memcpy(data, names->strings + offset, copy);
    font_store32(actual, length);
    return font_result(call, noErr);
}

static int carbon_FNSMatchDefaultsGet(ROMlib_carbon_ppc_frame* call)
{
    return fns_fallback(call, "FNSMatchDefaultsGet", fns_default_options);
}

static uint32_t fns_match_options(uint32_t options)
{
    if (options)
        return options;
    ROMlib_carbon_ppc_frame defaults = {0};
    return carbon_FNSMatchDefaultsGet(&defaults) && defaults.words[0] ? defaults.words[0] : fns_default_options;
}

typedef struct {
    uint32_t differing, missing;
} fns_match_result;

static fns_match_result fns_compare_fonts(const carbon_font_resource* first, const carbon_font_resource* second,
                                          uint32_t options)
{
    static const struct {
        uint32_t option;
        uint32_t tables[10];
    } comparisons[] = {
        {0x001, {TICK("name")}},
        {0x004, {TICK("glyf"), TICK("loca"), TICK("CFF "), TICK("CFF2"), TICK("maxp"), TICK("EBDT"), TICK("EBLC")}},
        {0x008, {TICK("cmap")}},
        {0x010, {TICK("hhea"), TICK("hmtx"), TICK("hdmx"), TICK("LTSH"), TICK("VDMX")}},
        {0x020, {TICK("hhea"), TICK("hmtx"), TICK("vhea"), TICK("vmtx"), TICK("VORG"), TICK("OS/2")}},
        {0x040, {TICK("kern"), TICK("kerx")}},
        {0x080, {TICK("itl5")}},
        {0x100, {TICK("mort"), TICK("morx"), TICK("feat"), TICK("lcar"), TICK("opbd"), TICK("prop"), TICK("GSUB"),
                 TICK("GPOS"), TICK("GDEF")}},
        {0x200, {TICK("post")}},
    };
    fns_match_result result = {0};
    if ((options & 2) && font_read32(first->bytes) != font_read32(second->bytes))
        result.differing |= 2; /* scaler technology */
    for (unsigned group = 0; group < sizeof comparisons / sizeof comparisons[0]; ++group) {
        const uint32_t bit = comparisons[group].option;
        if (!(options & bit))
            continue;
        bool present = false;
        for (unsigned index = 0; comparisons[group].tables[index]; ++index) {
            const uint32_t tag = comparisons[group].tables[index];
            uint32_t first_offset, first_length, second_offset, second_length;
            const bool a = font_sfnt_table(first, tag, &first_offset, &first_length);
            const bool b = font_sfnt_table(second, tag, &second_offset, &second_length);
            present |= a || b;
            if (a != b || (a && (first_length != second_length ||
                                 memcmp(first->bytes + first_offset, second->bytes + second_offset, first_length)))) {
                result.differing |= bit;
                break;
            }
        }
        if (!present && (options & UINT32_C(0x80000000)))
            result.missing |= bit;
    }
    return result;
}

typedef struct {
    const Byte* bytes;
    uint32_t length;
    uint16_t style;
} fns_fond;

typedef struct {
    const Byte* bytes;
    size_t length;
} fns_fond_table;

static fns_fond fns_reference_fond(const fns_reference* ref)
{
    return (fns_fond){ref->fond, ref->fond_length, ref->style};
}

static fns_fond_table fns_fond_slice(const fns_fond* fond, size_t field)
{
    const fns_fond_table empty = {0};
    if (fond->length < sizeof(FamRec) + 2)
        return empty;
    const uint32_t minimum = sizeof(FamRec) + 2 + 6 * ((uint32_t)font_read16(fond->bytes + sizeof(FamRec)) + 1);
    const uint32_t offset = font_read32(fond->bytes + field);
    if (offset < minimum || offset >= fond->length)
        return empty;
    uint32_t end = fond->length;
    for (size_t other = offsetof(FamRec, ffWTabOff); other <= offsetof(FamRec, ffStylOff); other += 4) {
        const uint32_t next = font_read32(fond->bytes + other);
        if (next > offset && next < end)
            end = next;
    }
    return (fns_fond_table){fond->bytes + offset, end - offset};
}

static fns_fond_table fns_fond_widths(const fns_fond* fond)
{
    const fns_fond_table table = fns_fond_slice(fond, offsetof(FamRec, ffWTabOff));
    const fns_fond_table empty = {0};
    if (table.length < 2)
        return empty;
    const unsigned first = font_read16(fond->bytes + offsetof(FamRec, ffFirstChar));
    const unsigned last = font_read16(fond->bytes + offsetof(FamRec, ffLastChar));
    if (last < first)
        return empty;
    const size_t stride = (last - first + 4) * 2;
    const uint32_t count = (uint32_t)font_read16(table.bytes) + 1;
    if (count > (table.length - 2) / stride)
        return empty;

    fns_fond_table best = {0};
    int best_bits = -1;
    for (uint32_t index = 0; index < count; ++index) {
        const Byte* entry = table.bytes + 2 + (size_t)index * stride;
        const uint16_t style = font_read16(entry);
        const int bits = __builtin_popcount(style);
        if (!(style & ~fond->style) && bits > best_bits) {
            best = (fns_fond_table){entry + 2, stride - 4};
            best_bits = bits;
        }
    }
    return best;
}

static fns_fond_table fns_fond_kerns(const fns_fond* fond)
{
    const fns_fond_table table = fns_fond_slice(fond, offsetof(FamRec, ffKernOff));
    const fns_fond_table empty = {0};
    if (table.length < 2)
        return empty;
    const uint32_t count = (uint32_t)font_read16(table.bytes) + 1;
    size_t offset = 2;
    for (uint32_t index = 0; index < count && table.length - offset >= 4; ++index) {
        const Byte* entry = table.bytes + offset;
        const size_t size = (size_t)font_read16(entry + 2) * 4;
        if (size > table.length - offset - 4)
            break;
        if (font_read16(entry) == fond->style)
            return (fns_fond_table){entry + 4, size};
        offset += 4 + size;
    }
    return empty;
}

static int32_t fns_fond_metric(const Byte* address, uint16_t version)
{
    const int16_t value = (int16_t)font_read16(address);
    return version < 2 && value < 0 ? (int32_t)value + 1 : value;
}

static void fns_compare_fond_table(fns_match_result* result, uint32_t bit, fns_fond_table first,
                                   fns_fond_table second, uint16_t first_version, uint16_t second_version,
                                   bool kerning)
{
    if (!first.bytes && !second.bytes)
        return;
    result->missing &= ~bit;
    if (!first.bytes || !second.bytes || first.length != second.length) {
        result->differing |= bit;
        return;
    }
    for (size_t offset = 0; offset < first.length; offset += kerning ? 4 : 2) {
        const size_t metric = offset + (kerning ? 2 : 0);
        if ((kerning && font_read16(first.bytes + offset) != font_read16(second.bytes + offset)) ||
            fns_fond_metric(first.bytes + metric, first_version) != fns_fond_metric(second.bytes + metric, second_version)) {
            result->differing |= bit;
            return;
        }
    }
}

typedef struct {
    Byte name[255];
    size_t name_length;
    const Byte* encoding[256];
    uint16_t font_class;
} fns_print_map;

static bool fns_read_print_map(const fns_fond* fond, fns_print_map* map)
{
    const fns_fond_table table = fns_fond_slice(fond, offsetof(FamRec, ffStylOff));
    enum { index_offset = 10, index_count = 48, strings_offset = index_offset + index_count };
    if (table.length < strings_offset + 2)
        return false;

    const unsigned style = (fond->style & 3) | ((fond->style & 0x78) >> 1);
    const unsigned selected = style < index_count ? table.bytes[index_offset + style] : 0;
    const unsigned count = font_read16(table.bytes + strings_offset);
    const uint32_t encoding = font_read32(table.bytes + 2);
    const size_t end = encoding ? encoding : table.length;
    size_t offset = strings_offset + 2;
    if (!count || selected > count || end > table.length || end < offset)
        return false;

    const Byte* strings[256] = {0};
    for (unsigned index = 1; index <= count; ++index) {
        if (offset == end)
            return false;
        const Byte* string = table.bytes + offset;
        const size_t length = (size_t)string[0] + 1;
        if (length > end - offset)
            return false;
        if (index < sizeof strings / sizeof strings[0])
            strings[index] = string;
        offset += length;
    }

    map->name_length = strings[1][0];
    if (!map->name_length)
        return false;
    memcpy(map->name, strings[1] + 1, map->name_length);
    if (selected > 1) {
        const Byte* suffixes = strings[selected];
        for (unsigned index = 0; index < suffixes[0]; ++index) {
            const Byte* suffix = strings[suffixes[index + 1]];
            if (!suffix || suffix[0] > sizeof map->name - map->name_length)
                return false;
            memcpy(map->name + map->name_length, suffix + 1, suffix[0]);
            map->name_length += suffix[0];
        }
    }

    map->font_class = font_read16(table.bytes) & 0x0202;
    if (!encoding)
        return true;
    offset = encoding;
    if (table.length - offset < 2)
        return false;
    const unsigned entries = font_read16(table.bytes + offset);
    offset += 2;
    for (unsigned index = 0; index < entries; ++index) {
        if (table.length - offset < 2)
            return false;
        const Byte* name = table.bytes + offset + 1;
        const size_t length = (size_t)name[0] + 2;
        if (length > table.length - offset)
            return false;
        map->encoding[table.bytes[offset]] = name;
        offset += length;
    }
    return true;
}

static void fns_compare_print_encoding(fns_match_result* result, const fns_fond* first, const fns_fond* second)
{
    fns_print_map a = {0}, b = {0};
    const bool has_a = fns_read_print_map(first, &a), has_b = fns_read_print_map(second, &b);
    if (!has_a && !has_b)
        return;
    result->missing &= ~UINT32_C(0x200);
    if (!has_a || !has_b || a.font_class != b.font_class || a.name_length != b.name_length ||
        memcmp(a.name, b.name, a.name_length)) {
        result->differing |= 0x200;
        return;
    }
    for (unsigned code = 0; code < 256; ++code) {
        const Byte* left = a.encoding[code];
        const Byte* right = b.encoding[code];
        if ((!left != !right) || (left && (left[0] != right[0] || memcmp(left + 1, right + 1, left[0])))) {
            result->differing |= 0x200;
            return;
        }
    }
}

static void fns_compare_classic(fns_match_result* result, fns_fond first, fns_fond second, uint32_t options)
{
    const bool a = first.length >= sizeof(FamRec), b = second.length >= sizeof(FamRec);
    const uint16_t first_version = a ? font_read16(first.bytes + offsetof(FamRec, ffVersion)) : 0;
    const uint16_t second_version = b ? font_read16(second.bytes + offsetof(FamRec, ffVersion)) : 0;
    if ((options & 0x10) && (a || b)) {
        result->missing &= ~UINT32_C(0x10);
        if (!a || !b || ((font_read16(first.bytes) ^ font_read16(second.bytes)) & 0xf000) ||
            memcmp(first.bytes + offsetof(FamRec, ffFirstChar), second.bytes + offsetof(FamRec, ffFirstChar), 4))
            result->differing |= 0x10;
        else {
            for (size_t offset = offsetof(FamRec, ffAscent); offset < offsetof(FamRec, ffWTabOff); offset += 2) {
                if (fns_fond_metric(first.bytes + offset, first_version) !=
                    fns_fond_metric(second.bytes + offset, second_version))
                    result->differing |= 0x10;
            }
            for (size_t offset = offsetof(FamRec, ffProperty) + 2; offset < offsetof(FamRec, ffIntl) - 2; offset += 2) {
                if (fns_fond_metric(first.bytes + offset, first_version) !=
                    fns_fond_metric(second.bytes + offset, second_version))
                    result->differing |= 0x10;
            }
            fns_compare_fond_table(result, 0x10, fns_fond_widths(&first), fns_fond_widths(&second),
                                   first_version, second_version, false);
        }
    }
    if (options & 0x40)
        fns_compare_fond_table(result, 0x40, fns_fond_kerns(&first), fns_fond_kerns(&second),
                               first_version, second_version, true);
    if (options & 0x200)
        fns_compare_print_encoding(result, &first, &second);
}

static fns_match_result fns_compare_wire_names(const fns_name_table* first, const fns_name_table* second,
                                               uint32_t options)
{
    fns_match_result result = {.missing = options & fns_default_options & ~UINT32_C(3)};
    if (!(options & 1))
        return result;
    if (!first->records || !second->records) {
        result.missing |= 1;
        return result;
    }
    if (first->count != second->count) {
        result.differing |= 1;
        return result;
    }
    for (uint32_t i = 0; i < first->count; ++i) {
        const Byte* a = first->records + i * 12;
        const Byte* b = second->records + i * 12;
        const uint32_t size = font_read16(a + 8);
        const uint32_t a_offset = font_read16(a + 10), b_offset = font_read16(b + 10);
        if (a_offset > first->string_bytes || size > first->string_bytes - a_offset ||
            b_offset > second->string_bytes || font_read16(b + 8) > second->string_bytes - b_offset) {
            result.missing |= 1;
            break;
        }
        if (memcmp(a, b, 10) || memcmp(first->strings + a_offset, second->strings + b_offset, size)) {
            result.differing |= 1;
            break;
        }
    }
    return result;
}


static void fns_compare_wire_format(fns_match_result* result, uint32_t options, const fns_reference* first,
                                    bool second_has_format, uint32_t second_format)
{
    if (!(options & 2))
        return;
    if (!first->has_format || !second_has_format)
        result->missing |= 2;
    else if (first->format != second_format)
        result->differing |= 2;
}


typedef struct {
    const Byte* bytes;
    uint32_t length;
} fns_wire_attribute;

static fns_wire_attribute fns_find_wire_attribute(const fns_reference* ref, uint32_t tag)
{
    for (uint32_t offset = 32; offset < ref->wire_length;) {
        const Byte* attribute = ref->sfnt + offset;
        const uint32_t packed = font_read32(attribute + 4), span = packed << 2;
        if (font_read32(attribute) == tag)
            return (fns_wire_attribute){attribute + 8, span - 8 - (packed >> 30)};
        offset += span;
    }
    return (fns_wire_attribute){0};
}

static fns_match_result fns_compare_wire_attributes(const fns_reference* first, const fns_reference* second,
                                                    uint32_t options)
{
    static const struct {
        uint32_t tag, options, size;
    } attributes[] = {
        {T('n', 'a', 'm', 'e'), 0x001, 0},
        {T('g', 'l', 'y', 'f'), 0x034, 12},
        {T('m', 't', 'x', ' '), 0x030, 12},
        {T('f', 'f', 'm', 'x'), 0x010, 12},
        {T('b', 'm', ' ', ' '), 0x034, 12},
        {T('n', 'f', 'n', 't'), 0x014, 12},
        {T('e', 'n', 'c', ' '), 0x008, 16},
        {T('p', 'r', 'e', 'n'), 0x200, 12},
        {T('a', 'l', 'a', 'y'), 0x100, 12},
        {T('k', 'e', 'r', 'n'), 0x040, 12},
        {T('f', 'k', 'r', 'n'), 0x040, 12},
        {T('w', 'l', 'a', 'y'), 0x080, 12},
        {T('f', 'm', 't', ' '), 0x002, 4},
    };
    fns_match_result result = {0};
    for (unsigned i = 0; i < sizeof attributes / sizeof *attributes; ++i) {
        const uint32_t mask = attributes[i].options;
        if (!(mask & options))
            continue;
        const fns_wire_attribute a = fns_find_wire_attribute(first, attributes[i].tag);
        const fns_wire_attribute b = fns_find_wire_attribute(second, attributes[i].tag);
        if (!a.length && !b.length) {
            if (options & UINT32_C(0x80000000))
                result.differing |= mask;
            continue;
        }
        const uint32_t size = attributes[i].size;
        const uint32_t compare = size ? size : a.length;
        const bool valid = size == 12 ? a.length >= size && b.length >= size
                                     : size ? a.length == size && b.length == size
                                            : a.length > 16 && a.length == b.length;
        if (!valid || memcmp(a.bytes, b.bytes, compare))
            result.differing |= mask;
    }
    return result;
}


static fns_match_result fns_compare_references(const fns_reference* first, const fns_reference* second,
                                               uint32_t options)
{
    if (first->wire_length && second->wire_length)
        return fns_compare_wire_attributes(first, second, options);
    const carbon_font_resource a = {.bytes = first->sfnt, .length = first->length};
    const carbon_font_resource b = {.bytes = second->sfnt, .length = second->length};
    fns_match_result match;
    if (first->wire_length || second->wire_length) {
        fns_name_table first_names = {0}, second_names = {0};
        fns_reference_names(first, &first_names);
        fns_reference_names(second, &second_names);
        match = fns_compare_wire_names(&first_names, &second_names, options);
        fns_compare_wire_format(&match, options, first, second->has_format, second->format);
    } else {
        match = fns_compare_fonts(&a, &b, options);
        fns_compare_classic(&match, fns_reference_fond(first), fns_reference_fond(second), options);
    }
    if ((options & 1) && first->family_name[0] && second->family_name[0] &&
        (first->family_name[0] != second->family_name[0] ||
         memcmp(first->family_name + 1, second->family_name + 1, first->family_name[0])))
        match.differing |= 1;
    return match;
}

static int carbon_FNSReferenceMatch(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const uint32_t options = fns_match_options(args[2]);
    const fns_reference* first = *fns_find_reference(args[0]);
    const fns_reference* second = *fns_find_reference(args[1]);
    if (!first || !second) {
        if (fns_native_token(args[0]) || fns_native_token(args[1]))
            return font_result(call, fns_invalid_reference);
        return fns_fallback(call, "FNSReferenceMatch", fns_invalid_reference);
    }

    if (args[2] && !(args[2] & fns_default_options))
        return font_result(call, paramErr);
    void* failed = font_output(args[3], 4);
    if (args[3] && !failed)
        return font_result(call, paramErr);
    const fns_match_result match = fns_compare_references(first, second, options);
    font_store32(failed, match.differing | match.missing);
    return font_result(call, match.differing ? fns_mismatch : match.missing ? fns_insufficient_data : noErr);
}

static int fns_match_installed(ROMlib_carbon_ppc_frame* call, bool families)
{
    const uint32_t* args = call->words;
    const uint32_t options = fns_match_options(args[1]);
    if (!*fns_find_reference(args[0]))
        return fns_reference_fallback(call, families ? "FNSReferenceMatchFamilies" : "FNSReferenceMatchFonts");
    const uint32_t capacity = args[3] ? args[2] : 0;
    if (capacity > INT32_MAX / 4 || (capacity && !font_output(args[3], (size_t)capacity * 4)) ||
        (args[4] && !font_output(args[4], 4)))
        return font_result(call, paramErr);
    Byte* results = capacity ? malloc((size_t)capacity * 4) : NULL;
    if (capacity && !results)
        return font_result(call, memFullErr);

    carbon_family_iterator iterator = {0};
    const uint32_t generation = ROMlib_resource_map_generation;
    int16_t family;
    int32_t status;
    uint32_t count = 0;
    bool scan_ok;
    while ((scan_ok = font_scan_family(&iterator, &family, &status)) && !status) {
        uint32_t cursor = 0, font;
        while (font_next_face(family, &cursor, &font)) {
            carbon_font_variant variant;
            carbon_font_resource resource;
            if (!font_find_native(font, &variant, &resource) || variant.size || resource.length < 12)
                continue;
            const fns_reference* ref = *fns_find_reference(args[0]);
            if (!ref || generation != ROMlib_resource_map_generation) {
                free(results);
                return font_result(call, fns_invalid_reference);
            }
            const carbon_font_resource source = {.bytes = ref->sfnt, .length = ref->length};
            fns_match_result match;
            if (ref->wire_length) {
                fns_name_table first_names = {0}, second_names = {0};
                fns_reference_names(ref, &first_names);
                fns_open_names(&resource, &second_names);
                match = fns_compare_wire_names(&first_names, &second_names, options);
                fns_compare_wire_format(&match, options, ref, true, font_sfnt_format(resource.bytes));
            } else {
                match = fns_compare_fonts(&source, &resource, options);
            }
            if (!ref->wire_length && (options & 0x250)) {
                carbon_font_resource fond;
                unsigned associations;
                fns_fond candidate = {.style = variant.style};
                if (font_family_associations(family, &fond, &associations)) {
                    candidate.bytes = fond.bytes;
                    candidate.length = fond.length;
                }
                ref = *fns_find_reference(args[0]);
                if (!ref || generation != ROMlib_resource_map_generation) {
                    free(results);
                    return font_result(call, fns_invalid_reference);
                }
                fns_compare_classic(&match, fns_reference_fond(ref), candidate, options);
            }
            if (match.differing || match.missing)
                continue;
            if (count < capacity) {
                if (families) {
                    font_store16(results + count * 4, (uint16_t)family);
                    font_store16(results + count * 4 + 2, variant.style);
                }
                else
                    font_store32(results + count * 4, font);
            }
            ++count;
        }
    }
    if (!scan_ok || status != font_iteration_complete || generation != ROMlib_resource_map_generation) {
        free(results);
        return font_result(call, fns_mismatch);
    }
    const size_t bytes = (size_t)MIN(count, capacity) * 4;
    void* output = bytes ? font_output(args[3], bytes) : NULL;
    void* total = font_output(args[4], 4);
    if ((bytes && !output) || (args[4] && !total)) {
        free(results);
        return font_result(call, paramErr);
    }
    if (output)
        memcpy(output, results, bytes);
    font_store32(total, count);
    free(results);
    return font_result(call, count ? noErr : fns_mismatch);
}

static int carbon_FNSReferenceMatchFonts(ROMlib_carbon_ppc_frame* call)
{
    return fns_match_installed(call, false);
}

static int carbon_FNSReferenceMatchFamilies(ROMlib_carbon_ppc_frame* call)
{
    return fns_match_installed(call, true);
}

static int carbon_FNSReferenceGetIndName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const fns_reference* ref = *fns_find_reference(args[0]);
    if (!ref)
        return fns_reference_fallback(call, "FNSReferenceGetIndName");
    fns_name_table names;
    if (!fns_reference_names(ref, &names) || args[1] >= names.count)
        return font_result(call, fns_name_index_out_of_range);

    uint32_t language_address;
    if (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &language_address))
        return font_result(call, paramErr);
    const uint32_t addresses[] = {args[5], args[6], args[7], language_address};
    void* fields[4];
    for (unsigned index = 0; index < 4; ++index) {
        fields[index] = font_output(addresses[index], 4);
        if (addresses[index] && !fields[index])
            return font_result(call, paramErr);
    }
    const Byte* entry = names.records + args[1] * 12;
    int ok = fns_copy_name(call, &names, entry, args[2], args[3], args[4]);
    if (ok && !call->words[0]) {
        font_store32(fields[0], font_read16(entry + 6));
        font_store32(fields[1], font_read16(entry));
        font_store32(fields[2], font_read16(entry + 2));
        font_store32(fields[3], font_read16(entry + 4));
    }
    return ok;
}

static int carbon_FNSReferenceFindName(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    const fns_reference* ref = *fns_find_reference(args[0]);
    if (!ref)
        return fns_reference_fallback(call, "FNSReferenceFindName");
    fns_name_table names;
    if (!fns_reference_names(ref, &names))
        return font_result(call, fns_name_not_found);

    uint32_t index_address;
    if (!call->stack || call->stack > UINT32_MAX - 0x38 || !cfp_get(call->stack + 0x38, &index_address))
        return font_result(call, paramErr);
    void* output = font_output(index_address, 4);
    if (index_address && !output)
        return font_result(call, paramErr);
    for (uint32_t index = 0; index < names.count; ++index) {
        const Byte* entry = names.records + index * 12;
        const uint32_t codes[] = {font_read16(entry + 6), font_read16(entry), font_read16(entry + 2),
                                  font_read16(entry + 4)};
        unsigned field = 0;
        while (field < 4 && (args[field + 1] == UINT32_MAX || args[field + 1] == codes[field]))
            ++field;
        if (field == 4) {
            int ok = fns_copy_name(call, &names, entry, args[5], args[6], args[7]);
            if (ok && !call->words[0])
                font_store32(output, index);
            return ok;
        }
    }
    return font_result(call, fns_name_not_found);
}

static fns_profile** fns_find_profile(uint32_t token)
{
    fns_profile** link = &fns_profiles;
    while (*link && (*link)->token != token)
        link = &(*link)->next;
    return link;
}

static int fns_profile_fallback(ROMlib_carbon_ppc_frame* call, const char* export_name)
{
    if ((call->words[0] & UINT32_C(0xff000000)) == UINT32_C(0xf6000000))
        return font_result(call, fns_invalid_profile_file);
    return fns_fallback(call, export_name, fns_invalid_profile_file);
}

static OSErr fns_profile_read(int16_t file, LONGINT offset, LONGINT length, Byte* data)
{
    OSErr status = SetFPos(file, fsFromStart, offset);
    if (status)
        return status;
    LONGINT amount = length;
    status = FSRead(file, &amount, (Ptr)data);
    return status ? status : amount == length ? noErr : eofErr;
}

static OSErr fns_profile_read_directory(fns_profile* profile)
{
    const uint32_t signature = TICK("fnsp");
    Byte prefix[fns_profile_prefix_size];
    OSErr status = fns_profile_read(profile->file, 0, sizeof prefix, prefix);
    if (status || font_read32(prefix) != signature)
        return fns_invalid_profile_file;
    if (font_read32(prefix + 4) != 1)
        return fns_bad_profile_version;

    LONGINT eof;
    status = GetEOF(profile->file, &eof);
    if (status)
        return status;
    const uint32_t offset = font_read32(prefix + 8), length = font_read32(prefix + 12);
    if (eof < fns_profile_prefix_size || offset < fns_profile_prefix_size || offset > (uint32_t)eof ||
        length < 24 || length > sizeof profile->directory || length != (uint32_t)eof - offset)
        return fns_invalid_profile_file;
    Byte* directory = profile->directory;
    status = fns_profile_read(profile->file, offset, length, directory);
    if (status)
        return status;
    const uint32_t divisions = font_read16(directory + 22);
    if ((font_read32(directory) ^ signature) != offset || font_read32(directory + 4) != 1 ||
        font_read32(directory + 12) != length || divisions > 14 || 24 + divisions * 12 != length)
        return fns_invalid_profile_file;
    profile->directory_offset = offset;
    return noErr;
}

static void fns_profile_publish(fns_profile* profile, Byte* output)
{
    profile->token = ++fns_profile_serial;
    profile->next = fns_profiles;
    fns_profiles = profile;
    font_store32(output, profile->token);
}

static OSErr fns_profile_write(int16_t file, LONGINT offset, LONGINT length, const Byte* data)
{
    OSErr status = SetFPos(file, fsFromStart, offset);
    if (status)
        return status;
    LONGINT amount = length;
    status = FSWrite(file, &amount, (Ptr)data);
    return status ? status : amount == length ? noErr : ioErr;
}

static OSErr fns_profile_create_directory(fns_profile* profile, uint32_t reservation)
{
    static const struct {
        uint32_t tag, size;
    } tables[] = {
        {T('n', 'a', 'm', 'e'), 512},
        {T('g', 'l', 'y', 'f'), 12},
        {T('m', 't', 'x', ' '), 12},
        {T('f', 'f', 'm', 'x'), 12},
        {T('b', 'm', ' ', ' '), 12},
        {T('n', 'f', 'n', 't'), 12},
        {T('e', 'n', 'c', ' '), 16},
        {T('p', 'r', 'e', 'n'), 12},
        {T('a', 'l', 'a', 'y'), 12},
        {T('k', 'e', 'r', 'n'), 12},
        {T('f', 'k', 'r', 'n'), 12},
        {T('w', 'l', 'a', 'y'), 12},
        {T('f', 'm', 't', ' '), 4},
        {T('f', 'n', 's', 'r'), 12},
    };
    enum { divisions = sizeof tables / sizeof *tables, directory_length = 24 + divisions * 12 };
    const uint32_t signature = TICK("fnsp");
    Byte* directory = profile->directory;
    uint32_t cursor;
    OSErr status;
    for (;;) {
        cursor = fns_profile_prefix_size;
        for (unsigned i = 0; i < divisions; ++i) {
            Byte* entry = directory + 24 + 12 * i;
            font_store32(entry, tables[i].tag);
            font_store32(entry + 4, cursor);
            font_store32(entry + 8, 8); /* tag and end marker */
            cursor += 8 + reservation * (4 + tables[i].size);
        }
        status = SetEOF(profile->file, cursor + directory_length);
        if (status != dskFulErr || reservation <= 1)
            break;
        reservation /= 2;
    }
    if (status)
        return status;

    Byte prefix[fns_profile_prefix_size];
    font_store32(prefix, signature);
    font_store32(prefix + 4, 1);
    font_store32(prefix + 8, cursor);
    font_store32(prefix + 12, directory_length);
    status = fns_profile_write(profile->file, 0, sizeof prefix, prefix);
    for (unsigned i = 0; !status && i < divisions; ++i) {
        const uint32_t offset = font_read32(directory + 28 + 12 * i);
        Byte marker[8];
        font_store32(marker, tables[i].tag);
        font_store32(marker + 4, tables[i].tag ^ offset);
        status = fns_profile_write(profile->file, offset, sizeof marker, marker);
    }
    LONGINT created;
    GetDateTime(&created);
    font_store32(directory, signature ^ cursor);
    font_store32(directory + 4, 1);
    font_store32(directory + 8, CL(created));
    font_store32(directory + 12, directory_length);
    font_store16(directory + 22, divisions);
    if (!status)
        status = fns_profile_write(profile->file, cursor, directory_length, directory);
    profile->directory_offset = cursor;
    return status;
}

static int carbon_FNSProfileCreate(ROMlib_carbon_ppc_frame* call)
{
    const FSSpec* input = font_output(call->words[0], sizeof *input);
    Byte* output = font_output(call->words[4], 4);
    if (!input || !output)
        return font_result(call, paramErr);
    FSSpec spec = *input;
    const uint32_t version = call->words[3];
    font_store32(output, 0);
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("FontSyncLib", "FNSProfileCreate", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    if (version && version != 1)
        return font_result(call, fns_bad_profile_version);
    fns_profile* profile = fns_profile_serial < 0xf6ffffff ? calloc(1, sizeof *profile) : NULL;
    if (!profile)
        return font_result(call, memFullErr);

    const uint32_t creator = call->words[1] ? call->words[1] : TICK("fns ");
    OSErr status = C_FSpCreate(&spec, creator, TICK("fnsp"), -1);
    if (status) {
        free(profile);
        return font_result(call, status);
    }
    INTEGER number;
    status = C_FSpOpenDF(&spec, fsRdWrPerm, &number);
    if (!status) {
        profile->file = CW(number);
        profile->writable = true;
        const uint32_t reservation = MAX(1, MIN(call->words[2], UINT16_MAX));
        status = fns_profile_create_directory(profile, reservation);
        if (status)
            FSClose(profile->file);
    }
    if (status) {
        C_FSpDelete(&spec);
        free(profile);
        return font_result(call, status);
    }
    fns_profile_publish(profile, output);
    return font_result(call, noErr);
}


static int carbon_FNSProfileOpen(ROMlib_carbon_ppc_frame* call)
{
    const FSSpec* input = font_output(call->words[0], sizeof *input);
    Byte* output = font_output(call->words[2], 4);
    if (!input || !output)
        return font_result(call, paramErr);
    FSSpec spec = *input;
    font_store32(output, 0);
    /* A saved profile must remain usable by its mutation and matching APIs. */
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("FontSyncLib", "FNSProfileOpen", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);

    INTEGER number;
    const SignedByte permission = (uint8_t)call->words[1] ? fsRdWrPerm : fsRdPerm;
    OSErr status = C_FSpOpenDF(&spec, permission, &number);
    if (status)
        return font_result(call, status);
    const int16_t file = CW(number);
    fns_profile* profile = fns_profile_serial < 0xf6ffffff ? calloc(1, sizeof *profile) : NULL;
    if (!profile) {
        FSClose(file);
        return font_result(call, memFullErr);
    }
    profile->file = file;
    profile->writable = permission == fsRdWrPerm;
    status = fns_profile_read_directory(profile);
    if (status) {
        FSClose(file);
        free(profile);
        return font_result(call, status);
    }
    fns_profile_publish(profile, output);
    return font_result(call, noErr);
}

static int carbon_FNSProfileClose(ROMlib_carbon_ppc_frame* call)
{
    fns_profile** link = fns_find_profile(call->words[0]);
    fns_profile* profile = *link;
    if (!profile)
        return fns_profile_fallback(call, "FNSProfileClose");
    OSErr status = FSClose(profile->file);
    *link = profile->next;
    free(profile);
    return font_result(call, status);
}

static int fns_profile_query(ROMlib_carbon_ppc_frame* call, bool version)
{
    Byte* output = font_output(call->words[1], 4);
    if (!output || (version && !call->words[0]))
        return font_result(call, paramErr);
    const fns_profile* profile = *fns_find_profile(call->words[0]);
    if (!profile)
        return fns_profile_fallback(call, version ? "FNSProfileGetVersion" : "FNSProfileCountReferences");
    font_store32(output, version ? font_read32(profile->directory + 4) : font_read16(profile->directory + 20));
    return font_result(call, noErr);
}

static int carbon_FNSProfileGetVersion(ROMlib_carbon_ppc_frame* call)
{
    return fns_profile_query(call, true);
}

static int carbon_FNSProfileCountReferences(ROMlib_carbon_ppc_frame* call)
{
    return fns_profile_query(call, false);
}


typedef struct {
    uint32_t tag, offset, length;
} fns_profile_attribute;

typedef struct {
    uint32_t tag, next, end;
} fns_profile_table;

static OSErr fns_profile_tables(const fns_profile* profile, fns_profile_table* tables)
{
    const Byte* directory = profile->directory;
    const uint32_t divisions = font_read16(directory + 22);
    for (uint32_t division = 0; division < divisions; ++division) {
        const Byte* descriptor = directory + 24 + division * 12;
        const uint32_t start = font_read32(descriptor + 4);
        uint32_t end = profile->directory_offset;
        for (uint32_t i = 0; i < divisions; ++i) {
            const uint32_t other = font_read32(directory + 28 + i * 12);
            if (i != division && other == start)
                return fns_invalid_profile_file;
            if (other > start && other < end)
                end = other;
        }
        if (start < fns_profile_prefix_size || start > end || end - start < 8)
            return fns_invalid_profile_file;
        Byte word[4];
        OSErr status = fns_profile_read(profile->file, start, sizeof word, word);
        if (status)
            return status;
        const uint32_t tag = font_read32(descriptor);
        if (font_read32(word) != tag)
            return fns_invalid_profile_file;
        tables[division] = (fns_profile_table){tag, start + 4, end};
    }
    return noErr;
}

static OSErr fns_profile_next_attribute(const fns_profile* profile, fns_profile_table* table,
                                         fns_profile_attribute* attribute)
{
    if (table->end - table->next < 4)
        return fns_invalid_profile_file;
    Byte word[4];
    OSErr status = fns_profile_read(profile->file, table->next, sizeof word, word);
    if (status)
        return status;
    const uint32_t size = font_read32(word), data = table->next + 4;
    if (size > table->end - data || ((size + 3) & ~UINT32_C(3)) > table->end - data)
        return fns_invalid_profile_file;
    *attribute = (fns_profile_attribute){table->tag, data, size};
    table->next = data + ((size + 3) & ~UINT32_C(3));
    return noErr;
}


static int32_t fns_profile_load_reference(const fns_profile* profile, fns_profile_table* tables,
                                          fns_reference** decoded)
{
    const uint32_t divisions = font_read16(profile->directory + 22);
    fns_profile_attribute attributes[14];
    unsigned metadata = divisions;
    uint32_t length = 32;
    for (unsigned i = 0; i < divisions; ++i) {
        OSErr status = fns_profile_next_attribute(profile, &tables[i], &attributes[i]);
        if (status)
            return status;
        const uint32_t size = attributes[i].length;
        if (attributes[i].tag == TICK("fnsr")) {
            if (metadata != divisions || size != 12)
                return fns_invalid_profile_file;
            metadata = i;
        } else {
            const uint32_t padded = (size + 3) & ~UINT32_C(3);
            if (length > INT32_MAX - 8 || padded > INT32_MAX - length - 8)
                return fns_invalid_profile_file;
            length += 8 + padded;
        }
    }
    if (metadata == divisions)
        return fns_invalid_profile_file;
    Byte* wire = calloc(1, length);
    if (!wire)
        return memFullErr;
    int32_t status = fns_profile_read(profile->file, attributes[metadata].offset, 12, wire + 4);
    font_store32(wire, length);
    font_store32(wire + 16, TICK("fnsr"));
    font_store32(wire + 20, length - 16);
    font_store32(wire + 28, divisions - 1);
    uint32_t cursor = 32;
    for (unsigned i = 0; !status && i < divisions; ++i) {
        if (i == metadata)
            continue;
        const fns_profile_attribute* entry = &attributes[i];
        const uint32_t size = entry->length, padded = (size + 3) & ~UINT32_C(3);
        font_store32(wire + cursor, entry->tag);
        font_store32(wire + cursor + 4, ((padded - size) << 30) | ((padded + 8) >> 2));
        if (size)
            status = fns_profile_read(profile->file, entry->offset, size, wire + cursor + 8);
        cursor += padded + 8;
    }
    if (!status) {
        ag_store_checksum(wire + 16, length - 16);
        status = fns_decode_reference(wire, length, decoded);
    }
    free(wire);
    return status;
}

static int carbon_FNSProfileGetIndReference(ROMlib_carbon_ppc_frame* call)
{
    Byte* output = font_output(call->words[2], 4);
    if (!output)
        return font_result(call, paramErr);
    const fns_profile* profile = *fns_find_profile(call->words[0]);
    if (!profile)
        return fns_profile_fallback(call, "FNSProfileGetIndReference");
    const uint32_t index = call->words[1];
    if (index >= font_read16(profile->directory + 20))
        return font_result(call, fns_name_index_out_of_range);
    fns_reference* ref = NULL;
    fns_profile_table tables[14];
    int32_t status = fns_profile_tables(profile, tables);
    const uint32_t divisions = font_read16(profile->directory + 22);
    for (uint32_t i = 0; !status && i < index; ++i) {
        for (uint32_t division = 0; !status && division < divisions; ++division) {
            fns_profile_attribute ignored;
            status = fns_profile_next_attribute(profile, &tables[division], &ignored);
        }
    }
    if (!status)
        status = fns_profile_load_reference(profile, tables, &ref);
    if (!status)
        status = fns_publish_reference(ref, output);
    if (status)
        font_store32(output, 0);
    return font_result(call, status);
}


static int fns_saved_profile_reference_call(ROMlib_carbon_ppc_frame* call, const char* export_name)
{
    if ((call->words[0] & UINT32_C(0xff000000)) == UINT32_C(0xf6000000))
        return font_result(call, fns_invalid_profile_file);
    fns_reference* ref = *fns_find_reference(call->words[1]);
    if (!ref) {
        if (fns_native_token(call->words[1]))
            return font_result(call, fns_invalid_reference);
        return fns_profile_fallback(call, export_name);
    }
    ROMlib_carbon_reference operation, unflatten, dispose;
    if (!ROMlib_carbon_load_reference("FontSyncLib", export_name, &operation) ||
        !ROMlib_carbon_load_reference("FontSyncLib", "FNSReferenceUnflatten", &unflatten) ||
        !ROMlib_carbon_load_reference("FontSyncLib", "FNSReferenceDispose", &dispose))
        return font_result(call, fns_invalid_profile_file);
    if (!ref->wire_length && !ref->encoded) {
        const int32_t status = fns_encode_reference(ref);
        if (status)
            return font_result(call, status);
    }
    const uint32_t length = ref->wire_length ? ref->wire_length : ref->encoded_length;
    Ptr data = NewPtr(length);
    if (!data)
        return font_result(call, memFullErr);
    memcpy(data, ref->wire_length ? ref->sfnt : ref->encoded, length);
    _Alignas(16) Byte result[4] = {0};
    ROMlib_carbon_ppc_frame translated = *call;
    translated.words[0] = US_TO_SYN68K(data);
    translated.words[1] = length;
    translated.words[2] = US_TO_SYN68K(result);
    const int decoded = ROMlib_carbon_invoke_frame(unflatten.function, &translated);
    DisposPtr(data);
    if (!decoded)
        return 0;
    if (translated.words[0])
        return font_result(call, (int32_t)translated.words[0]);

    const uint32_t original_argument = call->words[1], saved = font_read32(result);
    call->words[1] = saved;
    const int invoked = ROMlib_carbon_invoke_frame(operation.function, call);
    call->words[1] = original_argument;
    ROMlib_carbon_ppc_frame release = *call;
    release.words[0] = saved;
    ROMlib_carbon_invoke_frame(dispose.function, &release);
    return invoked;
}


static int carbon_FNSProfileMatchReference(ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* args = call->words;
    if ((args[3] && !args[4]) || (args[2] && !(args[2] & fns_default_options)))
        return font_result(call, paramErr);
    const fns_profile* profile = *fns_find_profile(args[0]);
    if (!profile)
        return fns_saved_profile_reference_call(call, "FNSProfileMatchReference");
    const fns_reference* reference = *fns_find_reference(args[1]);
    if (!reference)
        return font_result(call, fns_invalid_reference);

    const uint32_t entries = font_read16(profile->directory + 20);
    const uint32_t capacity = MIN(args[3], entries);
    Byte* indices = font_output(args[4], capacity * 4);
    Byte* count = font_output(args[5], 4);
    if ((capacity && !indices) || (args[5] && !count))
        return font_result(call, paramErr);
    Byte* matches = capacity ? malloc(capacity * 4) : NULL;
    if (capacity && !matches)
        return font_result(call, memFullErr);

    const uint32_t options = fns_match_options(args[2]);
    fns_profile_table tables[14];
    int32_t status = entries ? fns_profile_tables(profile, tables) : noErr;
    uint32_t total = 0;
    for (uint32_t i = 0; !status && i < entries; ++i) {
        fns_reference* candidate = NULL;
        status = fns_profile_load_reference(profile, tables, &candidate);
        if (status)
            break;
        const fns_match_result match = fns_compare_references(reference, candidate, options);
        fns_free_reference(candidate);
        if (match.differing || match.missing)
            continue;
        if (total < capacity)
            font_store32(matches + total * 4, i);
        ++total;
    }
    if (!status) {
        if (total && capacity)
            memcpy(indices, matches, MIN(total, capacity) * 4);
        font_store32(count, total);
        if (!total)
            status = fns_mismatch;
    }
    free(matches);
    return font_result(call, status);
}


typedef enum {
    fns_profile_clear,
    fns_profile_compact,
    fns_profile_remove_index,
} fns_profile_edit;

static OSErr fns_profile_replace_file(fns_profile* profile, const Byte* old, LONGINT old_size, const Byte* data,
                                      LONGINT size)
{
    OSErr status = size > old_size ? SetEOF(profile->file, size) : noErr;
    if (!status)
        status = fns_profile_write(profile->file, 0, size, data);
    if (!status && size < old_size)
        status = SetEOF(profile->file, size);
    if (status) {
        OSErr restored = SetEOF(profile->file, old_size);
        if (!restored)
            restored = fns_profile_write(profile->file, 0, old_size, old);
        if (restored) {
            fns_profile** link = fns_find_profile(profile->token);
            *link = profile->next;
            FSClose(profile->file);
            free(profile);
        }
    }
    return status;
}

static OSErr fns_profile_edit_table(const Byte* source, Byte* data, const fns_profile_table* table, uint32_t count,
                                    uint32_t index, fns_profile_edit edit, uint32_t target, uint32_t* used)
{
    const uint32_t start = table->next - 4;
    uint32_t cursor = table->next, removed_offset = 0, removed_size = 0;
    if (edit != fns_profile_clear) {
        for (uint32_t i = 0; i < count; ++i) {
            if (table->end - cursor < 4)
                return fns_invalid_profile_file;
            const uint32_t length = font_read32(source + cursor);
            if (length > table->end - cursor - 4)
                return fns_invalid_profile_file;
            const uint32_t extent = 4 + ((length + 3) & ~UINT32_C(3));
            if (extent > table->end - cursor)
                return fns_invalid_profile_file;
            if (edit == fns_profile_remove_index && i == index) {
                removed_offset = cursor - start;
                removed_size = extent;
            }
            cursor += extent;
        }
    }
    if (table->end - cursor < 4)
        return fns_invalid_profile_file;
    uint32_t length = cursor - start + 4;
    memcpy(data + target, source + start, length);
    if (removed_size) {
        const uint32_t after = removed_offset + removed_size;
        memmove(data + target + removed_offset, data + target + after, length - after);
        length -= removed_size;
    }
    font_store32(data + target + length - 4, table->tag ^ target);
    *used = length;
    return noErr;
}

static OSErr fns_profile_rewrite(fns_profile* profile, fns_profile_edit edit, uint32_t index)
{
    const uint32_t count = font_read16(profile->directory + 20);
    if (edit == fns_profile_remove_index && index >= count)
        return fns_name_index_out_of_range;
    if (!profile->writable)
        return edit == fns_profile_compact ? noErr : permErr;

    fns_profile_table tables[14];
    OSErr status = fns_profile_tables(profile, tables);
    LONGINT size = 0;
    if (!status)
        status = GetEOF(profile->file, &size);
    if (status)
        return status;
    const uint32_t start = profile->directory_offset, directory_length = font_read32(profile->directory + 12);
    if (size <= 0 || start > (uint32_t)size || directory_length != (uint32_t)size - start)
        return fns_invalid_profile_file;
    Byte* source = malloc(size);
    Byte* data = malloc(size);
    if (!source || !data) {
        free(source);
        free(data);
        return memFullErr;
    }
    status = fns_profile_read(profile->file, 0, size, source);
    if (status) {
        free(source);
        free(data);
        return status;
    }
    memcpy(data, source, size);

    Byte directory[fns_profile_directory_size];
    memcpy(directory, profile->directory, directory_length);
    const uint32_t divisions = font_read16(directory + 22);
    uint32_t next = fns_profile_prefix_size;
    for (uint32_t i = 0; !status && i < divisions; ++i) {
        const fns_profile_table* table = &tables[i];
        const uint32_t target = edit == fns_profile_compact ? next : table->next - 4;
        /* A compacted table can only move within the original table area. */
        if (edit == fns_profile_compact && table->end - (table->next - 4) > start - next) {
            status = fns_invalid_profile_file;
            break;
        }
        uint32_t used;
        status = fns_profile_edit_table(source, data, table, count, index, edit, target, &used);
        if (!status) {
            font_store32(directory + 28 + i * 12, target);
            font_store32(directory + 32 + i * 12, used);
            if (edit == fns_profile_compact)
                next += used;
        }
    }
    if (!status) {
        const uint32_t offset = edit == fns_profile_compact ? next : start;
        const uint32_t length = offset + directory_length;
        const uint32_t new_count = edit == fns_profile_clear ? 0 : count - (edit == fns_profile_remove_index);
        LONGINT date;
        GetDateTime(&date);
        font_store32(directory, TICK("fnsp") ^ offset);
        font_store32(directory + 8, CL(date));
        font_store16(directory + 20, new_count);
        if (edit == fns_profile_clear)
            font_store32(directory + 16, 0);
        font_store32(data + 8, offset);
        memcpy(data + offset, directory, directory_length);
        status = fns_profile_replace_file(profile, source, size, data, length);
        if (!status) {
            memcpy(profile->directory, directory, directory_length);
            profile->directory_offset = offset;
        }
    }
    free(source);
    free(data);
    return status;
}

static int fns_profile_edit_call(ROMlib_carbon_ppc_frame* call, fns_profile_edit edit, const char* export_name)
{
    fns_profile* profile = *fns_find_profile(call->words[0]);
    if (!profile)
        return fns_profile_fallback(call, export_name);
    return font_result(call, fns_profile_rewrite(profile, edit, call->words[1]));
}

static int carbon_FNSProfileRemoveIndReference(ROMlib_carbon_ppc_frame* call)
{
    return fns_profile_edit_call(call, fns_profile_remove_index, "FNSProfileRemoveIndReference");
}

static int carbon_FNSProfileClear(ROMlib_carbon_ppc_frame* call)
{
    return fns_profile_edit_call(call, fns_profile_clear, "FNSProfileClear");
}

static int carbon_FNSProfileCompact(ROMlib_carbon_ppc_frame* call)
{
    return fns_profile_edit_call(call, fns_profile_compact, "FNSProfileCompact");
}


typedef struct {
    uint32_t tag, source, used, capacity;
    const Byte* added;
    uint32_t added_length;
} fns_profile_insert_table;

static OSErr fns_profile_insert_columns(const fns_profile* profile, fns_profile_insert_table* columns,
                                         uint32_t count)
{
    fns_profile_table tables[14];
    OSErr status = fns_profile_tables(profile, tables);
    const uint32_t divisions = font_read16(profile->directory + 22);
    for (uint32_t i = 0; !status && i < divisions; ++i) {
        fns_profile_table* table = &tables[i];
        const uint32_t start = table->next - 4;
        for (uint32_t index = 0; !status && index < count; ++index) {
            fns_profile_attribute ignored;
            status = fns_profile_next_attribute(profile, table, &ignored);
        }
        if (!status && table->end - table->next < 4)
            status = fns_invalid_profile_file;
        columns[i] = (fns_profile_insert_table){table->tag, start, table->next - start + 4, table->end - start,
                                                NULL, 0};
    }
    return status;
}

static bool fns_profile_insert_value(fns_profile_insert_table* columns, uint32_t* divisions, uint32_t tag,
                                     const Byte* value, uint32_t length)
{
    uint32_t table = 0;
    while (table < *divisions && columns[table].tag != tag)
        ++table;
    if (table == *divisions) {
        if (table >= 14)
            return false;
        columns[table].tag = tag;
        ++*divisions;
    }
    if (!columns[table].added) {
        columns[table].added = value;
        columns[table].added_length = length;
    }
    return true;
}

static int32_t fns_profile_insert_reference(fns_profile* profile, fns_reference* ref)
{
    const uint32_t count = font_read16(profile->directory + 20);
    if (count == UINT16_MAX)
        return memFullErr;
    if (!ref->wire_length && !ref->encoded) {
        int32_t status = fns_encode_reference(ref);
        if (status)
            return status;
    }
    const Byte* wire = ref->wire_length ? ref->sfnt : ref->encoded;
    const uint32_t wire_length = ref->wire_length ? ref->wire_length : ref->encoded_length;
    fns_profile_insert_table columns[14] = {0};
    OSErr status = fns_profile_insert_columns(profile, columns, count);
    if (status)
        return status;

    uint32_t divisions = font_read16(profile->directory + 22);
    const uint32_t metadata = TICK("fnsr");
    if (!fns_profile_insert_value(columns, &divisions, metadata, wire + 4, 12))
        return fns_invalid_profile_file;
    for (uint32_t offset = 32; offset < wire_length;) {
        const uint32_t tag = font_read32(wire + offset), packed = font_read32(wire + offset + 4);
        const uint32_t span = packed << 2;
        if (tag != metadata &&
            !fns_profile_insert_value(columns, &divisions, tag, wire + offset + 8, span - 8 - (packed >> 30)))
            return fns_invalid_profile_file;
        offset += span;
    }

    uint32_t directory_offset = fns_profile_prefix_size;
    const uint32_t directory_length = 24 + divisions * 12;
    for (uint32_t i = 0; i < divisions; ++i) {
        fns_profile_insert_table* column = &columns[i];
        if (!column->source)
            column->used = 8 + count * 4;
        const uint64_t need = (uint64_t)column->used + 4 + ((column->added_length + 3) & ~UINT32_C(3));
        if (need > INT32_MAX - directory_length - directory_offset)
            return memFullErr;
        column->capacity = MAX(column->capacity, (uint32_t)need);
        if (column->capacity > INT32_MAX - directory_length - directory_offset)
            return memFullErr;
        directory_offset += column->capacity;
    }
    LONGINT old_size;
    status = GetEOF(profile->file, &old_size);
    if (status)
        return status;
    if (old_size < fns_profile_prefix_size ||
        (uint32_t)old_size != profile->directory_offset + font_read32(profile->directory + 12))
        return fns_invalid_profile_file;

    const uint32_t size = directory_offset + directory_length;
    Byte* source = malloc(old_size);
    Byte* data = calloc(1, size);
    if (!source || !data) {
        free(source);
        free(data);
        return memFullErr;
    }
    status = fns_profile_read(profile->file, 0, old_size, source);
    if (!status) {
        Byte* directory = data + directory_offset;
        memcpy(data, source, fns_profile_prefix_size);
        memcpy(directory, profile->directory, 24);
        font_store32(data + 8, directory_offset);
        font_store32(data + 12, directory_length);
        font_store32(directory, TICK("fnsp") ^ directory_offset);
        LONGINT updated;
        GetDateTime(&updated);
        font_store32(directory + 8, CL(updated));
        font_store32(directory + 12, directory_length);
        font_store16(directory + 20, count + 1);
        font_store16(directory + 22, divisions);
        uint32_t largest = font_read32(directory + 16), offset = fns_profile_prefix_size;
        for (uint32_t i = 0; i < divisions; ++i) {
            const fns_profile_insert_table* column = &columns[i];
            Byte* entry = directory + 24 + i * 12;
            Byte* table = data + offset;
            const uint32_t padding = (column->added_length + 3) & ~UINT32_C(3);
            const uint32_t used = column->used + 4 + padding;
            if (column->source)
                memcpy(table, source + column->source, column->used - 4);
            font_store32(table, column->tag);
            font_store32(table + column->used - 4, column->added_length);
            if (column->added_length)
                memcpy(table + column->used, column->added, column->added_length);
            font_store32(table + used - 4, column->tag ^ offset);
            font_store32(entry, column->tag);
            font_store32(entry + 4, offset);
            font_store32(entry + 8, used);
            largest = MAX(largest, column->added_length);
            offset += column->capacity;
        }
        font_store32(directory + 16, largest);
        status = fns_profile_replace_file(profile, source, old_size, data, size);
        if (!status) {
            memcpy(profile->directory, directory, directory_length);
            profile->directory_offset = directory_offset;
        }
    }
    free(source);
    free(data);
    return status;
}

static int32_t fns_profile_find_matching_reference(const fns_profile* profile, const fns_reference* reference,
                                                   uint32_t* index)
{
    const uint32_t entries = font_read16(profile->directory + 20);
    if (!entries)
        return fns_mismatch;
    fns_profile_table tables[14];
    int32_t status = fns_profile_tables(profile, tables);
    for (uint32_t i = 0; !status && i < entries; ++i) {
        fns_reference* candidate = NULL;
        status = fns_profile_load_reference(profile, tables, &candidate);
        if (!status) {
            const fns_match_result match = fns_compare_references(reference, candidate, UINT32_MAX);
            fns_free_reference(candidate);
            if (!match.differing && !match.missing) {
                *index = i;
                return noErr;
            }
        }
    }
    return status ? status : fns_mismatch;
}


static int carbon_FNSProfileAddReference(ROMlib_carbon_ppc_frame* call)
{
    fns_profile* profile = *fns_find_profile(call->words[0]);
    fns_reference* reference = *fns_find_reference(call->words[1]);
    if (!profile)
        return fns_saved_profile_reference_call(call, "FNSProfileAddReference");
    if (!reference)
        return font_result(call, fns_invalid_reference);
    if (!profile->writable)
        return font_result(call, permErr);
    uint32_t duplicate;
    const int32_t status = fns_profile_find_matching_reference(profile, reference, &duplicate);
    if (status != fns_mismatch)
        return font_result(call, status ? status : fns_duplicate_reference);
    return font_result(call, fns_profile_insert_reference(profile, reference));
}


static int carbon_FNSProfileRemoveReference(ROMlib_carbon_ppc_frame* call)
{
    fns_profile* profile = *fns_find_profile(call->words[0]);
    if (!profile)
        return fns_saved_profile_reference_call(call, "FNSProfileRemoveReference");
    if (!profile->writable)
        return font_result(call, permErr);
    const fns_reference* reference = *fns_find_reference(call->words[1]);
    if (!reference)
        return font_result(call, fns_invalid_reference);
    uint32_t index;
    const int32_t status = fns_profile_find_matching_reference(profile, reference, &index);
    return font_result(call, status ? status : fns_profile_rewrite(profile, fns_profile_remove_index, index));
}


#endif
