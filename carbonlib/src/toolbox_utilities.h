/*+===================================================================
  File:      toolbox_utilities.h

  Summary:   Native System 9 ToolboxUtils entry bodies for the Carbon bridge.

  Classes:   None.

  Functions: Private PowerPC frame handlers for the ToolboxUtils export table.

  Origin:    C reconstruction of the local System 9 ToolboxUtils PEF.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_TOOLBOX_UTILITIES_H
#define ROMAW_CARBON_TOOLBOX_UTILITIES_H

/* Use the initialized system fragment's layout and keep its fallback for
   other revisions. The result follows the existing frame-dispatch convention. */
static int toolbox_utils_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                   ROMlib_carbon_reference* reference)
{
    if (!ROMlib_carbon_load_reference("ToolboxUtils", name, reference))
        return 0;
    if (reference->code_offset == offset && reference->code_size == 0x8894 && reference->toc &&
        !reference->toc_offset && reference->toc_size == 0xf90)
        return 1;
    return ROMlib_carbon_invoke_frame(reference->function, call) ? 2 : 0;
}

static int toolbox_utils_checksum(uint32 address, uint32 length, uint32* result)
{
    if (length > INT32_MAX)
        return 0;
    const Byte* input = length ? ROMlib_carbon_guest_memory(address, length, 0) : NULL;
    if (length && !input)
        return 0;
    uint32 plain = 0, rotated = 0;
    while (length >= 4) {
        uint32 word;
        memcpy(&word, input, 4);
        word = CL(word);
        plain += word;
        rotated += word;
        rotated = (rotated << 2) | (rotated >> 30);
        input += 4;
        length -= 4;
    }
    uint32 tail = 0;
    for (uint32 i = 0; i < length; ++i)
        tail |= (uint32)input[i] << (24 - i * 8);
    *result = ((plain + tail) & 0x55555555u) | ((rotated + tail) & 0xaaaaaaaau);
    return 1;
}

static int carbon_tbu_CheckSumDataPtr(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("CheckSumDataPtr", 0x528, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    return toolbox_utils_checksum(call->words[0], call->words[1], &call->words[0]);
}

static int carbon_tbu_CheckSumDataHandle(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("CheckSumDataHandle", 0x5ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 length, address;
    return cfp_private(&reference, 0x7c14, call->words, 1, &length) && cfp_get(call->words[0], &address) &&
           toolbox_utils_checksum(address, length, &call->words[0]);
}

static int carbon_tbu_memswap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("memswap", 0x3a30, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 length = call->words[2];
    if (!length)
        return 1;
    Byte* first = ROMlib_carbon_guest_memory(call->words[0], length, 1);
    Byte* second = ROMlib_carbon_guest_memory(call->words[1], length, 1);
    if (!first || !second)
        return 0;
    const uint32 words = length & ~3u;
    for (uint32 i = 0; i < words; i += 4) {
        uint32 previous, replacement;
        memcpy(&previous, first + i, 4);
        memcpy(&replacement, second + i, 4);
        memcpy(first + i, &replacement, 4);
        memcpy(second + i, &previous, 4);
    }
    for (uint32 i = words; i < length; ++i) {
        const Byte previous = first[i];
        first[i] = second[i];
        second[i] = previous;
    }
    call->words[0] += length - (length % 4 != 0);
    return 1;
}

static int toolbox_utils_set_handle_lock(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool lock)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 state;
    if (!cfp_private(&reference, 0x7b6c, call->words, 1, &state))
        return 0;
    Byte* previous = ROMlib_carbon_guest_memory(call->words[1], 1, 1);
    if (!previous)
        return 0;
    *previous = (Byte)state;
    const bool changed = ((state & 0x80) != 0) != lock;
    if (changed && !cfp_private(&reference, lock ? 0x7b84 : 0x7e24, call->words, 1, NULL))
        return 0;
    call->words[0] = changed;
    return 1;
}

static int carbon_tbu_HGetStateLock(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_set_handle_lock(call, "HGetStateLock", 0x3b44, true);
}

static int carbon_tbu_HGetStateUnlock(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_set_handle_lock(call, "HGetStateUnlock", 0x3ba4, false);
}

static int toolbox_utils_port_screen(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, bool offscreen)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0];
    uint32 buffering, storage, shape;
    if (port > UINT32_MAX - 0x60 || !cfp_get(port + 0x5c, &buffering))
        return 0;
    if (buffering) {
        call->words[0] = offscreen;
        return 1;
    }
    if (!cfp_get(port + 2, &storage) || !cfp_get(port + 6, &shape))
        return 0;
    if ((shape & 0x80000000u) && (!cfp_get(storage, &storage) || !cfp_get(storage, &storage)))
        return 0;
    uint32 screen;
    if (!cfp_get(0x824, &screen))
        return 0;
    call->words[0] = storage == screen;
    return 1;
}

static int carbon_tbu_IsPortOnscreen(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_port_screen(call, "IsPortOnscreen", 0x3f38, false);
}

static int carbon_tbu_ShouldDrawOffscreen(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_port_screen(call, "ShouldDrawOffscreen", 0x3f84, true);
}

static int toolbox_utils_stack_field(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32 field)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, offset, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 stack;
    return cfp_get(call->words[0], &stack) && stack <= UINT32_MAX - field &&
           cfp_get(stack + field, &call->words[0]);
}

static int carbon_tbu_CountStackListElements(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_stack_field(call, "CountStackListElements", 0x2da8, 0x1c);
}

static int carbon_tbu_GetStackListElementSize(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_stack_field(call, "GetStackListElementSize", 0x2db4, 0x20);
}

static int carbon_tbu_GetStackListHeaderSize(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_stack_field(call, "GetStackListHeaderSize", 0x2dc0, 0);
}

static int toolbox_utils_read_stack_element(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                            uint32 index, uint32 output)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 stack, count;
    if (!cfp_get(call->words[0], &stack) || stack > UINT32_MAX - 0x24 || !cfp_get(stack + 0x1c, &count))
        return 0;
    if (index == UINT32_MAX)
        index = count;
    if (!index || index > count) {
        call->words[0] = (uint32)-146;
        return 1;
    }
    uint32 header, width;
    if (!cfp_get(stack, &header) || !cfp_get(stack + 0x20, &width))
        return 0;
    const uint64 source = (uint64)stack + header + (uint64)(index - 1) * width;
    if (source > UINT32_MAX || width > INT32_MAX)
        return 0;
    const uint32 move[] = {(uint32)source, output, width};
    if (!cfp_private(&reference, 0x7b0c, move, NELEM(move), NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_tbu_GetStackListElementFromIndex(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_read_stack_element(call, "GetStackListElementFromIndex", 0x2654, call->words[1], call->words[2]);
}

static int carbon_tbu_TopOfStackList(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_read_stack_element(call, "TopOfStackList", 0x2898, UINT32_MAX, call->words[1]);
}

static int carbon_tbu_BottomOfStackList(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_read_stack_element(call, "BottomOfStackList", 0x2930, 1, call->words[1]);
}

static int carbon_tbu_HeadOfStackList(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_read_stack_element(call, "HeadOfStackList", 0x2b70, 1, call->words[1]);
}

static int carbon_tbu_TailOfStackList(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_read_stack_element(call, "TailOfStackList", 0x2c08, UINT32_MAX, call->words[1]);
}

static int carbon_tbu_GetFlatStackListSize(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("GetFlatStackListSize", 0x311c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 stack, header, payload;
    if (!cfp_get(call->words[0], &stack) || stack > UINT32_MAX - 0x18 ||
        !cfp_get(stack, &header) || !cfp_get(stack + 0x14, &payload))
        return 0;
    call->words[0] = header + payload;
    return 1;
}

struct toolbox_utils_stack {
    uint32 address;
    uint32 header;
    uint32 allocation;
    uint32 capacity;
    uint32 count;
    uint32 width;
    uint32 increment;
};

static int toolbox_utils_read_stack(uint32 handle, struct toolbox_utils_stack* stack)
{
    return cfp_get(handle, &stack->address) && stack->address <= UINT32_MAX - 0x28 &&
           cfp_get(stack->address, &stack->header) && cfp_get(stack->address + 0x14, &stack->allocation) &&
           cfp_get(stack->address + 0x18, &stack->capacity) && cfp_get(stack->address + 0x1c, &stack->count) &&
           cfp_get(stack->address + 0x20, &stack->width) && cfp_get(stack->address + 0x24, &stack->increment);
}

static int toolbox_utils_resize_stack(const ROMlib_carbon_reference* reference, uint32 handle, uint32 size,
                                      uint32* error)
{
    const uint32 args[] = {handle, size};
    uint32 status;
    if (!cfp_private(reference, 0x7c2c, args, NELEM(args), NULL) ||
        !cfp_private(reference, 0x7af4, NULL, 0, &status))
        return 0;
    *error = (uint32)(int32)(int16)status;
    return 1;
}

static int toolbox_utils_new_stack(const ROMlib_carbon_reference* reference, ROMlib_carbon_ppc_frame* call, bool system)
{
    const uint32 width = call->words[0], capacity = call->words[1], output = call->words[4];
    const uint64 allocation = (uint64)width * capacity;
    if (allocation > INT32_MAX - 0x28) {
        call->words[0] = (uint32)memFullErr;
        return cfp_write(output, 0);
    }
    const uint32 size = (uint32)allocation + 0x28;
    uint32 handle;
    if (!cfp_private(reference, 0x8334, &size, 1, &handle))
        return 0;
    if (!handle) {
        uint32 error;
        if (!cfp_private(reference, 0x7af4, NULL, 0, &error))
            return 0;
        call->words[0] = (uint32)(int32)(int16)error;
        return cfp_write(output, 0);
    }
    uint32 address;
    if (!cfp_get(handle, &address))
        return 0;
    const uint32 header[] = {0x28, call->words[2], call->words[3], system, 0, (uint32)allocation,
                             capacity, 0, width, capacity};
    for (unsigned i = 0; i < NELEM(header); ++i) {
        if (!cfp_write(address + i * 4, header[i]))
            return 0;
    }
    call->words[0] = 0;
    return cfp_write(output, handle);
}

static int carbon_tbu_NewStackList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("NewStackList", 0x210c, call, &reference);
    return disposition == 1 ? toolbox_utils_new_stack(&reference, call, false) : disposition == 2;
}

static int carbon_tbu_NewStackListSys(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("NewStackListSys", 0x2150, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 previous, system;
    if (!cfp_private(&reference, 0x7ca4, NULL, 0, &previous) || !cfp_private(&reference, 0x7cec, NULL, 0, &system) ||
        !cfp_private(&reference, 0x7d04, &system, 1, NULL))
        return 0;
    const int created = toolbox_utils_new_stack(&reference, call, true);
    return cfp_private(&reference, 0x7d04, &previous, 1, NULL) && created;
}

static int carbon_tbu_DisposeStackList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("DisposeStackList", 0x232c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 error;
    if (!cfp_private(&reference, 0x7c74, call->words, 1, NULL) ||
        !cfp_private(&reference, 0x7af4, NULL, 0, &error))
        return 0;
    call->words[0] = (uint32)(int32)(int16)error;
    return 1;
}

static int carbon_tbu_ClearStackList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("ClearStackList", 0x2290, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    struct toolbox_utils_stack stack;
    if (!toolbox_utils_read_stack(handle, &stack))
        return 0;
    call->words[0] = 0;
    if (!stack.count && stack.capacity <= stack.increment)
        return 1;
    const uint64 size = (uint64)stack.width * stack.increment + 0x28;
    if (size > INT32_MAX || !toolbox_utils_resize_stack(&reference, handle, size, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    return cfp_get(handle, &stack.address) && cfp_write(stack.address + 0x18, stack.increment) &&
           cfp_write(stack.address + 0x1c, 0);
}

static int toolbox_utils_move(const ROMlib_carbon_reference* reference, uint32 src, uint32 dst, uint32 size)
{
    const uint32 args[] = {src, dst, size};
    return cfp_private(reference, 0x7b0c, args, NELEM(args), NULL);
}

static int carbon_tbu_CopyStackList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("CopyStackList", 0x235c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0], source = call->words[1];
    uint32 copy, size;
    if (!cfp_private(&reference, 0x7c14, &source, 1, &size) ||
        !cfp_private(&reference, 0x7d1c, &size, 1, &copy))
        return 0;
    if (!copy) {
        uint32 error;
        if (!cfp_private(&reference, 0x7af4, NULL, 0, &error))
            return 0;
        call->words[0] = (uint32)(int32)(int16)error;
        return cfp_write(output, 0);
    }
    uint32 origin, destination;
    if (!cfp_get(source, &origin) || !cfp_get(copy, &destination) ||
        !toolbox_utils_move(&reference, origin, destination, size) || !cfp_write(output, copy)) {
        cfp_private(&reference, 0x7c74, &copy, 1, NULL);
        return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int toolbox_utils_change_capacity(const ROMlib_carbon_reference* reference, uint32 handle,
                                        struct toolbox_utils_stack* stack, bool grow, uint32* error)
{
    const uint64 change = (uint64)stack->width * stack->increment;
    uint32 size;
    if (!cfp_private(reference, 0x7c14, &handle, 1, &size))
        return 0;
    if (!stack->increment || size > INT32_MAX ||
        (grow ? change + size > INT32_MAX || change + stack->allocation > UINT32_MAX ||
                    stack->increment > UINT32_MAX - stack->capacity
              : change > size || change > stack->allocation || stack->increment > stack->capacity)) {
        *error = (uint32)memFullErr;
        return 1;
    }
    const uint32 delta = (uint32)change;
    if (!toolbox_utils_resize_stack(reference, handle, grow ? size + delta : size - delta, error))
        return 0;
    if (*error)
        return 1;
    stack->capacity = grow ? stack->capacity + stack->increment : stack->capacity - stack->increment;
    stack->allocation = grow ? stack->allocation + delta : stack->allocation - delta;
    return cfp_get(handle, &stack->address) && cfp_write(stack->address + 0x18, stack->capacity) &&
           cfp_write(stack->address + 0x14, stack->allocation);
}

static int toolbox_utils_write_stack(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                    uint32 index, uint32 input, bool insert)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    struct toolbox_utils_stack stack;
    if (!toolbox_utils_read_stack(handle, &stack) || stack.count == UINT32_MAX)
        return 0;
    if (insert && index == UINT32_MAX - 1)
        index = stack.count + 1;
    if (!index || index > stack.count + insert) {
        call->words[0] = (uint32)-146;
        return 1;
    }
    if (insert && stack.count == stack.capacity) {
        if (!toolbox_utils_change_capacity(&reference, handle, &stack, true, &call->words[0]))
            return 0;
        if (call->words[0])
            return 1;
    }
    const uint64 target = (uint64)stack.address + stack.header + (uint64)(index - 1) * stack.width;
    const uint64 shifted = insert ? (uint64)(stack.count + 1 - index) * stack.width : 0;
    if (target + shifted + stack.width > UINT32_MAX || shifted > INT32_MAX || stack.width > INT32_MAX)
        return 0;
    if (insert && !cfp_write(stack.address + 0x1c, stack.count + 1))
        return 0;
    if (shifted && !toolbox_utils_move(&reference, target, target + stack.width, shifted))
        return 0;
    if (!toolbox_utils_move(&reference, input, target, stack.width))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int toolbox_utils_remove_stack(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                     uint32 index, uint32 output)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0];
    struct toolbox_utils_stack stack;
    if (!toolbox_utils_read_stack(handle, &stack))
        return 0;
    if (index == UINT32_MAX)
        index = stack.count;
    if (!index || index > stack.count) {
        call->words[0] = (uint32)-146;
        return 1;
    }
    const uint64 target = (uint64)stack.address + stack.header + (uint64)(index - 1) * stack.width;
    const uint64 shifted = (uint64)(stack.count - index) * stack.width;
    if (target + shifted + stack.width > UINT32_MAX || shifted > INT32_MAX || stack.width > INT32_MAX)
        return 0;
    if (output && !toolbox_utils_move(&reference, target, output, stack.width))
        return 0;
    if (shifted && !toolbox_utils_move(&reference, target + stack.width, target, shifted))
        return 0;
    if (!cfp_get(handle, &stack.address) || !cfp_write(stack.address + 0x1c, --stack.count))
        return 0;
    while (stack.capacity > (uint64)stack.count + stack.increment) {
        uint32 error;
        if (!toolbox_utils_change_capacity(&reference, handle, &stack, false, &error))
            return 0;
        if (error)
            break;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_tbu_InsertStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_write_stack(call, "InsertStackListElement", 0x23f4, call->words[1], call->words[2], true);
}

static int carbon_tbu_ReplaceStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_write_stack(call, "ReplaceStackListElement", 0x24f4, call->words[1], call->words[2], false);
}

static int carbon_tbu_PushStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_write_stack(call, "PushStackListElement", 0x26f0, UINT32_MAX - 1, call->words[1], true);
}

static int carbon_tbu_EnqueueStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_write_stack(call, "EnqueueStackListElement", 0x29c8, UINT32_MAX - 1, call->words[1], true);
}

static int carbon_tbu_RemoveStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_remove_stack(call, "RemoveStackListElement", 0x2550, call->words[1], 0);
}

static int carbon_tbu_PopStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_remove_stack(call, "PopStackListElement", 0x2718, UINT32_MAX, call->words[1]);
}

static int carbon_tbu_DequeueStackListElement(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_remove_stack(call, "DequeueStackListElement", 0x29f0, 1, call->words[1]);
}

static int toolbox_utils_search_stack(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                     bool first_word_only)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], key = call->words[1], index_address = call->words[2];
    uint32 index, prior;
    if (!cfp_get(index_address, &index))
        return 0;
    if (!index && !cfp_write(index_address, 1))
        return 0;
    if (!cfp_private(&reference, 0x7b6c, &handle, 1, &prior) ||
        !cfp_private(&reference, 0x7b84, &handle, 1, NULL))
        return 0;

    struct toolbox_utils_stack stack;
    bool found = false;
    int ok = toolbox_utils_read_stack(handle, &stack);
    index = index ? index : 1;
    if (ok && stack.count == UINT32_MAX)
        ok = 0;
    while (ok && !found && index <= stack.count) {
        const uint64 address = (uint64)stack.address + stack.header + (uint64)(index - 1) * stack.width;
        uint32 match;
        if (address > UINT32_MAX) {
            ok = 0;
            break;
        }
        if (first_word_only)
            found = (ok = cfp_get(address, &match)) && match == key;
        else {
            const uint32 compare[] = {(uint32)address, key};
            found = (ok = cfp_callback(call->words[3], compare, NELEM(compare), &match)) && (match & 255);
        }
        if (!found)
            ++index;
    }
    const uint32 restore[] = {handle, prior};
    if (!cfp_private(&reference, 0x7bcc, restore, NELEM(restore), NULL) || !ok)
        return 0;
    call->words[0] = found;
    return cfp_write(index_address, index);
}

static int carbon_tbu_SearchStackList(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_search_stack(call, "SearchStackList", 0x2dcc, false);
}

static int carbon_tbu_SearchStackListFirstFourBytes(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_search_stack(call, "SearchStackListFirstFourBytes", 0x2eac, true);
}

static int carbon_tbu_ConvertAndAppendStackList(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("ConvertAndAppendStackList", 0x2f78, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 source = call->words[0], destination = call->words[1], callback_slot = call->words[2];
    struct toolbox_utils_stack from, to;
    if (!toolbox_utils_read_stack(source, &from) || !toolbox_utils_read_stack(destination, &to) ||
        from.width > INT32_MAX || to.width > INT32_MAX)
        return 0;
    uint32 buffer, status = 0, prior = 0;
    if (!cfp_private(&reference, 0x831c, &to.width, 1, &buffer))
        return 0;
    if (!buffer) {
        if (!cfp_private(&reference, 0x7af4, NULL, 0, &status))
            return 0;
        call->words[0] = (uint32)(int32)(int16)status;
        return 1;
    }
    int locked = cfp_private(&reference, 0x7b6c, &source, 1, &prior) &&
                 cfp_private(&reference, 0x7b84, &source, 1, NULL);
    int ok = locked && cfp_get(source, &from.address);
    const uint32 clear[] = {buffer, to.width};
    for (uint32 i = 0; ok && i < from.count; ++i) {
        const uint64 element = (uint64)from.address + from.header + (uint64)i * from.width;
        if (element > UINT32_MAX || !cfp_private(&reference, 0x7d64, clear, NELEM(clear), NULL)) {
            ok = 0;
            break;
        }
        if (callback_slot) {
            uint32 callback;
            const uint32 args[] = {source, (uint32)element, from.width, destination, buffer, to.width};
            ok = cfp_get(callback_slot, &callback) && cfp_callback(callback, args, NELEM(args), &status);
            status &= 255;
            if (!ok || !status)
                break;
        }
        else if (!toolbox_utils_move(&reference, element, buffer, MIN(from.width, to.width))) {
            ok = 0;
            break;
        }
        ROMlib_carbon_ppc_frame append = {.words = {destination, buffer}};
        ok = carbon_tbu_PushStackListElement(&append);
        status = append.words[0];
        if (status)
            break;
    }
    const int freed = cfp_private(&reference, 0x7b24, &buffer, 1, NULL);
    const uint32 restore[] = {source, prior};
    const int restored = !locked || cfp_private(&reference, 0x7bcc, restore, NELEM(restore), NULL);
    call->words[0] = status;
    return freed && restored && ok;
}

static int carbon_tbu_FlattenStackListToBuffer(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("FlattenStackListToBuffer", 0x3130, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    struct toolbox_utils_stack stack;
    const uint32 destination = call->words[1], used = call->words[3];
    if (!toolbox_utils_read_stack(call->words[0], &stack))
        return 0;
    const uint64 extent = (uint64)stack.header + stack.allocation;
    const uint64 initialized = (uint64)stack.header + (uint64)stack.count * stack.width;
    if (extent > INT32_MAX || initialized > INT32_MAX || call->words[2] > INT32_MAX)
        return 0;
    const uint32 length = MIN((uint32)extent, call->words[2]);
    if (used && !cfp_write(used, extent))
        return 0;
    const uint32 copied = MIN((uint32)initialized, length);
    if (!toolbox_utils_move(&reference, stack.address, destination, copied))
        return 0;
    const uint32 clear[] = {destination + copied, length - copied};
    if (length != copied && !cfp_private(&reference, 0x7d64, clear, NELEM(clear), NULL))
        return 0;
    call->words[0] = 0;
    return 1;
}

static int carbon_tbu_ReplaceStackListFromFlatBuffer(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("ReplaceStackListFromFlatBuffer", 0x3200, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], input = call->words[1], length = call->words[2];
    uint32 data;
    if (!toolbox_utils_resize_stack(&reference, handle, length, &call->words[0]))
        return 0;
    if (call->words[0])
        return 1;
    return cfp_get(handle, &data) && toolbox_utils_move(&reference, input, data, length);
}

static int toolbox_utils_process_manager(int16* present)
{
    uint32 process, record;
    if (!cfp_get(0x2b6, &process) || process > UINT32_MAX - 0x12c || !cfp_get(process + 0x128, &record))
        return 0;
    *present = (int16)(record >> 16);
    return 1;
}

static int carbon_tbu_HLTBProcessManagerExists(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBProcessManagerExists", 0x928, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    call->words[0] = (uint32)(int32)present;
    return 1;
}

static int toolbox_utils_process_switching(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, uint32 worker)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    if (!present)
        return cfp_get(0x2b6, &call->words[0]);
    return cfp_private(&reference, worker, NULL, 0, &call->words[0]);
}

static int carbon_tbu_HLTBEnableProcessSwitching(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_process_switching(call, "HLTBEnableProcessSwitching", 0x934, 0x7f14);
}

static int carbon_tbu_HLTBDisableProcessSwitching(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_process_switching(call, "HLTBDisableProcessSwitching", 0x968, 0x7efc);
}

static int toolbox_utils_system_process(uint32 process, uint32* matches)
{
    uint32 high, low;
    if (process > UINT32_MAX - 8 || !cfp_get(process, &high) || !cfp_get(process + 4, &low))
        return 0;
    *matches = high == 0 && low == 1;
    return 1;
}

static int carbon_tbu_HLTBGetSystemProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBGetSystemProcess", 0x12b0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 process = call->words[0];
    return process <= UINT32_MAX - 8 && cfp_write(process, 0) && cfp_write(process + 4, 1);
}

static int carbon_tbu_HLTBIsSystemProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBIsSystemProcess", 0x12d4, call, &reference);
    return disposition == 1 ? toolbox_utils_system_process(call->words[0], &call->words[0]) : disposition == 2;
}

static int toolbox_utils_compare_process(const ROMlib_carbon_reference* reference, uint32 first, uint32 second,
                                        bool check_error, uint32* result)
{
    _Alignas(8) Byte equal = 1;
    const uint32 args[] = {first, second, US_TO_SYN68K(&equal)};
    uint32 error;
    if (!cfp_private(reference, 0x7bb4, args, NELEM(args), &error))
        return 0;
    *result = !check_error || !(int16)error ? equal : 0;
    return 1;
}

static int carbon_tbu_HLTBIsSameProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBIsSameProcess", 0x99c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    const uint32 first = call->words[0], second = call->words[1];
    if ((Byte)present)
        return toolbox_utils_compare_process(&reference, first, second, true, &call->words[0]);
    const void* left = ROMlib_carbon_guest_memory(first, 8, 0);
    const void* right = ROMlib_carbon_guest_memory(second, 8, 0);
    if (!left || !right)
        return 0;
    call->words[0] = memcmp(left, right, 8) == 0;
    return 1;
}

static int toolbox_utils_is_process(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, uint32 worker)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    const uint32 process = call->words[0];
    if (!(Byte)present)
        return toolbox_utils_system_process(process, &call->words[0]);
    _Alignas(16) uint32 first[2], second[2] = {0};
    const void* input = ROMlib_carbon_guest_memory(process, 8, 0);
    if (!input)
        return 0;
    memcpy(first, input, sizeof(first));
    const uint32 target = US_TO_SYN68K(second);
    return cfp_private(&reference, worker, &target, 1, NULL) &&
           toolbox_utils_compare_process(&reference, US_TO_SYN68K(first), target, true, &call->words[0]);
}

static int carbon_tbu_HLTBIsCurrentProcess(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_is_process(call, "HLTBIsCurrentProcess", 0xa1c, 0x7b54);
}

static int carbon_tbu_HLTBIsFrontProcess(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_is_process(call, "HLTBIsFrontProcess", 0xaac, 0x7ecc);
}

static int carbon_tbu_HLTBIsCurrentProcessFrontProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBIsCurrentProcessFrontProcess", 0xb3c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    call->words[0] = 1;
    if (!(Byte)present)
        return 1;
    _Alignas(16) uint32 front[2] = {0}, current[2] = {0};
    const uint32 from = US_TO_SYN68K(front), to = US_TO_SYN68K(current);
    return cfp_private(&reference, 0x7ecc, &from, 1, NULL) &&
           cfp_private(&reference, 0x7b54, &to, 1, NULL) &&
           toolbox_utils_compare_process(&reference, from, to, false, &call->words[0]);
}

static int toolbox_utils_get_process(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, uint32 worker,
                                    bool next)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    int16 present;
    if (!toolbox_utils_process_manager(&present))
        return 0;
    void* destination = ROMlib_carbon_guest_memory(call->words[0], 8, 1);
    if (!destination)
        return 0;
    _Alignas(16) uint32 serial[2] = {0, CL(1)};
    if (next)
        memcpy(serial, destination, sizeof(serial));
    uint32 status = next ? (uint32)-600 : 0;
    const uint32 guest = US_TO_SYN68K(serial);
    if ((Byte)present && !cfp_private(&reference, worker, &guest, 1, &status))
        return 0;
    memcpy(destination, serial, sizeof(serial));
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_tbu_HLTBGetCurrentProcess(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_get_process(call, "HLTBGetCurrentProcess", 0xba0, 0x7ee4, false);
}

static int carbon_tbu_HLTBGetFrontProcess(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_get_process(call, "HLTBGetFrontProcess", 0xc0c, 0x7ecc, false);
}

static int carbon_tbu_HLTBGetNextProcess(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_get_process(call, "HLTBGetNextProcess", 0xc78, 0x7e6c, true);
}

static int carbon_tbu_HLTBFindProcess(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBFindProcess", 0xce8, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(16) uint32 serial[2] = {0}, info[15] = {CL(0x3c)};
    const uint32 pointer = US_TO_SYN68K(serial), args[] = {pointer, US_TO_SYN68K(info)};
    uint32 status;
    for (;;) {
        if (!cfp_private(&reference, 0x7e6c, &pointer, 1, &status))
            return 0;
        if ((int16)status)
            break;
        if (!cfp_private(&reference, 0x7e54, args, NELEM(args), &status))
            return 0;
        if ((int16)status || (CL(info[4]) == call->words[1] && CL(info[5]) == call->words[2]))
            break;
    }
    const uint32 out = call->words[0];
    call->words[0] = (uint32)(int32)(int16)status;
    return out <= UINT32_MAX - 8 && cfp_write(out, CL(serial[0])) && cfp_write(out + 4, CL(serial[1]));
}

static int carbon_tbu_HLTBYieldBlueTask(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBYieldBlueTask", 0xd94, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    if (!cfp_toc(&reference, 0x10))
        return 1;
    _Alignas(16) uint32 now[2], deadline[2];
    const uint32 sample = US_TO_SYN68K(now), target = US_TO_SYN68K(deadline);
    if (!cfp_private(&reference, 0x7e84, &sample, 1, NULL))
        return 0;
    const uint32 delay[] = {target, 0, 0xfeadd0, CL(now[0]), CL(now[1])};
    return cfp_private(&reference, 0x7e9c, delay, NELEM(delay), NULL) &&
           cfp_private(&reference, 0x7eb4, &target, 1, &call->words[0]);
}

static int toolbox_utils_read_byte(uint32 address, Byte* value)
{
    const Byte* byte = ROMlib_carbon_guest_memory(address, 1, 0);
    if (!byte)
        return 0;
    *value = *byte;
    return 1;
}

static int toolbox_utils_write_half(uint32 address, uint16 value)
{
    void* memory = ROMlib_carbon_guest_memory(address, 2, 1);
    if (!memory)
        return 0;
    value = CW(value);
    memcpy(memory, &value, 2);
    return 1;
}

static int toolbox_utils_pattern(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, uint32 worker)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(16) uint32 current = 0, manager = 0;
    const uint32 port = US_TO_SYN68K(&current), manager_port = US_TO_SYN68K(&manager);
    if (!cfp_private(&reference, 0x7f2c, &port, 1, NULL) || !cfp_private(&reference, 0x7f44, &manager_port, 1, NULL))
        return 0;
    if (current != manager)
        return cfp_private(&reference, worker, call->words, 1, NULL);
    uint32 previous, system;
    if (!cfp_private(&reference, 0x7ca4, NULL, 0, &previous) || !cfp_private(&reference, 0x7cec, NULL, 0, &system) ||
        !cfp_private(&reference, 0x7d04, &system, 1, NULL))
        return 0;
    const int changed = cfp_private(&reference, worker, call->words, 1, NULL);
    return cfp_private(&reference, 0x7d04, &previous, 1, NULL) && changed;
}

static int carbon_tbu_SafePenPat(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_pattern(call, "SafePenPat", 0x179c, 0x7f74);
}

static int carbon_tbu_SafeBackPat(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_pattern(call, "SafeBackPat", 0x1830, 0x7f5c);
}

static int toolbox_utils_color_table(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool set)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], color = call->words[2];
    const int16 requested = (int16)call->words[1];
    if (handle) {
        uint32 table, packed;
        if (!cfp_get(handle, &table) || table > UINT32_MAX - 8 || !cfp_get(table + 4, &packed))
            return 0;
        const int16 count = (int16)(packed + 1);
        for (int16 i = 0; i < count; ++i) {
            const uint32 offset = 8 + i * 8;
            if (table > UINT32_MAX - offset - 8 || !cfp_get(table + offset, &packed))
                return 0;
            if ((int16)(packed >> 16) == requested)
                return set ? cfp_move(table + offset + 2, color, 6) : cfp_move(color, table + offset + 2, 6);
        }
    }
    return set || cfp_clear(color, 6);
}

static int carbon_tbu_GetColorTableColor(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_color_table(call, "GetColorTableColor", 0x18c4, false);
}

static int carbon_tbu_SetColorTableColor(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_color_table(call, "SetColorTableColor", 0x1940, true);
}

static int carbon_tbu_TestControlFeature(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("TestControlFeature", 0x1b00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 bits = 0;
    const uint32 args[] = {call->words[0], US_TO_SYN68K(&bits)};
    uint32 status;
    if (!cfp_private(&reference, 0x81e4, args, NELEM(args), &status))
        return 0;
    const uint32 mask = call->words[1];
    call->words[0] = !(int16)status && (CL(bits) & mask) == mask;
    return 1;
}

static int toolbox_utils_text_measure(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 text = call->words[0], length = call->words[1], output = call->words[2];
    const uint32 advance[] = {text, 0, length};
    Byte modern;
    if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0xbe8, &modern))
        return 0;
    if (entry == 0x1db8)
        return cfp_private(&reference, 0x82a4, advance, NELEM(advance), &call->words[0]);
    if (entry == 0x1d94 || (entry == 0x1d24 && !modern))
        return cfp_private(&reference, 0x82bc, &text, 1, &call->words[0]);
    _Alignas(16) Rect bounds = {0};
    if (modern) {
        uint32 args[] = {length, text, entry == 0x1bb8 ? output : US_TO_SYN68K(&bounds)};
        if (entry == 0x1d24) {
            Byte count;
            if (!toolbox_utils_read_byte(text, &count))
                return 0;
            args[0] = count;
            args[1] = text + 1;
        }
        if (!cfp_private(&reference, 0x82d4, args, NELEM(args), NULL))
            return 0;
        const int16 left = CW(bounds.left), right = CW(bounds.right);
        if (entry == 0x1d24) {
            call->words[0] = (uint32)(int32)(right - MIN(left, 0));
            return 1;
        }
        if (entry == 0x1c9c && !toolbox_utils_write_half(output, right - left))
            return 0;
    }
    else {
        uint32 width;
        _Alignas(8) uint32 port = 0;
        const uint32 port_arg = US_TO_SYN68K(&port);
        if ((entry == 0x1bb8 && !cfp_private(&reference, 0x7f2c, &port_arg, 1, NULL)) ||
            !cfp_private(&reference, 0x82a4, advance, NELEM(advance), &width))
            return 0;
        if (entry == 0x1c9c) {
            if (!toolbox_utils_write_half(output, width))
                return 0;
        }
        else {
            uint32 error, pen;
            _Alignas(8) uint16 font[4] = {0};
            const uint32 font_arg = US_TO_SYN68K(font);
            if (!cfp_private(&reference, 0x82ec, NULL, 0, &error) ||
                !cfp_private(&reference, 0x8304, &font_arg, 1, NULL) || !cfp_get(CL(port) + 0x30, &pen))
                return 0;
            const int16 vertical = pen >> 16, horizontal = pen;
            if (!toolbox_utils_write_half(output + 2, horizontal) ||
                !toolbox_utils_write_half(output + 6, horizontal + width) ||
                !toolbox_utils_write_half(output, vertical - (int16)CW(font[0])) ||
                !toolbox_utils_write_half(output + 4, vertical + (int16)CW(font[1])))
                return 0;
            call->words[0] = (uint32)(int32)(int16)error;
            return 1;
        }
    }
    uint32 status;
    if (!cfp_private(&reference, 0x82ec, NULL, 0, &status))
        return 0;
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_tbu_ToolboxGetTextBounds(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_text_measure(call, "ToolboxGetTextBounds", 0x1bb8);
}

static int carbon_tbu_ToolboxGetTextWidth(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_text_measure(call, "ToolboxGetTextWidth", 0x1c9c);
}

static int carbon_tbu_ToolboxGetStringWidth(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_text_measure(call, "ToolboxGetStringWidth", 0x1d24);
}

static int carbon_tbu_ToolboxGetStringPenAdvance(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_text_measure(call, "ToolboxGetStringPenAdvance", 0x1d94);
}

static int carbon_tbu_ToolboxGetTextPenAdvance(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_text_measure(call, "ToolboxGetTextPenAdvance", 0x1db8);
}


static int carbon_tbu_SetHandleSizeClear(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SetHandleSizeClear", 0x3ac4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 handle = call->words[0], size = call->words[1];
    uint32 previous;
    if (!cfp_private(&reference, 0x7c14, &handle, 1, &previous) ||
        !toolbox_utils_resize_stack(&reference, handle, size, &call->words[0]))
        return 0;
    if (call->words[0] || (int32)size <= (int32)previous)
        return 1;
    uint32 data;
    if (!cfp_get(handle, &data))
        return 0;
    const uint32 clear[] = {data + previous, size - previous};
    return cfp_private(&reference, 0x7d64, clear, NELEM(clear), NULL);
}

static int carbon_tbu_NewRgnSys(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("NewRgnSys", 0x3d00, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 size = 10;
    uint32 handle, data;
    if (!cfp_private(&reference, 0x7c44, &size, 1, &handle))
        return 0;
    call->words[0] = handle;
    return !handle || (cfp_get(handle, &data) && toolbox_utils_write_half(data, size) && cfp_clear(data + 2, 8));
}

static int carbon_tbu_IsPageableSystemHeapAvailable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("IsPageableSystemHeapAvailable", 0x3a24, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte available;
    if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0xbe9, &available))
        return 0;
    call->words[0] = available;
    return 1;
}

static int carbon_tbu_GetSystemAllocationZone(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("GetSystemAllocationZone", 0x3dd0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte available;
    if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0xbe9, &available))
        return 0;
    return cfp_private(&reference, available ? 0x7cd4 : 0x7cec, NULL, 0, &call->words[0]);
}

static int carbon_tbu_TrapAvailable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("TrapAvailable", 0x4e4c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 trap_word = call->words[0];
    const uint32 slot = !(trap_word & 0x800) ? 0x400 + (trap_word & 255) * 4 :
                          0xe00 + ((trap_word & 0x400) ? 0x9f : (trap_word & 0x3ff)) * 4;
    uint32 target, unimplemented;
    if (!cfp_get(slot, &target) || !cfp_get(0x107c, &unimplemented))
        return 0;
    call->words[0] = target != unimplemented;
    return 1;
}

static int toolbox_utils_window_feature(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool set)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 handle = 0;
    const uint32 args[] = {call->words[0], US_TO_SYN68K(&handle)};
    uint32 found;
    if (!cfp_private(&reference, 0x85bc, args, NELEM(args), &found))
        return 0;
    if (!(found & 255)) {
        call->words[0] = 0;
        return 1;
    }
    uint32 record, flags;
    if (!cfp_get(CL(handle), &record) || !cfp_get(record + 0x10, &flags))
        return 0;
    const uint32 mask = call->words[1] & 0xffffff;
    if (set)
        return cfp_write(record + 0x10, flags | mask);
    call->words[0] = (flags & mask) == mask;
    return 1;
}

static int carbon_tbu_SetWindowFeature(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_window_feature(call, "SetWindowFeature", 0x4fb4, true);
}

static int carbon_tbu_TestWindowFeature(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_window_feature(call, "TestWindowFeature", 0x5008, false);
}

static int carbon_tbu_FSpEqual(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("FSpEqual", 0x5744, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 first = call->words[0], second = call->words[1];
    const void* left = ROMlib_carbon_guest_memory(first, 6, 0);
    const void* right = ROMlib_carbon_guest_memory(second, 6, 0);
    if (!left || !right)
        return 0;
    const bool same_directory = memcmp(left, right, 6) == 0;
    const uint32 args[] = {first + 6, second + 6, 0, 1};
    uint32 equal;
    if (!cfp_private(&reference, 0x867c, args, NELEM(args), &equal))
        return 0;
    call->words[0] = same_directory && (equal & 1);
    return 1;
}

static int carbon_tbu_GetProcessFSSpec(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("GetProcessFSSpec", 0x587c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(16) uint32 serial[] = {CL(call->words[0]), CL(call->words[1])}, info[15] = {CL(0x3c)};
    info[14] = CL(call->words[2]);
    const uint32 args[] = {US_TO_SYN68K(serial), US_TO_SYN68K(info)};
    return cfp_private(&reference, 0x7e54, args, NELEM(args), &call->words[0]);
}

static int toolbox_utils_port_font(uint32 port, uint32 fields[4])
{
    uint32 style, mode_size;
    if (port > UINT32_MAX - 0x4c || !cfp_get(port + 0x44, &style) || !cfp_get(port + 0x48, &mode_size))
        return 0;
    fields[0] = (uint32)(int32)(int16)(style >> 16);
    fields[1] = (uint32)(int32)(int16)mode_size;
    fields[2] = (style >> 8) & 255;
    fields[3] = (uint32)(int32)(int16)(mode_size >> 16);
    return 1;
}

static int toolbox_utils_apply_font(const ROMlib_carbon_reference* reference, const uint32 fields[4])
{
    const uint32 workers[] = {0x80dc, 0x80f4, 0x810c, 0x7fd4};
    for (unsigned i = 0; i < NELEM(workers); ++i) {
        if (!cfp_private(reference, workers[i], &fields[i], 1, NULL))
            return 0;
    }
    return 1;
}

static int toolbox_utils_save_font(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool update)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 current = 0;
    const uint32 port = US_TO_SYN68K(&current);
    uint32 fields[4];
    if (!cfp_private(&reference, 0x7f2c, &port, 1, NULL) ||
        !toolbox_utils_port_font(CL(current), fields))
        return 0;
    const bool window = entry == 0x3270;
    const uint32 saved = call->words[window];
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        if (!toolbox_utils_write_half(saved + i * 2, fields[i]))
            return 0;
    }
    if (!update)
        return 1;
    memset(fields, 0, sizeof(fields));
    if (window && !toolbox_utils_port_font(call->words[0], fields))
        return 0;
    fields[3] = 1;
    return toolbox_utils_apply_font(&reference, fields);
}

static int carbon_tbu_UseWindowFont(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_save_font(call, "UseWindowFont", 0x3270, true);
}

static int carbon_tbu_UseSystemFont(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_save_font(call, "UseSystemFont", 0x3308, true);
}

static int carbon_tbu_SaveFontState(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_save_font(call, "SaveFontState", 0x339c, false);
}

static int carbon_tbu_RestoreFontState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("RestoreFontState", 0x3400, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint16* saved = ROMlib_carbon_guest_memory(call->words[0], 8, 0);
    if (!saved)
        return 0;
    uint16 packed[4];
    uint32 fields[4];
    memcpy(packed, saved, sizeof(packed));
    for (unsigned i = 0; i < NELEM(fields); ++i)
        fields[i] = (uint32)(int32)(int16)CW(packed[i]);
    return toolbox_utils_apply_font(&reference, fields);
}

static int toolbox_utils_glyph_state(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool restore)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    Byte* state = ROMlib_carbon_guest_memory(call->words[0], 2, !restore);
    if (!state)
        return 0;
    if (!restore) {
        uint32 preserve;
        if (!toolbox_utils_read_byte(0xbf4, &state[0]) || !cfp_private(&reference, 0x8394, NULL, 0, &preserve))
            return 0;
        state[1] = (Byte)preserve;
    }
    const uint32 enabled = restore;
    return (!state[0] || cfp_private(&reference, 0x8364, &enabled, 1, NULL)) &&
           (!state[1] || cfp_private(&reference, 0x837c, &enabled, 1, NULL));
}

static int carbon_tbu_NormalizeGlyphState(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_glyph_state(call, "NormalizeGlyphState", 0x3458, false);
}

static int carbon_tbu_RestoreGlyphState(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_glyph_state(call, "RestoreGlyphState", 0x34c4, true);
}

static int toolbox_utils_script_count(const ROMlib_carbon_reference* reference, uint32* count)
{
    const uint32 selector = 4;
    return cfp_private(reference, 0x83c4, &selector, 1, count);
}

static int carbon_tbu_AreMultipleLanguagesInstalled(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("AreMultipleLanguagesInstalled", 0x3844, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 scripts;
    if (!toolbox_utils_script_count(&reference, &scripts))
        return 0;
    call->words[0] = (int32)scripts > 1;
    return 1;
}

static int toolbox_utils_set_system_font(const ROMlib_carbon_reference* reference, uint32 font)
{
    const uint32 size = 0;
    return cfp_private(reference, 0x80dc, &font, 1, NULL) && cfp_private(reference, 0x80f4, &size, 1, NULL);
}

static int toolbox_utils_window_font(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool set)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 layer, scripts, parent = 0, packed = 0;
    if (!cfp_get(0xa90, &layer) || (layer && !cfp_private(&reference, 0x83ac, call->words, 1, &parent)) ||
        !toolbox_utils_script_count(&reference, &scripts))
        return 0;
    if ((int32)scripts > 1) {
        if (!layer)
            return ROMlib_carbon_invoke_frame(reference.function, call);
        if (parent && !cfp_get(parent + 0x44, &packed))
            return 0;
    }
    const int16 font = packed >> 16;
    return set ? toolbox_utils_set_system_font(&reference, (uint32)(int32)font) :
                 toolbox_utils_write_half(call->words[1], font);
}

static int carbon_tbu_GetSystemFontForWindow(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_window_font(call, "GetSystemFontForWindow", 0x3880, false);
}

static int carbon_tbu_SetSystemFontForWindow(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_window_font(call, "SetSystemFontForWindow", 0x3904, true);
}

static int carbon_tbu_SetSystemFontForCurLayer(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SetSystemFontForCurLayer", 0x3990, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 layer, packed = 0;
    if (!cfp_get(0xa90, &layer) || (layer && !cfp_get(layer + 0x44, &packed)))
        return 0;
    return toolbox_utils_set_system_font(&reference, (uint32)(int32)(int16)(packed >> 16));
}

static int toolbox_utils_preferred_heap(const ROMlib_carbon_reference* reference, uint32 saved)
{
    uint32 previous, zone;
    int16 present;
    Byte pageable;
    if (!cfp_private(reference, 0x7ca4, NULL, 0, &previous) || !cfp_write(saved, previous) ||
        !toolbox_utils_process_manager(&present) ||
        !toolbox_utils_read_byte(US_TO_SYN68K(reference->toc) + 0xbe9, &pageable))
        return 0;
    if (present && !cfp_private(reference, 0x7cbc, NULL, 0, NULL))
        return 0;
    if ((pageable && !cfp_private(reference, 0x7ca4, NULL, 0, NULL)) ||
        !cfp_private(reference, pageable ? 0x7cd4 : 0x7cec, NULL, 0, &zone) ||
        !cfp_private(reference, 0x7d04, &zone, 1, NULL)) {
        if (present)
            cfp_private(reference, 0x7d7c, NULL, 0, NULL);
        return 0;
    }
    return 1;
}

static int toolbox_utils_secondary_heap(const ROMlib_carbon_reference* reference, uint32 result, uint32 status,
                                        uint32* retry)
{
    uint32 system;
    Byte pageable;
    if (!cfp_private(reference, 0x7cec, NULL, 0, &system) ||
        !toolbox_utils_read_byte(US_TO_SYN68K(reference->toc) + 0xbe9, &pageable))
        return 0;
    *retry = (status || !result) && pageable;
    return !*retry || cfp_private(reference, 0x7d04, &system, 1, NULL);
}

static int toolbox_utils_finish_heap(const ROMlib_carbon_reference* reference, uint32 saved)
{
    uint32 previous;
    int16 present;
    return cfp_get(saved, &previous) && cfp_private(reference, 0x7d04, &previous, 1, NULL) &&
           toolbox_utils_process_manager(&present) && (!present || cfp_private(reference, 0x7d7c, NULL, 0, NULL));
}

static int carbon_tbu_HLTBAllocPreferredHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBAllocPreferredHeap", 0x3e10, call, &reference);
    return disposition == 1 ? toolbox_utils_preferred_heap(&reference, call->words[0]) : disposition == 2;
}

static int carbon_tbu_HLTBAllocSecondaryHeap(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBAllocSecondaryHeap", 0x3e90, call, &reference);
    return disposition == 1 ? toolbox_utils_secondary_heap(&reference, call->words[1], call->words[2], &call->words[0])
                            : disposition == 2;
}

static int carbon_tbu_HLTBAllocFinished(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBAllocFinished", 0x3ef8, call, &reference);
    return disposition == 1 ? toolbox_utils_finish_heap(&reference, call->words[0]) : disposition == 2;
}

static int carbon_tbu_NewCollectionSys(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("NewCollectionSys", 0x3d60, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 saved = 0;
    const uint32 save = US_TO_SYN68K(&saved);
    if (!toolbox_utils_preferred_heap(&reference, save))
        return 0;
    uint32 collection, retry = 0;
    int ok = cfp_private(&reference, 0x83dc, NULL, 0, &collection);
    if (ok && !collection)
        ok = toolbox_utils_secondary_heap(&reference, collection, 0, &retry) &&
             (!retry || cfp_private(&reference, 0x83dc, NULL, 0, &collection));
    if (!toolbox_utils_finish_heap(&reference, save) || !ok)
        return 0;
    call->words[0] = collection;
    return 1;
}

static int toolbox_utils_current_port(const ROMlib_carbon_reference* reference, uint32* output)
{
    _Alignas(8) uint32 port = 0;
    const uint32 args = US_TO_SYN68K(&port);
    if (!cfp_private(reference, 0x7f2c, &args, 1, NULL))
        return 0;
    *output = CL(port);
    return 1;
}

static int carbon_tbu_GetColorAndPenState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("GetColorAndPenState", 0x1308, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[0];
    uint32 port, packed;
    if (!toolbox_utils_current_port(&reference, &port) || !cfp_get(port + 6, &packed))
        return 0;
    const bool color = (int16)(packed >> 16) < 0;
    Byte* flags = ROMlib_carbon_guest_memory(output, 2, 1);
    if (!flags || !cfp_write(output + 0x24, 0) || !cfp_write(output + 0x28, 0) ||
        !cfp_move(output + 0x2c, port + 0x20, 8) || !cfp_move(output + 0x34, port + 0x50, 8))
        return 0;
    flags[0] = color;
    flags[1] = 1;
    if (color) {
        const uint32 foreground = output + 2, background = output + 8;
        uint32 pen, back;
        if (!cfp_private(&reference, 0x807c, &foreground, 1, NULL) ||
            !cfp_private(&reference, 0x8094, &background, 1, NULL) ||
            !cfp_get(port + 0x3a, &pen) || !cfp_get(port + 0x20, &back))
            return 0;
        if (pen) {
            uint32 data, kind;
            if (!cfp_get(pen, &data) || !cfp_get(data, &kind) ||
                ((kind >> 16) && !cfp_write(output + 0x24, pen)))
                return 0;
        }
        if (back) {
            uint32 data, kind;
            if (!cfp_get(back, &data) || !cfp_get(data, &kind))
                return 0;
            if (kind >> 16) {
                if (!cfp_write(output + 0x28, back))
                    return 0;
            }
            else {
                uint32 pix_pattern, bytes;
                if (!cfp_get(data + 6, &pix_pattern) || !cfp_get(pix_pattern, &bytes) ||
                    !cfp_move(output + 0x2c, bytes, 8))
                    return 0;
            }
        }
        else
            flags[1] = 0;
    }
    const uint32 origin = output + 0x3c, pen_state = output + 0xe;
    return cfp_private(&reference, 0x80ac, &origin, 1, NULL) &&
           cfp_private(&reference, 0x80c4, &pen_state, 1, NULL) && cfp_get(port + 0x48, &packed) &&
           toolbox_utils_write_half(output + 0x20, packed >> 16);
}

static int carbon_tbu_SetColorAndPenState(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SetColorAndPenState", 0x1450, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 state = call->words[0];
    uint32 port, packed;
    Byte color_state, use_back;
    if (!toolbox_utils_current_port(&reference, &port) || !cfp_get(port + 6, &packed) ||
        !toolbox_utils_read_byte(state, &color_state) || !toolbox_utils_read_byte(state + 1, &use_back))
        return 0;
    const bool color_port = (int16)(packed >> 16) < 0;
    const uint32 pen_state[] = {state + 0xe, color_port};
    if (!cfp_private(&reference, 0x16f4, pen_state, NELEM(pen_state), NULL))
        return 0;
    const uint32 pattern = state + 0x2c;
    if (color_port && color_state) {
        const uint32 foreground = state + 2, background = state + 8;
        uint32 pen, back;
        if (!cfp_private(&reference, 0x8004, &foreground, 1, NULL) ||
            !cfp_private(&reference, 0x8034, &background, 1, NULL) || !cfp_get(state + 0x24, &pen) ||
            (pen && !cfp_private(&reference, 0x804c, &pen, 1, NULL)))
            return 0;
        if (use_back) {
            if (!cfp_get(state + 0x28, &back))
                return 0;
            ROMlib_carbon_ppc_frame restore = {.words = {pattern}};
            if (back ? !cfp_private(&reference, 0x8064, &back, 1, NULL) : !carbon_tbu_SafeBackPat(&restore))
                return 0;
        }
    }
    else {
        uint32 foreground, background;
        if (!cfp_private(&reference, 0x7f5c, &pattern, 1, NULL) ||
            !cfp_get(state + 0x34, &foreground) || !cfp_private(&reference, 0x7f8c, &foreground, 1, NULL) ||
            !cfp_get(state + 0x38, &background) || !cfp_private(&reference, 0x7fa4, &background, 1, NULL))
            return 0;
    }
    uint32 origin;
    if (!cfp_get(state + 0x3c, &origin) || !cfp_private(&reference, 0x7fec, &origin, 1, NULL) ||
        !cfp_get(state + 0x20, &packed))
        return 0;
    const uint32 mode = (uint32)(int32)(int16)(packed >> 16);
    return cfp_private(&reference, 0x7fd4, &mode, 1, NULL);
}

static int toolbox_utils_normalize_pen(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry, bool all)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 port, packed;
    if (!toolbox_utils_current_port(&reference, &port))
        return 0;
    if (all) {
        const uint32 black_color = 0x21, white_color = 0x1e;
        if (!cfp_private(&reference, 0x7f8c, &black_color, 1, NULL) ||
            !cfp_private(&reference, 0x7fa4, &white_color, 1, NULL))
            return 0;
    }
    if (!cfp_get(port + 6, &packed))
        return 0;
    const uint32 color = (int16)(packed >> 16) < 0;
    if (!all && color) {
        _Alignas(8) RGBColor black_color = {0};
        const uint32 rgb = US_TO_SYN68K(&black_color);
        if (!cfp_private(&reference, 0x8004, &rgb, 1, NULL))
            return 0;
    }
    if (!cfp_private(&reference, 0x1654, &color, 1, NULL))
        return 0;
    if (all) {
        ROMlib_carbon_ppc_frame pattern = {.words = {US_TO_SYN68K(reference.toc) + 0xbe0}};
        if (!carbon_tbu_SafeBackPat(&pattern))
            return 0;
    }
    const uint32 mode = 1, origin = cfp_toc(&reference, 0x298);
    return cfp_private(&reference, 0x7fd4, &mode, 1, NULL) &&
           (!all || cfp_private(&reference, 0x7fec, &origin, 1, NULL));
}

static int carbon_tbu_NormalizeForegroundAndPen(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_normalize_pen(call, "NormalizeForegroundAndPen", 0x155c, false);
}

static int carbon_tbu_NormalizeColorAndPen(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_normalize_pen(call, "NormalizeColorAndPen", 0x15dc, true);
}

static int carbon_tbu_SmartCopyMask(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SmartCopyMask", 0x1de4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 port, buffered, region;
    if (!toolbox_utils_current_port(&reference, &port) || !cfp_get(port + 0x5c, &buffered))
        return 0;
    if (!buffered)
        return cfp_private(&reference, 0x828c, call->words, 6, NULL);
    if (!cfp_private(&reference, 0x8184, NULL, 0, &region))
        return 0;
    if (!region)
        return 1;
    const uint32 convert[] = {region, call->words[1]};
    const uint32 copy[] = {call->words[0], call->words[2], call->words[3], call->words[5], 0, region};
    const int result = cfp_move(call->words[1] + 6, call->words[5], 8) &&
                       cfp_private(&reference, 0x825c, convert, NELEM(convert), NULL) &&
                       cfp_private(&reference, 0x8274, copy, NELEM(copy), NULL);
    return cfp_private(&reference, 0x816c, &region, 1, NULL) && result;
}

static int toolbox_utils_draw_visible(const ROMlib_carbon_reference* reference, uint32 rect, uint32 port,
                                     bool intersect, uint32* result)
{
    uint32 empty, visibility;
    if (!cfp_private(reference, 0x81fc, &rect, 1, &empty))
        return 0;
    if (empty & 255) {
        *result = 0;
        return 1;
    }
    if (!port && !toolbox_utils_current_port(reference, &port))
        return 0;
    if (!cfp_get(port + 0x18, &visibility) || !cfp_private(reference, 0x8214, &visibility, 1, &empty))
        return 0;
    *result = !(empty & 255);
    if (*result && intersect) {
        const uint32 args[] = {rect, visibility};
        uint32 overlaps;
        if (!cfp_private(reference, 0x822c, args, NELEM(args), &overlaps))
            return 0;
        *result = (overlaps & 255) != 0;
    }
    return 1;
}

static int carbon_tbu_ControlIsVisible(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("ControlIsVisible", 0x1ec0, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    uint32 record, port;
    Byte show;
    const uint32 rect = call->words[2];
    if (!cfp_get(call->words[0], &record) || !toolbox_utils_current_port(&reference, &port) ||
        !cfp_write(call->words[1], port) || !cfp_move(rect, record + 8, 8) ||
        !toolbox_utils_read_byte(record + 0x10, &show))
        return 0;
    call->words[0] = 0;
    if (!show)
        return 1;
    uint32 pen, buffering;
    if (!cfp_get(port + 0x42, &pen) || !cfp_get(port + 0x5c, &buffering))
        return 0;
    return ((int16)(pen >> 16) < 0 && !buffering) ||
           toolbox_utils_draw_visible(&reference, rect, port, false, &call->words[0]);
}

static int carbon_tbu_IsDrawingNecessary(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("IsDrawingNecessary", 0x2074, call, &reference);
    return disposition == 1 ? toolbox_utils_draw_visible(&reference, call->words[0], 0, true, &call->words[0])
                            : disposition == 2;
}

static int carbon_tbu_SetupClipForDrawing(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SetupClipForDrawing", 0x1f8c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 port = call->words[0], rect = call->words[1], output = call->words[2];
    uint32 saved, clip;
    if (!cfp_private(&reference, 0x8184, NULL, 0, &saved))
        return 0;
    if (!saved) {
        call->words[0] = (uint32)-108;
        return cfp_write(output, 0);
    }
    if (!cfp_private(&reference, 0x81cc, &saved, 1, NULL) || !cfp_get(port + 0x1c, &clip)) {
        cfp_private(&reference, 0x816c, &saved, 1, NULL);
        return 0;
    }
    const uint32 set[] = {clip, rect}, combine[] = {clip, saved, clip};
    const int ok = cfp_private(&reference, 0x8244, set, NELEM(set), NULL) &&
                   cfp_private(&reference, 0x81b4, combine, NELEM(combine), NULL) && cfp_write(output, saved);
    if (!ok) {
        cfp_private(&reference, 0x8124, &saved, 1, NULL);
        cfp_private(&reference, 0x816c, &saved, 1, NULL);
        return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_tbu_RestoreClipAfterDrawing(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("RestoreClipAfterDrawing", 0x2028, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 saved = call->words[0];
    if (saved) {
        const int restored = cfp_private(&reference, 0x8124, &saved, 1, NULL);
        if (!cfp_private(&reference, 0x816c, &saved, 1, NULL) || !restored)
            return 0;
    }
    call->words[0] = 0;
    return 1;
}

static int carbon_tbu_SwitchToWindowManagerPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SwitchToWindowManagerPort", 0x19ac, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 state = call->words[0];
    _Alignas(16) uint32 point = CL(cfp_toc(&reference, 0x29c)), manager = 0;
    _Alignas(16) Byte colors[0x40] = {0}, font[8] = {0};
    ROMlib_carbon_ppc_frame color_save = {.words = {US_TO_SYN68K(colors), 1}};
    ROMlib_carbon_ppc_frame font_save = {.words = {US_TO_SYN68K(font)}};
    const uint32 local = US_TO_SYN68K(&point), manager_out = US_TO_SYN68K(&manager);
    uint32 port, clip = 0, intersect = 0;
    if (!cfp_private(&reference, 0x8184, NULL, 0, &clip) || !clip)
        return 0;
    int ok = cfp_write(state + 8, clip) && toolbox_utils_current_port(&reference, &port) &&
             cfp_write(state, port) && carbon_tbu_GetColorAndPenState(&color_save) &&
             carbon_tbu_SaveFontState(&font_save) && cfp_private(&reference, 0x819c, &local, 1, NULL) &&
             cfp_private(&reference, 0x8184, NULL, 0, &intersect) && intersect;
    uint32 visible, current_clip;
    if (ok)
        ok = cfp_get(port + 0x18, &visible) && cfp_get(port + 0x1c, &current_clip);
    if (ok) {
        const uint32 args[] = {visible, current_clip, intersect};
        ok = cfp_private(&reference, 0x81b4, args, NELEM(args), NULL) &&
             cfp_private(&reference, 0x7f44, &manager_out, 1, NULL);
    }
    const uint32 window_manager = CL(manager);
    bool switched = false;
    if (ok) {
        switched = cfp_private(&reference, 0x8154, &window_manager, 1, NULL);
        ok = switched && cfp_private(&reference, 0x81cc, &clip, 1, NULL);
    }
    if (ok) {
        const uint32 origin[] = {(uint32)-(int32)(int16)CL(point), (uint32)-(int32)(int16)(CL(point) >> 16)};
        ok = cfp_private(&reference, 0x813c, origin, NELEM(origin), NULL) &&
             cfp_private(&reference, 0x8124, &intersect, 1, NULL);
    }
    if (intersect)
        ok = cfp_private(&reference, 0x816c, &intersect, 1, NULL) && ok;
    ROMlib_carbon_ppc_frame manager_font = {.words = {state + 0xc}};
    ROMlib_carbon_ppc_frame restore_font = {.words = {US_TO_SYN68K(font)}};
    if (ok && carbon_tbu_SaveFontState(&manager_font) && carbon_tbu_RestoreFontState(&restore_font))
        return 1;
    if (switched)
        cfp_private(&reference, 0x8154, &port, 1, NULL);
    cfp_private(&reference, 0x816c, &clip, 1, NULL);
    return 0;
}

static int carbon_tbu_SwitchOutOfWindowManagerPort(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SwitchOutOfWindowManagerPort", 0x1a9c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 state = call->words[0], origin[] = {0, 0};
    uint32 clip, port;
    ROMlib_carbon_ppc_frame restore = {.words = {state + 0xc}};
    if (!cfp_get(state + 8, &clip) || !cfp_get(state, &port))
        return 0;
    int ok = carbon_tbu_RestoreFontState(&restore);
    ok = cfp_private(&reference, 0x8124, &clip, 1, NULL) && ok;
    ok = cfp_private(&reference, 0x813c, origin, NELEM(origin), NULL) && ok;
    ok = cfp_private(&reference, 0x8154, &port, 1, NULL) && ok;
    return cfp_private(&reference, 0x816c, &clip, 1, NULL) && ok;
}

static int carbon_tbu_SendWindowMessage(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("SendWindowMessage", 0x506c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 window = call->words[0];
    uint32 definition, procedure;
    if (!cfp_get(window + 0x7e, &definition))
        return 0;
    if (!definition) {
        call->words[0] = 0;
        return 1;
    }
    if (!cfp_get(definition, &procedure))
        return 0;
    if (!procedure) {
        if (!cfp_private(&reference, 0x8574, &definition, 1, NULL) || !cfp_get(definition, &procedure))
            return 0;
        if (!procedure) {
            const uint32 error = 0x57;
            if (!cfp_private(&reference, 0x858c, &error, 1, NULL))
                return 0;
        }
    }
    uint32 prior, variant;
    if (!cfp_private(&reference, 0x7b6c, &definition, 1, &prior) ||
        !cfp_private(&reference, 0x7b84, &definition, 1, NULL))
        return 0;
    int ok = cfp_get(definition, &procedure) && cfp_private(&reference, 0x85a4, &window, 1, &variant);
    if (ok) {
        const uint32 args[] = {procedure, 0x3bb0, (uint32)(int32)(int16)variant, window,
                               (uint32)(int32)(int16)call->words[1], call->words[2]};
        ok = cfp_private(&reference, 0x7b9c, args, NELEM(args), &call->words[0]);
    }
    const uint32 restore[] = {definition, prior};
    return cfp_private(&reference, 0x7bcc, restore, NELEM(restore), NULL) && ok;
}

static int toolbox_utils_stored_collection(ROMlib_carbon_ppc_frame* call, const char* name, uint32 entry,
                                          uint32 type, uint32 resource_id, bool global)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference(name, entry, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 args[] = {type, resource_id};
    uint32 resource;
    if (!cfp_private(&reference, global ? 0x8694 : 0x86ac, args, NELEM(args), &resource))
        return 0;
    call->words[0] = 0;
    if (!resource)
        return 1;
    ROMlib_carbon_ppc_frame collection = {0};
    if (!carbon_tbu_NewCollectionSys(&collection))
        return 0;
    if (!collection.words[0])
        return 1;
    const uint32 decode[] = {collection.words[0], resource};
    uint32 error;
    if (!cfp_private(&reference, 0x86c4, decode, NELEM(decode), &error))
        return 0;
    if ((int16)error)
        return 1;
    if (!cfp_private(&reference, 0x86dc, &resource, 1, NULL))
        return 0;
    call->words[0] = collection.words[0];
    return 1;
}

static int carbon_tbu_TBGetToolboxDefaults(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_stored_collection(call, "TBGetToolboxDefaults", 0x624c, 0x74626466, (uint32)-20233, true);
}

static int carbon_tbu_TBGetStoredCollection(ROMlib_carbon_ppc_frame* call)
{
    return toolbox_utils_stored_collection(call, "TBGetStoredCollection", 0x627c, call->words[0], call->words[1],
                                          (Byte)call->words[2] != 0);
}

static int carbon_tbu_GetFSSpecFromFileRefNum(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("GetFSSpecFromFileRefNum", 0x57bc, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(16) Byte block[0x40] = {0}, path[32];
    _Alignas(8) uint16 volume = 0;
    const uint32 refnum = call->words[0], output = call->words[1], vol = US_TO_SYN68K(&volume);
    const uint32 get_volume[] = {refnum, vol};
    uint32 status;
    if (!cfp_private(&reference, 0x864c, get_volume, NELEM(get_volume), &status))
        return 0;
    if (!(int16)status) {
        const uint32 parameter = US_TO_SYN68K(block), filename = US_TO_SYN68K(path);
        const uint32 template = US_TO_SYN68K(reference.toc) + 0xbea;
        if (!cfp_move(filename, template, sizeof(path)) ||
            !cfp_write(parameter + 0x12, filename) || !toolbox_utils_write_half(parameter + 0x16, CW(volume)) ||
            !toolbox_utils_write_half(parameter + 0x18, refnum) ||
            !cfp_private(&reference, 0x8664, &parameter, 1, &status))
            return 0;
        if (!(int16)status) {
            uint32 directory;
            if (!cfp_get(parameter + 0x3a, &directory))
                return 0;
            const uint32 spec[] = {(uint32)(int32)(int16)CW(volume), directory, filename, output};
            if (!cfp_private(&reference, 0x85ec, spec, NELEM(spec), &status))
                return 0;
        }
    }
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_tbu_HLTBNewGWorld(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HLTBNewGWorld", 0x3c04, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    _Alignas(8) uint32 saved = 0;
    const uint32 save = US_TO_SYN68K(&saved);
    Byte pageable;
    if (!toolbox_utils_read_byte(US_TO_SYN68K(reference.toc) + 0xbe9, &pageable) ||
        !toolbox_utils_preferred_heap(&reference, save))
        return 0;
    uint32 args[6];
    memcpy(args, call->words, sizeof(args));
    if (!pageable)
        args[5] |= 4;
    uint32 status, world, retry = 0;
    int ok = cfp_private(&reference, 0x83f4, args, NELEM(args), &status) && cfp_get(args[0], &world);
    if (ok && !world)
        ok = toolbox_utils_secondary_heap(&reference, world, (uint32)(int32)(int16)status, &retry);
    if (ok && retry) {
        args[5] |= 4;
        ok = cfp_private(&reference, 0x83f4, args, NELEM(args), &status);
        if (ok && (int16)status) {
            args[5] &= ~4u;
            ok = cfp_private(&reference, 0x83f4, args, NELEM(args), &status);
        }
    }
    if (!toolbox_utils_finish_heap(&reference, save) || !ok)
        return 0;
    call->words[0] = (uint32)(int32)(int16)status;
    return 1;
}

static int carbon_tbu_NewHashTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("NewHashTable", 0x5148, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 buckets = call->words[0], link = call->words[1], key = call->words[2], length = call->words[3];
    const uint32 callback = call->words[4], output = call->words[5];
    if (!cfp_write(output, 0))
        return 0;
    if (length & 3) {
        call->words[0] = 0x29b;
        return 1;
    }
    if (link < (uint64)key + length && key < (uint64)link + 4) {
        call->words[0] = 0x29c;
        return 1;
    }
    if (buckets > (INT32_MAX - 0x30) / 4 || length > INT32_MAX - 0x10) {
        call->words[0] = (uint32)memFullErr;
        return 1;
    }
    _Alignas(8) uint32 encoded_table = 0;
    const uint32 allocate[] = {buckets * 4 + 0x20, US_TO_SYN68K(&encoded_table), 0};
    uint32 status;
    if (!cfp_private(&reference, 0x354, allocate, NELEM(allocate), &status))
        return 0;
    call->words[0] = status;
    if (status)
        return 1;
    const uint32 table = CL(encoded_table);
    const uint32 cache[] = {length, table + 0x1c, 0};
    if (!cfp_private(&reference, 0x354, cache, NELEM(cache), &status)) {
        cfp_private(&reference, 0x571c, &table, 1, NULL);
        return 0;
    }
    uint32 cache_ptr;
    if (!cfp_get(table + 0x1c, &cache_ptr))
        return 0;
    if (cache_ptr) {
        if (!cfp_private(&reference, 0x7af4, NULL, 0, &status))
            return 0;
        status = (uint32)(int32)(int16)status;
    }
    if (status || !cache_ptr) {
        call->words[0] = status;
        return cfp_private(&reference, 0x571c, &table, 1, NULL);
    }
    const uint32 fields[] = {buckets, link, key, length, callback};
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        if (!cfp_write(table + i * 4, fields[i]))
            return 0;
    }
    return cfp_write(output, table);
}

static int carbon_tbu_DisposeHashTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("DisposeHashTable", 0x5298, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[0], cache = table + 0x1c;
    return cfp_private(&reference, 0x3f8, &cache, 1, NULL) &&
           cfp_private(&reference, 0x571c, &table, 1, NULL);
}

static int toolbox_utils_hash_bucket(uint32 key, uint32 count, uint32 callback, uint32* index)
{
    if (!count)
        return 0;
    if (callback) {
        const uint32 args[] = {key, count};
        return cfp_callback(callback, args, NELEM(args), index) && *index < count;
    }
    uint32 first;
    if (!cfp_get(key, &first))
        return 0;
    first >>= 16;
    *index = (((first << 1) & 0x1e) + ((first >> 8) & 15)) % count;
    return 1;
}

static int carbon_tbu_HashItemKeyCombination(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("HashItemKeyCombination", 0x54e4, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[0], key = call->words[1], item = call->words[2];
    uint32 count, link, offset, width, callback;
    if (!cfp_get(table, &count) || !cfp_get(table + 4, &link) || !cfp_get(table + 8, &offset) ||
        !cfp_get(table + 0xc, &width) || !cfp_get(table + 0x10, &callback) ||
        item > UINT32_MAX - MAX(link, offset) || !cfp_move(item + offset, key, width))
        return 0;
    uint32 bucket, head;
    if (!toolbox_utils_hash_bucket(key, count, callback, &bucket) ||
        (uint64)table + 0x20 + (uint64)bucket * 4 > UINT32_MAX)
        return 0;
    const uint32 slot = table + 0x20 + bucket * 4;
    if (!cfp_get(slot, &head) || !cfp_write(item + link, head) || !cfp_write(slot, item))
        return 0;
    call->words[0] = head;
    return 1;
}

static int carbon_tbu_IterateHashTable(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    const int disposition = toolbox_utils_reference("IterateHashTable", 0x556c, call, &reference);
    if (disposition != 1)
        return disposition == 2;
    const uint32 table = call->words[0], callback = call->words[1], context = call->words[2];
    for (uint32 i = 0; ; ++i) {
        uint32 count, item;
        if (!cfp_get(table, &count))
            return 0;
        if (i >= count)
            break;
        if ((uint64)table + 0x20 + (uint64)i * 4 > UINT32_MAX || !cfp_get(table + 0x20 + i * 4, &item))
            return 0;
        while (item) {
            uint32 offset, next, result;
            const uint32 args[] = {table, item, context};
            if (!cfp_get(table + 4, &offset) || item > UINT32_MAX - offset || !cfp_get(item + offset, &next) ||
                !cfp_callback(callback, args, NELEM(args), &result))
                return 0;
            if (result) {
                call->words[0] = result;
                return 1;
            }
            item = next;
        }
    }
    call->words[0] = 0;
    return 1;
}

#endif
