/*+===================================================================
  File:      AE_hdlr.c

  Summary:   Implements ae hdlr support for Macintosh AppleEvent handling.

  Classes:   None.

  Functions: AE_init, AE_reinit, hdlr_table_elt

  Origin:    Existing repository source in executor/src/appleevents; original attribution and provenance comments are
             preserved below.

  Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
===================================================================+*/

/* Copyright 1986, 1989, 1990, 1995 by Abacus Research and
 * Development, Inc.  All rights reserved.
 */

#include "rsys/common.h"

#include "AppleEvents.h"
#include "MemoryMgr.h"
#include "SegmentLdr.h"

#include "rsys/system_error.h"
#include "rsys/mman.h"

#define hdlr_table(system_p, class)                                                               \
    ({                                                                                            \
        AE_info_t* info;                                                                          \
        AE_zone_tables_h zone_tables;                                                             \
                                                                                                  \
        info = MR(AE_info);                                                                       \
                                                                                                  \
        zone_tables = ((system_p) ? PPR(info->system_zone_tables) : PPR(info->appl_zone_tables)); \
                                                                                                  \
        HxP(zone_tables, class##_hdlr_table);                                                     \
    })

void AE_init(void)
{
    AE_info_t* info;
    OSErr err;

    info = (AE_info_t*)NewPtrSysClear(sizeof *info);
    /* Keep the partial record's version zero, but publish its actual byte
     extent. System libraries use this header when extending ExpandMem. */
    info->size = CL(sizeof *info);
    FIELD_ASSIGN_RAW(/* Classic boot reserves 64 KB for Finder/Process Manager system allocations.
     A zero value underflows Finder's reserve-minus-4-KB admission check. */
                     info->min_system_heap_free, CLC(64 * 1024));

    ZONE_SAVE_EXCURSION(SysZone, {
        AE_zone_tables_h zone_tables;

        zone_tables = (AE_zone_tables_h)NewHandleClear(sizeof(AE_zone_tables_t));

        LOCK_HANDLE_EXCURSION_1(zone_tables, {
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, event_hdlr_table));
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, coercion_hdlr_table));
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, special_hdlr_table));
        });
        PP_ASSIGN(info->system_zone_tables, zone_tables);
    });

    HIDDEN_RAW_SET(AE_info_H, RM(info));
}

void AE_reinit(void)
{
    ROMlib_ae_dispatch_reinit();
    ROMlib_ae_object_reinit();
    AE_info_t* info;
    OSErr err;

    FIELD_ASSIGN_RAW(info, MR(AE_info));

    ZONE_SAVE_EXCURSION(ApplZone, {
        AE_zone_tables_h zone_tables;

        zone_tables = (AE_zone_tables_h)NewHandleClear(sizeof(AE_zone_tables_t));

        LOCK_HANDLE_EXCURSION_1(zone_tables, {
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, event_hdlr_table));
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, coercion_hdlr_table));
            err = _AE_hdlr_table_alloc(16, 0x80008, 0,
                                       /* #### */
                                       FALSE, &HxX(zone_tables, special_hdlr_table));
        });
        PP_ASSIGN(info->appl_zone_tables, zone_tables);
    });
}

OSErr hdlr_table_elt(AE_hdlr_table_h table, AE_hdlr_selector_t* selector, AE_hdlr_t* hdlr, boolean_t create_p,
                     AE_hdlr_table_elt_t** retval)
{
    AE_hdlr_table_elt_t *elts, *elt;
    int32 n_elts, elt_index;

    if (!table || !STARH(table))
        AE_RETURN_ERROR(create_p ? paramErr : errAEHandlerNotFound);
    elts = AE_TABLE_ELTS(table);
    n_elts = AE_TABLE_N_ELTS(table);

    for (elt_index = 0; elt_index < n_elts; elt_index++) {
        elt = &elts[elt_index];

        if ((hdlr == NULL || PP_RAW(hdlr->fn) == PP_RAW(elt->hdlr.fn)) && elt->selector.sel0 == selector->sel0 &&
            elt->selector.sel1 == selector->sel1) {
            *retval = elt;
            AE_RETURN_ERROR(noErr);
        }
    }

    if (create_p) {
        const Size capacity = sizeof(AE_hdlr_table_t) + (++n_elts) * sizeof(AE_hdlr_table_elt_t);
        SetHandleSize((Handle)table, capacity);
        if (MemErr != CWC(noErr))
            AE_RETURN_ERROR(CW(MemErr));

        AE_TABLE_N_ELTS_X(table) = CL(n_elts);
        AE_TABLE_N_ALLOCATED_BYTES_X(table) = CL(capacity);
        elts = AE_TABLE_ELTS(table);
        elt = &elts[n_elts - 1];

        elt->pad_1 = CLC(-1);
        elt->selector = *selector;
        elt->pad_2 = CLC(-1);

        *retval = elt;
        AE_RETURN_ERROR(noErr);
    }

    AE_RETURN_ERROR(errAEHandlerNotFound);
}

P5(PUBLIC pascal trap, OSErr, _AE_hdlr_table_alloc, int32, unknown_1, int32, unknown_2, int32, unknown_3, int8,
   unknown_p, HIDDEN_AE_hdlr_table_h*, table_return)
{
    AE_hdlr_table_h table;

    if (!table_return)
        AE_RETURN_ERROR(paramErr);
    HIDDEN_RAW_SET(*table_return, 0);
    /* This is the fixed eight-byte key/value representation used by the
       native Apple Event handler tables. */
    if (unknown_1 < 0 || unknown_2 != 0x80008 || unknown_3)
        AE_RETURN_ERROR(paramErr);
    (void)unknown_p;
    table = (AE_hdlr_table_h)NewHandleClear(sizeof(AE_hdlr_table_t));
    if (MemErr != CWC(noErr))
        AE_RETURN_ERROR(CW(MemErr));

    AE_TABLE_N_ALLOCATED_BYTES_X(table) = CLC(sizeof(AE_hdlr_table_t));
    AE_TABLE_N_ELTS_X(table) = CLC(0);

    HIDDEN_RAW_SET(*table_return, RM(table));
    AE_RETURN_ERROR(noErr);
}

P3(PUBLIC pascal trap, OSErr, _AE_hdlr_delete, AE_hdlr_table_h, table, int32, unknown_1, AE_hdlr_selector_t*, selector)
{
    AE_hdlr_table_elt_t *elt, *elts;
    int n_elts, elt_offset;
    OSErr err;

    gui_assert(unknown_1 == 0);

    err = hdlr_table_elt(table, selector, NULL, FALSE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    elts = AE_TABLE_ELTS(table);
    n_elts = AE_TABLE_N_ELTS(table);
    elt_offset = elt - elts;

    memmove(&elts[elt_offset], &elts[elt_offset + 1], (n_elts - elt_offset - 1) * sizeof *elts);

    AE_TABLE_N_ELTS_X(table) = CL(n_elts - 1);

    AE_RETURN_ERROR(noErr);
}

P4(PUBLIC pascal trap, OSErr, _AE_hdlr_lookup, AE_hdlr_table_h, table, int32, unknown_1, AE_hdlr_selector_t*, selector,
   AE_hdlr_t*, hdlr_return)
{
    AE_hdlr_table_elt_t* elt;
    OSErr err;

    gui_assert(unknown_1 == 0);

    err = hdlr_table_elt(table, selector, NULL, FALSE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    *hdlr_return = elt->hdlr;
    AE_RETURN_ERROR(noErr);
}

static OSErr ae_write_hash_entry(AE_hdlr_table_h table, int32 allocator, AE_hdlr_selector_t* selector,
                                 AE_hdlr_t* value, bool replace)
{
    if (!table || !STARH(table) || allocator || !selector || !value)
        return paramErr;

    AE_hdlr_table_elt_t* entry;
    OSErr status = hdlr_table_elt(table, selector, NULL, FALSE, &entry);
    if (!status && !replace)
        return -1722; /* Pack8 reports an existing key to AEAddKeyEntry. */
    if (status == errAEHandlerNotFound) {
        const AE_hdlr_selector_t key = *selector;
        const AE_hdlr_t data = *value;
        AE_hdlr_selector_t insertion = key;
        status = hdlr_table_elt(table, &insertion, NULL, TRUE, &entry);
        if (!status)
            entry->hdlr = data;
    }
    else if (!status) {
        entry->hdlr = *value;
    }
    return status;
}

P4(PUBLIC pascal trap, OSErr, _AE_hdlr_install, AE_hdlr_table_h, table, int32, allocator, AE_hdlr_selector_t*, selector,
   AE_hdlr_t*, value)
{
    AE_RETURN_ERROR(ae_write_hash_entry(table, allocator, selector, value, true));
}

P4(PUBLIC pascal trap, OSErr, _AE_hdlr_add, AE_hdlr_table_h, table, int32, allocator, AE_hdlr_selector_t*, selector,
   AE_hdlr_t*, value)
{
    AE_RETURN_ERROR(ae_write_hash_entry(table, allocator, selector, value, false));
}

P2(PUBLIC pascal trap, OSErr, _AE_hdlr_dispose, HIDDEN_AE_hdlr_table_h*, slot, int32, allocator)
{
    if (!slot || allocator)
        AE_RETURN_ERROR(paramErr);
    AE_hdlr_table_h table = HIDDEN_RAW(*slot) ? PPR((*slot)) : NULL;
    HIDDEN_RAW_SET(*slot, 0);
    if (table)
        DisposHandle((Handle)table);
    AE_RETURN_ERROR(table ? CW(MemErr) : noErr);
}

P5(PUBLIC pascal trap, OSErr, _AE_hdlr_key_at_value, AE_hdlr_table_h, table, int32, allocator,
   AE_hdlr_selector_t*, key, AE_hdlr_t*, value, int32, length)
{
    if (!table || !STARH(table) || allocator || !key || !value || length > (int32)sizeof(*value))
        AE_RETURN_ERROR(paramErr);
    const size_t bytes = length > 0 ? (size_t)length : sizeof(*value);
    const AE_hdlr_table_elt_t* entries = AE_TABLE_ELTS(table);
    const int32 count = AE_TABLE_N_ELTS(table);
    for (int32 i = 0; i < count; ++i) {
        if (!memcmp(&entries[i].hdlr, value, bytes)) {
            *key = entries[i].selector;
            AE_RETURN_ERROR(noErr);
        }
    }
    key->sel0 = 0;
    AE_RETURN_ERROR(-1723); /* No matching value in the Pack8 hash table. */
}

boolean_t application_accepts_open_app_aevt_p;

P5(PUBLIC pascal trap, OSErr, AEInstallEventHandler, AEEventClass, event_class, AEEventID, event_id,
   EventHandlerProcPtr, hdlr_fn, int32, refcon, Boolean, system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    AE_hdlr_t hdlr;
    OSErr err;

    if (hdlr_fn == NULL)
        AE_RETURN_ERROR(paramErr);

    table = hdlr_table(system_handler_p, event);

    selector.sel0 = CL(event_class);
    selector.sel1 = CL(event_id);

    FIELD_ASSIGN_RAW(hdlr.fn, RM(hdlr_fn));
    hdlr.refcon = CL(refcon);

    err = hdlr_table_elt(table, &selector, &hdlr, TRUE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    elt->hdlr = hdlr;

    /* hack because various applications complain if they get sent
     an open application event and don't have a handler for it */
    application_accepts_open_app_aevt_p = TRUE;

    AE_RETURN_ERROR(noErr);
}

/* event handler functions */

static void dummy(void)
{
}

P5(PUBLIC pascal trap, OSErr, AEGetEventHandler, AEEventClass, event_class, AEEventID, event_id, HIDDEN_ProcPtr*, hdlr,
   int32*, refcon, Boolean, system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    OSErr err;

#if 1
    if (event_class == TICK("go b") && event_id == TICK("ears"))
        system_error("This application appears to be using AppleEvents in "
                     "a way that is not currently supported under ROMAW.  "
                     "You may try to continue, but in all likelihood ROMAW "
                     "will soon crash because of this incompatibility.",
                     0, "Exit", "Continue", NULL, C_ExitToShell, dummy, NULL);
#endif

    table = hdlr_table(system_handler_p, event);

    selector.sel0 = CL(event_class);
    selector.sel1 = CL(event_id);

    err = hdlr_table_elt(table, &selector, NULL, FALSE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    HIDDEN_RAW_SET(*hdlr, PP_RAW(elt->hdlr.fn));
    *refcon = elt->hdlr.refcon;

    /* hack because various applications complain if they get sent
     an open application event and don't have a handler for it */
    application_accepts_open_app_aevt_p = TRUE;

    AE_RETURN_ERROR(noErr);
}

P4(PUBLIC pascal trap, OSErr, AERemoveEventHandler, AEEventClass, event_class, AEEventID, event_id, EventHandlerProcPtr,
   hdlr, Boolean, system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_selector_t selector;

    table = hdlr_table(system_handler_p, event);

    selector.sel0 = CL(event_class);
    selector.sel1 = CL(event_id);

    /* #### fail if `hdlr' is not the currently installed handler? */
    AE_RETURN_ERROR(_AE_hdlr_delete(table, 0, &selector));
}

/* coercion handler functions */

P6(PUBLIC pascal trap, OSErr, AEInstallCoercionHandler, DescType, from_type, DescType, to_type, ProcPtr, hdlr_fn, int32,
   refcon, Boolean, from_type_is_desc_p, Boolean, system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    AE_hdlr_t hdlr;
    OSErr err;

    if (hdlr_fn == NULL)
        AE_RETURN_ERROR(paramErr);

    table = hdlr_table(system_handler_p, coercion);

    selector.sel0 = CL(from_type);
    selector.sel1 = CL(to_type);

    PP_RAW(hdlr.fn) = RM(hdlr_fn);
    hdlr.refcon = CL(refcon);

    err = hdlr_table_elt(table, &selector, &hdlr, TRUE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    elt->hdlr = hdlr;

    /* Coercion entries use the trailing flag word to distinguish callbacks. */
    elt->pad_2 = CL(from_type_is_desc_p ? 1 : 0);

    AE_RETURN_ERROR(noErr);
}

P6(PUBLIC pascal trap, OSErr, AEGetCoercionHandler, DescType, from_type, DescType, to_type, HIDDEN_ProcPtr*, hdlr_out,
   int32*, refcon_out, Boolean*, from_type_is_desc_p_out, Boolean, system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    OSErr err;

    table = hdlr_table(system_handler_p, coercion);

    selector.sel0 = CL(from_type);
    selector.sel1 = CL(to_type);

    err = hdlr_table_elt(table, &selector, NULL, FALSE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    HIDDEN_RAW_SET(*hdlr_out, PP_RAW(elt->hdlr.fn));
    *refcon_out = elt->hdlr.refcon;

    *from_type_is_desc_p_out = elt->pad_2 == CLC(1);

    AE_RETURN_ERROR(noErr);
}

P4(PUBLIC pascal trap, OSErr, AERemoveCoercionHandler, DescType, from_type, DescType, to_type, ProcPtr, hdlr, Boolean,
   system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_selector_t selector;

    table = hdlr_table(system_handler_p, coercion);

    selector.sel0 = from_type;
    selector.sel1 = to_type;

    /* #### fail if `hdlr' is not the currently installed handler? */
    AE_RETURN_ERROR(_AE_hdlr_delete(table, 0, &selector));
}

/* special handler functions */

#define k_special_sel1 (T('\000', '\000', '\000', '\000'))

ProcPtr AE_OSL_select_fn;

P3(PUBLIC pascal trap, OSErr, AEInstallSpecialHandler, AEKeyword, function_class, ProcPtr, hdlr_fn, Boolean,
   system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    AE_hdlr_t hdlr;
    OSErr err;

    if (hdlr_fn == NULL)
        AE_RETURN_ERROR(paramErr);

    /* #### OSL internal */
    if (function_class == keySelectProc) {
        AE_OSL_select_fn = (ProcPtr)US_TO_SYN68K((uintptr_t)hdlr_fn);
        AE_RETURN_ERROR(noErr);
    }

    table = hdlr_table(system_handler_p, special);

    selector.sel0 = CL(function_class);
    selector.sel1 = CL(k_special_sel1);

    PP_RAW(hdlr.fn) = RM(hdlr_fn);
    hdlr.refcon = CL(-1);

    err = hdlr_table_elt(table, &selector, &hdlr, TRUE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    elt->hdlr = hdlr;

    AE_RETURN_ERROR(noErr);
}

P3(PUBLIC pascal trap, OSErr, AEGetSpecialHandler, AEKeyword, function_class, HIDDEN_ProcPtr*, hdlr_out, Boolean,
   system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_table_elt_t* elt;
    AE_hdlr_selector_t selector;
    OSErr err;

    table = hdlr_table(system_handler_p, special);

    selector.sel0 = CL(function_class);
    selector.sel1 = CL(k_special_sel1);

    err = hdlr_table_elt(table, &selector, NULL, FALSE, &elt);
    if (err != noErr)
        AE_RETURN_ERROR(err);

    /* warning: `elt' is a pointer into an unlocked handle */
    HIDDEN_RAW_SET(*hdlr_out, PP_RAW(elt->hdlr.fn));

    AE_RETURN_ERROR(noErr);
}

P3(PUBLIC pascal trap, OSErr, AERemoveSpecialHandler, AEKeyword, function_class, ProcPtr, hdlr, Boolean,
   system_handler_p)
{
    AE_hdlr_table_h table;
    AE_hdlr_selector_t selector;

    table = hdlr_table(system_handler_p, special);

    selector.sel0 = CL(function_class);
    selector.sel1 = CL(k_special_sel1);

    /* #### fail if `hdlr' is not the currently installed handler? */
    AE_RETURN_ERROR(_AE_hdlr_delete(table, 0, &selector));
}
