/*+===================================================================
  File:      contextual_menu.h

  Summary:   Tracks native contextual menu clients and selects local menu items.

  Classes:   None.

  Functions: Static ContextualMenu frame adapters.

  Origin:    Menus.h from Universal Interfaces 3.4.2.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_CONTEXTUAL_MENU_H
#define ROMAW_CARBON_CONTEXTUAL_MENU_H

enum { contextual_menu_unimplemented = -4 };

static ProcessSerialNumber contextual_menu_client;
static bool contextual_menu_initialized;

static int contextual_menu_saved(ROMlib_carbon_ppc_frame* call, const char* name, int32_t status)
{
    ROMlib_carbon_reference original;
    if (ROMlib_carbon_load_reference("ContextualMenu", name, &original))
        return ROMlib_carbon_invoke_frame(original.function, call);
    return menu_result(call, status);
}

static int carbon_InitContextualMenus(ROMlib_carbon_ppc_frame* call)
{
    const OSErr status = C_GetCurrentProcess(&contextual_menu_client);
    if (!status) {
        contextual_menu_initialized = true;
        ROMlib_carbon_reference original;
        if (ROMlib_carbon_probe_reference("ContextualMenu", "InitContextualMenus", &original) && original.function)
            return ROMlib_carbon_invoke_frame(original.function, call);
    }
    return menu_result(call, status);
}

static int carbon_ProcessIsContextualMenuClient(ROMlib_carbon_ppc_frame* call)
{
    const ProcessSerialNumber* input = call->words[0] ?
        ROMlib_carbon_try_guest_memory(call->words[0], sizeof *input, 0) : NULL;
    if (!input)
        return menu_result(call, 0);
    ProcessSerialNumber process = *input;
    ProcessSerialNumber client = contextual_menu_client;
    Boolean same = false;
    if (contextual_menu_initialized && !C_SameProcess(&process, &client, &same) && same)
        return menu_result(call, 1);
    return contextual_menu_saved(call, "ProcessIsContextualMenuClient", 0);
}

static int carbon_ContextualMenuSelect(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[3] || call->words[4] || call->words[5])
        return contextual_menu_saved(call, "ContextualMenuSelect", contextual_menu_unimplemented);
    const MenuHandle menu = carbon_menu_handle(call->words[0]);
    Byte* kind = font_output(call->words[6], 4);
    Byte* menu_id = font_output(call->words[7], 2);
    uint32_t item_address;
    if (call->stack > UINT32_MAX - 0x38 || !call->stack || !cfp_get(call->stack + 0x38, &item_address))
        return menu_result(call, paramErr);
    Byte* item = font_output(item_address, 2);
    if (!menu || !kind || !menu_id || !item)
        return menu_result(call, paramErr);
    const uint32_t point = call->words[1];
    const uint32_t selection = C_CountMItems(menu) ?
        C_PopUpMenuSelect(menu, (int16_t)(point >> 16), (int16_t)point, 0) : 0;
    const uint16_t selected_item = selection;
    font_store32(kind, selected_item != 0);
    font_store16(menu_id, selected_item ? selection >> 16 : 0);
    font_store16(item, selected_item);
    return menu_result(call, noErr);
}

#endif
