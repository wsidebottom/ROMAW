/*+===================================================================
  File:      keychain_item.h

  Summary:   Owns detached Keychain Manager password items.

  Classes:   None.

  Functions: Static KeychainLib item and attribute entry points.

  Origin:    KeychainCore.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_ITEM_H
#define ROMAW_CARBON_KEYCHAIN_ITEM_H

enum {
    keychain_buffer_too_small = -25301,
    keychain_no_attribute = -25303,
    keychain_invalid_item = -25304,
    keychain_no_class = -25306,
    keychain_read_only_attribute = -25309,
};

typedef struct keychain_attribute {
    struct keychain_attribute* next;
    uint32_t tag;
    uint32_t size;
    Byte value[];
} keychain_attribute;

typedef struct keychain_item {
    struct keychain_item* next;
    keychain_attribute* attributes;
    Byte* data;
    uint32_t token;
    uint32_t item_class;
    uint32_t store_token;
    uint32_t record_offset;
    bool invalidated;
    uint32_t creator;
    uint32_t size;
} keychain_item;

static keychain_item* keychain_items;
static uint32_t keychain_item_serial = 0xe8ffffff;

static int keychain_saved(ROMlib_carbon_ppc_frame* call, const char* name, int32_t status)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return font_result(call, status);
}

typedef struct keychain_subscription {
    struct keychain_subscription* next;
    uint32_t callback;
    uint32_t context;
    uint16_t mask;
} keychain_subscription;

static keychain_subscription* keychain_subscriptions;
static bool keychain_interaction_allowed = true;
static bool keychain_delivering_callback;

enum {
    keychain_duplicate_callback = -25297,
    keychain_invalid_callback = -25298,
    keychain_data_access_event = 10,
};

static keychain_subscription** keychain_subscription_slot(uint32_t callback)
{
    keychain_subscription** entry = &keychain_subscriptions;
    while (*entry && (*entry)->callback != callback)
        entry = &(*entry)->next;
    return entry;
}

static int carbon_KCSetInteractionAllowed(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", "KCSetInteractionAllowed", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    keychain_interaction_allowed = (uint8_t)call->words[0] != 0;
    return font_result(call, noErr);
}

static int carbon_KCIsInteractionAllowed(ROMlib_carbon_ppc_frame* call)
{
    return keychain_saved(call, "KCIsInteractionAllowed", keychain_interaction_allowed);
}

static int carbon_KCAddCallback(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("KeychainLib", "KCAddCallback", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    const uint32_t callback = call->words[0];
    if (!callback || !ROMlib_carbon_try_guest_memory(callback, 2, 0))
        return font_result(call, keychain_invalid_callback);
    if (*keychain_subscription_slot(callback))
        return font_result(call, keychain_duplicate_callback);
    keychain_subscription* entry = malloc(sizeof *entry);
    if (!entry)
        return font_result(call, memFullErr);
    *entry = (keychain_subscription){
        .next = keychain_subscriptions,
        .callback = callback,
        .context = call->words[2],
        .mask = (uint16_t)call->words[1],
    };
    keychain_subscriptions = entry;
    return font_result(call, noErr);
}

static int carbon_KCRemoveCallback(ROMlib_carbon_ppc_frame* call)
{
    keychain_subscription** slot = keychain_subscription_slot(call->words[0]);
    if (!*slot)
        return keychain_saved(call, "KCRemoveCallback", keychain_invalid_callback);
    keychain_subscription* entry = *slot;
    *slot = entry->next;
    free(entry);
    return font_result(call, noErr);
}

static void keychain_notify(ROMlib_carbon_ppc_frame* caller, unsigned event, uint32_t item, uint32_t keychain)
{
    if (keychain_delivering_callback || !keychain_subscriptions)
        return;
    size_t count = 0;
    for (const keychain_subscription* entry = keychain_subscriptions; entry; entry = entry->next)
        if (entry->mask & (UINT16_C(1) << event))
            ++count;
    if (!count || count > SIZE_MAX / sizeof(uint32_t))
        return;
    uint32_t* callbacks = malloc(count * sizeof *callbacks);
    Byte* info = (Byte*)NewPtrClear(36);
    if (!callbacks || !info) {
        free(callbacks);
        if (info)
            DisposPtr((Ptr)info);
        return;
    }
    size_t index = 0;
    for (const keychain_subscription* entry = keychain_subscriptions; entry; entry = entry->next)
        if (entry->mask & (UINT16_C(1) << event))
            callbacks[index++] = entry->callback;

    ProcessSerialNumber process = {0};
    C_GetCurrentProcess(&process);
    keychain_delivering_callback = true;
    for (index = 0; index < count; ++index) {
        const keychain_subscription* entry = *keychain_subscription_slot(callbacks[index]);
        if (!entry || !(entry->mask & (UINT16_C(1) << event)))
            continue;
        memset(info, 0, 36);
        font_store32(info, 1);
        font_store32(info + 4, item);
        memcpy(info + 8, &process, sizeof process);
        font_store32(info + 32, keychain);
        ROMlib_carbon_ppc_frame callback = *caller;
        callback.words[0] = event;
        callback.words[1] = US_TO_SYN68K(info);
        callback.words[2] = entry->context;
        callback.words[3] = entry->callback;
        if (!carbon_InvokeKCCallbackUPP(&callback))
            break;
    }
    keychain_delivering_callback = false;
    DisposPtr((Ptr)info);
    free(callbacks);
}

static keychain_item** keychain_item_slot(uint32_t token)
{
    keychain_item** slot = &keychain_items;
    while (*slot && (*slot)->token != token)
        slot = &(*slot)->next;
    return slot;
}

static void keychain_wipe(void* memory, size_t size)
{
    volatile Byte* bytes = memory;
    while (size--)
        *bytes++ = 0;
}

static void keychain_free_attribute(keychain_attribute* attribute)
{
    keychain_wipe(attribute->value, attribute->size);
    free(attribute);
}

static void keychain_clear_item(keychain_item* item)
{
    while (item->attributes) {
        keychain_attribute* attribute = item->attributes;
        item->attributes = attribute->next;
        keychain_free_attribute(attribute);
    }
    keychain_wipe(item->data, item->size);
    free(item->data);
    item->data = NULL;
    item->size = 0;
}

static void keychain_free_item(keychain_item* item)
{
    keychain_clear_item(item);
    free(item);
}

static OSErr keychain_set_data(keychain_item* item, uint32_t address, uint32_t size)
{
    const Byte* source = size && address ? ROMlib_carbon_try_guest_memory(address, size, 0) : NULL;
    if (size && !source)
        return paramErr;
    Byte* copy = size ? malloc(size) : NULL;
    if (size && !copy)
        return memFullErr;
    if (size)
        memcpy(copy, source, size);
    keychain_wipe(item->data, item->size);
    free(item->data);
    item->data = copy;
    item->size = size;
    return noErr;
}

static bool keychain_has_native_default(void);

static int carbon_KCNewItem(ROMlib_carbon_ppc_frame* call)
{
    Byte* output = font_output(call->words[4], 4);
    if (!output)
        return font_result(call, paramErr);
    /* Keep persistent items with the classic provider while native storage
       support is being implemented. */
    ROMlib_carbon_reference original;
    if (!keychain_has_native_default() && ROMlib_carbon_load_reference("KeychainLib", "KCNewItem", &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    const uint32_t item_class = call->words[0];
    if (item_class != TICK("genp") && item_class != TICK("inet") && item_class != TICK("ashp"))
        return font_result(call, keychain_no_class);
    keychain_item* item = keychain_item_serial < 0xe9ffffff ? calloc(1, sizeof *item) : NULL;
    if (!item)
        return font_result(call, memFullErr);
    const OSErr status = keychain_set_data(item, call->words[3], call->words[2]);
    if (status) {
        free(item);
        return font_result(call, status);
    }
    item->token = ++keychain_item_serial;
    item->item_class = item_class;
    item->creator = call->words[1];
    item->next = keychain_items;
    keychain_items = item;
    font_store32(output, item->token);
    return font_result(call, noErr);
}

static int carbon_KCReleaseItem(ROMlib_carbon_ppc_frame* call)
{
    Byte* address = font_output(call->words[0], 4);
    if (!address)
        return font_result(call, paramErr);
    keychain_item** slot = keychain_item_slot(font_read32(address));
    if (!*slot)
        return keychain_saved(call, "KCReleaseItem", keychain_invalid_item);
    keychain_item* item = *slot;
    *slot = item->next;
    font_store32(address, 0);
    keychain_free_item(item);
    return font_result(call, noErr);
}

static int carbon_KCSetData(ROMlib_carbon_ppc_frame* call)
{
    keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, "KCSetData", keychain_invalid_item);
    if (item->invalidated)
        return font_result(call, keychain_invalid_item);
    return font_result(call, keychain_set_data(item, call->words[2], call->words[1]));
}

static OSErr keychain_copy_value(const Byte* value, uint32_t size, uint32_t capacity, uint32_t address, uint32_t actual)
{
    Byte* length = actual ? font_output(actual, 4) : NULL;
    if (actual && !length)
        return paramErr;
    if (address && size > capacity) {
        if (length)
            font_store32(length, size);
        return keychain_buffer_too_small;
    }
    Byte* output = address && size ? font_output(address, size) : NULL;
    if (address && size && !output)
        return paramErr;
    if (!address && !length)
        return paramErr;
    if (output)
        memcpy(output, value, size);
    if (length)
        font_store32(length, size);
    return noErr;
}

static OSErr keychain_authorize_data(uint32_t token);

static int carbon_KCGetData(ROMlib_carbon_ppc_frame* call)
{
    const keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, "KCGetData", keychain_invalid_item);
    if (item->invalidated)
        return font_result(call, keychain_invalid_item);
    if (item->store_token && item->size && call->words[2] && call->words[1] >= item->size) {
        const uint32_t store_token = item->store_token;
        const OSErr allowed = keychain_authorize_data(store_token);
        if (allowed)
            return font_result(call, allowed);
        item = *keychain_item_slot(call->words[0]);
        if (!item || item->invalidated || item->store_token != store_token)
            return font_result(call, keychain_invalid_item);
    }
    const OSErr status = keychain_copy_value(item->data, item->size, call->words[1], call->words[2], call->words[3]);
    if (!status && call->words[2] && item->size)
        keychain_notify(call, keychain_data_access_event, item->token, item->store_token);
    return font_result(call, status);
}

static keychain_attribute** keychain_attribute_slot(keychain_item* item, uint32_t tag)
{
    keychain_attribute** slot = &item->attributes;
    while (*slot && (*slot)->tag != tag)
        slot = &(*slot)->next;
    return slot;
}

static int carbon_KCSetAttribute(ROMlib_carbon_ppc_frame* call)
{
    keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, "KCSetAttribute", keychain_invalid_item);
    if (item->invalidated)
        return font_result(call, keychain_invalid_item);
    const Byte* descriptor = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 12, 0) : NULL;
    if (!descriptor)
        return font_result(call, paramErr);
    const uint32_t tag = font_read32(descriptor);
    const uint32_t size = font_read32(descriptor + 4);
    const uint32_t address = font_read32(descriptor + 8);
    if (tag == TICK("clas"))
        return font_result(call, keychain_read_only_attribute);
    const Byte* value = size && address ? ROMlib_carbon_try_guest_memory(address, size, 0) : NULL;
    if (!tag || (size && !value) || (tag == TICK("crtr") && size != 4))
        return font_result(call, paramErr);
    if (tag == TICK("crtr")) {
        item->creator = font_read32(value);
        return font_result(call, noErr);
    }
    if ((uint64_t)sizeof(keychain_attribute) + size > SIZE_MAX)
        return font_result(call, memFullErr);
    keychain_attribute* replacement = malloc(sizeof *replacement + (size_t)size);
    if (!replacement)
        return font_result(call, memFullErr);
    replacement->tag = tag;
    replacement->size = size;
    if (size)
        memcpy(replacement->value, value, size);
    keychain_attribute** slot = keychain_attribute_slot(item, tag);
    keychain_attribute* previous = *slot;
    replacement->next = previous ? previous->next : NULL;
    *slot = replacement;
    if (previous)
        keychain_free_attribute(previous);
    return font_result(call, noErr);
}

static int carbon_KCGetAttribute(ROMlib_carbon_ppc_frame* call)
{
    keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, "KCGetAttribute", keychain_invalid_item);
    if (item->invalidated)
        return font_result(call, keychain_invalid_item);
    const Byte* descriptor = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 12, 0) : NULL;
    if (!descriptor)
        return font_result(call, paramErr);
    const uint32_t tag = font_read32(descriptor);
    const uint32_t capacity = font_read32(descriptor + 4);
    const uint32_t address = font_read32(descriptor + 8);
    Byte encoded[4];
    if (tag == TICK("clas") || tag == TICK("crtr")) {
        font_store32(encoded, tag == TICK("clas") ? item->item_class : item->creator);
        return font_result(call, keychain_copy_value(encoded, sizeof encoded, capacity, address, call->words[2]));
    }
    const keychain_attribute* attribute = *keychain_attribute_slot(item, tag);
    if (!attribute)
        return font_result(call, keychain_no_attribute);
    return font_result(call, keychain_copy_value(attribute->value, attribute->size, capacity, address, call->words[2]));
}

#endif
