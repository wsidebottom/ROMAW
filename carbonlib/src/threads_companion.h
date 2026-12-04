/*+===================================================================
  File:      threads_companion.h

  Summary:   Native handlers for System 9 Thread Manager companion records.

  Classes:   None.

  Functions: Private PowerPC saved_frame handlers.

  Origin:    Local System 9 ThreadsLib disassembly and transition vectors.

  Copyright and Legal notices: See COPYING.
===================================================================+*/

#ifndef ROMAW_CARBON_THREADS_COMPANION_H
#define ROMAW_CARBON_THREADS_COMPANION_H

enum {
    thread_classic_bad_task = -619,
    thread_classic_bad_thread = -618,
    thread_classic_disabled = -616,
};

static int thread_classic_reference(const char* name, uint32 offset, ROMlib_carbon_ppc_frame* call,
                                    ROMlib_carbon_reference* ref)
{
    if (!ROMlib_carbon_load_reference("ThreadsLib", name, ref))
        return 0;
    if (ref->code_offset == offset && ref->code_size == 0x3b40 && ref->toc && ref->toc_offset == 0x54 &&
        ref->toc_size == 0x170)
        return 1;
    return ROMlib_carbon_invoke_frame(ref->function, call) ? 2 : 0;
}

static int thread_classic_result(ROMlib_carbon_ppc_frame* call, int32 result)
{
    call->words[0] = result;
    return 1;
}

static bool thread_classic_current_task(uint32* task)
{
    uint32 globals;
    *task = 0;
    return cfp_get(0xbf0, &globals) && (!globals || cfp_get(globals + 8, task));
}

static bool thread_classic_task_status(uint32 task, int32* status)
{
    *status = thread_classic_bad_task;
    if (!task)
        return true;
    const void* record = ROMlib_carbon_try_guest_memory(task, 0xc2, 0);
    if (!record)
        return true;
    uint32 tag, current, disabled;
    if (!thread_classic_current_task(&current) || !cfp_get(task, &tag))
        return false;
    if (current == task) {
        if (!cfp_get(task + 0xbe, &disabled))
            return false;
        if (disabled == 1) {
            *status = thread_classic_disabled;
            return true;
        }
    }
    if (tag == TICK("sdht"))
        *status = noErr;
    return true;
}

static bool thread_classic_lookup(const ROMlib_carbon_reference* ref, uint32 task, uint32 id, uint32* thread,
                                  int32* status)
{
    if (!thread_classic_task_status(task, status))
        return false;
    if (*status)
        return true;
    const uint32 find[] = {id, task};
    if (!cfp_private(ref, 0x78c, find, NELEM(find), thread))
        return false;
    if (!*thread)
        *status = thread_classic_bad_thread;
    return true;
}

typedef enum { thread_classic_resume, thread_classic_suspend, thread_classic_terminate } thread_classic_operation;

static int thread_classic_change(ROMlib_carbon_ppc_frame* call, const char* name, uint32 offset,
                                 thread_classic_operation operation)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference(name, offset, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 task = call->words[0], id = call->words[1];
    uint32 thread, head;
    int32 status;
    if (!thread_classic_lookup(&ref, task, id, &thread, &status))
        return 0;
    if (status)
        return thread_classic_result(call, status);

    uint16 state, critical;
    Byte* suspended = ROMlib_carbon_try_guest_memory(thread + 0x46, 1, 1);
    if (!suspended || !toolbox_utils_read_half(thread + 0x10, &state) || !cfp_get(thread, &head))
        return 0;
    const uint32 ready = task + 4, stopped = task + 0xc;
    if (operation == thread_classic_resume) {
        if (!*suspended)
            return thread_classic_result(call, thread_classic_bad_task);
        *suspended = 0;
    }
    else if (operation == thread_classic_suspend) {
        uint32 first;
        if (!cfp_get(ready, &first))
            return 0;
        if (thread == task + 0x4c || (state == 2 && first == ready))
            return thread_classic_result(call, thread_classic_bad_task);
        *suspended = 1;
        if (state)
            return thread_classic_result(call, noErr);
    }
    else if (thread == task + 0x4c || state == 2)
        return thread_classic_result(call, thread_classic_bad_task);

    if (!toolbox_utils_read_half(task + 0xa0, &critical) || !toolbox_utils_write_half(task + 0xa0, critical + 1))
        return 0;
    const uint32 unlink[] = {thread, task};
    bool ok =
        (operation == thread_classic_terminate && !head) || cfp_private(&ref, 0x32b0, unlink, NELEM(unlink), NULL);
    if (ok && operation != thread_classic_terminate) {
        const bool suspending = operation == thread_classic_suspend;
        const uint32 enqueue[] = {thread, suspending ? stopped : ready};
        ok = toolbox_utils_write_half(thread + 0x10, suspending) &&
             cfp_private(&ref, 0x34fc, enqueue, NELEM(enqueue), NULL);
    }
    const bool left =
        toolbox_utils_read_half(task + 0xa0, &critical) && toolbox_utils_write_half(task + 0xa0, critical - 1);
    if (ok && left && operation == thread_classic_terminate)
        ok = cfp_private(&ref, 0xe60, unlink, NELEM(unlink), NULL);
    return ok && left && thread_classic_result(call, noErr);
}

static int carbon_thread_classic_ResumeThread(ROMlib_carbon_ppc_frame* call)
{
    return thread_classic_change(call, "ResumeThread", 0x2634, thread_classic_resume);
}

static int carbon_thread_classic_SuspendThread(ROMlib_carbon_ppc_frame* call)
{
    return thread_classic_change(call, "SuspendThread", 0x2764, thread_classic_suspend);
}

static int carbon_thread_classic_TerminateThread(ROMlib_carbon_ppc_frame* call)
{
    return thread_classic_change(call, "TerminateThread", 0x28d0, thread_classic_terminate);
}

static int carbon_thread_classic_GetThreadInformation(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("GetThreadInformation", 0x2a1c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 task = call->words[0], output = call->words[2];
    uint32 thread;
    int32 status;
    if (!thread_classic_lookup(&ref, task, call->words[1], &thread, &status))
        return 0;
    if (status)
        return thread_classic_result(call, status);
    if (!output || !ROMlib_carbon_try_guest_memory(output, 50, 1))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    static const Byte fields[][2] = {
        {0, 0x50}, {8, 0x34}, {12, 0x30}, {18, 0x0c}, {22, 0x48}, {30, 0x4c}, {34, 0x28}, {38, 0x18}, {42, 0x20},
    };
    uint16 state;
    uint32 shared;
    if (!toolbox_utils_read_half(thread + 0x10, &state) || !cfp_get(task + 0x34, &shared))
        return 0;
    for (unsigned i = 0; i < NELEM(fields); ++i) {
        uint32 value;
        if (!cfp_get(thread + fields[i][1], &value) || !cfp_write(output + fields[i][0], value))
            return 0;
    }
    return cfp_write(output + 4, 0) && toolbox_utils_write_half(output + 16, state) && cfp_write(output + 26, 0) &&
           cfp_write(output + 46, shared) && thread_classic_result(call, noErr);
}

static int carbon_thread_classic_SetDebugProcsGivenTaskRef(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("SetDebugProcsGivenTaskRef", 0x325c, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 task = call->words[0];
    int32 status;
    if (!thread_classic_task_status(task, &status))
        return 0;
    if (status)
        return thread_classic_result(call, status);
    return cfp_write(task + 0xb2, call->words[1]) && cfp_write(task + 0xb6, call->words[2]) &&
           cfp_write(task + 0xba, call->words[3]) && thread_classic_result(call, noErr);
}

static int carbon_thread_classic_GetThreadTaskRefGivenProcID(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("GetThreadTaskRefGivenProcID", 0x2384, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 output = call->words[1];
    if (!output || !ROMlib_carbon_try_guest_memory(output, 4, 1))
        return ROMlib_carbon_invoke_frame(ref.function, call);

    uint32 globals = 0, status;
    const uint32 read[] = {call->words[0], 0xbf0, 4, US_TO_SYN68K(&globals), 1};
    if (!cfp_write(output, 0) ||
        !cfp_import(&ref, 0x39f4, "PrivateInterfaceLib", "ReadWriteProcessMemory", read, NELEM(read), &status))
        return 0;
    if (status)
        return thread_classic_result(call, (int32)status);
    uint32 task = 0;
    int32 validation;
    if (globals && !cfp_get(CL(globals) + 8, &task))
        return 0;
    return cfp_write(output, task) && thread_classic_task_status(task, &validation) &&
           thread_classic_result(call, validation);
}

static int carbon_thread_classic_GetThreadsInContext(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("GetThreadsInContext", 0x2478, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    const uint32 task = call->words[0], output = call->words[1];
    int32 status;
    if (!thread_classic_task_status(task, &status))
        return 0;
    if (status)
        return thread_classic_result(call, status);
    uint32 cursor, head, next = 0, empty = 0;
    if (!output || !cfp_get(output, &cursor))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!cursor || cursor == UINT32_MAX || cursor == UINT32_MAX - 1) {
        head = task + (!cursor ? 0x14 : cursor == UINT32_MAX ? 4 : 0xc);
        empty = cursor - 1;
        if (cursor == UINT32_MAX - 1)
            empty = 0;
    }
    else {
        uint16 state;
        if (!toolbox_utils_read_half(cursor + 0x10, &state))
            return 0;
        if (state == 2) {
            head = task + 4;
            empty = UINT32_MAX - 1;
        }
        else {
            head = task + (state == 1 ? 0xc : 4);
            if (!cfp_get(cursor, &next))
                return 0;
            if (next != head)
                return cfp_write(output, next) && thread_classic_result(call, noErr);
            if (state)
                return cfp_write(output, 0) && thread_classic_result(call, noErr);
            head = task + 0xc;
        }
    }
    if (!cfp_get(head, &next))
        return 0;
    return cfp_write(output, next == head ? empty : next) && thread_classic_result(call, noErr);
}

static int carbon_thread_classic_ReadWriteThreadRegisters(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("ReadWriteThreadRegisters", 0x2b48, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    const uint32 task = call->words[0];
    uint32 thread;
    int32 status;
    if (!thread_classic_lookup(&ref, task, call->words[1], &thread, &status))
        return 0;
    if (status)
        return thread_classic_result(call, status);
    if (!(Byte)call->words[3])
        return thread_classic_result(call, paramErr);
    uint16 state;
    if (!toolbox_utils_read_half(thread + 0x10, &state))
        return 0;
    if (state > 1)
        return thread_classic_result(call, thread_classic_bad_task);

    const uint32 output = call->words[2], output_flag = call->words[4];
    uint32 saved, capabilities;
    if (!cfp_get(thread + 0x14, &saved) || !cfp_get(task + 0xca, &capabilities))
        return 0;
    const Byte* saved_frame = saved ? ROMlib_carbon_try_guest_memory(saved, capabilities & 2 ? 0x290 : 0x1b4, 0) : NULL;
    Byte* record = output ? ROMlib_carbon_try_guest_memory(output, 0x460, 1) : NULL;
    Byte* flag = output_flag ? ROMlib_carbon_try_guest_memory(output_flag, 1, 1) : NULL;
    if (!saved_frame || !record || !flag)
        return ROMlib_carbon_invoke_frame(ref.function, call);

    static const Byte control[][2] = {{0, 0x44}, {8, 0x4c}, {0x18, 0x54}, {0x1c, 0x58}};
    Byte image[0x460] = {0};
    for (unsigned i = 0; i < NELEM(control); ++i)
        memcpy(image + control[i][0], saved_frame + control[i][1], 4);
    for (unsigned i = 0; i < 5; ++i)
        memcpy(image + 0x4c + 8 * i, saved_frame + 0x5c + 8 * i, 4);
    for (unsigned i = 0; i < 19; ++i)
        memcpy(image + 0xac + 8 * i, saved_frame + 0x84 + 8 * i, 4);
    memcpy(image + 0x1b4, saved_frame + 0x11c, 18 * 8);
    memcpy(image + 0x244, saved_frame + 0x1b0, 4);
    if (capabilities & 2)
        memcpy(image + 0x38c, saved_frame + 0x1bc, 0xd4);
    memcpy(record, image, sizeof image);
    *flag = 1;
    return thread_classic_result(call, noErr);
}

static int carbon_thread_classic_CleanupThreadsPowerPC(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("CleanupThreadsPowerPC", 0x134, call, &ref);
    if (disposition != 1)
        return disposition == 2;
    uint32 task;
    if (!thread_classic_current_task(&task))
        return 0;
    if (!task)
        return thread_classic_result(call, noErr);
    uint32 owner, disabled, managed;
    if (!cfp_get(task + 0x9c, &owner))
        return 0;
    const uint32 process[] = {0, CL(owner)};
    const uint32 psn = US_TO_SYN68K(process);
    if (!cfp_import(&ref, 0x39dc, "PrivateInterfaceLib", "GetProcessThreadMgrOptions", &psn, 1, &managed) ||
        !cfp_get(task + 0xbe, &disabled))
        return 0;
    if (disabled || managed != 1)
        return thread_classic_result(call, noErr);

    for (unsigned i = 0; i < 5; ++i) {
        const uint32 queue = task + 4 + i * 8;
        if (!cfp_private(&ref, 0x3314, &queue, 1, NULL))
            return 0;
    }
    return cfp_write(task + 0xbe, 0) && cfp_write(task, TICK("thds")) && cfp_write(task + 0x48, 100) &&
           thread_classic_result(call, noErr);
}

static int carbon_thread_classic_CreateThreadPoolExtended(ROMlib_carbon_ppc_frame* call)
{
    ROMlib_carbon_reference ref;
    const int disposition = thread_classic_reference("CreateThreadPoolExtended", 0x438, call, &ref);
    if (disposition != 1)
        return disposition == 2;

    uint32 task, disabled;
    if (!thread_classic_current_task(&task) || !task || !cfp_get(task + 0xbe, &disabled))
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (disabled == 1)
        return thread_classic_result(call, thread_classic_disabled);
    const uint32 style = call->words[0];
    const int count = (int16)call->words[1];
    if (!count)
        return thread_classic_result(call, noErr);
    if (style > 1)
        return thread_classic_result(call, paramErr);
    uint32 size = call->words[2];
    if (count < 0 || size > INT32_MAX - 8)
        return ROMlib_carbon_invoke_frame(ref.function, call);
    if (!size) {
        if (style == 1) {
            if (!cfp_get(0x322, &size))
                return 0;
            size += 0x2000;
        }
        else
            size = 0x1000;
    }
    else
        size = (size + 7) & ~7u;
    const bool temporary = (call->words[3] & 0x20000000u) != 0;
    uint32 queue[2] = {0};
    uint16 allocation_error = 0;
    const uint32 pending = US_TO_SYN68K(queue);
    const uint32 allocate[] = {style, size, US_TO_SYN68K(&allocation_error), temporary};
    if (!cfp_private(&ref, 0x32a4, &pending, 1, NULL))
        return 0;
    for (int i = 0; i < count; ++i) {
        uint32 thread = 0, flags;
        const bool allocated = cfp_private(&ref, 0x284, allocate, NELEM(allocate), &thread);
        if (!allocated || !thread) {
            const bool disposed = cfp_private(&ref, 0x3314, &pending, 1, NULL);
            return allocated && disposed && thread_classic_result(call, (int16)CW(allocation_error));
        }
        if (!cfp_get(thread + 0x48, &flags) || !cfp_write(thread + 0x48, flags | 0x20000000u))
            return 0;
        const uint32 enqueue[] = {thread, pending};
        if (!cfp_private(&ref, 0x34fc, enqueue, NELEM(enqueue), NULL))
            return 0;
    }
    const uint32 commit[] = {pending, count, style};
    return cfp_private(&ref, 0x3b8, commit, NELEM(commit), NULL) && thread_classic_result(call, noErr);
}

#endif
