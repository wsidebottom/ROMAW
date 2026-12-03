/*+===================================================================
  File:      keychain_password.h

  Summary:   Implements Keychain password file operations.

  Classes:   None.

  Functions: Static KeychainLib password and copy adapters.

  Origin:    KeychainCore.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_PASSWORD_H
#define ROMAW_CARBON_KEYCHAIN_PASSWORD_H

#include "rsys/romaw.h"

static keychain_attribute* keychain_copy_attribute(uint32_t tag, const Byte* data, uint32_t size)
{
    if ((uint64_t)sizeof(keychain_attribute) + size > SIZE_MAX)
        return NULL;
    keychain_attribute* field = malloc(sizeof *field + size);
    if (!field)
        return NULL;
    *field = (keychain_attribute){.tag = tag, .size = size};
    if (size)
        memcpy(field->value, data, size);
    return field;
}

static int keychain_save_new_item(ROMlib_carbon_ppc_frame* call, keychain_store* store, keychain_item* item,
                                  Byte* output, OSErr status)
{
    if (!status && output && keychain_item_serial == 0xe9ffffff)
        status = memFullErr;
    if (!status)
        status = keychain_write_item(store, item, keychain_add);
    if (status || !output) {
        keychain_free_item(item);
        if (!status)
            keychain_notify(call, 3, 0, store->token);
    }
    else {
        item->token = ++keychain_item_serial;
        item->next = keychain_items;
        keychain_items = item;
        font_store32(output, item->token);
        keychain_notify(call, 3, item->token, store->token);
    }
    return font_result(call, status);
}

static int carbon_KCCopyItem(ROMlib_carbon_ppc_frame* call)
{
    const keychain_item* source = *keychain_item_slot(call->words[0]);
    if (!source)
        return keychain_saved(call, "KCCopyItem", keychain_invalid_item);
    if (source->invalidated)
        return font_result(call, keychain_invalid_item);
    keychain_store* target = keychain_find_store(call->words[1]);
    if (!target)
        return font_result(call, keychain_invalid_store);
    if (!target->payload)
        return font_result(call, keychain_data_unavailable);
    Byte* output = call->words[2] ? font_output(call->words[2], 4) : NULL;
    if (call->words[2] && !output)
        return font_result(call, paramErr);
    keychain_item* item = calloc(1, sizeof *item);
    if (!item)
        return font_result(call, memFullErr);
    item->item_class = source->item_class;
    item->creator = source->creator;
    OSErr status = noErr;
    if (source->size) {
        item->data = malloc(source->size);
        if (!item->data)
            status = memFullErr;
        else {
            memcpy(item->data, source->data, source->size);
            item->size = source->size;
        }
    }
    keychain_attribute** tail = &item->attributes;
    for (const keychain_attribute* field = source->attributes; !status && field; field = field->next) {
        *tail = keychain_copy_attribute(field->tag, field->value, field->size);
        if (!*tail)
            status = memFullErr;
        else
            tail = &(*tail)->next;
    }
    return keychain_save_new_item(call, target, item, output, status);
}

static OSErr keychain_password_field(uint32_t address, bool pascal_string, keychain_query_attribute* field)
{
    const Byte* data = address ? ROMlib_carbon_try_guest_memory(address, 1, 0) : NULL;
    if (!data)
        return paramErr;
    if (pascal_string) {
        field->size = data[0];
        data = ROMlib_carbon_try_guest_memory(address, field->size + 1, 0);
        if (data)
            field->data = data + 1;
        return data ? noErr : paramErr;
    }
    for (uint32_t i = 0; i <= UINT16_MAX; ++i) {
        data = ROMlib_carbon_try_guest_memory(address, i + 1, 0);
        if (!data)
            return paramErr;
        if (!data[i]) {
            field->size = i;
            field->data = data;
            return noErr;
        }
    }
    return paramErr;
}

static int keychain_save_password(ROMlib_carbon_ppc_frame* call, uint32_t item_class,
                                  const keychain_query_attribute* fields, size_t count, uint32_t length,
                                  uint32_t data, uint32_t reference)
{
    keychain_store* store = keychain_default_store;
    if (!store->payload)
        return font_result(call, keychain_data_unavailable);
    Byte* output = reference ? font_output(reference, 4) : NULL;
    if (reference && !output)
        return font_result(call, paramErr);
    keychain_item* item = calloc(1, sizeof *item);
    if (!item)
        return font_result(call, memFullErr);
    item->item_class = item_class;
    item->creator = ROMlib_creator;
    OSErr status = keychain_set_data(item, data, length);
    keychain_attribute** tail = &item->attributes;
    for (size_t i = 0; !status && i < count; ++i) {
        *tail = keychain_copy_attribute(fields[i].tag, fields[i].data, fields[i].size);
        if (!*tail)
            status = memFullErr;
        else
            tail = &(*tail)->next;
    }
    return keychain_save_new_item(call, store, item, output, status);
}

static int keychain_find_password(ROMlib_carbon_ppc_frame* call, const char* name, uint32_t item_class,
                                  const keychain_query_attribute* fields, size_t count, uint32_t capacity,
                                  uint32_t address, uint32_t actual, uint32_t reference)
{
    Byte* output = reference ? font_output(reference, 4) : NULL;
    if (reference && !output)
        return font_result(call, paramErr);
    if (!output && !address && !actual)
        return font_result(call, paramErr);
    for (keychain_store* store = keychain_stores; store; store = store->next) {
        if (!store->payload)
            continue;
        const Byte* end = store->payload + store->payload_size;
        for (const Byte* record = store->payload + 8; record < end; record = keychain_record_end(record, end)) {
            if (font_read32(record) != item_class || !keychain_matches(record, fields, count))
                continue;
            OSErr status = noErr;
            const uint32_t length = font_read32(record + 8);
            if (address && length && capacity >= length) {
                const uint32_t token = store->token;
                const uint32_t offset = record - store->payload;
                const uint64_t revision = store->revision;
                status = keychain_authorize_data(token);
                if (status)
                    return font_result(call, status);
                store = keychain_find_store(token);
                if (!store || !store->payload || store->revision != revision)
                    return font_result(call, keychain_invalid_item);
                record = store->payload + offset;
            }
            if (address || actual)
                status = keychain_copy_value(record + 16, length, capacity, address, actual);
            if (!status && output)
                status = keychain_materialize_item(store, record, output);
            if (!status && address && length)
                keychain_notify(call, keychain_data_access_event, output ? font_read32(output) : 0, store->token);
            return font_result(call, status);
        }
    }
    return keychain_saved(call, name, keychain_item_not_found);
}

static int keychain_generic_password(ROMlib_carbon_ppc_frame* call, const char* name, bool insert, bool pascal_string)
{
    if ((insert && !keychain_default_store) || (!insert && !keychain_stores))
        return keychain_saved(call, name, insert ? keychain_no_default : keychain_item_not_found);
    const uint32_t tags[] = {TICK("svce"), TICK("acct")};
    keychain_query_attribute fields[NELEM(tags)];
    size_t count = 0;
    for (size_t i = 0; i < NELEM(tags); ++i) {
        if (!insert && !call->words[i])
            continue;
        fields[count] = (keychain_query_attribute){.tag = tags[i]};
        const OSErr status = keychain_password_field(call->words[i], pascal_string, &fields[count]);
        if (status)
            return font_result(call, status);
        ++count;
    }
    if (insert)
        return keychain_save_password(call, TICK("genp"), fields, count, call->words[2], call->words[3], call->words[4]);
    return keychain_find_password(call, name, TICK("genp"), fields, count, call->words[2], call->words[3],
                                  call->words[4], call->words[5]);
}

static int carbon_KCAddGenericPassword(ROMlib_carbon_ppc_frame* call)
{
    return keychain_generic_password(call, "KCAddGenericPassword", true, true);
}

static int carbon_KCFindGenericPassword(ROMlib_carbon_ppc_frame* call)
{
    return keychain_generic_password(call, "KCFindGenericPassword", false, true);
}

static int carbon_kcaddgenericpassword(ROMlib_carbon_ppc_frame* call)
{
    return keychain_generic_password(call, "kcaddgenericpassword", true, false);
}

static int carbon_kcfindgenericpassword(ROMlib_carbon_ppc_frame* call)
{
    return keychain_generic_password(call, "kcfindgenericpassword", false, false);
}


/* CFM passes only the first eight word arguments in r3 through r10. */
static bool keychain_password_words(const ROMlib_carbon_ppc_frame* call, size_t first, size_t count, uint32_t* words)
{
    for (size_t i = 0; i < count; ++i) {
        const size_t index = first + i;
        if (index < 8)
            words[i] = call->words[index];
        else {
            const uint32_t offset = 0x38 + 4 * (index - 8);
            if (!call->stack || call->stack > UINT32_MAX - offset ||
                !cfp_get(call->stack + offset, &words[i]))
                return false;
        }
    }
    return true;
}

static OSErr keychain_append_string_fields(const uint32_t* addresses, const uint32_t* tags, size_t fields,
                                           bool pascal_string, keychain_query_attribute* query, size_t* count)
{
    for (size_t i = 0; i < fields; ++i) {
        if (!addresses[i])
            continue;
        query[*count] = (keychain_query_attribute){.tag = tags[i]};
        const OSErr status = keychain_password_field(addresses[i], pascal_string, &query[*count]);
        if (status)
            return status;
        ++*count;
    }
    return noErr;
}

static int keychain_internet_password(ROMlib_carbon_ppc_frame* call, const char* name, bool insert,
                                      bool pascal_string, bool uses_path)
{
    if ((insert && !keychain_default_store) || (!insert && !keychain_stores))
        return keychain_saved(call, name, insert ? keychain_no_default : keychain_item_not_found);
    const uint32_t tags[] = {TICK("srvr"), TICK("sdmn"), TICK("acct"), TICK("path")};
    const size_t strings = uses_path ? 4 : 3;
    keychain_query_attribute fields[7];
    size_t count = 0;
    const OSErr status = keychain_append_string_fields(call->words, tags, strings, pascal_string, fields, &count);
    if (status)
        return font_result(call, status);

    Byte port[2], protocol[4], auth_type[4];
    font_store16(port, (uint16_t)call->words[strings]);
    font_store32(protocol, call->words[strings + 1]);
    font_store32(auth_type, call->words[strings + 2]);
    const keychain_query_attribute numbers[] = {
        {TICK("port"), sizeof port, port},
        {TICK("ptcl"), sizeof protocol, protocol},
        {TICK("atyp"), sizeof auth_type, auth_type},
    };
    for (size_t i = 0; i < NELEM(numbers); ++i)
        if (insert || (i ? call->words[strings + i] != 0 : (uint16_t)call->words[strings] != 0))
            fields[count++] = numbers[i];

    uint32_t data[4];
    if (!keychain_password_words(call, strings + 3, insert ? 3 : 4, data))
        return font_result(call, paramErr);
    if (insert)
        return keychain_save_password(call, TICK("inet"), fields, count, data[0], data[1], data[2]);
    return keychain_find_password(call, name, TICK("inet"), fields, count, data[0], data[1], data[2], data[3]);
}

static int keychain_appleshare_password(ROMlib_carbon_ppc_frame* call, const char* name, bool insert,
                                        bool pascal_string)
{
    if ((insert && !keychain_default_store) || (!insert && !keychain_stores))
        return keychain_saved(call, name, insert ? keychain_no_default : keychain_item_not_found);
    const uint32_t tags[] = {TICK("addr"), TICK("srvr"), TICK("vlme"), TICK("acct")};
    keychain_query_attribute fields[5];
    size_t count = 0;
    if (call->words[0]) {
        const Byte* signature = ROMlib_carbon_try_guest_memory(call->words[0], 16, 0);
        if (!signature)
            return font_result(call, paramErr);
        fields[count++] = (keychain_query_attribute){TICK("ssig"), 16, signature};
    }
    const OSErr status = keychain_append_string_fields(call->words + 1, tags, NELEM(tags), pascal_string, fields, &count);
    if (status)
        return font_result(call, status);
    uint32_t data[4];
    if (!keychain_password_words(call, 5, insert ? 3 : 4, data))
        return font_result(call, paramErr);
    if (insert)
        return keychain_save_password(call, TICK("ashp"), fields, count, data[0], data[1], data[2]);
    return keychain_find_password(call, name, TICK("ashp"), fields, count, data[0], data[1], data[2], data[3]);
}

#define KEYCHAIN_INTERNET_ENTRY(name, insert, pascal_string, path)                      \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                              \
    {                                                                                  \
        return keychain_internet_password(call, #name, insert, pascal_string, path);    \
    }

KEYCHAIN_INTERNET_ENTRY(KCAddInternetPassword, true, true, false)
KEYCHAIN_INTERNET_ENTRY(KCAddInternetPasswordWithPath, true, true, true)
KEYCHAIN_INTERNET_ENTRY(KCFindInternetPassword, false, true, false)
KEYCHAIN_INTERNET_ENTRY(KCFindInternetPasswordWithPath, false, true, true)
KEYCHAIN_INTERNET_ENTRY(kcaddinternetpassword, true, false, false)
KEYCHAIN_INTERNET_ENTRY(kcaddinternetpasswordwithpath, true, false, true)
KEYCHAIN_INTERNET_ENTRY(kcfindinternetpassword, false, false, false)
KEYCHAIN_INTERNET_ENTRY(kcfindinternetpasswordwithpath, false, false, true)

#undef KEYCHAIN_INTERNET_ENTRY

#define KEYCHAIN_APPLESHARE_ENTRY(name, insert, pascal_string)                          \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                              \
    {                                                                                  \
        return keychain_appleshare_password(call, #name, insert, pascal_string);        \
    }

KEYCHAIN_APPLESHARE_ENTRY(KCAddAppleSharePassword, true, true)
KEYCHAIN_APPLESHARE_ENTRY(KCFindAppleSharePassword, false, true)
KEYCHAIN_APPLESHARE_ENTRY(kcaddapplesharepassword, true, false)
KEYCHAIN_APPLESHARE_ENTRY(kcfindapplesharepassword, false, false)

#undef KEYCHAIN_APPLESHARE_ENTRY

#endif
