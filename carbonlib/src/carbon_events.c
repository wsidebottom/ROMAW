/*+===================================================================
  File:      carbon_events.c

  Summary:   Implements Carbon event objects and access to shared event-manager state.

  Classes:   None.

  Functions: ROMlib_carbon_event_access.

  Origin:    CarbonLib 1.4 disassembly and Universal Interfaces 3.4.2 CarbonEvents.h.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#include "carbon_events.h"
#include "cf_batch.h"
#include "toolbox_vectors.h"
#include "cfx_internal.h"
#include "EventMgr.h"
#include "internal.h"
#include "rsys/ctl.h"

#include <math.h>

enum {
    event_class_field = 0x0c,
    event_kind_field = 0x10,
    event_attributes_field = 0x14,
    event_time_field = 0x18,
    event_priority_field = 0x20,
    event_retains_field = 0x24,
    event_classic_field = 0x30,
    event_parameters_field = 0x44,
    event_allocator_field = 0x48,
    event_lock_field = 0x4c,
    event_size = 0x50,
    event_parameter_not_found = -9870,
    event_loop_timed_out = -9875,
    window_invalid = -5600,
    window_not_visible = -5615,
    window_wrong_state = -5614,
    window_property_not_found = -5604,
    window_already_modal = 10000,
    modal_state_property = 0x61706d64, /* 'apmd' */
    modality_property = 0x6d6f6465,    /* 'mode' */
    modality_none = 0,
    modality_system = 1,
    modality_window = 3,
};

static int result_word(ROMlib_carbon_ppc_frame* call, uint32_t value)
{
    call->words[0] = value;
    return 1;
}

static int toc_pointer(const ROMlib_carbon_reference* ref, int field, uint32_t* value)
{
    return cfp_get(US_TO_SYN68K(ref->toc) + field, value);
}

static int global_word(const ROMlib_carbon_reference* ref, int field, uint32_t* value)
{
    uint32_t address;
    return toc_pointer(ref, field, &address) && cfp_get(address, value);
}

static int event_pool_allocate(const ROMlib_carbon_reference* ref, uint32_t size, uint32_t* address);
static int event_pool_free(const ROMlib_carbon_reference* ref, uint32_t address);

static int event_pool_allocate_callback(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    uint32_t address;
    return ROMlib_carbon_reference_function("CarbonLib", "CreateEvent", &ref) &&
           event_pool_allocate(&ref, call->words[0], &address) && result_word(call, address);
}

static int event_pool_free_callback(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    return ROMlib_carbon_reference_function("CarbonLib", "CreateEvent", &ref) && event_pool_free(&ref, call->words[0]);
}

/* CarbonLib 1.4 keeps a CFAllocatorRef and classic callback descriptors
   in this fragment's TOC. Share them with saved event objects. */
static int event_allocator(const ROMlib_carbon_reference* ref, uint32_t* allocator)
{
    uint32_t slot, parent, allocate, deallocate;
    if (!toc_pointer(ref, -0xcd0, &slot) || !cfp_get(slot, allocator))
        return 0;
    if (*allocator)
        return 1;
    if (!global_word(ref, -0x2e40, &parent))
        return 0;
    if ((!ROMlib_carbon_native_ppc_callback("CarbonEventPoolAllocate", event_pool_allocate_callback, &allocate) ||
         !ROMlib_carbon_native_ppc_callback("CarbonEventPoolFree", event_pool_free_callback, &deallocate)) &&
        (!toc_pointer(ref, -0xccc, &allocate) || !toc_pointer(ref, -0xcc8, &deallocate)))
        return 0;
    _Alignas(64) uint32_t context[9] = {0};
    context[5] = CL(allocate);
    context[7] = CL(deallocate);
    const uint32_t args[] = {parent, US_TO_SYN68K(context)};
    return cfp_private(ref, 0xb7ad0, args, NELEM(args), allocator) && cfp_write(slot, *allocator);
}

/* Pooled blocks have a negative span, while a stand-alone block has a
   zero header and belongs to the linked allocator's free routine. */
static int event_pool_free(const ROMlib_carbon_reference* ref, uint32_t address)
{
    if (!address)
        return 1;
    if (address < 4)
        return cfp_failure("Invalid Carbon event block address");
    const uint32_t header = address - 4;
    uint32_t span;
    return cfp_get(header, &span) && cfp_write(header, 0u - span) &&
           (span || cfp_private(ref, 0xb21a8, &header, 1, NULL));
}

struct event_pool {
    uint32_t chunks_slot, cache_slot, cache_end_slot;
};

static int event_pool_standalone(const ROMlib_carbon_reference* ref, uint32_t size, uint32_t* address)
{
    uint32_t block;
    if (!cfp_private(ref, 0xb2178, &size, 1, &block))
        return 0;
    if (block && (block > UINT32_MAX - 4 || !cfp_write(block, 0)))
        return 0;
    *address = block ? block + 4 : 0;
    return 1;
}

/* A pool chunk has two words (next chunk and byte size), followed by
   signed block spans that include their own four-byte headers. */
static int event_pool_take(const struct event_pool* pool, uint32_t block, uint32_t end, uint32_t size,
                           uint32_t* next, uint32_t* address)
{
    uint32_t header;
    if (end < block || end - block < 4 || !cfp_get(block, &header))
        return cfp_failure("Invalid Carbon event pool block");
    const uint32_t span = (int32_t)header < 0 ? 0u - header : header;
    if (!span) {
        *next = end;
        return 1;
    }
    if ((span & 3) || span > end - block)
        return cfp_failure("Invalid Carbon event pool span");
    *next = block + span;
    if ((int32_t)header < 0)
        return 1;
    if (!cfp_write(pool->cache_slot, 0))
        return 0;

    /* Merge adjacent free spans before deciding whether to split. The saved
       implementation places a split allocation at the high end. */
    while (*next < end) {
        uint32_t adjacent;
        if (end - *next < 4 || !cfp_get(*next, &adjacent))
            return cfp_failure("Invalid Carbon event pool boundary");
        if ((int32_t)adjacent <= 0)
            break;
        if ((adjacent & 3) || adjacent > end - *next)
            return cfp_failure("Invalid Carbon event pool span");
        *next += adjacent;
    }
    const uint32_t available = *next - block;
    if (available < size)
        return available == span || cfp_write(block, available);
    if (available - size >= 8) {
        const uint32_t remaining = available - size;
        const uint32_t allocated = block + remaining;
        if (!cfp_write(block, remaining) || !cfp_write(allocated, 0u - size) ||
            !cfp_write(pool->cache_end_slot, end) || !cfp_write(pool->cache_slot, block))
            return 0;
        *address = allocated + 4;
        return 1;
    }
    if (!cfp_write(block, 0u - available))
        return 0;
    *address = block + 4;
    return 1;
}

static int event_pool_allocate(const ROMlib_carbon_reference* ref, uint32_t size, uint32_t* address)
{
    *address = 0;
    if (size >= 0x7ffffff1)
        return 1;
    const uint32_t required = ((size + 3) & ~3u) + 4;
    uint32_t threshold;
    if (!global_word(ref, -0xce4, &threshold))
        return 0;
    if (required >= threshold)
        return event_pool_standalone(ref, required, address);

    struct event_pool pool;
    uint32_t cached, span, end, next;
    if (!toc_pointer(ref, -0xcd8, &pool.chunks_slot) || !toc_pointer(ref, -0xcd4, &pool.cache_slot) ||
        !toc_pointer(ref, -0xcdc, &pool.cache_end_slot) || !cfp_get(pool.cache_slot, &cached))
        return 0;
    if (cached) {
        if (!cfp_get(cached, &span))
            return 0;
        if ((int32_t)span >= (int32_t)required) {
            if (!cfp_get(pool.cache_end_slot, &end) || !event_pool_take(&pool, cached, end, required, &next, address))
                return 0;
            if (*address)
                return 1;
        }
    }

    uint32_t head, chunk;
    if (!cfp_get(pool.chunks_slot, &head))
        return 0;
    chunk = head;
    uint32_t slow = head;
    bool advance_slow = false;
    while (chunk) {
        if (chunk > UINT32_MAX - 8 || !cfp_get(chunk + 4, &span) || span < 8 || span > UINT32_MAX - chunk)
            return cfp_failure("Invalid Carbon event pool chunk");
        end = chunk + span;
        for (uint32_t block = chunk + 8; block < end; block = next) {
            if (!event_pool_take(&pool, block, end, required, &next, address))
                return 0;
            if (*address)
                return 1;
        }
        if (!cfp_get(chunk, &chunk) || (advance_slow && !cfp_get(slow, &slow)))
            return 0;
        advance_slow = !advance_slow;
        if (chunk && chunk == slow)
            return cfp_failure("Cyclic Carbon event pool chunk list");
    }

    uint32_t chunk_size;
    if (!global_word(ref, -0xce0, &chunk_size))
        return 0;
    if (chunk_size < required + 8 || chunk_size > INT32_MAX)
        return event_pool_standalone(ref, required, address);
    if (!cfp_private(ref, 0xb2178, &chunk_size, 1, &chunk))
        return 0;
    if (!chunk)
        return event_pool_standalone(ref, required, address);
    if (chunk > UINT32_MAX - chunk_size || !cfp_write(chunk, head) || !cfp_write(chunk + 4, chunk_size) ||
        !cfp_write(chunk + 8, chunk_size - 8) || !cfp_write(pool.chunks_slot, chunk))
        return cfp_failure("Invalid Carbon event pool allocation");
    return event_pool_take(&pool, chunk + 8, chunk + chunk_size, required, &next, address);
}

static int toc_float(const ROMlib_carbon_reference* ref, int slot, uint32_t offset, float* value)
{
    uint32_t address, bits;
    if (!toc_pointer(ref, slot, &address) || !cfp_get(address + offset, &bits))
        return 0;
    memcpy(value, &bits, sizeof bits);
    return 1;
}

static int event_key(const ROMlib_carbon_reference* ref, uint32_t* key)
{
    uint32_t initialized, initialized_slot, key_slot, ticks;
    if (!toc_pointer(ref, -0xf74, &initialized_slot) || !cfp_get(initialized_slot, &initialized) ||
        !toc_pointer(ref, -0xf70, &key_slot))
        return 0;
    if (initialized)
        return cfp_get(key_slot, key);
    if (!cfp_private(ref, 0xb10f8, NULL, 0, &ticks))
        return 0;
    *key = (ticks ^ 0x766f6173u) | 1;
    return cfp_write(key_slot, *key) && cfp_write(initialized_slot, 1);
}

static int unmask_event(const ROMlib_carbon_reference* ref, uint32_t event, uint32_t* object, uint32_t* key)
{
    *object = 0;
    if (!event)
        return 1;
    if (!event_key(ref, key))
        return 0;
    *object = event ^ *key;
    return 1;
}

static uint32_t load_word(const Byte* object, size_t offset)
{
    uint32_t word;
    memcpy(&word, object + offset, sizeof word);
    return CL(word);
}

static void store_word(Byte* object, size_t offset, uint32_t word)
{
    word = CL(word);
    memcpy(object + offset, &word, sizeof word);
}

static uint64_t load_double_bits(const Byte* object, size_t offset)
{
    return ((uint64_t)load_word(object, offset) << 32) | load_word(object, offset + 4);
}

static void store_double_bits(Byte* object, size_t offset, uint64_t bits)
{
    store_word(object, offset, bits >> 32);
    store_word(object, offset + 4, (uint32_t)bits);
}

static int read_double_bits(uint32_t address, uint64_t* result)
{
    const Byte* data = ROMlib_carbon_guest_memory(address, 8, 0);
    if (!data)
        return 0;
    *result = load_double_bits(data, 0);
    return 1;
}

static int read_event_clock(const ROMlib_carbon_reference* ref, uint64_t* bits)
{
    _Alignas(16) uint32_t uptime[2], nanoseconds[2];
    const uint32_t uptime_address = US_TO_SYN68K(uptime);
    if (!cfp_private(ref, 0xb5970, &uptime_address, 1, NULL))
        return 0;
    const uint32_t arguments[] = {US_TO_SYN68K(nanoseconds), CL(uptime[0]), CL(uptime[1])};
    if (!cfp_private(ref, 0xb65a0, arguments, 3, NULL))
        return 0;
    const uint64_t elapsed = ((uint64_t)CL(nanoseconds[0]) << 32) | CL(nanoseconds[1]);
    const double seconds = (double)elapsed * 1.0e-9;
    memcpy(bits, &seconds, sizeof seconds);
    return 1;
}

/* The saved allocator may already exist before a native event API runs.
   Check both live callbacks before using its pool directly. */
static int event_uses_saved_pool(const ROMlib_carbon_reference* ref, uint32_t allocator)
{
    uint32_t saved, allocate, deallocate;
    if (!allocator || !global_word(ref, -0xcd0, &saved) || allocator != saved ||
        !toc_pointer(ref, -0xccc, &allocate) || !toc_pointer(ref, -0xcc8, &deallocate))
        return 0;
    const Byte* object = ROMlib_carbon_try_guest_memory(allocator, 48, 0);
    return object && load_word(object, 32) == allocate && load_word(object, 40) == deallocate;
}

static int event_allocate_storage(const ROMlib_carbon_reference* ref, uint32_t allocator, uint32_t size,
                                  uint32_t* address)
{
    if (event_uses_saved_pool(ref, allocator))
        return event_pool_allocate(ref, size, address);
    const uint32_t arguments[] = {allocator, size, 0};
    return cfp_call("CFAllocatorAllocate", arguments, NELEM(arguments), address);
}

static int event_free_storage(const ROMlib_carbon_reference* ref, uint32_t allocator, uint32_t address)
{
    if (event_uses_saved_pool(ref, allocator))
        return event_pool_free(ref, address);
    const uint32_t arguments[] = {allocator, address};
    return cfp_call("CFAllocatorDeallocate", arguments, NELEM(arguments), NULL);
}

static int allocate_event(const ROMlib_carbon_reference* ref, uint32_t allocator, uint32_t* object)
{
    if (!cfp_call("CFRetain", &allocator, 1, NULL))
        return 0;
    if (!event_allocate_storage(ref, allocator, event_size, object))
        return 0;
    return *object || cfp_call("CFRelease", &allocator, 1, NULL);
}

enum {
    parameter_balance = 8,
    parameter_name = 0x0e,
    parameter_type = 0x12,
    parameter_size = 0x16,
    parameter_data = 0x1a,
    parameter_tree_limit = 64,
};

static int parameter_find(uint32_t node, uint32_t name, uint32_t* found)
{
    for (unsigned depth = 0; node && depth < parameter_tree_limit; ++depth) {
        const Byte* header = ROMlib_carbon_guest_memory(node, parameter_data, 0);
        if (!header)
            return 0;
        /* PowerPC compares the signed result of a wrapping subtraction. */
        const int32_t order = (int32_t)(name - load_word(header, parameter_name));
        if (!order)
            break;
        node = load_word(header, order < 0 ? 0 : 4);
        if (node && depth + 1 == parameter_tree_limit)
            return ROMlib_carbon_report_failure("Carbon event parameter tree exceeds its depth limit");
    }
    *found = node;
    return 1;
}

static int parameter_dispose(const ROMlib_carbon_reference* ref, uint32_t allocator, uint32_t slot, unsigned depth)
{
    uint32_t node;
    if (!cfp_get(slot, &node))
        return 0;
    if (!node)
        return 1;
    if (depth == parameter_tree_limit)
        return ROMlib_carbon_report_failure("Carbon event parameter tree exceeds its depth limit");
    return parameter_dispose(ref, allocator, node, depth + 1) &&
           parameter_dispose(ref, allocator, node + 4, depth + 1) &&
           event_free_storage(ref, allocator, node) &&
           cfp_write(slot, 0);
}

static int parameter_copy(const ROMlib_carbon_reference* ref, uint32_t allocator, uint32_t source, uint32_t slot,
                          unsigned depth, uint32_t* status)
{
    if (!source)
        return 1;
    if (depth == parameter_tree_limit)
        return ROMlib_carbon_report_failure("Carbon event parameter tree exceeds its depth limit");

    const Byte* header = ROMlib_carbon_guest_memory(source, parameter_data, 0);
    if (!header)
        return 0;
    const uint32_t left = load_word(header, 0), right = load_word(header, 4);
    const uint32_t size = load_word(header, parameter_size);
    if (size > INT32_MAX - parameter_data) {
        *status = memFullErr;
        return 1;
    }

    Byte metadata[parameter_data - parameter_balance];
    memcpy(metadata, header + parameter_balance, sizeof metadata);
    uint32_t address;
    if (!event_allocate_storage(ref, allocator, size + parameter_data, &address))
        return 0;
    if (!address) {
        *status = memFullErr;
        return 1;
    }
    Byte* destination = ROMlib_carbon_guest_memory(address, parameter_data, 1);
    if (!destination)
        return 0;
    memset(destination, 0, parameter_balance);
    memcpy(destination + parameter_balance, metadata, sizeof metadata);
    if (!cfp_write(slot, address) || (size && !cfp_move(address + parameter_data, source + parameter_data, size)))
        return 0;
    return parameter_copy(ref, allocator, left, address, depth + 1, status) &&
           (*status || parameter_copy(ref, allocator, right, address + 4, depth + 1, status));
}

static int dispose_event(const ROMlib_carbon_reference* ref, uint32_t address, Byte* object)
{
    const uint32_t allocator = load_word(object, event_allocator_field);
    return parameter_dispose(ref, allocator, address + event_parameters_field, 0) &&
           event_free_storage(ref, allocator, address) && cfp_call("CFRelease", &allocator, 1, NULL);
}

static int create_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t allocator = call->words[0];
    const uint32_t output = call->words[6], attributes = call->words[5];
    if (!output)
        return result_word(call, paramErr);
    if (!cfp_write(output, 0))
        return 0;
    if (attributes & ~7u)
        return result_word(call, paramErr);

    uint32_t key;
    uint64_t time = call->floating[0];
    if (!event_key(ref, &key) || (!(time & UINT64_C(0x7fffffffffffffff)) && !read_event_clock(ref, &time)) ||
        (!allocator && !event_allocator(ref, &allocator)))
        return 0;
    uint32_t address;
    if (!allocate_event(ref, allocator, &address))
        return 0;
    if (!address)
        return result_word(call, memFullErr);
    Byte* object = ROMlib_carbon_guest_memory(address, event_size, 1);
    if (!object)
        return 0;
    memset(object, 0, event_size);
    store_word(object, event_class_field, call->words[1]);
    store_word(object, event_kind_field, call->words[2]);
    store_word(object, event_attributes_field, attributes);
    store_double_bits(object, event_time_field, time);
    store_word(object, event_retains_field, 1);
    store_word(object, event_priority_field, 1);
    store_word(object, event_allocator_field, allocator);
    return cfp_write(output, address ^ key) && result_word(call, noErr);
}

static int copy_event(const ROMlib_carbon_reference* ref, uint32_t key, const Byte* source,
                      ROMlib_carbon_ppc_frame* call)
{
    /* A custom allocator may run guest callbacks. Snapshot the source before
       calling it, while the caller still owns the parameter-list reference. */
    Byte snapshot[event_size];
    memcpy(snapshot, source, sizeof snapshot);
    const uint32_t allocator = load_word(snapshot, event_allocator_field);
    uint32_t address;
    if (!allocate_event(ref, allocator, &address))
        return 0;
    if (!address)
        return result_word(call, 0);
    Byte* destination = ROMlib_carbon_guest_memory(address, event_size, 1);
    if (!destination)
        return 0;
    memset(destination, 0, event_size);
    memcpy(destination + event_class_field, snapshot + event_class_field, 0x20);
    store_word(destination, event_retains_field, 1);
    destination[event_classic_field] = snapshot[event_classic_field];
    memcpy(destination + 0x32, snapshot + 0x32, 16);
    store_word(destination, event_allocator_field, allocator);

    uint32_t status = noErr;
    if (!parameter_copy(ref, allocator, load_word(snapshot, event_parameters_field), address + event_parameters_field,
                        0, &status))
        return 0;
    if (status)
        return dispose_event(ref, address, destination) && result_word(call, 0);
    return result_word(call, address ^ key);
}

static int event_lifetime(const ROMlib_carbon_reference* ref, uint32_t address, Byte* object,
                          ROMlib_carbon_ppc_frame* call, int retaining)
{
    volatile uint32_t* lock = (volatile uint32_t*)(object + event_lock_field);
    /* The reference takes the same in-record CompareAndSwap lock. Stop if a
       malformed record or callback leaves it permanently held. */
    unsigned retries = 0;
    while (!ROMlib_carbon_compare_and_swap(0, 1, lock))
        if (++retries == 1024)
            return ROMlib_carbon_report_failure("Carbon event reference count is locked");

    const uint32_t owners = load_word(object, event_retains_field);
    if (retaining) {
        if (owners && owners != UINT32_MAX)
            store_word(object, event_retains_field, owners + 1);
    }
    else if (owners) {
        store_word(object, event_retains_field, owners - 1);
        if (owners == 1)
            return dispose_event(ref, address, object);
    }
    ROMlib_carbon_compare_and_swap(1, 0, lock);
    if (retaining && (!owners || owners == UINT32_MAX))
        call->words[0] = 0;
    return 1;
}

static int parameter_read_balance(const Byte* node)
{
    uint16_t encoded;
    memcpy(&encoded, node + parameter_balance, sizeof encoded);
    return (int16_t)CW(encoded);
}

static void parameter_write_balance(Byte* node, int balance)
{
    const uint16_t encoded = CW((uint16_t)balance);
    memcpy(node + parameter_balance, &encoded, sizeof encoded);
}

/* Rotate toward the shorter child. The same signed-height update works
   in either direction after expressing both balances in the heavy direction. */
static int parameter_rotate(uint32_t slot, uint32_t root_address, Byte* root, int direction)
{
    const unsigned heavy = direction > 0 ? 4 : 0;
    const unsigned light = 4 - heavy;
    const uint32_t pivot_address = load_word(root, heavy);
    Byte* pivot = pivot_address ? ROMlib_carbon_guest_memory(pivot_address, parameter_data, 1) : NULL;
    if (!pivot)
        return ROMlib_carbon_report_failure("Missing Carbon event parameter rotation child");
    const uint32_t middle = load_word(pivot, light);
    const int pivot_balance = direction * parameter_read_balance(pivot);
    const int root_balance = direction * parameter_read_balance(root) - 1 - MAX(pivot_balance, 0);

    store_word(root, heavy, middle);
    store_word(pivot, light, root_address);
    parameter_write_balance(root, direction * root_balance);
    parameter_write_balance(pivot, direction * (pivot_balance - 1 + MIN(root_balance, 0)));
    return cfp_write(slot, pivot_address);
}

static int parameter_rebalance(uint32_t slot, uint32_t address, Byte* root, int balance)
{
    const int direction = balance > 0 ? 1 : -1;
    const unsigned offset = direction > 0 ? 4 : 0;
    const uint32_t child_address = load_word(root, offset);
    Byte* child = child_address ? ROMlib_carbon_guest_memory(child_address, parameter_data, 1) : NULL;
    if (!child)
        return ROMlib_carbon_report_failure("Missing Carbon event parameter balance child");
    const int child_balance = parameter_read_balance(child);
    if (direction * child_balance < 0 &&
        !parameter_rotate(address + offset, child_address, child, -direction))
        return 0;
    return parameter_rotate(slot, address, root, direction);
}

/* Insert a freshly allocated guest node. Replacing a value keeps the
   existing links and balance, so allocator failure leaves the old value live. */
static int parameter_install(uint32_t slot, uint32_t name, uint32_t address,
                             unsigned depth, uint32_t* replaced, int* grew)
{
    uint32_t node;
    if (!cfp_get(slot, &node))
        return 0;
    if (!node) {
        *grew = 1;
        return cfp_write(slot, address);
    }
    if (depth == parameter_tree_limit)
        return ROMlib_carbon_report_failure("Carbon event parameter tree exceeds its depth limit");

    Byte* header = ROMlib_carbon_guest_memory(node, parameter_data, 1);
    if (!header)
        return 0;
    const int32_t order = (int32_t)(name - load_word(header, parameter_name));
    if (!order) {
        Byte* incoming = ROMlib_carbon_guest_memory(address, parameter_data, 1);
        if (!incoming)
            return 0;
        memcpy(incoming, header, parameter_balance + sizeof(uint16_t));
        *grew = 0;
        *replaced = node;
        return cfp_write(slot, address);
    }
    if (!parameter_install(node + (order < 0 ? 0 : 4), name, address, depth + 1, replaced, grew))
        return 0;
    if (!*grew)
        return 1;
    const int balance = parameter_read_balance(header) + (order < 0 ? -1 : 1);
    parameter_write_balance(header, balance);
    if (balance < -1 || balance > 1) {
        *grew = 0;
        return parameter_rebalance(slot, node, header, balance);
    }
    *grew = balance != 0;
    return 1;
}

static int set_parameter(const ROMlib_carbon_reference* ref, uint32_t address, const Byte* object,
                         ROMlib_carbon_ppc_frame* call)
{
    const uint32_t data = call->words[4], size = call->words[3], name = call->words[1];
    if (!data)
        return result_word(call, paramErr);
    if (size > INT32_MAX - parameter_data)
        return result_word(call, memFullErr);
    if (size && !ROMlib_carbon_guest_memory(data, size, 0))
        return 0;
    const uint32_t allocator = load_word(object, event_allocator_field);
    uint32_t node;
    if (!event_allocate_storage(ref, allocator, size + parameter_data, &node))
        return 0;
    if (!node)
        return result_word(call, memFullErr);
    Byte* header = ROMlib_carbon_guest_memory(node, parameter_data, 1);
    if (!header)
        return 0;
    memset(header, 0, parameter_balance + sizeof(uint16_t));
    store_word(header, 0x0a, TICK("avl "));
    store_word(header, parameter_name, name);
    store_word(header, parameter_type, call->words[2]);
    store_word(header, parameter_size, size);
    if (size && !cfp_move(node + parameter_data, data, size))
        return 0;

    uint32_t replaced = 0;
    int grew = 0;
    if (!parameter_install(address + event_parameters_field, name, node, 0, &replaced, &grew))
        return 0;
    return (!replaced || event_free_storage(ref, allocator, replaced)) && result_word(call, noErr);
}

static int get_parameter(const ROMlib_carbon_reference* ref, const Byte* object, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t wanted = call->words[2], type_output = call->words[3], capacity = call->words[4];
    const uint32_t size_output = call->words[5], output = call->words[6], wildcard = UINT32_C(0x2a2a2a2a);
    if ((!type_output && !size_output && !output) || (output && (!capacity || wanted == wildcard)))
        return result_word(call, paramErr);
    uint32_t parameter;
    if (!parameter_find(load_word(object, event_parameters_field), call->words[1], &parameter))
        return 0;
    if (!parameter)
        return result_word(call, event_parameter_not_found);
    uint32_t type, size;
    if (!cfp_get(parameter + parameter_type, &type) || !cfp_get(parameter + parameter_size, &size))
        return 0;
    if (wanted == wildcard || wanted == type)
        return (!type_output || cfp_write(type_output, type)) && (!size_output || cfp_write(size_output, size)) &&
               (!output || cfp_move(output, parameter + parameter_data, size < capacity ? size : capacity)) &&
               result_word(call, noErr);

    _Alignas(16) uint32_t descriptor[2] = {CL(UINT32_C(0x6e756c6c)), 0};
    const uint32_t desc = US_TO_SYN68K(descriptor);
    const uint32_t coerce[] = {type, parameter + parameter_data, size, wanted, desc};
    uint32_t status;
    if (!cfp_native_frame(carbon_vector_AECoercePtr, coerce, 5, &status))
        return 0;
    if (status)
        return result_word(call, status);
    int ok = !type_output || cfp_write(type_output, CL(descriptor[0]));
    if (ok && size_output)
        ok = cfp_private(ref, 0xb1d58, &desc, 1, &size) && cfp_write(size_output, size);
    if (ok && output) {
        const uint32_t copy[] = {desc, output, capacity};
        ok = ROMlib_carbon_guest_memory(output, capacity, 1) && cfp_private(ref, 0xb1d40, copy, 3, &status);
    }
    const int disposed = cfp_native_frame(carbon_vector_AEDisposeDesc, &desc, 1, NULL);
    return disposed && ok && result_word(call, status);
}

static int event_record_access(const ROMlib_carbon_reference* ref, enum carbon_event_operation operation, int field,
                               ROMlib_carbon_ppc_frame* call)
{
    uint32_t address, key = 0;
    if (!unmask_event(ref, call->words[0], &address, &key))
        return 0;
    if (!address) {
        if (operation == event_read_time) {
            uint32_t constants;
            return toc_pointer(ref, -0x18c, &constants) && read_double_bits(constants + 8, call->floating);
        }
        return result_word(call, operation == event_set_parameter || operation == event_get_parameter ||
                                         operation == event_write_time
                                     ? paramErr
                                     : 0);
    }
    Byte* object = ROMlib_carbon_guest_memory(address, event_size,
                                              operation == event_retain || operation == event_release ||
                                                  operation == event_write_time || operation == event_set_parameter);
    if (!object)
        return 0;
    switch (operation) {
    case event_copy:
        return copy_event(ref, key, object, call);
    case event_read_word:
        return result_word(call, load_word(object, field));
    case event_read_time:
        call->floating[0] = load_double_bits(object, event_time_field);
        return 1;
    case event_write_time:
        store_double_bits(object, event_time_field, call->floating[0]);
        return result_word(call, noErr);
    case event_retain:
    case event_release:
        return event_lifetime(ref, address, object, call, operation == event_retain);
    case event_set_parameter:
        return set_parameter(ref, address, object, call);
    case event_get_parameter:
        return get_parameter(ref, object, call);
    default:
        return 0;
    }
}

static int get_queue(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int current);
static int queue_operation(const ROMlib_carbon_reference* ref, enum carbon_event_operation operation,
                           ROMlib_carbon_ppc_frame* call);
static int dispatch_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int next);

static int masked_ref(const ROMlib_carbon_reference* ref, int key_slot, uint32_t handle, uint32_t* object);
static int current_manager_object(const ROMlib_carbon_reference* ref, int is_loop, uint32_t* result);
static int get_global_target(const ROMlib_carbon_reference* ref, int field, ROMlib_carbon_ppc_frame* call);

static int current_loop_ref(const ROMlib_carbon_reference* ref, uint32_t* loop)
{
    return current_manager_object(ref, 1, loop) && masked_ref(ref, -0xdc8, *loop, loop);
}

static int application_target_ref(const ROMlib_carbon_reference* ref, uint32_t* target)
{
    ROMlib_carbon_ppc_frame request = {0};
    if (!get_global_target(ref, -0xe1c, &request))
        return 0;
    *target = request.words[0];
    return 1;
}

static int event_queue_ref(const ROMlib_carbon_reference* ref, int current, uint32_t* queue)
{
    ROMlib_carbon_ppc_frame request = {0};
    if (!get_queue(ref, &request, current))
        return 0;
    *queue = request.words[0];
    return 1;
}

static int event_read_ref(const ROMlib_carbon_reference* ref, uint32_t event, int field, uint32_t* value)
{
    ROMlib_carbon_ppc_frame request = {.words = {event}};
    if (!event_record_access(ref, event_read_word, field, &request))
        return 0;
    *value = request.words[0];
    return 1;
}

static int event_retain_ref(const ROMlib_carbon_reference* ref, uint32_t event)
{
    ROMlib_carbon_ppc_frame request = {.words = {event}};
    return event_record_access(ref, event_retain, 0, &request);
}

static int event_release_ref(const ROMlib_carbon_reference* ref, uint32_t event)
{
    ROMlib_carbon_ppc_frame request = {.words = {event}};
    return event_record_access(ref, event_release, 0, &request);
}

static int event_remove_ref(const ROMlib_carbon_reference* ref, const uint32_t* args)
{
    ROMlib_carbon_ppc_frame request = {.words = {args[0], args[1]}};
    return queue_operation(ref, event_remove_queue, &request);
}

static int event_dispatch_ref(const ROMlib_carbon_reference* ref, const uint32_t* args, uint32_t* status)
{
    ROMlib_carbon_ppc_frame request = {.words = {args[0], args[1]}};
    if (!dispatch_event(ref, &request, 0))
        return 0;
    if (status)
        *status = request.words[0];
    return 1;
}

static int notify_event_monitors(const ROMlib_carbon_reference* ref, uint32_t message, uint32_t event)
{
    uint32_t observer;
    if (!global_word(ref, -0xd98, &observer) || (event && !event_retain_ref(ref, event)))
        return 0;
    int ok = 1;
    while (ok && observer) {
        const Byte* record = ROMlib_carbon_guest_memory(observer, 16, 0);
        if (!record) {
            ok = 0;
            break;
        }
        if (load_word(record, 12) & message) {
            const uint32_t arguments[] = {load_word(record, 4), 0xfc1, message, event, load_word(record, 8)};
            ok = cfp_private(ref, 0xb5670, arguments, NELEM(arguments), NULL);
        }
        if (ok)
            ok = cfp_get(observer, &observer);
    }
    return (!event || event_release_ref(ref, event)) && ok;
}

static int queue_iterator_open(const ROMlib_carbon_reference* ref, uint32_t opaque_queue, uint32_t* iterator);
static int queue_iterator_close(const ROMlib_carbon_reference* ref, uint32_t iterator);
static int queue_iterator_current(const ROMlib_carbon_reference* ref, uint32_t iterator, uint32_t* event);
static int queue_iterator_next(const ROMlib_carbon_reference* ref, uint32_t iterator, uint32_t* event);

static int read_event_parameter(const ROMlib_carbon_reference* ref, const Byte* event, uint32_t name, uint32_t type,
                                void* output, uint32_t size, uint32_t* status)
{
    ROMlib_carbon_ppc_frame query = {.words = {0, name, type, 0, size, 0, US_TO_SYN68K(output)}};
    if (!get_parameter(ref, event, &query))
        return 0;
    *status = query.words[0];
    return 1;
}

static uint16_t classic_event_mask(uint32_t event_class, uint32_t kind)
{
    switch (event_class) {
    case T('m', 'o', 'u', 's'):
        switch (kind) {
        case 1:
            return mDownMask;
        case 2:
            return mUpMask;
        case 5:
        case 6:
            return (uint16_t)app4Mask;
        }
        break;
    case T('k', 'e', 'y', 'b'):
        switch (kind) {
        case 1:
            return keyDownMask;
        case 2:
            return autoKeyMask;
        case 3:
            return keyUpMask;
        }
        break;
    case T('w', 'i', 'n', 'd'):
        switch (kind) {
        case 1:
            return updateMask;
        case 5:
        case 6:
            return activMask;
        case 40:
            return (uint16_t)app4Mask;
        }
        break;
    case T('a', 'p', 'p', 'l'):
        return kind == 1 || kind == 2 ? (uint16_t)app4Mask : 0;
    case T('e', 'p', 'p', 'c'):
        return kind == 1 ? highLevelEventMask : 0;
    case T('v', 'o', 'l', ' '):
        return kind == TICK("disk") ? diskMask : 0;
    }
    return 0;
}

static int is_event_in_classic_mask(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t address, key;
    if (!unmask_event(ref, call->words[0], &address, &key))
        return 0;
    if (!address)
        return result_word(call, 0);
    const Byte* event = ROMlib_carbon_guest_memory(address, event_size, 0);
    if (!event)
        return 0;
    const uint32_t event_class = load_word(event, event_class_field), kind = load_word(event, event_kind_field);
    if (!(classic_event_mask(event_class, kind) & (uint16_t)call->words[1]))
        return result_word(call, 0);
    if (event_class == TICK("mous") && (kind == 1 || kind == 2)) {
        _Alignas(8) uint16_t button = 0;
        uint32_t status;
        return read_event_parameter(ref, event, TICK("mbtn"), TICK("mbtn"), &button, sizeof button, &status) &&
               result_word(call, !status && (CW(button) == 1 || CW(button) == 2));
    }
    return result_word(call, 1);
}

static uint32_t classic_event_converter(uint32_t event_class)
{
    switch (event_class) {
    case T('m', 'o', 'u', 's'):
        return 0x49cd0;
    case T('k', 'e', 'y', 'b'):
        return 0x48ec8;
    case T('w', 'i', 'n', 'd'):
        return 0x4f3a0;
    case T('v', 'o', 'l', ' '):
        return 0x48a40;
    case T('a', 'p', 'p', 'l'):
        return 0x3a78c;
    case T('e', 'p', 'p', 'c'):
        return 0x483f4;
    }
    return 0;
}

static int convert_classic_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t event = call->words[0], output = call->words[1];
    if (!output)
        return result_word(call, 0);
    EventRecord* record = ROMlib_carbon_guest_memory(output, event ? sizeof *record : sizeof record->what, event != 0);
    if (!record)
        return 0;
    if (!event)
        return result_word(call, record->what != 0);

    uint32_t address, key;
    if (!unmask_event(ref, event, &address, &key))
        return 0;
    const Byte* object = ROMlib_carbon_guest_memory(address, event_size, 0);
    if (!object)
        return 0;
    const uint32_t converter = classic_event_converter(load_word(object, event_class_field));
    _Alignas(16) EventRecord original = {0};
    const uint32_t fetch[] = {event, US_TO_SYN68K(&original)};
    uint32_t found;
    if (!cfp_private(ref, 0xb4cb0, fetch, NELEM(fetch), &found))
        return 0;
    if (!found) {
        double time;
        const uint64_t bits = load_double_bits(object, event_time_field);
        memcpy(&time, &bits, sizeof time);
        float ticks_per_second;
        if (!toc_float(ref, -0x1ac, 0, &ticks_per_second))
            return 0;
        time *= ticks_per_second;
        ROMlib_carbon_ppc_frame ticks = *call;
        memcpy(&ticks.floating[0], &time, sizeof time);
        if (!cfx_private_frame(ref, 0xb0f24, &ticks))
            return 0;
        original.when = CL(ticks.words[0]);
    }

    *record = (EventRecord){.when = original.when};
    const uint32_t point = output + offsetof(EventRecord, where);
    const uint32_t convert[] = {event, output};
    return cfp_private(ref, 0xb1050, &point, 1, NULL) &&
           (!converter || cfp_private(ref, converter, convert, NELEM(convert), NULL)) &&
           result_word(call, record->what != 0);
}

static int flush_classic_queue(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t classic_queue_mask = 0x7abf;
    const uint32_t flush_mask = call->words[0] & classic_queue_mask, stop_mask = call->words[1] & classic_queue_mask;
    uint32_t main_queue, iterator, event;
    if (!event_queue_ref(ref, 0, &main_queue) || !queue_iterator_open(ref, main_queue, &iterator))
        return 0;
    if (!iterator)
        return 1;
    int ok = queue_iterator_current(ref, iterator, &event);
    while (ok && event) {
        ROMlib_carbon_ppc_frame check = {.words = {event, stop_mask}};
        ok = is_event_in_classic_mask(ref, &check);
        if (!ok || check.words[0])
            break;
        check.words[0] = event;
        check.words[1] = flush_mask;
        ok = is_event_in_classic_mask(ref, &check);
        if (ok && check.words[0]) {
            uint32_t remove[] = {0, event};
            ok = event_queue_ref(ref, 0, &remove[0]) &&
                 event_remove_ref(ref, remove);
        }
        if (ok)
            ok = queue_iterator_next(ref, iterator, &event);
    }
    return queue_iterator_close(ref, iterator) && ok;
}

static int fire_event_loop_timers(const ROMlib_carbon_reference* ref, uint32_t opaque_loop);

static int classic_mouse_button(const ROMlib_carbon_reference* ref, int delegate_slot, ROMlib_carbon_ppc_frame* call)
{
    uint32_t nested_wait, depth_address, delegate;
    if (!global_word(ref, -0xea0, &nested_wait) || !toc_pointer(ref, -0xeac, &depth_address))
        return 0;
    if (nested_wait) {
        uint32_t loop;
        if (!cfp_private(ref, 0xb3468, NULL, 0, &loop) || !fire_event_loop_timers(ref, loop))
            return 0;
    }
    Byte* depth = ROMlib_carbon_guest_memory(depth_address, sizeof(uint32_t), 1);
    if (!depth || !global_word(ref, delegate_slot, &delegate))
        return 0;
    store_word(depth, 0, load_word(depth, 0) + 1);
    const uint32_t args[] = {delegate, 0x10};
    uint32_t result;
    const int ok = cfp_private(ref, 0xb5670, args, NELEM(args), &result);
    store_word(depth, 0, load_word(depth, 0) - 1);
    return ok && result_word(call, (uint8_t)result);
}

static int classic_os_event(const ROMlib_carbon_reference* ref, enum carbon_event_operation operation,
                            int delegate_slot, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t mask = (uint16_t)call->words[0], record = call->words[1];
    uint32_t result = 0;
    if (operation == event_classic_available) {
        uint32_t loop;
        const uint32_t lookup[] = {mask, record, 0, 0, 0};
        if (!current_loop_ref(ref, &loop) || !fire_event_loop_timers(ref, loop) ||
            !cfp_private(ref, 0x3b618, lookup, NELEM(lookup), &result))
            return 0;
    }
    else if (mask) {
        uint32_t depth_address;
        if (!toc_pointer(ref, -0xeac, &depth_address))
            return 0;
        Byte* depth = ROMlib_carbon_guest_memory(depth_address, sizeof(uint32_t), 1);
        if (!depth)
            return 0;
        store_word(depth, 0, load_word(depth, 0) + 1);
        const uint32_t lookup[] = {mask & 0x3e, record, operation == event_classic_os_get, 0};
        const int ok = cfp_private(ref, 0x3bf60, lookup, NELEM(lookup), &result);
        store_word(depth, 0, load_word(depth, 0) - 1);
        if (!ok)
            return 0;
    }
    if (!result) {
        uint32_t delegate;
        const uint32_t args[] = {mask, record};
        if (!global_word(ref, delegate_slot, &delegate) || !cfp_callback(delegate, args, NELEM(args), &result))
            return 0;
    }
    return result_word(call, result);
}

static int is_cancel_key_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t address, key;
    const uint32_t event = call->words[0];
    if (!unmask_event(ref, event, &address, &key))
        return 0;
    if (!address)
        return result_word(call, 0);
    const Byte* object = ROMlib_carbon_guest_memory(address, event_size, 0);
    if (!object)
        return 0;
    const uint32_t kind = load_word(object, event_kind_field);
    if (load_word(object, event_class_field) != TICK("keyb") || (kind != 1 && kind != 2))
        return result_word(call, 0);

    _Alignas(16) uint32_t values[4] = {0};
    const uint32_t output = US_TO_SYN68K(values);
    const uint32_t modifiers[] = {event, output};
    const uint32_t character[] = {event, output + 4};
    const uint32_t code[] = {event, output + 8};
    uint32_t status;
    if (!cfp_private(ref, 0x48cd4, modifiers, NELEM(modifiers), NULL) ||
        !cfp_private(ref, 0x48d18, character, NELEM(character), &status))
        return 0;
    if (status)
        return result_word(call, 0);
    if (!cfp_private(ref, 0x48e64, code, NELEM(code), &status))
        return 0;
    if (status)
        return result_word(call, 0);
    const uint32_t script_variable = smKCHRCache;
    uint32_t translation, characters = CL(values[1]);
    if (!cfp_native_frame(carbon_vector_GetScriptManagerVariable, &script_variable, 1, &translation))
        return 0;
    if (translation) {
        const uint32_t args[] = {translation, (uint16_t)((CL(values[0]) & 0xfe00) | CL(values[2])), output + 12};
        if (!cfp_private(ref, 0xb65b8, args, NELEM(args), &characters))
            return 0;
    }
    const Byte first = characters, second = characters >> 16;
    return result_word(call, first == 0x1b || second == 0x1b ||
                                 ((CL(values[0]) & cmdKey) && (first == '.' || second == '.')));
}

// Discard input already queued before the cancel. Other event classes and
// input posted after the cancel are still needed by the application.
static int discard_input_through_cancel(const ROMlib_carbon_reference* ref, uint32_t queue, uint32_t cancel)
{
    uint32_t iterator, event = 0;
    if (!queue_iterator_open(ref, queue, &iterator))
        return 0;
    int ok = queue_iterator_current(ref, iterator, &event);
    while (ok && event) {
        uint32_t event_class;
        ok = event_read_ref(ref, event, event_class_field, &event_class);
        if (ok && (event == cancel || event_class == TICK("mous") || event_class == TICK("keyb"))) {
            const uint32_t remove[] = {queue, event};
            ok = event_remove_ref(ref, remove);
        }
        if (event == cancel) {
            ok = ok && notify_event_monitors(ref, 0x10, event);
            break;
        }
        if (ok)
            ok = queue_iterator_next(ref, iterator, &event);
    }
    return queue_iterator_close(ref, iterator) && ok;
}

static int check_event_queue_for_cancel(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t queue, iterator, event = 0;
    if (!event_queue_ref(ref, 0, &queue) || !queue_iterator_open(ref, queue, &iterator))
        return 0;
    int ok = queue_iterator_current(ref, iterator, &event);
    bool cancelled = false;
    while (ok && event) {
        ROMlib_carbon_ppc_frame check = {.words = {event}};
        ok = is_cancel_key_event(ref, &check);
        if (ok && check.words[0]) {
            // Keep the outer iterator open while the inner pass removes the
            // cancel. The outer iterator still owns a reference to that event.
            ok = discard_input_through_cancel(ref, queue, event);
            cancelled = true;
            break;
        }
        if (ok)
            ok = queue_iterator_next(ref, iterator, &event);
    }
    if (!queue_iterator_close(ref, iterator) || !ok)
        return 0;
    if (cancelled)
        return result_word(call, 1);

    _Alignas(8) EventRecord classic = {0};
    const uint32_t output = US_TO_SYN68K(&classic);
    uint32_t status;
    return cfp_private(ref, 0xb4cf8, &output, 1, &status) && result_word(call, status != 0);
}

static int is_context_menu_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t address, key;
    if (!unmask_event(ref, call->words[0], &address, &key))
        return 0;
    if (!address)
        return result_word(call, 0);
    const Byte* event = ROMlib_carbon_guest_memory(address, event_size, 0);
    if (!event)
        return 0;
    const uint32_t event_class = load_word(event, event_class_field), kind = load_word(event, event_kind_field);
    if (!((event_class == TICK("mous") && kind == 1) || (event_class == TICK("wind") && (kind == 37 || kind == 85))))
        return result_word(call, 0);

    _Alignas(8) uint16_t button = 0;
    _Alignas(8) uint32_t modifiers = 0;
    uint32_t status;
    if (!read_event_parameter(ref, event, TICK("mbtn"), TICK("mbtn"), &button, sizeof button, &status))
        return 0;
    if (status)
        return result_word(call, 0);
    const uint32_t context_modifiers = ControlKey | optionKey | shiftKey | cmdKey;
    return read_event_parameter(ref, event, TICK("kmod"), TICK("magn"), &modifiers, sizeof modifiers, &status) &&
           result_word(call, !status && (CW(button) == 2 || (CL(modifiers) & context_modifiers) == ControlKey));
}

static int could_be_menu_key_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t address, key;
    if (!unmask_event(ref, call->words[1], &address, &key))
        return 0;
    if (!address)
        return result_word(call, 0);
    const Byte* event = ROMlib_carbon_guest_memory(address, event_size, 0);
    if (!event)
        return 0;
    const uint32_t kind = load_word(event, event_kind_field);
    if (kind != 1 && kind != 2)
        return result_word(call, 0);
    uint32_t pending, flags;
    if (!global_word(ref, -0xc8c, &pending) || !global_word(ref, -0x15a8, &flags))
        return 0;
    if (pending || !(flags & 1))
        return result_word(call, 1);

    _Alignas(8) uint32_t modifiers = 0;
    uint32_t status, required;
    return read_event_parameter(ref, event, TICK("kmod"), TICK("magn"), &modifiers, sizeof modifiers, &status) &&
           global_word(ref, -0x15a4, &required) && result_word(call, (CL(modifiers) & required) == required);
}

static int masked_ref(const ROMlib_carbon_reference* ref, int key_slot, uint32_t handle, uint32_t* object)
{
    uint32_t key;
    *object = 0;
    if (!handle)
        return 1;
    if (!global_word(ref, key_slot, &key))
        return 0;
    *object = handle ^ key;
    return 1;
}

static int get_flag(const ROMlib_carbon_reference* ref, int slot, Byte** flag)
{
    uint32_t address;
    if (!toc_pointer(ref, slot, &address))
        return 0;
    *flag = ROMlib_carbon_guest_memory(address, 1, 1);
    return *flag != NULL;
}

enum control_drag_operation {
    control_drag_track,
    control_drag_receive,
    control_drag_enable,
    control_drag_query,
    window_drag_enable,
    window_drag_query,
};

enum {
    control_drag_property = T('d', 'r', 'a', 'g'),
    window_drag_property = T('c', 'd', 'r', 'g'),
    control_drag_feature = 0x1000,
    drag_not_accepted = -1857
};

static int control_drag_delegate(const ROMlib_carbon_reference* ref, enum control_drag_operation operation,
                                 uint32_t* delegate)
{
    static const struct {
        int flag, vector, name;
    } entries[] = {
        {-0x540, -0x53c, 0x0d}, {-0x538, -0x534, 0x28}, {-0x528, -0x524, 0x42},
        {-0x520, -0x51c, 0x61}, {-0x518, -0x514, 0x7f},
    };

    Byte* initialized;
    uint32_t slot;
    if (!get_flag(ref, entries[operation].flag, &initialized) || !toc_pointer(ref, entries[operation].vector, &slot))
        return 0;
    if (*initialized)
        return cfp_get(slot, delegate);
    uint32_t strings;
    if (!toc_pointer(ref, -0x11c, &strings))
        return 0;
    const uint32_t names[] = {strings, strings + entries[operation].name};
    if (!cfp_private(ref, 0x55c5c, names, NELEM(names), delegate) || !cfp_write(slot, *delegate))
        return 0;
    *initialized = 1;
    return 1;
}

static int install_window_drag_handlers(const ROMlib_carbon_reference* ref, uint32_t window, int enabled)
{
    uint32_t track, receive;
    if (!toc_pointer(ref, -0x530, &track) || !toc_pointer(ref, -0x52c, &receive))
        return 0;
    const uint32_t tracker[] = {track, window, 0}, receiver[] = {receive, window, 0};
    return cfp_private(ref, enabled ? 0xb5a60 : 0xb5a90, tracker, enabled ? 3 : 2, NULL) &&
           cfp_private(ref, enabled ? 0xb5a78 : 0xb5aa8, receiver, enabled ? 3 : 2, NULL);
}

static int event_system_property(enum carbon_property_operation operation, bool control,
                                 const uint32_t* args, unsigned count, uint32_t* status)
{
    ROMlib_carbon_ppc_frame entry = {0};
    memcpy(entry.words, args, count * sizeof *args);
    if (!ROMlib_carbon_system_property(operation, control, &entry))
        return 0;
    if (status)
        *status = entry.words[0];
    return 1;
}

static int window_drag(const ROMlib_carbon_reference* ref, enum control_drag_operation operation,
                       ROMlib_carbon_ppc_frame* call)
{
    const uint32_t window = call->words[0];
    _Alignas(8) Byte enabled = 0;
    const uint32_t property = US_TO_SYN68K(&enabled);
    uint32_t status;
    if (operation == window_drag_query) {
        Byte* output = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 1, 1) : NULL;
        if (!output)
            return result_word(call, paramErr);
        const uint32_t query[] = {window, window_drag_property, 1, 0, property};
        if (!event_system_property(property_get, false, query, NELEM(query), &status))
            return 0;
        if ((int32_t)status == window_property_not_found)
            status = noErr;
        if (!status)
            *output = enabled;
        return result_word(call, status);
    }

    const int enable = (uint8_t)call->words[1] != 0;
    if (!enable) {
        const uint32_t query[] = {window, window_drag_property, 1, 0, property};
        if (!event_system_property(property_get, false, query, NELEM(query), &status))
            return 0;
        if (status || enabled != 1)
            return result_word(call, noErr);
    }
    enabled = enable;
    const uint32_t update[] = {window, window_drag_property, 1, property};
    return event_system_property(property_set, false, update, NELEM(update), &status) &&
           ((enable && status) || install_window_drag_handlers(ref, window, enable)) && result_word(call, noErr);
}

static int enable_control_drag(const ROMlib_carbon_reference* ref, uint32_t control, Byte enable,
                               ROMlib_carbon_ppc_frame* call)
{
    _Alignas(8) Byte enabled = enable;
    const uint32_t set[] = {control, control_drag_property, 1, US_TO_SYN68K(&enabled)};
    if (!event_system_property(enable ? property_set : property_remove, true, set, enable ? NELEM(set) : 2, NULL))
        return 0;
    uint32_t owner, master, status;
    const uint32_t query[] = {control, control_drag_property, 1, 0, US_TO_SYN68K(&enabled)};
    if (!cfp_get(control, &master) || !master || !cfp_get(master + 4, &owner) ||
        !event_system_property(property_get, true, query, NELEM(query), &status))
        return 0;
    if (status)
        return result_word(call, noErr);
    _Alignas(8) uint32_t features = 0;
    const uint32_t feature[] = {control, US_TO_SYN68K(&features)};
    if (!cfp_private(ref, 0xb5a30, feature, NELEM(feature), &status))
        return 0;
    if (status || !(CL(features) & control_drag_feature))
        return result_word(call, noErr);
    const uint32_t auto_tracking[] = {owner, US_TO_SYN68K(&enabled)};
    if (!cfp_private(ref, 0xb1b90, auto_tracking, NELEM(auto_tracking), &status))
        return 0;
    if (status || !enabled)
        return result_word(call, noErr);
    enabled = 1;
    const uint32_t set_window[] = {owner, window_drag_property, 1, US_TO_SYN68K(&enabled)};
    return event_system_property(property_set, false, set_window, NELEM(set_window), &status) &&
           (status || install_window_drag_handlers(ref, owner, 1)) && result_word(call, noErr);
}

static int control_drag(const ROMlib_carbon_reference* ref, enum control_drag_operation operation,
                        ROMlib_carbon_ppc_frame* call)
{
    const uint32_t control = call->words[0];
    bool native_control = false;
    if (operation < window_drag_enable && control) {
        ControlHandle handle = ROMlib_carbon_try_guest_memory(control, sizeof *handle, 0);
        native_control = ROMlib_live_control_aux(handle) != NULL;
        ROMlib_carbon_reference validator;
        bool saved_control = !native_control;
        if (native_control && ROMlib_carbon_probe_reference("ControlsLib", "IsValidControlHandle", &validator)) {
            const ROMlib_carbon_export* entry =
                ROMlib_carbon_find_library_export("ControlsLib", "IsValidControlHandle", 2);
            ROMlib_carbon_ppc_frame query = *call;
            const bool compatible = validator.code_size == 0xc580 && validator.toc && !validator.toc_offset &&
                                    validator.toc_size == 0xfd8;
            const int found = compatible && entry && entry->signature == ROMLIB_CARBON_PPC_FRAME
                                  ? ((ROMlib_carbon_frame_entry)entry->function)(&query)
                                  : ROMlib_carbon_invoke_frame(validator.function, &query);
            if (!found)
                return 0;
            saved_control = query.words[0] != 0;
        }
        if (saved_control) {
            static const char* const names[] = {
                [control_drag_track] = "HandleControlDragTracking",
                [control_drag_receive] = "HandleControlDragReceive",
                [control_drag_enable] = "SetControlDragTrackingEnabled",
                [control_drag_query] = "IsControlDragTrackingEnabled",
            };
            ROMlib_carbon_reference saved;
            if (ROMlib_carbon_probe_reference("ControlsLib", names[operation], &saved)) {
                const ROMlib_carbon_export* entry = ROMlib_carbon_find_library_export("ControlsLib", names[operation], 2);
                if (saved.code_size == 0xc580 && saved.toc && !saved.toc_offset && saved.toc_size == 0xfd8 &&
                    entry && entry->signature == ROMLIB_CARBON_PPC_FRAME)
                    return ((ROMlib_carbon_frame_entry)entry->function)(call);
                return ROMlib_carbon_invoke_frame(saved.function, call);
            }
        }
    }
    if (operation >= window_drag_enable && operation != window_drag_query) {
        uint32_t delegate;
        if (!control_drag_delegate(ref, operation, &delegate))
            return 0;
        if (delegate) {
            uint32_t args[] = {control, call->words[1], call->words[2], call->words[3]}, status;
            if (operation == control_drag_track)
                args[1] = (int16_t)args[1];
            else if (operation == control_drag_enable || operation == window_drag_enable)
                args[1] = (uint8_t)args[1];
            return cfp_callback(delegate, args, operation == control_drag_track ? 4 : 2, &status) &&
                   result_word(call, status);
        }
    }
    if (operation >= window_drag_enable)
        return window_drag(ref, operation, call);
    uint32_t valid = native_control;
    if (!valid && !cfp_private(ref, 0xb1b30, &control, 1, &valid))
        return 0;
    if (!valid)
        return result_word(call, paramErr);
    if (operation == control_drag_enable)
        return enable_control_drag(ref, control, (uint8_t)call->words[1], call);

    const int tracking = operation == control_drag_track;
    const int16_t message = call->words[1];
    static const uint32_t tracking_messages[] = {0x26, 0x28, 0x27};
    if (tracking && (message < 2 || message > 4))
        return result_word(call, paramErr);
    Byte* accepted = NULL;
    if (tracking && call->words[3]) {
        accepted = ROMlib_carbon_guest_memory(call->words[3], 1, 1);
        if (!accepted)
            return 0;
        *accepted = 0;
    }
    Byte* enabled = NULL;
    if (operation == control_drag_query) {
        enabled = call->words[1] ? ROMlib_carbon_try_guest_memory(call->words[1], 1, 1) : NULL;
        if (!enabled)
            return result_word(call, paramErr);
    }
    _Alignas(8) Byte marker = 0;
    uint32_t status;
    const uint32_t query[] = {control, control_drag_property, 1, 0, US_TO_SYN68K(&marker)};
    if (!event_system_property(property_get, true, query, NELEM(query), &status))
        return 0;
    if (enabled) {
        *enabled = status == 0;
        return result_word(call, noErr);
    }
    if (status)
        return result_word(call, tracking ? noErr : drag_not_accepted);
    _Alignas(8) uint32_t features = 0;
    const uint32_t feature[] = {control, US_TO_SYN68K(&features)};
    if (!cfp_private(ref, 0xb5a30, feature, NELEM(feature), &status))
        return 0;
    if (status || !(CL(features) & control_drag_feature))
        return result_word(call, status ? status : tracking ? noErr : drag_not_accepted);
    const uint32_t send[] = {control, tracking ? tracking_messages[message - 2] : 0x29, call->words[tracking ? 2 : 1]};
    if (!cfp_private(ref, 0xb5a48, send, NELEM(send), &status))
        return 0;
    if (accepted)
        *accepted = (Byte)status;
    return result_word(call, tracking ? noErr : status);
}

static int new_event_manager_object(const ROMlib_carbon_reference* ref, int class_slot, uint32_t* result)
{
    uint32_t creation[] = {0, 0, 0};
    return global_word(ref, -0x2e7c, &creation[0]) && global_word(ref, class_slot, &creation[1]) &&
           cfp_private(ref, 0x4bef0, creation, 3, result);
}

static int new_queue(const ROMlib_carbon_reference* ref, uint32_t* queue)
{
    Byte* initialized;
    if (!get_flag(ref, -0xd70, &initialized))
        return 0;
    if (!*initialized) {
        uint32_t description, class_slot, key_slot, class_ref, ticks;
        if (!toc_pointer(ref, -0xd7c, &description) || !toc_pointer(ref, -0xd78, &class_slot) ||
            !toc_pointer(ref, -0xd74, &key_slot) || !cfp_private(ref, 0x4be28, &description, 1, &class_ref) ||
            !cfp_write(class_slot, class_ref) || !cfp_private(ref, 0xb10f8, NULL, 0, &ticks) ||
            !cfp_write(key_slot, ticks ^ UINT32_C(0x777a7a70)))
            return 0;
        *initialized = 1;
    }
    return new_event_manager_object(ref, -0xd78, queue);
}

static int new_loop(const ROMlib_carbon_reference* ref, uint32_t* loop)
{
    if (!new_event_manager_object(ref, -0xdcc, loop))
        return 0;
    if (!*loop)
        return 1;
    Byte* record = ROMlib_carbon_guest_memory(*loop, 0x26, 1);
    if (!record)
        return 0;
    store_word(record, 0x10, 0);
    store_word(record, 0x14, 0);
    record[0x18] = 1;
    record[0x24] = record[0x25] = 0;
    const uint32_t lock = *loop + 0x1c, queue = *loop + 0x20;
    return cfp_private(ref, 0xb22f8, &lock, 1, NULL) && cfp_private(ref, 0xb2280, &queue, 1, NULL);
}

static int current_manager_object(const ROMlib_carbon_reference* ref, int is_loop, uint32_t* result)
{
    uint32_t preemptive;
    if (!cfp_private(ref, 0xb2358, NULL, 0, NULL) || !cfp_private(ref, 0xb2310, NULL, 0, &preemptive))
        return 0;
    if (!preemptive)
        return global_word(ref, is_loop ? -0xdb4 : -0xd6c, result);

    Byte* initialized;
    uint32_t storage, key;
    if (!get_flag(ref, is_loop ? -0xdb0 : -0xd68, &initialized) ||
        !toc_pointer(ref, is_loop ? -0xdac : -0xd64, &storage))
        return 0;
    if (!*initialized) {
        if (!cfp_private(ref, 0xb2340, &storage, 1, NULL))
            return 0;
        *initialized = 1;
    }
    if (!cfp_get(storage, &key) || !cfp_private(ref, 0xb2370, &key, 1, result))
        return 0;
    if (*result)
        return 1;
    if (!(is_loop ? new_loop(ref, result) : new_queue(ref, result)))
        return 0;
    const uint32_t arguments[] = {key, *result};
    return cfp_private(ref, 0xb22b0, arguments, 2, NULL);
}

static int get_queue(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int current)
{
    uint32_t slot, queue, result;
    if (current) {
        if (!current_manager_object(ref, 0, &queue))
            return 0;
    }
    else {
        if (!toc_pointer(ref, -0xd6c, &slot) || !cfp_get(slot, &queue))
            return 0;
        if (!queue && (!new_queue(ref, &queue) || !cfp_write(slot, queue)))
            return 0;
    }
    return masked_ref(ref, -0xd74, queue, &result) && result_word(call, result);
}

static int enter_region(const ROMlib_carbon_reference* ref, uint32_t lock)
{
    const uint32_t lock_args[] = {lock, INT32_MAX};
    return cfp_private(ref, 0xb2328, lock_args, 2, NULL);
}

static int leave_region(const ROMlib_carbon_reference* ref, uint32_t lock)
{
    return cfp_private(ref, 0xb2388, &lock, 1, NULL);
}

/* Use the original iterator record so queue mutation can repair its
   lookahead, including mutations from callbacks that still use the PEF. */
static int queue_iterator_event(const ROMlib_carbon_reference* ref, uint32_t queue, uint32_t address,
                                uint32_t* event)
{
    if (!address || address == queue + 0x10) {
        *event = 0;
        return 1;
    }
    uint32_t key;
    if (!event_key(ref, &key))
        return 0;
    *event = address ^ key;
    return 1;
}

static int queue_iterator_current(const ROMlib_carbon_reference* ref, uint32_t iterator, uint32_t* event)
{
    *event = 0;
    if (!iterator)
        return 1;
    const Byte* cursor = ROMlib_carbon_guest_memory(iterator, 12, 0);
    return cursor && queue_iterator_event(ref, load_word(cursor, 0), load_word(cursor, 4), event);
}

static int queue_iterator_successor(uint32_t queue, uint32_t address, uint32_t* next)
{
    /* Skip the separators between the three priority lists. */
    for (unsigned i = 0; i < 3; ++i) {
        if (!address || !cfp_get(address + 4, next))
            return 0;
        address = *next;
        if (address != queue + 0x60 && address != queue + 0xb0)
            return 1;
    }
    return ROMlib_carbon_report_failure("Circular Carbon event queue separators");
}

static int queue_iterator_next(const ROMlib_carbon_reference* ref, uint32_t iterator, uint32_t* event)
{
    *event = 0;
    if (!iterator)
        return 1;
    Byte* cursor = ROMlib_carbon_guest_memory(iterator, 12, 1);
    if (!cursor)
        return 0;
    const uint32_t queue = load_word(cursor, 0);
    uint32_t lock;
    if (!cfp_get(queue + 0x118, &lock) || !enter_region(ref, lock))
        return 0;

    uint32_t old_event;
    int ok = queue_iterator_event(ref, queue, load_word(cursor, 4), &old_event) &&
             event_release_ref(ref, old_event);
    if (ok) {
        const uint32_t next = load_word(cursor, 8);
        uint32_t successor;
        ok = queue_iterator_successor(queue, next, &successor) &&
             queue_iterator_event(ref, queue, next, event);
        if (ok) {
            store_word(cursor, 4, next);
            store_word(cursor, 8, successor);
            ok = event_retain_ref(ref, *event);
        }
    }
    return leave_region(ref, lock) && ok;
}

static int queue_iterator_open(const ROMlib_carbon_reference* ref, uint32_t opaque_queue, uint32_t* iterator)
{
    uint32_t queue, address;
    const uint32_t size = 16;
    *iterator = 0;
    if (!masked_ref(ref, -0xd74, opaque_queue, &queue))
        return 0;
    if (!queue)
        return 1;
    if (!event_pool_allocate(ref, size, &address))
        return 0;
    if (!address)
        return 1;

    Byte* record = ROMlib_carbon_guest_memory(queue, 0x120, 1);
    Byte* cursor = ROMlib_carbon_guest_memory(address, size, 1);
    if (!record || !cursor || !cfp_private(ref, 0x4bfd8, &queue, 1, NULL))
        return 0;
    store_word(cursor, 0, queue);
    const uint32_t observer_lock = load_word(record, 0x11c);
    const uint32_t queue_lock = load_word(record, 0x118);
    if (!enter_region(ref, observer_lock))
        return 0;
    int ok = enter_region(ref, queue_lock);
    if (ok) {
        uint32_t current, next, event;
        ok = queue_iterator_successor(queue, queue + 0x10, &current) &&
             queue_iterator_successor(queue, current, &next) &&
             queue_iterator_event(ref, queue, current, &event);
        if (ok) {
            store_word(cursor, 4, current);
            store_word(cursor, 8, next);
            ok = event_retain_ref(ref, event);
        }
        if (ok) {
            store_word(cursor, 12, load_word(record, 0x110));
            store_word(record, 0x110, address);
            *iterator = address;
        }
        ok = leave_region(ref, queue_lock) && ok;
    }
    return leave_region(ref, observer_lock) && ok;
}

static int queue_iterator_close(const ROMlib_carbon_reference* ref, uint32_t iterator)
{
    if (!iterator)
        return 1;
    const Byte* cursor = ROMlib_carbon_guest_memory(iterator, 16, 0);
    if (!cursor)
        return 0;
    const uint32_t queue = load_word(cursor, 0);
    uint32_t queue_lock, observer_lock, event;
    if (!cfp_get(queue + 0x118, &queue_lock) || !cfp_get(queue + 0x11c, &observer_lock) ||
        !enter_region(ref, queue_lock))
        return 0;
    int ok = queue_iterator_event(ref, queue, load_word(cursor, 4), &event) && event_release_ref(ref, event);
    if (!leave_region(ref, queue_lock) || !ok || !enter_region(ref, observer_lock))
        return 0;

    uint32_t link = queue + 0x110, found;
    while ((ok = cfp_get(link, &found)) && found && found != iterator)
        link = found + 12;
    if (ok && found == iterator)
        ok = cfp_write(link, load_word(cursor, 12));
    if (!leave_region(ref, observer_lock) || !ok)
        return 0;
    const int released = cfp_private(ref, 0x4bfe8, &queue, 1, NULL);
    return event_pool_free(ref, iterator) && released;
}

static int queue_iterator_skip_removed(const ROMlib_carbon_reference* ref, uint32_t queue, Byte* record,
                                       uint32_t removed)
{
    const uint32_t lock = load_word(record, 0x11c);
    if (!enter_region(ref, lock))
        return 0;
    int ok = 1;
    uint32_t successor = 0;
    int have_successor = 0;
    for (uint32_t address = load_word(record, 0x110); ok && address;) {
        Byte* cursor = ROMlib_carbon_guest_memory(address, 16, 1);
        if (!cursor) {
            ok = 0;
            break;
        }
        if (load_word(cursor, 8) == removed) {
            if (!have_successor) {
                ok = queue_iterator_successor(queue, removed, &successor);
                have_successor = ok;
            }
            if (ok)
                store_word(cursor, 8, successor);
        }
        address = load_word(cursor, 12);
    }
    return leave_region(ref, lock) && ok;
}

/* All callers hold the queue lock. Notify registered iterators before
   rewriting the links or releasing the queue's reference to the event. */
static int detach_queued_event(const ROMlib_carbon_reference* ref, uint32_t queue, Byte* record, uint32_t address,
                               Byte* event)
{
    if (load_word(record, 0x110) && !queue_iterator_skip_removed(ref, queue, record, address))
        return 0;
    const uint32_t next = load_word(event, 4), previous = load_word(event, 8);
    if (!next || !previous)
        return ROMlib_carbon_report_failure("Missing Carbon event queue link");
    Byte* successor = ROMlib_carbon_guest_memory(next, 12, 1);
    Byte* predecessor = ROMlib_carbon_guest_memory(previous, 12, 1);
    if (!successor || !predecessor)
        return 0;
    store_word(predecessor, 4, next);
    store_word(successor, 8, previous);
    memset(event, 0, 12);
    store_word(record, 0x10c, load_word(record, 0x10c) - 1);
    return 1;
}

static int unlink_queued_event(const ROMlib_carbon_reference* ref, uint32_t queue, uint32_t address, Byte* event,
                               ROMlib_carbon_ppc_frame* call)
{
    Byte* record = ROMlib_carbon_guest_memory(queue, 0x11c, 1);
    if (!record)
        return 0;
    const uint32_t lock = load_word(record, 0x118);
    if (!enter_region(ref, lock))
        return 0;
    uint32_t status = -9877;
    int ok = 1;
    if (load_word(event, 0) == call->words[0]) {
        ok = detach_queued_event(ref, queue, record, address, event);
        if (ok)
            status = noErr;
    }
    const int unlocked = leave_region(ref, lock);
    if (!ok || !unlocked)
        return 0;
    if (!status) {
        Byte* logging;
        const uint32_t opaque = call->words[1];
        if (!event_release_ref(ref, opaque) || !get_flag(ref, -0xd60, &logging))
            return 0;
        if (*logging) {
            uint32_t message;
            if (!toc_pointer(ref, -0x190, &message))
                return 0;
            const uint32_t log_args[] = {message + 0x35, opaque, 1};
            if (!cfp_private(ref, 0x40d90, log_args, 3, NULL))
                return 0;
        }
    }
    return result_word(call, status);
}

static int notify_event_loop(const ROMlib_carbon_reference* ref, uint32_t opaque_loop, unsigned notification, uint32_t* status)
{
    uint32_t loop;
    if (!masked_ref(ref, -0xdc8, opaque_loop, &loop))
        return 0;
    *status = loop ? noErr : paramErr;
    if (!loop)
        return 1;

    Byte* record = ROMlib_carbon_guest_memory(loop, 0x26, notification != 3);
    if (!record)
        return 0;
    if (record[0x18]) {
        const uint32_t arguments[] = {load_word(record, 0x20), notification, 0, 0};
        return cfp_private(ref, 0xb22c8, arguments, NELEM(arguments), NULL);
    }

    if (notification != 3)
        record[notification == 1 ? 0x24 : 0x25] = 1;
    _Alignas(8) uint32_t process_serial_number[2] = {0};
    const uint32_t process = US_TO_SYN68K(process_serial_number);
    return cfp_native_frame(carbon_vector_GetCurrentProcess, &process, 1, NULL) &&
           cfp_private(ref, 0xb7b18, &process, 1, NULL);
}

static int post_queued_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t opaque_queue = call->words[0], opaque_event = call->words[1];
    const int16_t priority = call->words[2];
    if (!opaque_queue || !opaque_event || priority < 0 || priority >= 3)
        return result_word(call, paramErr);

    uint32_t queue, address, key;
    if (!masked_ref(ref, -0xd74, opaque_queue, &queue) || !unmask_event(ref, opaque_event, &address, &key))
        return 0;
    if (!queue || !address)
        return result_word(call, paramErr);
    Byte* record = ROMlib_carbon_guest_memory(queue, 0x11c, 1);
    Byte* event = ROMlib_carbon_guest_memory(address, event_size, 1);
    if (!record || !event)
        return 0;
    const uint32_t lock = load_word(record, 0x118);
    if (!enter_region(ref, lock))
        return 0;
    if (load_word(event, 4))
        return leave_region(ref, lock) && result_word(call, -9860);

    uint32_t evicted = 0;
    int ok = 1;
    if (load_word(record, 0x10c) == 100) {
        uint32_t tail = load_word(record, 0x18);
        for (unsigned i = 0; ok && i < 2 && (tail == queue + 0x60 || tail == queue + 0xb0); ++i)
            ok = cfp_get(tail + 8, &tail);
        if (ok && (!tail || tail == queue + 0x10 || tail == queue + 0x60 || tail == queue + 0xb0))
            ok = ROMlib_carbon_report_failure("Missing Carbon event queue tail");
        if (ok) {
            Byte* dropped = ROMlib_carbon_guest_memory(tail, event_size, 1);
            ok = dropped && detach_queued_event(ref, queue, record, tail, dropped);
            if (ok)
                evicted = tail ^ key;
        }
    }

    if (ok) {
        const uint32_t next = load_word(record, 0x100 + 4 * (unsigned)priority);
        Byte* successor = ROMlib_carbon_guest_memory(next, 12, 1);
        const uint32_t previous = successor ? load_word(successor, 8) : 0;
        Byte* predecessor = successor ? ROMlib_carbon_guest_memory(previous, 12, 1) : NULL;
        ok = predecessor && event_retain_ref(ref, opaque_event);
        if (ok) {
            store_word(event, event_priority_field, (uint32_t)priority);
            store_word(event, 0, opaque_queue);
            store_word(event, 4, next);
            store_word(event, 8, previous);
            store_word(predecessor, 4, address);
            store_word(successor, 8, address);
            store_word(record, 0x10c, load_word(record, 0x10c) + 1);
        }
    }
    if (!leave_region(ref, lock) || !ok)
        return 0;

    Byte* logging;
    if (!get_flag(ref, -0xd60, &logging))
        return 0;
    uint32_t message = 0;
    if (evicted) {
        if (!event_release_ref(ref, evicted))
            return 0;
        if (*logging) {
            if (!toc_pointer(ref, -0x190, &message))
                return 0;
            const uint32_t log_args[] = {message, opaque_event, 1};
            if (!cfp_private(ref, 0x40d90, log_args, 3, NULL))
                return 0;
        }
    }
    const uint32_t loop = load_word(record, 0x114);
    uint32_t wake_status, attributes;
    if (!notify_event_loop(ref, loop, 2, &wake_status) ||
        !notify_event_monitors(ref, 8, opaque_event) ||
        !event_read_ref(ref, opaque_event, event_attributes_field, &attributes))
        return 0;
    if (attributes & 1) {
        uint32_t last_input;
        if (!toc_pointer(ref, -0xd5c, &last_input))
            return 0;
        Byte* time = ROMlib_carbon_guest_memory(last_input, sizeof(uint64_t), 1);
        if (!time)
            return 0;
        store_double_bits(time, 0, load_double_bits(event, event_time_field));
    }
    if (*logging) {
        if (!message && !toc_pointer(ref, -0x190, &message))
            return 0;
        const uint32_t log_args[] = {message + 0x27, opaque_event, 1};
        if (!cfp_private(ref, 0x40d90, log_args, 3, NULL))
            return 0;
    }
    return result_word(call, noErr);
}

static int queue_operation(const ROMlib_carbon_reference* ref, enum carbon_event_operation operation,
                           ROMlib_carbon_ppc_frame* call)
{
    uint32_t queue, result = 0;
    const uint32_t opaque_queue = call->words[0], opaque_event = call->words[1];
    if (operation == event_post_queue)
        return post_queued_event(ref, call);
    if (!masked_ref(ref, -0xd74, opaque_queue, &queue))
        return 0;
    if (operation == event_count_queue)
        return (!queue || cfp_get(queue + 0x10c, &result)) && result_word(call, result);

    uint32_t address, key;
    if (!unmask_event(ref, opaque_event, &address, &key))
        return 0;
    if (!queue || !address)
        return result_word(call, operation == event_remove_queue ? paramErr : 0);
    Byte* event = ROMlib_carbon_guest_memory(address, event_size, operation == event_remove_queue);
    if (!event)
        return 0;
    if (operation == event_is_queued)
        return result_word(call, load_word(event, 0) == opaque_queue);
    return unlink_queued_event(ref, queue, address, event, call);
}

enum queue_selection { queue_flush, queue_peek, queue_take };

static int event_matches(const Byte* event, uint32_t count, const Byte* types)
{
    if (!types)
        return 1;
    const uint32_t event_class = load_word(event, event_class_field);
    const uint32_t kind = load_word(event, event_kind_field);
    for (uint32_t i = 0; i < count; ++i, types += 8)
        if (event_class == load_word(types, 0) && kind == load_word(types, 4))
            return 1;
    return 0;
}

static int select_queued_events(const ROMlib_carbon_reference* ref, uint32_t queue, uint32_t count, uint32_t filters,
                                enum queue_selection selection, uint32_t* result)
{
    const Byte* types = NULL;
    if (count && filters) {
        if (count > UINT32_MAX / 8)
            return ROMlib_carbon_report_failure("Carbon event filter list is too large");
        types = ROMlib_carbon_guest_memory(filters, count * 8, 0);
        if (!types)
            return 0;
    }
    *result = 0;
    if (filters && !count)
        return 1;
    Byte* record = ROMlib_carbon_guest_memory(queue, 0x11c, 1);
    uint32_t key;
    if (!record || !event_key(ref, &key))
        return 0;
    const uint32_t lock = load_word(record, 0x118);
    if (!enter_region(ref, lock))
        return 0;
    int ok = 1;
    uint64_t remaining = (uint64_t)load_word(record, 0x10c) + 2;
    for (uint32_t address = load_word(record, 0x14); address != queue + 0x10;) {
        if (!address || !remaining--) {
            ok = ROMlib_carbon_report_failure("Invalid Carbon event queue list");
            break;
        }
        Byte* event = ROMlib_carbon_guest_memory(address, event_classic_field, selection != queue_peek);
        if (!event) {
            ok = 0;
            break;
        }
        const uint32_t next = load_word(event, 4);
        const int sentinel = address == queue + 0x60 || address == queue + 0xb0;
        if (!sentinel && (selection == queue_flush || !load_word(event, 0x2c)) && event_matches(event, count, types)) {
            const uint32_t opaque = address ^ key;
            if (selection == queue_peek) {
                ok = event_retain_ref(ref, opaque);
                if (ok)
                    *result = opaque;
                break;
            }
            ok = detach_queued_event(ref, queue, record, address, event);
            if (ok && selection == queue_take) {
                *result = opaque;
                break;
            }
            if (!ok || !event_release_ref(ref, opaque)) {
                ok = 0;
                break;
            }
        }
        address = next;
    }
    const int unlocked = leave_region(ref, lock);
    return ok && unlocked;
}

static int flush_classic_events(const ROMlib_carbon_reference* ref, int matching)
{
    Byte* initialized;
    uint32_t slot, delegate;
    if (!get_flag(ref, matching ? -0xd54 : -0xd4c, &initialized) ||
        !toc_pointer(ref, matching ? -0xd58 : -0xd50, &slot))
        return 0;
    if (!*initialized) {
        uint32_t strings;
        if (!toc_pointer(ref, -0x190, &strings))
            return 0;
        const uint32_t names[] = {strings + 0x44, strings + 0x54};
        if (!cfp_private(ref, 0x55c5c, names, 2, &delegate) || !cfp_write(slot, delegate))
            return 0;
        *initialized = 1;
    }
    if (!cfp_get(slot, &delegate))
        return 0;
    const uint32_t args[] = {matching ? 0 : UINT16_MAX, 0};
    return cfp_callback(delegate, args, 2, NULL);
}

static int flush_event_queue(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int matching)
{
    uint32_t queue, main_queue, ignored;
    const uint32_t count = matching ? call->words[1] : 0, types = matching ? call->words[2] : 0;
    if (!masked_ref(ref, -0xd74, call->words[0], &queue))
        return 0;
    if (!queue || (matching && (!count || !types)))
        return result_word(call, paramErr);
    if (!matching && !event_queue_ref(ref, 0, &main_queue))
        return 0;
    if ((matching || main_queue == call->words[0]) && !flush_classic_events(ref, matching))
        return 0;
    return select_queued_events(ref, queue, count, types, queue_flush, &ignored) && result_word(call, noErr);
}

static int compare_queued_events(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int remove)
{
    const uint32_t queue = call->words[0], comparator = call->words[1];
    uint32_t iterator, event = 0;
    if (!queue || !comparator)
        return result_word(call, remove ? paramErr : 0);
    if (!queue_iterator_open(ref, queue, &iterator))
        return 0;
    if (!iterator)
        return result_word(call, 0);
    int ok = queue_iterator_current(ref, iterator, &event);
    while (ok && event) {
        const uint32_t args[] = {comparator, 0x3d0, event, call->words[2]};
        uint32_t match;
        ok = cfp_private(ref, 0xb5670, args, 4, &match);
        if (!ok)
            break;
        if ((uint8_t)match) {
            if (!remove)
                break;
            const uint32_t item[] = {queue, event};
            if (!event_remove_ref(ref, item)) {
                ok = 0;
                break;
            }
        }
        ok = queue_iterator_next(ref, iterator, &event);
    }
    const int closed = queue_iterator_close(ref, iterator);
    return ok && closed && result_word(call, remove ? noErr : event);
}

static int install_handler(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t* words = call->words;
    if (!words[0] || !words[1] || words[1] == UINT32_MAX || words[2] > INT32_MAX / 8 || (words[2] && !words[3]))
        return result_word(call, paramErr);
    if ((words[2] && !ROMlib_carbon_guest_memory(words[3], words[2] * 8, 0)) ||
        (words[5] && !ROMlib_carbon_guest_memory(words[5], 4, 1)))
        return 0;
    const uint32_t args[] = {words[0], words[1], 2, words[2], words[3], words[4], words[5]};
    uint32_t status;
    return cfp_private(ref, 0x46230, args, 7, &status) && result_word(call, status);
}

enum { dispatch_cache_entry_size = 16, dispatch_cache_key_size = 8 };

static void sort_dispatch_cache(Byte* table, uint32_t count)
{
    /* The key contains two big-endian unsigned words. Preserve the
       original exchange order and move the full entry with its key. */
    for (uint32_t i = 0; i < count; ++i) {
        Byte* first = table + i * dispatch_cache_entry_size;
        for (uint32_t j = i + 1; j < count; ++j) {
            Byte* next = table + j * dispatch_cache_entry_size;
            if (memcmp(first, next, dispatch_cache_key_size) > 0) {
                Byte entry[dispatch_cache_entry_size];
                memcpy(entry, first, sizeof entry);
                memcpy(first, next, sizeof entry);
                memcpy(next, entry, sizeof entry);
            }
        }
    }
}

static int dispatch_handler_list(const ROMlib_carbon_reference* ref, uint32_t target, uint32_t event_class,
                                 uint32_t kind, uint32_t* handlers, uint32_t* count)
{
    const Byte* record = ROMlib_carbon_guest_memory(target, 0x51, 0);
    if (!record)
        return 0;
    const uint32_t table = load_word(record, 0x4c);
    const int dirty = record[0x50] != 0;
    uint32_t size;
    if (!cfp_native_frame(carbon_vector_GetHandleSize, &table, 1, &size))
        return 0;

    *handlers = *count = 0;
    const uint32_t entries = size / dispatch_cache_entry_size;
    Byte* data = NULL;
    if (entries) {
        uint32_t address;
        if (!cfp_get(table, &address) || !address)
            return 0;
        data = ROMlib_carbon_guest_memory(address, entries * dispatch_cache_entry_size, dirty);
        if (!data)
            return 0;
    }
    if (dirty) {
        Byte* flag = ROMlib_carbon_guest_memory(target + 0x50, 1, 1);
        if (!flag)
            return 0;
        sort_dispatch_cache(data, entries);
        *flag = 0;
    }

    uint32_t lower = 0, upper = entries;
    while (lower < upper) {
        const uint32_t index = lower + (upper - lower) / 2;
        const Byte* entry = data + index * dispatch_cache_entry_size;
        const uint32_t entry_class = load_word(entry, 0), entry_kind = load_word(entry, 4);
        if (entry_class == event_class && entry_kind == kind) {
            *handlers = load_word(entry, 8);
            if (*handlers && !cfp_native_frame(carbon_vector_GetHandleSize, handlers, 1, &size))
                return 0;
            *count = *handlers ? size / 8 : 0;
            break;
        }
        if (entry_class < event_class || (entry_class == event_class && entry_kind < kind))
            lower = index + 1;
        else
            upper = index;
    }
    return 1;
}

static int dispose_dispatch_target(const ROMlib_carbon_reference* ref, uint32_t target)
{
    const Byte* record = ROMlib_carbon_guest_memory(target, 0x51, 0);
    if (!record)
        return 0;
    const uint32_t anchor = target + 0x28;
    uint32_t handler = load_word(record, 0x38);
    while (handler != anchor) {
        const Byte* entry = ROMlib_carbon_guest_memory(handler, 0x24, 0);
        if (!entry)
            return 0;
        const uint32_t next = load_word(entry, 0x10), previous = load_word(entry, 0x14);
        const uint32_t types = load_word(entry, 0x20), label = load_word(entry, 0x18);
        if (!cfp_write(previous + 0x10, next) || !cfp_write(next + 0x14, previous) ||
            (types && !event_pool_free(ref, types)) ||
            (label && !cfp_call("CFRelease", &label, 1, NULL)) ||
            !event_pool_free(ref, handler))
            return 0;
        handler = next;
    }

    const uint32_t table = load_word(record, 0x4c);
    uint32_t size;
    if (!cfp_native_frame(carbon_vector_GetHandleSize, &table, 1, &size))
        return 0;
    const uint16_t count = size / dispatch_cache_entry_size;
    for (uint32_t index = 0; index < count; ++index) {
        uint32_t entries, list;
        if (!cfp_get(table, &entries) ||
            !cfp_get(entries + index * dispatch_cache_entry_size + dispatch_cache_key_size, &list) ||
            !cfp_native_frame(carbon_vector_DisposeHandle, &list, 1, NULL))
            return 0;
    }
    if (!cfp_native_frame(carbon_vector_DisposeHandle, &table, 1, NULL))
        return 0;
    const uint32_t label = load_word(record, 0x1c);
    return (!label || cfp_call("CFRelease", &label, 1, NULL)) &&
           event_pool_free(ref, target);
}

static int release_dispatch_target(const ROMlib_carbon_reference* ref, uint32_t target)
{
    uint32_t owners;
    if (!cfp_get(target + 4, &owners) || !cfp_write(target + 4, owners - 1))
        return 0;
    return owners != 1 || dispose_dispatch_target(ref, target);
}

static int dispatch_target_handlers(const ROMlib_carbon_reference* ref, uint32_t target, uint32_t event,
                                    Byte* context, uint32_t* status)
{
    const Byte* record = ROMlib_carbon_guest_memory(target, 0x21, 0);
    if (!record)
        return 0;
    uint32_t tracing = 0;
    if (record[0x20] && !cfp_private(ref, 0x40cd0, &event, 1, &tracing))
        return 0;
    const uint32_t initial_retain_count = load_word(record, 4);
    const uint32_t trace_start[] = {target, event};
    if (tracing && !cfp_private(ref, 0x46540, trace_start, NELEM(trace_start), NULL))
        return 0;

    uint32_t event_class, kind, handlers, count;
    if (!event_read_ref(ref, event, event_class_field, &event_class) ||
        !event_read_ref(ref, event, event_kind_field, &kind) ||
        !dispatch_handler_list(ref, target, event_class, kind, &handlers, &count))
        return 0;

    const uint32_t resume_after = load_word(context, 4);
    int ready = !resume_after;
    *status = (uint32_t)-9874;
    for (uint32_t index = 0; index < count; ++index) {
        uint32_t entries, handler;
        if (!cfp_get(handlers, &entries) || !cfp_get(entries + index * 8, &handler))
            return 0;
        if (!ready) {
            ready = handler == resume_after;
            continue;
        }

        const Byte* entry = ROMlib_carbon_guest_memory(handler, 12, 0);
        if (!entry)
            return 0;
        store_word(context, 0, target);
        store_word(context, 4, handler);
        const uint32_t arguments[] = {load_word(entry, 4), 0xff0, US_TO_SYN68K(context), event,
                                      load_word(entry, 8)};
        int ok = cfp_private(ref, 0xb5670, arguments, NELEM(arguments), status);
        if (ok && tracing) {
            const uint32_t trace_handler[] = {handler, *status};
            ok = cfp_private(ref, 0x465fc, trace_handler, NELEM(trace_handler), NULL);
        }
        store_word(context, 0, 0);
        store_word(context, 4, 0);
        if (!ok)
            return 0;
        if (context[8] || (!(load_word(context, 12) & 2) && (int32_t)*status != -9874) ||
            load_word(record, 4) < initial_retain_count)
            break;
    }

    if ((int32_t)*status == -9874) {
        const uint32_t fallback = load_word(record, 0x14);
        const uint32_t arguments[] = {fallback, 0xff0, 0, event, load_word(record, 0x18)};
        if (fallback && !cfp_private(ref, 0xb5670, arguments, NELEM(arguments), status))
            return 0;
    }
    if ((int32_t)*status == -9880)
        *status = (uint32_t)-9874;
    const uint32_t trace_end[] = {target, *status};
    return !tracing || cfp_private(ref, 0x466e8, trace_end, NELEM(trace_end), NULL);
}

/* Resolve the next target with CarbonLib's 'etrg' query first, then
   use the target's parent hook when nobody handles that query. */
static int dispatch_target_chain(const ROMlib_carbon_reference* ref, uint32_t event, uint32_t target,
                                 Byte* context, uint32_t* result);

static int dispatch_next_target(const ROMlib_carbon_reference* ref, uint32_t target, uint32_t* next)
{
    const uint32_t routing = TICK("etrg");
    uint32_t handlers, accepts_query;
    if (!dispatch_handler_list(ref, target, routing, 1, &handlers, &accepts_query))
        return 0;

    *next = target;
    uint32_t status = (uint32_t)-9874;
    if (accepts_query) {
        _Alignas(8) uint32_t query_event = 0, destination = CL(target);
        ROMlib_carbon_ppc_frame creation = {.words = {0, routing, 1, 0, 0, 0, US_TO_SYN68K(&query_event)}};
        if (!read_event_clock(ref, creation.floating) || !create_event(ref, &creation))
            return 0;
        status = creation.words[0];
        if (!status) {
            _Alignas(16) Byte query_context[16] = {0};
            store_word(query_context, 12, 1);
            const uint32_t query = CL(query_event);
            int ok = dispatch_target_chain(ref, query, target, query_context, &status);
            if (ok && !status) {
                ROMlib_carbon_ppc_frame result = {.words = {query, routing, routing, 0, sizeof destination, 0,
                                                            US_TO_SYN68K(&destination)}};
                ok = event_record_access(ref, event_get_parameter, 0, &result);
                status = result.words[0];
                if (!status)
                    *next = CL(destination);
            }
            if (!event_release_ref(ref, query) || !ok)
                return 0;
        }
    }
    if ((int32_t)status == -9874) {
        uint32_t hook, object;
        if (!cfp_get(target + 8, &hook) || !cfp_get(target, &object))
            return 0;
        *next = 0;
        if (hook) {
            void* procedure = ROMlib_carbon_guest_memory(hook, 8, 0);
            const uint32_t arguments[] = {target, object};
            if (!procedure || !ROMlib_carbon_invoke_callback(procedure, arguments, NELEM(arguments), next))
                return 0;
        }
    }
    return 1;
}

static int dispatch_target_chain(const ROMlib_carbon_reference* ref, uint32_t event, uint32_t target,
                                 Byte* context, uint32_t* result)
{
    *result = (uint32_t)-9874;
    if (!event || !target)
        return 1;
    if (!notify_event_monitors(ref, 0x20, event))
        return 0;

    while (target) {
        Byte* record = ROMlib_carbon_guest_memory(target, 8, 1);
        if (!record)
            return 0;
        store_word(record, 4, load_word(record, 4) + 1);
        uint32_t next = 0;
        int ok = (load_word(context, 12) & 1) || dispatch_next_target(ref, target, &next);
        const uint32_t current = load_word(context, 0);
        if (ok && (!current || current == target)) {
            ok = dispatch_target_handlers(ref, target, event, context, result);
            store_word(context, 0, 0);
            store_word(context, 4, 0);
            const int32_t status = *result;
            if ((!(load_word(context, 12) & 2) && status != -9874) || context[8])
                next = 0;
        }
        if (!release_dispatch_target(ref, target) || !ok)
            return 0;
        target = next;
    }
    return 1;
}

static int dispatch_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int next)
{
    _Alignas(16) Byte context[16] = {0};
    uint32_t event = call->words[0], target = call->words[1];
    if (next) {
        Byte* incoming = ROMlib_carbon_guest_memory(call->words[0], sizeof context, 1);
        if (!incoming || !call->words[0])
            return result_word(call, paramErr);
        memcpy(context, incoming, sizeof context);
        incoming[8] = 1;
        context[8] = 0;
        event = call->words[1];
        target = load_word(context, 0);
    }
    uint32_t status;
    return dispatch_target_chain(ref, event, target, context, &status) && result_word(call, status);
}

static int handler_registry(const ROMlib_carbon_reference* ref, uint32_t* registry)
{
    uint32_t slot;
    if (!toc_pointer(ref, -0xd40, &slot) || !cfp_get(slot, registry))
        return 0;
    if (*registry)
        return 1;
    uint32_t creation[] = {0, 0, 0, 0};
    return event_allocator(ref, &creation[0]) &&
           cfp_call("CFDictionaryCreateMutable", creation, 4, registry) && cfp_write(slot, *registry);
}

static int remove_handler(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t handler = call->words[0];
    if (!handler)
        return result_word(call, paramErr);
    uint32_t lookup[] = {0, handler}, found = 0;
    if (!handler_registry(ref, &lookup[0]) || (lookup[0] && !cfp_call("CFDictionaryGetValue", lookup, 2, &found)))
        return 0;
    if (!found)
        return result_word(call, paramErr);
    const Byte* record = ROMlib_carbon_guest_memory(handler, 0x24, 0);
    if (!record)
        return 0;
    const uint32_t types = load_word(record, 0x20), next = load_word(record, 0x10), previous = load_word(record, 0x14);
    if (types) {
        const uint32_t args[] = {load_word(record, 0), handler, load_word(record, 0x1c), types};
        if (!cfp_private(ref, 0x47040, args, 4, NULL))
            return 0;
    }
    return cfp_write(previous + 0x10, next) && cfp_write(next + 0x14, previous) &&
           cfp_call("CFDictionaryRemoveValue", lookup, 2, NULL) &&
           (!types || event_pool_free(ref, types)) && event_pool_free(ref, handler) &&
           result_word(call, noErr);
}

static int edit_handler_types(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int add)
{
    const uint32_t handler = call->words[0], count = call->words[1], types = call->words[2];
    if (!handler || !count || count > INT32_MAX / 8 || !types)
        return result_word(call, paramErr);
    Byte* record = ROMlib_carbon_guest_memory(handler, 0x24, !add);
    const Byte* specs = ROMlib_carbon_guest_memory(types, count * 8, 0);
    if (!record || !specs)
        return 0;
    uint32_t status = 0;
    const uint32_t args[] = {load_word(record, 0), handler, count, types};
    if (add) {
        const uint32_t grow[] = {handler, count, types};
        if (!cfp_private(ref, 0x46e58, grow, 3, &status))
            return 0;
        if (!status && !cfp_private(ref, 0x45ef4, args, 4, &status))
            return 0;
        return result_word(call, status);
    }
    uint32_t length = load_word(record, 0x1c);
    if (length > INT32_MAX / 8 || !cfp_private(ref, 0x47040, args, 4, NULL))
        return 0;
    if (length) {
        Byte* active = ROMlib_carbon_guest_memory(load_word(record, 0x20), length * 8, 1);
        if (!active)
            return 0;
        for (uint32_t i = 0; i < count && length; ++i) {
            for (uint32_t j = 0; j < length; ++j) {
                if (!memcmp(specs + i * 8, active + j * 8, 8)) {
                    --length;
                    memmove(active + j * 8, active + (j + 1) * 8, (length - j) * 8);
                    break;
                }
            }
        }
        store_word(record, 0x1c, length);
    }
    return result_word(call, noErr);
}

static double frame_time(const ROMlib_carbon_ppc_frame* call, unsigned index)
{
    double value;
    memcpy(&value, &call->floating[index], sizeof value);
    return value;
}

static double timer_time(const Byte* timer, size_t offset);

static int clock_seconds(const ROMlib_carbon_reference* ref, double* now)
{
    uint64_t bits;
    if (!read_event_clock(ref, &bits))
        return 0;
    memcpy(now, &bits, sizeof *now);
    return 1;
}

static int next_timer_deadline(const ROMlib_carbon_reference* ref, const Byte* loop, double* deadline,
                               double* now, int* found)
{
    float never;
    if (!toc_float(ref, -0x2540, 0, &never))
        return 0;
    const uint32_t lock = load_word(loop, 0x1c);
    if (!enter_region(ref, lock))
        return 0;
    *deadline = never;
    *found = 0;
    int ok = clock_seconds(ref, now);
    for (uint32_t address = load_word(loop, 0x10); ok && address;) {
        const Byte* timer = ROMlib_carbon_guest_memory(address, 0x1c, 0);
        if (!timer) {
            ok = 0;
            break;
        }
        const double next = timer_time(timer, 0x14);
        if (next < *deadline) {
            *deadline = next;
            *found = 1;
        }
        address = load_word(timer, 0x10);
    }
    return leave_region(ref, lock) && ok;
}

static int wait_classic_event(const ROMlib_carbon_reference* ref, const ROMlib_carbon_ppc_frame* wait,
                              uint32_t loop, double delay, uint32_t* reason)
{
    Byte* record = ROMlib_carbon_guest_memory(loop, 0x26, 1);
    if (!record)
        return 0;
    _Alignas(8) Byte quit = 0;
    ROMlib_carbon_ppc_frame sleep = *wait;
    sleep.words[0] = loop;
    sleep.words[2] = wait->words[3];
    sleep.words[3] = US_TO_SYN68K(&quit);
    memcpy(&sleep.floating[0], &delay, sizeof delay);
    if (!cfx_private_frame(ref, 0x42a70, &sleep))
        return 0;

    if (sleep.words[0] || record[0x25])
        *reason = 2;
    else if (record[0x24])
        *reason = 1;
    else
        *reason = quit ? 3 : 4;
    record[0x24] = 0;
    record[0x25] = 0;
    return 1;
}

static int wait_event_loop(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* wait)
{
    const double timeout = frame_time(wait, 0);
    uint32_t opaque_loop, loop;
    if (!current_loop_ref(ref, &opaque_loop) || !masked_ref(ref, -0xdc8, opaque_loop, &loop))
        return 0;
    const Byte* record = loop ? ROMlib_carbon_guest_memory(loop, 0x26, 0) : NULL;
    if (!record || record[0x18] || !isfinite(timeout))
        return cfx_private_frame(ref, 0x41434, wait);

    float forever, zero, never, ticks_per_second;
    uint32_t constants;
    uint64_t step_bits;
    double now;
    if (!toc_pointer(ref, -0x19c, &constants) || !toc_float(ref, -0x19c, 0, &forever) ||
        !toc_float(ref, -0x19c, 0x20, &zero) || !toc_float(ref, -0x19c, 0x24, &ticks_per_second) ||
        !read_double_bits(constants + 0x30, &step_bits) || !toc_float(ref, -0x2540, 0, &never) ||
        !clock_seconds(ref, &now))
        return 0;
    double seconds_per_tick;
    memcpy(&seconds_per_tick, &step_bits, sizeof seconds_per_tick);
    const double deadline = timeout == forever ? never : now + timeout;
    for (;;) {
        double timer_deadline;
        int timer_found;
        if (!next_timer_deadline(ref, record, &timer_deadline, &now, &timer_found))
            return 0;
        const int timer_due_first = timer_found && timer_deadline < deadline;
        const double wake = timer_due_first ? trunc(ticks_per_second * timer_deadline) * seconds_per_tick : deadline;
        double delay = timeout == forever && !timer_due_first ? forever : wake - now;
        if (delay < zero && !(timeout == forever && !timer_due_first))
            delay = zero;

        uint32_t reason;
        if (!wait_classic_event(ref, wait, loop, delay, &reason) || !clock_seconds(ref, &now))
            return 0;
        if (reason == 3)
            return result_word(wait, -9876);
        if (reason == 2 && (wait->words[3] & 1))
            return result_word(wait, noErr);
        const int timed_out = reason == 4 && now >= deadline;
        const int service = reason == 1 || (reason == 4 && timer_due_first && now >= wake);
        if ((!timed_out || service) && !fire_event_loop_timers(ref, opaque_loop))
            return 0;
        if (timed_out)
            return result_word(wait, event_loop_timed_out);
    }
}

static int wait_for_events(const ROMlib_carbon_reference* ref, const ROMlib_carbon_ppc_frame* caller, double timeout,
                           uint32_t* status)
{
    ROMlib_carbon_ppc_frame wait = *caller;
    wait.words[2] = 0;
    wait.words[3] = 1;
    memcpy(&wait.floating[0], &timeout, sizeof timeout);
    if (!wait_event_loop(ref, &wait))
        return 0;
    *status = wait.words[0];
    return 1;
}

static int run_current_event_loop(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const double timeout = frame_time(call, 0);
    if (!isfinite(timeout) || timeout < 0.0) {
        call->words[2] = 0;
        call->words[3] = 0;
        return wait_event_loop(ref, call);
    }

    uint64_t bits;
    double now;
    if (!read_event_clock(ref, &bits))
        return 0;
    memcpy(&now, &bits, sizeof now);
    const double deadline = now + timeout;
    /* Wakeups for queued events can keep the legacy loop from reaching its
       timeout branch. Recheck the deadline after each wakeup. */
    do {
        uint32_t status;
        if (!wait_for_events(ref, call, deadline - now, &status))
            return 0;
        if (status)
            return result_word(call, status);
        if (!read_event_clock(ref, &bits))
            return 0;
        memcpy(&now, &bits, sizeof now);
    } while (now < deadline);
    return result_word(call, event_loop_timed_out);
}

static int take_next_event(const ROMlib_carbon_reference* ref, uint32_t count, uint32_t filters, uint8_t remove,
                           uint32_t* event)
{
    uint32_t opaque, queue;
    if (!event_queue_ref(ref, 1, &opaque) || !masked_ref(ref, -0xd74, opaque, &queue) || !queue ||
        !select_queued_events(ref, queue, count, filters, remove ? queue_take : queue_peek, event))
        return 0;
    if (!*event || !remove)
        return 1;
    Byte* logging;
    if (!notify_event_monitors(ref, 0x10, *event) || !get_flag(ref, -0xd60, &logging))
        return 0;
    if (!*logging)
        return 1;
    uint32_t message;
    if (!toc_pointer(ref, -0x190, &message))
        return 0;
    const uint32_t log_args[] = {message + 0x65, *event, 1};
    return cfp_private(ref, 0x40d90, log_args, 3, NULL);
}

static int receive_next_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int retain_peeked)
{
    const uint32_t count = call->words[0], filters = call->words[1], output = call->words[5];
    const uint8_t remove = call->words[4];
    if (remove > 1 || (remove && !output))
        return result_word(call, paramErr);
    if (output && !ROMlib_carbon_guest_memory(output, 4, 1))
        return 0;

    uint32_t status, event;
    if (!wait_for_events(ref, call, 0.0, &status) || !take_next_event(ref, count, filters, remove, &event))
        return 0;
    if (!event) {
        const double timeout = frame_time(call, 0);
        double remaining = timeout, deadline = 0;
        if (timeout != -1.0) {
            uint64_t bits;
            double start;
            if (!read_event_clock(ref, &bits))
                return 0;
            memcpy(&start, &bits, sizeof start);
            deadline = start + timeout;
        }
        while (!event) {
            /* Unmatched events can wake the loop before the deadline.
               Never send an expired timeout back to the wait worker. */
            if (timeout != -1.0 && remaining <= 0) {
                status = event_loop_timed_out;
                break;
            }
            if (!wait_for_events(ref, call, remaining, &status) ||
                !take_next_event(ref, count, filters, remove, &event))
                return 0;
            if (event || status)
                break;
            if (timeout != -1.0) {
                uint64_t bits;
                double now;
                if (!read_event_clock(ref, &bits))
                    return 0;
                memcpy(&now, &bits, sizeof now);
                remaining = deadline - now;
            }
        }
    }
    if (output && !cfp_write(output, event))
        return 0;
    if (event && (!output || (!remove && !retain_peeked)) && !event_release_ref(ref, event))
        return 0;
    return result_word(call, event ? noErr : status);
}

enum {
    tracking_down = 1,
    tracking_up = 2,
    tracking_exited = 3,
    tracking_entered = 4,
    tracking_dragged = 5,
    tracking_modifiers = 6,
    tracking_cancelled = 7,
    tracking_timeout = 8,
    tracking_key_class = 0x6b657962,
    tracking_location_param = 0x6d6c6f63,
    tracking_location_type = 0x51447074,
    tracking_modifiers_param = 0x6b6d6f64,
    tracking_modifiers_type = 0x6d61676e
};

static int tracking_set_port(const ROMlib_carbon_reference* ref, uint32_t port, uint32_t* previous)
{
    *previous = 0;
    if (!port || port == UINT32_MAX)
        return 1;
    _Alignas(8) uint32_t saved;
    const uint32_t output = US_TO_SYN68K(&saved);
    if (!cfp_get_port(ref, output) || !cfp_set_port(ref, port))
        return 0;
    *previous = CL(saved);
    return 1;
}

static int tracking_finish(const ROMlib_carbon_reference* ref, uint32_t port, uint32_t previous,
                           ROMlib_carbon_ppc_frame* call, int ok, uint32_t status)
{
    if (port && port != UINT32_MAX && !cfp_set_port(ref, previous))
        return 0;
    return ok && result_word(call, status);
}

static int tracking_receive(const ROMlib_carbon_reference* ref, const ROMlib_carbon_ppc_frame* caller, uint32_t count,
                            uint32_t filters, int remove, double timeout, uint32_t* event, uint32_t* status)
{
    _Alignas(8) uint32_t received = 0;
    ROMlib_carbon_ppc_frame call = *caller;
    call.words[0] = count;
    call.words[1] = filters;
    call.words[4] = remove;
    call.words[5] = US_TO_SYN68K(&received);
    memcpy(&call.floating[0], &timeout, sizeof timeout);
    if (!receive_next_event(ref, &call, 1))
        return 0;
    *event = CL(received);
    *status = call.words[0];
    return 1;
}

static int tracking_parameter(const ROMlib_carbon_reference* ref, uint32_t event, int location, uint32_t out)
{
    if (!out)
        return 1;
    const uint32_t args[] = {event,
                             location ? tracking_location_param : tracking_modifiers_param,
                             location ? tracking_location_type : tracking_modifiers_type,
                             0,
                             4,
                             0,
                             out};
    return cfp_private(ref, 0xb3240, args, NELEM(args), NULL);
}

static int tracking_mouse_point(const ROMlib_carbon_reference* ref, uint32_t port, uint32_t out)
{
    return !out || cfp_private(ref, port == UINT32_MAX ? 0xb1050 : 0xb6468, &out, 1, NULL);
}

static int tracking_remove_event(const ROMlib_carbon_reference* ref, uint32_t event)
{
    uint32_t args[] = {0, event};
    return event_queue_ref(ref, 1, &args[0]) && event_remove_ref(ref, args) &&
           notify_event_monitors(ref, 0x10, event);
}

static int track_location_events(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, uint32_t port,
                                 uint32_t options, double timeout, double default_timeout, uint32_t point,
                                 uint32_t modifiers, uint16_t* outcome, uint32_t* status)
{
    uint32_t queue, obsolete, filters;
    if (!event_queue_ref(ref, 1, &queue) || !toc_pointer(ref, -0xd38, &obsolete) ||
        !toc_pointer(ref, -0xd34, &filters))
        return 0;
    const uint32_t flush[] = {queue, 2, obsolete};
    if (!cfp_private(ref, 0xb3270, flush, NELEM(flush), NULL))
        return 0;

    while (!*outcome) {
        uint32_t event;
        if (!tracking_receive(ref, call, 7, filters, 0, timeout, &event, status))
            return 0;
        if (*status == (uint32_t)event_loop_timed_out && timeout != default_timeout) {
            uint32_t current;
            *status = noErr;
            *outcome = CW(tracking_timeout);
            return tracking_mouse_point(ref, port, point) &&
                   (!modifiers || (cfp_private(ref, 0xb1098, NULL, 0, &current) && cfp_write(modifiers, current)));
        }
        if (*status)
            return 1;

        uint32_t event_class, kind;
        int ok = event_read_ref(ref, event, event_class_field, &event_class) && event_read_ref(ref, event, event_kind_field, &kind);
        if (ok && event_class == tracking_key_class) {
            uint32_t cancelled = 0;
            ok = (kind == 4 || cfp_private(ref, 0xb32a0, &event, 1, &cancelled)) && tracking_remove_event(ref, event);
            if (kind == 4 || cancelled) {
                *outcome = CW(kind == 4 ? tracking_modifiers : tracking_cancelled);
                ok = ok && tracking_mouse_point(ref, port, point) && tracking_parameter(ref, event, 0, modifiers);
            }
        }
        else if (ok) {
            ok = ((options & 1 && kind == 2) || tracking_remove_event(ref, event)) &&
                 tracking_parameter(ref, event, 1, point) && tracking_parameter(ref, event, 0, modifiers) &&
                 (port == UINT32_MAX || cfp_native_frame(carbon_vector_GlobalToLocal, &point, 1, NULL));
            if (kind == 1 || kind == 2)
                *outcome = CW(kind);
            else if (kind == 5 || kind == 6)
                *outcome = CW(kind == 5 ? tracking_up : tracking_dragged);
        }
        if (!event_release_ref(ref, event) || !ok)
            return 0;
    }
    return 1;
}

static int track_mouse_location(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int with_options)
{
    const uint32_t port = call->words[0], point = call->words[with_options ? 4 : 1];
    const uint32_t modifiers = with_options ? call->words[5] : 0, output = call->words[with_options ? 6 : 2];
    uint16_t* outcome = output ? ROMlib_carbon_try_guest_memory(output, sizeof *outcome, 1) : NULL;
    if (!point || !ROMlib_carbon_try_guest_memory(point, sizeof(Point), 1) || !outcome ||
        (modifiers && !ROMlib_carbon_try_guest_memory(modifiers, sizeof(uint32_t), 1)))
        return result_word(call, paramErr);

    float default_timeout;
    uint32_t previous, status = noErr;
    if (!toc_float(ref, -0x184, 0x30, &default_timeout) || !tracking_set_port(ref, port, &previous))
        return 0;
    const double timeout = with_options ? frame_time(call, 0) : default_timeout;
    *outcome = 0;
    const int ok = track_location_events(ref, call, port, with_options ? call->words[1] : 0, timeout, default_timeout,
                                         point, modifiers, outcome, &status);
    return tracking_finish(ref, port, previous, call, ok, status);
}

static int tracking_region_point(const ROMlib_carbon_reference* ref, uint32_t port, uint32_t region, uint32_t point,
                                 Byte* was_inside, uint16_t* outcome)
{
    uint32_t argument[2], inside;
    argument[1] = region;
    if ((port != UINT32_MAX && !cfp_native_frame(carbon_vector_GlobalToLocal, &point, 1, NULL)) || !cfp_get(point, &argument[0]) ||
        !cfp_native_frame(carbon_vector_PtInRgn, argument, NELEM(argument), &inside))
        return 0;
    if (inside != *was_inside) {
        *was_inside = inside != 0;
        *outcome = CW(inside ? tracking_entered : tracking_exited);
    }
    return 1;
}

static int track_mouse_region(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t port = call->words[0], region = call->words[1], state = call->words[2], output = call->words[3];
    Byte* was_inside = state ? ROMlib_carbon_try_guest_memory(state, 1, 1) : NULL;
    uint16_t* outcome = output ? ROMlib_carbon_try_guest_memory(output, sizeof *outcome, 1) : NULL;
    if (!region || !was_inside || !outcome)
        return result_word(call, paramErr);
    uint32_t empty;
    if (!cfp_native_frame(carbon_vector_EmptyRgn, &region, 1, &empty))
        return 0;
    if (empty)
        return result_word(call, paramErr);

    float timeout;
    uint32_t filters, previous, status = noErr;
    if (!toc_float(ref, -0x184, 0x30, &timeout) || !toc_pointer(ref, -0xd30, &filters) ||
        !tracking_set_port(ref, port, &previous))
        return 0;
    *outcome = 0;
    _Alignas(8) Point location;
    const uint32_t point = US_TO_SYN68K(&location);
    int ok = tracking_mouse_point(ref, UINT32_MAX, point) &&
             tracking_region_point(ref, port, region, point, was_inside, outcome);
    while (ok && !*outcome) {
        uint32_t event, kind;
        ok = tracking_receive(ref, call, 3, filters, 1, timeout, &event, &status);
        if (!ok || status)
            break;
        ok = event_read_ref(ref, event, event_kind_field, &kind);
        if (ok && (kind == 1 || kind == 2))
            *outcome = CW(kind);
        else if (ok && kind == 6)
            ok = tracking_parameter(ref, event, 1, point) &&
                 tracking_region_point(ref, port, region, point, was_inside, outcome);
        ok = event_release_ref(ref, event) && ok;
    }
    return tracking_finish(ref, port, previous, call, ok, status);
}

static int quit_event_loop(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t status;
    return notify_event_loop(ref, call->words[0], 3, &status) && result_word(call, status);
}

static void store_time(Byte* record, unsigned offset, double value)
{
    uint64_t bits;
    memcpy(&bits, &value, sizeof bits);
    store_double_bits(record, offset, bits);
}

static double timer_time(const Byte* timer, size_t offset)
{
    const uint64_t bits = load_double_bits(timer, offset);
    double time;
    memcpy(&time, &bits, sizeof time);
    return time;
}

static void advance_event_loop_timer(Byte* timer, double now, float once, float never)
{
    const double interval = timer_time(timer, 0x1c);
    double deadline = timer_time(timer, 0x14);
    if (interval == once || deadline + interval >= never) {
        store_time(timer, 0x14, never);
        return;
    }
    if (deadline > now)
        return;
    if (interval <= 0 || deadline + interval <= deadline) {
        store_time(timer, 0x14, never);
        return;
    }
    /* Skip missed repeat intervals without issuing additional callbacks. */
    const double elapsed = floor((now - deadline) / interval);
    deadline += interval * (elapsed + 1);
    store_time(timer, 0x14, deadline > now && deadline < never ? deadline : never);
}

static int fire_event_loop_timers(const ROMlib_carbon_reference* ref, uint32_t opaque_loop)
{
    uint32_t depth, loop;
    if (!global_word(ref, -0xeac, &depth) || !masked_ref(ref, -0xdc8, opaque_loop, &loop))
        return 0;
    if (depth || !loop)
        return 1;

    Byte* record = ROMlib_carbon_guest_memory(loop, 0x20, 1);
    float once, never;
    if (!record || !toc_float(ref, -0x19c, 0x20, &once) || !toc_float(ref, -0x2540, 0, &never))
        return 0;
    const uint32_t lock = load_word(record, 0x1c);
    if (!enter_region(ref, lock))
        return 0;
    uint64_t time_bits;
    int ok = read_event_clock(ref, &time_bits);
    double now;
    if (ok)
        memcpy(&now, &time_bits, sizeof now);
    uint32_t address = load_word(record, 0x10);
    while (ok && address) {
        Byte* timer = ROMlib_carbon_guest_memory(address, 0x31, 1);
        if (!timer) {
            ok = 0;
            break;
        }
        store_word(record, 0x14, load_word(timer, 0x10));
        if (!timer[0x30] && now >= timer_time(timer, 0x14)) {
            uint32_t opaque_timer;
            if (!masked_ref(ref, -0xdc4, address, &opaque_timer) ||
                !cfp_private(ref, 0x4bfd8, &address, 1, NULL)) {
                ok = 0;
                break;
            }
            timer[0x30] = 1;
            const uint32_t callback[] = {load_word(timer, 0x24), 0x3c0, opaque_timer, load_word(timer, 0x28)};
            const int unlocked = leave_region(ref, lock);
            const int invoked = unlocked && cfp_private(ref, 0xb5670, callback, NELEM(callback), NULL);
            if (unlocked && !enter_region(ref, lock)) {
                timer[0x30] = 0;
                cfp_private(ref, 0x4bfe8, &address, 1, NULL);
                return 0;
            }
            timer[0x30] = 0;
            if (invoked)
                advance_event_loop_timer(timer, now, once, never);
            const int released = cfp_private(ref, 0x4bfe8, &address, 1, NULL);
            ok = invoked && released;
        }
        /* Removing a timer during its callback can update this link. */
        address = load_word(record, 0x14);
    }
    return leave_region(ref, lock) && ok;
}

static int timer_fire_time(const ROMlib_carbon_reference* ref, double delay, int installing, double* result)
{
    float sentinel;
    if (!toc_float(ref, -0x19c, installing ? 0x20 : 0, &sentinel))
        return 0;
    if (!installing && delay == sentinel) {
        if (!toc_float(ref, -0x2540, 0, &sentinel))
            return 0;
        *result = sentinel;
        return 1;
    }
    uint64_t bits;
    if (!read_event_clock(ref, &bits))
        return 0;
    memcpy(result, &bits, sizeof bits);
    if (!installing || delay != sentinel)
        *result += delay;
    return 1;
}

static int install_timer(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t opaque_loop = call->words[0], output = call->words[7];
    uint32_t loop;
    if (!masked_ref(ref, -0xdc8, opaque_loop, &loop))
        return 0;
    if (!loop)
        return result_word(call, paramErr);
    if (output && !ROMlib_carbon_guest_memory(output, 4, 1))
        return 0;
    Byte* record = ROMlib_carbon_guest_memory(loop, 0x20, 1);
    double fire;
    uint32_t timer;
    if (!record || !timer_fire_time(ref, frame_time(call, 0), 1, &fire) ||
        !new_event_manager_object(ref, -0xdb8, &timer))
        return 0;
    if (!timer)
        return result_word(call, memFullErr);
    Byte* entry = ROMlib_carbon_guest_memory(timer, 0x30, 1);
    const uint32_t lock = load_word(record, 0x1c);
    if (!entry || !enter_region(ref, lock)) {
        cfp_private(ref, 0x4bfe8, &timer, 1, NULL);
        return 0;
    }
    store_time(entry, 0x14, fire);
    store_double_bits(entry, 0x1c, call->floating[1]);
    store_word(entry, 0x24, call->words[5]);
    store_word(entry, 0x28, call->words[6]);
    store_word(entry, 0x2c, loop);
    store_word(entry, 0x10, load_word(record, 0x10));
    store_word(record, 0x10, timer);
    uint32_t notification_status;
    return leave_region(ref, lock) && notify_event_loop(ref, opaque_loop, 1, &notification_status) &&
           (!output || (masked_ref(ref, -0xdc4, timer, &timer) && cfp_write(output, timer))) &&
           result_word(call, noErr);
}

static int remove_timer(const ROMlib_carbon_reference* ref, uint32_t timer, uint32_t loop,
                        ROMlib_carbon_ppc_frame* call)
{
    Byte* record = ROMlib_carbon_guest_memory(loop, 0x20, 1);
    if (!record || !loop)
        return result_word(call, paramErr);
    const uint32_t lock = load_word(record, 0x1c);
    if (!enter_region(ref, lock))
        return 0;
    uint32_t link = loop + 0x10, next;
    int ok = cfp_get(link, &next);
    unsigned links = 0;
    while (ok && next && next != timer) {
        if (++links == UINT16_MAX) {
            ok = ROMlib_carbon_report_failure("Carbon timer list has too many links");
            break;
        }
        link = next + 0x10;
        ok = cfp_get(link, &next);
    }
    if (ok && next == timer) {
        ok = cfp_get(timer + 0x10, &next) && cfp_write(link, next);
        if (ok && load_word(record, 0x14) == timer)
            store_word(record, 0x14, next);
        if (ok)
            ok = cfp_private(ref, 0x4bfe8, &timer, 1, NULL);
    }
    return leave_region(ref, lock) && ok && result_word(call, noErr);
}

static int timer_operation(const ROMlib_carbon_reference* ref, enum carbon_event_operation operation,
                           ROMlib_carbon_ppc_frame* call)
{
    uint32_t timer;
    if (!masked_ref(ref, -0xdc4, call->words[0], &timer))
        return 0;
    if (!timer)
        return result_word(call, paramErr);
    Byte* entry = ROMlib_carbon_guest_memory(timer, 0x30, operation == event_reschedule_timer);
    if (!entry)
        return 0;
    const uint32_t loop = load_word(entry, 0x2c);
    if (operation == event_remove_timer)
        return remove_timer(ref, timer, loop, call);
    double fire;
    uint32_t opaque_loop;
    if (!timer_fire_time(ref, frame_time(call, 0), 0, &fire) || !masked_ref(ref, -0xdc8, loop, &opaque_loop))
        return 0;
    store_time(entry, 0x14, fire);
    uint32_t notification_status;
    return notify_event_loop(ref, opaque_loop, 1, &notification_status) && result_word(call, noErr);
}

static int copy_toc_record(const ROMlib_carbon_reference* ref, int slot, void* output, uint32_t length)
{
    uint32_t address;
    if (!toc_pointer(ref, slot, &address))
        return 0;
    return cfp_move(US_TO_SYN68K(output), address, length);
}

static int service_current_loop_timers(const ROMlib_carbon_reference* ref, uint32_t* head)
{
    uint32_t loop, opaque;
    return current_manager_object(ref, 1, &loop) && cfp_get(loop + 0x10, head) &&
           (!*head || (masked_ref(ref, -0xdc8, loop, &opaque) && fire_event_loop_timers(ref, opaque)));
}

static int run_application_event_loop(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    _Alignas(16) Byte quit = 0;
    _Alignas(64) Byte filters[5 * 8];
    _Alignas(16) uint32_t handler = 0;
    uint32_t target, procedure, depth_address;
    float timeout;
    if (!copy_toc_record(ref, -0xe5c, filters, sizeof filters) || !toc_pointer(ref, -0xe60, &procedure) ||
        !toc_pointer(ref, -0xe4c, &depth_address) || !toc_float(ref, -0x1a4, 12, &timeout) ||
        !application_target_ref(ref, &target))
        return 0;
    Byte* depth = ROMlib_carbon_guest_memory(depth_address, sizeof(uint32_t), 1);
    if (!depth)
        return 0;
    const uint32_t install[] = {
        target, procedure, 5, US_TO_SYN68K(filters), US_TO_SYN68K(&quit), US_TO_SYN68K(&handler)};
    if (!cfp_private(ref, 0x4648c, install, NELEM(install), NULL))
        return 0;
    const uint32_t installed = CL(handler);
    if (!installed)
        return 1;

    const int prepared = cfp_private(ref, 0x495fc, NULL, 0, NULL);
    const int activated = prepared && cfp_private(ref, 0x3d93c, NULL, 0, NULL);
    int ok = activated;
    if (activated) {
        store_word(depth, 0, load_word(depth, 0) + 1);
        while (ok && !quit) {
            uint32_t timers;
            ok = service_current_loop_timers(ref, &timers);
            if (!ok || quit)
                break;
            uint32_t event, status;
            ok = wait_for_events(ref, call, timers ? 0.1 : timeout, &status) && take_next_event(ref, 0, 0, 1, &event);
            if (ok && event) {
                const int dispatched = cfp_private(ref, 0xb4bd8, &event, 1, NULL);
                ok = event_release_ref(ref, event) && dispatched;
            }
        }
        store_word(depth, 0, load_word(depth, 0) - 1);
    }
    const int deactivated = !activated || cfp_private(ref, 0x3da64, NULL, 0, NULL);
    const int finished = !prepared || cfp_private(ref, 0x496c4, NULL, 0, NULL);
    const int removed = cfp_private(ref, 0xb35d0, &installed, 1, NULL);
    return ok && deactivated && finished && removed;
}

static int quit_application_event_loop(const ROMlib_carbon_reference* ref, const ROMlib_carbon_ppc_frame* call)
{
    _Alignas(8) uint32_t event_output = 0;
    float event_time;
    if (!toc_float(ref, -0x1a4, 16, &event_time))
        return 0;
    ROMlib_carbon_ppc_frame create = *call;
    create.words[0] = 3;
    create.words[1] = 0;
    create.words[2] = 0;
    create.words[3] = US_TO_SYN68K(&event_output);
    const double time = event_time;
    memcpy(&create.floating[0], &time, sizeof time);
    if (!cfx_private_frame(ref, 0x3a6d0, &create))
        return 0;
    if (create.words[0])
        return 1;
    uint32_t send[] = {CL(event_output), 0};
    const int dispatched =
        application_target_ref(ref, &send[1]) && event_dispatch_ref(ref, send, NULL);
    const int released = event_release_ref(ref, send[0]);
    uint32_t loop;
    return dispatched && released && current_loop_ref(ref, &loop) &&
           cfp_private(ref, 0xb3408, &loop, 1, NULL);
}

static int label_event_target(const ROMlib_carbon_reference* ref, uint32_t target, int label_slot)
{
    uint32_t literal, label;
    if (!toc_pointer(ref, label_slot, &literal) || !cfp_call("__CFStringMakeConstantString", &literal, 1, &label))
        return 0;
    const uint32_t arguments[] = {target, label};
    return cfp_private(ref, 0x47580, arguments, 2, NULL);
}

static int get_global_target(const ROMlib_carbon_reference* ref, int field, ROMlib_carbon_ppc_frame* call)
{
    uint32_t slot, target;
    if (!toc_pointer(ref, field, &slot) || !cfp_get(slot, &target))
        return 0;
    if (target)
        return result_word(call, target);
    _Alignas(32) Byte description[24];
    const uint32_t argument = US_TO_SYN68K(description);
    if (!copy_toc_record(ref, field + 4, description, sizeof description) ||
        !cfp_private(ref, 0x456ec, &argument, 1, &target) || !cfp_write(slot, target))
        return 0;
    if (target && field == -0xe58) {
        uint32_t hook;
        if (!toc_pointer(ref, -0xe50, &hook))
            return 0;
        const uint32_t args[] = {target, hook, 0};
        if (!cfp_private(ref, 0x45aa8, args, 3, NULL) || !label_event_target(ref, target, -0x1a4))
            return 0;
    }
    if (target && field == -0xe0c) {
        _Alignas(8) Byte type[8];
        uint32_t hook;
        if (!toc_pointer(ref, -0xe00, &hook) || !copy_toc_record(ref, -0xe04, type, sizeof type))
            return 0;
        const uint32_t args[] = {target, hook, 1, US_TO_SYN68K(type), 0, 0};
        if (!cfp_private(ref, 0x4648c, args, 6, NULL))
            return 0;
    }
    return result_word(call, target);
}

typedef struct {
    uint32_t validate;
    uint32_t get_property;
    uint32_t set_property;
    int descriptor_slot;
    int dispose_slot;
    int label_slot;
} event_target_adapter;

static int label_object_target(const ROMlib_carbon_reference* ref, uint32_t target, uint32_t object, int label_slot)
{
    uint32_t literal, format, label;
    if (!toc_pointer(ref, label_slot, &literal) || !cfp_call("__CFStringMakeConstantString", &literal, 1, &format))
        return 0;
    const uint32_t format_args[] = {0, 0, format, object};
    if (!cfp_call("CFStringCreateWithFormat", format_args, 4, &label))
        return 0;
    if (!label)
        return 1;
    const uint32_t label_args[] = {target, label};
    const int labeled = cfp_private(ref, 0x47580, label_args, 2, NULL);
    return cfp_call("CFRelease", &label, 1, NULL) && labeled;
}

static int get_object_target(const ROMlib_carbon_reference* ref, int kind, ROMlib_carbon_ppc_frame* call)
{
    static const event_target_adapter adapters[] = {
        {0xb2c28, 0xb4530, 0xb4500, -0xc38, -0xc34, -0x164},
        {0xb1b30, 0xb45c0, 0xb45d8, 0, -0xedc, -0x1bc},
        {0x6e8dc, 0xb4608, 0xb4650, -0xe14, -0xe10, 0},
    };
    const event_target_adapter* adapter = &adapters[kind];
    const uint32_t object = call->words[0], event_tag = UINT32_C(0x65766e74);
    if (!object)
        return result_word(call, 0);
    uint32_t valid;
    if (!cfp_private(ref, adapter->validate, &object, 1, &valid))
        return 0;
    if (!valid)
        return result_word(call, 0);
    _Alignas(8) uint32_t property = 0, size = 0;
    const uint32_t value_out = US_TO_SYN68K(&property), size_out = US_TO_SYN68K(&size);
    const uint32_t menu_get[] = {object, 0, event_tag, 4, size_out, value_out};
    const uint32_t get[] = {object, event_tag, 4, size_out, value_out};
    uint32_t status;
    if (!cfp_private(ref, adapter->get_property, kind == 2 ? menu_get : get, kind == 2 ? 6 : 5, &status))
        return 0;
    if ((int32_t)status != -5604)
        return result_word(call, status ? 0 : CL(property));

    _Alignas(32) Byte description[24] = {0};
    if (adapter->descriptor_slot) {
        if (!copy_toc_record(ref, adapter->descriptor_slot, description, sizeof description))
            return 0;
    }
    else {
        uint32_t methods;
        if (!toc_pointer(ref, -0xee0, &methods))
            return 0;
        store_word(description, 12, methods);
    }
    store_word(description, 4, object);
    if (kind == 0) {
        const uint32_t get_class[] = {object, UINT32_C(0x6f636c73), 4, size_out, value_out};
        if (!cfp_private(ref, adapter->get_property, get_class, 5, &status))
            return 0;
        store_word(description, 8, status ? 0 : CL(property));
    }
    const uint32_t argument = US_TO_SYN68K(description);
    uint32_t target, disposal;
    if (!cfp_private(ref, 0x456ec, &argument, 1, &target))
        return 0;
    if (!target)
        return result_word(call, 0);
    if (!toc_pointer(ref, adapter->dispose_slot, &disposal))
        return 0;
    const uint32_t observe[] = {event_tag, object, disposal};
    if (!cfp_private(ref, 0x458f8, observe, 3, NULL) ||
        (adapter->label_slot && !label_object_target(ref, target, object, adapter->label_slot)))
        return 0;

    property = CL(target);
    const uint32_t menu_set[] = {object, 0, event_tag, 4, value_out};
    const uint32_t set[] = {object, event_tag, 4, value_out};
    return cfp_private(ref, adapter->set_property, kind == 2 ? menu_set : set, kind == 2 ? 5 : 4, NULL) &&
           result_word(call, target);
}

static int install_standard_handler(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t target = call->words[0];
    if (!target)
        return result_word(call, paramErr);
    _Alignas(8) uint32_t event_word;
    ROMlib_carbon_ppc_frame creation = {0};
    creation.words[1] = UINT32_C(0x65747267);
    creation.words[2] = 2;
    creation.words[6] = US_TO_SYN68K(&event_word);
    if (!create_event(ref, &creation))
        return 0;
    uint32_t status = creation.words[0];
    if (status)
        return result_word(call, status);
    _Alignas(16) Byte context[16] = {0};
    store_word(context, 12, 1);
    const uint32_t event = CL(event_word);
    const int delivered = dispatch_target_chain(ref, event, target, context, &status);
    if (!event_release_ref(ref, event) || !delivered)
        return 0;
    if ((int32_t)status != -9874)
        return result_word(call, status);
    uint32_t hook, object;
    if (!cfp_get(target + 0xc, &hook) || !cfp_get(target, &object))
        return 0;
    if (hook) {
        const uint32_t args[] = {target, object};
        uint32_t installed;
        if (!cfp_callback(hook, args, 2, NULL) || !cfp_get(target + 0x10, &installed) ||
            (!installed && !cfp_write(target + 0xc, 0)))
            return 0;
    }
    return result_word(call, noErr);
}

static int wait_next_event(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    uint32_t depth_address, initialized_address, delegate_address;
    if (!toc_pointer(ref, -0xeb8, &depth_address) || !toc_pointer(ref, -0xeb4, &initialized_address) ||
        !toc_pointer(ref, -0xeb0, &delegate_address))
        return 0;
    Byte* depth = ROMlib_carbon_guest_memory(depth_address, 4, 1);
    Byte* initialized = ROMlib_carbon_guest_memory(initialized_address, 1, 1);
    if (!depth || !initialized)
        return 0;

    store_word(depth, 0, load_word(depth, 0) + 1);
    uint32_t delegate, result;
    int ok;
    if (*initialized)
        ok = cfp_get(delegate_address, &delegate);
    else {
        uint32_t strings;
        ok = toc_pointer(ref, -0x1b0, &strings);
        if (ok) {
            const uint32_t names[] = {strings + 0x42, strings + 0x50};
            ok = cfp_private(ref, 0x55c5c, names, 2, &delegate) && cfp_write(delegate_address, delegate);
        }
        if (ok)
            *initialized = 1;
    }
    if (ok) {
        const uint32_t args[] = {(uint16_t)call->words[0], call->words[1], call->words[2], call->words[3]};
        ok = cfp_callback(delegate, args, 4, &result);
    }
    /* A callback can re-enter Carbon or fail while the wait is active. */
    store_word(depth, 0, load_word(depth, 0) - 1);
    return ok && result_word(call, result);
}

static int classic_event_iteration(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call,
                                   unsigned flags, bool wait, double seconds, uint32_t* status, uint32_t* found)
{
    const uint32_t mask = (uint16_t)call->words[0], event = call->words[1], region = wait ? call->words[3] : 0;
    const uint32_t filter = (mask >> 10) & 1;
    uint32_t previous_filter;
    if (!cfp_private(ref, 0x42e58, &filter, 1, &previous_filter))
        return 0;
    ROMlib_carbon_ppc_frame next = {.words = {mask, event, region, 1, 0, 0, flags, wait}, .stack = call->stack};
    memcpy(next.floating, &seconds, sizeof seconds);
    const int received = cfx_private_frame(ref, 0x3ba08, &next);
    const int restored = cfp_private(ref, 0x42e58, &previous_filter, 1, NULL);
    if (!received || !restored)
        return 0;
    *status = next.words[0];
    const uint32_t finish[] = {*status == 0, event, region};
    return cfp_private(ref, 0x3bc08, finish, NELEM(finish), found);
}

static int classic_event_null(const ROMlib_carbon_reference* ref, uint32_t event, uint32_t ticks)
{
    Byte* record = ROMlib_carbon_guest_memory(event, 16, 1);
    uint32_t modifiers, down;
    if (!record || !cfp_private(ref, 0xb1098, NULL, 0, &modifiers) || !cfp_native_frame(carbon_vector_Button, NULL, 0, &down))
        return 0;
    memset(record, 0, 2);
    store_word(record, 2, 0);
    store_word(record, 6, ticks);
    const uint16_t encoded_modifiers = CW((uint16_t)(modifiers | (down ? 0 : 0x80)));
    memcpy(record + 14, &encoded_modifiers, sizeof encoded_modifiers);
    const uint32_t point = event + 10;
    return cfp_private(ref, 0xb1050, &point, 1, NULL);
}

static int classic_event_poll(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, bool wait)
{
    if (!call->words[1] || !ROMlib_carbon_try_guest_memory(call->words[1], 16, true))
        return result_word(call, 0);
    uint32_t outer, depth_address, depth, zone, application_zone, constants;
    if (!global_word(ref, -0xeb8, &outer) || !toc_pointer(ref, -0xea8, &depth_address) ||
        !cfp_get(depth_address, &depth) || !toc_pointer(ref, -0x1b0, &constants))
        return 0;
    uint32_t end = 0;
    double tick_seconds = 0;
    if (wait) {
        uint64_t bits;
        if (!cfp_private(ref, 0xb10f8, NULL, 0, &end) || !read_double_bits(constants + 0x78, &bits))
            return 0;
        end += call->words[2];
        memcpy(&tick_seconds, &bits, sizeof tick_seconds);
    }
    else {
        float seconds;
        if (!toc_float(ref, -0x1b0, 0x60, &seconds))
            return 0;
        tick_seconds = seconds;
    }
    if (!cfp_write(depth_address, depth + 1))
        return 0;
    int ok = cfp_private(ref, 0xb53b8, NULL, 0, &zone);
    const int have_zone = ok;
    ok = ok && cfp_private(ref, 0xb57f0, NULL, 0, &application_zone) &&
         cfp_private(ref, 0xb5448, &application_zone, 1, NULL);
    uint32_t remaining = call->words[2], found = 0;
    if (ok && wait) {
        uint32_t ticks;
        ok = cfp_private(ref, 0xb10f8, NULL, 0, &ticks) && classic_event_null(ref, call->words[1], ticks);
    }
    const unsigned flags = (outer ? 0 : 2) | wait;
    while (ok) {
        uint32_t status;
        const double timeout = wait ? remaining * tick_seconds : tick_seconds;
        ok = classic_event_iteration(ref, call, flags, wait, timeout, &status, &found);
        if (!ok || !wait || found || status == (uint32_t)-9876)
            break;
        uint32_t ticks;
        ok = cfp_private(ref, 0xb10f8, NULL, 0, &ticks);
        if (!ok || ticks >= end)
            break;
        remaining = end - ticks;
    }
    if (have_zone && !cfp_private(ref, 0xb5448, &zone, 1, NULL))
        ok = 0;
    if (!cfp_get(depth_address, &depth) || !cfp_write(depth_address, depth - 1))
        ok = 0;
    return ok && result_word(call, found);
}

/* Use the manager's private property namespace, shared with the saved exports. */
static int read_modal_state(const ROMlib_carbon_reference* ref, uint32_t window, uint32_t* token, uint32_t* status)
{
    _Alignas(8) uint32_t encoded = 0;
    uint32_t valid;
    if (!cfp_private(ref, 0xb2c28, &window, 1, &valid))
        return 0;
    if (!valid) {
        *status = paramErr;
        return 1;
    }
    const uint32_t args[] = {window, modal_state_property, sizeof encoded, 0, US_TO_SYN68K(&encoded)};
    if (!event_system_property(property_get, false, args, 5, status))
        return 0;
    *token = CL(encoded);
    return 1;
}

static int begin_modal(const ROMlib_carbon_reference* ref, uint32_t window, uint32_t* status)
{
    uint32_t valid, visible, token;
    if (!cfp_private(ref, 0xb2c28, &window, 1, &valid))
        return 0;
    if (!valid) {
        *status = paramErr;
        return 1;
    }
    if (!cfp_private(ref, 0xb2dc0, &window, 1, &visible))
        return 0;
    if (!visible) {
        *status = window_not_visible;
        return 1;
    }
    if (!read_modal_state(ref, window, &token, status))
        return 0;
    if (*status != (uint32_t)window_property_not_found) {
        *status = *status == noErr ? window_already_modal : window_wrong_state;
        return 1;
    }
    _Alignas(8) uint32_t encoded = 0;
    const uint32_t create[] = {window, US_TO_SYN68K(&encoded)};
    if (!cfp_private(ref, 0xb4bf0, create, 2, status))
        return 0;
    if (*status)
        return 1;
    const uint32_t property[] = {window, modal_state_property, sizeof encoded, US_TO_SYN68K(&encoded)};
    if (!event_system_property(property_set, false, property, 4, status))
        return 0;
    token = CL(encoded);
    return !*status || cfp_private(ref, 0xb4c08, &token, 1, NULL);
}

static int end_or_quit_modal(const ROMlib_carbon_reference* ref, uint32_t window, int end)
{
    uint32_t token, status;
    if (!read_modal_state(ref, window, &token, &status))
        return 0;
    if (status || !token)
        return 1;
    if (end) {
        const uint32_t property[] = {window, modal_state_property};
        return cfp_private(ref, 0xb4518, property, 2, NULL) && cfp_private(ref, 0xb4c08, &token, 1, NULL);
    }
    Byte* running = ROMlib_carbon_guest_memory(token + 4, 1, 1);
    if (!running)
        return 0;
    *running = 0;
    return 1;
}

static int modal_pump(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, uint32_t window,
                      uint32_t token)
{
    if (!token)
        return 1;
    Byte* running = ROMlib_carbon_guest_memory(token + 4, 1, 1);
    if (!running)
        return 0;
    *running = 1;

    for (;;) {
        uint32_t timers;
        if (!service_current_loop_timers(ref, &timers))
            return 0;

        /* A callback may quit the loop or destroy its modal record. Recheck
           the property before reading the running flag again. */
        uint32_t current, status, event;
        if (!read_modal_state(ref, window, &current, &status))
            return 0;
        if (status || current != token || !*running)
            return 1;

        /* A timer can end the loop while the Toolbox is waiting for input.
           A finite wait allows it to return even when no event was posted. */
        if (!wait_for_events(ref, call, 0.1, &status) || !take_next_event(ref, 0, 0, 1, &event))
            return 0;
        if (event) {
            const int dispatched = cfp_private(ref, 0x3dcfc, &event, 1, NULL);
            if (!event_release_ref(ref, event) || !dispatched)
                return 0;
        }
    }
}

static int run_modal(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call)
{
    const uint32_t window = call->words[0];
    uint32_t token, status;
    if (!read_modal_state(ref, window, &token, &status))
        return 0;
    if (!status)
        return modal_pump(ref, call, window, token) && result_word(call, noErr);
    if (status == (uint32_t)paramErr)
        return result_word(call, status);

    if (!cfp_private(ref, 0xb3a08, &window, 1, NULL))
        return 0;
    int ok = begin_modal(ref, window, &status);
    if (ok && !status) {
        ok = read_modal_state(ref, window, &token, &status);
        if (ok && !status)
            ok = modal_pump(ref, call, window, token);
        const int ended = end_or_quit_modal(ref, window, 1);
        ok = ok && ended;
    }
    const int released = cfp_private(ref, 0xb3a20, &window, 1, NULL);
    return ok && released && result_word(call, status);
}

static int window_modality(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, int set)
{
    const uint32_t window = call->words[0], value = call->words[1], unavailable = call->words[2];
    uint32_t valid, status;
    if (!cfp_private(ref, 0xb2c28, &window, 1, &valid))
        return 0;
    if (!valid)
        return result_word(call, window_invalid);
    _Alignas(16) uint32_t mode[2] = {0, 0};
    const uint32_t address = US_TO_SYN68K(mode);
    const uint32_t read[] = {window, modality_property, sizeof mode, 0, address};
    if (!set) {
        if (!value)
            return result_word(call, paramErr);
        if (!event_system_property(property_get, false, read, 5, &status))
            return 0;
        return cfp_write(value, status ? modality_none : CL(mode[0])) &&
               (!unavailable || cfp_write(unavailable, status ? 0 : CL(mode[1]))) && result_word(call, noErr);
    }
    if (value > modality_window || (value == modality_window && !unavailable))
        return result_word(call, paramErr);
    /* The Toolbox tests this window-record flag when routing system-modal events. */
    Byte* flags = ROMlib_carbon_guest_memory(window + 0x71, 1, 1);
    if (!flags)
        return 0;
    if (value != modality_system) {
        if (!event_system_property(property_get, false, read, 5, &status))
            return 0;
        if (!status && CL(mode[0]) == modality_system)
            *flags &= 0x7f;
    }
    if (value == modality_none) {
        const uint32_t property[] = {window, modality_property};
        return cfp_private(ref, 0xb4518, property, 2, NULL) && result_word(call, noErr);
    }
    mode[0] = CL(value);
    mode[1] = CL(unavailable);
    const uint32_t property[] = {window, modality_property, sizeof mode, address};
    if (!event_system_property(property_set, false, property, 4, &status))
        return 0;
    if (!status && value == modality_system)
        *flags |= 0x80;
    return result_word(call, status);
}

static int event_reference_layout(const ROMlib_carbon_reference* ref, uint32_t offset)
{
    return ref->code_offset == offset && ref->code_size == 0xb8fb4 && ref->toc &&
           ref->toc_offset == 0x2f78 && ref->toc_size == 0x10f0c;
}

static int hot_key_registration(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call, bool remove)
{
    const uint32_t* args = call->words;
    const uint32_t create = !remove;
    const unsigned record_size = 28;
    if (!remove && (!args[1] || !args[4] || !args[6] || !ROMlib_carbon_try_guest_memory(args[6], 4, true)))
        return result_word(call, paramErr);
    uint32_t handle, size, data, owner;
    if (!cfp_private(ref, 0x401f0, &create, 1, &handle))
        return 0;
    if (!handle)
        return result_word(call, remove ? -9879 : -9868);
    if (!cfp_native_frame(carbon_vector_GetHandleSize, &handle, 1, &size) || !cfp_get(handle, &data) ||
        !toc_pointer(ref, -0xdec, &owner))
        return 0;
    Byte* records = size ? ROMlib_carbon_guest_memory(data, size, 1) : NULL;
    if ((size && !records) || size % record_size)
        return 0;

    for (uint32_t offset = 0; offset < size; offset += record_size) {
        Byte* record = records + offset;
        if (load_word(record, 0) != owner)
            continue;
        if (remove && load_word(record, 4) == args[0]) {
            const uint32_t remaining = size - offset - record_size;
            memmove(record, record + record_size, remaining);
            const uint32_t resize[] = {handle, size - record_size};
            return cfp_native_frame(carbon_vector_SetHandleSize, resize, NELEM(resize), NULL) && result_word(call, noErr);
        }
        if (!remove && load_word(record, 20) == args[0] && load_word(record, 24) == args[1])
            return result_word(call, -9878);
    }
    if (remove)
        return result_word(call, noErr);
    if (size > INT32_MAX - record_size)
        return result_word(call, memFullErr);
    uint32_t count_slot, count, salt;
    if (!toc_pointer(ref, -0xdf0, &count_slot) || !cfp_get(count_slot, &count) || !global_word(ref, -0xdf4, &salt))
        return 0;
    const uint32_t resize[] = {handle, size + record_size};
    uint32_t status;
    if (!cfp_native_frame(carbon_vector_SetHandleSize, resize, NELEM(resize), NULL) ||
        !cfp_private(ref, 0xb5928, NULL, 0, &status))
        return 0;
    if (status)
        return result_word(call, status);
    if (!cfp_get(handle, &data))
        return 0;
    Byte* record = ROMlib_carbon_guest_memory(data + size, record_size, 1);
    if (!record)
        return 0;
    const uint32_t token = ++count ^ salt;
    const uint32_t words[] = {CL(owner), CL(token), CL(args[2]), CL(args[3]), CL(args[4]), CL(args[0]), CL(args[1])};
    memcpy(record, words, sizeof words);
    return cfp_write(count_slot, count) && cfp_write(args[6], token) && result_word(call, noErr);
}

int ROMlib_carbon_hot_key(const char* name, uint32_t offset, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!event_reference_layout(&ref, offset))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    return hot_key_registration(&ref, call, offset == 0x4046c);
}

static int toolbox_class_dictionary(const ROMlib_carbon_reference* ref, int field, uint32_t allocator,
                                    uint32_t callbacks, uint32_t* dict)
{
    uint32_t slot;
    if (!toc_pointer(ref, field, &slot) || !cfp_get(slot, dict))
        return 0;
    if (*dict)
        return 1;
    const uint32_t args[] = {allocator, 0, callbacks, 0};
    return cfp_private(ref, 0xb6648, args, NELEM(args), dict) && cfp_write(slot, *dict);
}

static int toolbox_class_registration(const ROMlib_carbon_reference* ref, ROMlib_carbon_ppc_frame* call,
                                      bool remove)
{
    const uint32_t* args = call->words;
    const uint32_t key = args[0];
    const uint64_t size = UINT64_C(8) * args[2];
    const void* events = !remove && size && size <= UINT32_MAX && args[3] ?
                         ROMlib_carbon_try_guest_memory(args[3], size, 0) : NULL;
    void* output = !remove && args[6] ? ROMlib_carbon_try_guest_memory(args[6], 4, true) : NULL;
    if (!key || (!remove && (!events || !output)))
        return result_word(call, paramErr);

    uint32_t allocator, callbacks, by_id, by_token;
    if (!global_word(ref, -0x2e7c, &allocator) || !toc_pointer(ref, -0x2dec, &callbacks) ||
        !toolbox_class_dictionary(ref, -0xbf8, allocator, 0, &by_token) ||
        !toolbox_class_dictionary(ref, -0xbf4, allocator, callbacks, &by_id))
        return 0;
    if (!by_token || !by_id)
        return result_word(call, memFullErr);

    const uint32_t lookup[] = {remove ? by_token : by_id, key};
    uint32_t entry;
    if (!cfp_private(ref, 0xb6660, lookup, NELEM(lookup), &entry))
        return 0;
    if (remove) {
        if (!entry)
            return result_word(call, -1000);
        uint32_t objects, subclasses, parent, event_copy, name;
        if (!cfp_get(entry + 12, &objects) || !cfp_get(entry + 16, &subclasses))
            return 0;
        if (objects || subclasses)
            return result_word(call, objects ? -1002 : -1003);
        if (!cfp_get(entry + 4, &name) || !cfp_get(entry + 8, &parent) || !cfp_get(entry + 32, &event_copy))
            return 0;
        const uint32_t remove_name[] = {by_id, name};
        if (!cfp_private(ref, 0xb6678, lookup, NELEM(lookup), NULL) ||
            !cfp_private(ref, 0xb6678, remove_name, NELEM(remove_name), NULL))
            return 0;
        if (parent && (!cfp_get(parent + 16, &subclasses) || !cfp_write(parent + 16, subclasses - 1)))
            return 0;
        return event_pool_free(ref, event_copy) && cfp_private(ref, 0xb6330, &name, 1, NULL) &&
               event_pool_free(ref, entry) && result_word(call, noErr);
    }

    uint32_t parent = 0, parent_children = 0;
    if (args[1]) {
        const uint32_t parent_lookup[] = {by_token, args[1]};
        if (!cfp_private(ref, 0xb6660, parent_lookup, NELEM(parent_lookup), &parent))
            return 0;
        if (!parent)
            return result_word(call, -1000);
        if (!cfp_get(parent + 16, &parent_children))
            return 0;
    }
    if (entry)
        return result_word(call, -1001);

    const uint32_t entry_size = 36, event_size = (uint32_t)size;
    uint32_t event_copy = 0, name = 0;
    if (!event_pool_allocate(ref, entry_size, &entry))
        return 0;
    if (!entry)
        return result_word(call, memFullErr);
    const uint32_t copy_name[] = {allocator, key};
    int ok = event_pool_allocate(ref, event_size, &event_copy);
    if (ok && event_copy)
        ok = cfp_private(ref, 0xb6690, copy_name, NELEM(copy_name), &name);
    if (!ok || !event_copy || !name) {
        if (event_copy && !event_pool_free(ref, event_copy))
            ok = 0;
        return event_pool_free(ref, entry) && ok && result_word(call, memFullErr);
    }

    const uint32_t copy_events[] = {args[3], event_copy, event_size};
    const uint32_t record[] = {0, CL(name), CL(parent), 0, 0, CL(args[4]), CL(args[5]), CL(args[2]), CL(event_copy)};
    void* target = ROMlib_carbon_guest_memory(entry, sizeof record, 1);
    if (!target || !cfp_native_frame(carbon_vector_BlockMoveData, copy_events, NELEM(copy_events), NULL))
        return 0;
    memcpy(target, record, sizeof record);
    const uint32_t insert_token[] = {by_token, entry, entry}, insert_name[] = {by_id, name, entry};
    return (!parent || cfp_write(parent + 16, parent_children + 1)) &&
           cfp_private(ref, 0xb66a8, insert_token, NELEM(insert_token), NULL) &&
           cfp_private(ref, 0xb66a8, insert_name, NELEM(insert_name), NULL) &&
           cfp_write(args[6], entry) && result_word(call, noErr);
}

int ROMlib_carbon_toolbox_class(const char* name, uint32_t offset, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!event_reference_layout(&ref, offset))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    return toolbox_class_registration(&ref, call, offset == 0x4fa88);
}


int ROMlib_carbon_process_hi_command(ROMlib_carbon_ppc_frame* call)
{
    enum { event_not_handled = -9874 };
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", "ProcessHICommand", &ref))
        return 0;
    if (!event_reference_layout(&ref, 0x3fce4))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    const uint32_t command = call->words[0];
    const bool accessible = command && ROMlib_carbon_try_guest_memory(command, 14, false);
    uint32_t flags;
    if (!accessible)
        return result_word(call, event_not_handled);
    if (!cfp_get(command, &flags))
        return 0;
    uint32_t valid;
    if (!cfp_private(&ref, 0x3fb00, &command, 1, &valid))
        return 0;
    if (!valid)
        return result_word(call, event_not_handled);

    _Alignas(8) uint32_t encoded_event = 0;
    ROMlib_carbon_ppc_frame creation = {.words = {0, TICK("cmds"), 1, 0, 0, 0, US_TO_SYN68K(&encoded_event)}};
    if (!read_event_clock(&ref, creation.floating) || !create_event(&ref, &creation))
        return 0;
    uint32_t status = creation.words[0];
    if (status)
        return result_word(call, status);

    const uint32_t event = CL(encoded_event);
    ROMlib_carbon_ppc_frame parameter = {.words = {event, TICK("----"), TICK("hcmd"), 14, command}};
    int ok = event_record_access(&ref, event_set_parameter, 0, &parameter);
    status = event_not_handled;
    if (ok && (flags & 1)) {
        ROMlib_carbon_ppc_frame menu = {0};
        ok = cfp_get(command + 8, &menu.words[0]) && get_object_target(&ref, 2, &menu);
        if (ok && menu.words[0]) {
            _Alignas(16) Byte context[16] = {0};
            store_word(context, 12, 1);
            ok = dispatch_target_chain(&ref, event, menu.words[0], context, &status);
        }
    }
    if (ok && (int32_t)status == event_not_handled) {
        ROMlib_carbon_ppc_frame focus = {0};
        _Alignas(16) Byte context[16] = {0};
        ok = get_global_target(&ref, -0xe0c, &focus) &&
             dispatch_target_chain(&ref, event, focus.words[0], context, &status);
    }
    const int released = event_release_ref(&ref, event);
    return ok && released && result_word(call, status);
}

int ROMlib_carbon_event_trace(const char* name, uint32_t offset, ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!event_reference_layout(&ref, offset))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    switch (offset) {
    case 0x408ec: { /* _SetEventTraceEnabled */
        const uint32_t address = cfp_toc(&ref, (uint32_t)-0xd60);
        Byte* enabled = address ? ROMlib_carbon_try_guest_memory(address, 1, true) : NULL;
        if (!enabled)
            return 0;
        *enabled = (Byte)call->words[0];
        return cfp_private(&ref, *enabled ? 0x3cd9c : 0x3d08c, NULL, 0, NULL);
    }
    case 0x40af0: /* _TraceEvent */
        return cfp_private(&ref, (Byte)call->words[2] ? 0x40938 : 0x40a48, call->words, 2, NULL);
    case 0x40b08: { /* _TraceEventByName */
        if (!call->words[0])
            return 1;
        _Alignas(256) Byte text[256] = {0};
        const uint32_t address = US_TO_SYN68K(text);
        const uint32_t convert[] = {call->words[0], address, sizeof text, 0x600};
        uint32_t converted;
        if (!cfp_private(&ref, 0xb6d38, convert, NELEM(convert), &converted))
            return 0;
        if (!converted)
            return 1;
        _Alignas(8) uint32_t spec[2] = {0};
        const uint32_t parse[] = {address, US_TO_SYN68K(spec)};
        if (!cfp_private(&ref, 0x3b2a8, parse, NELEM(parse), &converted))
            return 0;
        if (!converted)
            return 1;
        const uint32_t args[] = {CL(spec[0]), CL(spec[1])};
        return cfp_private(&ref, (Byte)call->words[1] ? 0x40938 : 0x40a48, args, NELEM(args), NULL);
    }
    case 0x40ba8: { /* OpenEventLog */
        const uint32_t path = cfp_toc(&ref, (uint32_t)-0x1a0);
        const uint32_t slot = cfp_toc(&ref, (uint32_t)-0xdd4);
        uint32_t file;
        if (!path || !slot || !cfp_get(slot, &file))
            return 0;
        if (file)
            return result_word(call, file);
        const uint32_t args[] = {path, path + 0xa};
        return cfp_private(&ref, 0xb5820, args, NELEM(args), &file) && cfp_write(slot, file) && result_word(call, file);
    }
    case 0x40bdc: { /* CloseEventLog */
        const uint32_t slot = cfp_toc(&ref, (uint32_t)-0xdd4);
        uint32_t file, status = 0;
        if (!slot || !cfp_get(slot, &file))
            return 0;
        if (file && !cfp_private(&ref, 0xb5838, &file, 1, &status))
            return 0;
        return cfp_write(slot, 0) && result_word(call, status);
    }
    default:
        return 0;
    }
}

int ROMlib_carbon_event_access(const char* name, uint32_t offset, enum carbon_event_operation operation, int field,
                               ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    if (!ROMlib_carbon_reference_function("CarbonLib", name, &ref))
        return 0;
    if (!event_reference_layout(&ref, offset))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32_t result;
    switch (operation) {
    case event_clock:
        return read_event_clock(&ref, call->floating);
    case event_wait_next:
        return offset == 0x3b564 ? wait_next_event(&ref, call) :
               classic_event_poll(&ref, call, offset == 0x3bcd0);
    case event_in_classic_mask:
        return is_event_in_classic_mask(&ref, call);
    case event_convert_classic_record:
        return convert_classic_event(&ref, call);
    case event_flush_classic_queue:
        return flush_classic_queue(&ref, call);
    case event_classic_mouse_button:
        return classic_mouse_button(&ref, field, call);
    case event_classic_available:
    case event_classic_os_available:
    case event_classic_os_get:
        return classic_os_event(&ref, operation, field, call);
    case event_is_cancel_key:
        return is_cancel_key_event(&ref, call);
    case event_check_queue_for_cancel:
        return check_event_queue_for_cancel(&ref, call);
    case event_is_context_menu:
        return is_context_menu_event(&ref, call);
    case event_could_be_menu_key:
        return could_be_menu_key_event(&ref, call);
    case event_control_drag:
        return control_drag(&ref, field, call);
    case event_receive_next:
        return receive_next_event(&ref, call, 0);
    case event_run_current_loop:
        return run_current_event_loop(&ref, call);
    case event_run_application_loop:
        return run_application_event_loop(&ref, call);
    case event_quit_application_loop:
        return quit_application_event_loop(&ref, call);
    case event_track_mouse_location:
    case event_track_mouse_location_options:
        return track_mouse_location(&ref, call, operation == event_track_mouse_location_options);
    case event_track_mouse_region:
        return track_mouse_region(&ref, call);
    case event_quit_loop:
        return quit_event_loop(&ref, call);
    case event_begin_modal: {
        const int ok = begin_modal(&ref, call->words[0], &result);
        return ok && result_word(call, result);
    }
    case event_run_modal:
        return run_modal(&ref, call);
    case event_end_modal:
    case event_quit_modal:
        return end_or_quit_modal(&ref, call->words[0], operation == event_end_modal) && result_word(call, noErr);
    case event_get_modality:
    case event_set_modality:
        return window_modality(&ref, call, operation == event_set_modality);
    case event_global_time:
        return toc_pointer(&ref, field, &result) && read_double_bits(result, call->floating);
    case event_key_modifiers: {
        if (!cfp_private(&ref, 0xb5880, NULL, 0, &result) || !cfp_get(result + 4, &result))
            return 0;
        const uint16_t key_bits = (uint16_t)result;
        return result_word(call, (((uint16_t)(key_bits << 1) | (key_bits >> 15)) & 0xff) << 8);
    }
    case event_masked_global:
        return global_word(&ref, field, &result) && masked_ref(&ref, -0xdc8, result, &result) &&
               result_word(call, result);
    case event_current_loop:
        return current_loop_ref(&ref, &result) && result_word(call, result);
    case event_main_queue:
    case event_current_queue:
        return get_queue(&ref, call, operation == event_current_queue);
    case event_post_queue:
    case event_count_queue:
    case event_is_queued:
    case event_remove_queue:
        return queue_operation(&ref, operation, call);
    case event_flush_queue:
    case event_flush_matching_queue:
        return flush_event_queue(&ref, call, operation == event_flush_matching_queue);
    case event_find_in_queue:
    case event_flush_matching_callback:
        return compare_queued_events(&ref, call, operation == event_flush_matching_callback);
    case event_install_timer:
        return install_timer(&ref, call);
    case event_remove_timer:
    case event_reschedule_timer:
        return timer_operation(&ref, operation, call);
    case event_target:
        return get_global_target(&ref, field, call);
    case event_object_target:
        return get_object_target(&ref, field, call);
    case event_standard_handler:
        return install_standard_handler(&ref, call);
    case event_install_handler:
        return install_handler(&ref, call);
    case event_remove_handler:
        return remove_handler(&ref, call);
    case event_add_types:
    case event_remove_types:
        return edit_handler_types(&ref, call, operation == event_add_types);
    case event_dispatch:
    case event_dispatch_next:
        return dispatch_event(&ref, call, operation == event_dispatch_next);
    case event_create:
        return create_event(&ref, call);
    default:
        return event_record_access(&ref, operation, field, call);
    }
}
