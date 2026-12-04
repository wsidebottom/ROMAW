/*+===================================================================
  File:      cf_string_create.c

  Summary:   CoreFoundation 1.4 string construction, mutation and finalization. Immutable construction and
             character encoding conversion use the saved decoder.

  Classes:   None.

  Functions: ROMlib_cfstring_append, ROMlib_cfstring_append_characters, ROMlib_cfstring_append_cstring,
             ROMlib_cfstring_append_pascal, ROMlib_cfstring_bytes, ROMlib_cfstring_characters,
             ROMlib_cfstring_characters_no_copy, ROMlib_cfstring_create_mutable, ROMlib_cfstring_cstring,
             ROMlib_cfstring_cstring_no_copy, ROMlib_cfstring_delete, ROMlib_cfstring_from_external,
             ROMlib_cfstring_insert, ROMlib_cfstring_mutable_copy, ROMlib_cfstring_mutable_external,
             ROMlib_cfstring_pascal, ROMlib_cfstring_pascal_no_copy, ROMlib_cfstring_replace,
             ROMlib_cfstring_replace_all, ROMlib_cfstring_resize, ROMlib_cfstring_set_external, ROMlib_cfstring_substring,
             ROMlib_cfstring_try_finalize

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* CoreFoundation 1.4 string construction and mutation entry bodies.
   Immutable construction and character encoding conversion use saved workers. */
#include "cf_batch.h"
#include <limits.h>

int ROMlib_cfstring_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object)
{
    if (!cfp_is_original_callback(reference, finalize, 0x1d2c, 0x35e30))
        return 0;
    uint32 flags;
    if (!cfp_get(object + 4, &flags))
        return -1;
    const uint32 kind = flags & 0x60;
    if (!(kind & 0x20))
        return 1;
    const int mutable = (flags & 1) != 0;
    uint32 contents, owner = 0;
    if (!cfp_get(object + 8, &contents))
        return -1;
    if (kind == 0x60 && (contents || mutable)) {
        const uint32 offset = mutable ? 24 : (flags & 5) == 4 ? 12 : 16;
        if (!cfp_get(object + offset, &owner))
            return -1;
    }
    if (contents) {
        uint32 allocator = owner;
        if (kind != 0x60 && !cfp_call("CFGetAllocator", &object, 1, &allocator))
            return -1;
        const uint32 args[] = {allocator, contents};
        if (!cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL))
            return -1;
    }
    return (!owner || cfp_call("CFRelease", &owner, 1, NULL)) ? 1 : -1;
}

static int string_length(uint32 string, uint32* length)
{
    if (!string || !cfp_call("CFStringGetLength", &string, 1, length))
        return 0;
    return (int32)*length >= 0 || cfp_failure("Native Carbon string length is invalid");
}

static int string_c_length(uint32 bytes, uint32* length)
{
    for (uint32 index = 0; index < INT32_MAX; ++index) {
        if (bytes > UINT32_MAX - index)
            break;
        const uint8* byte = ROMlib_carbon_guest_memory(bytes + index, 1, 0);
        if (!byte)
            return 0;
        if (!*byte) {
            *length = index;
            return 1;
        }
    }
    return cfp_failure("Native Carbon C string exceeds the guest address range");
}

static uint32 string_funnel(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 bytes, uint32 length,
                            uint32 encoding, uint32 external, uint32 reduce_unicode, uint32 has_pascal,
                            uint32 terminated, uint32 no_copy, uint32 deallocator)
{
    uint32 arguments[] = {allocator,      bytes,      length,     encoding, external,
                          reduce_unicode, has_pascal, terminated, no_copy,  deallocator},
           result = 0;
    if ((int32)length < 0)
        return 0;
    cfp_private(reference, 0x36eb8, arguments, NELEM(arguments), &result);
    return result;
}

uint32 ROMlib_cfstring_bytes(uint32 allocator, uint32 bytes, uint32 length, uint32 encoding, uint32 external)
{
    uint32 arguments[] = {allocator, bytes, length, encoding, external}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithBytes", 0x37928, arguments, 5, &reference, &result))
        result = string_funnel(&reference, allocator, bytes, length, encoding, external, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_cstring(uint32 allocator, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {allocator, bytes, encoding}, result = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCString", 0x37748, arguments, 3, &reference, &result) &&
        string_c_length(bytes, &length))
        result = string_funnel(&reference, allocator, bytes, length, encoding, 0, 0, 0, 1, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_cstring_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator)
{
    uint32 arguments[] = {allocator, bytes, encoding, deallocator}, result = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCStringNoCopy", 0x37814, arguments, 4, &reference, &result) &&
        string_c_length(bytes, &length))
        result = string_funnel(&reference, allocator, bytes, length, encoding, 0, 0, 0, 1, 1, deallocator);
    return result;
}

uint32 ROMlib_cfstring_pascal(uint32 allocator, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {allocator, bytes, encoding}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithPascalString", 0x376fc, arguments, 3, &reference, &result)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length) {
            result = string_funnel(&reference, allocator, bytes, *length + 1, encoding, 0, 0, 1, 0, 0, UINT32_MAX);
            /* Carbon's control title API passes an explicit TextEncoding
               variant. The installed Unicode TOC may lack its CF mapping. */
            if (!result && (encoding == 0x10000 || encoding == 0x20000)) {
                static const struct {
                    uint16_t value, base, accent;
                } roman[] = {

#include "disk-images/src/macroman.inc"
                };
                const uint8* text = ROMlib_carbon_guest_memory(bytes, *length + 1, 0);
                if (!text)
                    return 0;
                _Alignas(512) uint16_t characters[255];
                for (unsigned i = 0; i < text[0]; ++i) {
                    const unsigned byte = text[i + 1];
                    uint16_t character = byte < 128 ? byte : roman[byte - 128].value;
                    if (byte == 0xdb && encoding == 0x10000)
                        character = 0xa4;
                    characters[i] = CW(character);
                }
                result = ROMlib_cfstring_characters(allocator, US_TO_SYN68K(characters), text[0]);
            }
        }
    }
    return result;
}

uint32 ROMlib_cfstring_pascal_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator)
{
    uint32 arguments[] = {allocator, bytes, encoding, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithPascalStringNoCopy", 0x377c8, arguments, 4, &reference, &result)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length)
            result = string_funnel(&reference, allocator, bytes, *length + 1, encoding, 0, 0, 1, 0, 1, deallocator);
    }
    return result;
}

uint32 ROMlib_cfstring_characters(uint32 allocator, uint32 characters, uint32 length)
{
    uint32 arguments[] = {allocator, characters, length}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCharacters", 0x3789c, arguments, 3, &reference, &result) &&
        length <= INT32_MAX / 2)
        result = string_funnel(&reference, allocator, characters, length * 2, 0x100, 0, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_characters_no_copy(uint32 allocator, uint32 characters, uint32 length, uint32 deallocator)
{
    uint32 arguments[] = {allocator, characters, length, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateWithCharactersNoCopy", 0x378e4, arguments, 4, &reference, &result) &&
        length <= INT32_MAX / 2)
        result = string_funnel(&reference, allocator, characters, length * 2, 0x100, 0, 0, 0, 0, 1, deallocator);
    return result;
}

static uint32 string_mutable(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 capacity)
{
    /* The original mutable-info word reserves its upper seven bits for flags. */
    if ((int32)capacity < 0 || capacity > 0x01ffffff)
        return 0;
    if (!allocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
        return 0;
    uint32 create[] = {allocator, cfp_toc(reference, 0x990), 20, 0}, object = 0;
    if (!cfp_call("_CFRuntimeCreateInstance", create, 4, &object) || !object)
        return 0;
    if (!cfp_write(object + 4, (cfp_read(object + 4) & ~0x7fU) | 0x21) || !cfp_write(object + 8, 0) ||
        !cfp_write(object + 12, 0) || !cfp_write(object + 16, 0) ||
        !cfp_write(object + 20, capacity ? 0x80000000U | capacity : 32))
        return 0;
    return object;
}

uint32 ROMlib_cfstring_create_mutable(uint32 allocator, uint32 capacity)
{
    uint32 arguments[] = {allocator, capacity}, result = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateMutable", 0x38720, arguments, 2, &reference, &result))
        result = string_mutable(&reference, allocator, capacity);
    return result;
}

static int string_replace_with_string(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                       uint32 removed, uint32 source);

uint32 ROMlib_cfstring_mutable_copy(uint32 allocator, uint32 capacity, uint32 source)
{
    uint32 arguments[] = {allocator, capacity, source}, result = 0;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateMutableCopy", 0x387ec, arguments, 3, &reference, &result))
        return result;
    result = string_mutable(&reference, allocator, capacity);
    if (result && !string_replace_with_string(&reference, result, 0, 0, source)) {
        cfp_call("CFRelease", &result, 1, NULL);
        return 0;
    }
    return result;
}

static int string_set_external(uint32 object, uint32 characters, uint32 length, uint32 capacity)
{
    if ((int32)length < 0 || length > capacity || capacity > INT32_MAX / 2)
        return cfp_failure("Native Carbon external string length or capacity is invalid");
    if (!cfp_write(object + 8, characters))
        return 0;
    uint32 flags;
    if (!cfp_get(object + 4, &flags) || !cfp_write(object + ((flags & 0x60) ? 12 : 8), length) ||
        !cfp_write(object + 16, capacity * 2))
        return 0;
    return cfp_write(object + 20, cfp_read(object + 20) | 0x20000000U);
}

void ROMlib_cfstring_set_external(uint32 object, uint32 characters, uint32 length, uint32 capacity)
{
    uint32 arguments[] = {object, characters, length, capacity}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringSetExternalCharactersNoCopy", 0x3d110, arguments, 4, &reference, &ignored))
        string_set_external(object, characters, length, capacity);
}

uint32 ROMlib_cfstring_mutable_external(uint32 allocator, uint32 characters, uint32 length, uint32 capacity,
                                        uint32 deallocator)
{
    uint32 arguments[] = {allocator, characters, length, capacity, deallocator}, result = 0;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateMutableWithExternalCharactersNoCopy", 0x385d0, arguments, 5, &reference, &result))
        return result;
    if ((int32)length < 0 || length > capacity || capacity > INT32_MAX / 2)
        return 0;
    uint32 mode = !deallocator ? 0x20 : deallocator == cfp_toc(&reference, 0x316c) ? 0x40 : 0x60;
    if (!allocator && !cfp_call("CFAllocatorGetDefault", NULL, 0, &allocator))
        return 0;
    uint32 create[] = {allocator, cfp_toc(&reference, 0x990), 20, 0};
    if (!cfp_call("_CFRuntimeCreateInstance", create, 4, &result) || !result ||
        !cfp_write(result + 4, (cfp_read(result + 4) & ~0x7fU) | mode | 0x13) || !cfp_write(result + 8, 0) ||
        !cfp_write(result + 12, 0) || !cfp_write(result + 16, 0) || !cfp_write(result + 20, 32))
        return 0;
    if (mode == 0x60) {
        uint32 retained;
        if (!cfp_write(result + 24, 0) || !cfp_call("CFRetain", &deallocator, 1, &retained) || !retained) {
            cfp_call("CFRelease", &result, 1, NULL);
            return 0;
        }
        if (!cfp_write(result + 24, retained)) {
            cfp_call("CFRelease", &retained, 1, NULL);
            cfp_call("CFRelease", &result, 1, NULL);
            return 0;
        }
    }
    return string_set_external(result, characters, length, capacity) ? result : 0;
}

uint32 ROMlib_cfstring_from_external(uint32 allocator, uint32 data, uint32 encoding)
{
    uint32 arguments[] = {allocator, data, encoding}, result = 0, bytes, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringCreateFromExternalRepresentation", 0x3c61c, arguments, 3, &reference, &result) &&
        cfp_call("CFDataGetLength", &data, 1, &length) && cfp_call("CFDataGetBytePtr", &data, 1, &bytes))
        result = string_funnel(&reference, allocator, bytes, length, encoding, 1, 1, 0, 0, 0, UINT32_MAX);
    return result;
}

uint32 ROMlib_cfstring_substring(uint32 allocator, uint32 source, uint32 location, uint32 length)
{
    uint32 arguments[] = {allocator, source, location, length}, result = 0, source_length;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringCreateWithSubstring", 0x37ad0, arguments, 4, &reference, &result))
        return result;
    if (!string_length(source, &source_length) || (uint64)location + length > source_length || length > INT32_MAX / 2)
        return 0;
    if (!location && length == source_length) {
        uint32 copy[] = {allocator, source};
        cfp_call("CFStringCreateCopy", copy, 2, &result);
        return result;
    }
    _Alignas(512) uint16 local[256];
    uint32 buffer = US_TO_SYN68K(local), owner = allocator, ignored;
    if (length > NELEM(local)) {
        if (!owner && !cfp_call("CFAllocatorGetDefault", NULL, 0, &owner))
            return 0;
        uint32 allocate[] = {owner, length * 2, 0};
        if (!cfp_call("CFAllocatorAllocate", allocate, 3, &buffer) || !buffer)
            return 0;
    }
    uint32 extract[] = {source, location, length, buffer};
    if (!cfp_call("CFStringGetCharacters", extract, 4, &ignored))
        return 0;
    result = string_funnel(&reference, allocator, buffer, length * 2, 0x100, 0, 1, 0, 0, 0, UINT32_MAX);
    if (length > NELEM(local)) {
        uint32 release[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", release, 2, &ignored);
    }
    return result;
}

static int string_buffer_owner(uint32 object, uint32 flags, uint32* owner)
{
    return (flags & 0x60) == 0x60 ? cfp_get(object + 24, owner) : cfp_call("CFGetAllocator", &object, 1, owner);
}

int ROMlib_cfstring_resize(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                           uint32 removed, uint32 inserted, int force_unicode)
{
    uint32 flags, state, old_buffer, old_length = 0, capacity;
    if (!cfp_get(object + 4, &flags) || !cfp_get(object + 16, &capacity) || !cfp_get(object + 20, &state))
        return 0;
    const uint32 kind = flags & 0x60;
    if (!(flags & 1) || !kind)
        return cfp_failure("Native Carbon string resizing requires an external mutable layout");
    if (!cfp_get(object + 8, &old_buffer) || (old_buffer && !string_length(object, &old_length)))
        return 0;
    if (location > old_length || removed > old_length - location || capacity > INT32_MAX)
        return cfp_failure("Native Carbon string replacement range is invalid");

    const unsigned old_width = (flags & 0x10) ? 2 : 1;
    const unsigned width = force_unicode || old_width == 2 ? 2 : 1;
    const unsigned old_prefix = (flags & 4) != 0;
    const uint64 length = (uint64)old_length - removed + inserted;
    const unsigned prefix = width == 1 && length;
    const uint64 bytes = length * width + prefix * 2;
    if (bytes > INT32_MAX || (uint64)old_length * old_width + old_prefix > INT32_MAX)
        return cfp_failure("Native Carbon string resize extent is invalid");

    uint32 owner;
    if (!string_buffer_owner(object, flags, &owner))
        return 0;
    uint32 target_capacity = capacity;
    if ((bytes || capacity) && (bytes > capacity || (!(state & 0x20000000) && bytes < capacity / 2))) {
        const uint64 preferred = MAX((bytes * 3 + 1) / 2, state & 0x01ffffff);
        if (preferred > INT32_MAX - 7)
            return cfp_failure("Native Carbon string capacity exceeds the allocator limit");
        target_capacity = ((uint32)preferred + 7) & ~7u;
        if (kind == 0x60) {
            const uint32 args[] = {owner, target_capacity, 0};
            if (!cfp_call("CFAllocatorGetPreferredSizeForSize", args, NELEM(args), &target_capacity))
                return 0;
        }
        if (target_capacity < bytes || target_capacity > INT32_MAX)
            return cfp_failure("Native Carbon string allocator returned an invalid capacity");
    }

    const int move_buffer = target_capacity != capacity || old_width != width;
    const void* old_contents = NULL;
    if (old_length) {
        old_contents = ROMlib_carbon_guest_memory(old_buffer, old_length * old_width + old_prefix, 0);
        if (!old_contents)
            return 0;
    }
    uint32 buffer = old_buffer;
    if (move_buffer) {
        buffer = 0;
        if (target_capacity) {
            const uint32 args[] = {owner, target_capacity, 0};
            if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &buffer) || !buffer)
                return cfp_failure("Native Carbon string buffer allocation failed");
        }
    }

    Byte* output = bytes ? ROMlib_carbon_guest_memory(buffer, (size_t)bytes, 1) : NULL;
    if (bytes && !output)
        goto failed;

    if (old_length && (location || old_length != location + removed)) {
        const Byte* input = (const Byte*)old_contents + old_prefix;
        Byte* destination = output + prefix;
        const uint32 tail = old_length - location - removed;
        if (old_width == width) {
            if (move_buffer && location)
                memmove(destination, input, location * width);
            if (tail)
                memmove(destination + (location + inserted) * width,
                        input + (location + removed) * width, tail * width);
            if (!move_buffer && prefix != old_prefix && location)
                memmove(destination, input, location * width);
        }
        else if (!ROMlib_carbon_cf_decode_bytes(reference, input, destination, location) ||
                 !ROMlib_carbon_cf_decode_bytes(reference, input + location + removed,
                                               destination + (location + inserted) * 2, tail))
            goto failed;
    }
    if (prefix) {
        output[0] = length <= 255 ? (Byte)length : 0;
        output[length + 1] = 0;
    }

    /* A new allocation is owned by the string even when the input buffer
       was borrowed. Keep the borrowed buffer with its caller. */
    const uint32 storage = move_buffer && kind == 0x40 ? 0x20 : kind;
    if (!cfp_write(object + 4, (flags & ~0x7cu) | storage | (width == 2 ? 0x10 : prefix ? 0x0c : 0)) ||
        !cfp_write(object + 12, (uint32)length))
        goto failed;
    if (move_buffer) {
        if (!cfp_write(object + 8, buffer) || !cfp_write(object + 16, target_capacity) ||
            !cfp_write(object + 20, state & ~0x20000000u))
            return 0;
        if (old_buffer && kind != 0x40) {
            const uint32 args[] = {owner, old_buffer};
            return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
        }
    }
    return 1;

failed:
    if (move_buffer && buffer) {
        const uint32 args[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL);
    }
    return 0;
}

static uint32 string_staging_buffer(uint32 owner, uint32 count, Byte* local, uint32 local_size)
{
    if (count <= local_size)
        return US_TO_SYN68K(local);
    uint32 buffer;
    const uint32 args[] = {owner, count, 0};
    if (!cfp_call("CFAllocatorAllocate", args, NELEM(args), &buffer) || !buffer) {
        cfp_failure("Native Carbon string staging allocation failed");
        return 0;
    }
    return buffer;
}

static int string_write_replacement(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                     uint32 removed, uint32 inserted, uint32 buffer, unsigned width)
{
    if (!ROMlib_cfstring_resize(reference, object, location, removed, inserted, width == 2))
        return 0;
    if (!inserted)
        return 1;
    const uint32 flags = cfp_read(object + 4), contents = cfp_read(object + 8);
    const unsigned prefix = (flags & 4) != 0;
    return cfp_move(contents + prefix + location * width, buffer, inserted * width);
}

static int string_replace_with_string(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                                       uint32 removed, uint32 source)
{
    uint32 inserted, source_flags, flags;
    if (!string_length(source, &inserted) || !cfp_get(source + 4, &source_flags) || !cfp_get(object + 4, &flags))
        return 0;
    const unsigned width = ((flags | source_flags) & 0x10) ? 2 : 1;
    if (inserted > INT32_MAX / width)
        return cfp_failure("Native Carbon string replacement length overflow");
    if (!inserted)
        return ROMlib_cfstring_resize(reference, object, location, removed, 0, 0);

    /* Take a snapshot before reallocating or moving the destination. The
       replacement string can be the destination or share its external buffer. */
    _Alignas(512) Byte local[512];
    const uint32 size = inserted * width;
    const uint32 owner = cfp_toc(reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return 0;
    int copied;
    if (width == 2) {
        const uint32 args[] = {source, 0, inserted, buffer};
        copied = cfp_call("CFStringGetCharacters", args, NELEM(args), NULL);
    }
    else {
        const uint32 contents = (source_flags & 0x60) ? cfp_read(source + 8)
                                                      : source + ((source_flags & 5) == 4 ? 8 : 12);
        copied = contents && cfp_move(buffer, contents + ((source_flags & 4) != 0), inserted);
    }
    const int changed = copied && string_write_replacement(reference, object, location, removed, inserted, buffer, width);
    if (size > sizeof(local)) {
        const uint32 args[] = {owner, buffer};
        return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL) && changed;
    }
    return changed;
}

void ROMlib_cfstring_insert(uint32 object, uint32 index, uint32 source)
{
    uint32 arguments[] = {object, index, source}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringInsert", 0x3d148, arguments, 3, &reference, &ignored))
        string_replace_with_string(&reference, object, index, 0, source);
}

void ROMlib_cfstring_delete(uint32 object, uint32 location, uint32 length)
{
    uint32 arguments[] = {object, location, length}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringDelete", 0x3d190, arguments, 3, &reference, &ignored))
        ROMlib_cfstring_resize(&reference, object, location, length, 0, 0);
}

void ROMlib_cfstring_replace(uint32 object, uint32 location, uint32 length, uint32 source)
{
    uint32 arguments[] = {object, location, length, source}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringReplace", 0x3d1c8, arguments, 4, &reference, &ignored))
        string_replace_with_string(&reference, object, location, length, source);
}

void ROMlib_cfstring_replace_all(uint32 object, uint32 source)
{
    uint32 arguments[] = {object, source}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringReplaceAll", 0x3d1f8, arguments, 2, &reference, &ignored) &&
        string_length(object, &length))
        string_replace_with_string(&reference, object, 0, length, source);
}

void ROMlib_cfstring_append(uint32 object, uint32 source)
{
    uint32 arguments[] = {object, source}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppend", 0x3d2f8, arguments, 2, &reference, &ignored) &&
        string_length(object, &length))
        string_replace_with_string(&reference, object, length, 0, source);
}

void ROMlib_cfstring_append_characters(uint32 object, uint32 characters, uint32 count)
{
    uint32 arguments[] = {object, characters, count}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (!cfp_reference("CFStringAppendCharacters", 0x3d3f8, arguments, 3, &reference, &ignored) ||
        !string_length(object, &length))
        return;
    if (count > INT32_MAX / 2 || (uint64)length + count > INT32_MAX / 2) {
        cfp_failure("Native Carbon string append length overflow");
        return;
    }
    _Alignas(512) Byte local[512];
    const uint32 size = count * 2;
    const uint32 owner = cfp_toc(&reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return;
    if (cfp_move(buffer, characters, size))
        string_write_replacement(&reference, object, length, 0, count, buffer, 2);
    if (size > sizeof(local)) {
        const uint32 release[] = {owner, buffer};
        cfp_call("CFAllocatorDeallocate", release, NELEM(release), NULL);
    }
}

static int string_append_encoded(const ROMlib_carbon_reference* reference, uint32 object, uint32 bytes,
                                 uint32 length, uint32 encoding)
{
    uint32 location, flags;
    if (!string_length(object, &location) || !cfp_get(object + 4, &flags))
        return 0;
    if (!length)
        return 1;
    const int unicode = (flags & 0x10) != 0;
    uint32 internal = cfp_toc(reference, 0x3a70);
    if (encoding != 0x600 && internal == UINT32_MAX) {
        if (!cfp_private(reference, 0x357c4, NULL, 0, NULL))
            return 0;
        internal = cfp_toc(reference, 0x3a70);
    }
    const int input_unicode = encoding == 0x100 && encoding != internal;
    if (!input_unicode && encoding != 0x600 && encoding != internal) {
        /* The existing immutable constructor shares the reference decoder
           for multibyte input and owns its temporary conversion buffer. */
        const uint32 decoded = string_funnel(reference, 0, bytes, length, encoding, 0, !unicode, 0, 0, 0, UINT32_MAX);
        if (!decoded)
            return 0;
        const int appended = string_replace_with_string(reference, object, location, 0, decoded);
        return cfp_call("CFRelease", &decoded, 1, NULL) && appended;
    }

    const unsigned width = (input_unicode || unicode) ? 2 : 1;
    const uint32 count = input_unicode ? length / 2 : length;
    if (count > INT32_MAX / width)
        return cfp_failure("Native Carbon encoded append exceeds the string extent");
    _Alignas(512) Byte local[512];
    const uint32 size = count * width, owner = cfp_toc(reference, 0x3164);
    const uint32 buffer = string_staging_buffer(owner, size, local, sizeof(local));
    if (!buffer)
        return 0;
    int copied;
    if (!input_unicode && unicode) {
        const Byte* input = ROMlib_carbon_guest_memory(bytes, count, 0);
        Byte* output = ROMlib_carbon_guest_memory(buffer, size, 1);
        copied = input && output && ROMlib_carbon_cf_decode_bytes(reference, input, output, count);
    }
    else
        copied = cfp_move(buffer, bytes, size);
    const int appended = copied && string_write_replacement(reference, object, location, 0, count, buffer, width);
    if (size > sizeof(local)) {
        const uint32 args[] = {owner, buffer};
        return cfp_call("CFAllocatorDeallocate", args, NELEM(args), NULL) && appended;
    }
    return appended;
}

void ROMlib_cfstring_append_pascal(uint32 object, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {object, bytes, encoding}, ignored = 0;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppendPascalString", 0x3d824, arguments, 3, &reference, &ignored)) {
        const uint8* length = ROMlib_carbon_guest_memory(bytes, 1, 0);
        if (length)
            string_append_encoded(&reference, object, bytes + 1, *length, encoding);
    }
}

void ROMlib_cfstring_append_cstring(uint32 object, uint32 bytes, uint32 encoding)
{
    uint32 arguments[] = {object, bytes, encoding}, ignored = 0, length;
    ROMlib_carbon_reference reference;
    if (cfp_reference("CFStringAppendCString", 0x3d854, arguments, 3, &reference, &ignored) &&
        string_c_length(bytes, &length))
        string_append_encoded(&reference, object, bytes, length, encoding);
}
