/*+===================================================================
  File:      keychain_search.h

  Summary:   Enumerates native Keychain items by class and attributes.

  Classes:   None.

  Functions: Static KeychainLib search and item ownership adapters.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_SEARCH_H
#define ROMAW_CARBON_KEYCHAIN_SEARCH_H

enum {
    keychain_item_not_found = -25300,
    keychain_invalid_search = -25305,
    keychain_data_unavailable = -25316,
};

typedef struct keychain_search {
    struct keychain_search* next;
    keychain_store* store;
    uint64_t revision;
    uint32_t token;
    uint32_t count;
    uint32_t index;
    uint32_t records[];
} keychain_search;

static keychain_search* keychain_searches;
static uint32_t keychain_search_serial = 0xebffffff;

static keychain_search** keychain_search_slot(uint32_t token)
{
    keychain_search** slot = &keychain_searches;
    while (*slot && (*slot)->token != token)
        slot = &(*slot)->next;
    return slot;
}

static const Byte* keychain_record_attribute(const Byte* record, uint32_t tag, uint32_t* length)
{
    if (tag == TICK("clas") || tag == TICK("crtr")) {
        *length = 4;
        return record + (tag == TICK("crtr") ? 4 : 0);
    }
    const uint32_t count = font_read32(record + 12);
    const Byte* attribute = record + 16 + font_read32(record + 8);
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t size = font_read32(attribute + 4);
        if (font_read32(attribute) == tag) {
            *length = size;
            return attribute + 8;
        }
        attribute += 8 + size;
    }
    return NULL;
}

typedef struct {
    uint32_t tag;
    uint32_t size;
    const Byte* data;
} keychain_query_attribute;

static bool keychain_matches(const Byte* record, const keychain_query_attribute* query, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i) {
        uint32_t size;
        const Byte* value = keychain_record_attribute(record, query[i].tag, &size);
        if (!value || size != query[i].size || (size && memcmp(value, query[i].data, size)))
            return false;
    }
    return true;
}

static OSErr keychain_read_query(uint32_t address, keychain_query_attribute** query, uint32_t* count)
{
    if (!address)
        return noErr;
    const Byte* list = ROMlib_carbon_try_guest_memory(address, 8, 0);
    if (!list)
        return paramErr;
    *count = font_read32(list);
    if (!*count)
        return noErr;
    if (*count > keychain_max_size / sizeof **query)
        return paramErr;
    const uint32_t pointer = font_read32(list + 4);
    const Byte* descriptors = pointer ? ROMlib_carbon_try_guest_memory(pointer, (size_t)*count * 12, 0) : NULL;
    if (!descriptors)
        return paramErr;
    *query = malloc((size_t)*count * sizeof **query);
    if (!*query)
        return memFullErr;
    for (uint32_t i = 0; i < *count; ++i) {
        const Byte* descriptor = descriptors + (size_t)i * 12;
        const uint32_t size = font_read32(descriptor + 4);
        const uint32_t value = font_read32(descriptor + 8);
        const Byte* data = size && value ? ROMlib_carbon_try_guest_memory(value, size, 0) : NULL;
        if (size && !data)
            return paramErr;
        (*query)[i] = (keychain_query_attribute){font_read32(descriptor), size, data};
    }
    return noErr;
}

static OSErr keychain_materialize_item(keychain_store* store, const Byte* record, Byte* output)
{
    keychain_item* item = keychain_item_serial < 0xe9ffffff ? calloc(1, sizeof *item) : NULL;
    if (!item)
        return memFullErr;
    item->item_class = font_read32(record);
    item->creator = font_read32(record + 4);
    item->store_token = store->token;
    item->record_offset = record - store->payload;
    const uint32_t size = font_read32(record + 8);
    if (size) {
        item->data = malloc(size);
        if (!item->data) {
            keychain_free_item(item);
            return memFullErr;
        }
        memcpy(item->data, record + 16, size);
        item->size = size;
    }
    const uint32_t count = font_read32(record + 12);
    const Byte* field = record + 16 + size;
    keychain_attribute** tail = &item->attributes;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t length = font_read32(field + 4);
        keychain_attribute* attribute = malloc(sizeof *attribute + length);
        if (!attribute) {
            keychain_free_item(item);
            return memFullErr;
        }
        *attribute = (keychain_attribute){.tag = font_read32(field), .size = length};
        memcpy(attribute->value, field + 8, length);
        *tail = attribute;
        tail = &attribute->next;
        field += 8 + length;
    }
    item->token = ++keychain_item_serial;
    item->next = keychain_items;
    keychain_items = item;
    font_store32(output, item->token);
    return noErr;
}

static int carbon_KCFindFirstItem(ROMlib_carbon_ppc_frame* call)
{
    keychain_store* store = keychain_find_store(call->words[0]);
    if (!store)
        return keychain_saved(call, "KCFindFirstItem", keychain_invalid_store);
    if (!store->payload)
        return font_result(call, keychain_data_unavailable);
    Byte* search_ref = font_output(call->words[2], 4);
    Byte* item_ref = font_output(call->words[3], 4);
    if (!search_ref || !item_ref || search_ref == item_ref)
        return font_result(call, paramErr);
    if (keychain_search_serial == 0xecffffff || store->internal_owners == UINT32_MAX)
        return font_result(call, memFullErr);

    keychain_query_attribute* query = NULL;
    uint32_t query_count = 0;
    OSErr status = keychain_read_query(call->words[1], &query, &query_count);
    if (status) {
        free(query);
        return font_result(call, status);
    }
    const uint32_t items = font_read32(store->payload + 4);
    keychain_search* search = calloc(1, sizeof *search + (size_t)items * sizeof *search->records);
    if (!search) {
        free(query);
        return font_result(call, memFullErr);
    }
    const Byte* end = store->payload + store->payload_size;
    const Byte* record = store->payload + 8;
    for (uint32_t i = 0; i < items; ++i) {
        if (keychain_matches(record, query, query_count))
            search->records[search->count++] = record - store->payload;
        record = keychain_record_end(record, end);
    }
    free(query);

    status = search->count ? keychain_materialize_item(store, store->payload + search->records[0], item_ref) :
                            keychain_item_not_found;
    if (status) {
        free(search);
        return font_result(call, status);
    }
    search->token = ++keychain_search_serial;
    search->store = store;
    search->revision = store->revision;
    search->index = 1;
    search->next = keychain_searches;
    ++store->internal_owners;
    keychain_searches = search;
    font_store32(search_ref, search->token);
    return font_result(call, noErr);
}

static int carbon_KCFindNextItem(ROMlib_carbon_ppc_frame* call)
{
    keychain_search* search = *keychain_search_slot(call->words[0]);
    if (!search)
        return keychain_saved(call, "KCFindNextItem", keychain_invalid_search);
    const keychain_store* store = search->store;
    if (!store->payload || store->revision != search->revision)
        return font_result(call, keychain_invalid_search);
    if (search->index == search->count)
        return font_result(call, keychain_item_not_found);
    Byte* output = font_output(call->words[1], 4);
    if (!output)
        return font_result(call, paramErr);
    const OSErr status =
        keychain_materialize_item(search->store, store->payload + search->records[search->index], output);
    if (!status)
        ++search->index;
    return font_result(call, status);
}

static int carbon_KCReleaseSearch(ROMlib_carbon_ppc_frame* call)
{
    Byte* reference = font_output(call->words[0], 4);
    if (!reference)
        return font_result(call, paramErr);
    keychain_search** slot = keychain_search_slot(font_read32(reference));
    if (!*slot)
        return keychain_saved(call, "KCReleaseSearch", keychain_invalid_search);
    keychain_search* search = *slot;
    *slot = search->next;
    keychain_release_store(keychain_store_slot(search->store->token), true);
    free(search);
    font_store32(reference, 0);
    return font_result(call, noErr);
}

static int carbon_KCGetKeychain(ROMlib_carbon_ppc_frame* call)
{
    const keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, "KCGetKeychain", keychain_invalid_item);
    keychain_store* store = *keychain_store_slot(item->store_token);
    if (!store || item->invalidated)
        return font_result(call, keychain_invalid_item);
    return keychain_send_store_ref(call, store, call->words[1]);
}

#endif
