/*+===================================================================
  File:      lists_companion.h

  Summary:   Native System 9 List Manager companion entry bodies.

  Classes:   None.

  Functions: Private ListsLib PowerPC frame handlers.

  Origin:    C reconstruction of the local System 9 ListsLib PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_LISTS_COMPANION_H
#define ROMAW_CARBON_LISTS_COMPANION_H

static int lists_companion_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                     ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ListsLib", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x6524 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0x5e4)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int carbon_list__eLActivate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLActivate", 0x564, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[1];
    if (!list)
        return 1;
    uint32 record;
    Byte flags;
    if (!cfp_get(list, &record) || !toolbox_utils_read_byte(record + 0x27, &flags))
        return 0;
    if (flags & 8)
        return 1;
    Byte* active = ROMlib_carbon_guest_memory(record + 0x25, 1, 1);
    if (!active)
        return 0;
    *active = (Byte)call->words[0];
    const uint32 redraw[] = {list, cfp_toc(&reference, 0x1a4)};
    return cfp_private(&reference, 0x4128, redraw, NELEM(redraw), NULL) &&
           cfp_private(&reference, 0x4048, &list, 1, NULL);
}

static int carbon_list__eLSetDrawingMode(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLSetDrawingMode", 0x1814, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[1];
    if (!list)
        return 1;
    uint32 record;
    if (!cfp_get(list, &record))
        return 0;
    Byte* flags = ROMlib_carbon_guest_memory(record + 0x27, 1, 1);
    if (!flags)
        return 0;
    const bool enabled = (Byte)call->words[0] != 0;
    if (enabled)
        *flags &= ~8;
    else
        *flags |= 8;
    return !enabled || cfp_private(&reference, 0x4048, &list, 1, NULL);
}

static int carbon_list__eLLastClick_Hack(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLLastClick_Hack", 0x31cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 record;
    return cfp_get(call->words[0], &record) && cfp_get(record + 0x38, &call->words[0]);
}

typedef struct lists_companion_cell {
    uint32 index;
    uint32 offset;
    int32 length;
} lists_companion_cell;

static int lists_companion_query(const ROMlib_carbon_reference* reference, uint32 list, uint32 point,
                                 lists_companion_cell* cell, bool* found)
{
    _Alignas(16) uint32 location[3] = {0}, guest_point = CL(point);
    const uint32 address = US_TO_SYN68K(location);
    const uint32 arguments[] = {list, US_TO_SYN68K(&guest_point), address, address + 4, address + 8};
    uint32 valid;
    if (!cfp_private(reference, 0x5214, arguments, NELEM(arguments), &valid))
        return 0;
    *found = (Byte)valid != 0;
    cell->index = CL(location[0]);
    cell->offset = CL(location[1]);
    cell->length = (int32)CL(location[2]);
    return 1;
}

static int lists_companion_bounds(uint32 list, int16 bounds[4], uint32* record)
{
    if (!cfp_get(list, record))
        return 0;
    for (unsigned i = 0; i < 4; ++i) {
        uint16 coordinate;
        if (!toolbox_utils_read_half(*record + 0x48 + 2 * i, &coordinate))
            return 0;
        bounds[i] = (int16)coordinate;
    }
    return 1;
}

static int lists_companion_index_access(const ROMlib_carbon_reference* reference, uint32 list, uint32 record,
                                        uint32 index, uint32* location, uint32* selected_bit)
{
    uint32 extended;
    if (!cfp_private(reference, 0x2a60, &list, 1, &extended))
        return 0;
    const uint32 width = (Byte)extended ? 4 : 2;
    if ((uint64)record + 0x56 + (uint64)index * width + width > UINT32_MAX)
        return 0;
    *location = record + 0x56 + index * width;
    *selected_bit = (Byte)extended ? 0x80000000 : 0x8000;
    return 1;
}

static int lists_companion_offset(uint32 location, uint32 selected_bit, uint32* offset)
{
    if (selected_bit == 0x80000000)
        return cfp_get(location, offset);
    uint16 small;
    if (!toolbox_utils_read_half(location, &small))
        return 0;
    *offset = small;
    return 1;
}

static int carbon_list__eLGetCellDataLocation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLGetCellDataLocation", 0x31f4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 offset_output = call->words[0], length_output = call->words[1], list = call->words[3];
    const int16 row = (int16)(call->words[2] >> 16), column = (int16)call->words[2];
    uint32 record;
    int16 bounds[4];
    if (!lists_companion_bounds(list, bounds, &record))
        return 0;
    if (row < bounds[0] || column < bounds[1] || row >= bounds[2] || column >= bounds[3])
        return toolbox_utils_write_half(offset_output, UINT16_MAX) &&
               toolbox_utils_write_half(length_output, UINT16_MAX);

    const uint32 index = (uint32)(row * (bounds[3] - bounds[1]) + column);
    uint32 location, selected, start, end;
    if (!lists_companion_index_access(&reference, list, record, index, &location, &selected) ||
        !lists_companion_offset(location, selected, &start) ||
        !lists_companion_offset(location + (selected == 0x80000000 ? 4 : 2), selected, &end))
        return 0;
    start &= ~selected;
    end &= ~selected;
    return toolbox_utils_write_half(offset_output, (uint16)start) &&
           toolbox_utils_write_half(length_output, (uint16)(end - start));
}

static int carbon_list__eLGetCell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLGetCell", 0x18cc, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], length_output = call->words[1], list = call->words[3];
    if (!length_output)
        return 1;
    if (!output || !list)
        return toolbox_utils_write_half(length_output, 0);

    lists_companion_cell cell;
    bool found;
    uint16 available;
    if (!lists_companion_query(&reference, list, call->words[2], &cell, &found) ||
        !toolbox_utils_read_half(length_output, &available))
        return 0;
    if (!found)
        return 1;
    const int32 length = MIN((int16)available, cell.length);
    if (!toolbox_utils_write_half(length_output, (uint16)length))
        return 0;
    if (length <= 0)
        return 1;
    uint32 record, handle, data;
    return cfp_get(list, &record) && cfp_get(record + 0x50, &handle) && cfp_get(handle, &data) &&
           cfp_move(output, data + cell.offset, (uint32)length);
}

static int lists_companion_edit(const ROMlib_carbon_reference* reference, bool append, uint32 list, uint32 data,
                                uint32 point, int16 length)
{
    if (!list || length < 0 || (append && !data))
        return 1;
    lists_companion_cell cell;
    bool found;
    if (!lists_companion_query(reference, list, point, &cell, &found))
        return 0;
    if (!found || cell.length < 0)
        return 1;

    uint32 record, handle, state;
    if (!cfp_get(list, &record) || !cfp_get(record + 0x50, &handle) ||
        !cfp_private(reference, 0x5fe8, &handle, 1, &state) || !cfp_private(reference, 0x6000, &handle, 1, NULL))
        return 0;
    const uint32 offset = append ? cell.offset + cell.length : cell.offset;
    const uint32 edit[] = {handle, offset, 0, append ? 0 : (uint32)cell.length, data, (uint32)length};
    uint32 error;
    const int edited =
        cfp_private(reference, 0x6090, edit, NELEM(edit), NULL) && cfp_private(reference, 0x5e20, NULL, 0, &error);
    const uint32 restore[] = {handle, state};
    if (!cfp_private(reference, 0x6030, restore, NELEM(restore), NULL) || !edited)
        return 0;
    if ((int16)error)
        return 1;

    _Alignas(16) uint32 guest_point = CL(point);
    const uint32 delta = (uint32)(append ? length : length - cell.length);
    const uint32 fix[] = {list, US_TO_SYN68K(&guest_point), delta, 1}, draw[] = {point, list};
    return cfp_private(reference, 0x3914, fix, NELEM(fix), NULL) &&
           cfp_private(reference, 0x5e38, draw, NELEM(draw), NULL);
}

static int carbon_list__eLAddToCell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLAddToCell", 0xa7c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return lists_companion_edit(&reference, true, call->words[3], call->words[0], call->words[2],
                                (int16)call->words[1]);
}

static int carbon_list__eLSetCell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLSetCell", 0x1f24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return lists_companion_edit(&reference, false, call->words[3], call->words[0], call->words[2],
                                (int16)call->words[1]);
}

static int carbon_list__eLClrCell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLClrCell", 0x1054, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 clear[] = {0, 0, call->words[0], call->words[1]};
    return !clear[3] || cfp_private(&reference, 0x6258, clear, NELEM(clear), NULL);
}

static int lists_companion_cell_selection(const ROMlib_carbon_reference* reference, uint32 list, uint32 point,
                                          uint32* location, uint32* mask, uint32* flags)
{
    lists_companion_cell cell;
    bool found;
    if (!lists_companion_query(reference, list, point, &cell, &found))
        return 0;
    *mask = 0;
    *flags = 0;
    uint32 record;
    return !found || (cfp_get(list, &record) &&
                      lists_companion_index_access(reference, list, record, cell.index, location, mask) &&
                      lists_companion_offset(*location, *mask, flags));
}

static int carbon_list__eLGetSelect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLGetSelect", 0x19c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const bool search = (Byte)call->words[0] != 0;
    const uint32 position = call->words[1], list = call->words[2];
    call->words[0] = 0;
    if (!position || !list)
        return 1;
    uint32 original;
    if (!cfp_get(position, &original))
        return 0;
    uint32 current = original;
    for (;;) {
        uint32 location, mask, flags;
        if (!lists_companion_cell_selection(&reference, list, current, &location, &mask, &flags))
            return 0;
        if (flags & mask) {
            call->words[0] = 1;
            return 1;
        }
        if (!search)
            return 1;
        const uint32 next[] = {1, 1, position, list};
        uint32 advanced;
        if (!cfp_private(&reference, 0x61b0, next, NELEM(next), &advanced))
            return 0;
        if (!(Byte)advanced)
            return cfp_write(position, original);
        if (!cfp_get(position, &current))
            return 0;
    }
}

static int carbon_list__eLSetSelect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLSetSelect", 0x2048, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const bool select = (Byte)call->words[0] != 0;
    const uint32 point = call->words[1], list = call->words[2];
    if (!list)
        return 1;

    uint32 location, mask, flags;
    if (!lists_companion_cell_selection(&reference, list, point, &location, &mask, &flags))
        return 0;
    if (!mask)
        return 1;
    uint32 reads_data;
    if (!cfp_private(&reference, 0x26c4, &list, 1, &reads_data))
        return 0;
    if ((Byte)reads_data) {
        _Alignas(16) uint32 data;
        _Alignas(16) uint16 length = CW(4);
        const uint32 arguments[] = {US_TO_SYN68K(&data), US_TO_SYN68K(&length), point, list};
        if (!cfp_private(&reference, 0x6450, arguments, NELEM(arguments), NULL))
            return 0;
        if (!CW(length))
            return 1;
    }

    const bool selected = (flags & mask) != 0;
    if (selected == select)
        return 1;
    const uint32 updated = select ? flags | mask : flags & ~mask;
    if (!(mask == 0x80000000 ? cfp_write(location, updated) : toolbox_utils_write_half(location, (uint16)updated)))
        return 0;

    _Alignas(16) uint32 guest_point = CL(point);
    const uint32 position = US_TO_SYN68K(&guest_point), query[] = {position, list};
    uint32 visible;
    if (!cfp_private(&reference, 0x3ab8, query, NELEM(query), &visible))
        return 0;
    const uint32 draw[] = {list, position, 2};
    return !(Byte)visible || cfp_private(&reference, 0x3df8, draw, NELEM(draw), NULL);
}

static int carbon_list__eLNextCell(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLNextCell", 0x1a9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const bool across = (Byte)call->words[0] != 0, down = (Byte)call->words[1] != 0;
    const uint32 position = call->words[2], list = call->words[3];
    call->words[0] = 0;
    if (!position || !list)
        return 1;

    uint32 point, record;
    int16 bounds[4];
    bool valid;
    lists_companion_cell cell;
    if (!cfp_get(position, &point) || !lists_companion_bounds(list, bounds, &record) ||
        !lists_companion_query(&reference, list, point, &cell, &valid))
        return 0;
    if (!valid)
        return 1;
    if (across) {
        const int16 column = (int16)((uint16)point + 1u);
        if (column < bounds[3]) {
            call->words[0] = 1;
            return toolbox_utils_write_half(position + 2, column);
        }
        if (!toolbox_utils_write_half(position + 2, bounds[1]))
            return 0;
    }
    if (down) {
        const int16 row = (int16)((point >> 16) + 1u);
        call->words[0] = row < bounds[2];
        return toolbox_utils_write_half(position, row);
    }
    return 1;
}

static int carbon_list__eLDispose(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLDispose", 0x1750, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[0];
    if (!list)
        return 1;
    uint32 status;
    if (!cfp_private(&reference, 0x2c1c, &list, 1, &status))
        return 0;
    if ((int16)status)
        return 1;

    const uint32 fields[] = {0x20, 0x1c, 0x50};
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        uint32 record, object;
        if (!cfp_get(list, &record) || !cfp_get(record + fields[i], &object) ||
            (object && !cfp_private(&reference, i == 2 ? 0x62b8 : 0x62a0, &object, 1, NULL)))
            return 0;
    }
    uint32 port, state;
    if (!cfp_private(&reference, 0x2630, &list, 1, &port))
        return 0;
    const uint32 cleanup[] = {list, port};
    return cfp_private(&reference, 0x5728, cleanup, NELEM(cleanup), NULL) &&
           cfp_private(&reference, 0x2f54, &list, 1, &state) && cfp_private(&reference, 0x3048, &state, 1, NULL) &&
           cfp_private(&reference, 0x62b8, &list, 1, NULL);
}

static int carbon_list__eLDraw(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLDraw", 0x1884, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 list = call->words[1];
    if (!list)
        return 1;
    uint32 record;
    Byte flags;
    if (!cfp_get(list, &record) || !toolbox_utils_read_byte(record + 0x27, &flags))
        return 0;
    if (flags & 8)
        return 1;
    _Alignas(16) uint32 point = CL(call->words[0]);
    const uint32 draw[] = {list, US_TO_SYN68K(&point), 1};
    return cfp_private(&reference, 0x3df8, draw, NELEM(draw), NULL);
}

static int lists_companion_read_rect(uint32 address, int16 rectangle[4])
{
    for (unsigned i = 0; i < 4; ++i) {
        uint16 coordinate;
        if (!toolbox_utils_read_half(address + 2 * i, &coordinate))
            return 0;
        rectangle[i] = (int16)coordinate;
    }
    return 1;
}

static int carbon_list__eLRect(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLRect", 0x1ba8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 output = call->words[0], point = call->words[1], list = call->words[2];
    if (!output)
        return 1;
    if (!list)
        return cfp_clear(output, sizeof(Rect));
    int16 visible[4], view[4];
    uint32 record;
    uint16 height, width;
    if (!cfp_get(list, &record) || !lists_companion_read_rect(record + 0x14, visible) ||
        !lists_companion_read_rect(record, view) || !toolbox_utils_read_half(record + 0x10, &height) ||
        !toolbox_utils_read_half(record + 0x12, &width))
        return 0;
    const int32 top = view[0] + ((int16)(point >> 16) - visible[0]) * (int16)height;
    const int32 left = view[1] + ((int16)point - visible[1]) * (int16)width;
    return toolbox_utils_write_half(output, top) && toolbox_utils_write_half(output + 2, left) &&
           toolbox_utils_write_half(output + 4, top + (int16)height) &&
           toolbox_utils_write_half(output + 6, left + (int16)width);
}

static int carbon_list__eLCellSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLCellSize", 0xc54, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 point = call->words[0], list = call->words[1];
    const int16 height = (int16)(point >> 16), width = (int16)point;
    if (!list || !height || !width)
        return 1;
    uint32 record;
    int16 view[4], visible[4];
    if (!cfp_get(list, &record) || !lists_companion_read_rect(record, view) ||
        !lists_companion_read_rect(record + 0x14, visible))
        return 0;

    const int32 vertical = view[2] - view[0] + height, horizontal = view[3] - view[1] + width;
    const int32 rows = (vertical - 1) / height, columns = (horizontal - 1) / width;
    Byte* flags = ROMlib_carbon_guest_memory(record + 0x27, 1, 1);
    if (!flags)
        return 0;
    Byte updated = *flags & ~(0x10 | 4);
    if (vertical != (rows + 1) * height)
        updated |= 0x10;
    if (horizontal != (columns + 1) * width)
        updated |= 4;
    if (!cfp_write(record + 0x10, point) || !toolbox_utils_write_half(record + 0x18, visible[0] + rows) ||
        !toolbox_utils_write_half(record + 0x1a, visible[1] + columns))
        return 0;
    *flags = updated;
    return 1;
}

static int carbon_list__eLScroll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLScroll", 0x1cb0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[2];
    const int32 horizontal = (int16)call->words[0], vertical = (int16)call->words[1];
    if (!list || (!horizontal && !vertical))
        return 1;
    uint32 record;
    int16 visible[4];
    if (!cfp_get(list, &record) || !lists_companion_read_rect(record + 0x14, visible))
        return 0;
    _Alignas(16) uint16 scrolled[] = {CW(visible[0] + vertical), CW(visible[1] + horizontal), CW(visible[2] + vertical),
                                      CW(visible[3] + horizontal)};
    const uint32 proposed = US_TO_SYN68K(scrolled), compare[] = {list, proposed}, apply[] = {list, proposed, 1};
    uint32 same;
    if (!cfp_private(&reference, 0x49d4, compare, NELEM(compare), &same))
        return 0;
    return (Byte)same || (cfp_private(&reference, 0x4b18, apply, NELEM(apply), NULL) &&
                          cfp_private(&reference, 0x4f58, &list, 1, NULL));
}

static int carbon_list__eLAutoScroll(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLAutoScroll", 0xbac, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[0];
    if (!list)
        return 1;
    _Alignas(16) uint32 selected = CL(cfp_toc(&reference, 0x1d8));
    const uint32 point = US_TO_SYN68K(&selected), search[] = {1, point, list}, query[] = {point, list};
    uint32 found;
    if (!cfp_private(&reference, 0x60a8, search, NELEM(search), &found))
        return 0;
    if (!(Byte)found)
        return 1;
    uint32 visible;
    if (!cfp_private(&reference, 0x3ab8, query, NELEM(query), &visible))
        return 0;
    if ((Byte)visible)
        return 1;

    uint32 record;
    uint16 top, left;
    if (!cfp_get(list, &record) || !toolbox_utils_read_half(record + 0x14, &top) ||
        !toolbox_utils_read_half(record + 0x16, &left))
        return 0;
    const uint32 dx = (uint32)((int16)CL(selected) - (int16)left);
    const uint32 dy = (uint32)((int16)(CL(selected) >> 16) - (int16)top);
    const uint32 scroll[] = {dx, dy, list};
    return cfp_private(&reference, 0x60c0, scroll, NELEM(scroll), NULL);
}

static int carbon_list__eLSearch(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLSearch", 0x1da0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 data = call->words[0], procedure = call->words[2], position = call->words[3], list = call->words[4];
    const int16 length = (int16)call->words[1];
    call->words[0] = 0;
    if (!data || !position || !list || length < 0)
        return 1;

    uint32 record, handle, state;
    if (!cfp_get(list, &record) || !cfp_get(record + 0x50, &handle) ||
        !cfp_private(&reference, 0x5fe8, &handle, 1, &state) || !cfp_private(&reference, 0x6288, &handle, 1, NULL))
        return 0;

    _Alignas(16) uint32 offset = 0;
    _Alignas(16) uint16 extent = 0;
    const uint32 query[] = {list, position, US_TO_SYN68K(&offset), US_TO_SYN68K(&extent)};
    const uint32 advance[] = {1, 1, position, list};
    int ok = 1;
    while (ok) {
        ok = cfp_private(&reference, 0x36b0, query, NELEM(query), NULL);
        if (!ok)
            break;
        if (CL(offset) != UINT32_MAX) {
            uint32 cells, order;
            ok = cfp_get(handle, &cells);
            if (!ok)
                break;
            const uint32 bytes = cells + CL(offset);
            const uint32 size = (uint32)(int32)(int16)CW(extent);
            const uint32 collate[] = {bytes, data, size, (uint32)length, 0};
            const uint32 compare[] = {procedure, 0x2be0, bytes, data, size, (uint32)length};
            ok = procedure ? cfp_private(&reference, 0x61f8, compare, NELEM(compare), &order)
                           : cfp_private(&reference, 0x6438, collate, NELEM(collate), &order);
            if (!ok)
                break;
            if (!(int16)order) {
                call->words[0] = 1;
                break;
            }
        }
        uint32 advanced;
        ok = cfp_private(&reference, 0x61b0, advance, NELEM(advance), &advanced);
        if (!ok || !(Byte)advanced)
            break;
    }
    const uint32 restore[] = {handle, state};
    return cfp_private(&reference, 0x6030, restore, NELEM(restore), NULL) && ok;
}

static int carbon_list__eLUpdate(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLUpdate", 0x24d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 region = call->words[0], list = call->words[1];
    if (!list)
        return 1;
    int16 data[4], visible[4];
    uint32 record;
    Byte flags;
    if (!lists_companion_bounds(list, data, &record) || !toolbox_utils_read_byte(record + 0x27, &flags))
        return 0;
    if (flags & 8)
        return 1;
    if (!lists_companion_read_rect(record + 0x14, visible))
        return 0;

    _Alignas(16) Rect rectangle;
    const uint32 address = US_TO_SYN68K(&rectangle);
    const int16 last_row = MIN(visible[2], data[2]), last_column = MIN(visible[3], data[3]);
    for (int32 row = visible[0]; row < last_row; ++row) {
        for (int32 column = visible[1]; column < last_column; ++column) {
            const uint32 point = ((uint32)(uint16)row << 16) | (uint16)column;
            const uint32 rect[] = {address, point, list}, intersection[] = {address, region}, draw[] = {point, list};
            uint32 intersects;
            if (!cfp_private(&reference, 0x5e50, rect, NELEM(rect), NULL) ||
                !cfp_private(&reference, 0x64e0, intersection, NELEM(intersection), &intersects) ||
                ((Byte)intersects && !cfp_private(&reference, 0x5e38, draw, NELEM(draw), NULL)))
                return 0;
        }
    }
    return cfp_private(&reference, 0x4048, &list, 1, NULL);
}

static int carbon_list__eLNew(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLNew", 0x3134, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 scrollbar;
    if (!ROMlib_carbon_frame_word(call, 8, &scrollbar))
        return 0;
    _Alignas(4) uint32 cell = CL(call->words[2]), definition[2] = {0}, output = 0;
    const uint32 find[] = {call->words[3], US_TO_SYN68K(definition), US_TO_SYN68K(definition + 1)};
    if (!cfp_private(&reference, 0x2ac0, find, NELEM(find), NULL))
        return 0;
    const uint32 create[] = {call->words[0],
                             call->words[1],
                             US_TO_SYN68K(&cell),
                             CL(definition[0]),
                             CL(definition[1]),
                             call->words[4],
                             call->words[5],
                             call->words[6],
                             call->words[7],
                             (Byte)scrollbar,
                             0,
                             0,
                             US_TO_SYN68K(&output)};
    if (!cfp_private(&reference, 0x3244, create, NELEM(create), NULL))
        return 0;
    call->words[0] = CL(output);
    return 1;
}

static int carbon_list_TextListCellDrawProc(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("TextListCellDrawProc", 0x5828, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const int16 message = (int16)call->words[0];
    const uint32 list = call->words[6];
    if (message == 0) {
        _Alignas(4) uint16 info[4] = {0};
        const uint32 address = US_TO_SYN68K(info);
        if (!cfp_private(&reference, 0x5b98, &address, 1, NULL))
            return 0;
        const uint32 inset = (uint32)CW(info[0]) << 16 | 4;
        uint32 record;
        return cfp_get(list, &record) && cfp_write(record + 0xc, inset);
    }
    if (message != 1 && message != 2)
        return 1;
    _Alignas(4) uint32 cell = CL(call->words[3]);
    const uint32 draw[] = {list, US_TO_SYN68K(&cell), call->words[2], call->words[4], call->words[5], call->words[1]};
    return cfp_private(&reference, message == 1 ? 0x5914 : 0x5b1c, draw, NELEM(draw), NULL);
}

#endif
