/*+===================================================================
  File:      AE_desc.c

  Summary:   Implements ae desc support for Macintosh AppleEvent handling.

  Classes:   None.

  Functions: aggr_desc_get_addr

  Origin:    Existing repository source in executor/src/appleevents; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1995, 1996 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#include "rsys/common.h"

#include "AppleEvents.h"
#include "MemoryMgr.h"

#include "rsys/mman.h"
#include "rsys/apple_events.h"

#define LIST_CLASS_P(desc)                                                             \
    (DESC_TYPE_X(desc) == CLC(typeAEList) || DESC_TYPE_X(desc) == CLC(typeAERecord) || \
     DESC_TYPE_X(desc) == CLC(typeAppleEvent))
#define RECORD_CLASS_P(desc) (DESC_TYPE_X(desc) == CLC(typeAERecord) || DESC_TYPE_X(desc) == CLC(typeAppleEvent))
#define APPLE_EVENT_CLASS_P(desc) (DESC_TYPE_X(desc) == CLC(typeAppleEvent))

/* Apple events and lists share the count fields, but only an event has
   a target descriptor and separate attribute and parameter sections. */
static OSErr get_subdesc_info(Handle handle, subdesc_info_t* info, boolean_t attributes)
{
    if (!handle || !STARH(handle))
        return errAECorruptData;
    const Size extent = GetHandleSize(handle);
    if (extent < (Size)sizeof(list_header_t))
        return errAECorruptData;

    const uint32 marker = ATTRIBUTE_COUNT(handle);
    const boolean_t list = marker == typeAEList || marker == typeAERecord;
    if (attributes && list)
        return errAEWrongDataType;

    uint32 base = sizeof(list_header_t), limit = extent;
    uint32 count = PARAM_COUNT(handle);
    if (!list) {
        if (extent < (Size)sizeof(ae_header_t))
            return errAECorruptData;
        const ae_header_t* event = (const ae_header_t*)STARH(handle);
        const uint32 target_length = CL(event->target.size);
        const uint32 parameter_base = CL(event->param_offset);
        if (target_length > (uint32)extent - sizeof *event ||
            parameter_base > INT32_MAX || parameter_base > (uint32)extent + 2 ||
            (count && parameter_base > (uint32)extent))
            return errAECorruptData;
        const uint32 attribute_base = sizeof *event + target_length + 8;
        if (attribute_base > (uint32)extent || parameter_base < attribute_base)
            return errAECorruptData;
        base = attributes ? attribute_base : parameter_base;
        if (attributes) {
            count = marker;
            limit = MIN((uint32)extent, parameter_base);
        }
    }

    info->key_p = marker != typeAEList;
    info->inline_desc_header_size = info->key_p ? sizeof(inline_key_desc_t) : sizeof(inline_desc_t);
    if (base > limit && (attributes || list || count))
        return errAECorruptData;
    if (count && count > (limit - base) / info->inline_desc_header_size)
        return errAECorruptData;
    info->count = count;
    info->count_p = attributes ? &ATTRIBUTE_COUNT_X(handle) : &PARAM_COUNT_X(handle);
    info->base_offset = base;
    info->end_offset = limit;
    return noErr;
}

static OSErr subdesc_extent(const char* bytes, const subdesc_info_t* info, int offset, int* size)
{
    const int header = info->inline_desc_header_size;
    if (offset > info->end_offset || info->end_offset - offset < header)
        return errAECorruptData;
    const inline_desc_t* entry = (const inline_desc_t*)(bytes + offset + (info->key_p ? 4 : 0));
    const uint32 length = CL(entry->size);
    if (length > (uint32)(info->end_offset - offset - header))
        return errAECorruptData;
    *size = header + (int)length;
    return noErr;
}

OSErr aggr_desc_get_addr(Handle handle, int index, boolean_t attributes, char** addr_return, int* size_return,
                         boolean_t create, boolean_t remove)
{
    subdesc_info_t info;
    OSErr status = get_subdesc_info(handle, &info, attributes);
    if (status)
        AE_RETURN_ERROR(status);
    if (!index && create)
        index = info.count + 1;
    if (index < 1 || index > info.count + create)
        AE_RETURN_ERROR(errAEIllegalIndex);

    char* bytes = (char*)STARH(handle);
    int offset = info.base_offset;
    for (int item = 1; item < index; ++item) {
        int size;
        status = subdesc_extent(bytes, &info, offset, &size);
        if (status)
            AE_RETURN_ERROR(status);
        offset += size;
    }

    int old_size = 0;
    if (index <= info.count) {
        status = subdesc_extent(bytes, &info, offset, &old_size);
        if (status)
            AE_RETURN_ERROR(status);
    }
    const int header = info.inline_desc_header_size;
    if (!create && !remove) {
        *addr_return = bytes + offset;
        *size_return = old_size - header;
        AE_RETURN_ERROR(noErr);
    }
    if (!remove && (!size_return || *size_return < 0 || *size_return > INT32_MAX - header))
        AE_RETURN_ERROR(paramErr);

    const Size old_extent = GetHandleSize(handle);
    const int padding = offset > old_extent ? offset - old_extent : 0;
    const int new_size = remove ? 0 : header + *size_return;
    const int64_t new_extent = (int64_t)old_extent + padding + new_size - old_size;
    if (new_extent > INT32_MAX)
        AE_RETURN_ERROR(memFullErr);
    const int trailing = old_extent + padding - offset - old_size;
    const int count_offset = (char*)info.count_p - bytes;

    if (new_extent > old_extent) {
        SetHandleSize(handle, (Size)new_extent);
        if (MemErr != CWC(noErr))
            AE_RETURN_ERROR(CW(MemErr));
        bytes = (char*)STARH(handle);
    }
    if (padding == 2) {
        const uint16 terminator = CWC(0x3b3b);
        memcpy(bytes + old_extent, &terminator, sizeof terminator);
    }
    if (trailing)
        memmove(bytes + offset + new_size, bytes + offset + old_size, trailing);
    if (new_extent < old_extent) {
        SetHandleSize(handle, (Size)new_extent);
        if (MemErr != CWC(noErr))
            AE_RETURN_ERROR(CW(MemErr));
        bytes = (char*)STARH(handle);
    }

    if (attributes)
        PARAM_OFFSET_X(handle) = CL(PARAM_OFFSET(handle) - old_size + new_size);
    const uint32 count = CL(info.count + (index > info.count) - remove);
    memcpy(bytes + count_offset, &count, sizeof count);
    if (!remove) {
        memset(bytes + offset, 0, new_size);
        inline_desc_t* entry = (inline_desc_t*)(bytes + offset + (info.key_p ? 4 : 0));
        entry->size = CL(*size_return);
        *addr_return = bytes + offset;
    }
    AE_RETURN_ERROR(noErr);
}

static boolean_t find_key_index(Handle handle, int32 keyword, boolean_t attributes, int* index_return)
{
    subdesc_info_t info;
    *index_return = -1;
    if (get_subdesc_info(handle, &info, attributes) || !info.key_p)
        return FALSE;
    const char* bytes = (const char*)STARH(handle);
    int offset = info.base_offset;
    for (int index = 1; index <= info.count; ++index) {
        int size;
        if (subdesc_extent(bytes, &info, offset, &size))
            return FALSE;
        const inline_key_desc_t* entry = (const inline_key_desc_t*)(bytes + offset);
        if (CL(entry->key) == keyword) {
            *index_return = index;
            return TRUE;
        }
        offset += size;
    }
    *index_return = info.count + 1;
    return FALSE;
}

static boolean_t aggr_put_nth_desc(Handle aggr_handle, int index, OSErr* out_failcode, descriptor_t* in_desc)
{
    Handle in_desc_data;
    DescType in_desc_type;
    inline_desc_t* inline_desc;
    int size;
    OSErr err;

    in_desc_data = DESC_DATA(in_desc);
    in_desc_type = DESC_TYPE(in_desc);
    size = in_desc_data ? GetHandleSize(in_desc_data) : 0;

    err = aggr_desc_get_addr(aggr_handle, index, FALSE, (char**)&inline_desc, &size, TRUE, FALSE);
    if (err != noErr) {
        *out_failcode = err;
        return FALSE;
    }

    inline_desc->type = CL(in_desc_type);
    if (size)
        memcpy(inline_desc->data, STARH(in_desc_data), size);

    *out_failcode = noErr;
    return TRUE;
}

static boolean_t aggr_get_nth_desc(Handle aggr_handle, int index, int32* out_keyword, descriptor_t* out_desc)
{
    char* addr;
    int size;
    OSErr err;

    err = aggr_desc_get_addr(aggr_handle, index, FALSE, &addr, &size, FALSE, FALSE);
    if (err != noErr)
        return FALSE;

    if (ATTRIBUTE_COUNT(aggr_handle) == typeAEList) {
        inline_desc_t* inline_out_desc;

        inline_out_desc = (inline_desc_t*)addr;

        if (out_keyword)
            *out_keyword = CLC(typeWildCard);
        LOCK_HANDLE_EXCURSION_1(aggr_handle, {
            err = AECreateDesc(CL(inline_out_desc->type), (Ptr)inline_out_desc->data, size, out_desc);
        });
        if (err != noErr)
            return FALSE;
    }
    else {
        inline_key_desc_t* inline_out_desc;

        inline_out_desc = (inline_key_desc_t*)addr;

        if (out_keyword)
            *out_keyword = inline_out_desc->key;
        LOCK_HANDLE_EXCURSION_1(aggr_handle, {
            err = AECreateDesc(CL(inline_out_desc->type), (Ptr)inline_out_desc->data, size, out_desc);
        });
        if (err != noErr)
            return FALSE;
    }

    return TRUE;
}

static boolean_t aggr_put_key_desc(Handle aggr_handle, int32 keyword, boolean_t attr_p, descriptor_t* in_desc)
{
    Handle in_desc_data;
    DescType in_desc_type;
    inline_key_desc_t* inline_key_desc;
    int size, index;
    OSErr err;

    /* #### test this */
    if (attr_p && (keyword == keyAddressAttr || keyword == keyEventClassAttr || keyword == keyEventIDAttr)) {
        gui_fatal("can't set builtin AE attribute");
    }

    in_desc_data = DESC_DATA(in_desc);
    in_desc_type = DESC_TYPE(in_desc);
    size = in_desc_data ? GetHandleSize(in_desc_data) : 0;

    find_key_index(aggr_handle, keyword, attr_p, &index);

    err = aggr_desc_get_addr(aggr_handle, index, attr_p, (char**)&inline_key_desc, &size, TRUE, FALSE);
    if (err != noErr)
        return FALSE;

    inline_key_desc->key = CL(keyword);
    inline_key_desc->type = CL(in_desc_type);
    if (size)
        memcpy(inline_key_desc->data, STARH(in_desc_data), size);

    return TRUE;
}

static descriptor_t* aggr_get_key_desc(Handle aggr_handle, int32 keyword, boolean_t attr_p, descriptor_t* out_desc)
{
    ae_header_t* event_data;
    inline_key_desc_t* inline_key_desc;
    int size;
    int index;
    OSErr err;

    if (attr_p) {
        /* #### stinking apple special-case bullshit */

        event_data = (ae_header_t*)STARH(aggr_handle);

        switch (keyword) {
        case keyAddressAttr: {
            inline_desc_t* target;

            target = &event_data->target;

            LOCK_HANDLE_EXCURSION_1(
                aggr_handle, { err = AECreateDesc(CL(target->type), (Ptr)target->data, CL(target->size), out_desc); });
            if (err != noErr)
                return NULL;
            return out_desc;
        }

        case keyEventClassAttr: {
            LOCK_HANDLE_EXCURSION_1(aggr_handle, {
                err = AECreateDesc(typeType, (Ptr)&event_data->event_class, sizeof event_data->event_class, out_desc);
            });
            if (err != noErr)
                return NULL;
            return out_desc;
        }

        case keyEventIDAttr: {
            LOCK_HANDLE_EXCURSION_1(aggr_handle, {
                err = AECreateDesc(typeType, (Ptr)&event_data->event_id, sizeof event_data->event_id, out_desc);
            });
            if (err != noErr)
                return NULL;
            return out_desc;
        }
        }
    }

    if (!find_key_index(aggr_handle, keyword, attr_p, &index))
        return NULL;

    err = aggr_desc_get_addr(aggr_handle, index, attr_p, (char**)&inline_key_desc, &size, FALSE, FALSE);
    if (err != noErr)
        return NULL;

    LOCK_HANDLE_EXCURSION_1(
        aggr_handle, { err = AECreateDesc(CL(inline_key_desc->type), (Ptr)inline_key_desc->data, size, out_desc); });
    if (err != noErr)
        return NULL;

    return out_desc;
}

static boolean_t aggr_delete_key_desc(Handle aggr_handle, int32 keyword, boolean_t attr_p)
{
    char* dummy_addr;
    int dummy_size;
    int index;
    OSErr err;

    /* #### test this */
    if (attr_p && (keyword == keyAddressAttr || keyword == keyEventClassAttr || keyword == keyEventIDAttr)) {
        gui_fatal("can't delete builtin AE attribute");
    }

    if (!find_key_index(aggr_handle, keyword, attr_p, &index))
        return FALSE;

    err = aggr_desc_get_addr(aggr_handle, index, attr_p, &dummy_addr, &dummy_size, FALSE, TRUE);
    if (err != noErr)
        return FALSE;
    else
        return TRUE;
}

static OSErr coerce_owned_descriptor(AEDesc* source, DescType type, AEDesc* output)
{
    const OSErr status = AECoerceDesc(source, type, output);
    if (status || DESC_DATA(source) != DESC_DATA(output))
        AEDisposeDesc(source);
    return status;
}

static OSErr read_owned_descriptor(AEDesc* source, DescType type, DescType* type_out, Ptr data,
                                   Size maximum, Size* size_out)
{
    AEDesc converted = {CLC(typeNull), {0}};
    const OSErr status = coerce_owned_descriptor(source, type, &converted);
    if (status)
        return status;
    const Handle handle = DESC_DATA(&converted);
    const Size size = handle ? GetHandleSize(handle) : 0;
    if (size < 0) {
        AEDisposeDesc(&converted);
        return errAECorruptData;
    }
    const Size copied = MIN(size, maximum);
    if (data && copied)
        memmove(data, STARH(handle), copied);
    if (type_out)
        *type_out = DESC_TYPE_X(&converted);
    if (size_out)
        *size_out = CL(copied);
    return AEDisposeDesc(&converted);
}

static OSErr size_owned_descriptor(AEDesc* source, DescType* type_out, Size* size_out)
{
    const Handle handle = DESC_DATA(source);
    const Size size = handle ? GetHandleSize(handle) : 0;
    if (size < 0) {
        AEDisposeDesc(source);
        return errAECorruptData;
    }
    *type_out = DESC_TYPE_X(source);
    *size_out = CL(size);
    return AEDisposeDesc(source);
}

/* apple events descriptor stuff */

P6(PUBLIC pascal trap, OSErr, AECreateAppleEvent, AEEventClass, event_class, AEEventID, event_id, AEAddressDesc*,
   target, int16, return_id, int32, transaction_id, AppleEvent*, evt_out)
{
    if (!target || !evt_out)
        AE_RETURN_ERROR(paramErr);
    const Handle target_data = DESC_DATA(target);
    const DescType target_type = DESC_TYPE(target);
    const Size target_size = target_data ? GetHandleSize(target_data) : 0;
    if (target_size < 0 || target_size > INT32_MAX - (Size)sizeof(ae_header_t) - 12)
        AE_RETURN_ERROR(paramErr);

    const Size size = sizeof(ae_header_t) + target_size + 10;
    Handle storage = NULL;
    if (target_data) {
        LOCK_HANDLE_EXCURSION_1(target_data, { storage = NewHandleClear(size); });
    }
    else
        storage = NewHandleClear(size);
    if (!storage)
        AE_RETURN_ERROR(memFullErr);

    ae_header_t* event_data = (ae_header_t*)STARH(storage);
    event_data->param_offset = CL(size + 2);
    event_data->event_class = CL(event_class);
    event_data->event_id = CL(event_id);
    event_data->target.size = CL(target_size);
    event_data->target.type = CL(target_type);
    if (target_size)
        memcpy(event_data->target.data, STARH(target_data), target_size);

    /* Retain the classic on-handle markers and the two-byte gap before parameters. */
    const uint32 marker[] = {TICKX("aevt"), CLC(0x00010001)};
    const uint16 terminator = CWC(0x3b3b);
    char* cursor = event_data->target.data + target_size;
    memcpy(cursor, marker, sizeof marker);
    memcpy(cursor + sizeof marker, &terminator, sizeof terminator);

    AppleEvent event = {CLC(typeAppleEvent), {0}};
    FIELD_ASSIGN_RAW(DESC_DATA_X(&event), RM(storage));
    OSErr status = noErr;
    if (return_id != -1) {
        uint16 encoded = CW(return_id);
        status = AEPutAttributePtr(&event, keyReturnIDAttr, TICK("shor"), (Ptr)&encoded, sizeof encoded);
    }
    if (!status && transaction_id) {
        uint32 encoded = CL(transaction_id);
        status = AEPutAttributePtr(&event, keyTransactionIDAttr, TICK("long"), (Ptr)&encoded, sizeof encoded);
    }
    if (status)
        DisposHandle(storage);
    else
        *evt_out = event;
    AE_RETURN_ERROR(status);
}

/* generic descriptor functions */

P4(PUBLIC pascal trap, OSErr, AECreateDesc, DescType, type, Ptr, data, Size, data_size, AEDesc*, desc_out)
{
    if (!desc_out || data_size < 0)
        AE_RETURN_ERROR(paramErr);
    Handle h = NewHandle(data_size);
    if (h == NULL)
        AE_RETURN_ERROR(memFullErr);

    if (data)
        memcpy(STARH(h), data, data_size);
    else {
        if (data_size != 0)
            warning_unexpected("NULL data, data_size = %d", data_size);
        memset(STARH(h), 0, data_size);
    }

    DESC_TYPE_X(desc_out) = CL(type);
    FIELD_ASSIGN_RAW(DESC_DATA_X(desc_out), RM(h));

    AE_RETURN_ERROR(noErr);
}

P1(PUBLIC pascal trap, OSErr, AEDisposeDesc, AEDesc*, desc)
{
    if (!desc)
        AE_RETURN_ERROR(paramErr);
    Handle handle = DESC_DATA(desc);
    if (handle)
        DisposHandle(handle);

    AE_RETURN_ERROR(noErr);
}

P2(PUBLIC pascal trap, OSErr, AEDuplicateDesc, AEDesc*, src, AEDesc*, dst)
{
    if (!src || !dst)
        AE_RETURN_ERROR(paramErr);
    if (src == dst)
        AE_RETURN_ERROR(noErr);
    const Handle src_data = DESC_DATA(src);
    if (!src_data)
        AE_RETURN_ERROR(AECreateDesc(DESC_TYPE(src), NULL, 0, dst));
    OSErr err;

    LOCK_HANDLE_EXCURSION_1(src_data,
                            { err = AECreateDesc(DESC_TYPE(src), STARH(src_data), GetHandleSize(src_data), dst); });
    AE_RETURN_ERROR(err);
}

/* descriptor functions for lists */

P4(PUBLIC pascal trap, OSErr, AECreateList, Ptr, list_elt_prefix, Size, list_elt_prefix_size, Boolean, is_record_p,
   AEDescList*, list_out)
{
    list_header_t header;
    DescType type;

    /* #### */
    gui_assert(!list_elt_prefix_size);

    type = is_record_p ? typeAERecord : typeAEList;

    memset(&header, '\000', sizeof header);

    header.attribute_count = CL(type);
    header.param_offset = CLC(0x18);

    AE_RETURN_ERROR(AECreateDesc(type, (Ptr)&header, sizeof header, list_out));
}

P2(PUBLIC pascal trap, OSErr, AECountItems, AEDescList*, list, int32*, count_out)
{
    subdesc_info_t info;
    Handle aggr_desc_h;
    OSErr err;

    aggr_desc_h = DESC_DATA(list);
    err = get_subdesc_info(aggr_desc_h, &info, FALSE);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    *count_out = CL(info.count);

    AE_RETURN_ERROR(noErr);
}

P5(PUBLIC pascal trap, OSErr, AEGetNthDesc, AEDescList*, list, int32, index, DescType, desired_type, AEKeyword*,
   keyword_out, AEDesc*, desc_out)
{
    if (!list || !desc_out)
        AE_RETURN_ERROR(paramErr);
    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_nth_desc(DESC_DATA(list), index, keyword_out, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(coerce_owned_descriptor(&descriptor, desired_type, desc_out));
}

P8(PUBLIC pascal trap, OSErr, AEGetNthPtr, AEDescList*, list, int32, index, DescType, desired_type, AEKeyword*,
   keyword_out, DescType*, type_out, Ptr, data, int32, max_size, Size*, size_out)
{
    if (!list || max_size < 0)
        AE_RETURN_ERROR(paramErr);
    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_nth_desc(DESC_DATA(list), index, keyword_out, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(read_owned_descriptor(&descriptor, desired_type, type_out, data, max_size, size_out));
}

P3(PUBLIC pascal trap, OSErr, AEPutDesc, AEDescList*, list, int32, index, AEDesc*, desc)
{
    OSErr retval = noErr;

    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);

    aggr_put_nth_desc(DESC_DATA(list), index, &retval, desc);
    AE_RETURN_ERROR(retval);
}

P5(PUBLIC pascal trap, OSErr, AEPutPtr, AEDescList*, list, int32, index, DescType, type, Ptr, data, Size, data_size)
{
    descriptor_t* desc;
    OSErr err, retval;

    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);

    desc = alloca(sizeof *desc);
    err = AECreateDesc(type, data, data_size, desc);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    aggr_put_nth_desc(DESC_DATA(list), index, &retval, desc);
    AEDisposeDesc(desc);

    AE_RETURN_ERROR(retval);
}

P2(PUBLIC pascal trap, OSErr, AEDeleteItem, AEDescList*, list, int32, index)
{
    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);

    AE_RETURN_ERROR(aggr_desc_get_addr(DESC_DATA(list), index, FALSE, NULL, NULL, FALSE, TRUE));
}

P4(PUBLIC pascal trap, OSErr, AESizeOfNthItem, AEDescList*, list, int32, index, DescType*, type_out, Size*, size_out)
{
    if (!list || !type_out || !size_out)
        AE_RETURN_ERROR(paramErr);
    if (!LIST_CLASS_P(list))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_nth_desc(DESC_DATA(list), index, NULL, &descriptor))
        AE_RETURN_ERROR(errAEIllegalIndex);
    AE_RETURN_ERROR(size_owned_descriptor(&descriptor, type_out, size_out));
}

/* descriptor functions for key pair records */

P4(PUBLIC pascal trap, OSErr, AEGetKeyDesc, AERecord*, record, AEKeyword, keyword, DescType, desired_type, AEDesc*,
   desc_out)
{
    if (!record || !desc_out)
        AE_RETURN_ERROR(paramErr);
    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(record), keyword, FALSE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(coerce_owned_descriptor(&descriptor, desired_type, desc_out));
}

P3(PUBLIC pascal trap, OSErr, AEPutKeyDesc, AERecord*, record, AEKeyword, keyword, AEDesc*, desc)
{
    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);

    if (aggr_put_key_desc(DESC_DATA(record), keyword, FALSE, desc))
        AE_RETURN_ERROR(noErr);
    else
        AE_RETURN_ERROR(memFullErr);
}

P7(PUBLIC pascal trap, OSErr, AEGetKeyPtr, AERecord*, record, AEKeyword, keyword, DescType, desired_type, DescType*,
   type_out, Ptr, data, Size, max_size, Size*, size_out)
{
    if (!record || max_size < 0)
        AE_RETURN_ERROR(paramErr);
    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(record), keyword, FALSE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(read_owned_descriptor(&descriptor, desired_type, type_out, data, max_size, size_out));
}

P5(PUBLIC pascal trap, OSErr, AEPutKeyPtr, AERecord*, record, AEKeyword, keyword, DescType, type, Ptr, data, Size,
   data_size)
{
    descriptor_t* desc;
    OSErr err, retval;

    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);

    desc = alloca(sizeof *desc);
    err = AECreateDesc(type, data, data_size, desc);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    if (aggr_put_key_desc(DESC_DATA(record), keyword, FALSE, desc))
        retval = noErr;
    else
        retval = memFullErr;
    AEDisposeDesc(desc);

    AE_RETURN_ERROR(retval);
}

P2(PUBLIC pascal trap, OSErr, AEDeleteKeyDesc, AERecord*, record, AEKeyword, keyword)
{
    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);

    if (!aggr_delete_key_desc(DESC_DATA(record), keyword, FALSE))
        AE_RETURN_ERROR(errAEDescNotFound);
    else
        AE_RETURN_ERROR(noErr);
}

P4(PUBLIC pascal trap, OSErr, AESizeOfKeyDesc, AERecord*, record, AEKeyword, keyword, DescType*, type_out, Size*,
   size_out)
{
    if (!record || !type_out || !size_out)
        AE_RETURN_ERROR(paramErr);
    if (!RECORD_CLASS_P(record))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(record), keyword, FALSE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(size_owned_descriptor(&descriptor, type_out, size_out));
}

/* descriptor functions for apple events */

P5(PUBLIC pascal trap, OSErr, AEPutAttributePtr, AppleEvent*, evt, AEKeyword, keyword, DescType, type, Ptr, data, Size,
   data_size)
{
    descriptor_t* desc;
    OSErr err, retval;

    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);

    desc = alloca(sizeof *desc);
    err = AECreateDesc(type, data, data_size, desc);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    if (aggr_put_key_desc(DESC_DATA(evt), keyword, TRUE, desc))
        retval = noErr;
    else
        retval = memFullErr;

    AEDisposeDesc(desc);
    AE_RETURN_ERROR(retval);
}

P3(PUBLIC pascal trap, OSErr, AEPutAttributeDesc, AppleEvent*, evt, AEKeyword, keyword, AEDesc*, desc)
{
    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);

    if (aggr_put_key_desc(DESC_DATA(evt), keyword, TRUE, desc))
        AE_RETURN_ERROR(noErr);
    else
        AE_RETURN_ERROR(memFullErr);
}

P4(PUBLIC pascal trap, OSErr, AEGetAttributeDesc, AppleEvent*, evt, AEKeyword, keyword, DescType, desired_type, AEDesc*,
   desc_out)
{
    if (!evt || !desc_out)
        AE_RETURN_ERROR(paramErr);
    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(evt), keyword, TRUE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(coerce_owned_descriptor(&descriptor, desired_type, desc_out));
}

P7(PUBLIC pascal trap, OSErr, AEGetAttributePtr, AppleEvent*, evt, AEKeyword, keyword, DescType, desired_type,
   DescType*, type_out, Ptr, data, Size, max_size, Size*, size_out)
{
    if (!evt || max_size < 0)
        AE_RETURN_ERROR(paramErr);
    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(evt), keyword, TRUE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(read_owned_descriptor(&descriptor, desired_type, type_out, data, max_size, size_out));
}

P2(PUBLIC pascal trap, OSErr, AEDeleteAttribute, AppleEvent*, evt, AEKeyword, keyword)
{
    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);

    if (!aggr_delete_key_desc(DESC_DATA(evt), keyword, TRUE))
        AE_RETURN_ERROR(errAEDescNotFound);
    else
        AE_RETURN_ERROR(noErr);
}

P4(PUBLIC pascal trap, OSErr, AESizeOfAttribute, AppleEvent*, evt, AEKeyword, keyword, DescType*, type_out, Size*,
   size_out)
{
    if (!evt || !type_out || !size_out)
        AE_RETURN_ERROR(paramErr);
    if (!APPLE_EVENT_CLASS_P(evt))
        AE_RETURN_ERROR(errAEWrongDataType);
    AEDesc descriptor;
    if (!aggr_get_key_desc(DESC_DATA(evt), keyword, TRUE, &descriptor))
        AE_RETURN_ERROR(errAEDescNotFound);
    AE_RETURN_ERROR(size_owned_descriptor(&descriptor, type_out, size_out));
}

/* parameter functions; these simply call the associated `record'
   functions */

/* they don't exist, since the param and record accessor traps use the
   same trap selectors */
