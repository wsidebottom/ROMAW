/*+===================================================================
  File:      keychain_write.h

  Summary:   Publishes encrypted changes to native Keychain files.

  Classes:   None.

  Functions: Static KeychainLib add, update and delete adapters.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_KEYCHAIN_WRITE_H
#define ROMAW_CARBON_KEYCHAIN_WRITE_H

enum {
    keychain_duplicate_item = -25299,
    keychain_data_too_large = -25302,
    keychain_no_default = -25307,
    keychain_item_conflict = -25317,
};

static OSErr keychain_create_file(FSSpec spec, const Byte* wire, uint32_t size)
{
    OSErr status = C_FSpCreate(&spec, TICK("RMAW"), TICK("KCHN"), 0);
    if (status)
        return status;
    INTEGER number;
    status = C_FSpOpenDF(&spec, fsWrPerm, &number);
    if (!status) {
        const int16_t refnum = CW(number);
        LONGINT amount = size;
        status = FSWrite(refnum, &amount, (Ptr)wire);
        if (!status && (uint32_t)amount != size)
            status = ioErr;
        const OSErr closed = FSClose(refnum);
        if (!status)
            status = closed;
    }
    if (status)
        C_FSpDelete(&spec);
    return status;
}

static OSErr keychain_replace_hfs(FSSpec spec, const Byte* wire, uint32_t total)
{
    static const char digits[] = "0123456789abcdef";
    FSSpec temporary = spec;
    temporary.name[0] = 27;
    memcpy(temporary.name + 1, "KC-", 3);
    for (size_t i = 0; i < keychain_nonce_size; ++i) {
        const Byte value = wire[keychain_nonce_offset + i];
        temporary.name[4 + 2 * i] = digits[value >> 4];
        temporary.name[5 + 2 * i] = digits[value & 15];
    }
    OSErr status = keychain_create_file(temporary, wire, total);
    if (status)
        return status;
    status = C_FSpExchangeFiles(&temporary, &spec);
    C_FSpDelete(&temporary);
    return status;
}

/* A settings save can replace the password, policy, or both in a single
   authenticated write. The unlocked store changes only after publication. */
static OSErr keychain_publish(keychain_store* store, const Byte* payload, uint32_t size, keychain_policy policy,
                              const Byte* new_password, uint32_t password_size)
{
    if (!store->payload || !keychain_policy_valid(policy) || password_size > 255)
        return paramErr;
    OSErr status = keychain_check_write_access(store->spec);
    if (status)
        return status;
    Byte original[keychain_header_size];
    status = keychain_read_file(store->spec, original, NULL);
    if (status)
        return status;
    if (memcmp(original, store->header, sizeof original))
        return keychain_item_conflict;

    const uint32_t trailer_size = policy.present ? keychain_policy_size : 0;
    if (size > keychain_max_size - trailer_size)
        return keychain_data_too_large;
    const uint32_t payload_size = size + trailer_size;
    const uint32_t total = keychain_header_size + payload_size;
    Byte* wire = malloc(total);
    if (!wire)
        return memFullErr;
    Byte* extended = trailer_size ? malloc(payload_size) : NULL;
    if (trailer_size && !extended) {
        free(wire);
        return memFullErr;
    }
    if (extended) {
        memcpy(extended, payload, size);
        memcpy(extended + size, "KCS1", 4);
        font_store32(extended + size + 4, policy.flags);
        font_store32(extended + size + 8, policy.idle_minutes);
    }
    memcpy(wire, original, keychain_nonce_offset);
    font_store32(wire + 4, payload_size);
    Byte replacement_key[keychain_key_size] = {0};
    bool ready = true;
    if (new_password) {
        ready = ROMlib_keychain_random(wire + keychain_salt_offset, keychain_salt_size) &&
                ROMlib_keychain_derive(new_password, password_size, wire + keychain_salt_offset, replacement_key);
    }
    const Byte* write_key = new_password ? replacement_key : store->key;
    const bool encrypted = ready && ROMlib_keychain_random(wire + keychain_nonce_offset, keychain_nonce_size) &&
        ROMlib_keychain_encrypt(write_key, wire + keychain_nonce_offset, wire, keychain_tag_offset,
                                extended ? extended : payload, payload_size,
                                wire + keychain_header_size, wire + keychain_tag_offset);
    if (extended) {
        keychain_wipe(extended, payload_size);
        free(extended);
    }
    if (!encrypted) {
        keychain_wipe(replacement_key, sizeof replacement_key);
        free(wire);
        return ioErr;
    }
    FSSpec spec = store->spec;
    char* path = NULL;
    const OSErr path_status = ROMlib_filename_from_fsspec(&path, &spec);
    if (!path_status && path)
        status = ROMlib_keychain_replace_file(path, wire, total) ? noErr : ioErr;
    else
        status = keychain_replace_hfs(spec, wire, total);
    if (!status) {
        memcpy(store->header, wire, keychain_header_size);
        store->policy = policy;
        if (new_password)
            memcpy(store->key, replacement_key, sizeof store->key);
    }
    keychain_wipe(replacement_key, sizeof replacement_key);
    free(path);
    free(wire);
    return status;
}

static const keychain_attribute* keychain_identity_field(const keychain_item* item, uint32_t tag)
{
    const keychain_attribute* field = item->attributes;
    while (field && field->tag != tag)
        field = field->next;
    return field;
}

static bool keychain_duplicate(const keychain_item* item, const Byte* record)
{
    static const uint32_t generic[] = {0x61636374, 0x73766365};
    static const uint32_t internet[] = {0x61636374, 0x73646d6e, 0x73727672, 0x61747970,
                                       0x706f7274, 0x70617468, 0x7074636c};
    static const uint32_t appleshare[] = {0x61636374, 0x766c6d65, 0x61646472, 0x73736967, 0x7074636c, 0x73727672};
    if (font_read32(record) != item->item_class)
        return false;
    const uint32_t* tags = item->item_class == TICK("genp") ? generic :
                           item->item_class == TICK("inet") ? internet : appleshare;
    const size_t count = item->item_class == TICK("genp") ? NELEM(generic) :
                         item->item_class == TICK("inet") ? NELEM(internet) : NELEM(appleshare);
    for (size_t i = 0; i < count; ++i) {
        const keychain_attribute* field = keychain_identity_field(item, tags[i]);
        uint32_t length = 0;
        const Byte* existing = keychain_record_attribute(record, tags[i], &length);
        if ((field ? field->size : 0) != length || (length && memcmp(field->value, existing, length)))
            return false;
    }
    return true;
}

enum keychain_write_action { keychain_add, keychain_update, keychain_delete };

static void keychain_rebase_items(keychain_store* store, const keychain_item* edited,
                                  uint32_t offset, uint32_t previous_size, uint32_t new_size)
{
    ++store->revision;
    for (keychain_item* item = keychain_items; item; item = item->next) {
        if (item == edited || item->store_token != store->token || item->invalidated)
            continue;
        if (previous_size && item->record_offset == offset) {
            keychain_clear_item(item);
            item->invalidated = true;
        }
        else if (item->record_offset > offset)
            item->record_offset = item->record_offset - previous_size + new_size;
    }
}

static OSErr keychain_write_item(keychain_store* store, keychain_item* item, enum keychain_write_action action)
{
    const uint32_t count = font_read32(store->payload + 4);
    const Byte* end = store->payload + store->payload_size;
    const Byte* target = action == keychain_add ? end : NULL;
    const Byte* after = target;
    const Byte* record = store->payload + 8;
    for (uint32_t i = 0; i < count; ++i) {
        const Byte* next = keychain_record_end(record, end);
        if (action != keychain_add && record - store->payload == item->record_offset) {
            target = record;
            after = next;
        }
        else if (action != keychain_delete && keychain_duplicate(item, record))
            return keychain_duplicate_item;
        record = next;
    }
    if (!target)
        return keychain_invalid_item;

    uint64_t record_size = 0;
    uint32_t attributes = 0;
    if (action != keychain_delete) {
        record_size = 16 + (uint64_t)item->size;
        for (const keychain_attribute* field = item->attributes; field; field = field->next) {
            record_size += 8 + (uint64_t)field->size;
            ++attributes;
        }
    }
    const uint64_t total = store->payload_size - (after - target) + record_size;
    if (total > keychain_max_size)
        return keychain_data_too_large;
    Byte* payload = malloc((size_t)total);
    if (!payload)
        return memFullErr;
    const uint32_t offset = target - store->payload;
    memcpy(payload, store->payload, offset);
    font_store32(payload + 4, count + (action == keychain_add) - (action == keychain_delete));
    Byte* cursor = payload + offset;
    if (record_size) {
        font_store32(cursor, item->item_class);
        font_store32(cursor + 4, item->creator);
        font_store32(cursor + 8, item->size);
        font_store32(cursor + 12, attributes);
        cursor += 16;
        if (item->size)
            memcpy(cursor, item->data, item->size);
        cursor += item->size;
        for (const keychain_attribute* field = item->attributes; field; field = field->next) {
            font_store32(cursor, field->tag);
            font_store32(cursor + 4, field->size);
            memcpy(cursor + 8, field->value, field->size);
            cursor += 8 + field->size;
        }
    }
    memcpy(cursor, after, end - after);
    const OSErr status = keychain_publish(store, payload, (uint32_t)total, store->policy, NULL, 0);
    if (status) {
        keychain_wipe(payload, (size_t)total);
        free(payload);
        return status;
    }
    keychain_rebase_items(store, item, offset, (uint32_t)(after - target), (uint32_t)record_size);
    if (action == keychain_delete) {
        keychain_clear_item(item);
        item->invalidated = true;
    }
    keychain_wipe(store->payload, store->payload_size);
    free(store->payload);
    store->payload = payload;
    store->payload_size = (uint32_t)total;
    if (action != keychain_delete) {
        item->store_token = store->token;
        item->record_offset = offset;
    }
    return noErr;
}

static int keychain_change_item(ROMlib_carbon_ppc_frame* call, const char* name, enum keychain_write_action action)
{
    keychain_item* item = *keychain_item_slot(call->words[0]);
    if (!item)
        return keychain_saved(call, name, keychain_invalid_item);
    if (item->invalidated || ((action == keychain_add) == (item->store_token != 0)))
        return font_result(call, keychain_invalid_item);
    keychain_store* store = keychain_find_store(item->store_token);
    if (!store)
        return font_result(call, keychain_no_default);
    if (!store->payload)
        return font_result(call, keychain_data_unavailable);
    const OSErr status = keychain_write_item(store, item, action);
    if (!status) {
        const unsigned event = action == keychain_add ? 3 : action == keychain_delete ? 4 : 5;
        keychain_notify(call, event, item->token, store->token);
    }
    return font_result(call, status);
}

static int carbon_KCAddItem(ROMlib_carbon_ppc_frame* call)
{
    return keychain_change_item(call, "KCAddItem", keychain_add);
}

static int carbon_KCUpdateItem(ROMlib_carbon_ppc_frame* call)
{
    return keychain_change_item(call, "KCUpdateItem", keychain_update);
}

static int carbon_KCDeleteItem(ROMlib_carbon_ppc_frame* call)
{
    return keychain_change_item(call, "KCDeleteItem", keychain_delete);
}

#endif
