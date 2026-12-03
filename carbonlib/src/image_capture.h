/*+===================================================================
  File:      image_capture.h

  Summary:   Implements Image Capture device-list, object and property operations.

  Classes:   None.

  Functions: Static ImageCaptureLib export implementations.

  Origin:    Classic Image Capture parameter blocks in ICAApplication.h
             and ICADevice.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_IMAGE_CAPTURE_H
#define ROMAW_CARBON_IMAGE_CAPTURE_H

#include "rsys/host_names.h"

enum {
    ica_device_list_id = 0xea000001,
    ica_header_size = 6,
    ica_unsupported = -4,
    ica_device_not_open = -9902,
    ica_corrupt_file = -9903,
    ica_invalid_object = -9905,
    ica_invalid_property = -9906,
    ica_invalid_index = -9907,
    ica_property_type_not_found = -9908,
    ica_first_property = 0xeb000000,
    ica_read_write_access = 1,
};

typedef struct ica_property {
    struct ica_property* next;
    uint32_t identifier;
    uint32_t type;
    uint32_t data_type;
    uint32_t size;
    uint32_t flags;
    uint32_t refcon;
    Byte* data;
} ica_property;

typedef struct ica_notification {
    struct ica_notification* next;
    uint32_t type;
    uint32_t callback;
    uint32_t refcon;
} ica_notification;

typedef struct ica_object {
    struct ica_object* next;
    struct ica_object* parent;
    ica_property* properties;
    ica_notification* notifications;
    bool connected;
    uint32_t identifier;
    uint32_t type;
    uint32_t subtype;
    uint32_t refcon;
} ica_object;

static ica_object ica_device_list = {.identifier = ica_device_list_id, .type = TICK("objl")};
static uint32_t ica_next_object = ica_device_list_id;
static uint32_t ica_next_property = ica_first_property;

static ica_object* ica_find_object(uint32_t identifier)
{
    for (ica_object* object = &ica_device_list; object; object = object->next)
        if (object->identifier == identifier)
            return object;
    return NULL;
}

static int ica_finish(ROMlib_carbon_ppc_frame* call, Byte* block, OSErr status)
{
    if (block)
        font_store16(block, status);
    return font_result(call, status);
}

static int ica_saved(ROMlib_carbon_ppc_frame* call, const char* name, Byte* block, OSErr missing)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("ImageCaptureLib", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return ica_finish(call, block, missing);
}

static void ica_write_info(Byte* output, const ica_object* object)
{
    font_store32(output, object ? object->type : 0);
    font_store32(output + 4, object ? object->subtype : 0);
}

static void ica_write_object(Byte* output, const ica_object* object)
{
    font_store32(output, object ? object->identifier : 0);
    ica_write_info(output + 4, object);
}

static void ica_dispose_property(ica_property** link)
{
    ica_property* property = *link;
    *link = property->next;
    free(property->data);
    free(property);
}

static void ica_dispose_object(ica_object* object)
{
    /* Descend to the next leaf, then remove it before ascending. */
    ica_object* current = object;
    for (;;) {
        ica_object** link = &ica_device_list.next;
        while (*link && (*link)->parent != current)
            link = &(*link)->next;
        if (*link) {
            current = *link;
            continue;
        }
        link = &ica_device_list.next;
        while (*link != current)
            link = &(*link)->next;
        ica_object* parent = current->parent;
        const bool done = current == object;
        *link = current->next;
        while (current->properties)
            ica_dispose_property(&current->properties);
        while (current->notifications) {
            ica_notification* notification = current->notifications;
            current->notifications = notification->next;
            free(notification);
        }
        free(current);
        if (done)
            return;
        current = parent;
    }
}

enum ica_object_operation {
    ica_list, ica_create, ica_dispose, ica_count, ica_child, ica_info,
    ica_root, ica_parent, ica_get_refcon, ica_set_refcon,
};

static void ica_emit_notification(const ica_object* owner, uint32_t type, uint32_t identifier);

static int ica_object_operation(ROMlib_carbon_ppc_frame* call, const char* name, enum ica_object_operation operation,
                                size_t size)
{
    Byte* block = font_output(call->words[0], size);
    if (!block)
        return ica_finish(call, NULL, paramErr);
    Byte* payload = block + ica_header_size;
    if (operation == ica_list) {
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_load_reference("ImageCaptureLib", name, &original))
            return ROMlib_carbon_invoke_frame(original.function, call);
        if (call->words[1])
            return ica_finish(call, block, paramErr);
        font_store32(payload, ica_device_list.identifier);
        return ica_finish(call, block, noErr);
    }

    const uint32_t identifier = font_read32(payload);
    ica_object* object = ica_find_object(identifier);
    if (!object)
        return (identifier >> 24) == (ica_device_list_id >> 24) ? ica_finish(call, block, ica_invalid_object)
                                                               : ica_saved(call, name, block, ica_invalid_object);
    if (call->words[1])
        return ica_finish(call, block, paramErr);
    switch (operation) {
    case ica_create: {
        font_store32(payload + 12, 0);
        ica_object* child = ica_next_object < 0xeaffffff ? calloc(1, sizeof *child) : NULL;
        if (!child)
            return ica_finish(call, block, memFullErr);
        child->identifier = ++ica_next_object;
        child->parent = object;
        child->type = font_read32(payload + 4);
        child->subtype = font_read32(payload + 8);
        while (object->next)
            object = object->next;
        object->next = child;
        font_store32(payload + 12, child->identifier);
        ica_finish(call, block, noErr);
        const ica_object* parent = child->parent;
        ica_emit_notification(parent, parent == &ica_device_list ? TICK("edea") : TICK("eoba"), child->identifier);
        return 1;
    }
    case ica_dispose: {
        if (object == &ica_device_list)
            return ica_finish(call, block, ica_invalid_object);
        const ica_object* parent = object->parent;
        ica_dispose_object(object);
        ica_finish(call, block, noErr);
        ica_emit_notification(parent, parent == &ica_device_list ? TICK("eder") : TICK("eobr"), identifier);
        return 1;
    }
    case ica_count:
    case ica_child: {
        const uint32_t requested = font_read32(payload + 4);
        uint32_t count = 0;
        const ica_object* result = NULL;
        for (const ica_object* child = object->next; child; child = child->next)
            if (child->parent == object && count++ == requested && operation == ica_child) {
                result = child;
                break;
            }
        if (operation == ica_count)
            font_store32(payload + 4, count);
        else {
            ica_write_object(payload + 8, result);
            if (!result)
                return ica_finish(call, block, ica_invalid_index);
        }
        break;
    }
    case ica_info:
        ica_write_info(payload + 4, object);
        break;
    case ica_parent:
        ica_write_object(payload + 4, object->parent);
        break;
    case ica_root:
        while (object->parent && object->parent != &ica_device_list)
            object = object->parent;
        ica_write_object(payload + 4, object);
        break;
    case ica_get_refcon:
        font_store32(payload + 4, object->refcon);
        break;
    case ica_set_refcon:
        object->refcon = font_read32(payload + 4);
        break;
    case ica_list:
        break;
    }
    return ica_finish(call, block, noErr);
}

#define ICA_OBJECT_ENTRY(name, operation, payload)                                       \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                               \
    {                                                                                    \
        return ica_object_operation(call, #name, operation, ica_header_size + (payload)); \
    }

ICA_OBJECT_ENTRY(ICAGetDeviceList, ica_list, 4)
ICA_OBJECT_ENTRY(ICDNewObject, ica_create, 16)
ICA_OBJECT_ENTRY(ICDDisposeObject, ica_dispose, 4)
ICA_OBJECT_ENTRY(ICAGetChildCount, ica_count, 8)
ICA_OBJECT_ENTRY(ICAGetNthChild, ica_child, 20)
ICA_OBJECT_ENTRY(ICAGetObjectInfo, ica_info, 12)
ICA_OBJECT_ENTRY(ICAGetRootOfObject, ica_root, 16)
ICA_OBJECT_ENTRY(ICAGetParentOfObject, ica_parent, 16)
ICA_OBJECT_ENTRY(ICAGetObjectRefCon, ica_get_refcon, 8)
ICA_OBJECT_ENTRY(ICASetObjectRefCon, ica_set_refcon, 8)

#undef ICA_OBJECT_ENTRY

enum ica_property_operation {
    ica_property_create, ica_property_dispose, ica_property_count, ica_property_index, ica_property_type,
    ica_property_info, ica_property_parent, ica_property_root, ica_property_get_refcon, ica_property_set_refcon,
    ica_property_read, ica_property_write,
};

static void ica_write_property_info(Byte* output, const ica_property* property)
{
    font_store32(output, property ? property->type : 0);
    font_store32(output + 4, property ? property->data_type : 0);
    font_store32(output + 8, property ? property->size : 0);
    font_store32(output + 12, property ? property->flags : 0);
}

static ica_property** ica_find_property(uint32_t identifier, ica_object** owner)
{
    for (ica_object* object = &ica_device_list; object; object = object->next)
        for (ica_property** link = &object->properties; *link; link = &(*link)->next)
            if ((*link)->identifier == identifier) {
                *owner = object;
                return link;
            }
    return NULL;
}

static OSErr ica_property_create_for(ica_object* object, Byte* payload)
{
    font_store32(payload + 20, 0);
    ica_property* property = ica_next_property < 0xebffffff ? calloc(1, sizeof *property) : NULL;
    if (!property)
        return memFullErr;
    property->size = font_read32(payload + 12);
    if (property->size) {
        property->data = calloc(1, property->size);
        if (!property->data) {
            free(property);
            return memFullErr;
        }
    }
    property->identifier = ++ica_next_property;
    property->type = font_read32(payload + 4);
    property->data_type = font_read32(payload + 8);
    property->flags = font_read32(payload + 16);
    ica_property** link = &object->properties;
    while (*link)
        link = &(*link)->next;
    *link = property;
    font_store32(payload + 20, property->identifier);
    return noErr;
}

static OSErr ica_property_enumerate(ica_object* object, Byte* payload, enum ica_property_operation operation)
{
    const uint32_t requested = font_read32(payload + 4);
    uint32_t count = 0;
    const ica_property* result = NULL;
    for (const ica_property* property = object->properties; property; property = property->next, ++count)
        if ((operation == ica_property_index && requested == count) ||
            (operation == ica_property_type && requested == property->type)) {
            result = property;
            break;
        }
    if (operation == ica_property_count) {
        font_store32(payload + 4, count);
        return noErr;
    }
    font_store32(payload + 8, result ? result->identifier : 0);
    ica_write_property_info(payload + 12, result);
    return result ? noErr : operation == ica_property_type ? ica_property_type_not_found : ica_invalid_index;
}

static OSErr ica_property_transfer(ica_property* property, Byte* payload, bool write)
{
    const uint32_t start = font_read32(payload + 4);
    if (start > property->size)
        return paramErr;
    const uint32_t available = property->size - start;
    if (write) {
        if (!(property->flags & ica_read_write_access))
            return permErr;
        const uint32_t amount = font_read32(payload + 12);
        if (amount > available || font_read32(payload + 16) != property->data_type)
            return paramErr;
        const void* input = amount ? ROMlib_carbon_guest_memory(font_read32(payload + 8), amount, 0) : NULL;
        if (amount && !input)
            return paramErr;
        if (amount)
            memcpy(property->data + start, input, amount);
        return noErr;
    }

    const uint32_t requested = font_read32(payload + 8);
    const uint32_t amount = requested < available ? requested : available;
    void* output = amount ? font_output(font_read32(payload + 12), amount) : NULL;
    if (amount && !output)
        return paramErr;
    if (amount)
        memcpy(output, property->data + start, amount);
    font_store32(payload + 16, amount);
    font_store32(payload + 20, property->data_type);
    return noErr;
}

static int ica_property_operation(ROMlib_carbon_ppc_frame* call, const char* name,
                                  enum ica_property_operation operation, size_t size)
{
    Byte* block = font_output(call->words[0], size);
    if (!block)
        return ica_finish(call, NULL, paramErr);
    Byte* payload = block + ica_header_size;
    const uint32_t identifier = font_read32(payload);
    if (operation == ica_property_create || operation == ica_property_count || operation == ica_property_index ||
        operation == ica_property_type) {
        ica_object* object = ica_find_object(identifier);
        if (!object)
            return (identifier >> 24) == (ica_device_list_id >> 24) ? ica_finish(call, block, ica_invalid_object)
                                                                   : ica_saved(call, name, block, ica_invalid_object);
        if (call->words[1])
            return ica_finish(call, block, paramErr);
        const OSErr status = operation == ica_property_create ? ica_property_create_for(object, payload)
                                                              : ica_property_enumerate(object, payload, operation);
        return ica_finish(call, block, status);
    }

    ica_object* owner = NULL;
    ica_property** link = ica_find_property(identifier, &owner);
    if (!link)
        return (identifier >> 24) == (ica_first_property >> 24) ? ica_finish(call, block, ica_invalid_property)
                                                               : ica_saved(call, name, block, ica_invalid_property);
    if (call->words[1])
        return ica_finish(call, block, paramErr);
    ica_property* property = *link;
    switch (operation) {
    case ica_property_dispose:
        ica_dispose_property(link);
        break;
    case ica_property_info:
        ica_write_property_info(payload + 4, property);
        break;
    case ica_property_root:
        while (owner->parent && owner->parent != &ica_device_list)
            owner = owner->parent;
        /* fall through */
    case ica_property_parent:
        ica_write_object(payload + 4, owner);
        break;
    case ica_property_get_refcon:
        font_store32(payload + 4, property->refcon);
        break;
    case ica_property_set_refcon:
        property->refcon = font_read32(payload + 4);
        break;
    case ica_property_read:
    case ica_property_write:
        return ica_finish(call, block, ica_property_transfer(property, payload, operation == ica_property_write));
    default:
        break;
    }
    return ica_finish(call, block, noErr);
}

#define ICA_PROPERTY_ENTRY(name, operation, payload)                                       \
    static int carbon_##name(ROMlib_carbon_ppc_frame* call)                                 \
    {                                                                                      \
        return ica_property_operation(call, #name, operation, ica_header_size + (payload)); \
    }

ICA_PROPERTY_ENTRY(ICDNewProperty, ica_property_create, 24)
ICA_PROPERTY_ENTRY(ICDDisposeProperty, ica_property_dispose, 4)
ICA_PROPERTY_ENTRY(ICAGetPropertyCount, ica_property_count, 8)
ICA_PROPERTY_ENTRY(ICAGetNthProperty, ica_property_index, 28)
ICA_PROPERTY_ENTRY(ICAGetPropertyByType, ica_property_type, 28)
ICA_PROPERTY_ENTRY(ICAGetPropertyInfo, ica_property_info, 20)
ICA_PROPERTY_ENTRY(ICAGetParentOfProperty, ica_property_parent, 16)
ICA_PROPERTY_ENTRY(ICAGetRootOfProperty, ica_property_root, 16)
ICA_PROPERTY_ENTRY(ICAGetPropertyRefCon, ica_property_get_refcon, 8)
ICA_PROPERTY_ENTRY(ICASetPropertyRefCon, ica_property_set_refcon, 8)
ICA_PROPERTY_ENTRY(ICAGetPropertyData, ica_property_read, 24)
ICA_PROPERTY_ENTRY(ICASetPropertyData, ica_property_write, 20)

#undef ICA_PROPERTY_ENTRY

static const ica_property* ica_file_property(const ica_object* object, uint32_t type)
{
    for (const ica_property* property = object->properties; property; property = property->next)
        if (property->type == type)
            return property;
    return NULL;
}

static OSErr ica_write_download(const ica_object* object, const Byte* payload)
{
    enum { delete_after_download = 1, set_type_and_creator = 16, fsref_size = 80 };
    const uint32_t flags = font_read32(payload + 8);
    if (flags & ~(delete_after_download | set_type_and_creator))
        return ica_unsupported;
    const uint32_t directory = font_read32(payload + 4), output = font_read32(payload + 24);
    if (!directory || !ROMlib_carbon_guest_memory(directory, fsref_size, 0) ||
        (output && !font_output(output, fsref_size)))
        return paramErr;

    const ica_property* filename = ica_file_property(object, TICK("ifil"));
    const ica_property* data = ica_file_property(object, TICK("idat"));
    if (object->type != TICK("file") || !filename || !filename->size || !data || data->size > INT32_MAX)
        return ica_corrupt_file;

    const Byte* terminator = memchr(filename->data, 0, filename->size);
    if (!terminator || terminator == filename->data)
        return bdNamErr;
    const size_t length = terminator - filename->data;
    if (length > 255 || memchr(filename->data, ':', length))
        return bdNamErr;
    _Alignas(128) uint16_t name[255];
    for (size_t i = 0; i < length; ++i)
        name[i] = CW(ROMlib_macroman_character_to_unicode(filename->data[i]));

    _Alignas(128) Byte reference[fsref_size];
    _Alignas(128) FSSpec spec;
    ROMlib_carbon_ppc_frame create = {
        .words = {directory, length, US_TO_SYN68K(name), 0, 0, US_TO_SYN68K(reference), US_TO_SYN68K(&spec)},
    };
    if (!carbon_fs_FSCreateFileUnicode(&create))
        return ica_unsupported;
    OSErr status = (int16_t)create.words[0];
    if (status)
        return status;
    INTEGER file;
    status = C_FSpOpenDF(&spec, fsWrPerm, &file);
    if (!status) {
        LONGINT amount = data->size;
        if (amount) {
            status = FSWrite(CW(file), &amount, (Ptr)data->data);
            if (!status && amount != (LONGINT)data->size)
                status = ioErr;
        }
        const OSErr close_status = FSClose(CW(file));
        if (!status)
            status = close_status;
    }
    if (!status && (flags & set_type_and_creator)) {
        FInfo info;
        status = C_FSpGetFInfo(&spec, &info);
        if (!status) {
            info.fdType = CL(font_read32(payload + 12));
            info.fdCreator = CL(font_read32(payload + 16));
            status = C_FSpSetFInfo(&spec, &info);
        }
    }
    if (status)
        C_FSpDelete(&spec);
    else if (output)
        memcpy(font_output(output, fsref_size), reference, fsref_size);
    return status;
}

static void ica_emit_notification(const ica_object* owner, uint32_t type, uint32_t identifier)
{
    const ica_notification* notification = owner->notifications;
    while (notification && notification->type != type)
        notification = notification->next;
    if (!notification)
        return;

    _Alignas(16) Byte block[ica_header_size + 12] = {0};
    font_store32(block + 2, notification->refcon);
    font_store32(block + ica_header_size, identifier);
    font_store32(block + ica_header_size + 4, type);
    font_store32(block + ica_header_size + 8, notification->callback);
    void* procedure = ROMlib_carbon_guest_memory(notification->callback, 2, 0);
    const uint32_t args[] = {US_TO_SYN68K(block)};
    uint32_t ignored;
    if (procedure)
        ROMlib_carbon_invoke_callback(procedure, args, NELEM(args), &ignored);
}

static int carbon_ICARegisterEventNotification(ROMlib_carbon_ppc_frame* call)
{
    Byte* block = font_output(call->words[0], ica_header_size + 12);
    if (!block)
        return ica_finish(call, NULL, paramErr);
    const Byte* payload = block + ica_header_size;
    const uint32_t identifier = font_read32(payload);
    ica_object* object = ica_find_object(identifier);
    if (!object)
        return (identifier >> 24) == (ica_device_list_id >> 24)
                   ? ica_finish(call, block, ica_invalid_object)
                   : ica_saved(call, "ICARegisterEventNotification", block, ica_invalid_object);
    const uint32_t type = font_read32(payload + 4);
    const uint32_t callback = font_read32(payload + 8);
    if (call->words[1] || !type || (callback && !ROMlib_carbon_guest_memory(callback, 2, 0)))
        return ica_finish(call, block, paramErr);
    if (type != TICK("edea") && type != TICK("eder") && type != TICK("eoba") && type != TICK("eobr") &&
        type != TICK("edvr"))
        return ica_finish(call, block, ica_unsupported);

    ica_notification** link = &object->notifications;
    while (*link && (*link)->type != type)
        link = &(*link)->next;
    if (!callback) {
        if (*link) {
            ica_notification* removed = *link;
            *link = removed->next;
            free(removed);
        }
    }
    else {
        if (!*link) {
            *link = calloc(1, sizeof **link);
            if (!*link)
                return ica_finish(call, block, memFullErr);
        }
        (*link)->type = type;
        (*link)->callback = callback;
        (*link)->refcon = font_read32(block + 2);
    }
    return ica_finish(call, block, noErr);
}

static int carbon_ICAObjectSendMessage(ROMlib_carbon_ppc_frame* call)
{
    Byte* block = font_output(call->words[0], ica_header_size + 28);
    if (!block)
        return ica_finish(call, NULL, paramErr);
    Byte* payload = block + ica_header_size;
    const uint32_t identifier = font_read32(payload);
    ica_object* object = ica_find_object(identifier);
    if (!object)
        return (identifier >> 24) == (ica_device_list_id >> 24)
                   ? ica_finish(call, block, ica_invalid_object)
                   : ica_saved(call, "ICAObjectSendMessage", block, ica_invalid_object);
    if (call->words[1] || object == &ica_device_list)
        return ica_finish(call, block, paramErr);
    while (object->parent && object->parent != &ica_device_list)
        object = object->parent;

    font_store32(payload + 24, 0);
    switch (font_read32(payload + 4)) {
    case 0x6f70656e: /* open */
        object->connected = true;
        break;
    case 0x636c6f73: /* clos */
        object->connected = false;
        break;
    case 0x63686b64: /* chkd */
        font_store32(payload + 24, object->connected);
        break;
    case 0x72657365: /* rese */
        if (!object->connected)
            return ica_finish(call, block, ica_device_not_open);
        ica_finish(call, block, noErr);
        ica_emit_notification(object, TICK("edvr"), object->identifier);
        return 1;
    default:
        return ica_finish(call, block, ica_unsupported);
    }
    return ica_finish(call, block, noErr);
}

static int carbon_ICADownloadFile(ROMlib_carbon_ppc_frame* call)
{
    Byte* block = font_output(call->words[0], ica_header_size + 28);
    if (!block)
        return ica_finish(call, NULL, paramErr);
    const Byte* payload = block + ica_header_size;
    const uint32_t identifier = font_read32(payload);
    ica_object* object = ica_find_object(identifier);
    if (!object)
        return (identifier >> 24) == (ica_device_list_id >> 24) ? ica_finish(call, block, ica_invalid_object)
                                                               : ica_saved(call, "ICADownloadFile", block, ica_invalid_object);
    if (call->words[1])
        return ica_finish(call, block, paramErr);
    const bool remove = font_read32(payload + 8) & 1;
    const OSErr status = ica_write_download(object, payload);
    ica_finish(call, block, status);
    if (!status && remove) {
        const ica_object* parent = object->parent;
        ica_dispose_object(object);
        ica_emit_notification(parent, parent == &ica_device_list ? TICK("eder") : TICK("eobr"), identifier);
    }
    return 1;
}

#endif
