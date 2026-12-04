/*+===================================================================
  File:      mapped-halt-test.c

  Summary:   Exercises mapped exception entry, stack transfers, and persistent double-fault and lockup halts.

  Classes:   None.

  Functions: main (test entry point).

  Origin:    Syn68k regression suite.

  Copyright and Legal notices: MIT license identifier below.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
/* Descriptor lockup and double-fault halts survive IRQs until embedding reset. */
#define main cached_cpu_probe_unused
#include "mapped-cache040-test.c"
#undef main

static unsigned checked_translations;

Syn68kMMU040Result __real_syn68k_mmu040_translate(Syn68kMMU040*, const Syn68kMMU040Bus*, uint32_t, unsigned, int);

Syn68kMMU040Result __wrap_syn68k_mmu040_translate(Syn68kMMU040* state, const Syn68kMMU040Bus* bus, uint32_t logical,
                                                  unsigned fc, int writing)
{
    ++checked_translations;
    return __real_syn68k_mmu040_translate(state, bus, logical, fc, writing);
}

static unsigned callbacks, fail_at;
static unsigned irq_read_address = ~0u;
static unsigned char saved_ram[sizeof ram];

static int read_bus(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                    unsigned fc)
{
    ++callbacks;
    if (address == irq_read_address) {
        cpu_state.interrupt_pending[7] = 1;
        irq_read_address = ~0u;
    }
    return address != fail_at && physical_read(opaque, address, bytes, size, attributes, fc);
}

static int write_bus(void* opaque, uint32_t address, const unsigned char* bytes, unsigned size, uint32_t attributes,
                     unsigned fc)
{
    ++callbacks;
    return address != fail_at && physical_write(opaque, address, bytes, size, attributes, fc);
}

static int read_table(void* opaque, uint32_t address, uint32_t* value)
{
    assert(opaque == ram);
    ++callbacks;
    *value = get(address, 4);
    return 1;
}

static int update_table(void* opaque, uint32_t address, uint32_t value, int locked)
{
    assert(opaque == ram);
    ++callbacks;
    put(address, 4, locked ? get(address, 4) | value : value);
    return 1;
}

static Syn68kMappedCPU prepare(unsigned mode, unsigned level, unsigned way, unsigned dirty)
{
    Syn68kMappedCPU cpu = setup(mode);
    memory.read = read_bus;
    memory.write = write_bus;
    memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
    callbacks = 0;
    fail_at = ~0u;
    mmu.tc = 0x8000;
    mmu.srp = mmu.urp = 0x1000;
    put(0x1008, 4, 0x200a);
    put(0x2000, 4, 0x300a);
    put(0x3000, 4, 0x9009);
    put(0x9040, 4, 0x12345678);
    unsigned address = 0x1000 * (level + 1);
    Syn68kCache040Line* line = &cache.lines[0][0][way];
    *line = (Syn68kCache040Line){.address = address, .valid = 1, .dirty = dirty};
    memcpy(line->bytes, ram + address, 16);
    cpu_state.cacr = 0x8000; /* Disable data cache without invalidating its tags. */
    return cpu;
}

static void frozen(Syn68kMappedCPU* cpu)
{
    /* Repairing the original cause must not secretly resume a halted CPU. */
    memset(&cache, 0, sizeof cache);
    mmu.tc = 0;
    cpu->pc = 0x8001; /* Halt precedes the odd-address exception too. */
    cpu->stopped = 1;
    cpu_state.interrupt_pending[7] = 1;
    CPUState state = cpu_state;
    Syn68kMappedCPU before = *cpu;
    Syn68kMMU040 saved_mmu = mmu;
    Syn68kCache040 saved_cache = cache;
    memcpy(saved_ram, ram, sizeof ram);
    unsigned count = callbacks;
    uint64_t native_count = syn68k_native_execution_count();
    uint64_t compiled = syn68k_native_compile_count();
    for (unsigned budget = 0; budget < 3; ++budget) {
        Syn68kMappedRun run;
        assert(syn68k_mapped_cpu_run(cpu, budget, &run));
        assert(run.reason == (budget ? SYN68K_MAPPED_HALTED : SYN68K_MAPPED_BUDGET));
        assert(!run.completed && !run.opcode && !run.interrupt_level && !run.step.vector);
        assert(run.step.next == cpu->pc);
    }
    Syn68kIntegerStep record = {.vector = 31, .format = 0, .exception_pc = 0x8000};
    Syn68kMappedDelivery delivery;
    assert(syn68k_mapped_exception_enter(cpu, &record, 7, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_HALTED);
    assert(!memcmp(&before, cpu, sizeof before) && !memcmp(&state, &cpu_state, sizeof state));
    assert(!memcmp(&saved_mmu, &mmu, sizeof mmu) && !memcmp(&saved_cache, &cache, sizeof cache));
    assert(!memcmp(saved_ram, ram, sizeof ram) && callbacks == count);
    assert(syn68k_native_execution_count() == native_count && syn68k_native_compile_count() == compiled);
    for (unsigned invalid = 0; invalid < 2; ++invalid) {
        cpu->halted = invalid ? (enum Syn68kMappedHalt) - 1 : (enum Syn68kMappedHalt)3;
        Syn68kMappedRun run;
        assert(!syn68k_mapped_cpu_run(cpu, 1, &run) && run.reason == SYN68K_MAPPED_BAD_REQUEST);
        assert(!syn68k_mapped_exception_enter(cpu, &record, 7, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_BAD_REQUEST && callbacks == count);
    }
    *cpu = before;
}

static void reset_owner(Syn68kMappedCPU* cpu, unsigned mode)
{
    *cpu = setup(mode); /* The embedding resets CPU and mapped state together. */
    put(0x8000, 2, 0x4e71);
    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu->pc == 0x8002 && !cpu->halted);
}

static void instruction_lockups(unsigned mode)
{
    for (unsigned level = 0; level < 3; ++level)
        for (unsigned way = 0; way < 4; ++way)
            for (unsigned dirty = 0; dirty < 2; ++dirty)
                for (unsigned trace = 0; trace < 3; ++trace)
                    for (unsigned bank = 0; bank < 3; ++bank)
                        for (unsigned family = 0; family < 11; ++family) {
                            if (!bank && family >= 7)
                                continue; /* PTEST/FSAVE/FRESTORE/RTE require supervisor. */
                            Syn68kMappedCPU cpu = prepare(mode, level, way, dirty ? 15 : 0);
                            cpu_state.sr = (bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0) | trace << 14;
                            EM_A0 = 0x04000040;
                            EM_D0 = 0x87654321;
                            const unsigned opcodes[] = {0x4e71, 0x2010, 0x2080, 0xf210, 0xf210, 0x4cd0,
                                                        0x48d0, 0xf568, 0xf310, 0xf350, 0x4e73};
                            put(0x8000, 2, opcodes[family]);
                            put(0x8002, 2, family == 3 ? 0x4400 : family == 4 ? 0x6400 : 3);
                            if (!family)
                                cpu.pc = 0x04000040;
                            if (family == 10)
                                EM_A7 = 0x04000040;
                            unsigned pc = cpu.pc;
                            Syn68kMappedRun run;
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            if (run.reason != SYN68K_MAPPED_HALTED)
                                fprintf(stderr, "mode=%u level=%u family=%u bank=%u vector=%u reason=%u cache=%u\n",
                                        mode, level, family, bank, run.step.vector, run.reason,
                                        run.step.access.cache.fault);
                            assert(run.reason == SYN68K_MAPPED_HALTED && cpu.halted == SYN68K_HALT_DESCRIPTOR_LOCKUP);
                            assert(cpu.pc == pc && !run.completed && !run.interrupt_level && !cpu.stopped);
                            assert(run.step.access.cache_table && run.step.access.cache_exception &&
                                   run.step.access.cache.fault == CACHE040_DESCRIPTOR_LOCKUP &&
                                   run.step.access.translation.fault == MMU040_PHYSICAL_ABORT);
                            assert(!mmu.mmusr && !run.step.forced_trace);
                            frozen(&cpu);
                            reset_owner(&cpu, mode);
                            ++cases;
                        }
}

static void delivery_lockups(unsigned mode)
{
    for (unsigned level = 0; level < 3; ++level)
        for (unsigned way = 0; way < 4; ++way)
            for (unsigned dirty = 0; dirty < 2; ++dirty)
                for (unsigned bank = 0; bank < 3; ++bank)
                    for (unsigned stage = 0; stage < 2; ++stage)
                        for (unsigned which = 0; which < 4; ++which) {
                            Syn68kMappedCPU cpu = prepare(mode, level, way, dirty ? 15 : 0);
                            cpu_state.sr = bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0;
                            EM_A7 = cpu_state.isp = cpu_state.msp = stage ? 0xa000 : 0x04000080;
                            if (stage)
                                cpu_state.vbr = 0x04000000;
                            unsigned vector = (unsigned[]){4, 9, 31, 32}[which];
                            Syn68kIntegerStep record = {.vector = vector, .format = 0, .exception_pc = cpu.pc};
                            Syn68kMappedDelivery delivery;
                            assert(syn68k_mapped_exception_enter(&cpu, &record, which == 2 ? 7 : 0, &delivery));
                            assert(delivery.reason == SYN68K_DELIVERY_HALTED &&
                                   cpu.halted == SYN68K_HALT_DESCRIPTOR_LOCKUP && cpu.pc == 0x8000);
                            assert(delivery.stacking == !stage && delivery.access.cache_table &&
                                   delivery.access.cache.fault == CACHE040_DESCRIPTOR_LOCKUP);
                            frozen(&cpu);
                            reset_owner(&cpu, mode);
                            ++cases;
                        }
}

static void double_faults(unsigned mode)
{
    const unsigned vectors[] = {2, 3, 5, 49};
    for (unsigned i = 0; i < sizeof vectors / sizeof *vectors; ++i)
        for (unsigned bank = 0; bank < 3; ++bank)
            for (unsigned failed = 0; failed < 5; ++failed) {
                unsigned vector = vectors[i];
                Syn68kMappedCPU cpu = setup(mode);
                cpu_state.sr = bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0;
                EM_A7 = cpu_state.isp = cpu_state.msp = 0xa000;
                memory.read = read_bus;
                memory.write = write_bus;
                cpu_state.cacr = 0;
                if (mode == 2)
                    native.ram = (Syn68kNative040RAM){ram + 0x8000, 0x8000, 0x1000};
                callbacks = 0;
                fail_at = failed == 4 ? vector * 4 : 0x9ff4 + (unsigned[]){0, 2, 6, 8}[failed];
                Syn68kIntegerStep record = {.vector = vector, .format = vector == 49 ? 3 : 2, .exception_pc = cpu.pc};
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT && cpu.halted == SYN68K_HALT_DOUBLE_FAULT);
                assert(delivery.stacking == (failed != 4) && delivery.access.bus_error);
                assert(EM_A7 == 0x9ff4 && cpu.pc == 0x8000);
                frozen(&cpu);
                reset_owner(&cpu, mode);
                ++cases;
            }
}

static Syn68kMappedCPU odd_stack_setup(unsigned mode, unsigned saved_sr, unsigned sp)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu_state.sr = saved_sr;
    cpu_state.isp = cpu_state.msp = sp;
    EM_A7 = saved_sr ? sp : 0x9000;
    memory.read = read_bus;
    memory.write = write_bus;
    memory.cache = NULL;
    memory.aligned_transfers = 1;
    if (mode == 2)
        native.ram = (Syn68kNative040RAM){ram + 0x8000, 0x8000, 0x1000};
    return cpu;
}

static int abort_delivery_descriptor(void* opaque, uint32_t address, uint32_t* value)
{
    if (address == fail_at)
        return -1;
    return read_table(opaque, address, value);
}

static void ordinary_delivery_translation(unsigned mode)
{
    const unsigned stack = 0x9ff4, vector = 5, vector_base = 0xc000, vector_address = vector_base + vector * 4;
    for (unsigned page8k = 0; page8k < 2; ++page8k)
        for (unsigned stacking = 0; stacking < 2; ++stacking)
            for (unsigned physical_abort = 0; physical_abort < 2; ++physical_abort) {
                Syn68kMappedCPU cpu = odd_stack_setup(mode, 0x2015, stack + 12);
                mmu.itt[0] = mmu.dtt[0] = 0;
                mmu.tc = page8k ? 0xc000 : 0x8000;
                mmu.srp = 0x1000;
                memory.tables = (Syn68kMMU040Bus){ram, abort_delivery_descriptor, update_table};
                unsigned sr = COMPUTE_SR_FROM_CPU_STATE();
                cpu_state.vbr = vector_base;
                unsigned shift = page8k ? 13 : 12;
                unsigned stack_pte = 0x3000 + 4 * (stack >> shift);
                unsigned vector_pte = 0x3000 + 4 * (vector_address >> shift);
                unsigned fault_pte = stacking ? stack_pte : vector_pte;
                put(0x1000, 4, 0x200a);
                put(0x2000, 4, 0x300a);
                put(stack_pte, 4, (stack & ~((1u << shift) - 1)) | 0x19);
                put(vector_pte, 4, 0x10019);
                memset(ram + stack, 0xa5, 12);
                fail_at = physical_abort ? fault_pte : ~0u;
                if (!physical_abort)
                    put(fault_pte, 4, 0);

                Syn68kIntegerStep record = {
                    .vector = vector, .format = 2, .exception_pc = 0x12345678, .fault_address = 0x10203040};
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                assert(delivery.reason == (physical_abort ? SYN68K_DELIVERY_DOUBLE_FAULT : SYN68K_DELIVERY_ACCESS_FAULT));
                assert(cpu.halted == (physical_abort ? SYN68K_HALT_DOUBLE_FAULT : SYN68K_HALT_NONE));
                assert(cpu.pc == 0x8000 && EM_A7 == stack && delivery.stacking == stacking);
                assert(delivery.access.translation.fault == (physical_abort ? MMU040_PHYSICAL_ABORT : MMU040_INVALID));
                assert(delivery.access.translation.descriptor_address == fault_pte);
                assert(delivery.access.request == (stacking ? stack : vector_address) && delivery.access.fc == 5 &&
                       delivery.access.writing == stacking && !delivery.access.completed);
                assert(get(stack, 4) == (stacking ? 0xa5a5a5a5u : (sr << 16) | 0x1234u));
                assert(get(stack + 4, 4) == (stacking ? 0xa5a5a5a5u : 0x56782014u));
                assert(get(stack + 8, 4) == (stacking ? 0xa5a5a5a5u : 0x10203040u));
                if (physical_abort)
                    frozen(&cpu);
                ++cases;
            }
}

static void aligned_exception_stacks(unsigned mode)
{
    static const unsigned formats[] = {0, 2, 3, 7};
    static const unsigned vectors[] = {32, 3, 49, 2};
    const unsigned saved_sr = 0x2513;
    for (unsigned f = 0; f < sizeof formats / sizeof *formats; ++f)
        for (unsigned crossing = 0; crossing < 2; ++crossing) {
            const unsigned format = formats[f], vector = vectors[f];
            const unsigned length = format == 7 ? 60 : format ? 12 : 8;
            const unsigned stack = crossing ? 0x9ffc : 0x9f80;
            for (unsigned failed = 0; failed <= length; failed += 4) {
                Syn68kMappedCPU cpu = odd_stack_setup(mode, saved_sr, stack + length);
                put(vector * 4, 4, 0x8100);
                put(0x8100, 2, 0x4e73);
                const unsigned sr = COMPUTE_SR_FROM_CPU_STATE();
                memset(ram + stack, 0xa5, length);
                fail_at = failed == length ? ~0u : stack + failed;
                Syn68kIntegerStep record = {
                    .vector = vector, .format = format, .exception_pc = cpu.pc, .fault_address = 0x12345678};
                if (format == 7) {
                    record.access =
                        (Syn68kMMU040Access){.request = cpu.pc, .logical = cpu.pc, .size = 2, .fc = 6, .bus_error = 1};
                }

                uint32_t words[15] = {sr << 16 | cpu.pc >> 16, (cpu.pc & 0xffff) << 16 | format << 12 | vector * 4,
                                      record.fault_address};
                if (format == 7) {
                    words[2] = 0;
                    words[3] = 0x01460000;
                    words[5] = cpu.pc;
                }

                callbacks = 0;
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                assert(EM_A7 == stack);
                if (failed == length) {
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8100 && !cpu.halted);
                    assert(callbacks == length / 4 + 1);
                    Syn68kMappedRun run;
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == 0x8000);
                    assert(EM_A7 == stack + length && COMPUTE_SR_FROM_CPU_STATE() == sr);
                }
                else {
                    assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT && cpu.halted == SYN68K_HALT_DOUBLE_FAULT);
                    assert(cpu.pc == 0x8000 && delivery.stacking && delivery.access.bus_error);
                    assert(delivery.access.request == fail_at && delivery.access.logical == fail_at &&
                           delivery.access.size == 4 && !delivery.access.completed && delivery.access.fc == 5);
                    assert(callbacks == failed / 4 + 1);
                }
                for (unsigned offset = 0; offset < length; offset += 4)
                    assert(get(stack + offset, 4) == (offset < failed ? words[offset / 4] : 0xa5a5a5a5));
                ++cases;
            }
        }
}

static void aligned_master_interrupt(unsigned mode)
{
    const unsigned master = 0xa000, interrupt = 0xa100, vector = 27, resume = 0x12348000;
    Syn68kMappedCPU cpu = odd_stack_setup(mode, 0x3000, master + 8);
    cpu_state.isp = interrupt + 8;
    cpu_state.interrupt_pending[3] = 1;
    put(vector * 4, 4, 0x8100);
    put(0x8100, 2, 0x4e73);
    unsigned sr = COMPUTE_SR_FROM_CPU_STATE();

    Syn68kIntegerStep record = {.vector = vector, .exception_pc = resume};
    Syn68kMappedDelivery delivery;
    callbacks = 0;
    assert(syn68k_mapped_exception_enter(&cpu, &record, 3, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8100 && EM_A7 == interrupt);
    assert(cpu_state.msp == master && !cpu_state.interrupt_pending[3] && callbacks == 5);
    assert(get(master, 4) == (sr << 16 | resume >> 16));
    assert(get(interrupt, 4) == get(master, 4));
    assert(get(master + 4, 4) == (resume << 16 | vector * 4));
    assert(get(interrupt + 4, 4) == (resume << 16 | 0x1000 | vector * 4));

    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == resume);
    assert(EM_A7 == master + 8 && cpu_state.isp == interrupt + 8 && COMPUTE_SR_FROM_CPU_STATE() == sr);
    ++cases;
}

/* Both IRQ frames cross page boundaries. A failure on MSP must leave ISP
   untouched; a failure on ISP must retain the entire master frame. */
static void paged_master_interrupt(unsigned mode)
{
    enum { NO_FAULT, NONRESIDENT, WRITE_PROTECTED, BUS_ERROR };

    const unsigned vector = 27, level = 3, handler = 0x8100, saved_sr = 0x3211;
    for (unsigned page8k = 0; page8k < 2; ++page8k)
        for (unsigned failure = NO_FAULT; failure <= BUS_ERROR; ++failure)
            for (unsigned failed_beat = 0; failed_beat < (failure ? 4u : 1u); ++failed_beat) {
                const unsigned shift = page8k ? 13 : 12, page_size = 1u << shift;
                const unsigned master = 0x40000 - 4, interrupt = 0x80000 - 4;
                const unsigned logical[] = {master, master + 4, interrupt, interrupt + 4};
                const unsigned physical[] = {0x10000 - 4, 0x14000, 0x18000 - 4, 0x1c000};
                const unsigned frame[] = {saved_sr << 16, 0x80000000 | vector * 4, saved_sr << 16,
                                          0x80001000 | vector * 4};
                Syn68kMappedCPU cpu = odd_stack_setup(mode, saved_sr & ~31u, master + 8);
                cpu_state.isp = interrupt + 8;
                cpu_state.ccc = cpu_state.ccx = 1;
                cpu_state.interrupt_pending[level] = 1;
                mmu.dtt[0] = mmu.itt[0] = 0;
                mmu.srp = 0x1000;
                mmu.tc = 0x8000 | (page8k ? 0x4000 : 0);
                memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
                put(0x1000, 4, 0x2002);
                put(0x2000, 4, 0x3002);
                put(0x2004, 4, 0x4002);
                put(0x2008, 4, 0x5002);
                put(0x3000, 4, 0x6001);
                put(0x3000 + 4 * (0x8000 >> shift), 4, 0x8001);
                put(0x6000 + vector * 4, 4, handler);
                put(handler, 2, 0x4e73);
                unsigned pte[4];
                for (unsigned beat = 0; beat < 4; ++beat) {
                    unsigned table = 0x3000 + ((logical[beat] >> 18) << 12);
                    pte[beat] = table + 4 * ((logical[beat] & 0x3ffff) >> shift);
                    unsigned descriptor = (physical[beat] & ~(page_size - 1)) | 1;
                    if (beat == failed_beat && (failure == NONRESIDENT || failure == WRITE_PROTECTED))
                        descriptor = failure == NONRESIDENT ? 0 : descriptor | 4;
                    put(pte[beat], 4, descriptor);
                    put(physical[beat], 4, 0xa5a5a5a5);
                }
                fail_at = failure == BUS_ERROR ? physical[failed_beat] : ~0u;

                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == level && !run.completed);
                Syn68kIntegerStep record = {.vector = vector, .exception_pc = cpu.pc};
                Syn68kMappedDelivery delivery;
                checked_translations = 0;
                assert(syn68k_mapped_exception_enter(&cpu, &record, level, &delivery));
                unsigned expected_translations = failure ? failed_beat + 1 : 5;
                if (checked_translations != (mode ? 0u : expected_translations)) {
                    fprintf(stderr, "IRQ frame translation dispatch mode=%u failure=%u beat=%u: %u checked calls\n",
                            mode, failure, failed_beat, checked_translations);
                    abort();
                }
                unsigned written = failure ? failed_beat : 4;
                for (unsigned beat = 0; beat < 4; ++beat) {
                    assert(get(physical[beat], 4) == (beat < written ? frame[beat] : 0xa5a5a5a5));
                    unsigned bits = beat < written || (beat == failed_beat && failure == BUS_ERROR) ? 0x19 : 1;
                    if (beat == failed_beat && (failure == NONRESIDENT || failure == WRITE_PROTECTED))
                        bits = failure == NONRESIDENT ? 0 : 0x0d;
                    assert((get(pte[beat], 4) & 31) == bits);
                }

                if (failure) {
                    assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT && delivery.stacking);
                    assert(cpu.halted == SYN68K_HALT_DOUBLE_FAULT && cpu.pc == 0x8000);
                    assert(cpu_state.interrupt_pending[level] && !(get(0x3000, 4) & 8));
                    assert(delivery.access.request == logical[failed_beat] &&
                           delivery.access.logical == logical[failed_beat] && delivery.access.fc == 5 &&
                           delivery.access.size == 4 && !delivery.access.completed && delivery.access.writing);
                    assert(delivery.access.bus_error == (failure == BUS_ERROR));
                    assert(delivery.access.translation.fault == (failure == NONRESIDENT       ? MMU040_INVALID
                                                                 : failure == WRITE_PROTECTED ? MMU040_WRITE_PROTECTED
                                                                                              : MMU040_OK));
                    assert(EM_A7 == (failed_beat < 2 ? master : interrupt));
                    assert(cpu_state.isp == interrupt + 8);
                    assert((cpu_state.sr & 0x3700) == (failed_beat < 2 ? 0x3300u : 0x2300u));
                    if (failed_beat >= 2)
                        assert(cpu_state.msp == master);
                    frozen(&cpu);
                }
                else {
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler && EM_A7 == interrupt);
                    assert(cpu_state.msp == master && !cpu_state.interrupt_pending[level]);
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == 0x8000);
                    assert(EM_A7 == master + 8 && cpu_state.isp == interrupt + 8);
                    assert(COMPUTE_SR_FROM_CPU_STATE() == saved_sr);
                }
                ++cases;
            }
}

static void paged_fsave_restart(unsigned mode)
{
    const unsigned pc = 0x8000, handler = 0x8100, stack = 0xa000;
    const unsigned frame_lengths[] = {4, 4, 52, 100};
    const unsigned headers[] = {0, 0x41000000, 0x41300000, 0x41600000};
    for (unsigned page8k = 0; page8k < 2; ++page8k)
        for (unsigned form = 0; form < 4; ++form)
            for (unsigned decrement = 0; decrement < 2; ++decrement)
                for (unsigned high = 0; high < 2; ++high)
                    for (unsigned protect = 0; protect < 2; ++protect) {
                        unsigned size = frame_lengths[form], prefix = size == 4 ? 3 : 8;
                        unsigned page_size = page8k ? 8192 : 4096, boundary = 0x04000000 + page_size;
                        unsigned address = boundary - prefix;
                        unsigned lower = 0xa000 + page_size - prefix, upper = 0x10000;
                        unsigned descriptor = high ? 0x3004 : 0x3000;
                        unsigned valid = (high ? upper : 0xa000) | 0x59;
                        Syn68kMappedCPU cpu = setup(mode);
                        cpu_state.cacr = 0;
                        cpu_state.fpu.null_state = !form;
                        cpu_state.fpu.frame_size = form >= 2 ? size : 0;
                        cpu_state.fpu.pending_vector = form >= 2 ? 55 : 0;
                        for (unsigned i = 0; i < size; ++i)
                            cpu_state.fpu.frame[i] = 0x30 + i;
                        for (unsigned i = 0; i < 4; ++i)
                            cpu_state.fpu.frame[i] = headers[form] >> (24 - i * 8);
                        const Syn68kFPUState saved = cpu_state.fpu;
                        EM_A0 = address + (decrement ? size : 0);
                        mmu.tc = page8k ? 0xc000 : 0x8000;
                        mmu.srp = 0x1000;
                        memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
                        put(0x1008, 4, 0x200a);
                        put(0x2000, 4, 0x300a);
                        put(0x3000, 4, 0xa059);
                        put(0x3004, 4, 0x10059);
                        put(descriptor, 4, protect ? (valid & ~0x10u) | 4 : 0);
                        memset(ram + lower, 0xa5, prefix);
                        memset(ram + upper, 0xa5, size - prefix);
                        put(pc, 2, decrement ? 0xf320 : 0xf310);
                        put(8, 4, handler);
                        put(handler, 2, 0x23fc); /* MOVE.L #descriptor,(pte).L */
                        put(handler + 2, 4, valid);
                        put(handler + 6, 4, descriptor);
                        put(handler + 10, 2, 0xf518); /* PFLUSHA */
                        put(handler + 12, 2, 0x4e73); /* RTE */

                        Syn68kMappedRun run;
                        checked_translations = 0;
                        uint64_t executions = syn68k_native_execution_count();
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(mode ? !checked_translations : checked_translations > 0);
                        assert(syn68k_native_execution_count() == executions + !!mode);
                        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2);
                        for (unsigned i = 0; i < size; ++i)
                            assert(ram[i < prefix ? lower + i : upper + i - prefix] == 0xa5);
                        if (run.step.store_state != 5)
                            fprintf(stderr, "FSAVE mode=%u page8k=%u form=%u decrement=%u high=%u protect=%u state=%u next=%x pc=%x a0=%x request=%x fault=%u fc=%u null=%u\n",
                                    mode, page8k, form, decrement, high, protect, run.step.store_state, run.step.next,
                                    cpu.pc, EM_A0, run.step.access.request, run.step.access.translation.fault,
                                    run.step.access.fc, cpu_state.fpu.null_state);
                        assert(run.step.store_state == 5 && cpu.pc == pc && !run.completed);
                        assert(run.step.access.request == (high ? boundary : address) && !run.step.access.completed &&
                               run.step.access.writing && !run.step.access.bus_error);
                        assert(run.step.access.translation.fault ==
                               (protect ? MMU040_WRITE_PROTECTED : MMU040_INVALID));
                        assert(EM_A0 == address + (decrement ? size : 0));
                        assert(!memcmp(&saved, &cpu_state.fpu, sizeof saved));

                        Syn68kMappedDelivery delivery;
                        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler && EM_A7 == stack - 60);
                        assert(get(EM_A7 + 2, 4) == pc && get(EM_A7 + 6, 2) == 0x7008);
                        assert(get(EM_A7 + 12, 2) == 0x0405 && !get(EM_A7 + 14, 4) && !get(EM_A7 + 18, 2));
                        assert(get(EM_A7 + 20, 4) == (high ? boundary : address));
                        assert(syn68k_mapped_cpu_run(&cpu, 3, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == pc && EM_A7 == stack);
                        assert(!memcmp(&saved, &cpu_state.fpu, sizeof saved));
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == pc + 2 && EM_A0 == address);
                        assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
                        for (unsigned i = 0; i < size; ++i)
                            assert(ram[i < prefix ? lower + i : upper + i - prefix] == saved.frame[i]);
                        ++cases;
                    }
}

static void aligned_rte_header_faults(unsigned mode)
{
    static const unsigned formats[] = {0, 2, 3, 7};
    const unsigned stack = 0x9ffc, resume = 0x12348000, handler = 0x8100;
    for (unsigned f = 0; f < sizeof formats / sizeof *formats; ++f)
        for (unsigned bank = 0; bank < 2; ++bank)
            for (unsigned failure = 0; failure < 4; ++failure) {
                const unsigned offset = failure ? 4 : 0;
                const unsigned translated = failure >= 2;
                const unsigned format = formats[f], length = format == 7 ? 60 : format ? 12 : 8;
                const unsigned sr = bank ? 0x3000 : 0x2000;
                Syn68kMappedCPU cpu = odd_stack_setup(mode, sr, stack);
                const unsigned status = COMPUTE_SR_FROM_CPU_STATE();
                put(cpu.pc, 2, 0x4e73);
                put(8, 4, handler);
                if (translated)
                    put(handler, 2, 0xf518); /* PFLUSHA after the PTE repair. */
                put(handler + (translated ? 2 : 0), 2, 0x4e73);
                put(stack, 2, status);
                put(stack + 2, 4, resume);
                put(stack + 6, 2, format << 12);
                unsigned char original[60];
                memcpy(original, ram + stack, length);

                unsigned failing_pte = 0;
                if (translated) {
                    const unsigned page_shift = failure == 3 ? 13 : 12;
                    const unsigned page_size = 1u << page_shift;
                    mmu.tc = failure == 3 ? 0xc000 : 0x8000;
                    mmu.dtt[0] = 0;
                    mmu.srp = 0x1000;
                    memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
                    put(0x1000, 4, 0x2002);
                    put(0x2000, 4, 0x3002);
                    put(0x3000, 4, 1);
                    put(0x3000 + 4 * (stack >> page_shift), 4, (stack & ~(page_size - 1)) | 1);
                    failing_pte = 0x3000 + 4 * ((stack + offset) >> page_shift);
                }
                else
                    fail_at = stack + offset;
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_EXCEPTION && !run.completed && run.step.vector == 2);
                assert(run.step.exception_pc == 0x8000 && run.step.restartable_read && !run.step.rte_internal_fault);
                assert(run.step.access.request == stack + offset && run.step.access.logical == stack + offset &&
                       run.step.access.size == 4 && !run.step.access.completed && run.step.access.fc == 5);
                assert(run.step.access.bus_error == !translated && !run.step.access.writing);
                assert(run.step.access.translation.fault == (translated ? MMU040_INVALID : MMU040_OK));
                assert(EM_A7 == stack && cpu.pc == 0x8000 && COMPUTE_SR_FROM_CPU_STATE() == status);

                fail_at = ~0u;
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == handler && EM_A7 == stack - 60);
                assert(get(EM_A7 + 12, 2) == (translated ? 0x505 : 0x105) && get(EM_A7 + 20, 4) == stack + offset);
                if (translated)
                    put(failing_pte, 4, (stack + offset) | 1);
                assert(!memcmp(original, ram + stack, length));

                unsigned handler_budget = translated ? 2 : 1;
                assert(syn68k_mapped_cpu_run(&cpu, handler_budget, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == handler_budget && cpu.pc == 0x8000);
                assert(EM_A7 == stack && COMPUTE_SR_FROM_CPU_STATE() == status);
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == resume);
                assert(EM_A7 == stack + length && COMPUTE_SR_FROM_CPU_STATE() == status);
                assert(!memcmp(original, ram + stack, length));
                ++cases;
            }
}

static void odd_exception_stacks(unsigned mode)
{
    static const unsigned lengths[] = {2, 4, 2, 4};
    static const unsigned offsets[] = {0, 2, 6, 8, 12};
    static const unsigned beats[] = {0, 1, 2, 3, 5, 6, 7, 8, 9, 11, 12};

    for (unsigned vector = 2; vector <= 3; ++vector)
        for (unsigned bank = 0; bank < 3; ++bank)
            for (unsigned alignment = 0; alignment < 2; ++alignment)
                for (unsigned failed = 0; failed < sizeof beats / sizeof *beats; ++failed) {
                    unsigned stack = 0x9ffd + 2 * alignment;
                    unsigned saved_sr = bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0;
                    Syn68kMappedCPU cpu = odd_stack_setup(mode, saved_sr, stack + 12);
                    put(vector * 4, 4, 0x8100);
                    put(0x8100, 2, 0x4e73); /* RTE */
                    memset(ram + stack, 0xa5, 12);
                    fail_at = beats[failed] == 12 ? ~0u : stack + beats[failed];
                    callbacks = 0;

                    Syn68kIntegerStep record = {
                        .vector = vector, .format = 2, .exception_pc = cpu.pc, .fault_address = 0x12345678};
                    unsigned frame_fields[] = {saved_sr, cpu.pc, 0x2000 | vector * 4, record.fault_address};
                    Syn68kMappedDelivery delivery;
                    assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                    assert(EM_A7 == stack);
                    for (unsigned field = 0; field < 4; ++field)
                        for (unsigned byte = 0; byte < lengths[field]; ++byte) {
                            unsigned offset = offsets[field] + byte;
                            unsigned expected = offset < beats[failed]
                                                    ? (frame_fields[field] >> (8 * (lengths[field] - byte - 1))) & 255
                                                    : 0xa5;
                            assert(ram[stack + offset] == expected);
                        }
                    if (beats[failed] == 12) {
                        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && !cpu.halted && cpu.pc == 0x8100);
                        Syn68kMappedRun run;
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == 0x8000);
                        assert(EM_A7 == (bank ? stack + 12 : 0x9000) && COMPUTE_SR_FROM_CPU_STATE() == saved_sr);
                    }
                    else {
                        unsigned field = 0;
                        while (beats[failed] >= offsets[field + 1])
                            ++field;
                        assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT && delivery.stacking);
                        assert(cpu.halted == SYN68K_HALT_DOUBLE_FAULT && cpu.pc == 0x8000);
                        assert(delivery.access.fc == 5 && delivery.access.writing && delivery.access.bus_error);
                        assert(delivery.access.request == stack + offsets[field] &&
                               delivery.access.logical == fail_at && delivery.access.size == lengths[field] &&
                               delivery.access.completed == beats[failed] - offsets[field]);
                        /* A page-crossing field first writes its one-byte prefix, then replays it. */
                        unsigned crossing = alignment ? 0 : 2;
                        assert(callbacks == failed + 1 + (beats[failed] > crossing));
                    }
                    ++cases;
                }
}

static void exception_stack_translation(unsigned mode, int aligned)
{
    const unsigned boundary = 0xa000, prefix = aligned ? 4 : 3, stack = boundary - prefix;
    for (unsigned page8k = 0; page8k < 2; ++page8k)
        for (unsigned protect = 0; protect < 2; ++protect)
            for (unsigned bank = 0; bank < 3; ++bank) {
                unsigned saved_sr = bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0;
                Syn68kMappedCPU cpu = odd_stack_setup(mode, saved_sr, stack + 12);
                mmu.itt[0] = mmu.dtt[0] = 0;
                mmu.tc = page8k ? 0xc000 : 0x8000;
                mmu.srp = 0x1000;
                mmu.urp = 0x4000;
                memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
                unsigned shift = page8k ? 13 : 12;
                unsigned size = 1u << shift;
                unsigned lower_pte = 0x3000 + 4 * (stack >> shift);
                unsigned upper_pte = 0x3000 + 4 * (boundary >> shift);
                unsigned first_byte = 0xc000 + size - prefix;
                put(0x1000, 4, 0x2002);
                put(0x2000, 4, 0x3002);
                put(lower_pte, 4, 0xc001);
                put(upper_pte, 4, protect ? 0x10005 : 0);
                memset(ram + first_byte, 0xa5, prefix);
                memset(ram + 0x10000, 0xa5, 12 - prefix);
                fail_at = ~0u;

                Syn68kIntegerStep record = {.vector = 2, .format = 2, .exception_pc = 0x12345678};
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                assert(cpu.halted == SYN68K_HALT_DOUBLE_FAULT && cpu.pc == 0x8000 && EM_A7 == stack);
                assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT && delivery.stacking);
                assert(delivery.access.translation.fault == (protect ? MMU040_WRITE_PROTECTED : MMU040_INVALID));
                assert(delivery.access.fc == 5 && delivery.access.writing && !delivery.access.bus_error);
                assert(delivery.access.request == boundary - !aligned && delivery.access.logical == boundary &&
                       delivery.access.size == 4 && delivery.access.completed == !aligned);
                assert(get(first_byte, 2) == saved_sr && ram[first_byte + 2] == 0x12);
                if (aligned)
                    assert(ram[first_byte + 3] == 0x34);
                assert(get(lower_pte, 4) == 0xc019 && get(upper_pte, 4) == (protect ? 0x1000d : 0));
                for (unsigned i = 0; i < 12 - prefix; ++i)
                    assert(ram[0x10000 + i] == 0xa5);
                ++cases;
            }
}

static void odd_access_restart(unsigned mode)
{
    for (unsigned bank = 0; bank < 3; ++bank)
        for (unsigned beat = 1; beat <= 3; beat += 2) {
            unsigned sp = 0xa01d;
            unsigned saved_sr = bank ? 0x2000 | (bank == 2 ? 0x1000 : 0) : 0;
            Syn68kMappedCPU cpu = odd_stack_setup(mode, saved_sr, sp);
            EM_A0 = 0xb001;
            EM_D0 = 0xfeedbeef;
            put(0x8000, 2, 0x2018); /* MOVE.L (A0)+,D0 */
            put(0x8100, 2, 0x4e73); /* RTE */
            put(2 * 4, 4, 0x8100);
            put(0xb001, 4, 0x12345678);
            fail_at = 0xb001 + beat;

            Syn68kMappedRun run;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && run.step.format == 7);
            assert(run.step.restartable_read && run.step.access.completed == beat);
            assert(cpu.pc == 0x8000 && EM_A0 == 0xb001 && EM_D0 == 0xfeedbeef);

            Syn68kMappedDelivery delivery;
            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && !cpu.halted && cpu.pc == 0x8100);
            unsigned stack = sp - 60;
            assert(EM_A7 == stack && get(stack, 2) == saved_sr && get(stack + 2, 4) == 0x8000);
            assert(get(stack + 6, 2) == 0x7008);
            fail_at = ~0u;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == 0x8000);
            assert(EM_A7 == (bank ? sp : 0x9000) && COMPUTE_SR_FROM_CPU_STATE() == saved_sr);
            assert(EM_A0 == 0xb001 && EM_D0 == 0xfeedbeef);
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x8002);
            assert(EM_A0 == 0xb005 && EM_D0 == 0x12345678);
            ++cases;
        }
}

static void error_handler_prefetch(unsigned mode)
{
    for (unsigned vector = 2; vector <= 3; ++vector)
        for (unsigned half = 0; half < 2; ++half)
            for (unsigned irq = 0; irq < 3; ++irq)
                for (unsigned failed = 0; failed <= 4; ++failed) {
                    Syn68kMappedCPU cpu = setup(mode);
                    memory.cache = NULL;
                    memory.read = read_bus;
                    if (mode == 2)
                        native.ram = (Syn68kNative040RAM){0};
                    unsigned target = 0x8100 + half * 2;
                    put(vector * 4, 4, target);
                    for (unsigned i = 0; i < 8; ++i)
                        put(0x8100 + i * 2, 2, 0x7001); /* MOVEQ #1,D0 */
                    fail_at = ~0u;
                    Syn68kIntegerStep record = {.vector = vector, .format = 2, .exception_pc = cpu.pc};
                    Syn68kMappedDelivery delivery;
                    assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == target);

                    unsigned stack = EM_A7;
                    callbacks = 0;
                    fail_at = failed == 4 ? ~0u : 0x8100 + failed * 4;
                    cpu_state.interrupt_pending[7] = irq == 1;
                    irq_read_address = irq == 2 ? 0x8100 : ~0u;
                    Syn68kMappedRun run;
                    assert(syn68k_mapped_cpu_run(&cpu, 0, &run));
                    assert(!callbacks && cpu.pc == target);
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(cpu_state.interrupt_pending[7] == !!irq);
                    if (failed != 4) {
                        assert(run.reason == SYN68K_MAPPED_HALTED && cpu.halted == SYN68K_HALT_DOUBLE_FAULT);
                        assert(!run.completed && !run.opcode && EM_D0 == 0 && cpu.pc == target && EM_A7 == stack);
                        assert(run.step.vector == 2 && run.step.access.request == fail_at &&
                               run.step.access.size == 4 && run.step.access.fc == 6 && run.step.access.bus_error &&
                               callbacks == failed + 1);
                    }
                    else {
                        if (irq) {
                            assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == 7 && !run.completed);
                            assert(!run.opcode && cpu.pc == target && EM_A7 == stack && !EM_D0 && callbacks == 4);
                            assert(cpu.prefetch_valid == SYN68K_MAPPED_PREFETCH_WORDS - half);
                            cpu_state.interrupt_pending[7] = 0;
                            put(target, 2, 0x7003);
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        }
                        assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == target + 2);
                        assert(callbacks == 4 && EM_D0 == 1);
                        /* The remaining prefetched words survive successive budget stops. */
                        for (unsigned pc = target + 2; pc < 0x810e; pc += 2) {
                            put(pc, 2, 0x7003);
                            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                            assert(run.completed == 1 && cpu.pc == pc + 2 && EM_D0 == 1 && callbacks == 4);
                        }
                    }
                    ++cases;
                }
}

static void ordinary_handler_prefetch(unsigned mode)
{
    for (unsigned irq = 0; irq < 2; ++irq)
        for (unsigned beat = 1; beat < 4; ++beat) {
            Syn68kMappedCPU cpu = setup(mode);
            memory.cache = NULL;
            memory.read = read_bus;
            if (mode == 2)
                native.ram = (Syn68kNative040RAM){0};
            unsigned vector = irq ? 25 : 4;
            put(vector * 4, 4, 0x8100);
            put(2 * 4, 4, 0x8200);
            put(0x8100, 2, 0x7001); /* MOVEQ #1,D0 */
            put(0x8102, 2, 0x4e73); /* RTE to the interrupted PC */
            put(0x8200, 2, 0x4e73); /* RTE to the original handler */
            fail_at = ~0u;
            Syn68kIntegerStep record = {.vector = vector, .exception_pc = cpu.pc};
            Syn68kMappedDelivery delivery;
            assert(syn68k_mapped_exception_enter(&cpu, &record, irq, &delivery));
            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8100);

            unsigned original_frame = EM_A7;
            unsigned char saved[8];
            memcpy(saved, ram + original_frame, sizeof saved);
            unsigned failed = 0x8100 + beat * 4;
            callbacks = 0;
            fail_at = failed;
            Syn68kMappedRun run;
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(cpu.halted == (irq ? SYN68K_HALT_DOUBLE_FAULT : SYN68K_HALT_NONE));
            assert(run.reason == (irq ? SYN68K_MAPPED_HALTED : SYN68K_MAPPED_EXCEPTION) && !run.completed);
            assert(!run.opcode && !EM_D0 && cpu.pc == 0x8100 && EM_A7 == original_frame);
            assert(run.step.vector == 2 && run.step.format == 7 && run.step.restartable_read == !irq);
            assert(run.step.exception_pc == 0x8100 && run.step.fault_address == failed);
            assert(run.step.access.request == failed && run.step.access.size == 4 && run.step.access.fc == 6 &&
                   run.step.access.bus_error && callbacks == beat + 1);

            if (irq) {
                assert(!memcmp(saved, ram + original_frame, sizeof saved));
                frozen(&cpu);
                ++cases;
                continue;
            }

            fail_at = ~0u;
            assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
            assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8200);
            assert(EM_A7 == original_frame - 60 && get(EM_A7 + 2, 4) == 0x8100 && get(EM_A7 + 6, 2) == 0x7008);
            assert(get(EM_A7 + 12, 2) == 0x0106 && get(EM_A7 + 20, 4) == failed);
            assert(!memcmp(saved, ram + original_frame, sizeof saved));
            assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
            assert(run.completed == 1 && cpu.pc == 0x8100 && EM_A7 == original_frame && !EM_D0);
            assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
            assert(run.completed == 2 && cpu.pc == 0x8000 && EM_A7 == 0xa000 && EM_D0 == 1);
            ++cases;
        }
}

static void ordinary_handler_irq_order(unsigned mode)
{
    const unsigned first = 0x8100, bus_handler = 0x8200, irq_handler = 0x8300;
    const unsigned level = 7, irq_vector = 24 + level;
    for (unsigned source = 0; source < 2; ++source)
        for (unsigned low_word = 0; low_word < 2; ++low_word)
            for (unsigned failed = 0; failed <= 4; ++failed) {
                unsigned target = first + low_word * 2;
                Syn68kMappedCPU cpu = setup(mode);
                memory.cache = NULL;
                memory.read = read_bus;
                if (mode == 2)
                    native.ram = (Syn68kNative040RAM){0};
                put(4 * 4, 4, target);
                put(2 * 4, 4, bus_handler);
                put(irq_vector * 4, 4, irq_handler);
                put(target, 2, 0x7001); /* MOVEQ #1,D0 */
                put(target + 2, 2, 0x4e73);
                put(bus_handler, 2, 0x4e73);
                put(irq_handler, 2, 0x4e73);
                fail_at = ~0u;
                Syn68kIntegerStep record = {.vector = 4, .exception_pc = cpu.pc};
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == target);
                unsigned outer = EM_A7;

                irq_read_address = source ? first : ~0u;
                cpu_state.interrupt_pending[level] = !source;
                fail_at = failed == 4 ? ~0u : first + failed * 4;
                callbacks = 0;
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(cpu_state.interrupt_pending[level] && !run.completed && !run.opcode);
                assert(cpu.pc == target && EM_A7 == outer && !EM_D0);
                if (failed != 4) {
                    assert(run.reason == SYN68K_MAPPED_EXCEPTION && !run.interrupt_level && callbacks == failed + 1);
                    assert(run.step.vector == 2 && run.step.format == 7 && run.step.restartable_read);
                    assert(run.step.exception_pc == target && run.step.access.request == fail_at &&
                           run.step.access.fc == 6);
                    fail_at = ~0u;
                    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == bus_handler && EM_A7 == outer - 60);
                    assert(get(EM_A7 + 2, 4) == target && get(EM_A7 + 20, 4) == first + failed * 4);
                    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                    assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == level && !run.completed);
                    assert(cpu.pc == bus_handler && EM_A7 == outer - 60 && cpu_state.interrupt_pending[level]);
                    record = (Syn68kIntegerStep){.vector = irq_vector, .exception_pc = bus_handler};
                    assert(syn68k_mapped_exception_enter(&cpu, &record, level, &delivery));
                    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == irq_handler && EM_A7 == outer - 68);
                    assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
                    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 2 && cpu.pc == target);
                    assert(EM_A7 == outer && !cpu_state.interrupt_pending[level]);
                }
                else {
                    assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == level && callbacks == 4);
                    assert(cpu.prefetch_valid == SYN68K_MAPPED_PREFETCH_WORDS - low_word);
                    if (!source) {
                        record = (Syn68kIntegerStep){.vector = irq_vector, .exception_pc = target};
                        assert(syn68k_mapped_exception_enter(&cpu, &record, level, &delivery));
                        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == irq_handler &&
                               EM_A7 == outer - 8);
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == target);
                        assert(EM_A7 == outer && !cpu_state.interrupt_pending[level]);
                    }
                    else {
                        /* Reconsidering the IRQ must not refill the same handler. */
                        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                        assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == level && callbacks == 4);
                        put(target, 2, 0x7003);
                    }
                }
                cpu_state.interrupt_pending[level] = 0;
                assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 2 && cpu.pc == 0x8000 && EM_D0 == 1);
                assert(EM_A7 == 0xa000);
                ++cases;
            }
}

static void ordinary_handler_page_repair(unsigned mode)
{
    const unsigned target = 0xbffc, fault_page = 0xc000, repair = 0x8200;
    for (unsigned page8k = 0; page8k < 2; ++page8k) {
        Syn68kMappedCPU cpu = setup(mode);
        memory.cache = NULL;
        mmu.itt[0] = mmu.dtt[0] = 0;
        mmu.tc = page8k ? 0xc000 : 0x8000;
        mmu.srp = 0x1000;
        memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
        unsigned shift = page8k ? 13 : 12;
        put(0x1000, 4, 0x2002);
        put(0x2000, 4, 0x3002);
        for (unsigned page = 0; page < fault_page; page += 1u << shift)
            put(0x3000 + 4 * (page >> shift), 4, page | 1);
        unsigned missing_pte = 0x3000 + 4 * (fault_page >> shift);

        put(4 * 4, 4, target);
        put(2 * 4, 4, repair);
        put(target, 2, 0x7001); /* MOVEQ #1,D0 */
        put(target + 2, 2, 0x4e71);
        put(fault_page, 2, 0x7002); /* MOVEQ #2,D0 on the missing page */
        put(fault_page + 2, 2, 0x4e73);
        put(repair, 2, 0x2081);     /* MOVE.L D1,(A0) */
        put(repair + 2, 2, 0xf518); /* PFLUSHA */
        put(repair + 4, 2, 0x4e73);
        EM_A0 = missing_pte;
        EM_D1 = fault_page | 1;
        Syn68kIntegerStep record = {.vector = 4, .exception_pc = cpu.pc};
        Syn68kMappedDelivery delivery;
        assert(syn68k_mapped_exception_enter(&cpu, &record, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == target);
        unsigned original_frame = EM_A7;

        cpu_state.interrupt_pending[7] = 1;
        Syn68kMappedRun run;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && !run.completed && !cpu.halted && !EM_D0);
        assert(run.step.vector == 2 && run.step.format == 7 && run.step.restartable_read);
        assert(!run.interrupt_level && cpu_state.interrupt_pending[7]);
        cpu_state.interrupt_pending[7] = 0;
        assert(run.step.exception_pc == target && run.step.fault_address == fault_page);
        assert(run.step.access.request == fault_page && run.step.access.size == 4 && run.step.access.fc == 6);
        assert(run.step.access.translation.fault == MMU040_INVALID && !run.step.access.bus_error);
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == repair);
        assert(EM_A7 == original_frame - 60 && get(EM_A7 + 2, 4) == target);
        assert(get(EM_A7 + 12, 2) == 0x0506 && get(EM_A7 + 20, 4) == fault_page);
        assert(syn68k_mapped_cpu_run(&cpu, 3, &run));
        assert(run.completed == 3 && cpu.pc == target && EM_A7 == original_frame && !EM_D0);
        assert(get(missing_pte, 4) == (fault_page | 1));
        assert(syn68k_mapped_cpu_run(&cpu, 4, &run));
        assert(run.completed == 4 && cpu.pc == 0x8000 && EM_A7 == 0xa000 && EM_D0 == 2);
        ++cases;
    }
}

static void normal_controls(unsigned mode)
{
    for (unsigned level = 0; level < 3; ++level)
        for (unsigned way = 0; way < 4; ++way)
            for (unsigned enabled = 0; enabled < 2; ++enabled) {
                Syn68kMappedCPU cpu = prepare(mode, level, way, 0);
                cpu_state.cacr |= enabled ? 0x80000000 : 0;
                cache.lines[0][0][way].valid = enabled;
                put(0x8000, 2, 0x2010);
                EM_A0 = 0x04000040;
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && EM_D0 == 0x12345678 && !cpu.halted &&
                       cpu.pc == 0x8002);
                ++cases;
            }
}

static unsigned reset_reads;
static const uint32_t reset_bus_addresses[] = {0, 4, 0x8000, 0x8004, 0x8008, 0x800c};

static int reset_read(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                      unsigned fc)
{
    assert(reset_reads < sizeof reset_bus_addresses / sizeof reset_bus_addresses[0]);
    assert(address == reset_bus_addresses[reset_reads] && size == 4 && fc == (reset_reads < 2 ? 5u : 6u));
    ++reset_reads;
    return address != fail_at && physical_read(opaque, address, bytes, size, attributes, fc);
}

static void reset_boot(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    cpu.pc = 0x8ff0;
    cpu.halted = SYN68K_HALT_DESCRIPTOR_LOCKUP;
    cpu.stopped = cpu.movem_pending = cpu.movem_trace_pending = 1;
    cpu.handler_vector = 2;
    cpu.handler_pc = cpu.pc;
    cpu_state.sr = 0x9000;
    cpu_state.vbr = 0x3000;
    cpu_state.fpu.fpcr = 0x4000;
    cpu_state.fpu.fpsr = 0x01000080;
    cpu_state.fpu.fpiar = cpu.pc;
    cpu_state.fpu.frame_size = 52;
    cpu_state.fpu.pending_vector = 54;
    mmu.tc = 0xc000;
    mmu.atc[0][2][0] = (Syn68kMMU040Entry){.logical_page = 0x2000, .physical_page = 0x4000, .valid = 1, .shift = 13};
    const Syn68kMMU040Entry retained_atc = mmu.atc[0][2][0];
    Syn68kCache040Line* retained_line = &cache.lines[0][0][0];
    *retained_line = (Syn68kCache040Line){.address = 0x4000, .valid = 1, .dirty = 15};
    const Syn68kCache040Line cached = *retained_line;

    memory.read = reset_read;
    fail_at = ~0u;
    reset_reads = 0;
    put(0, 4, 0xa080);
    put(4, 4, 0x8000);
    put(0x8000, 2, 0x203c); /* MOVE.L #$1000,D0 */
    put(0x8002, 4, 0x1000);
    put(0x8006, 2, 0x4e7b); /* MOVEC D0,SRP */
    put(0x8008, 2, 0x0807);
    put(0x800a, 2, 0x223c); /* MOVE.L #$8000,D1 */
    put(0x800c, 4, 0x8000);
    put(0x8010, 2, 0x4e7b); /* MOVEC D1,TC */
    put(0x8012, 2, 0x1003);
    put(0x8014, 2, 0x74ff); /* The identity mapping would execute MOVEQ #-1,D2. */
    put(0x1000, 4, 0x2002);
    put(0x2000, 4, 0x3002);
    put(0x3020, 4, 0x9041);
    put(0x9014, 2, 0xf23c); /* FMOVE.B #2,FP0 via the guest mapping. */
    put(0x9016, 2, 0x5800);
    put(0x9018, 2, 0xa502);

    Syn68kMappedDelivery reset;
    assert(syn68k_mapped_cpu_reset(&cpu, &reset));
    assert(reset.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8000 && EM_A7 == 0xa080);
    assert(reset_reads == (mode == 2 ? 0u : 6u));
    assert(!cpu.halted && !cpu.stopped && !cpu.movem_pending && !cpu.movem_trace_pending && !cpu.handler_vector);
    assert(cpu.prefetch_valid == 8 && cpu_state.sr == 0x2700 && !cpu_state.vbr && !cpu_state.cacr);
    assert(mmu.tc == 0x4000 && !(mmu.itt[0] & 0x8000) && !(mmu.dtt[0] & 0x8000));
    assert(!memcmp(&retained_atc, &mmu.atc[0][2][0], sizeof retained_atc));
    assert(!memcmp(&cached, retained_line, sizeof cached));
    assert(cpu_state.fpu.null_state && !cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    assert(!cpu_state.fpu.fpcr && !cpu_state.fpu.fpsr && !cpu_state.fpu.fpiar);
    for (unsigned i = 0; i < 8; ++i) {
        assert(cpu_state.fpu.regs[i].exponent == 0x7fff);
        assert(cpu_state.fpu.regs[i].significand == UINT64_MAX);
    }

    memory.read = physical_read;
    memory.tables = (Syn68kMMU040Bus){ram, read_table, update_table};
    put(0x8000, 2, 0x4afc); /* Boot must consume the instruction fetched during reset. */
    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 5, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 5 && cpu.pc == 0x801a);
    assert(mmu.srp == 0x1000 && mmu.tc == 0x8000 && (get(0x3020, 4) & 8));
    assert(!EM_D2 && cpu_state.fpu.regs[0].exponent == 0x4000);
    assert(cpu_state.fpu.regs[0].significand == UINT64_C(0x8000000000000000));
    ++cases;
}

static void reset_faults(unsigned mode)
{
    unsigned count = sizeof reset_bus_addresses / sizeof reset_bus_addresses[0];
    for (unsigned failure = 0; failure <= count; ++failure) {
        Syn68kMappedCPU cpu = setup(mode);
        cpu.pc = 0x8ff0;
        memory.read = reset_read;
        if (mode == 2)
            native.ram = (Syn68kNative040RAM){0};
        fail_at = failure < count ? reset_bus_addresses[failure] : ~0u;
        reset_reads = 0;
        put(0, 4, 0xa080);
        put(4, 4, failure == count ? 0x8001 : 0x8000);
        Syn68kMappedDelivery reset;
        assert(syn68k_mapped_cpu_reset(&cpu, &reset));
        assert(reset.reason == SYN68K_DELIVERY_DOUBLE_FAULT && cpu.halted == SYN68K_HALT_DOUBLE_FAULT);
        assert(reset_reads == (failure == count ? 2u : failure + 1) && !cpu.prefetch_valid && !reset.stacking);
        assert(cpu.pc == (failure < 2 ? 0x8ff0u : failure == count ? 0x8001u : 0x8000u));
        assert(EM_A7 == (failure ? 0xa080u : 0xa000u));
        assert(reset.access.logical == (failure == count ? 0x8001u : fail_at));
        assert(reset.access.fc == (failure < 2 ? 5u : 6u));
        assert(reset.access.bus_error == (failure != count));
        Syn68kMappedRun run;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        assert(run.reason == SYN68K_MAPPED_HALTED && !run.completed);
        reset_reads = 0;
        fail_at = ~0u;
        put(4, 4, 0x8000);
        assert(syn68k_mapped_cpu_reset(&cpu, &reset));
        assert(reset.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8000 && !cpu.halted && reset_reads == count);
        ++cases;
    }
}

static void vectored_interrupt_order(unsigned mode)
{
    const unsigned vectors[] = {26, 24, 15, 200, 255, 0, 1, 2, 3};
    const unsigned lower = 0x8100, higher = 0x8200, level = 2;
    for (unsigned slot = 0; slot < sizeof vectors / sizeof vectors[0]; ++slot)
        for (unsigned master = 0; master < 2; ++master)
            for (unsigned during_refill = 0; during_refill < 2; ++during_refill) {
                unsigned vector = vectors[slot];
                Syn68kMappedCPU cpu = setup(mode);
                memory.cache = NULL;
                memory.read = read_bus;
                if (mode == 2)
                    native.ram = (Syn68kNative040RAM){0};
                fail_at = irq_read_address = ~0u;
                cpu_state.sr = master ? 0x3000 : 0x2000;
                cpu_state.isp = 0x9c00;
                cpu_state.interrupt_pending[level] = 1;
                put(vector * 4, 4, lower);
                put(31 * 4, 4, higher);
                put(lower, 2, 0xf23c); /* FMOVE.B #2,FP0 */
                put(lower + 2, 2, 0x5800);
                put(lower + 4, 2, 0xa502);
                put(lower + 6, 2, 0x4e73); /* RTE */
                put(higher, 2, 0x4e73);

                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == level && !run.completed);
                Syn68kIntegerStep record = {.vector = vector, .exception_pc = cpu.pc};
                Syn68kMappedDelivery delivery;
                assert(syn68k_mapped_exception_enter(&cpu, &record, level, &delivery));
                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == lower);
                assert((cpu_state.sr & 0x3700) == 0x2200 && !cpu_state.interrupt_pending[level]);
                assert(EM_A7 == (master ? 0x9bf8u : 0x9ff8u));
                assert(get(EM_A7 + 2, 4) == 0x8000);
                assert(get(EM_A7 + 6, 2) == ((master ? 0x1000u : 0u) | vector * 4));
                if (master) {
                    assert(cpu_state.msp == 0x9ff8 && get(0x9ffe, 2) == vector * 4);
                    assert(get(0x9ff8, 2) == 0x3000 && get(0x9ffa, 4) == 0x8000);
                }

                irq_read_address = during_refill ? lower : ~0u;
                cpu_state.interrupt_pending[7] = !during_refill;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == lower + 6);
                assert(cpu_state.interrupt_pending[7] && cpu_state.fpu.regs[0].exponent == 0x4000);
                assert(cpu_state.fpu.regs[0].significand == UINT64_C(0x8000000000000000));

                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == 7 && !run.completed);
                record = (Syn68kIntegerStep){.vector = 31, .exception_pc = cpu.pc};
                assert(syn68k_mapped_exception_enter(&cpu, &record, 7, &delivery));
                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == higher);
                assert(get(EM_A7 + 2, 4) == lower + 6 && get(EM_A7 + 6, 2) == 31 * 4);
                assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
                assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 2 && cpu.pc == 0x8000);
                assert(EM_A7 == 0xa000 && cpu_state.sr == (master ? 0x3000u : 0x2000u));
                assert(!cpu_state.interrupt_pending[7]);
                ++cases;
            }
}

static void vectored_interrupt_faults(unsigned mode)
{
    const unsigned handler = 0x8100;
    for (unsigned vector = 0; vector < 4; ++vector)
        for (unsigned failure = 0; failure < 4; ++failure) {
            Syn68kMappedCPU cpu = setup(mode);
            memory.cache = NULL;
            memory.read = read_bus;
            memory.write = write_bus;
            if (mode == 2)
                native.ram = (Syn68kNative040RAM){0};
            irq_read_address = ~0u;
            fail_at = failure == 0 ? 0x9ff8 : failure == 1 ? vector * 4 : ~0u;
            put(vector * 4, 4, handler + (failure == 3));
            Syn68kIntegerStep record = {.vector = vector, .exception_pc = cpu.pc};
            Syn68kMappedDelivery delivery;
            assert(syn68k_mapped_exception_enter(&cpu, &record, 3, &delivery));
            if (failure != 2) {
                assert(delivery.reason == SYN68K_DELIVERY_DOUBLE_FAULT);
                assert(cpu.halted == SYN68K_HALT_DOUBLE_FAULT && delivery.stacking == (failure == 0));
                assert(delivery.access.logical == (failure == 3 ? handler + 1 : fail_at));
            }
            else {
                assert(delivery.reason == SYN68K_DELIVERY_COMPLETE);
                fail_at = handler;
                Syn68kMappedRun run;
                assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
                assert(run.reason == SYN68K_MAPPED_HALTED && !run.completed && cpu.halted == SYN68K_HALT_DOUBLE_FAULT);
                assert(run.step.vector == 2 && run.step.fault_address == handler);
                assert(run.step.exception_pc == handler);
            }
            ++cases;
        }
}

static void interrupt_first_cache_push(unsigned mode)
{
    Syn68kMappedCPU cpu = setup(mode);
    put(26 * 4, 4, 0x8100);
    put(0x8100, 2, 0xf478); /* CPUSHA DC */
    put(0x8102, 2, 0x4e73);
    Syn68kCache040Line* dirty = &cache.lines[0][0][0];
    *dirty = (Syn68kCache040Line){.address = 0x9000, .valid = 1, .dirty = 15};
    memset(dirty->bytes, 0xa5, sizeof dirty->bytes);
    Syn68kIntegerStep record = {.vector = 26, .exception_pc = cpu.pc};
    Syn68kMappedDelivery delivery;
    assert(syn68k_mapped_exception_enter(&cpu, &record, 2, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == 0x8100);
    cpu_state.interrupt_pending[7] = 1;

    Syn68kMappedRun run;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 1 && cpu.pc == 0x8102);
    assert(!dirty->valid && get(0x9000, 4) == 0xa5a5a5a5 && get(0x900c, 4) == 0xa5a5a5a5);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_INTERRUPT && run.interrupt_level == 7 && !run.completed);
    ++cases;
}

int main(int argc, char** argv)
{
    assert(argc == 1 || argc == 2);
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc == 2 ? argv[1] : ""));
    uint64_t compiled = syn68k_native_compile_count(), hits = syn68k_aot_hit_count();
    for (unsigned mode = 0; mode < 3; ++mode) {
        instruction_lockups(mode);
        delivery_lockups(mode);
        double_faults(mode);
        ordinary_delivery_translation(mode);
        aligned_exception_stacks(mode);
        aligned_master_interrupt(mode);
        paged_master_interrupt(mode);
        paged_fsave_restart(mode);
        aligned_rte_header_faults(mode);
        odd_exception_stacks(mode);
        exception_stack_translation(mode, 0);
        exception_stack_translation(mode, 1);
        odd_access_restart(mode);
        error_handler_prefetch(mode);
        ordinary_handler_prefetch(mode);
        ordinary_handler_irq_order(mode);
        ordinary_handler_page_repair(mode);
        normal_controls(mode);
        reset_boot(mode);
        reset_faults(mode);
        vectored_interrupt_order(mode);
        vectored_interrupt_faults(mode);
        interrupt_first_cache_push(mode);
    }
    printf("%u descriptor-lockup/double-fault/halt/IRQ/reset cases passed; emitted=%llu hits=%llu\n", cases,
           (unsigned long long)(syn68k_native_compile_count() - compiled),
           (unsigned long long)(syn68k_aot_hit_count() - hits));
}
