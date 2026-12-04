/*+===================================================================
  File:      mapped-rte-user-test.c

  Summary:   Exercises mapped RTE stack-bank transitions, access-error recovery, and address errors.

  Classes:   None.

  Functions: main (test entry point); __wrap_syn68k_integer_step_decoded (native-path guard).

  Origin:    Syn68k regression suite.

  Copyright and Legal notices: MIT license identifier below.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
/* RTE format-1 progress across user/supervisor stacks and later access faults.
 */
#define main rte_user_stream_unused
#include "mmu040-stream-test.c"
#undef main

static unsigned require_native_rte;
int __real_syn68k_integer_step_decoded(uint32, unsigned, Syn68kMMU040Memory*, Syn68kIntegerStep*);

int __wrap_syn68k_integer_step_decoded(uint32 pc, unsigned op, Syn68kMMU040Memory* bus, Syn68kIntegerStep* step)
{
    assert(op != 0x4e73 || !require_native_rte);
    return __real_syn68k_integer_step_decoded(pc, op, bus, step);
}

static uint32_t invalidate_ssw = UINT32_MAX, invalidate_pte, invalidate_page;

enum RTEFaultSource { RTE_PAGE, RTE_OPERAND_BUS, RTE_DESCRIPTOR_BUS, RTE_PUSH_FIRST, RTE_PUSH_LAST, RTE_FAULT_COUNT };

static unsigned fault_source, push_beats, restore_fc = 1;
static Syn68kCache040 rte_cache;
static Syn68kMMU040Cache rte_cache_binding = {.state = &rte_cache, .cacr = &cpu_state.cacr};

static int abort_internal_descriptor(void* opaque, uint32_t address, uint32_t* value)
{
    if (invalidate_ssw == UINT32_MAX && address == invalidate_pte)
        return -1;
    return table_read(opaque, address, value);
}

static int abort_internal_push(void* opaque, uint32_t address, const unsigned char* bytes, unsigned size,
                               uint32_t attributes, unsigned fc)
{
    if (fc == 0) {
        assert(size == 4 && address == (invalidate_pte & ~15u) + push_beats * 4);
        if (push_beats++ == (fault_source == RTE_PUSH_LAST ? 3u : 0u))
            return 0;
    }
    return operand_write(opaque, address, bytes, size, attributes, fc);
}

static void dirty_descriptor(unsigned pte)
{
    uint32_t address = pte & ~15u;
    Syn68kCache040Line* line = &rte_cache.lines[0][(address >> 4) & 63][0];
    *line = (Syn68kCache040Line){.address = address, .valid = 1, .dirty = 15};
    memcpy(line->bytes, ram + address, sizeof line->bytes);
    line->bytes[(pte & 15) + 3] &= ~0x18u; /* Locked U update pushes this dirty line. */
}

static int invalidate_after_ssw(void* opaque, uint32_t address, unsigned char* bytes, unsigned size,
                                uint32_t attributes, unsigned fc)
{
    int ok = operand_read(opaque, address, bytes, size, attributes, fc);
    if (ok && address == invalidate_ssw) {
        assert(size == 2 && fc == restore_fc);
        if (fault_source == RTE_PAGE)
            put32(invalidate_pte, 0);
        else if (fault_source >= RTE_PUSH_FIRST)
            dirty_descriptor(invalidate_pte);
        syn68k_mmu040_flush(&mmu, 0, invalidate_page, restore_fc == 5, 1);
        invalidate_ssw = UINT32_MAX;
    }
    return ok;
}

static unsigned supervisor_descriptor_aborts(void)
{
    unsigned passed = 0;
    restore_fc = 5;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned master = 0; master < 2; ++master)
                for (fault_source = RTE_DESCRIPTOR_BUS; fault_source < RTE_FAULT_COUNT; ++fault_source) {
                    memory.native = NULL;
                    memory.cache = NULL;
                    fixture(page, 1);
                    memory.aligned_transfers = 1;
                    memory.tables.read32 = table_read;
                    cpu_state.cacr = 0;
                    unsigned push = fault_source >= RTE_PUSH_FIRST;
                    if (push) {
                        memset(&rte_cache, 0, sizeof rte_cache);
                        cpu_state.cacr = 0x80000000;
                        memory.cache = &rte_cache_binding;
                        memory.write = abort_internal_push;
                        push_beats = 0;
                    }
                    else {
                        memory.write = operand_write;
                        memory.tables.read32 = abort_internal_descriptor;
                    }
                    unsigned boundary = 0x20000 + page_size, frame = boundary - 8;
                    unsigned sr = 0x2015 | (master ? 0x1000 : 0);
                    put32(pte(0x20000), physical(0x20000) | 0x19u | (push ? 0x40u : 0));
                    put32(pte(boundary), physical(boundary) | 0x19u | (push ? 0x40u : 0));
                    code_word(0x10000, 0x4e73);
                    code_word(frame, 0x200a);
                    put32(physical(frame + 2), 0x10080);
                    code_word(frame + 6, 0x7008);
                    put32(physical(frame + 8), 0x12345678);
                    code_word(frame + 12, 0x2000); /* CT uses the continuation EA. */
                    set_status(sr);
                    EM_A7 = frame;
                    cpu_state.usp = 0x20100;
                    cpu_state.isp = master ? 0x20180 : frame;
                    cpu_state.msp = master ? frame : 0x20180;
                    invalidate_ssw = physical(frame + 12);
                    invalidate_pte = pte(boundary);
                    invalidate_page = boundary;
                    memory.read = invalidate_after_ssw;
                    Syn68kMMU040Native native;
                    if (config & 2)
                        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
                    require_native_rte = config & 1;
                    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
                    Syn68kMappedRun run;
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    if (invalidate_ssw != UINT32_MAX || run.reason != SYN68K_MAPPED_HALTED)
                        fprintf(stderr,
                                "RTE supervisor config=%u page=%u master=%u source=%u ssw=%08x pc=%08x "
                                "reason=%u vector=%u fault=%u fc=%u logical=%08x\n",
                                config, page, master, fault_source, invalidate_ssw, cpu.pc, run.reason, run.step.vector,
                                run.step.access.translation.fault, run.step.access.fc, run.step.access.logical);
                    assert(invalidate_ssw == UINT32_MAX && run.reason == SYN68K_MAPPED_HALTED);
                    assert(cpu.halted == SYN68K_HALT_DOUBLE_FAULT && !run.completed && run.step.rte_internal_fault);
                    assert(run.step.access.translation.fault == MMU040_PHYSICAL_ABORT && run.step.access.fc == 5 &&
                           run.step.access.logical == boundary && !run.step.cache_restart &&
                           !run.step.restartable_read);
                    if (push)
                        assert(run.step.access.cache.fault == CACHE040_PUSH_FAULT &&
                               push_beats == (fault_source == RTE_PUSH_LAST ? 4u : 1u));
                    assert(cpu.pc == 0x10000 && EM_A7 == frame && status() == sr && cpu_state.usp == 0x20100);
                    assert(cpu_state.isp == (master ? 0x20180u : frame) &&
                           cpu_state.msp == (master ? frame : 0x20180u));
                    ++passed;
                }
    restore_fc = 1;
    return passed;
}

static unsigned header_faults(void)
{
    const struct {
        unsigned offset, size, partial, internal;
    } fields[] = {{0, 2, 0, 0}, {2, 4, 0, 0}, {6, 2, 0, 0}, {12, 2, 0, 1}, {2, 4, 2, 0}, {8, 4, 0, 1}, {8, 4, 2, 1}};

    unsigned passed = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned master = 0; master < 2; ++master)
                for (unsigned field = 0; field < sizeof fields / sizeof *fields; ++field)
                    for (fault_source = RTE_PAGE;
                         fault_source < (fields[field].internal ? RTE_FAULT_COUNT : RTE_DESCRIPTOR_BUS + 1u);
                         ++fault_source)
                        for (unsigned ccr = 0; ccr < 32; ++ccr) {
                            memory.native = NULL;
                            memory.cache = NULL;
                            memory.aligned_transfers = 1;
                            fixture(page, 1);
                            memory.tables.read32 = table_read;
                            memory.write = operand_write;
                            syn68k_fpu_reset();
                            int continuation_ea = fields[field].offset == 8;
                            int bus = fault_source == RTE_OPERAND_BUS;
                            int descriptor_abort = fault_source == RTE_DESCRIPTOR_BUS;
                            int push = fault_source >= RTE_PUSH_FIRST;
                            if (push) {
                                memset(&rte_cache, 0, sizeof rte_cache);
                                cpu_state.cacr = 0x80000000;
                                memory.cache = &rte_cache_binding;
                                memory.write = abort_internal_push;
                                push_beats = 0;
                            }
                            unsigned boundary = 0x20000 + page_size,
                                     next = boundary - fields[field].offset - fields[field].partial;
                            unsigned first = 0x20080, prefix_sr = ccr | (master ? 0x1000 : 0);
                            supervisor = 0;
                            put32(pte(0x10000), 0xc001);
                            put32(pte(0x20000), 0x10019 | (push ? 0x40u : 0));
                            put32(pte(boundary),
                                  fault_source != RTE_PAGE || continuation_ea ? 0x14019 | (push ? 0x40u : 0) : 0);
                            unsigned fault_pte = pte(boundary), watch = physical(next);
                            code_word(next, (ccr + 1) & 31);
                            put32(physical(next + 2), 0x10080);
                            code_word(next + 6, 0x7008);
                            put32(physical(next + 8), 0x12345678);
                            code_word(next + 12, continuation_ea ? 0x1000 : 0);
                            if (continuation_ea && !bus) {
                                invalidate_ssw = physical(next + 12);
                                invalidate_pte = fault_pte;
                                invalidate_page = boundary;
                                memory.read = invalidate_after_ssw;
                                if (fault_source == RTE_DESCRIPTOR_BUS)
                                    memory.tables.read32 = abort_internal_descriptor;
                            }
                            if (descriptor_abort && !continuation_ea) {
                                invalidate_pte = fault_pte;
                                memory.tables.read32 = abort_internal_descriptor;
                            }
                            if (push && !continuation_ea) {
                                invalidate_pte = fault_pte;
                                dirty_descriptor(fault_pte);
                            }
                            unsigned char original[14];
                            for (unsigned i = 0; i < 14; ++i)
                                original[i] = ram[physical(next + i)];
                            supervisor = 1;
                            set_status(0x2000 | ((ccr + 2) & 31));
                            EM_A7 = cpu_state.isp = first;
                            cpu_state.msp = 0x201c0;
                            cpu_state.usp = next;
                            code_word(first, prefix_sr);
                            put32(physical(first + 2), 0x10080);
                            code_word(first + 6, 0x1000);
                            code_word(0x10000, 0x4e73);
                            cpu_state.vbr = 0x20000;
                            put32(physical(cpu_state.vbr + 8), 0x10040);
                            unsigned table_page = 0x3000 & ~(page_size - 1), target = 0x30000 + fault_pte - table_page;
                            put32(pte(0x30000), table_page | 1);
                            const unsigned program[] = {0x23fc,         1,      0x4019, target >> 16,
                                                        target & 65535, 0xf518, 0x4e73};
                            for (unsigned i = 0; i < sizeof program / sizeof *program; ++i)
                                code_word(0x10040 + 2 * i, program[i]);
                            if (bus)
                                fail_physical = 0x14000;
                            Syn68kMMU040Native native;
                            if (config & 2)
                                assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
                            Syn68kFPUState fpu = cpu_state.fpu;
                            require_native_rte = config & 1;
                            Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
                            Syn68kMappedRun run;
                            Syn68kMappedDelivery delivery;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(invalidate_ssw == UINT32_MAX);
                            memory.read = operand_read;
                            if (fields[field].internal && fault_source != RTE_PAGE) {
                                if (run.reason != SYN68K_MAPPED_HALTED)
                                    fprintf(stderr, "RTE config=%u page=%u master=%u offset=%u fault=%u ccr=%u "
                                                    "reason=%u vector=%u mmu=%u bus=%u request=%08x expected=%08x\n",
                                            config, page, master, fields[field].offset, fault_source, ccr, run.reason,
                                            run.step.vector, run.step.access.translation.fault, run.step.access.bus_error,
                                            run.step.access.request, next + fields[field].offset);
                                assert(run.reason == SYN68K_MAPPED_HALTED && cpu.halted == SYN68K_HALT_DOUBLE_FAULT &&
                                       run.step.rte_internal_fault && !run.step.restartable_read && !run.completed);
                                assert(EM_A7 == next && status() == prefix_sr && cpu_state.isp == first + 8);
                                assert(run.step.access.request == next + fields[field].offset &&
                                       run.step.access.completed == fields[field].partial &&
                                       run.step.access.logical == boundary && run.step.access.fc == 1);
                                if (!bus) {
                                    assert(run.step.access.translation.fault == MMU040_PHYSICAL_ABORT &&
                                           !run.step.cache_restart);
                                    if (push)
                                        assert(run.step.access.cache.fault == CACHE040_PUSH_FAULT &&
                                               push_beats == (fault_source == RTE_PUSH_LAST ? 4u : 1u));
                                }
                                assert(!memcmp(&fpu, &cpu_state.fpu, sizeof fpu));
                                unsigned previous_reads = reads;
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_HALTED && reads == previous_reads);
                                ++passed;
                                continue;
                            }
                            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 &&
                                   run.step.restartable_read == 1 && !run.step.cache_restart);
                            assert(cpu.pc == 0x10000 && EM_A7 == next && status() == prefix_sr &&
                                   cpu_state.isp == first + 8);
                            assert(run.step.access.request == next + fields[field].offset &&
                                   run.step.access.logical == boundary &&
                                   run.step.access.completed == fields[field].partial);
                            assert(run.step.access.size == fields[field].size && run.step.access.fc == 1 &&
                                   !run.step.access.writing && !run.step.access.rmw &&
                                   run.step.access.bus_error == bus);
                            if (descriptor_abort) {
                                assert(run.step.access.translation.fault == MMU040_PHYSICAL_ABORT &&
                                       run.step.access.translation.descriptor_address == fault_pte &&
                                       run.step.access.cache_exception && !run.step.rte_internal_fault);
                                memory.tables.read32 = table_read;
                            }
                            assert(!memcmp(&fpu, &cpu_state.fpu, sizeof fpu));
                            fail_physical = UINT32_MAX;
                            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x10040);
                            unsigned frame = (master ? 0x201c0 : first + 8) - 60;
                            assert(EM_A7 == frame);
                            assert(mapped_value(frame, 2) == prefix_sr && mapped_value(frame + 2, 4) == 0x10000 &&
                                   mapped_value(frame + 6, 2) == 0x7008);
                            unsigned expected_ssw = 0x101 | (fields[field].size == 2 ? 0x40 : 0) |
                                                    (!bus ? (fields[field].partial ? 0xc00 : 0x400) : 0);
                            assert(mapped_value(frame + 12, 2) == expected_ssw &&
                                   mapped_value(frame + 20, 4) == next + fields[field].offset);
                            for (unsigned i = 14; i <= 18; i += 2)
                                assert(!mapped_value(frame + i, 2));
                            assert(syn68k_mapped_cpu_run(&cpu, 3, &run));
                            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10000 && EM_A7 == next &&
                                   status() == prefix_sr);
                            assert(!memcmp(&fpu, &cpu_state.fpu, sizeof fpu));
                            watched_physical = watch;
                            watched_read_attempts = 0;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 8 && EM_A7 == next &&
                                   !watched_read_attempts);
                            supervisor = 0;
                            for (unsigned i = 0; i < 14; ++i)
                                assert(ram[physical(next + i)] == original[i]);
                            supervisor = 1;
                            ++passed;
                        }
    memory.native = NULL;
    memory.cache = NULL;
    memory.aligned_transfers = 0;
    return passed;
}

static uint32_t read_push_frame(unsigned address, unsigned size)
{
    uint32_t value;
    Syn68kMMU040Access access = syn68k_mmu040_read(&memory, address, 5, size, 0, &value);
    assert(!access.translation.fault && !access.bus_error);
    return value;
}

static unsigned cache_faults(void)
{
    unsigned passed = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned p = 0; p < 2; ++p)
            for (unsigned m = 0; m < 2; ++m)
                for (unsigned kind = 0; kind < 4; ++kind) {
                    memory.native = NULL;
                    memory.cache = NULL;
                    fixture(p, 1);
                    syn68k_fpu_reset();
                    set_status(0x2015);
                    unsigned frame = 0x20080, next = 0x28000;
                    EM_A7 = cpu_state.isp = frame;
                    cpu_state.usp = next;
                    cpu_state.msp = 0x201c0;
                    code_word(0x10000, 0x4e73);
                    code_word(0x10040, 0x4e73);
                    code_word(frame, m ? 0x1015 : 0x0015);
                    put32(physical(frame + 2), 0x10080);
                    code_word(frame + 6, 0x1000);
                    cpu_state.vbr = 0x20000;
                    put32(physical(cpu_state.vbr + 8), 0x10040);
                    supervisor = 0;
                    put32(pte(0x10000), 0xc001);
                    if (kind)
                        put32(pte(next), kind == 3 ? 0x10001 : 0x10019);
                    supervisor = 1;
                    Syn68kCache040 cache;
                    Syn68kMMU040Cache binding;
                    uint32_t cacr = 0x80000000;
                    if (kind >= 2) {
                        syn68k_cache040_init(&cache);
                        binding = (Syn68kMMU040Cache){.state = &cache, .cacr = &cacr};
                        memory.cache = &binding;
                    }
                    if (kind >= 2) {
                        supervisor = 0;
                        unsigned physical_push = kind == 2 ? 0xb000 : (pte(next) & ~15u);
                        supervisor = 1;
                        cpu_state.dfc = 0;
                        unsigned handler = 0x10040;
                        code_word(handler, 0x2f40);
                        code_word(handler + 2, 8);
                        handler += 4;
                        for (unsigned word = 0; word < 4; ++word) {
                            code_word(handler, 0x202f);
                            code_word(handler + 2, 44 + word * 4);
                            handler += 4;
                            code_word(handler, 0x0eb9);
                            code_word(handler + 2, 0x0800);
                            put32(physical(handler + 4), physical_push + word * 4);
                            handler += 8;
                        }
                        code_word(handler, 0x202f);
                        code_word(handler + 2, 8);
                        code_word(handler + 4, 0x4e73);
                    }
                    Syn68kMMU040Native native;
                    if (config & 2)
                        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
                    if (kind == 1)
                        fail_physical = 0x10000;
                    if (kind >= 2) {
                        uint32_t v;
                        Syn68kMMU040Access a = syn68k_mmu040_read(&memory, 0x10000, 6, 2, 0, &v);
                        assert(!a.translation.fault && !a.bus_error);
                        a = syn68k_mmu040_read(&memory, frame, 5, 2, 0, &v);
                        assert(!a.translation.fault && !a.bus_error);
                        if (kind == 2) {
                            a = syn68k_mmu040_memory_translate(&memory, next, 1, 0, 0);
                            assert(!a.translation.fault);
                            for (unsigned way = 0; way < 4; ++way) {
                                Syn68kCache040Line* l = &cache.lines[0][0][way];
                                *l = (Syn68kCache040Line){.address = 0x8000 + way * 0x1000, .valid = 1, .dirty = 1};
                                memset(l->bytes, 0x50 + way, 16);
                            }
                            cache.replacement[0] = 0;
                            fail_write_physical = 0xb000;
                        }
                        else {
                            supervisor = 0;
                            unsigned address = pte(next);
                            supervisor = 1;
                            Syn68kCache040Line* l = &cache.lines[0][(address >> 4) & 63][0];
                            *l = (Syn68kCache040Line){
                                .address = address & ~15u, .valid = 1, .dirty = 1u << ((address >> 2) & 3)};
                            memcpy(l->bytes, ram + (address & ~15u), 16);
                            fail_write_physical = address;
                        }
                    }
                    require_native_rte = config & 1;
                    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
                    Syn68kMappedRun run;
                    Syn68kMappedDelivery d;
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    if (run.step.vector != 2 || EM_A7 != next || run.step.access.fc != 1 ||
                        (kind >= 2 ? run.step.cache_restart != 2 : !run.step.restartable_read))
                        fprintf(stderr,
                                "candidate config=%u page=%u M=%u kind=%u vector=%u sp=%x "
                                "fc=%u cert=%u push=%u fault=%u\n",
                                config, page_size, m, kind, run.step.vector, EM_A7, run.step.access.fc,
                                run.step.restartable_read, run.step.cache_restart, run.step.access.cache.fault);
                    assert(run.step.vector == 2 && EM_A7 == next && run.step.access.fc == 1);
                    assert(kind >= 2 ? run.step.cache_restart == 2 : run.step.restartable_read == 1);
                    uint16 push_ssw = 0;
                    if (kind >= 2)
                        assert(syn68k_mmu040_cache_push_ssw(&run.step.access, &push_ssw));
                    unsigned push_address = run.step.access.cache.push_address;
                    unsigned char push_data[16];
                    memcpy(push_data, run.step.access.cache.push_data, 16);
                    unsigned saved_d0 = EM_D0;
                    fail_physical = fail_write_physical = UINT32_MAX;
                    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &d));
                    assert(d.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x10040);
                    unsigned expected_sp = (m ? 0x201c0 : frame + 8) - 60;
                    assert(EM_A7 == expected_sp);
                    if (kind >= 2) {
                        assert(read_push_frame(expected_sp, 2) == (m ? 0x1015 : 0x0015));
                        assert(read_push_frame(expected_sp + 2, 4) == 0x10000);
                        assert(read_push_frame(expected_sp + 6, 2) == 0x7008);
                        assert(read_push_frame(expected_sp + 12, 2) == push_ssw);
                        assert(read_push_frame(expected_sp + 20, 4) == push_address);
                        assert(read_push_frame(expected_sp + 40, 4) == push_address);
                        for (unsigned word = 0; word < 4; ++word) {
                            uint32_t expected = 0;
                            for (unsigned byte = 0; byte < 4; ++byte)
                                expected = expected << 8 | push_data[word * 4 + byte];
                            assert(read_push_frame(expected_sp + 44 + word * 4, 4) == expected);
                        }
                    }
                    assert(syn68k_mapped_cpu_run(&cpu, kind >= 2 ? 11 : 1, &run));
                    if (kind >= 2)
                        assert(!memcmp(ram + push_address, push_data, 16) && EM_D0 == saved_d0);
                    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10000 && EM_A7 == next &&
                           status() == (m ? 0x1015 : 0x0015));
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 8 && EM_A7 == next);
                    ++passed;
                }
    memory.native = NULL;
    memory.cache = NULL;
    return passed;
}

static unsigned odd_traced_targets(void)
{
    const unsigned formats[] = {0, 2, 3, 7, 7}; /* Last case restores MOVEM CM/EA. */
    unsigned passed = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned master = 0; master < 2; ++master)
                for (unsigned trace = 0; trace < 4; ++trace)
                    for (unsigned f = 0; f < sizeof formats / sizeof *formats; ++f)
                        for (unsigned odd = 0; odd < 2; ++odd) {
                            const unsigned format = formats[f], length = format == 7 ? 60 : format ? 12 : 8;
                            const unsigned movem = f == 4, movem_ea = movem ? 0x12345678 : 0;
                            const unsigned initial_sp = 0x20180, user_sp = 0x30080, entry = 0x10000;
                            const unsigned saved_sr = (trace << 14) | 0x513;
                            const unsigned target = 0x100c0, handler = 0x10040;
                            memory.native = NULL;
                            memory.cache = NULL;
                            fixture(page, 1);
                            memory.tables.read32 = table_read;
                            memory.write = operand_write;
                            memory.aligned_transfers = 1;
                            supervisor = 0;
                            put32(pte(0x10000), 0xc001);
                            supervisor = 1;
                            set_status((master ? 0x3000 : 0x2000) | 7);
                            EM_A7 = initial_sp;
                            cpu_state.isp = master ? 0x20100 : initial_sp;
                            cpu_state.msp = master ? initial_sp : 0x20100;
                            cpu_state.usp = user_sp;
                            cpu_state.vbr = 0x20000;
                            code_word(entry, 0x4e73);
                            put32(physical(cpu_state.vbr + 12), handler);
                            code_word(handler, 0x4e73);
                            code_word(initial_sp, saved_sr);
                            put32(physical(initial_sp + 2), target | odd);
                            code_word(initial_sp + 6, format << 12);
                            put32(physical(initial_sp + 8), movem_ea);
                            code_word(initial_sp + 12, movem ? 0x1000 : 0);
                            Syn68kMMU040Native native;
                            if (config & 2)
                                assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
                            require_native_rte = config & 1;
                            Syn68kMappedCPU cpu = {.pc = entry, .memory = &memory, .native = config & 1};
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(EM_A7 == user_sp && status() == saved_sr);
                            assert((master ? cpu_state.msp : cpu_state.isp) == initial_sp + length);
                            if (!odd) {
                                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == target);
                                assert(cpu.movem_pending == movem);
                                if (movem)
                                    assert(cpu.movem_pc == target && cpu.movem_ea == movem_ea);
                                ++passed;
                                continue;
                            }
                            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 3 && !run.completed);
                            assert(run.step.format == 2 && run.step.exception_pc == entry &&
                                   run.step.fault_address == target);
                            Syn68kMappedDelivery delivery;
                            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler);
                            assert(!run.step.movem_state && !run.step.movem_ea && !cpu.movem_pending);
                            const unsigned frame = (master ? 0x20100 : initial_sp + length) - 12;
                            assert(EM_A7 == frame && cpu_state.usp == user_sp);
                            assert(mapped_value(frame, 2) == (saved_sr | (trace ? 0x2000 : 0)));
                            assert(mapped_value(frame + 2, 4) == entry && mapped_value(frame + 6, 2) == 0x200c &&
                                   mapped_value(frame + 8, 4) == target);
                            put32(physical(frame + 2), target);
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == target);
                            assert(status() == (saved_sr | (trace ? 0x2000 : 0)) &&
                                   EM_A7 == (trace ? frame + 12 : user_sp) && !cpu.movem_pending);
                            ++passed;
                        }
    memory.native = NULL;
    memory.aligned_transfers = 0;
    return passed;
}

static unsigned traced_movem_continuations(void)
{
    unsigned passed = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned master = 0; master < 2; ++master)
                for (unsigned entry_trace = 0; entry_trace < 3; ++entry_trace)
                    for (unsigned saved_trace = 0; saved_trace < 2; ++saved_trace)
                        for (unsigned failure = 0; failure < 2; ++failure) {
                            const unsigned entry = 0x10000, restart = 0x10080, next = restart + 4;
                            const unsigned trace_handler = 0x10040, fault_handler = 0x10050;
                            const unsigned frame = 0x20180, operand = 0x20200;
                            const unsigned bank = master ? 0x3000 : 0x2000;
                            const unsigned saved_sr = bank | (saved_trace ? 0x8000 : 0) | 0x13;
                            memory.native = NULL;
                            memory.cache = NULL;
                            fixture(page, 1);
                            memory.tables.read32 = table_read;
                            memory.write = operand_write;
                            set_status(bank | (entry_trace << 14));
                            EM_A7 = frame;
                            cpu_state.isp = master ? 0x20100 : frame;
                            cpu_state.msp = master ? frame : 0x20100;
                            cpu_state.vbr = 0x20000;
                            EM_A0 = 0x30000;
                            EM_D0 = EM_D1 = 0;
                            put32(physical(cpu_state.vbr + 9 * 4), trace_handler);
                            put32(physical(cpu_state.vbr + 2 * 4), fault_handler);
                            code_word(entry, 0x4e73);
                            code_word(trace_handler, 0x4e73);
                            code_word(fault_handler, 0x4e73);
                            code_word(restart, 0x4cd0); /* MOVEM.L (A0),D0-D1 uses the saved EA. */
                            code_word(restart + 2, 3);
                            put32(physical(operand), 0x87654321);
                            put32(physical(operand + 4), 0x12345678);
                            for (unsigned i = 0; i < 60; i += 4)
                                put32(physical(frame + i), 0);
                            code_word(frame, saved_sr);
                            put32(physical(frame + 2), restart);
                            code_word(frame + 6, 0x7008);
                            put32(physical(frame + 8), operand);
                            code_word(frame + 12, 0x1000);

                            Syn68kMMU040Native native;
                            if (config & 2)
                                assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
                            require_native_rte = config & 1;
                            Syn68kMappedCPU cpu = {.pc = entry, .memory = &memory, .native = config & 1};
                            Syn68kMappedRun run;
                            Syn68kMappedDelivery delivery;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == restart);
                            assert(cpu.movem_pending && cpu.movem_ea == operand && !EM_D0 && !EM_D1);
                            assert(EM_A7 == frame + 60 && status() == saved_sr);
                            if (failure) {
                                fail_physical = physical(operand + 4);
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && !run.completed);
                                assert(run.step.movem_state == 1 && run.step.movem_ea == operand);
                                assert(EM_D0 == 0x87654321 && !EM_D1);
                                fail_physical = UINT32_MAX;
                                assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == fault_handler);
                                assert(EM_A7 == frame && (mapped_value(frame + 12, 2) & 0xf000) == 0x1000);
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == restart);
                                assert(cpu.movem_pending && cpu.movem_ea == operand);
                            }

                            if (!failure)
                                cpu_state.interrupt_pending[3] = 1;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(!cpu.movem_pending && cpu.pc == next && EM_A0 == 0x30000);
                            if (!failure) {
                                assert(!run.interrupt_level && cpu_state.interrupt_pending[3]);
                                cpu_state.interrupt_pending[3] = 0;
                            }
                            assert(EM_D0 == 0x87654321 && EM_D1 == 0x12345678);
                            if (saved_trace || (entry_trace && !failure)) {
                                assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 9);
                                assert(run.step.format == 2 && run.step.exception_pc == next &&
                                       run.step.fault_address == restart && !run.step.movem_state);
                                assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == trace_handler);
                                assert(mapped_value(EM_A7 + 2, 4) == next && mapped_value(EM_A7 + 8, 4) == restart);
                                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            }
                            assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == next);
                            assert(!cpu.movem_pending && EM_A7 == frame + 60 && status() == saved_sr);
                            ++passed;
                        }
    memory.native = NULL;
    return passed;
}

int main(int argc, char** argv)
{
    assert(argc == 1 || argc == 2 || argc == 3);
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc >= 2 ? argv[1] : ""));
    uint64_t compiled = syn68k_native_compile_count(), hits = syn68k_aot_hit_count();
    unsigned count = cache_faults();
    count += header_faults();
    count += odd_traced_targets();
    count += traced_movem_continuations();
    count += supervisor_descriptor_aborts();
    uint64_t emitted = syn68k_native_compile_count() - compiled, loaded = syn68k_aot_hit_count() - hits;
    if (argc == 3)
        assert(atoi(argv[2]) ? !emitted && loaded : emitted);
    printf("%u RTE user-prefix/header/bank/CCR/fault/guest-cleanup/privilege "
           "cases passed; emitted=%llu hits=%llu\n",
           count, (unsigned long long)emitted, (unsigned long long)loaded);
    return 0;
}
