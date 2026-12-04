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

static int lists_companion_grow_entries(const ROMlib_carbon_reference* reference, uint32 list, uint32 previous,
                                        uint32 extra, uint32 width, uint32* record, bool* grown)
{
    *grown = false;
    if (previous > INT32_MAX || extra > INT32_MAX - previous || (width == 2 && previous + extra > UINT16_MAX))
        return 1;
    uint32 state, size;
    if (!cfp_private(reference, 0x5fe8, &list, 1, &state) || !cfp_private(reference, 0x5d78, &list, 1, &size))
        return 0;
    if (size > INT32_MAX || size < 0x56 + width || previous > size - 0x56 - width || extra > INT32_MAX - size)
        return 1;
    if (!cfp_private(reference, 0x6000, &list, 1, NULL))
        return 0;

    const uint32 resize[] = {list, size + extra};
    const uint32 restore[] = {list, state};
    uint32 status;
    const bool resized =
        cfp_private(reference, 0x6018, resize, NELEM(resize), NULL) && cfp_private(reference, 0x5e20, NULL, 0, &status);
    if (!cfp_private(reference, 0x6030, restore, NELEM(restore), NULL) || !resized)
        return 0;
    if ((int16)status)
        return 1;
    *grown = true;
    return cfp_get(list, record);
}

static int lists_companion_write_rect(uint32 address, const int16 coordinates[4])
{
    const uint32 words[] = {CL(((uint32)(uint16)coordinates[0] << 16) | (uint16)coordinates[1]),
                            CL(((uint32)(uint16)coordinates[2] << 16) | (uint16)coordinates[3])};
    void* bytes = ROMlib_carbon_guest_memory(address, sizeof words, 1);
    if (!bytes)
        return 0;
    memcpy(bytes, words, sizeof words);
    return 1;
}

static int lists_companion_notify_insertion(const ROMlib_carbon_reference* reference, uint32 list, uint32 point)
{
    _Alignas(4) uint32 changed = CL(point);
    const uint32 redraw[] = {list, US_TO_SYN68K(&changed)};
    return cfp_private(reference, 0x3794, redraw, NELEM(redraw), NULL);
}

static int carbon_list__eLAddRow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLAddRow", 0x814, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[2];
    const uint32 requested_count = call->words[0];
    const int32 count = (int16)requested_count;
    int32 position = (int16)call->words[1];
    call->words[0] = UINT32_MAX;
    if (!list || count < 0)
        return 1;

    int16 bounds[4];
    uint32 record, wide, previous;
    if (!lists_companion_bounds(list, bounds, &record) || !cfp_private(&reference, 0x2a60, &list, 1, &wide) ||
        !cfp_private(&reference, 0x28e4, &list, 1, &previous))
        return 0;
    if (bounds[0] || bounds[1]) {
        call->words[0] = requested_count;
        return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    const uint32 width = (Byte)wide ? 4 : 2;
    const int32 columns = bounds[3] - bounds[1];
    if (bounds[2] + count > INT16_MAX)
        return 1;

    const uint32 first_column = cfp_toc(&reference, 0x1d4) & 0xffff;
    const uint32 requested = ((uint32)(uint16)position << 16) | first_column;
    lists_companion_cell location;
    bool found;
    if (!lists_companion_query(&reference, list, requested, &location, &found))
        return 0;
    if (!found)
        position = bounds[2];

    if (columns > 0) {
        const uint64_t requested_bytes = (uint64_t)count * (uint32)columns * width;
        if (requested_bytes > INT32_MAX)
            return 1;
        const uint32 extra = (uint32)requested_bytes;
        const uint32 index = found ? location.index : (uint32)(position - bounds[0]) * (uint32)columns;
        const uint32 selected_bit = width == 4 ? UINT32_C(0x80000000) : UINT32_C(0x8000);
        if (previous > INT32_MAX || index > previous / width || (position < bounds[0]))
            return 1;
        bool grown;
        if (!lists_companion_grow_entries(&reference, list, previous, extra, width, &record, &grown))
            return 0;
        if (!grown)
            return 1;

        const uint32 source = record + 0x56 + index * width;
        uint32 offset;
        if (!lists_companion_offset(source, selected_bit, &offset))
            return 0;
        offset = found ? location.offset : (offset & ~selected_bit);
        if (!cfp_move(source + extra, source, previous + width - index * width))
            return 0;
        for (uint32 slot = source; slot < source + extra; slot += width) {
            const bool written = width == 4 ? cfp_write(slot, offset) : toolbox_utils_write_half(slot, (uint16)offset);
            if (!written)
                return 0;
        }
        const uint32 update[] = {list, previous + extra};
        if (!cfp_private(&reference, 0x2934, update, NELEM(update), NULL))
            return 0;
    }

    bounds[2] += count;
    if (!lists_companion_write_rect(record + 0x48, bounds))
        return 0;
    call->words[0] = (uint32)position;
    return columns <= 0 ||
           lists_companion_notify_insertion(&reference, list, ((uint32)(uint16)position << 16) | first_column);
}

static int carbon_list__eLAddColumn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLAddColumn", 0x5d0, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[2];
    const uint32 requested_count = call->words[0];
    const int32 count = (int16)requested_count;
    int32 position = (int16)call->words[1];
    call->words[0] = UINT32_MAX;
    if (!list || count <= 0)
        return 1;

    int16 bounds[4];
    uint32 record, wide;
    if (!lists_companion_bounds(list, bounds, &record) || !cfp_private(&reference, 0x2a60, &list, 1, &wide))
        return 0;
    if (bounds[0] || bounds[1]) {
        call->words[0] = requested_count;
        return ROMlib_carbon_invoke_frame(reference.function, call);
    }
    if (bounds[3] + count > INT16_MAX)
        return 1;
    if (position < bounds[1] || position > bounds[3])
        position = bounds[3];

    const int32 columns = bounds[3] - bounds[1], rows = bounds[2] - bounds[0];
    const uint32 width = (Byte)wide ? 4 : 2;
    if (rows > 0) {
        uint32 previous;
        if (!cfp_private(&reference, 0x28e4, &list, 1, &previous))
            return 0;
        const uint64_t requested = (uint64_t)rows * count * width;
        if (columns < 0 || requested > INT32_MAX || (uint64_t)rows * columns * width > previous)
            return 1;
        const uint32 extra = (uint32)requested;
        bool grown;
        if (!lists_companion_grow_entries(&reference, list, previous, extra, width, &record, &grown))
            return 0;
        if (!grown)
            return 1;

        const uint32 stride = (uint32)columns * width;
        const uint32 first = (uint32)(position - bounds[1]) * width;
        const uint32 added = (uint32)count * width;
        uint32 source = record + 0x56 + (uint32)(rows - 1) * stride + first;
        uint32 target = source + extra;
        if (!cfp_move(target, source, stride - first + width))
            return 0;
        for (int32 row = rows - 1; row >= 0; --row) {
            uint32 offset;
            if (!lists_companion_offset(source, width == 4 ? UINT32_C(0x80000000) : UINT32_C(0x8000), &offset))
                return 0;
            target -= added;
            for (uint32 i = 0; i < added; i += width) {
                const bool written =
                    width == 4 ? cfp_write(target + i, offset) : toolbox_utils_write_half(target + i, (uint16)offset);
                if (!written)
                    return 0;
            }
            if (row) {
                source -= stride;
                target -= stride;
                if (!cfp_move(target, source, stride))
                    return 0;
            }
        }
        const uint32 update[] = {list, previous + extra};
        if (!cfp_private(&reference, 0x2934, update, NELEM(update), NULL))
            return 0;
    }

    bounds[3] += count;
    if (!lists_companion_write_rect(record + 0x48, bounds))
        return 0;
    call->words[0] = (uint32)position;
    return lists_companion_notify_insertion(&reference, list, ((uint32)(uint16)bounds[0] << 16) | (uint16)position);
}

static int lists_companion_erase_scrollbar(const ROMlib_carbon_reference* reference, uint32 control, bool overlap)
{
    if (!control)
        return 1;
    uint32 record;
    int16 bounds[4];
    if (!cfp_get(control, &record) || !lists_companion_read_rect(record + 8, bounds))
        return 0;
    if (overlap)
        bounds[2] += 16;
    _Alignas(4) Rect rectangle;
    const uint32 address = US_TO_SYN68K(&rectangle);
    return lists_companion_write_rect(address, bounds) && cfp_private(reference, 0x5bf8, &address, 1, NULL) &&
           cfp_private(reference, 0x6468, &address, 1, NULL);
}

static int lists_companion_size_scrollbar(const ROMlib_carbon_reference* reference, uint32 list, uint32 control,
                                          uint32 get_bounds)
{
    if (!control)
        return 1;
    _Alignas(4) Rect rectangle;
    const uint32 get[] = {list, US_TO_SYN68K(&rectangle)};
    if (!cfp_private(reference, get_bounds, get, NELEM(get), NULL) ||
        !cfp_private(reference, 0x6480, &control, 1, NULL))
        return 0;
    const int32 top = (int16)CW(rectangle.top), left = (int16)CW(rectangle.left);
    const uint32 move[] = {control, (uint32)left, (uint32)top};
    const uint32 size[] = {control, (uint32)((int16)CW(rectangle.right) - left),
                           (uint32)((int16)CW(rectangle.bottom) - top)};
    return cfp_private(reference, 0x6498, move, NELEM(move), NULL) &&
           cfp_private(reference, 0x64b0, size, NELEM(size), NULL);
}

static int lists_companion_resize_view(const ROMlib_carbon_reference* reference, uint32 list, uint32 record,
                                       int32 width, int32 height)
{
    int16 original[4], visible[4];
    uint32 cell, vertical, horizontal;
    Byte flags;
    if (!lists_companion_read_rect(record, original) || !cfp_get(record + 0x10, &cell) ||
        !cfp_get(record + 0x1c, &vertical) || !cfp_get(record + 0x20, &horizontal) ||
        !toolbox_utils_read_byte(record + 0x27, &flags))
        return 0;
    if (!lists_companion_erase_scrollbar(reference, vertical, (flags & 0x20) != 0) ||
        !lists_companion_erase_scrollbar(reference, horizontal, false))
        return 0;
    const int16 resized[] = {original[0], original[1], (int16)(original[0] + height), (int16)(original[1] + width)};
    const uint32 cell_size[] = {cell, list};
    if (!lists_companion_write_rect(record, resized) ||
        !cfp_private(reference, 0x63a8, cell_size, NELEM(cell_size), NULL) || !cfp_get(list, &record) ||
        !cfp_get(record + 0x1c, &vertical) || !cfp_get(record + 0x20, &horizontal) ||
        !lists_companion_size_scrollbar(reference, list, vertical, 0x5544) ||
        !lists_companion_size_scrollbar(reference, list, horizontal, 0x55d4) ||
        !lists_companion_read_rect(record + 0x14, visible))
        return 0;

    _Alignas(4) Rect adjusted;
    const uint32 adjusted_address = US_TO_SYN68K(&adjusted);
    const uint32 clamp[] = {list, adjusted_address};
    uint32 fits;
    if (!lists_companion_write_rect(adjusted_address, visible) ||
        !cfp_private(reference, 0x49d4, clamp, NELEM(clamp), &fits))
        return 0;
    if (!(Byte)fits) {
        _Alignas(4) Rect old_view, new_view;
        const uint32 old_address = US_TO_SYN68K(&old_view), new_address = US_TO_SYN68K(&new_view);
        const int32 dy = (visible[0] - (int16)CW(adjusted.top)) * (int16)(cell >> 16);
        const int32 dx = (visible[1] - (int16)CW(adjusted.left)) * (int16)cell;
        const uint32 shift[] = {old_address, (uint32)dx, (uint32)dy};
        const uint32 intersect[] = {new_address, old_address, old_address};
        const uint32 draw[] = {list, adjusted_address, 0};
        if (!lists_companion_write_rect(old_address, original) || !lists_companion_write_rect(new_address, resized) ||
            !cfp_private(reference, 0x6468, &new_address, 1, NULL) ||
            !cfp_private(reference, 0x64c8, shift, NELEM(shift), NULL) ||
            !cfp_private(reference, 0x5e68, intersect, NELEM(intersect), NULL) ||
            !cfp_private(reference, 0x5420, &old_address, 1, NULL) ||
            !cfp_private(reference, 0x4b18, draw, NELEM(draw), NULL))
            return 0;
    }
    return cfp_private(reference, 0x4048, &list, 1, NULL);
}

static int carbon_list__eLSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLSize", 0x21c4, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[2];
    const int16 width = (int16)call->words[0], height = (int16)call->words[1];
    if (!list || width < 0 || height < 0)
        return 1;
    _Alignas(4) uint32 saved = 0;
    const uint32 output = US_TO_SYN68K(&saved);
    uint32 record, port;
    if (!cfp_get(list, &record) || !cfp_private(&reference, 0x5c28, &output, 1, NULL) ||
        !cfp_private(&reference, 0x2630, &list, 1, &port) || !cfp_private(&reference, 0x5e80, &port, 1, NULL))
        return 0;
    const bool resized = lists_companion_resize_view(&reference, list, record, width, height);
    const uint32 restore = CL(saved);
    return cfp_private(&reference, 0x5e80, &restore, 1, NULL) && resized;
}

static uint32 lists_companion_decode_entry(const Byte* bytes, uint32 width)
{
    if (width == 4) {
        uint32 value;
        memcpy(&value, bytes, sizeof value);
        return CL(value);
    }
    uint16 value;
    memcpy(&value, bytes, sizeof value);
    return CW(value);
}

static void lists_companion_encode_entry(Byte* bytes, uint32 width, uint32 value)
{
    if (width == 4) {
        const uint32 encoded = CL(value);
        memcpy(bytes, &encoded, sizeof encoded);
    }
    else {
        const uint16 encoded = CW((uint16)value);
        memcpy(bytes, &encoded, sizeof encoded);
    }
}

static int lists_companion_remove_range(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call,
                                        bool rows)
{
    const uint32 list = call->words[2];
    if (!list)
        return 1;
    const int32 count = (int16)call->words[0], position = (int16)call->words[1];
    const unsigned coordinate = rows ? 0 : 1;
    uint32 record;
    int16 bounds[4];
    if (!lists_companion_bounds(list, bounds, &record))
        return 0;
    const int32 first = bounds[coordinate], end = bounds[coordinate + 2];
    if (!count || (position == first && count >= end - first)) {
        const uint32 reset[] = {list, rows};
        const uint32 changed = ((uint32)(uint16)bounds[0] << 16) | (uint16)bounds[1];
        return cfp_private(reference, 0x4cbc, reset, NELEM(reset), NULL) &&
               lists_companion_notify_insertion(reference, list, changed);
    }
    if (count < 0 || position < first || position >= end)
        return 1;
    /* Non-zero origins use absolute indices in the saved index-table workers. */
    if (bounds[0] || bounds[1])
        return ROMlib_carbon_invoke_frame(reference->function, call);

    const uint32 removed = (uint32)MIN(count, end - position);
    const uint32 columns = (uint16)bounds[3], height = (uint16)bounds[2];
    if (bounds[2] < 0 || bounds[3] < 0)
        return 0;
    if (!rows && !height)
        return 1;

    uint32 wide, index_size, index_capacity, payload, payload_size, data_address;
    if (!cfp_private(reference, 0x2a60, &list, 1, &wide) || !cfp_private(reference, 0x28e4, &list, 1, &index_size) ||
        !cfp_private(reference, 0x5d78, &list, 1, &index_capacity) || !cfp_get(record + 0x50, &payload) ||
        !cfp_private(reference, 0x5d78, &payload, 1, &payload_size) || !cfp_get(payload, &data_address))
        return 0;
    const uint32 width = (Byte)wide ? 4 : 2;
    const uint32 selected = width == 4 ? UINT32_C(0x80000000) : UINT32_C(0x8000);
    const uint32 cells = columns * height;
    const uint32 discarded = removed * (rows ? columns : height) * width;
    if ((uint64_t)cells * width != index_size || index_capacity > INT32_MAX ||
        (uint64_t)index_size + width + 0x56 > index_capacity || payload_size > INT32_MAX)
        return ROMlib_carbon_invoke_frame(reference->function, call);
    Byte* offsets = ROMlib_carbon_guest_memory(record + 0x56, index_size + width, 1);
    Byte* data = payload_size ? ROMlib_carbon_guest_memory(data_address, payload_size, 1) : NULL;
    if (!offsets || (payload_size && !data))
        return 0;

    uint32 previous = 0;
    for (uint32 index = 0; index <= cells; ++index) {
        const uint32 offset = lists_companion_decode_entry(offsets + index * width, width) & ~selected;
        if (offset < previous || offset > payload_size)
            return ROMlib_carbon_invoke_frame(reference->function, call);
        previous = offset;
    }

    uint32 output = 0, bytes_removed = 0;
    for (uint32 index = 0; index < cells; ++index) {
        const uint32 value = lists_companion_decode_entry(offsets + index * width, width);
        const uint32 start = value & ~selected;
        const uint32 following = lists_companion_decode_entry(offsets + (index + 1) * width, width) & ~selected;
        const uint32 axis = rows ? index / columns : index % columns;
        if (axis >= (uint32)position && axis < (uint32)position + removed)
            bytes_removed += following - start;
        else {
            lists_companion_encode_entry(offsets + output * width, width, value - bytes_removed);
            if (bytes_removed && following != start)
                memmove(data + start - bytes_removed, data + start, following - start);
            ++output;
        }
    }
    const uint32 sentinel = lists_companion_decode_entry(offsets + index_size, width);
    lists_companion_encode_entry(offsets + output * width, width, sentinel - bytes_removed);
    if (bytes_removed && payload_size > previous)
        memmove(data + previous - bytes_removed, data + previous, payload_size - previous);

    bounds[coordinate + 2] -= removed;
    const uint32 update[] = {list, index_size - discarded};
    if (!lists_companion_write_rect(record + 0x48, bounds) ||
        !cfp_private(reference, 0x2934, update, NELEM(update), NULL))
        return 0;
    const uint32 shrink_payload[] = {payload, payload_size - bytes_removed};
    const uint32 shrink_list[] = {list, index_capacity - discarded};
    if ((bytes_removed && !cfp_private(reference, 0x6018, shrink_payload, NELEM(shrink_payload), NULL)) ||
        (discarded && !cfp_private(reference, 0x6018, shrink_list, NELEM(shrink_list), NULL)))
        return 0;
    const uint32 changed = rows ? (uint32)position << 16 : (uint32)position;
    return lists_companion_notify_insertion(reference, list, changed);
}

static int carbon_list__eLDelRow(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLDelRow", 0x1498, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return lists_companion_remove_range(&reference, call, true);
}

static int carbon_list__eLDelColumn(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLDelColumn", 0x10a4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return lists_companion_remove_range(&reference, call, false);
}

static int lists_companion_click_callback(const ROMlib_carbon_reference* reference, uint32 procedure, uint32 mouse,
                                          uint32* proceed)
{
    const uint32 selector = 9;
    uint32 previous;
    uint16 opcode;
    if (!toolbox_utils_read_half(procedure, &opcode) || !cfp_private(reference, 0x61c8, &selector, 1, &previous))
        return 0;
    const uint32 install[] = {selector, mouse};
    if (!cfp_private(reference, 0x61e0, install, NELEM(install), NULL))
        return 0;
    const uint32 thunk[] = {US_TO_SYN68K(reference->toc) + 0x338, 0x9812, procedure};
    const uint32 direct[] = {procedure, 0x12};
    const bool called = opcode == 0xaafe ? cfp_private(reference, 0x61f8, direct, NELEM(direct), proceed)
                                         : cfp_private(reference, 0x61f8, thunk, NELEM(thunk), proceed);
    if (called && !(Byte)*proceed)
        return 1;
    const uint32 restore[] = {selector, previous};
    return cfp_private(reference, 0x61e0, restore, NELEM(restore), NULL) && called;
}

static int lists_companion_track_click(const ROMlib_carbon_reference* reference, uint32 list, uint32 port,
                                       uint32 initial, uint32 modifiers, uint32* double_click)
{
    _Alignas(4) Rect view;
    _Alignas(4) uint32 mouse = CL(initial), cell = 0, previous_cell = CL(UINT32_MAX);
    _Alignas(4) Byte selection[8] = {0};
    _Alignas(4) uint32 control = 0;
    const uint32 mouse_address = US_TO_SYN68K(&mouse), cell_address = US_TO_SYN68K(&cell);
    const uint32 view_address = US_TO_SYN68K(&view), selection_address = US_TO_SYN68K(selection);
    uint32 record;
    if (!cfp_get(list, &record) || !cfp_move(view_address, record, sizeof view))
        return 0;
    const uint32 find[] = {initial, port, US_TO_SYN68K(&control)};
    uint32 part;
    if (!cfp_private(reference, 0x60d8, find, NELEM(find), &part))
        return 0;
    if ((uint16)part) {
        const uint32 track[] = {list, CL(control), mouse_address, part};
        if (!cfp_private(reference, 0x48a8, track, NELEM(track), NULL))
            return 0;
    }

    const uint32 hit[] = {CL(mouse), view_address};
    uint32 inside;
    if (!cfp_private(reference, 0x6150, hit, NELEM(hit), &inside))
        return 0;
    if (!(Byte)inside)
        return 1;
    uint32 prior_ticks, prior_cell, procedure, ticks;
    if (!cfp_get(list, &record) || !cfp_get(record + 0x28, &prior_ticks) || !cfp_get(record + 0x38, &prior_cell) ||
        !cfp_get(record + 0x34, &procedure) || !cfp_private(reference, 0x6168, NULL, 0, &ticks) ||
        !cfp_get(list, &record) || !cfp_write(record + 0x28, ticks) || !cfp_write(record + 0x2c, CL(mouse)))
        return 0;
    const uint32 point_to_cell[] = {list, mouse_address, cell_address};
    if (!cfp_private(reference, 0x4c28, point_to_cell, NELEM(point_to_cell), NULL) || !cfp_get(list, &record) ||
        !cfp_write(record + 0x38, CL(cell)))
        return 0;
    if (CL(cell) == prior_cell) {
        uint32 interval;
        if (!cfp_private(reference, 0x6180, NULL, 0, &interval))
            return 0;
        *double_click = ticks - prior_ticks <= interval;
    }
    const uint32 begin[] = {list, modifiers, selection_address};
    if (!cfp_private(reference, 0x4550, begin, NELEM(begin), NULL))
        return 0;
    uint32 down;
    do {
        if (!cfp_get(list, &record) || !cfp_write(record + 0x30, CL(mouse)))
            return 0;
        if (procedure) {
            uint32 proceed;
            if (!lists_companion_click_callback(reference, procedure, CL(mouse), &proceed))
                return 0;
            if (!(Byte)proceed)
                return 1;
        }
        const uint32 scroll[] = {list, mouse_address};
        if (!cfp_private(reference, 0x4360, scroll, NELEM(scroll), NULL))
            return 0;
        const uint32 clamp[] = {view_address, CL(mouse)};
        uint32 pinned;
        if (!cfp_private(reference, 0x6210, clamp, NELEM(clamp), &pinned))
            return 0;
        mouse = CL(pinned);
        const uint32 select[] = {list, selection_address, cell_address, US_TO_SYN68K(&previous_cell)};
        if (!cfp_private(reference, 0x4c28, point_to_cell, NELEM(point_to_cell), NULL) ||
            !cfp_private(reference, 0x448c, select, NELEM(select), NULL))
            return 0;
        previous_cell = cell;
        if (!cfp_private(reference, 0x6228, &mouse_address, 1, NULL) || !cfp_private(reference, 0x6240, NULL, 0, &down))
            return 0;
    } while ((Byte)down);
    return 1;
}

static int carbon_list__eLClick(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = lists_companion_reference("_eLClick", 0xdc8, call, &reference);
    if (disposition != 1)
        return disposition == 2;

    const uint32 list = call->words[2];
    const uint32 point = call->words[0], modifiers = call->words[1];
    call->words[0] = 0;
    if (!list)
        return 1;
    _Alignas(4) uint32 saved_port = 0;
    const uint32 output = US_TO_SYN68K(&saved_port);
    uint32 port;
    if (!cfp_private(&reference, 0x5c28, &output, 1, NULL) || !cfp_private(&reference, 0x2630, &list, 1, &port) ||
        !cfp_private(&reference, 0x5e80, &port, 1, NULL))
        return 0;
    const bool tracked = lists_companion_track_click(&reference, list, port, point, modifiers, &call->words[0]);
    const uint32 restore = CL(saved_port);
    return cfp_private(&reference, 0x5e80, &restore, 1, NULL) && tracked;
}

#endif
