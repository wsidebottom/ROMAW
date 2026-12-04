/*+===================================================================
  File:      printing_sync_methods.h

  Summary:   Printing Manager synchronization object virtual methods.

  Origin:    CarbonLib 1.4 PMThread, PMCondition, PMSemaphore and PMLockRW
             vtables and their guest records.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_PRINTING_SYNC_METHODS_H
#define ROMAW_CARBON_PRINTING_SYNC_METHODS_H

typedef struct {
    uint32_t object, storage, mutex;
} print_sync;

static bool print_sync_method(uint32_t object, uint32_t offset, const uint32_t* arguments, unsigned count,
                              uint32_t* result)
{
    uint32_t methods, procedure;
    return object && cfp_get(object, &methods) && methods && methods <= UINT32_MAX - offset &&
           cfp_get(methods + offset, &procedure) && procedure && cfp_callback(procedure, arguments, count, result);
}

static bool print_sync_mutex_method(const print_sync* object, uint32_t offset)
{
    return print_sync_method(object->mutex, offset, &object->mutex, 1, NULL);
}

static bool print_sync_lock(print_sync* object, uint32_t address, unsigned mutex_offset)
{
    object->object = address;
    return address && address <= UINT32_MAX - 4 && cfp_get(address + 4, &object->storage) && object->storage &&
           object->storage <= UINT32_MAX - 0x28 && cfp_get(object->storage + mutex_offset, &object->mutex) &&
           print_sync_mutex_method(object, 12);
}

static bool print_sync_change(const print_sync* object, unsigned offset, int delta, uint32_t* result)
{
    uint32_t previous;
    if (!cfp_get(object->storage + offset, &previous))
        return false;
    *result = previous + (uint32_t)delta;
    return cfp_write(object->storage + offset, *result);
}

static bool print_sync_release_field(const print_sync* object, unsigned offset)
{
    const uint32_t holder = object->storage + offset;
    uint32_t child;
    if (!cfp_get(holder, &child))
        return false;
    const uint32_t arguments[] = {child, holder};
    return !child || print_sync_method(child, 8, arguments, NELEM(arguments), NULL);
}

static int print_sync_lifetime(ROMlib_carbon_ppc_frame* call, unsigned mutex_offset, bool releasing)
{
    const uint32_t address = call->words[0], holder = releasing ? call->words[1] : 0;
    uint32_t current, held;
    if (holder && (!cfp_get(holder, &held) || held != address))
        return 0;
    print_sync object;
    if (!print_sync_lock(&object, address, mutex_offset))
        return 0;
    const bool updated = cfp_get(object.storage, &current) &&
                         (releasing ? (int32_t)current > 0 : current < INT32_MAX) &&
                         print_sync_change(&object, 0, releasing ? -1 : 1, &current);
    if (!print_sync_mutex_method(&object, 20) || !updated || (holder && !cfp_write(holder, 0)))
        return 0;
    if (releasing && !current) {
        const uint32_t arguments[] = {address, 1};
        if (!print_sync_method(address, 0, arguments, NELEM(arguments), NULL))
            return 0;
    }
    return print_result(call, current);
}

typedef struct {
    unsigned mutex_offset;
    unsigned children[3];
    unsigned child_count;
    unsigned counters[4];
    unsigned counter_count;
    bool thread;
} print_sync_layout;

static int print_sync_destroy(ROMlib_carbon_ppc_frame* call, const print_sync_layout* layout)
{
    if (!call->words[0])
        return print_result(call, 0);

    print_sync object;
    if (!print_sync_lock(&object, call->words[0], layout->mutex_offset))
        return 0;
    uint32_t references;
    bool ready = cfp_get(object.storage, &references) && !references;
    for (unsigned i = 0; ready && i < layout->counter_count; ++i) {
        uint32_t counter;
        ready = cfp_get(object.storage + layout->counters[i], &counter) && (int32_t)counter <= 0;
    }
    if (ready && layout->thread) {
        const Byte* phase = ROMlib_carbon_try_guest_memory(object.storage + 4, 1, 0);
        ready = phase && *phase == 2;
    }
    if (!print_sync_mutex_method(&object, 20) || !ready)
        return 0;

    for (unsigned i = 0; i < layout->child_count; ++i)
        if (!print_sync_release_field(&object, layout->children[i]))
            return 0;
    return print_dictionary_free(object.storage) && (!(call->words[1] & 1) || print_dictionary_free(object.object)) &&
           print_result(call, object.object);
}

static int print_condition_destroy(ROMlib_carbon_ppc_frame* call)
{
    static const print_sync_layout layout = {
        .mutex_offset = 4, .children = {4}, .child_count = 1, .counters = {8}, .counter_count = 1};
    return print_sync_destroy(call, &layout);
}

static int print_semaphore_destroy(ROMlib_carbon_ppc_frame* call)
{
    static const print_sync_layout layout = {
        .mutex_offset = 4, .children = {8, 4}, .child_count = 2, .counters = {0x10}, .counter_count = 1};
    return print_sync_destroy(call, &layout);
}

static int print_rwlock_destroy(ROMlib_carbon_ppc_frame* call)
{
    static const print_sync_layout layout = {.mutex_offset = 4,
                                             .children = {4, 8, 12},
                                             .child_count = 3,
                                             .counters = {0x10, 0x14, 0x18, 0x1c},
                                             .counter_count = 4};
    return print_sync_destroy(call, &layout);
}

static int print_thread_destroy(ROMlib_carbon_ppc_frame* call)
{
    static const print_sync_layout layout = {
        .mutex_offset = 12, .children = {12, 20, 16}, .child_count = 3, .thread = true};
    return print_sync_destroy(call, &layout);
}

#define PRINT_SYNC_LIFETIME(name, mutex_offset)                      \
    static int print_##name##_retain(ROMlib_carbon_ppc_frame* call)  \
    {                                                                \
        return print_sync_lifetime(call, mutex_offset, false);       \
    }                                                                \
    static int print_##name##_release(ROMlib_carbon_ppc_frame* call) \
    {                                                                \
        return print_sync_lifetime(call, mutex_offset, true);        \
    }

PRINT_SYNC_LIFETIME(condition, 4)
PRINT_SYNC_LIFETIME(semaphore, 4)
PRINT_SYNC_LIFETIME(rwlock, 4)
PRINT_SYNC_LIFETIME(thread, 12)

#undef PRINT_SYNC_LIFETIME

static int print_condition_wait(ROMlib_carbon_ppc_frame* call)
{
    /* The base class performs no wait; derived condition tables own scheduling. */
    return call->words[1] != 0;
}

static int print_condition_timed_wait(ROMlib_carbon_ppc_frame* call)
{
    return call->words[1] && call->words[2] && print_result(call, 0);
}

static bool print_sync_condition(const print_sync* object, unsigned field, unsigned method)
{
    uint32_t condition;
    if (!cfp_get(object->storage + field, &condition) || !condition)
        return false;
    const uint32_t arguments[] = {condition, object->mutex};
    return print_sync_method(condition, method, arguments, method == 20 ? 2 : 1, NULL);
}

static int print_semaphore_post(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 4))
        return 0;
    uint32_t count, waiting;
    bool changed = print_sync_change(&object, 12, 1, &count) && cfp_get(object.storage + 16, &waiting);
    if (changed && (int32_t)count > 0 && (int32_t)waiting > 0)
        changed = print_sync_condition(&object, 8, 12);
    return print_sync_mutex_method(&object, 20) && changed;
}

static int print_semaphore_wait(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 4))
        return 0;
    uint32_t count, waiting;
    bool completed = print_sync_change(&object, 16, 1, &waiting);
    if (completed) {
        while ((completed = cfp_get(object.storage + 12, &count)) && (int32_t)count <= 0)
            if (!(completed = print_sync_condition(&object, 8, 20)))
                break;
        completed =
            print_sync_change(&object, 16, -1, &waiting) && completed && print_sync_change(&object, 12, -1, &count);
    }
    return print_sync_mutex_method(&object, 20) && completed;
}

static int print_semaphore_try_wait(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 4))
        return 0;
    uint32_t count, updated;
    const bool read = cfp_get(object.storage + 12, &count);
    const bool obtained = read && (int32_t)count > 0;
    const bool completed = read && (!obtained || print_sync_change(&object, 12, -1, &updated));
    return print_sync_mutex_method(&object, 20) && completed && print_result(call, obtained);
}

static bool print_rwlock_ready(const print_sync* object, bool writer, bool* ready)
{
    uint32_t held, other;
    if (!cfp_get(object->storage + 0x14, &held) || !cfp_get(object->storage + (writer ? 0x10 : 0x1c), &other))
        return false;
    *ready = !held && !other;
    return true;
}

static int print_rwlock_acquire(ROMlib_carbon_ppc_frame* call, bool writer, bool attempt)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 4))
        return 0;

    const unsigned pending = writer ? 0x1c : 0x18;
    const unsigned held = writer ? 0x14 : 0x10;
    const unsigned condition = writer ? 12 : 8;
    uint32_t ignored;
    bool ready = false;
    bool completed = true;
    if (attempt) {
        completed = print_rwlock_ready(&object, writer, &ready);
    }
    else {
        completed = print_sync_change(&object, pending, 1, &ignored);
        if (completed) {
            while ((completed = print_rwlock_ready(&object, writer, &ready)) && !ready)
                if (!(completed = print_sync_condition(&object, condition, 20)))
                    break;
            completed = print_sync_change(&object, pending, -1, &ignored) && completed;
        }
    }
    if (completed && ready)
        completed = print_sync_change(&object, held, 1, &ignored);
    return print_sync_mutex_method(&object, 20) && completed && (!attempt || print_result(call, ready));
}

static int print_rwlock_read_lock(ROMlib_carbon_ppc_frame* call)
{
    return print_rwlock_acquire(call, false, false);
}

static int print_rwlock_write_lock(ROMlib_carbon_ppc_frame* call)
{
    return print_rwlock_acquire(call, true, false);
}

static int print_rwlock_try_read(ROMlib_carbon_ppc_frame* call)
{
    return print_rwlock_acquire(call, false, true);
}

static int print_rwlock_try_write(ROMlib_carbon_ppc_frame* call)
{
    return print_rwlock_acquire(call, true, true);
}

static int print_rwlock_unlock(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 4))
        return 0;

    uint32_t readers, writers;
    bool released =
        cfp_get(object.storage + 0x10, &readers) && cfp_get(object.storage + 0x14, &writers) && (readers || writers);
    if (released) {
        uint32_t remaining;
        released = print_sync_change(&object, readers ? 0x10 : 0x14, -1, &remaining);
        if (released && !remaining) {
            uint32_t waiting_writers, waiting_readers;
            released =
                cfp_get(object.storage + 0x1c, &waiting_writers) && cfp_get(object.storage + 0x18, &waiting_readers);
            if (released && waiting_writers)
                released = print_sync_condition(&object, 12, 12);
            else if (released && !readers && waiting_readers)
                released = print_sync_condition(&object, 8, 12);
        }
    }
    return print_sync_mutex_method(&object, 20) && released;
}

static int print_thread_start(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 12))
        return 0;
    Byte* phase = ROMlib_carbon_try_guest_memory(object.storage + 4, 1, 1);
    const bool started = phase && !*phase;
    if (started)
        *phase = 1;
    uint32_t startup_mutex;
    return print_sync_mutex_method(&object, 20) && started && cfp_get(object.storage + 16, &startup_mutex) &&
           print_sync_method(startup_mutex, 12, &startup_mutex, 1, NULL);
}

static int print_thread_get_state(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 12))
        return 0;
    const Byte* phase = ROMlib_carbon_try_guest_memory(object.storage + 4, 1, 0);
    const uint32_t state = phase ? *phase : 0;
    return print_sync_mutex_method(&object, 20) && phase && print_result(call, state);
}

static int print_thread_get_id(ROMlib_carbon_ppc_frame* call)
{
    /* The base PMThread does not have a native thread ID. */
    return print_result(call, 0);
}

static int print_thread_join(ROMlib_carbon_ppc_frame* call)
{
    print_sync object;
    if (!print_sync_lock(&object, call->words[0], 12))
        return 0;
    const Byte* phase = ROMlib_carbon_try_guest_memory(object.storage + 4, 1, 0);
    bool completed = phase != NULL;
    while (completed && *phase != 2)
        completed = print_sync_condition(&object, 20, 20);
    uint32_t result;
    return print_sync_mutex_method(&object, 20) && completed && cfp_get(object.storage + 0x24, &result) &&
           print_result(call, result);
}

#endif
