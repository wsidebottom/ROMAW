/*+===================================================================
  File:      color_image_profiles.h

  Summary:   Implements ColorSync scripting for JPEG ICC profiles.

  Classes:   None.

  Functions: Static CSScriptingLib JPEG image query exports.

  Origin:    CMScriptingPlugin.h from Universal Interfaces 3.4.2 and
             the JPEG ICC_PROFILE APP2 wire format.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_COLOR_IMAGE_PROFILES_H
#define ROMAW_CARBON_COLOR_IMAGE_PROFILES_H

#include "color_jpeg_codec.h"

typedef struct {
    const Byte* bytes;
    uint32_t size;
} color_jpeg_chunk;

typedef struct {
    Byte* bytes;
    size_t length;
    size_t scan;
    uint32_t space;
    uint32_t chunks;
    uint32_t profile_size;
    color_jpeg_chunk parts[255];
} color_jpeg;

static int color_image_saved(ROMlib_carbon_ppc_frame* call, const char* name, OSErr status)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("CSScriptingLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, status);
}

static OSErr color_image_read_file(const FSSpec* input, Byte** result, size_t* size)
{
    FSSpec spec = *input;
    INTEGER refnum;
    OSErr status = C_FSpOpenDF(&spec, fsRdPerm, &refnum);
    if (status)
        return status;
    const int16_t file = CW(refnum);
    LONGINT length = 0;
    status = GetEOF(file, &length);
    if (!status && length <= 0)
        status = color_profile_invalid;
    Byte* bytes = !status ? malloc(length) : NULL;
    if (!status && !bytes)
        status = memFullErr;
    if (!status) {
        LONGINT amount = length;
        status = FSRead(file, &amount, (Ptr)bytes);
        if (!status && amount != length)
            status = eofErr;
    }
    FSClose(file);
    if (status)
        free(bytes);
    else {
        *result = bytes;
        *size = length;
    }
    return status;
}

static const Byte color_jpeg_icc[] = "ICC_PROFILE";

static bool color_jpeg_is_profile(const Byte* payload, size_t length, Byte marker)
{
    return marker == 0xe2 && length >= sizeof color_jpeg_icc + 2 &&
           !memcmp(payload, color_jpeg_icc, sizeof color_jpeg_icc);
}

static bool color_jpeg_frame(Byte marker)
{
    return marker >= 0xc0 && marker <= 0xcf && marker != 0xc4 && marker != 0xc8 && marker != 0xcc;
}

static OSErr color_jpeg_segment(const color_jpeg* jpeg, size_t* offset, Byte* marker, const Byte** payload, size_t* size)
{
    size_t cursor = *offset;
    if (cursor >= jpeg->length || jpeg->bytes[cursor++] != 0xff)
        return color_profile_invalid;
    while (cursor < jpeg->length && jpeg->bytes[cursor] == 0xff)
        ++cursor;
    if (cursor >= jpeg->length)
        return color_profile_invalid;
    *marker = jpeg->bytes[cursor++];
    if (*marker == 0xd9 || *marker == 0x01) {
        *payload = NULL;
        *size = 0;
        *offset = cursor;
        return noErr;
    }
    if (*marker == 0xd8 || jpeg->length - cursor < 2)
        return color_profile_invalid;
    const uint16_t length = font_read16(jpeg->bytes + cursor);
    if (length < 2 || length > jpeg->length - cursor)
        return color_profile_invalid;
    *payload = jpeg->bytes + cursor + 2;
    *size = length - 2;
    *offset = cursor + length;
    return noErr;
}

static OSErr color_jpeg_parse(color_jpeg* jpeg)
{
    OSErr status;
    if (jpeg->length < 4 || font_read16(jpeg->bytes) != 0xffd8)
        return color_profile_invalid;
    size_t offset = 2;
    while (offset < jpeg->length) {
        const size_t start = offset;
        const Byte* payload;
        size_t size;
        Byte marker;
        status = color_jpeg_segment(jpeg, &offset, &marker, &payload, &size);
        if (status)
            return status;
        if (marker == 0xda) {
            if (!jpeg->space || size < 6 || !payload[0] || size != (size_t)payload[0] * 2 + 4)
                return color_profile_invalid;
            jpeg->scan = start;
            break;
        }
        if (color_jpeg_frame(marker)) {
            if (size < 6 || size != (size_t)payload[5] * 3 + 6 || !font_read16(payload + 1) ||
                !font_read16(payload + 3))
                return color_profile_invalid;
            jpeg->space = payload[5] == 1 ? TICK("GRAY") : payload[5] == 3 ? TICK("RGB ") :
                          payload[5] == 4 ? TICK("CMYK") : 0;
        }
        if (color_jpeg_is_profile(payload, size, marker)) {
            const uint32_t index = payload[12], count = payload[13];
            if (!index || index > count || (jpeg->chunks && jpeg->chunks != count) || jpeg->parts[index - 1].bytes)
                return color_profile_invalid;
            jpeg->chunks = count;
            jpeg->parts[index - 1] = (color_jpeg_chunk){payload + 14, size - 14};
            jpeg->profile_size += size - 14;
        }
    }
    if (!jpeg->scan)
        return color_profile_invalid;
    for (uint32_t i = 0; i < jpeg->chunks; ++i)
        if (!jpeg->parts[i].bytes)
            return color_profile_invalid;
    return noErr;
}

static OSErr color_jpeg_read(const FSSpec* spec, color_jpeg* jpeg)
{
    const OSErr status = color_image_read_file(spec, &jpeg->bytes, &jpeg->length);
    return status ? status : color_jpeg_parse(jpeg);
}

static OSErr color_open_embedded_profile(const color_jpeg* jpeg, uint32_t output)
{
    if (!jpeg->profile_size)
        return color_profile_index_error;
    color_owned_profile_source* source = calloc(1, sizeof *source);
    if (!source)
        return memFullErr;
    source->backing = NewHandle(jpeg->profile_size);
    if (!source->backing) {
        free(source);
        return memFullErr;
    }
    Byte* bytes = (Byte*)STARH(source->backing);
    for (uint32_t i = 0; i < jpeg->chunks; ++i) {
        memcpy(bytes, jpeg->parts[i].bytes, jpeg->parts[i].size);
        bytes += jpeg->parts[i].size;
    }

    Byte* location = (Byte*)NewPtr(6);
    if (!location) {
        DisposHandle(source->backing);
        free(source);
        return memFullErr;
    }
    font_store16(location, 2);
    font_store32(location + 2, US_TO_SYN68K(source->backing));
    ROMlib_carbon_ppc_frame request = {.words = {output, US_TO_SYN68K(location)}};
    color_profile_open_memory(&request, false);
    DisposPtr((Ptr)location);
    const OSErr status = (int16_t)request.words[0];
    if (status) {
        DisposHandle(source->backing);
        free(source);
    }
    else {
        source->profile = font_read32(font_output(output, 4));
        source->next = color_owned_profile_sources;
        color_owned_profile_sources = source;
    }
    return status;
}

enum color_image_query { color_image_valid, color_image_space, color_image_count, color_image_profile };

static int color_read_image(ROMlib_carbon_ppc_frame* call, const char* name, enum color_image_query operation)
{
    const FSSpec* spec = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *spec, 0) : NULL;
    if (!spec || spec->name[0] >= sizeof spec->name)
        return font_result(call, paramErr);
    const uint32_t output = call->words[operation == color_image_profile ? 2 : 1];
    Byte* result = operation == color_image_valid ? NULL : font_output(output, 4);
    if (operation != color_image_valid && !result)
        return font_result(call, paramErr);
    color_jpeg jpeg = {0};
    OSErr status = color_jpeg_read(spec, &jpeg);
    const bool use_saved = status != noErr;
    if (!status) {
        if (operation == color_image_space)
            font_store32(result, jpeg.space);
        else if (operation == color_image_count)
            font_store32(result, jpeg.chunks != 0);
        else if (operation == color_image_profile) {
            font_store32(result, 0);
            status = call->words[1] == 1 ? color_open_embedded_profile(&jpeg, output) : color_profile_index_error;
        }
    }
    free(jpeg.bytes);
    if (use_saved || (operation == color_image_profile && status == -170))
        return color_image_saved(call, name, status);
    return font_result(call, status);
}

#define COLOR_IMAGE_QUERY(name, operation)                                              \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                              \
    {                                                                                   \
        return color_read_image(call, #name, operation);                                \
    }

COLOR_IMAGE_QUERY(CMValidImage, color_image_valid)
COLOR_IMAGE_QUERY(CMGetImageSpace, color_image_space)
COLOR_IMAGE_QUERY(CMCountImageProfiles, color_image_count)
COLOR_IMAGE_QUERY(CMGetIndImageProfile, color_image_profile)

#undef COLOR_IMAGE_QUERY

enum color_image_edit { color_image_embed, color_image_unembed, color_image_set };

static int color_jpeg_pack_profile(uint32_t profile, Byte** bytes, uint32_t* length)
{
    const Byte* record = color_profile_memory(color_profile_indirect(profile), color_profile_header_data + 128, 0);
    if (!record || color_read(record, 4) != TICK("aces") || color_read(record + 4, 4) != TICK("acsp"))
        return color_profile_invalid;
    const uint32_t handle = color_read(record + color_profile_tags, 4);
    const uint32_t address = color_profile_indirect(handle);
    const uint32_t count = color_profile_indirect(address);
    const uint64_t size = 4 + UINT64_C(16) * count;
    if (size > INT32_MAX || color_profile_handle_size(handle) < (Size)size)
        return color_profile_invalid;
    const Byte* table = color_profile_memory(address, size, 0);
    return table ? color_profile_pack(record, table, count, bytes, length) : color_profile_invalid;
}

static OSErr color_jpeg_write(int16_t refnum, const Byte* bytes, LONGINT size)
{
    LONGINT amount = size;
    OSErr status = FSWrite(refnum, &amount, (Ptr)bytes);
    return !status && amount != size ? ioErr : status;
}

static bool color_jpeg_preserve_metadata(Byte marker)
{
    return marker == 0xe1 || marker == 0xed || marker == 0xfe;
}

static OSErr color_jpeg_write_metadata(int16_t refnum, const color_jpeg* source)
{
    OSErr status = noErr;
    size_t offset = 2;
    while (!status && offset < source->scan) {
        const size_t start = offset;
        const Byte* payload;
        size_t size;
        Byte marker;
        status = color_jpeg_segment(source, &offset, &marker, &payload, &size);
        if (!status && color_jpeg_preserve_metadata(marker))
            status = color_jpeg_write(refnum, source->bytes + start, offset - start);
    }
    return status;
}

static OSErr color_jpeg_write_copy(int16_t refnum, const color_jpeg* jpeg, const color_jpeg* metadata,
                                  const Byte* profile, uint32_t profile_size)
{
    enum { payload_max = UINT16_MAX - 2 - sizeof color_jpeg_icc - 2 };
    size_t offset = 2;
    OSErr status = color_jpeg_write(refnum, jpeg->bytes, 2);
    while (!status && offset < jpeg->scan) {
        const size_t start = offset;
        const Byte* payload;
        size_t size;
        Byte marker;
        status = color_jpeg_segment(jpeg, &offset, &marker, &payload, &size);
        if (!status && !color_jpeg_is_profile(payload, size, marker))
            status = color_jpeg_write(refnum, jpeg->bytes + start, offset - start);
    }
    if (!status && metadata)
        status = color_jpeg_write_metadata(refnum, metadata);
    for (uint32_t pos = 0, index = 1; !status && pos < profile_size; ++index) {
        uint32_t amount = profile_size - pos;
        if (amount > payload_max)
            amount = payload_max;
        Byte header[16] = {0xff, 0xe2};
        font_store16(header + 2, 2 + sizeof color_jpeg_icc + 2 + amount);
        memcpy(header + 4, color_jpeg_icc, sizeof color_jpeg_icc);
        Byte sequence[2] = {index, (profile_size + payload_max - 1) / payload_max};
        status = color_jpeg_write(refnum, header, sizeof header);
        if (!status)
            status = color_jpeg_write(refnum, sequence, sizeof sequence);
        if (!status)
            status = color_jpeg_write(refnum, profile + pos, amount);
        pos += amount;
    }
    if (!status)
        status = color_jpeg_write(refnum, jpeg->bytes + jpeg->scan, jpeg->length - jpeg->scan);
    return status;
}

static OSErr color_image_destination(FSSpec* destination, const FSSpec* source)
{
    CInfoPBRec catalog = {0};
    PP_ASSIGN(catalog.hFileInfo.ioNamePtr, (StringPtr)destination->name);
    catalog.hFileInfo.ioVRefNum = destination->vRefNum;
    catalog.hFileInfo.ioDirID = destination->parID;
    const OSErr status = PBGetCatInfo(&catalog, FALSE);
    if (status)
        return status == fnfErr ? noErr : status;
    if (catalog.hFileInfo.ioFlAttrib & ATTRIB_ISADIR) {
        destination->parID = catalog.dirInfo.ioDrDirID;
        memcpy(destination->name, source->name, source->name[0] + 1);
    }
    return noErr;
}

static void color_image_temporary_name(FSSpec* spec, unsigned long stamp, unsigned attempt)
{
    spec->name[0] = snprintf((char*)spec->name + 1, sizeof spec->name - 1, "ROMAW Color %08lx.%02x", stamp, attempt);
}

static OSErr color_image_replace(FSSpec* destination, FSSpec* temporary, unsigned long stamp)
{
    OSErr status = C_FSpExchangeFiles(temporary, destination);
    if (status != wrgVolTypErr)
        return status;

    // Host volumes cannot exchange forks. Keep the old destination until the
    // finished image has acquired its name, and restore it if publication fails.
    FSSpec backup = *destination;
    for (unsigned attempt = 0; attempt < 256; ++attempt) {
        color_image_temporary_name(&backup, stamp, attempt);
        status = C_FSpRename(destination, backup.name);
        if (status != dupFNErr)
            break;
    }
    if (status)
        return status;
    status = C_FSpRename(temporary, destination->name);
    if (status) {
        const OSErr restored = C_FSpRename(&backup, destination->name);
        return restored ? restored : status;
    }
    C_FSpDelete(&backup);
    return noErr;
}

static OSErr color_image_publish(FSSpec* source, FSSpec* destination, bool replace, const color_jpeg* jpeg,
                                 const color_jpeg* metadata, const Byte* profile, uint32_t profile_size)
{
    FInfo info;
    OSErr status = C_FSpGetFInfo(source, &info);
    if (status)
        return status;
    FInfo existing;
    status = C_FSpGetFInfo(destination, &existing);
    const bool exists = status == noErr;
    if (exists && !replace)
        return dupFNErr;
    if (!exists && status != fnfErr)
        return status;

    FSSpec temporary = *destination;
    const unsigned long stamp = TickCount();
    for (unsigned attempt = 0; attempt < 256; ++attempt) {
        color_image_temporary_name(&temporary, stamp, attempt);
        status = C_FSpCreate(&temporary, CL(info.fdCreator), CL(info.fdType), -1);
        if (status != dupFNErr)
            break;
    }
    if (status)
        return status;

    INTEGER refnum;
    status = C_FSpOpenDF(&temporary, fsWrPerm, &refnum);
    if (!status) {
        const int16_t file = CW(refnum);
        status = color_jpeg_write_copy(file, jpeg, metadata, profile, profile_size);
        const OSErr closed = FSClose(file);
        if (!status)
            status = closed;
    }
    if (!status)
        status = exists ? color_image_replace(destination, &temporary, stamp)
                        : C_FSpRename(&temporary, destination->name);
    C_FSpDelete(&temporary);
    return status;
}

static int color_edit_image(ROMlib_carbon_ppc_frame* call, const char* name, enum color_image_edit operation)
{
    const FSSpec* source = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *source, 0) : NULL;
    const FSSpec* target = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *target, 0) : NULL;
    if (!source || source->name[0] >= sizeof source->name)
        return font_result(call, paramErr);
    if (call->words[1] && (!target || target->name[0] >= sizeof target->name))
        return font_result(call, paramErr);

    FSSpec destination = target ? *target : *source;
    FSSpec original = *source;
    const bool replace = !target || (uint8_t)call->words[2] != 0;
    OSErr status = target ? color_image_destination(&destination, &original) : noErr;
    if (status)
        return color_image_saved(call, name, status);
    color_jpeg jpeg = {0};
    Byte* profile = NULL;
    uint32_t profile_size = 0;
    status = color_jpeg_read(&original, &jpeg);
    if (!status && operation == color_image_set && (call->words[3] != 1 || !jpeg.chunks))
        status = color_profile_index_error;
    if (!status && operation != color_image_unembed)
        status = color_jpeg_pack_profile(call->words[operation == color_image_set ? 4 : 3], &profile, &profile_size);
    if (!status && profile_size > 255 * (UINT16_MAX - 2 - sizeof color_jpeg_icc - 2))
        status = color_profile_invalid;
    if (status) {
        free(profile);
        free(jpeg.bytes);
        return color_image_saved(call, name, status);
    }

    status = color_image_publish(&original, &destination, replace, &jpeg, NULL, profile, profile_size);
    free(profile);
    free(jpeg.bytes);
    return font_result(call, status);
}

enum color_image_transform { color_image_match, color_image_proof, color_image_link };

static bool color_jpeg_can_transform(const color_jpeg* jpeg)
{
    if (jpeg->space != TICK("RGB "))
        return false;
    size_t offset = 2;
    while (offset < jpeg->scan) {
        Byte marker;
        const Byte* payload;
        size_t size;
        if (color_jpeg_segment(jpeg, &offset, &marker, &payload, &size))
            return false;
        // Keep EXIF/XMP, Photoshop metadata and comments. Other APP markers can
        // govern how the codec interprets pixels, so leave those to the plugin.
        if ((marker == 0xe0 && (size != 14 || memcmp(payload, "JFIF", 4))) ||
            (marker > 0xe0 && marker <= 0xef && !color_jpeg_preserve_metadata(marker) &&
             !color_jpeg_is_profile(payload, size, marker)))
            return false;
    }
    return true;
}

static OSErr color_image_load_transform_profile(const color_jpeg* jpeg, uint32_t ref, uint32_t intent,
                                                 bool source, ROMlib_color_image_profile* profile)
{
    Byte* data = NULL;
    uint32_t size = 0;
    if (ref) {
        const OSErr status = color_jpeg_pack_profile(ref, &data, &size);
        if (status)
            return status;
    }
    else if (source && jpeg->profile_size) {
        size = jpeg->profile_size;
        data = malloc(size);
        if (!data)
            return memFullErr;
        Byte* position = data;
        for (unsigned i = 0; i < jpeg->chunks; ++i) {
            memcpy(position, jpeg->parts[i].bytes, jpeg->parts[i].size);
            position += jpeg->parts[i].size;
        }
    }
    else if (!source)
        return paramErr;

    if (data && (size < 128 || font_read32(data + 36) != TICK("acsp"))) {
        free(data);
        return color_profile_invalid;
    }
    if (intent == UINT32_MAX)
        intent = data ? font_read32(data + 64) : 0;
    if (intent > 3) {
        free(data);
        return paramErr;
    }
    *profile = (ROMlib_color_image_profile){data, size, intent};
    return noErr;
}

static int color_transform_image(ROMlib_carbon_ppc_frame* call, const char* name, enum color_image_transform operation)
{
    const FSSpec* input = call->words[0] ? ROMlib_carbon_try_guest_memory(call->words[0], sizeof *input, 0) : NULL;
    const FSSpec* target = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], sizeof *target, 0) : NULL;
    if (!input || input->name[0] >= sizeof input->name ||
        (call->words[1] && (!target || target->name[0] >= sizeof target->name)))
        return font_result(call, paramErr);
    const unsigned count = operation == color_image_link ? 1 : operation == color_image_proof ? 3 : 2;
    const unsigned quality = call->words[3];
    if (quality > 2)
        return color_image_saved(call, name, paramErr);
    FSSpec source = *input;
    FSSpec destination = target ? *target : source;
    OSErr status = target ? color_image_destination(&destination, &source) : noErr;
    if (status)
        return color_image_saved(call, name, status);

    const bool link = operation == color_image_link;
    color_jpeg jpeg = {0}, converted = {0};
    ROMlib_color_image_profile profiles[3] = {{0}};
    status = color_jpeg_read(&source, &jpeg);
    if (!status && !color_jpeg_can_transform(&jpeg))
        status = color_profile_invalid;
    for (unsigned i = 0; !status && i < count; ++i) {
        const uint32_t intent = i == 0 ? call->words[5] : UINT32_MAX;
        const uint32_t profile = call->words[i == 0 ? 4 : 5 + i];
        status = color_image_load_transform_profile(&jpeg, profile, intent, i == 0 && !link, &profiles[i]);
    }

    const Byte* first = profiles[0].bytes;
    const Byte* last = profiles[count - 1].bytes;
    if (!status && ((first && font_read32(first + 16) != TICK("RGB ")) || !last ||
                    font_read32(last + (link ? 20 : 16)) != TICK("RGB ") ||
                    (link && font_read32(last + 12) != TICK("link"))))
        status = color_profile_invalid;
    if (!status && !ROMlib_color_transform_jpeg(jpeg.bytes, jpeg.length, profiles, count, quality,
                                                &converted.bytes, &converted.length))
        status = color_profile_invalid;
    if (!status)
        status = color_jpeg_parse(&converted);
    const bool ready = !status;
    if (ready)
        status = color_image_publish(&source, &destination, !target || (uint8_t)call->words[2], &converted, &jpeg,
                                     link ? NULL : last, link ? 0 : profiles[count - 1].length);
    for (unsigned i = 0; i < count; ++i)
        free((void*)profiles[i].bytes);
    free(converted.bytes);
    free(jpeg.bytes);
    return ready ? font_result(call, status) : color_image_saved(call, name, status);
}

static int carbon_CMMatchImage(ROMlib_carbon_ppc_frame* call)
{
    return color_transform_image(call, "CMMatchImage", color_image_match);
}

static int carbon_CMProofImage(ROMlib_carbon_ppc_frame* call)
{
    return color_transform_image(call, "CMProofImage", color_image_proof);
}

static int carbon_CMLinkImage(ROMlib_carbon_ppc_frame* call)
{
    return color_transform_image(call, "CMLinkImage", color_image_link);
}

static int carbon_CMEmbedImage(ROMlib_carbon_ppc_frame* call)
{
    return color_edit_image(call, "CMEmbedImage", color_image_embed);
}

static int carbon_CMUnembedImage(ROMlib_carbon_ppc_frame* call)
{
    return color_edit_image(call, "CMUnembedImage", color_image_unembed);
}

static int carbon_CMSetIndImageProfile(ROMlib_carbon_ppc_frame* call)
{
    return color_edit_image(call, "CMSetIndImageProfile", color_image_set);
}


#endif
