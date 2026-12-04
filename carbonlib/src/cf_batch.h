/*+===================================================================
  File:      cf_batch.h

  Summary:   Shared support for the collection/value API cohort. ifndef ROMAW_CARBON_CF_BATCH_H

  Classes:   None.

  Functions: Interface declarations and inline definitions; see the declarations below.

  Origin:    Existing repository source in packages/carbonlib/src; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Shared support for the collection/value API cohort. */
#ifndef ROMAW_CARBON_CF_BATCH_H
#define ROMAW_CARBON_CF_BATCH_H

#include "internal.h"
#include "collection_manager.h"

/* Native buffers consumed through guest pointers must fit a single 128-KiB
   host-alias slot. Align fixed small buffers to a power of two covering their
   byte extent; use checked guest allocations for larger/dynamic scratch data. */

int cfp_is_reference_14(const ROMlib_carbon_reference* reference, uint32 offset);
int ROMlib_cfc_try_runtime_allocation(const ROMlib_carbon_reference* reference, const uint32* args,
                                     unsigned count, uint32* result);
int ROMlib_cfarray_try_call(const ROMlib_carbon_reference* reference, const uint32* args, unsigned count, uint32* result);
int cfp_reference(const char* name, uint32 offset, const uint32* arguments, unsigned count,
                  ROMlib_carbon_reference* reference, uint32* result);
int ROMlib_carbon_cf_try_inline_retain(const ROMlib_carbon_reference* reference, uint32 address);
int ROMlib_carbon_cf_try_release(const ROMlib_carbon_reference* reference, uint32 address);
int ROMlib_carbon_cf_try_system_allocation(const ROMlib_carbon_reference* reference, const uint32* args,
                                           unsigned count, uint32* result);
int ROMlib_carbon_cf_try_get_allocator(const ROMlib_carbon_reference* reference, uint32 address, uint32* result);
int cfp_call(const char* name, const uint32* arguments, unsigned count, uint32* result);
int cfp_is_original_callback(const ROMlib_carbon_reference* reference, uint32 procedure, uint32 descriptor,
                             uint32 worker);
int ROMlib_cfc_hash_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object);
int ROMlib_carbon_cf_encoding_accepts_ascii(uint32 encoding);
int ROMlib_carbon_cf_decode_bytes(const ROMlib_carbon_reference* reference, const Byte* input, Byte* output, uint32 count);
int ROMlib_cfstring_resize(const ROMlib_carbon_reference* reference, uint32 object, uint32 location,
                           uint32 removed, uint32 inserted, int force_unicode);
int ROMlib_cfstring_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object);
int ROMlib_cfdata_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object);
int cfp_private(const ROMlib_carbon_reference* reference, uint32 offset, const uint32* arguments, unsigned count,
                uint32* result);
int cfp_native_frame(ROMlib_carbon_frame_entry entry, const uint32_t* args, unsigned count, uint32_t* result);
int cfp_import(const ROMlib_carbon_reference* ref, uint32 offset, const char* library,
               const char* name, const uint32* arguments, unsigned count, uint32* result);
int cfp_encode_pascal(const ROMlib_carbon_reference* ref, uint32_t string, Byte text[256], uint32_t* encoding);
int ROMlib_carbon_cf_try_string_read(const ROMlib_carbon_reference* reference, const uint32* args,
                                    unsigned count, uint32* result);
int ROMlib_cfarray_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 array);
int ROMlib_cfc_set_lookup(uint32 set, uint32 key, uint32* found);
int ROMlib_cfc_try_dictionary_call(const ROMlib_carbon_reference* reference, const uint32* args, unsigned count,
                            uint32* result);

uint32 ROMlib_cfc_storage_create(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 size);
int ROMlib_cfc_storage_insert(uint32 object, uint32 location, uint32 length);
int ROMlib_cfc_storage_delete(uint32 object, uint32 location, uint32 length);
uint32 ROMlib_cfc_storage_index(uint32 object, uint32 index, uint32 output, uint32* native_range);
int ROMlib_cfc_storage_try_finalize(const ROMlib_carbon_reference* reference, uint32 finalize, uint32 object);
int ROMlib_cfc_storage_transfer(uint32 object, uint32 location, uint32 length, uint32 buffer, int replace);
int cfp_collection(const ROMlib_carbon_reference* reference, uint32 offset,
                   enum carbon_collection_operation operation, const uint32* arguments, unsigned count,
                   uint32* result);
int cfp_get_port(const ROMlib_carbon_reference* reference, uint32 output);
int cfp_set_port(const ROMlib_carbon_reference* reference, uint32 address);
uint32 cfp_read(uint32 address);
void* cfp_handle_data(uint32 handle, uint32* extent, int write_access);
int cfp_get(uint32 address, uint32* value);
int cfp_write(uint32 address, uint32 value);
uint32 cfp_toc(const ROMlib_carbon_reference* reference, unsigned offset);
int cfp_move(uint32 destination, uint32 source, uint32 length);
int cfp_clear(uint32 destination, uint32 length);
int cfp_failure(const char* message);
int cfp_callback(uint32 procedure, const uint32* arguments, unsigned count, uint32* result);

uint32 ROMlib_cfdata_type_id(void);
uint32 ROMlib_cfdata_create(uint32 allocator, uint32 bytes, uint32 length);
uint32 ROMlib_cfdata_create_no_copy(uint32 allocator, uint32 bytes, uint32 length, uint32 deallocator);
uint32 ROMlib_cfdata_create_copy(uint32 allocator, uint32 data);
uint32 ROMlib_cfdata_create_mutable(uint32 allocator, uint32 capacity);
uint32 ROMlib_cfdata_create_mutable_copy(uint32 allocator, uint32 capacity, uint32 data);
void ROMlib_cfdata_replace(uint32 data, uint32 location, uint32 length, uint32 bytes, uint32 count);
void ROMlib_cfdata_set_length(uint32 data, uint32 length);
void ROMlib_cfdata_increase_length(uint32 data, uint32 extra);
void ROMlib_cfdata_append(uint32 data, uint32 bytes, uint32 count);
void ROMlib_cfdata_delete(uint32 data, uint32 location, uint32 length);

uint32 ROMlib_cfvalue_boolean_type(void);
uint32 ROMlib_cfvalue_boolean(uint32 object);
uint32 ROMlib_cfvalue_date_type(void);
uint32 ROMlib_cfvalue_string_type(void);
uint32 ROMlib_cfvalue_charset_type(void);
uint32 ROMlib_cfvalue_set_type(void);
uint32 ROMlib_cfvalue_number_type_id(void);
uint32 ROMlib_cfvalue_number_type(uint32 object);
uint32 ROMlib_cfvalue_number_size(uint32 object);
uint32 ROMlib_cfvalue_number_float(uint32 object);
uint32 ROMlib_cfvalue_equal(uint32 first, uint32 second);
uint32 ROMlib_cfvalue_hash(uint32 object);
uint32 ROMlib_cfvalue_description(uint32 object);
uint32 ROMlib_cfset_count(uint32 set);
uint32 ROMlib_cfset_count_value(uint32 set, uint32 value);
uint32 ROMlib_cfset_contains(uint32 set, uint32 value);
uint32 ROMlib_cfset_value(uint32 set, uint32 value);
void ROMlib_cfset_values(uint32 set, uint32 output);

uint32 ROMlib_cfarray_create_mutable(uint32 allocator, uint32 capacity, uint32 callbacks);
uint32 ROMlib_cfarray_create_copy(uint32 allocator, uint32 source);
uint32 ROMlib_cfarray_create_mutable_copy(uint32 allocator, uint32 capacity, uint32 source);
uint32 ROMlib_cfarray_count_value(uint32 array, uint32 location, uint32 length, uint32 value);
uint32 ROMlib_cfarray_contains(uint32 array, uint32 location, uint32 length, uint32 value);
uint32 ROMlib_cfarray_first(uint32 array, uint32 location, uint32 length, uint32 value);
uint32 ROMlib_cfarray_last(uint32 array, uint32 location, uint32 length, uint32 value);
void ROMlib_cfarray_replace(uint32 array, uint32 location, uint32 length, uint32 values, uint32 count);
void ROMlib_cfarray_append(uint32 array, uint32 value);
void ROMlib_cfarray_insert(uint32 array, uint32 index, uint32 value);
void ROMlib_cfarray_set(uint32 array, uint32 index, uint32 value);
void ROMlib_cfarray_exchange(uint32 array, uint32 first, uint32 second);
void ROMlib_cfarray_remove(uint32 array, uint32 index);
void ROMlib_cfarray_remove_all(uint32 array);
void ROMlib_cfarray_append_array(uint32 array, uint32 source, uint32 location, uint32 length);
void ROMlib_cfarray_sort(uint32 array, uint32 location, uint32 length, uint32 comparator, uint32 context);

uint32 ROMlib_cfcharset_predefined(uint32 kind);
uint32 ROMlib_cfcharset_range(uint32 allocator, uint32 location, uint32 length);
uint32 ROMlib_cfcharset_create_mutable(uint32 allocator);
uint32 ROMlib_cfcharset_bitmap(uint32 allocator, uint32 data);
uint32 ROMlib_cfcharset_mutable_copy(uint32 allocator, uint32 source);
uint32 ROMlib_cfcharset_member(uint32 object, uint32 character);
uint32 ROMlib_cfcharset_create_bitmap(uint32 allocator, uint32 object);
void ROMlib_cfcharset_add_range(uint32 object, uint32 location, uint32 length);
void ROMlib_cfcharset_remove_range(uint32 object, uint32 location, uint32 length);
void ROMlib_cfcharset_add_string(uint32 object, uint32 string);
void ROMlib_cfcharset_remove_string(uint32 object, uint32 string);
uint32 ROMlib_cfcharset_string(uint32 allocator, uint32 string);
void ROMlib_cfcharset_union(uint32 object, uint32 other);
void ROMlib_cfcharset_intersect(uint32 object, uint32 other);
void ROMlib_cfcharset_invert(uint32 object);
uint32 ROMlib_cfnumber_create(uint32 allocator, uint32 type, uint32 value);
uint32 ROMlib_cfnumber_value(uint32 object, uint32 type, uint32 destination);
uint32 ROMlib_cfnumber_compare(uint32 first, uint32 second, uint32 context);
uint32 ROMlib_cfstring_funnel(const ROMlib_carbon_reference* reference, uint32 allocator, uint32 bytes, uint32 length,
                             uint32 encoding, uint32 external, uint32 reduce_unicode, uint32 has_pascal,
                             uint32 terminated, uint32 no_copy, uint32 deallocator);
int ROMlib_cfstring_try_create(const ROMlib_carbon_reference* reference, const uint32* args, unsigned count,
                                uint32* result);
uint32 ROMlib_cfstring_bytes(uint32 allocator, uint32 bytes, uint32 length, uint32 encoding, uint32 external);
uint32 ROMlib_cfstring_cstring(uint32 allocator, uint32 bytes, uint32 encoding);
uint32 ROMlib_cfstring_cstring_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator);
uint32 ROMlib_cfstring_pascal(uint32 allocator, uint32 bytes, uint32 encoding);
uint32 ROMlib_cfstring_pascal_no_copy(uint32 allocator, uint32 bytes, uint32 encoding, uint32 deallocator);
uint32 ROMlib_cfstring_characters(uint32 allocator, uint32 characters, uint32 length);
uint32 ROMlib_cfstring_characters_no_copy(uint32 allocator, uint32 characters, uint32 length, uint32 deallocator);
uint32 ROMlib_cfstring_create_mutable(uint32 allocator, uint32 capacity);
uint32 ROMlib_cfstring_mutable_copy(uint32 allocator, uint32 capacity, uint32 source);
void ROMlib_cfstring_set_external(uint32 object, uint32 characters, uint32 length, uint32 capacity);
uint32 ROMlib_cfstring_mutable_external(uint32 allocator, uint32 characters, uint32 length, uint32 capacity,
                                        uint32 deallocator);
uint32 ROMlib_cfstring_from_external(uint32 allocator, uint32 data, uint32 encoding);
uint32 ROMlib_cfstring_substring(uint32 allocator, uint32 source, uint32 location, uint32 length);
void ROMlib_cfstring_insert(uint32 object, uint32 index, uint32 source);
void ROMlib_cfstring_delete(uint32 object, uint32 location, uint32 length);
void ROMlib_cfstring_replace(uint32 object, uint32 location, uint32 length, uint32 source);
void ROMlib_cfstring_replace_all(uint32 object, uint32 source);
void ROMlib_cfstring_append(uint32 object, uint32 source);
void ROMlib_cfstring_append_characters(uint32 object, uint32 characters, uint32 count);
void ROMlib_cfstring_append_pascal(uint32 object, uint32 bytes, uint32 encoding);
void ROMlib_cfstring_append_cstring(uint32 object, uint32 bytes, uint32 encoding);

void ROMlib_cfstring_pad(uint32 object, uint32 padding, uint32 target, uint32 pad_index);

void ROMlib_cfstring_trim(uint32 object, uint32 pattern);

void ROMlib_cfstring_trim_whitespace(uint32 object);

void ROMlib_cfstring_lowercase(uint32 object, uint32 locale);

void ROMlib_cfstring_uppercase(uint32 object, uint32 locale);

void ROMlib_cfstring_capitalize(uint32 object, uint32 locale);

uint32 ROMlib_cfstring_system_encoding(void);

uint32 ROMlib_cfstring_encoding_list(void);

uint32 ROMlib_cfstring_encoding_name(uint32 encoding);

uint32 ROMlib_cfstring_encoding_iana(uint32 encoding);

uint32 ROMlib_cfstring_iana_encoding(uint32 name);

uint32 ROMlib_cfstring_smallest_encoding(uint32 object);

uint32 ROMlib_cfstring_external_representation(uint32 allocator, uint32 object, uint32 encoding, uint32 loss);

uint32 ROMlib_cfstring_find_options(uint32 string, uint32 pattern, uint32 location, uint32 length, uint32 options,
                                    uint32 output);

void ROMlib_cfstring_line_bounds(uint32 object, uint32 location, uint32 length, uint32 start_output, uint32 end_output,
                                 uint32 contents_output);

uint32 ROMlib_cfstring_find_results(uint32 allocator, uint32 string, uint32 pattern, uint32 location, uint32 length,
                                    uint32 options);

uint32 ROMlib_cfstring_separate(uint32 allocator, uint32 string, uint32 separator);

uint32 ROMlib_cfstring_combine(uint32 allocator, uint32 strings, uint32 separator);

#endif
