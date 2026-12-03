/*+===================================================================
  File:      multiprocessing_sync.h

  Summary:   Implements CarbonLib synchronization and per-task storage.

  Classes:   None.

  Functions: ROMlib_carbon_mp_poll_timers, ROMlib_carbon_mp_sync_reset,
             ROMlib_carbon_mp_task_storage_reset.

  Origin:    CarbonLib 1.4 export table and Multiprocessing Services API.
===================================================================+*/
#ifndef ROMAW_CARBON_MULTIPROCESSING_SYNC_H
#define ROMAW_CARBON_MULTIPROCESSING_SYNC_H

#include "OSUtil.h"
#include "rsys/mman.h"
#include "synppc/ppc.h"

enum mp_sync_kind { mp_event_flags, mp_semaphore, mp_message_queue, mp_notification, mp_timer, mp_critical_region };

typedef struct mp_queue_message {
    struct mp_queue_message* next;
    uint32 words[3];
} mp_queue_message;

typedef struct mp_notification_action {
    uint32 target, words[3];
} mp_notification_action;

typedef struct mp_sync_object {
    struct mp_sync_object* next;
    const void* context;
    uint32 id;
    uint32 flags;
    uint32 maximum;
    enum mp_sync_kind kind;
    mp_queue_message *head, *tail, *reserved;
    uint32 reserve, available;
    mp_notification_action actions[3];
    mp_notification_action timer_action;
    uint64 deadline;
    uint32 owner;
    bool armed, preserve_timer, has_deadline;
} mp_sync_object;

typedef struct mp_task_value {
    struct mp_task_value* next;
    uint32 task, value;
} mp_task_value;

typedef struct mp_storage_index {
    struct mp_storage_index* next;
    const void* context;
    uint32 id;
    mp_task_value* values;
} mp_storage_index;

static mp_storage_index* mp_storage_indices;
static uint32 next_mp_storage_id = 0x4d530000;
static mp_sync_object* mp_sync_objects;
static unsigned armed_mp_timers;
static uint32 next_mp_sync_id = 0x4d500000;

enum { mp_deleted = -29295, mp_timeout = -29296, mp_invalid_id = -29299 };

static mp_sync_object** mp_sync_link(const void* context, uint32 id)
{
    mp_sync_object** link = &mp_sync_objects;
    while (*link && ((*link)->id != id || (*link)->context != context))
        link = &(*link)->next;
    return link;
}

static void mp_sync_remove(mp_sync_object** link)
{
    mp_sync_object* event = *link;
    *link = event->next;
    if (event->armed)
        --armed_mp_timers;
    for (mp_sync_object* object = mp_sync_objects; object; object = object->next) {
        if (object->context != event->context)
            continue;
        if (object->kind == mp_notification && event->kind < mp_notification &&
            object->actions[event->kind].target == event->id)
            object->actions[event->kind] = (mp_notification_action){0};
        if (object->kind == mp_timer && object->timer_action.target == event->id)
            object->timer_action = (mp_notification_action){0};
    }
    mp_queue_message* lists[] = {event->head, event->reserved};
    for (unsigned i = 0; i < NELEM(lists); ++i) {
        while (lists[i]) {
            mp_queue_message* message = lists[i];
            lists[i] = message->next;
            free(message);
        }
    }
    free(event);
}

static mp_storage_index** mp_storage_link(const void* context, uint32 id)
{
    mp_storage_index** link = &mp_storage_indices;
    while (*link && ((*link)->context != context || (*link)->id != id))
        link = &(*link)->next;
    return link;
}

static void mp_storage_remove(mp_storage_index** link)
{
    mp_storage_index* index = *link;
    *link = index->next;
    while (index->values) {
        mp_task_value* value = index->values;
        index->values = value->next;
        free(value);
    }
    free(index);
}

void ROMlib_carbon_mp_task_storage_reset(const void* context, uint32_t task)
{
    for (mp_storage_index* index = mp_storage_indices; index; index = index->next) {
        if (index->context != context)
            continue;
        mp_task_value** link = &index->values;
        while (*link && (*link)->task != task)
            link = &(*link)->next;
        if (*link) {
            mp_task_value* value = *link;
            *link = value->next;
            free(value);
        }
    }
}

void ROMlib_carbon_mp_sync_reset(const void* context)
{
    mp_storage_index** storage = &mp_storage_indices;
    while (*storage) {
        if ((*storage)->context == context)
            mp_storage_remove(storage);
        else
            storage = &(*storage)->next;
    }
    mp_sync_object** link = &mp_sync_objects;
    while (*link) {
        if ((*link)->context == context)
            mp_sync_remove(link);
        else
            link = &(*link)->next;
    }
}

static int mp_sync_result(ROMlib_carbon_ppc_frame* call, int32 status)
{
    call->words[0] = status;
    return 1;
}

static int mp_sync_fallback(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference(name, offset, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return mp_sync_result(call, mp_invalid_id);
}

static int carbon_MPRemoteCall(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPRemoteCall", 0x5e44, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32 procedure = call->words[0], argument = call->words[1];
    const uint8 context = call->words[2];
    call->words[0] = 0;
    /* The native scheduler runs each cooperative fiber in its owning
       process. Interrupt delivery requires the saved MP manager. */
    if (context > 1 || !procedure || !ROMlib_carbon_try_guest_memory(procedure, 8, 0))
        return 1;
    return cfp_callback(procedure, &argument, 1, &call->words[0]);
}

static int carbon_MPYield(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPYield", 0x565c, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    ROMlib_carbon_mp_yield(call->stack);
    return 1;
}

static int carbon_MPCurrentTaskID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPCurrentTaskID", 0x5688, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    call->words[0] = ROMlib_carbon_mp_current_task();
    return 1;
}

static int carbon_MPTaskIsPreemptive(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPTaskIsPreemptive", 0x5604, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    /* ROMAW schedules the native process and its Thread Manager fibers cooperatively. */
    return mp_sync_result(call, 0);
}

static int carbon_MPAllocateTaskStorageIndex(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPAllocateTaskStorageIndex", 0x56e0, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const void* context = ROMlib_carbon_mp_context();
    const uint32 address = call->words[0];
    void* output = address ? ROMlib_carbon_try_guest_memory(address, sizeof(uint32), 1) : NULL;
    if (!context || !output)
        return mp_sync_result(call, paramErr);
    if (next_mp_storage_id == UINT32_MAX)
        return mp_sync_result(call, memFullErr);

    mp_storage_index* index = malloc(sizeof *index);
    if (!index)
        return mp_sync_result(call, memFullErr);
    *index = (mp_storage_index){.next = mp_storage_indices, .context = context, .id = ++next_mp_storage_id};
    mp_storage_indices = index;
    const uint32 encoded = CL(index->id);
    memcpy(output, &encoded, sizeof encoded);
    return mp_sync_result(call, noErr);
}

static int carbon_MPDeallocateTaskStorageIndex(ROMlib_carbon_ppc_frame* call)
{
    mp_storage_index** link = mp_storage_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link)
        return mp_sync_fallback(call, "MPDeallocateTaskStorageIndex", 0x570c);
    mp_storage_remove(link);
    return mp_sync_result(call, noErr);
}

static mp_task_value** mp_storage_value_link(mp_storage_index* index, uint32 task)
{
    mp_task_value** link = &index->values;
    while (*link && (*link)->task != task)
        link = &(*link)->next;
    return link;
}

static int carbon_MPGetTaskStorageValue(ROMlib_carbon_ppc_frame* call)
{
    mp_storage_index* index = *mp_storage_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!index) {
        ROMlib_carbon_reference reference;
        if (mp_memory_reference("MPGetTaskStorageValue", 0x5764, &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        call->words[0] = 0;
        return 1;
    }
    mp_task_value* value = *mp_storage_value_link(index, ROMlib_carbon_mp_current_task());
    call->words[0] = value ? value->value : 0;
    return 1;
}

static int carbon_MPSetTaskStorageValue(ROMlib_carbon_ppc_frame* call)
{
    mp_storage_index* index = *mp_storage_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!index)
        return mp_sync_fallback(call, "MPSetTaskStorageValue", 0x5738);
    const uint32 task = ROMlib_carbon_mp_current_task();
    if (!task)
        return mp_sync_result(call, mp_invalid_id);

    const uint32 value = call->words[1];
    mp_task_value** link = mp_storage_value_link(index, task);
    if (*link) {
        if (!value) {
            mp_task_value* old = *link;
            *link = old->next;
            free(old);
        } else {
            (*link)->value = value;
        }
    } else if (value) {
        mp_task_value* entry = malloc(sizeof *entry);
        if (!entry)
            return mp_sync_result(call, memFullErr);
        *entry = (mp_task_value){.task = task, .value = value};
        *link = entry;
    }
    return mp_sync_result(call, noErr);
}

static int mp_sync_create(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset, uint32 address,
                          enum mp_sync_kind kind, uint32 maximum, uint32 initial)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference(name, offset, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const void* context = ROMlib_carbon_mp_context();
    void* output = address ? ROMlib_carbon_try_guest_memory(address, sizeof(uint32), 1) : NULL;
    if (!context || !output || (kind == mp_semaphore && (!maximum || initial > maximum)))
        return mp_sync_result(call, paramErr);
    if (next_mp_sync_id == UINT32_MAX)
        return mp_sync_result(call, memFullErr);

    mp_sync_object* object = malloc(sizeof *object);
    if (!object)
        return mp_sync_result(call, memFullErr);
    *object = (mp_sync_object){.next = mp_sync_objects, .context = context, .id = ++next_mp_sync_id,
                               .flags = initial, .maximum = maximum, .kind = kind};
    mp_sync_objects = object;
    const uint32 encoded = CL(object->id);
    memcpy(output, &encoded, sizeof encoded);
    return mp_sync_result(call, noErr);
}

static int carbon_MPCreateEvent(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateEvent", 0x59cc, call->words[0], mp_event_flags, 0, 0);
}

static int carbon_MPCreateSemaphore(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateSemaphore", 0x586c, call->words[2], mp_semaphore, call->words[0], call->words[1]);
}

static int carbon_MPDeleteEvent(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_event_flags)
        return mp_sync_fallback(call, "MPDeleteEvent", 0x59f8);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static int carbon_MPSetEvent(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* event = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!event || event->kind != mp_event_flags)
        return mp_sync_fallback(call, "MPSetEvent", 0x5a24);
    event->flags |= call->words[1];
    return mp_sync_result(call, noErr);
}

static uint64 mp_duration_ticks(int32 duration)
{
    if (duration == INT32_MAX)
        return UINT64_MAX;
    /* Positive durations are in milliseconds, negative ones in microseconds. */
    return duration < 0 ? (uint64)(-(int64)duration) * 25 : (uint64)duration * 25000;
}

static int32 mp_sync_wait(const void* context, uint32 id, int32 duration, uint32 owner, uint32 stack, mp_sync_object** result)
{
    mp_sync_object* object;
    const uint64 start = ROMlib_ppc_clock_ticks();
    const uint64 limit = mp_duration_ticks(duration);
    for (;;) {
        ROMlib_carbon_mp_poll_timers(context);
        object = *mp_sync_link(context, id);
        if (!object)
            return mp_deleted;
        if (owner ? !object->owner || object->owner == owner : object->flags != 0)
            break;
        if (limit != UINT64_MAX && ROMlib_ppc_clock_ticks() - start >= limit)
            return mp_timeout;
        const int handoff = ROMlib_carbon_mp_yield(stack);
        if (handoff < 0)
            return mp_deleted;
        if (!handoff)
            Delay(1, NULL);
    }
    *result = object;
    return noErr;
}

static int carbon_MPWaitForEvent(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    const uint32 id = call->words[0], address = call->words[1];
    mp_sync_object* event = *mp_sync_link(context, id);
    if (!event || event->kind != mp_event_flags)
        return mp_sync_fallback(call, "MPWaitForEvent", 0x5a50);
    if (address && !ROMlib_carbon_try_guest_memory(address, sizeof(uint32), 1))
        return mp_sync_result(call, paramErr);

    const int32 duration = call->words[2];
    const int32 status = mp_sync_wait(context, id, duration, 0, call->stack, &event);
    if (status)
        return mp_sync_result(call, status);
    if (address) {
        void* output = ROMlib_carbon_try_guest_memory(address, sizeof(uint32), 1);
        if (!output)
            return mp_sync_result(call, paramErr);
        const uint32 encoded = CL(event->flags);
        memcpy(output, &encoded, sizeof encoded);
    }
    event->flags = 0;
    return mp_sync_result(call, noErr);
}

static int carbon_MPDeleteSemaphore(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_semaphore)
        return mp_sync_fallback(call, "MPDeleteSemaphore", 0x5898);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static int carbon_MPSignalSemaphore(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* semaphore = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!semaphore || semaphore->kind != mp_semaphore)
        return mp_sync_fallback(call, "MPSignalSemaphore", 0x58c4);
    if (semaphore->flags < semaphore->maximum)
        ++semaphore->flags;
    return mp_sync_result(call, noErr);
}

static int carbon_MPWaitOnSemaphore(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    const uint32 id = call->words[0];
    mp_sync_object* semaphore = *mp_sync_link(context, id);
    if (!semaphore || semaphore->kind != mp_semaphore)
        return mp_sync_fallback(call, "MPWaitOnSemaphore", 0x58f0);
    const int32 status = mp_sync_wait(context, id, (int32)call->words[1], 0, call->stack, &semaphore);
    if (!status)
        --semaphore->flags;
    return mp_sync_result(call, status);
}

static int carbon_MPCreateQueue(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateQueue", 0x5790, call->words[0], mp_message_queue, 0, 0);
}

static int carbon_MPDeleteQueue(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_message_queue)
        return mp_sync_fallback(call, "MPDeleteQueue", 0x57bc);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static uint32 mp_queue_message_limit(void)
{
    return ROMlib_guest_memory_size / sizeof(mp_queue_message);
}

static int carbon_MPNotifyQueue(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* queue = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!queue || queue->kind != mp_message_queue)
        return mp_sync_fallback(call, "MPNotifyQueue", 0x57e8);
    if (queue->flags >= mp_queue_message_limit())
        return mp_sync_result(call, memFullErr);
    mp_queue_message* message = queue->reserved;
    if (message) {
        queue->reserved = message->next;
        --queue->available;
    }
    else {
        message = malloc(sizeof *message);
        if (!message)
            return mp_sync_result(call, memFullErr);
    }
    message->next = NULL;
    memcpy(message->words, call->words + 1, sizeof message->words);
    if (queue->tail)
        queue->tail->next = message;
    else
        queue->head = message;
    queue->tail = message;
    ++queue->flags;
    return mp_sync_result(call, noErr);
}

int32_t ROMlib_carbon_mp_post_queue(const void* context, uint32_t id, uint32_t first, uint32_t second, uint32_t status)
{
    mp_sync_object* queue = *mp_sync_link(context, id);
    if (!queue || queue->kind != mp_message_queue)
        return mp_invalid_id;
    ROMlib_carbon_ppc_frame call = {.words = {id, first, second, status}};
    return carbon_MPNotifyQueue(&call) ? (int32_t)call.words[0] : mp_invalid_id;
}

static int carbon_MPCreateTask(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPCreateTask", 0x5580, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    const uint32_t queue_id = call->words[3];
    mp_sync_object* queue = *mp_sync_link(ROMlib_carbon_mp_context(), queue_id);
    if ((queue_id && (!queue || queue->kind != mp_message_queue)) || call->words[6]) {
        if (ROMlib_carbon_probe_reference("CarbonLib", "MPCreateTask", &reference))
            return ROMlib_carbon_invoke_frame(reference.function, call);
        return mp_sync_result(call, queue_id ? mp_invalid_id : paramErr);
    }
    return mp_sync_result(call, ROMlib_carbon_mp_create_task(call->words));
}

static int carbon_MPSetTaskWeight(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result =
        ROMlib_carbon_mp_task_query("MPSetTaskWeight", call->words[0], call->words[1], 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPSetTaskWeight", 0x55d8) : mp_sync_result(call, result);
}

static int carbon_MPSetTaskType(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result =
        ROMlib_carbon_mp_task_query("MPSetTaskType", call->words[0], call->words[1], 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPSetTaskType", 0x56b4) : mp_sync_result(call, result);
}

static int carbon_MPExtractTaskState(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result = ROMlib_carbon_mp_task_query("MPExtractTaskState", call->words[0], call->words[1],
                                                       call->words[2], call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPExtractTaskState", 0x5d94) : mp_sync_result(call, result);
}

static int carbon_MPSetTaskState(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result = ROMlib_carbon_mp_task_query("MPSetTaskState", call->words[0], call->words[1],
                                                       call->words[2], call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPSetTaskState", 0x5dc0) : mp_sync_result(call, result);
}

static int carbon_MPTerminateTask(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result = ROMlib_carbon_mp_terminate_task(call->words[0], call->words[1], call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPTerminateTask", 0x55ac) : mp_sync_result(call, result);
}

static int carbon_MPExit(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result = ROMlib_carbon_mp_terminate_task(ROMlib_carbon_mp_current_task(), call->words[0], call->stack);
    ROMlib_carbon_reference reference;
    if (result == mp_invalid_id && mp_memory_reference("MPExit", 0x5630, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);
    return 1;
}

static int carbon_MPSetExceptionHandler(ROMlib_carbon_ppc_frame* call)
{
    if (call->words[1]) {
        const mp_sync_object* queue = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[1]);
        if (!queue || queue->kind != mp_message_queue)
            return mp_sync_fallback(call, "MPSetExceptionHandler", 0x5d10);
    }
    const int32_t result =
        ROMlib_carbon_mp_task_query("MPSetExceptionHandler", call->words[0], call->words[1], 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPSetExceptionHandler", 0x5d10) :
                                     mp_sync_result(call, result);
}

static int carbon_MPRegisterDebugger(ROMlib_carbon_ppc_frame* call)
{
    const mp_sync_object* queue = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!queue || queue->kind != mp_message_queue)
        return mp_sync_fallback(call, "MPRegisterDebugger", 0x5dec);
    return mp_sync_result(call,
                          ROMlib_carbon_mp_task_query("MPRegisterDebugger", call->words[0], call->words[1], 0, call->stack));
}

static int carbon_MPUnregisterDebugger(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result = ROMlib_carbon_mp_task_query("MPUnregisterDebugger", call->words[0], 0, 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPUnregisterDebugger", 0x5e18) :
                                     mp_sync_result(call, result);
}

static int carbon_MPThrowException(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result =
        ROMlib_carbon_mp_task_query("MPThrowException", call->words[0], call->words[1], 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPThrowException", 0x5d3c) : mp_sync_result(call, result);
}

static int carbon_MPDisposeTaskException(ROMlib_carbon_ppc_frame* call)
{
    const int32_t result =
        ROMlib_carbon_mp_task_query("MPDisposeTaskException", call->words[0], call->words[1], 0, call->stack);
    return result == mp_invalid_id ? mp_sync_fallback(call, "MPDisposeTaskException", 0x5d68) :
                                     mp_sync_result(call, result);
}

static bool mp_queue_outputs(const uint32 addresses[3], void* outputs[3])
{
    for (unsigned i = 0; i < 3; ++i) {
        outputs[i] = addresses[i] ? ROMlib_carbon_try_guest_memory(addresses[i], sizeof(uint32), 1) : NULL;
        if (addresses[i] && !outputs[i])
            return false;
    }
    return true;
}

static int carbon_MPWaitOnQueue(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    const uint32 id = call->words[0];
    mp_sync_object* queue = *mp_sync_link(context, id);
    if (!queue || queue->kind != mp_message_queue)
        return mp_sync_fallback(call, "MPWaitOnQueue", 0x5814);

    const uint32 addresses[] = {call->words[1], call->words[2], call->words[3]};
    void* outputs[3];
    if (!mp_queue_outputs(addresses, outputs))
        return mp_sync_result(call, paramErr);
    const int32 status = mp_sync_wait(context, id, (int32)call->words[4], 0, call->stack, &queue);
    if (status)
        return mp_sync_result(call, status);
    if (!mp_queue_outputs(addresses, outputs))
        return mp_sync_result(call, paramErr);

    mp_queue_message* message = queue->head;
    for (unsigned i = 0; i < 3; ++i) {
        const uint32 encoded = CL(message->words[i]);
        if (outputs[i])
            memcpy(outputs[i], &encoded, sizeof encoded);
    }
    queue->head = message->next;
    if (!queue->head)
        queue->tail = NULL;
    --queue->flags;
    if (queue->available < queue->reserve) {
        message->next = queue->reserved;
        queue->reserved = message;
        ++queue->available;
    }
    else
        free(message);
    return mp_sync_result(call, noErr);
}

static int carbon_MPSetQueueReserve(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* queue = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!queue || queue->kind != mp_message_queue)
        return mp_sync_fallback(call, "MPSetQueueReserve", 0x5840);

    const uint32 requested = call->words[1];
    /* A guest queue cannot reserve more backing storage than guest RAM. */
    if ((uint64)requested + queue->flags > mp_queue_message_limit())
        return mp_sync_result(call, memFullErr);
    mp_queue_message* pending = NULL;
    uint32 available = queue->available;
    while (available < requested) {
        mp_queue_message* message = malloc(sizeof *message);
        if (!message) {
            while (pending) {
                message = pending;
                pending = pending->next;
                free(message);
            }
            return mp_sync_result(call, memFullErr);
        }
        message->next = pending;
        pending = message;
        ++available;
    }
    while (pending) {
        mp_queue_message* message = pending;
        pending = pending->next;
        message->next = queue->reserved;
        queue->reserved = message;
    }
    while (available > requested) {
        mp_queue_message* message = queue->reserved;
        queue->reserved = message->next;
        free(message);
        --available;
    }
    queue->available = available;
    queue->reserve = requested;
    return mp_sync_result(call, noErr);
}

static int carbon_MPCreateNotification(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateNotification", 0x5a7c, call->words[0], mp_notification, 0, 0);
}

static int carbon_MPDeleteNotification(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_notification)
        return mp_sync_fallback(call, "MPDeleteNotification", 0x5aa8);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static int carbon_MPModifyNotification(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    mp_sync_object* notification = *mp_sync_link(context, call->words[0]);
    if (!notification || notification->kind != mp_notification)
        return mp_sync_fallback(call, "MPModifyNotification", 0x5ad4);
    const mp_sync_object* target = *mp_sync_link(context, call->words[1]);
    if (!target || target->kind >= mp_notification)
        return mp_sync_result(call, mp_invalid_id);

    mp_notification_action* action = &notification->actions[target->kind];
    action->target = target->id;
    memcpy(action->words, call->words + 2, sizeof action->words);
    return mp_sync_result(call, noErr);
}

static int carbon_MPModifyNotificationParameters(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* notification = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!notification || notification->kind != mp_notification)
        return mp_sync_fallback(call, "MPModifyNotificationParameters", 0x5b00);
    enum mp_sync_kind kind;
    switch (call->words[1]) {
    case 4: kind = mp_message_queue; break;
    case 5: kind = mp_semaphore; break;
    case 9: kind = mp_event_flags; break;
    default: return mp_sync_result(call, mp_invalid_id);
    }
    mp_notification_action* action = &notification->actions[kind];
    if (!action->target)
        return mp_sync_result(call, mp_invalid_id);
    memcpy(action->words, call->words + 2, sizeof action->words);
    return mp_sync_result(call, noErr);
}

static int carbon_MPCauseNotification(ROMlib_carbon_ppc_frame* call)
{
    const mp_sync_object* notification = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!notification || notification->kind != mp_notification)
        return mp_sync_fallback(call, "MPCauseNotification", 0x5b2c);

    static const ROMlib_carbon_frame_entry signal[] = {
        [mp_event_flags] = carbon_MPSetEvent,
        [mp_semaphore] = carbon_MPSignalSemaphore,
        [mp_message_queue] = carbon_MPNotifyQueue,
    };
    int32 status = noErr;
    for (unsigned i = 0; i < NELEM(signal); ++i) {
        const mp_notification_action* action = &notification->actions[i];
        if (!action->target)
            continue;
        ROMlib_carbon_ppc_frame arguments = *call;
        arguments.words[0] = action->target;
        memcpy(arguments.words + 1, action->words, sizeof action->words);
        if (!signal[i](&arguments))
            return 0;
        if (!status)
            status = arguments.words[0];
    }
    return mp_sync_result(call, status);
}

static int carbon_MPCreateTimer(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateTimer", 0x5b84, call->words[0], mp_timer, 0, 0);
}

static int carbon_MPDeleteTimer(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_timer)
        return mp_sync_fallback(call, "MPDeleteTimer", 0x5bb0);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static int carbon_MPSetTimerNotify(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    mp_sync_object* timer = *mp_sync_link(context, call->words[0]);
    if (!timer || timer->kind != mp_timer)
        return mp_sync_fallback(call, "MPSetTimerNotify", 0x5bdc);
    const mp_sync_object* target = *mp_sync_link(context, call->words[1]);
    if (call->words[1] && (!target || target->kind >= mp_timer))
        return mp_sync_result(call, mp_invalid_id);
    timer->timer_action.target = call->words[1];
    memcpy(timer->timer_action.words, call->words + 2, sizeof timer->timer_action.words);
    return mp_sync_result(call, noErr);
}

static int carbon_MPArmTimer(ROMlib_carbon_ppc_frame* call)
{
    enum { preserve = 1, delta = 2, duration = 4 };
    mp_sync_object* timer = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!timer || timer->kind != mp_timer)
        return mp_sync_fallback(call, "MPArmTimer", 0x5c08);
    const uint32 address = call->words[1], options = call->words[2];
    const void* input = address ? ROMlib_carbon_try_guest_memory(address, options & duration ? 4 : 8, 0) : NULL;
    if (!input || (options & ~(preserve | delta | duration)))
        return mp_sync_result(call, paramErr);

    uint32 words[2] = {0};
    memcpy(words, input, options & duration ? 4 : 8);
    uint64 deadline = (uint64)CL(words[0]) << 32 | CL(words[1]);
    if (options & duration)
        deadline = mp_duration_ticks((int32)CL(words[0]));
    if (options & (delta | duration)) {
        const uint64 base =
            (options & delta) && timer->has_deadline ? timer->deadline : ROMlib_ppc_clock_ticks();
        deadline = deadline > UINT64_MAX - base ? UINT64_MAX : deadline + base;
    }
    timer->deadline = deadline;
    timer->has_deadline = true;
    timer->preserve_timer = (options & preserve) != 0;
    if (!timer->armed) {
        timer->armed = true;
        ++armed_mp_timers;
    }
    return mp_sync_result(call, noErr);
}

static int carbon_MPCancelTimer(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* timer = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!timer || timer->kind != mp_timer)
        return mp_sync_fallback(call, "MPCancelTimer", 0x5c34);
    if (!timer->armed)
        return mp_sync_result(call, -29298);
    const uint32 address = call->words[1];
    if (address) {
        void* output = ROMlib_carbon_try_guest_memory(address, 8, 1);
        if (!output)
            return mp_sync_result(call, paramErr);
        const uint64 now = ROMlib_ppc_clock_ticks();
        const uint64 remaining = timer->deadline > now ? timer->deadline - now : 0;
        const uint32 words[] = {CL((uint32)(remaining >> 32)), CL((uint32)remaining)};
        memcpy(output, words, sizeof words);
    }
    timer->armed = false;
    --armed_mp_timers;
    return mp_sync_result(call, noErr);
}

void ROMlib_carbon_mp_poll_timers(const void* context)
{
    if (!armed_mp_timers)
        return;
    const uint64 now = ROMlib_ppc_clock_ticks();
    mp_sync_object** link = &mp_sync_objects;
    while (*link) {
        mp_sync_object* timer = *link;
        if (timer->context != context || !timer->armed || timer->deadline > now) {
            link = &timer->next;
            continue;
        }
        const mp_notification_action action = timer->timer_action;
        timer->armed = false;
        --armed_mp_timers;
        if (timer->preserve_timer)
            link = &timer->next;
        else
            mp_sync_remove(link);

        const mp_sync_object* target = *mp_sync_link(context, action.target);
        if (!target)
            continue;
        static const ROMlib_carbon_frame_entry signal[] = {
            carbon_MPSetEvent, carbon_MPSignalSemaphore, carbon_MPNotifyQueue, carbon_MPCauseNotification,
        };
        ROMlib_carbon_ppc_frame args = {.words = {action.target, action.words[0], action.words[1], action.words[2]}};
        if (target->kind < mp_timer)
            signal[target->kind](&args);
    }
}

static int carbon_MPDelayUntil(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference reference;
    if (mp_memory_reference("MPDelayUntil", 0x5b58, &reference))
        return ROMlib_carbon_invoke_frame(reference.function, call);

    const uint32_t address = call->words[0];
    const void* input = address ? ROMlib_carbon_try_guest_memory(address, 8, 0) : NULL;
    if (!input) {
        call->words[0] = paramErr;
        return 1;
    }
    uint32_t words[2];
    memcpy(words, input, sizeof words);
    const uint64_t deadline = (uint64_t)CL(words[0]) << 32 | CL(words[1]);
    const void* context = ROMlib_carbon_mp_context();
    for (;;) {
        ROMlib_carbon_mp_poll_timers(context);
        const uint64_t now = ROMlib_ppc_clock_ticks();
        if (now >= deadline)
            break;
        uint64_t next = deadline;
        if (armed_mp_timers) {
            for (const mp_sync_object* timer = mp_sync_objects; timer; timer = timer->next)
                if (timer->context == context && timer->armed && timer->deadline < next)
                    next = timer->deadline;
        }
        if (next <= now)
            continue;
        /* Wake for the earlier of the caller's deadline and any armed timer. */
        enum { timebase_ticks_per_second = 25000000 };
        const uint64_t remaining = next - now;
        const uint64_t ticks = remaining > timebase_ticks_per_second ? 60 :
                               (remaining * 60 + timebase_ticks_per_second - 1) / timebase_ticks_per_second;
        const int handoff = ROMlib_carbon_mp_yield(call->stack);
        if (handoff < 0) {
            call->words[0] = mp_deleted;
            return 1;
        }
        if (!handoff)
            Delay((LONGINT)ticks, NULL);
    }
    call->words[0] = noErr;
    return 1;
}

static int carbon_MPCreateCriticalRegion(ROMlib_carbon_ppc_frame* call)
{
    return mp_sync_create(call, "MPCreateCriticalRegion", 0x591c, call->words[0], mp_critical_region, 0, 0);
}

static int carbon_MPDeleteCriticalRegion(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object** link = mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!*link || (*link)->kind != mp_critical_region)
        return mp_sync_fallback(call, "MPDeleteCriticalRegion", 0x5948);
    mp_sync_remove(link);
    return mp_sync_result(call, noErr);
}

static int carbon_MPEnterCriticalRegion(ROMlib_carbon_ppc_frame* call)
{
    const void* context = ROMlib_carbon_mp_context();
    const uint32 id = call->words[0];
    mp_sync_object* region = *mp_sync_link(context, id);
    if (!region || region->kind != mp_critical_region)
        return mp_sync_fallback(call, "MPEnterCriticalRegion", 0x5974);
    const uint32 owner = ROMlib_carbon_mp_current_task();
    const int32 status = mp_sync_wait(context, id, (int32)call->words[1], owner, call->stack, &region);
    if (status)
        return mp_sync_result(call, status);
    if (region->flags == UINT32_MAX)
        return mp_sync_result(call, -29298);
    region->owner = owner;
    ++region->flags;
    return mp_sync_result(call, noErr);
}

static int carbon_MPExitCriticalRegion(ROMlib_carbon_ppc_frame* call)
{
    mp_sync_object* region = *mp_sync_link(ROMlib_carbon_mp_context(), call->words[0]);
    if (!region || region->kind != mp_critical_region)
        return mp_sync_fallback(call, "MPExitCriticalRegion", 0x59a0);
    if (!region->flags || region->owner != ROMlib_carbon_mp_current_task())
        return mp_sync_result(call, -29298);
    if (--region->flags == 0)
        region->owner = 0;
    return mp_sync_result(call, noErr);
}

#endif
