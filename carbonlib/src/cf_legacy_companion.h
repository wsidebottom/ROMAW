/*+===================================================================
  File:      cf_legacy_companion.h

  Summary:   Classic Core Foundation character conversion, string scanning, XML descriptions, and file URLs.

  Classes:   None.

  Functions: Private PowerPC frame handlers.

  Origin:    Mac OS 9 System CoreFoundationLib transition vectors and code.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_CF_LEGACY_COMPANION_H
#define ROMAW_CARBON_CF_LEGACY_COMPANION_H

#include "cfx_internal.h"

static bool carbon_cf_legacy_profile(const ROMlib_carbon_reference* ref, uint32 offset)
{
    return ref->code_offset == offset && ref->code_size == 0x3f870 && ref->toc && !ref->toc_offset &&
           ref->toc_size == 0x5564;
}

static int carbon_cf_legacy_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                      ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("CoreFoundationLib", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x3f870 && ref->toc && !ref->toc_offset &&
        ref->toc_size == 0x5564)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int carbon_cf_legacy_CFMacOSRomanToPrecompUnicode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFMacOSRomanToPrecompUnicode", 0x31bd0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    static const struct {
        uint16 value, base, combining;
    } roman[] = {

#include "disk-images/src/macroman.inc"
    };
    const Byte byte = call->words[0];
    uint16 character = byte < 128 ? byte : roman[byte - 128].value;
    if (byte == 0xbd)
        character = 0x2126;
    else if (byte == 0xdb)
        character = 0x00a4;
    call->words[0] = character;
    return 1;
}

static int carbon_cf_legacy_CFWinLatin1ToPrecompUnicode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFWinLatin1ToPrecompUnicode", 0x31bf4, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    static const uint16 c1[] = {
        0x20ac, 0xfffd, 0x201a, 0x0192, 0x201e, 0x2026, 0x2020, 0x2021, 0x02c6, 0x2030, 0x0160,
        0x2039, 0x0152, 0xfffd, 0x017d, 0xfffd, 0xfffd, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022,
        0x2013, 0x2014, 0x02dc, 0x2122, 0x0161, 0x203a, 0x0153, 0xfffd, 0x017e, 0x0178,
    };
    const Byte byte = call->words[0];
    call->words[0] = (byte >= 0x80 && byte < 0xa0) ? c1[byte - 0x80] : byte;
    return 1;
}

static int carbon_cf_legacy_CFTypeGetTypeID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFTypeGetTypeID", 0xbe1c, call, &ref);
    return disposition == 1 ? cfp_get(US_TO_SYN68K(ref.toc) + 0x45f8, &call->words[0]) : disposition == 2;
}

static int carbon_cf_legacy_Initialize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    /* This can be called by the fragment's own initializer. */
    if (!ROMlib_carbon_probe_reference("CoreFoundationLib", "__CFInitialize", &ref))
        return 0;
    if (!carbon_cf_legacy_profile(&ref, 0xbec8))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    enum { classes = 31, initial_capacity = 32 };

    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 started, table, count, capacity;
    if (!cfp_get(toc + 0x618, &started))
        return 0;
    if (started)
        return 1;
    if (!cfp_get(toc + 0x4580, &table) || !cfp_get(toc + 0x620, &count) || !cfp_get(toc + 0x624, &capacity))
        return 0;
    if (count || (!table && capacity))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (capacity < classes) {
        const uint32 grow[] = {table, initial_capacity * 4};
        if (!cfp_private(&ref, 0x36dd8, grow, NELEM(grow), &table) || !table || !cfp_write(toc + 0x4580, table) ||
            !cfp_write(toc + 0x624, initial_capacity))
            return 0;
    }

    uint32 class_words[classes], type_words[classes];
    for (unsigned i = 0; i < classes; ++i) {
        class_words[i] = CL(toc + 0x1e74 + i * 0x18);
        type_words[classes - i - 1] = CL(i);
    }
    void* class_data = ROMlib_carbon_try_guest_memory(table, sizeof class_words, 1);
    void* type_ids = ROMlib_carbon_try_guest_memory(toc + 0x4584, sizeof type_words, 1);
    if (!class_data || !type_ids || !cfp_write(toc + 0x618, 1))
        return 0;
    memcpy(class_data, class_words, sizeof class_words);
    memcpy(type_ids, type_words, sizeof type_words);
    if (!cfp_write(toc + 0x620, classes))
        return 0;

    static const uint32 boot[] = {0xb4e4, 0x16528, 0x16634};
    for (unsigned i = 0; i < NELEM(boot); ++i)
        if (!cfp_private(&ref, boot[i], NULL, 0, NULL))
            return 0;
    /* With the stock type order, the allocator class is ID 2. */
    const uint32 dictionary[] = {0, 0, 0, 0};
    uint32 lookup;
    return cfp_private(&ref, 0x137f4, dictionary, NELEM(dictionary), &lookup) && cfp_write(toc + 0x61c, lookup);
}

static size_t carbon_cf_legacy_xml_info_size(uint32 type)
{
    switch (type) {
    case 1:
        return 8;
    case 2:
        return 12;
    case 4:
    case 11:
        return 4;
    default:
        return 0;
    }
}

static bool carbon_cf_legacy_release(const ROMlib_carbon_reference* ref, uint32 object)
{
    return !object || cfp_private(ref, 0xc278, &object, 1, NULL);
}

static bool carbon_cf_legacy_deallocate(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 address)
{
    const uint32 args[] = {allocator, address};
    return !address || cfp_private(ref, 0xba10, args, NELEM(args), NULL);
}

static bool carbon_cf_legacy_xml_dispose(const ROMlib_carbon_reference* ref, uint32 address)
{
    uint32 type, text, info, allocator;
    if (!cfp_get(address, &type) || !cfp_get(address + 4, &text) || !cfp_get(address + 8, &info) ||
        !cfp_get(address + 12, &allocator))
        return false;
    bool ok = carbon_cf_legacy_release(ref, text);
    if (info && carbon_cf_legacy_xml_info_size(type)) {
        uint32 object;
        const bool released = cfp_get(info, &object) && carbon_cf_legacy_release(ref, object);
        ok = released && ok;
        if (type == 2) {
            const bool released_order = cfp_get(info + 4, &object) && carbon_cf_legacy_release(ref, object);
            ok = released_order && ok;
        }
    }
    const bool removed_info = carbon_cf_legacy_deallocate(ref, allocator, info);
    const bool removed = carbon_cf_legacy_deallocate(ref, allocator, address);
    const bool released_allocator = carbon_cf_legacy_release(ref, allocator);
    return ok && removed_info && removed && released_allocator;
}

static bool carbon_cf_legacy_xml_copy_string(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 text,
                                             uint32* result)
{
    *result = 0;
    const uint32 args[] = {allocator, text};
    return !text || (cfp_private(ref, 0x27a80, args, NELEM(args), result) && *result);
}

static bool carbon_cf_legacy_xml_copy_attributes(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 source,
                                                 uint32 target)
{
    uint32 dictionary, order, count = 0;
    if (!cfp_get(source, &dictionary) || !cfp_get(source + 4, &order) ||
        (order && !cfp_private(ref, 0xf770, &order, 1, &count)))
        return false;
    const Byte* empty = ROMlib_carbon_try_guest_memory(source + 8, 1, 0);
    Byte* copied_empty = ROMlib_carbon_try_guest_memory(target + 8, 1, 1);
    if (!empty || !copied_empty)
        return false;
    *copied_empty = *empty;
    if (!count)
        return true;
    if ((int32)count < 0 || !dictionary)
        return false;
    const uint32 toc = US_TO_SYN68K(ref->toc);
    const uint32 new_dictionary[] = {allocator, count, toc + 0x22d8, toc + 0x2308};
    const uint32 new_order[] = {allocator, count, toc + 0x21f0};
    uint32 values = 0, keys = 0;
    if (!cfp_private(ref, 0x137f4, new_dictionary, NELEM(new_dictionary), &values) || !values ||
        !cfp_write(target, values) || !cfp_private(ref, 0xf638, new_order, NELEM(new_order), &keys) || !keys ||
        !cfp_write(target + 4, keys))
        return false;
    for (uint32 i = 0; i < count; ++i) {
        const uint32 at[] = {order, i};
        uint32 key, value, new_key = 0, new_value = 0;
        bool ok = cfp_private(ref, 0xf8a8, at, NELEM(at), &key) && key &&
                  carbon_cf_legacy_xml_copy_string(ref, allocator, key, &new_key);
        if (ok) {
            const uint32 find[] = {dictionary, key};
            ok = cfp_private(ref, 0x13d28, find, NELEM(find), &value) && value &&
                 carbon_cf_legacy_xml_copy_string(ref, allocator, value, &new_value);
        }
        if (ok) {
            const uint32 append[] = {keys, new_key};
            const uint32 assign[] = {values, new_key, new_value};
            ok = cfp_private(ref, 0xfb4c, append, NELEM(append), NULL) &&
                 cfp_private(ref, 0x142dc, assign, NELEM(assign), NULL);
        }
        const bool released_key = carbon_cf_legacy_release(ref, new_key);
        const bool released_value = carbon_cf_legacy_release(ref, new_value);
        if (!ok || !released_key || !released_value)
            return false;
    }
    return true;
}

static bool carbon_cf_legacy_xml_copy_info(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 type,
                                           uint32 source, uint32 target)
{
    if (type == 2)
        return carbon_cf_legacy_xml_copy_attributes(ref, allocator, source, target);
    uint32 object, copied = 0;
    if (!cfp_get(source, &object))
        return false;
    if (type == 1) {
        uint32 encoding;
        if (!cfp_get(source + 4, &encoding) || !cfp_write(target + 4, encoding) ||
            (object && !cfp_private(ref, 0xc1d4, &object, 1, &copied)))
            return false;
    }
    else if (!carbon_cf_legacy_xml_copy_string(ref, allocator, object, &copied))
        return false;
    return cfp_write(target, copied);
}

static int carbon_cf_legacy_xml_copy(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, uint32* result)
{
    uint32 allocator = call->words[0], source = call->words[1], type, text, info;
    *result = 0;
    if (!source || source > UINT32_MAX - 12 || !cfp_get(source, &type) || !cfp_get(source + 4, &text) ||
        !cfp_get(source + 8, &info))
        return 0;
    const size_t info_size = info ? carbon_cf_legacy_xml_info_size(type) : 0;
    if (info && (!info_size || !ROMlib_carbon_try_guest_memory(info, info_size, 0)))
        return 0;

    const bool retained =
        allocator ? cfp_private(ref, 0xc1d4, &allocator, 1, NULL) : cfp_private(ref, 0xb6d0, NULL, 0, &allocator);
    if (!retained || !allocator)
        return 1;
    const uint32 allocate[] = {allocator, 16, 0};
    uint32 record = 0, copied_text = 0, copied_info = 0;
    bool ok = cfp_private(ref, 0xb8a8, allocate, NELEM(allocate), &record) && record;
    Byte* bytes = ok ? ROMlib_carbon_try_guest_memory(record, 16, 1) : NULL;
    if (!bytes) {
        carbon_cf_legacy_deallocate(ref, allocator, record);
        carbon_cf_legacy_release(ref, allocator);
        return 1;
    }
    memset(bytes, 0, 16);
    ok = cfp_write(record, type) && cfp_write(record + 12, allocator) &&
         carbon_cf_legacy_xml_copy_string(ref, allocator, text, &copied_text) && cfp_write(record + 4, copied_text);
    if (ok && info_size) {
        const uint32 extra[] = {allocator, info_size, 0};
        ok = cfp_private(ref, 0xb8a8, extra, NELEM(extra), &copied_info) && copied_info;
        Byte* info_memory = ok ? ROMlib_carbon_try_guest_memory(copied_info, info_size, 1) : NULL;
        if (info_memory) {
            memset(info_memory, 0, info_size);
            ok = cfp_write(record + 8, copied_info) &&
                 carbon_cf_legacy_xml_copy_info(ref, allocator, type, info, copied_info);
        }
        else {
            carbon_cf_legacy_deallocate(ref, allocator, copied_info);
            ok = false;
        }
    }
    if (ok)
        *result = record;
    else
        carbon_cf_legacy_xml_dispose(ref, record);
    return 1;
}

static int carbon_cf_legacy_CFXMLCreateDataTypeDescriptionCopy(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFXMLCreateDataTypeDescriptionCopy", 0x1f7c0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 result;
    if (!carbon_cf_legacy_xml_copy(&ref, call, &result))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    call->words[0] = result;
    return 1;
}

static int carbon_cf_legacy_CFXMLDestroyDataTypeDescription(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFXMLDestroyDataTypeDescription", 0x1fab0, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 record = call->words[0];
    if (!record || !ROMlib_carbon_try_guest_memory(record, 16, 0))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    return carbon_cf_legacy_xml_dispose(&ref, record);
}

static int carbon_cf_legacy_CFXMLTreeCreateFromDescription(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFXMLTreeCreateFromDescription", 0x1fecc, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 retain, release, describe, copy;
    if (!cfp_get(toc + 0x234, &retain) || !cfp_get(toc + 0x4b8, &release) || !cfp_get(toc + 0x4b4, &describe))
        return 0;
    if (!carbon_cf_legacy_xml_copy(&ref, call, &copy))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!copy) {
        call->words[0] = 0;
        return 1;
    }
    const uint32 context[] = {0, CL(copy), CL(retain), CL(release), CL(describe)};
    const uint32 create[] = {call->words[0], US_TO_SYN68K(context)};
    const bool ok = cfp_private(&ref, 0x14bd0, create, NELEM(create), &call->words[0]);
    if (!ok || !call->words[0])
        carbon_cf_legacy_xml_dispose(&ref, copy);
    return ok;
}

static int carbon_cf_legacy_URLInit(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("_CFURLInit", 0x4bd0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 toc = US_TO_SYN68K(ref.toc), string = call->words[1], base = call->words[2];
    uint32 allocator = call->words[0], type;
    if (!string || !cfp_get(toc + 0x45a4, &type))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!(allocator ? cfp_private(&ref, 0xc1d4, &allocator, 1, NULL) : cfp_private(&ref, 0xb6d0, NULL, 0, &allocator)))
        return 0;

    uint32 object = 0;
    const uint32 allocate[] = {allocator, 0x28, 0};
    const bool allocated = cfp_private(&ref, 0xb8a8, allocate, NELEM(allocate), &object);
    if (!allocated || !object) {
        const bool released = carbon_cf_legacy_release(&ref, allocator);
        call->words[0] = 0;
        return allocated && released;
    }
    const uint32 fields[] = {CL((type & 0xff) << 8), CL(string), 0, 0, 0, 0, 0, 0, CL(allocator), 0};
    void* storage = ROMlib_carbon_try_guest_memory(object, sizeof fields, 1);
    if (!storage || !cfp_private(&ref, 0xc1d4, &string, 1, NULL)) {
        carbon_cf_legacy_deallocate(&ref, allocator, object);
        carbon_cf_legacy_release(&ref, allocator);
        return 0;
    }
    memcpy(storage, fields, sizeof fields);
    uint32 flags, ancestor = 0;
    const bool parsed = cfp_private(&ref, 0x4738, &object, 1, NULL) && cfp_get(object + 0xc, &flags);
    if (!parsed || (base && !(flags & 1) && !cfp_private(&ref, 0x5924, &base, 1, &ancestor)) ||
        !cfp_write(object + 8, ancestor)) {
        carbon_cf_legacy_release(&ref, object);
        return 0;
    }
    call->words[0] = object;
    return 1;
}

static int carbon_cf_legacy_hfs_colon(const ROMlib_carbon_reference* ref, uint32* colon)
{
    uint32 literal;
    return cfp_get(US_TO_SYN68K(ref->toc) + 0x368, &literal) && cfp_private(ref, 0x27e0c, &literal, 1, colon) && *colon;
}

static int carbon_cf_legacy_hfs_slice(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 string, uint32 start,
                                      uint32 length, Str255 output)
{
    const uint32 substring[] = {allocator, string, start, length};
    uint32 slice = 0, encoding, result = 0;
    bool ok = cfp_private(ref, 0x277e8, substring, NELEM(substring), &slice) && slice &&
              cfp_private(ref, 0x256ac, NULL, 0, &encoding);
    if (ok) {
        const uint32 to_pascal[] = {slice, US_TO_SYN68K(output), 255, encoding};
        ok = cfp_private(ref, 0x28d94, to_pascal, NELEM(to_pascal), &result);
    }
    const bool released = carbon_cf_legacy_release(ref, slice);
    return ok && released && (Byte)result;
}

static int carbon_cf_legacy_GetFSSpecFromPathString(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("_CFGetFSSpecFromPathString", 0x7b14, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 allocator = call->words[0], string = call->words[1], output = call->words[2];
    FSSpec* spec = output ? ROMlib_carbon_try_guest_memory(output, sizeof *spec, 1) : NULL;
    if (!string || !spec)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    uint32 length, colon;
    if (!cfp_private(&ref, 0x283bc, &string, 1, &length) || !carbon_cf_legacy_hfs_colon(&ref, &colon))
        return 0;
    uint32 start = 0, directory = 0;
    int16 volume = 0;
    Str255 component;
    bool valid = true;
    while (length - start > 250) {
        const bool first = start == 0;
        uint32 range[2] = {0};
        uint32 found;
        const uint32 search[] = {string, colon, start, first ? length : 250, first ? 0 : 4, US_TO_SYN68K(range)};
        if (!cfp_private(&ref, 0x29f0c, search, NELEM(search), &found))
            return 0;
        const uint32 split = CL(range[0]);
        if (!(Byte)found || split <= start || split >= length ||
            !carbon_cf_legacy_hfs_slice(&ref, allocator, string, start, split - start, component)) {
            valid = false;
            break;
        }
        start = split;
        if (first) {
            const uint32 args[] = {0, 0, US_TO_SYN68K(component), output};
            uint32 status;
            if (!cfp_private(&ref, 0x7acc, args, NELEM(args), &status))
                return 0;
            if ((int16)status) {
                valid = false;
                break;
            }
            volume = (int16)CW(spec->vRefNum);
            directory = CL(spec->parID);
        }
        else {
            CInfoPBRec info = {0};
            PP_ASSIGN(info.dirInfo.ioNamePtr, (Ptr)component);
            info.dirInfo.ioVRefNum = CW(volume);
            info.dirInfo.ioDrDirID = CL(directory);
            const uint32 catalog = US_TO_SYN68K(&info);
            uint32 status;
            if (!cfp_import(&ref, 0x3d7b4, "InterfaceLib", "PBGetCatInfoSync", &catalog, 1, &status))
                return 0;
            if ((int16)status) {
                valid = false;
                break;
            }
            directory = CL(info.dirInfo.ioDrDirID);
        }
    }
    if (valid)
        valid = carbon_cf_legacy_hfs_slice(&ref, allocator, string, start, length - start, component);
    if (valid) {
        const uint32 args[] = {(uint32)(int32)volume, directory, US_TO_SYN68K(component), output};
        if (!cfp_private(&ref, 0x7acc, args, NELEM(args), NULL))
            return 0;
    }
    call->words[0] = valid;
    return 1;
}

static bool carbon_cf_legacy_hfs_component(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 array,
                                           const Byte* name)
{
    uint32 encoding, string = 0;
    if (!cfp_private(ref, 0x256ac, NULL, 0, &encoding))
        return false;
    const uint32 args[] = {allocator, US_TO_SYN68K(name), encoding};
    if (!cfp_private(ref, 0x274c4, args, NELEM(args), &string) || !string)
        return false;
    const uint32 insert[] = {array, 0, string};
    const bool inserted = cfp_private(ref, 0xfbf8, insert, NELEM(insert), NULL);
    const bool released = carbon_cf_legacy_release(ref, string);
    return inserted && released;
}

static int carbon_cf_legacy_CreateStringWithHFSPathFromFSSpec(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("_CFCreateStringWithHFSPathFromFSSpec", 0x7e50, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 allocator = call->words[0], input = call->words[1];
    const FSSpec* spec = input ? ROMlib_carbon_try_guest_memory(input, sizeof *spec, 0) : NULL;
    if (!spec || spec->name[0] > 63)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32 array = 0;
    const uint32 create[] = {allocator, 0, US_TO_SYN68K(ref.toc) + 0x21f0};
    if (!cfp_private(&ref, 0xf638, create, NELEM(create), &array))
        return 0;
    call->words[0] = 0;
    if (!array)
        return 1;
    bool ok = carbon_cf_legacy_hfs_component(&ref, allocator, array, spec->name);
    const uint16 volume = spec->vRefNum;
    uint32 directory = CL(spec->parID);
    /* Catalog directory IDs form a parent chain whose root is directory 2. */
    for (unsigned depth = 0; ok && depth < 256; ++depth) {
        Str255 name;
        CInfoPBRec info = {0};
        PP_ASSIGN(info.dirInfo.ioNamePtr, (Ptr)name);
        info.dirInfo.ioVRefNum = volume;
        info.dirInfo.ioFDirIndex = CW(-1);
        info.dirInfo.ioDrDirID = CL(directory);
        const uint32 catalog = US_TO_SYN68K(&info);
        uint32 status;
        if (!cfp_import(&ref, 0x3d7b4, "InterfaceLib", "PBGetCatInfoSync", &catalog, 1, &status) || (int16)status)
            break;
        ok = carbon_cf_legacy_hfs_component(&ref, allocator, array, name);
        const uint32 parent = CL(info.dirInfo.ioDrParID);
        if (directory == 2 || parent == directory)
            break;
        directory = parent;
    }
    uint32 colon;
    if (ok && carbon_cf_legacy_hfs_colon(&ref, &colon)) {
        const uint32 join[] = {allocator, array, colon};
        ok = cfp_private(&ref, 0x2b478, join, NELEM(join), &call->words[0]);
    }
    const bool released = carbon_cf_legacy_release(&ref, array);
    return ok && released;
}

static bool carbon_cf_legacy_url_literal(const ROMlib_carbon_reference* ref, uint32 literals, unsigned offset,
                                         uint32* string)
{
    const uint32 address = literals + offset;
    return cfp_private(ref, 0x27e0c, &address, 1, string) && *string;
}

static bool carbon_cf_legacy_url_decode(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 path, uint32 keep,
                                        uint32* output)
{
    const uint32 args[] = {allocator, path, keep};
    return cfp_private(ref, 0x3e08, args, NELEM(args), output);
}

static bool carbon_cf_legacy_url_posix(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 path, uint32 empty,
                                       uint32* output)
{
    if (!carbon_cf_legacy_url_decode(ref, allocator, path, empty, output) || !*output)
        return false;
    uint32 length, last;
    if (!cfp_private(ref, 0x283bc, output, 1, &length))
        return false;
    if (!length)
        return true;
    const uint32 at[] = {*output, length - 1};
    if (!cfp_private(ref, 0x284b8, at, NELEM(at), &last))
        return false;
    if ((uint16)last != '/')
        return true;

    const uint32 original = *output;
    const uint32 trim[] = {allocator, original, 0, length - 1};
    *output = 0;
    const bool converted = cfp_private(ref, 0x277e8, trim, NELEM(trim), output);
    const bool released = carbon_cf_legacy_release(ref, original);
    return converted && released;
}

static bool carbon_cf_legacy_url_drive(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 parts, uint32 empty,
                                       uint32 literals)
{
    uint32 first, decoded = 0, length;
    const uint32 item[] = {parts, 0};
    if (!cfp_private(ref, 0xf8a8, item, NELEM(item), &first) || !first)
        return false;
    bool ok = carbon_cf_legacy_url_decode(ref, allocator, first, empty, &decoded) && decoded &&
              cfp_private(ref, 0x283bc, &decoded, 1, &length);
    if (ok && length == 2) {
        const uint32 final[] = {decoded, 1};
        uint32 pipe;
        ok = cfp_private(ref, 0x284b8, final, NELEM(final), &pipe);
        if (ok && (uint16)pipe == '|') {
            const uint32 initial[] = {decoded, 0};
            uint32 drive_letter, format, replacement = 0;
            ok = cfp_private(ref, 0x284b8, initial, NELEM(initial), &drive_letter) &&
                 carbon_cf_legacy_url_literal(ref, literals, 0x4a, &format);
            if (ok) {
                const uint32 create[] = {allocator, 0, format, (uint16)drive_letter};
                ok = cfp_private(ref, 0x277a8, create, NELEM(create), &replacement) && replacement;
            }
            if (ok) {
                const uint32 set[] = {parts, 0, replacement};
                ok = cfp_private(ref, 0xfba4, set, NELEM(set), NULL);
            }
            const bool released = carbon_cf_legacy_release(ref, replacement);
            ok = ok && released;
        }
    }
    const bool released = carbon_cf_legacy_release(ref, decoded);
    return ok && released;
}

static bool carbon_cf_legacy_url_join(const ROMlib_carbon_reference* ref, uint32 allocator, uint32 path, uint32 style,
                                      uint32 empty, uint32 literals, uint32* output)
{
    uint32 delimiter, slash, split = 0, parts = 0, count = 0, joined = 0;
    if (!carbon_cf_legacy_url_literal(ref, literals, style == 1 ? 0 : 5, &delimiter) ||
        !carbon_cf_legacy_url_literal(ref, literals, 3, &slash))
        return false;
    const uint32 split_args[] = {allocator, path, slash};
    bool ok = cfp_private(ref, 0x2baf0, split_args, NELEM(split_args), &split) && split &&
              cfp_private(ref, 0xf770, &split, 1, &count);
    if (ok) {
        const uint32 copy[] = {allocator, style == 1 ? 0 : count, split};
        ok = cfp_private(ref, 0xf6f0, copy, NELEM(copy), &parts) && parts;
    }
    if (ok && count) {
        const uint32 at[] = {parts, count - 1};
        uint32 item, length;
        ok = cfp_private(ref, 0xf8a8, at, NELEM(at), &item) && cfp_private(ref, 0x283bc, &item, 1, &length);
        if (ok && !length) {
            ok = cfp_private(ref, 0xfe54, at, NELEM(at), NULL);
            --count;
        }
    }
    if (ok && count && (style == 1 || count > 1)) {
        const uint32 at[] = {parts, 0};
        uint32 item, length;
        ok = cfp_private(ref, 0xf8a8, at, NELEM(at), &item) && cfp_private(ref, 0x283bc, &item, 1, &length);
        if (ok && !length) {
            ok = cfp_private(ref, 0xfe54, at, NELEM(at), NULL);
            if (ok && style == 2)
                ok = carbon_cf_legacy_url_drive(ref, allocator, parts, empty, literals);
        }
        else if (ok && style == 1) {
            const uint32 prepend[] = {parts, 0, empty};
            ok = cfp_private(ref, 0xfbf8, prepend, NELEM(prepend), NULL);
        }
    }
    if (ok) {
        const uint32 args[] = {allocator, parts, delimiter};
        ok = cfp_private(ref, 0x2b478, args, NELEM(args), &joined) && joined &&
             carbon_cf_legacy_url_decode(ref, allocator, joined, empty, output);
    }
    const bool released_join = carbon_cf_legacy_release(ref, joined);
    const bool released_split = carbon_cf_legacy_release(ref, split);
    const bool released_parts = carbon_cf_legacy_release(ref, parts);
    return ok && released_join && released_split && released_parts;
}

static int carbon_cf_legacy_CFURLCreateStringWithFileSystemPath(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("CFURLCreateStringWithFileSystemPath", 0x2b9c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 allocator = call->words[0], input = call->words[1], style = call->words[2];
    if (!input || style > 2)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    uint32 base, absolute = 0, path = 0, converted = 0;
    if (!cfp_private(&ref, 0x5cf0, &input, 1, &base))
        return 0;
    if (base && (Byte)call->words[3] && (!cfp_private(&ref, 0x5924, &input, 1, &absolute) || !absolute))
        return 0;
    const uint32 url = absolute ? absolute : input;
    const bool copied = cfp_private(&ref, 0x5e20, &url, 1, &path);
    const bool released_absolute = carbon_cf_legacy_release(&ref, absolute);
    if (!copied || !released_absolute)
        return 0;
    call->words[0] = 0;
    if (!path)
        return 1;
    uint32 literals, empty;
    bool ok =
        cfp_get(US_TO_SYN68K(ref.toc) + 0x348, &literals) && carbon_cf_legacy_url_literal(&ref, literals, 2, &empty);
    if (ok)
        ok = style ? carbon_cf_legacy_url_join(&ref, allocator, path, style, empty, literals, &converted)
                   : carbon_cf_legacy_url_posix(&ref, allocator, path, empty, &converted);
    const bool released_path = carbon_cf_legacy_release(&ref, path);
    if (!ok || !released_path) {
        carbon_cf_legacy_release(&ref, converted);
        return 0;
    }
    call->words[0] = converted;
    return 1;
}

typedef struct {
    const ROMlib_carbon_reference* reference;
    uint32 buffer, length, position;
    uint16 character;
} carbon_cf_legacy_scan;

static bool carbon_cf_legacy_scan_read(carbon_cf_legacy_scan* scan, uint32 position)
{
    if (position >= scan->length) {
        scan->character = UINT16_MAX;
        return true;
    }
    const uint32 args[] = {scan->buffer, position};
    uint32 value;
    if (!cfp_private(scan->reference, 0x32ca0, args, NELEM(args), &value))
        return false;
    scan->character = value;
    return true;
}

static bool carbon_cf_legacy_scan_space(carbon_cf_legacy_scan* scan)
{
    for (;;) {
        if (!carbon_cf_legacy_scan_read(scan, scan->position))
            return false;
        const uint16 character = scan->character;
        if (!(character <= 0x20 || (character >= 0x7f && character <= 0xa0) ||
              (character >= 0x2000 && character <= 0x200b) || character == 0x3000))
            return true;
        ++scan->position;
    }
}

static bool carbon_cf_legacy_scan_begin(carbon_cf_legacy_scan* scan, const ROMlib_carbon_reference* ref, uint32 buffer,
                                        uint32 position)
{
    *scan = (carbon_cf_legacy_scan){.reference = ref, .buffer = buffer};
    return buffer && buffer <= UINT32_MAX - 0x8c && position && cfp_get(buffer + 0x8c, &scan->length) &&
           cfp_get(position, &scan->position) && (int32)scan->length >= 0 && (int32)scan->position >= 0;
}

static int carbon_cf_legacy_scan_result(ROMlib_carbon_ppc_frame* call, uint32 index, uint32 position, bool success)
{
    call->words[0] = success;
    return cfp_write(index, position);
}

static int carbon_cf_legacy_StringScanInteger(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("__CFStringScanInteger", 0x325c4, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 index = call->words[2], output = call->words[4];
    const bool wide = (Byte)call->words[3];
    const size_t width = wide ? 8 : 4;
    void* result = output ? ROMlib_carbon_try_guest_memory(output, width, 1) : NULL;
    carbon_cf_legacy_scan scan;
    if ((output && !result) || !carbon_cf_legacy_scan_begin(&scan, &ref, call->words[0], index))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_cf_legacy_scan_space(&scan))
        return 0;
    const bool negative = scan.character == '-';
    if (negative || scan.character == '+') {
        ++scan.position;
        if (!carbon_cf_legacy_scan_space(&scan))
            return 0;
    }
    if (scan.character < '0' || scan.character > '9')
        return carbon_cf_legacy_scan_result(call, index, scan.position, false);

    const uint64_t limit = (wide ? (uint64_t)INT64_MAX : INT32_MAX) + negative;
    uint64_t number = 0;
    do {
        const unsigned digit = scan.character - '0';
        number = number > (limit - digit) / 10 ? limit : number * 10 + digit;
        if (!carbon_cf_legacy_scan_read(&scan, ++scan.position))
            return 0;
    } while (scan.character >= '0' && scan.character <= '9');

    if (!carbon_cf_legacy_scan_result(call, index, scan.position, true))
        return 0;
    if (result) {
        const uint64_t bits = negative ? UINT64_C(0) - number : number;
        const uint32 words[] = {CL(bits >> 32), CL(bits)};
        memcpy(result, words + !wide, width);
    }
    return 1;
}

static bool carbon_cf_legacy_scan_double_character(uint16 character)
{
    return character == '+' || character == '-' || character == '.' || character == 'E' || character == 'e' ||
           (character >= '0' && character <= '9');
}

static int carbon_cf_legacy_StringScanDouble(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("__CFStringScanDouble", 0x32db0, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 index = call->words[2], output = call->words[3];
    void* result = output ? ROMlib_carbon_try_guest_memory(output, 8, 1) : NULL;
    carbon_cf_legacy_scan scan;
    if ((output && !result) || !carbon_cf_legacy_scan_begin(&scan, &ref, call->words[0], index))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!carbon_cf_legacy_scan_space(&scan))
        return 0;

    char local[256], *buffer = local;
    uint32 used = 0, capacity = sizeof local;
    bool ok = true;
    while (carbon_cf_legacy_scan_double_character(scan.character)) {
        if (used == capacity - 1) {
            if (capacity > INT32_MAX / 2) {
                ok = false;
                break;
            }
            capacity *= 2;
            char* larger = (char*)NewPtr(capacity);
            if (!larger) {
                ok = false;
                break;
            }
            memcpy(larger, buffer, used);
            if (buffer != local)
                DisposPtr((Ptr)buffer);
            buffer = larger;
        }
        buffer[used++] = (char)scan.character;
        if (!(ok = carbon_cf_legacy_scan_read(&scan, scan.position + used)))
            break;
    }

    if (ok && !used) {
        if (buffer != local)
            DisposPtr((Ptr)buffer);
        return carbon_cf_legacy_scan_result(call, index, scan.position, false);
    }
    uint32 end = 0;
    const uint32 start = US_TO_SYN68K(buffer);
    ROMlib_carbon_ppc_frame convert = *call;
    buffer[used] = 0;
    convert.words[0] = start;
    convert.words[1] = US_TO_SYN68K(&end);
    if (ok)
        ok = cfx_private_frame(&ref, 0x3b4c4, &convert);
    if (buffer != local)
        DisposPtr((Ptr)buffer);
    if (!ok)
        return 0;
    call->fpscr = convert.fpscr;
    const uint32 consumed = CL(end) - start;
    if (consumed > used)
        return 0;
    if (!carbon_cf_legacy_scan_result(call, index, scan.position + consumed, consumed != 0))
        return 0;
    if (consumed && result) {
        const uint64_t bits = convert.floating[0];
        const uint32 words[] = {CL(bits >> 32), CL(bits)};
        memcpy(result, words, sizeof words);
    }
    return 1;
}

static int carbon_cf_legacy_StrConvertBytesToUnicode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("__CFStrConvertBytesToUnicode", 0x30190, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 input = call->words[0], output = call->words[1], length = call->words[2];
    if (!length)
        return 1;
    const Byte* bytes = input && length <= INT32_MAX / 2 ? ROMlib_carbon_try_guest_memory(input, length, 0) : NULL;
    Byte* chars = output && length <= INT32_MAX / 2 ? ROMlib_carbon_try_guest_memory(output, length * 2, 1) : NULL;
    if (!bytes || !chars)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    const uint32 toc = US_TO_SYN68K(ref.toc);
    uint32 callback, encoding;
    if (!cfp_get(toc + 0x4628, &callback) || !cfp_get(toc + 0x2860, &encoding))
        return 0;
    if (!callback && encoding == UINT32_MAX) {
        if (!cfp_private(&ref, 0x25838, NULL, 0, NULL) || !cfp_get(toc + 0x2860, &encoding))
            return 0;
    }
    if (callback || encoding == 0x600) {
        for (unsigned i = 0; i < length; ++i) {
            uint32 value = bytes[i];
            if (callback && value >= 0x80 && !cfp_callback(callback, &value, 1, &value))
                return 0;
            const uint16 letter = CW(value);
            memcpy(chars + 2 * i, &letter, 2);
        }
        return 1;
    }

    const uint32 mapping[] = {CL(0x100), CL(encoding), CL(UINT32_MAX)};
    uint32 info = 0, status;
    const uint32 state = US_TO_SYN68K(&info);
    const uint32 create[] = {US_TO_SYN68K(mapping), state};
    if (!cfp_import(&ref, 0x3d634, "UnicodeConverter", "CreateTextToUnicodeInfo", create, NELEM(create), &status))
        return 0;
    if (status)
        return 1;
    uint32 consumed = 0, produced = 0;
    const uint32 convert[] = {
        CL(info), length, input, 0, 0, 0, 0, 0, 2 * length, US_TO_SYN68K(&consumed), US_TO_SYN68K(&produced), output};
    const bool converted =
        cfp_import(&ref, 0x3d64c, "UnicodeConverter", "ConvertFromTextToUnicode", convert, NELEM(convert), NULL);
    const bool disposed = cfp_import(&ref, 0x3d664, "UnicodeConverter", "DisposeTextToUnicodeInfo", &state, 1, NULL);
    return converted && disposed;
}

static int carbon_cf_legacy_nonlossy(const Byte* bytes, uint32 length, Byte* output, uint32* count)
{
    uint32 index = 0;
    *count = 0;
    while (index < length) {
        uint16 value = bytes[index++];
        if (value == '\\') {
            if (index == length)
                return 0;
            const Byte token = bytes[index++];
            value = token;
            if (token == 'u' || token == 'U') {
                if (length - index < 4)
                    return 0;
                value = 0;
                for (unsigned j = 0; j < 4; ++j) {
                    const Byte digit = bytes[index++];
                    if (digit >= '0' && digit <= '9')
                        value = (value << 4) | (digit - '0');
                    else if (digit >= 'A' && digit <= 'F')
                        value = (value << 4) | (digit - 'A' + 10);
                    else
                        return 0;
                }
            }
            else if (token != '\\') {
                if (length - index < 2 || token < '0' || token > '7')
                    return 0;
                value = token - '0';
                for (unsigned j = 0; j < 2; ++j) {
                    const Byte digit = bytes[index++];
                    if (digit < '0' || digit > '7')
                        return 0;
                    value = (value << 3) | (digit - '0');
                }
            }
        }
        if (output) {
            const uint16 encoded = CW(value);
            memcpy(output + *count * 2, &encoded, 2);
        }
        ++*count;
    }
    return 1;
}

static bool carbon_cf_legacy_decode_utf8(const ROMlib_carbon_reference* ref, uint32 input, uint32 length, uint32 output,
                                         uint32* units)
{
    const uint32 end = input + length;
    uint32 cursor = CL(input);
    *units = 0;
    while (CL(cursor) < end) {
        const uint32 prior = CL(cursor);
        const uint32 args[] = {US_TO_SYN68K(&cursor), end - prior, output + *units * 2};
        uint32 count;
        if (!cfp_private(ref, 0x3212c, args, NELEM(args), &count) || !count || count > 2 || CL(cursor) <= prior ||
            CL(cursor) > end || count > length - *units)
            return false;
        *units += count;
    }
    return true;
}

static int carbon_cf_legacy_StringDecodeByteStream(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = carbon_cf_legacy_reference("__CFStringDecodeByteStream", 0x30300, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 input = call->words[0], length = call->words[1], encoding = call->words[2], output = call->words[4];
    const bool prefer_ascii = !(Byte)call->words[3];
    const bool utf16 = encoding == 0x100, utf8 = encoding == 0x08000100u, nonlossy = encoding == 0xbff;
    const bool single = encoding == 0 || encoding == 0x201 || encoding == 0x500 || encoding == 0x600;
    if ((!utf16 && !utf8 && !nonlossy && !single) || length > INT32_MAX / 2 || input > UINT32_MAX - length)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    Byte* header = output ? ROMlib_carbon_try_guest_memory(output, 16, 1) : NULL;
    const Byte* bytes = input && length ? ROMlib_carbon_try_guest_memory(input, length, 0) : NULL;
    if (!header || (length && !bytes))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    header[4] = prefer_ascii;
    header[5] = 0;
    if (!cfp_write(output + 12, 0))
        return 0;
    call->words[0] = 1;
    if (!length)
        return 1;

    uint32 allocator, address;
    if (!cfp_get(output, &address) || !cfp_get(output + 8, &allocator))
        return 0;
    if (!allocator && (!cfp_private(&ref, 0xb698, NULL, 0, &allocator) || !cfp_write(output + 8, allocator)))
        return 0;

    bool ascii = prefer_ascii && (single || utf8);
    for (uint32 i = 0; ascii && i < length; ++i)
        if (bytes[i] & 0x80)
            ascii = false;
    uint32 count = length;
    bool little = false;
    if (utf16) {
        count = length / 2;
        if (length >= 2) {
            little = bytes[0] == 0xff && bytes[1] == 0xfe;
            if (little || (bytes[0] == 0xfe && bytes[1] == 0xff)) {
                bytes += 2;
                --count;
            }
        }
    }
    else if (nonlossy && !carbon_cf_legacy_nonlossy(bytes, length, NULL, &count))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32 bytes_required = (nonlossy ? length : count) * (ascii ? 1 : 2);
    const bool caller_buffer = address != 0;
    const bool allocated = !address && bytes_required > 1008;
    if (!address) {
        if (allocated) {
            const uint32 request[] = {allocator, bytes_required, 0};
            if (!cfp_private(&ref, 0xb8a8, request, NELEM(request), &address))
                return 0;
        }
        else
            address = output + 16;
    }
    Byte* target = address ? ROMlib_carbon_try_guest_memory(address, bytes_required ? bytes_required : 1, 1) : NULL;
    bool decoded = target != NULL;
    if (decoded && ascii)
        memmove(target, bytes, count);
    else if (decoded && utf16) {
        memmove(target, bytes, count * 2);
        if (little) {
            for (uint32 i = 0; i < count * 2; i += 2) {
                const Byte first = target[i];
                target[i] = target[i + 1];
                target[i + 1] = first;
            }
        }
    }
    else if (decoded && utf8)
        decoded = carbon_cf_legacy_decode_utf8(&ref, input, length, address, &count);
    else if (decoded && nonlossy)
        decoded = carbon_cf_legacy_nonlossy(bytes, length, target, &count);
    else if (decoded) {
        uint32 callback = 0;
        if (encoding == 0 || encoding == 0x500)
            decoded = cfp_get(US_TO_SYN68K(ref.toc) + (encoding == 0 ? 0x280 : 0x29c), &callback) && callback;
        for (uint32 i = 0; decoded && i < count; ++i) {
            uint32 letter = bytes[i];
            if (callback && letter >= 0x80)
                decoded = cfp_callback(callback, &letter, 1, &letter);
            const uint16 encoded = CW(letter);
            memcpy(target + 2 * i, &encoded, 2);
        }
    }
    if (!decoded) {
        if (allocated && !carbon_cf_legacy_deallocate(&ref, allocator, address))
            return 0;
        header[4] = prefer_ascii;
        call->words[0] = 0;
        return cfp_write(output, 0);
    }
    header[4] = ascii;
    header[5] = caller_buffer || allocated;
    return cfp_write(output, address) && cfp_write(output + 12, count);
}

#endif
