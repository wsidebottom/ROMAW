/*+===================================================================
  File:      menus_companion.h

  Summary:   Native System 9 MenusLib companion entry bodies.

  Classes:   None.

  Functions: Private MenusLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 MenusLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_MENUS_COMPANION_H
#define ROMAW_CARBON_MENUS_COMPANION_H

static int menus_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                     ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("MenusLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x162a4 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0x2104)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int menus_companion_aux(const ROMlib_carbon_reference* reference, uint32 menu, uint32* auxiliary)
{
    *auxiliary = 0;
    return !menu || cfp_private(reference, 0x500, &menu, 1, auxiliary);
}

static int carbon_menus_SetMenuBarSkipDrawCount(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetMenuBarSkipDrawCount", 0x1aa4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    return cfp_write(US_TO_SYN68K(reference.toc) + 0x620, call->words[0]);
}

static int carbon_menus_GetMenuFont(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuFont", 0x9a04, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 auxiliary;
    const uint32 font_output = call->words[1], size_output = call->words[2];
    if (!menus_companion_aux(&reference, call->words[0], &auxiliary))
        return 0;
    call->words[0] = auxiliary ? noErr : (uint32)paramErr;
    if (!auxiliary)
        return 1;
    uint16 font, size;
    return (!font_output ||
            (toolbox_utils_read_half(auxiliary + 0x14, &font) && toolbox_utils_write_half(font_output, font))) &&
           (!size_output ||
            (toolbox_utils_read_half(auxiliary + 0x16, &size) && toolbox_utils_write_half(size_output, size)));
}

static int carbon_menus_SetMenuFont(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetMenuFont", 0x9a90, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 menu = call->words[0];
    const uint16 font = (uint16)call->words[1], size = (uint16)call->words[2];
    call->words[0] = (uint32)paramErr;
    if (!menu || (size && (size < 9 || size > 24)))
        return 1;
    uint32 auxiliary;
    if (!menus_companion_aux(&reference, menu, &auxiliary))
        return 0;
    if (!auxiliary)
        return 1;
    if (font) {
        _Alignas(16) Str255 font_name = {0};
        const uint32 arguments[] = {(uint32)(int32)(int16)font, US_TO_SYN68K(font_name)};
        if (!cfp_private(&reference, 0x153b4, arguments, NELEM(arguments), NULL))
            return 0;
        if (!font_name[0])
            return 1;
    }
    if (!toolbox_utils_write_half(auxiliary + 0x14, font) || !toolbox_utils_write_half(auxiliary + 0x16, size) ||
        !cfp_private(&reference, 0x2e68, &menu, 1, NULL))
        return 0;
    call->words[0] = noErr;
    return 1;
}

static int carbon_menus_GetMenuExcludesMarkColumn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuExcludesMarkColumn", 0x9b88, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    uint32 auxiliary;
    Byte excluded = 0;
    if (!menus_companion_aux(&reference, call->words[0], &auxiliary) ||
        (auxiliary && !toolbox_utils_read_byte(auxiliary + 0x18, &excluded)))
        return 0;
    call->words[0] = excluded;
    return 1;
}

static int carbon_menus_SetMenuExcludesMarkColumn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetMenuExcludesMarkColumn", 0x9bec, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 menu = call->words[0];
    uint32 auxiliary;
    if (!menus_companion_aux(&reference, menu, &auxiliary))
        return 0;
    if (auxiliary) {
        Byte* excluded = ROMlib_carbon_guest_memory(auxiliary + 0x18, 1, 1);
        if (!excluded)
            return 0;
        *excluded = (Byte)call->words[1];
        if (!cfp_private(&reference, 0x2e68, &menu, 1, NULL))
            return 0;
    }
    call->words[0] = noErr;
    return 1;
}

typedef enum menus_companion_property_operation {
    companion_menu_property_read,
    companion_menu_property_size,
    companion_menu_property_write,
    companion_menu_property_remove,
    companion_menu_property_attributes,
    companion_menu_property_change_attributes,
} menus_companion_property_operation;

static int menus_companion_property(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                    menus_companion_property_operation operation, bool system_property)
{
    const uint32 system_creator = 0x6d616373; /* 'macs' */
    const uint32 menu = call->words[0], item = call->words[1];
    uint32 arguments[7] = {menu, item, system_creator};
    if (system_property)
        memcpy(arguments + 3, call->words + 2, 4 * sizeof(uint32));
    else {
        if (call->words[2] == system_creator) {
            call->words[0] = (uint32)-0x15e3;
            return 1;
        }
        memcpy(arguments + 2, call->words + 2, 5 * sizeof(uint32));
    }

    const bool write = operation == companion_menu_property_write;
    const uint32 creator = arguments[2], tag = arguments[3];
    const uint32 extra = arguments[4], output = arguments[5], buffer = arguments[6];
    uint32 auxiliary;
    if (!menus_companion_aux(reference, menu, &auxiliary))
        return 0;
    call->words[0] = (uint32)paramErr;
    if (!auxiliary || (operation == companion_menu_property_read && !buffer) ||
        ((operation == companion_menu_property_size || operation == companion_menu_property_attributes) && !extra) ||
        (write && !output))
        return 1;
    uint32 count;
    if (!cfp_private(reference, 0x1446c, &menu, 1, &count))
        return 0;
    if ((int32)(uint16)item > (int16)count)
        return 1;

    const uint32 lookup[] = {auxiliary, item, write};
    uint32 collection;
    if (!cfp_private(reference, 0x59f0, lookup, NELEM(lookup), &collection))
        return 0;
    call->words[0] = write ? (uint32)memFullErr : (uint32)-0x15e4;
    if (!collection)
        return 1;

    _Alignas(4) uint32 scratch = CL(extra);
    const uint32 scratch_address = US_TO_SYN68K(&scratch);
    uint32 status;
    switch (operation) {
    case companion_menu_property_read: {
        const uint32 get[] = {collection, creator, tag, scratch_address, buffer};
        if (!cfp_private(reference, 0x1539c, get, NELEM(get), &status))
            return 0;
        if (!(int16)status && output && !cfp_write(output, CL(scratch)))
            return 0;
        break;
    }
    case companion_menu_property_size: {
        const uint32 get[] = {collection, creator, tag, extra, 0};
        if (!cfp_private(reference, 0x1539c, get, NELEM(get), &status))
            return 0;
        break;
    }
    case companion_menu_property_write: {
        const uint32 set[] = {collection, creator, tag, extra, output};
        if (!cfp_private(reference, 0x15384, set, NELEM(set), &status))
            return 0;
        break;
    }
    case companion_menu_property_remove: {
        const uint32 remove[] = {collection, creator, tag};
        if (!cfp_private(reference, 0x1536c, remove, NELEM(remove), &status))
            return 0;
        break;
    }
    case companion_menu_property_attributes: {
        const uint32 get[] = {collection, creator, tag, 0, 0, scratch_address};
        if (!cfp_private(reference, 0x15354, get, NELEM(get), &status))
            return 0;
        if (!(int16)status && !cfp_write(extra, (CL(scratch) & UINT32_C(0x40000000)) != 0))
            return 0;
        break;
    }
    case companion_menu_property_change_attributes: {
        const uint32 set_mask = (extra & 1) ? UINT32_C(0x40000000) : 0;
        const uint32 clear_mask = (output & 1) ? UINT32_C(0x40000000) : 0;
        const uint32 set[] = {collection, creator, tag, set_mask, set_mask};
        const uint32 clear[] = {collection, creator, tag, clear_mask, 0};
        if (!cfp_private(reference, 0x1533c, set, NELEM(set), &status) ||
            (!(int16)status && !cfp_private(reference, 0x1533c, clear, NELEM(clear), &status)))
            return 0;
        break;
    }
    }
    const int16 result = (int16)status;
    const bool missing =
        result &&
        (operation == companion_menu_property_read || operation == companion_menu_property_size ||
         operation == companion_menu_property_remove ||
         ((operation == companion_menu_property_attributes || operation == companion_menu_property_change_attributes) &&
          result == -0x1677));
    call->words[0] = missing ? (uint32)-0x15e4 : (uint32)(int32)result;
    return 1;
}

static int menus_companion_item(const ROMlib_carbon_reference* reference, uint32 menu, uint32 index, bool create,
                                uint32* item)
{
    _Alignas(4) uint32 address = 0;
    const uint32 arguments[] = {menu, index, US_TO_SYN68K(&address), create};
    uint32 status;
    if (!cfp_private(reference, 0x46e8, arguments, NELEM(arguments), &status))
        return 0;
    *item = status ? 0 : CL(address);
    return 1;
}

static int menus_companion_item_flags(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                      uint32 mask, bool enable, bool icon)
{
    const uint32 menu = call->words[0], index = call->words[1];
    const uint16 item_number = (uint16)index;
    if (item_number > 0x7fff || (icon && !item_number))
        return 1;
    if (!icon && item_number <= 31) {
        uint32 record, bits;
        const uint32 bit = UINT32_C(1) << item_number;
        if (!cfp_get(menu, &record) || !cfp_get(record + 0xa, &bits) ||
            !cfp_write(record + 0xa, enable ? bits | bit : bits & ~bit))
            return 0;
    }
    if (!item_number)
        return 1;
    uint32 item, flags;
    if (!menus_companion_item(reference, menu, index, true, &item))
        return 0;
    if (!item)
        return 1;
    if (!cfp_get(item + 0x1e, &flags) || !cfp_write(item + 0x1e, enable ? flags | mask : flags & ~mask))
        return 0;
    return icon || cfp_private(reference, 0x1114, &menu, 1, NULL);
}

static int carbon_menus_GetMenuItemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemProperty", 0x50a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_read, false);
}

static int carbon_menus_GetMenuItemSystemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemSystemProperty", 0x523c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_read, true);
}

static int carbon_menus_GetMenuItemPropertySize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemPropertySize", 0x50e8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_size, false);
}

static int carbon_menus_GetMenuItemSystemPropertySize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemSystemPropertySize", 0x5280, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_size, true);
}

static int carbon_menus_SetMenuItemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetMenuItemProperty", 0x512c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_write, false);
}

static int carbon_menus_SetMenuItemSystemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetMenuItemSystemProperty", 0x52b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_write, true);
}

static int carbon_menus_RemoveMenuItemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("RemoveMenuItemProperty", 0x5170, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_remove, false);
}

static int carbon_menus_RemoveMenuItemSystemProperty(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("RemoveMenuItemSystemProperty", 0x52f0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_remove, true);
}

static int carbon_menus_GetMenuItemPropertyAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemPropertyAttributes", 0x51b4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_attributes, false);
}

static int carbon_menus_GetMenuItemSystemPropertyAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("GetMenuItemSystemPropertyAttributes", 0x531c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_attributes, true);
}

static int carbon_menus_ChangeMenuItemPropertyAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("ChangeMenuItemPropertyAttributes", 0x51f8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_change_attributes, false);
}

static int carbon_menus_ChangeMenuItemSystemPropertyAttributes(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition =
        menus_companion_reference("ChangeMenuItemSystemPropertyAttributes", 0x5350, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_property(&reference, call, companion_menu_property_change_attributes, true);
}

static int carbon_menus_EnableMenuItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("EnableMenuItem", 0x2e80, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_item_flags(&reference, call, 1, true, false);
}

static int carbon_menus_DisableMenuItem(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("DisableMenuItem", 0x2f5c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_item_flags(&reference, call, 1, false, false);
}

static int carbon_menus_EnableMenuItemIcon(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("EnableMenuItemIcon", 0x3170, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_item_flags(&reference, call, 2, true, true);
}

static int carbon_menus_DisableMenuItemIcon(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("DisableMenuItemIcon", 0x31d4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_item_flags(&reference, call, 2, false, true);
}

static int carbon_menus_IsMenuItemIconEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("IsMenuItemIconEnabled", 0x3238, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 item, flags = 0;
    if (!menus_companion_item(&reference, call->words[0], call->words[1], false, &item) ||
        (item && !cfp_get(item + 0x1e, &flags)))
        return 0;
    call->words[0] = (flags & 2) != 0;
    return 1;
}

static int carbon_menus_IsMenuItemEnabled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("IsMenuItemEnabled", 0x3038, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 menu = call->words[0], index = call->words[1];
    const uint16 number = (uint16)index;
    uint32 record, bits;
    if (!cfp_get(menu, &record) || !cfp_get(record + 0xa, &bits))
        return 0;
    bool enabled = number <= 31 && (bits & (UINT32_C(1) << number));
    if (number) {
        uint32 item, flags;
        if (!menus_companion_item(&reference, menu, index, false, &item))
            return 0;
        if (item) {
            if (!cfp_get(item + 0x1e, &flags))
                return 0;
            enabled = enabled || (flags & 1);
        }
        else if (number > 31) {
            call->words[0] = bits & 1;
            return 1;
        }
    }
    if (enabled) {
        uint32 state;
        if (!cfp_private(&reference, 0x13a64, &menu, 1, &state) || !cfp_private(&reference, 0x13a7c, &menu, 1, NULL))
            return 0;
        _Alignas(4) uint32 pointer = 0;
        uint32 found;
        const int fetched = cfp_get(menu, &record);
        const uint32 lookup[] = {record, index, 0, US_TO_SYN68K(&pointer)};
        int ok = fetched && cfp_private(&reference, 0x5f68, lookup, NELEM(lookup), &found);
        if (ok && (Byte)found) {
            Byte length, character = 0;
            const uint32 address = CL(pointer);
            ok = toolbox_utils_read_byte(address, &length) &&
                 (length != 1 || toolbox_utils_read_byte(address + 1, &character));
            if (ok && length == 1 && character == '-')
                enabled = false;
        }
        const uint32 restore[] = {menu, state};
        if (!cfp_private(&reference, 0x146dc, restore, NELEM(restore), NULL) || !ok)
            return 0;
    }
    call->words[0] = enabled;
    return 1;
}

static int menus_companion_invalidate_size(uint32 menu)
{
    uint32 record;
    return cfp_get(menu, &record) && toolbox_utils_write_half(record + 2, UINT16_MAX) &&
           toolbox_utils_write_half(record + 4, UINT16_MAX);
}

static int menus_companion_insert_text(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                       bool append)
{
    const uint32 menu = call->words[0], title = call->words[1];
    const int16 position = append ? INT16_MAX : (int16)call->words[2];
    call->words[0] = (uint32)paramErr;
    if (!menu || !title)
        return 1;
    _Alignas(4) uint16 first = CW((uint16)position);
    const uint32 prepare[] = {menu, (uint32)(int32)position, US_TO_SYN68K(&first)};
    uint32 count;
    if (!cfp_private(reference, 0x6294, prepare, NELEM(prepare), &count))
        return 0;
    if ((uint16)count) {
        _Alignas(4) uint32 defaults = 0;
        const uint32 insert[] = {menu, (uint32)(int32)(int16)CW(first), count, title, US_TO_SYN68K(&defaults), 1};
        if (!cfp_private(reference, 0x60fc, insert, NELEM(insert), NULL) || !menus_companion_invalidate_size(menu))
            return 0;
    }
    call->words[0] = noErr;
    return 1;
}

static int carbon_menus_AppendMenuItemText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("AppendMenuItemText", 0x5d00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_insert_text(&reference, call, true);
}

static int carbon_menus_InsertMenuItemText(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("InsertMenuItemText", 0x5db0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return menus_companion_insert_text(&reference, call, false);
}

static int carbon_menus_SetSubmenuParentChoosable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("SetSubmenuParentChoosable", 0x6ea8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 menu = call->words[0];
    if (!menu) {
        call->words[0] = (uint32)paramErr;
        return 1;
    }
    _Alignas(4) uint32 address = 0;
    const uint32 find[] = {menu, call->words[1], US_TO_SYN68K(&address), 1};
    uint32 status;
    if (!cfp_private(&reference, 0x46e8, find, NELEM(find), &status))
        return 0;
    if (!status) {
        uint32 flags;
        const uint32 slot = CL(address) + 0x1e;
        if (!cfp_get(slot, &flags) || !cfp_write(slot, (Byte)call->words[2] ? flags | 4 : flags & ~UINT32_C(4)))
            return 0;
    }
    call->words[0] = status;
    return 1;
}

static int carbon_menus_CallMenuBar(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("CallMenuBar", 0x80c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 message = call->words[0], first = call->words[1], second = call->words[2];
    call->words[0] = 0;
    uint32 list, record;
    uint16 definition_id;
    if (!cfp_get(0xa1c, &list))
        return 0;
    if (!list || list == UINT32_MAX)
        return 1;
    if (!cfp_get(list, &record) || !toolbox_utils_read_half(record + 4, &definition_id))
        return 0;
    if (!toolbox_utils_write_half(0xb9e, UINT16_MAX))
        return 0;
    const uint32 get[] = {0x4d424446, (uint32)(int32)(int16)definition_id}; /* 'MBDF' */
    uint32 definition;
    if (!cfp_private(&reference, 0x139a4, get, NELEM(get), &definition))
        return 0;
    if (!definition)
        return 1;

    const uint32 variant = definition_id & 7;
    if (definition == cfp_toc(&reference, 0x614) || definition == cfp_toc(&reference, 0x60c)) {
        const uint32 builtin[] = {variant, message, first, second};
        return cfp_private(&reference, 0xbc44, builtin, NELEM(builtin), &call->words[0]);
    }

    uint32 state;
    if (!cfp_private(&reference, 0x13a64, &definition, 1, &state) ||
        !cfp_private(&reference, 0x13a7c, &definition, 1, NULL))
        return 0;
    uint32 procedure = 0;
    const bool ready = cfp_write(0xb58, definition) && cfp_get(definition, &procedure);
    const uint32 invoke[] = {procedure, 0x3ab0, variant, (uint32)(int32)(int16)message, (uint32)(int32)(int16)first,
                             second};
    const bool called = ready && cfp_private(&reference, 0x13f8c, invoke, NELEM(invoke), &call->words[0]);
    const uint32 restore[] = {definition, state};
    return cfp_private(&reference, 0x146dc, restore, NELEM(restore), NULL) && called;
}

static int carbon_menus_CallMenuDef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = menus_companion_reference("CallMenuDef", 0x95c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 menu = call->words[0];
    if (!menu)
        return 1;
    uint32 record, definition;
    if (!cfp_get(menu, &record) || !cfp_get(record + 6, &definition))
        return 0;
    if (!definition)
        return 1;
    if (definition == cfp_toc(&reference, 0x618) || definition == cfp_toc(&reference, 0x610)) {
        const uint32 builtin[] = {call->words[1], menu, call->words[2], call->words[3], call->words[4]};
        return cfp_private(&reference, 0x10080, builtin, NELEM(builtin), NULL);
    }
    uint32 procedure;
    if (!cfp_get(definition, &procedure))
        return 0;
    if (!procedure && (!cfp_private(&reference, 0x144b4, &definition, 1, NULL) || !cfp_get(definition, &procedure)))
        return 0;
    if (!procedure) {
        const uint32 error = 0x54;
        return cfp_private(&reference, 0x146f4, &error, 1, NULL);
    }

    uint32 state;
    if (!cfp_private(&reference, 0x13a64, &definition, 1, &state) ||
        !cfp_private(&reference, 0x13a7c, &definition, 1, NULL))
        return 0;
    const bool ready = cfp_get(definition, &procedure);
    const uint32 invoke[] = {procedure,      0xff80,        (uint32)(int32)(int16)call->words[1], menu, call->words[2],
                             call->words[3], call->words[4]};
    const bool called = ready && cfp_private(&reference, 0x13f8c, invoke, NELEM(invoke), NULL);
    const uint32 restore[] = {definition, state};
    return cfp_private(&reference, 0x146dc, restore, NELEM(restore), NULL) && called;
}

#endif
