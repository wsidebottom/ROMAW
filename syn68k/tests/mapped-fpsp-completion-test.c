/*+===================================================================
  File:      mapped-fpsp-completion-test.c

  Summary:   Tests FPSP short and busy frame continuation through mapped FRESTORE and FSAVE.

  Classes:   None.

  Functions: main (test entry point); __wrap_syn68k_fpu_finish_frame (native path guard).

  Origin:    Syn68k regression suite.

  Copyright and Legal notices: MIT license identifier below.
===================================================================+*/

/* SPDX-License-Identifier: MIT */
/* Completed FPSP E1 frames retire without a zero-vector replay. */
#define main unused_mmu_fpu_main
#include "mmu040-fpu-test.c"
#undef main
#include "mapped-cpu.h"
#include "native040.h"
#include "jit-x64.h"
#include <stdlib.h>
#include "fpu-captured.h"

static int require_direct_restore;
int __real_syn68k_fpu_finish_frame(const Syn68kFPUFrame*, Syn68kMMU040Memory*, Syn68kFPUStep*);

int __wrap_syn68k_fpu_finish_frame(const Syn68kFPUFrame* frame, Syn68kMMU040Memory* memory, Syn68kFPUStep* result)
{
    assert(!require_direct_restore);
    return __real_syn68k_fpu_finish_frame(frame, memory, result);
}

static void completion_case(unsigned config, unsigned page, unsigned busy, unsigned post, unsigned precision,
                            unsigned rounding, unsigned mask, unsigned command_kind, unsigned flags_kind,
                            unsigned oldstate)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    int stale_conversion = busy == 5;
    int no_stage = busy >= 4;
    unsigned size = !busy || busy == 4 ? 52 : 100, base = physical(0x20040);
    int writeback = size == 100 && busy >= 2 && !no_stage;
    memset(ram + base, 0, size);
    put32(base, size == 100 ? 0x41600000 : 0x41300000);
    if (stale_conversion)
        ram[base + 8] = 0xfe;
    ram[base + size - 40] = 0x60;
    static const unsigned commands[] = {0x040e, 0x0401, 0x5c00}; /* FSIN, FINT, FMOVECR. */
    put32(base + size - 36, commands[command_kind] << 16);
    ram[base + size - 28] = (no_stage ? 0 : writeback ? 6 : 4) | (flags_kind & 1);
    ram[base + size - 27] = flags_kind & 2 ? 0x80 : 0; /* Optionally X. */
    put32(base + size - 12, 0x7fff0000);
    put32(base + size - 8, 0xc0000000);
    cpu_state.fpu.fpcr = precision * 0x40 + rounding * 0x10 + ((mask & 1) || mask == 4 ? 0x4000 : 0);
    cpu_state.fpu.fpsr = 0x08000088 | ((mask & 2) || mask == 4 ? 0x4000 : 0);
    if (writeback) {
        put32(base + 0x18, 0x3fff0000);
        put32(base + 0x1c, 0x80000000); /* Older E3 value = 1. */
        /* gen_except can derive CMDREG3 from the completed software opcode. */
        unsigned command = commands[command_kind];
        unsigned command3 = (command & 0x03c3) | ((command & 4) << 3) | ((command & 0x38) >> 1);
        put32(base + 0x34, (busy == 3 ? command3 : 0x0012) << 16);
        if (mask == 3)
            cpu_state.fpu.fpsr |= 0x1000;
    }
    cpu_state.fpu.fpiar = 0x12345678;
    for (unsigned r = 0; r < 8; ++r)
        cpu_state.fpu.regs[r] = (Syn68kFP80){0x4000 + r, UINT64_C(0x8000000000000000) + r};
    cpu_state.fpu.null_state = oldstate == 0;
    if (oldstate == 2) {
        cpu_state.fpu.frame_size = 52;
        cpu_state.fpu.pending_vector = 55;
        memset(cpu_state.fpu.frame, 0x69, sizeof cpu_state.fpu.frame);
    }
    Syn68kFPUState before = cpu_state.fpu;
    EM_A0 = 0x20040;
    EM_A1 = 0x20100;
    code_word(0x10000, post ? 0xf358 : 0xf350);
    code_word(0x10002, 0xf280); /* FNOP. */
    code_word(0x10004, 0);
    code_word(0x10006, 0xf311); /* FSAVE (A1). */
    memset(ram + physical(0x20100), 0xa5, 100);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    require_direct_restore = config & 1;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    require_direct_restore = 0;
    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
    assert(EM_A0 == 0x20040 + post * size && EM_A1 == 0x20100);
    if (writeback && mask != 3)
        before.regs[0] = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
    assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
    assert(before.fpcr == cpu_state.fpu.fpcr && before.fpsr == cpu_state.fpu.fpsr &&
           before.fpiar == cpu_state.fpu.fpiar && !cpu_state.fpu.null_state);
    unsigned expected_vector = stale_conversion         ? 0
                               : writeback && mask == 3 ? 53
                               : flags_kind != 3        ? 11
                               : !no_stage && mask >= 3 ? 54
                                                        : 0;
    if (writeback && mask != 3 && expected_vector)
        assert((cpu_state.fpu.frame[0x48] & 6) == 4);
    if (cpu_state.fpu.pending_vector != expected_vector || cpu_state.fpu.frame_size != (expected_vector ? size : 0)) {
        fprintf(stderr,
                "FPSP completion config=%u page=%u busy=%u post=%u precision=%u rounding=%u mask=%u "
                "command=%u flags=%u old=%u frame=%u pending=%u\n",
                config, page, busy, post, precision, rounding, mask, command_kind, flags_kind, oldstate,
                cpu_state.fpu.frame_size, cpu_state.fpu.pending_vector);
        abort();
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    if (expected_vector) {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == expected_vector && cpu.pc == 0x10002);
        cpu.pc = 0x10006; /* Run the handler's FSAVE without building an exception stack. */
    }
    else
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10006);

    uint8 expected_frame[100] = {0x41};
    unsigned save_size = 4;
    if (expected_vector) {
        unsigned skip = size == 100 && expected_vector == 54 ? 48 : 0;
        save_size = size - skip;
        memcpy(expected_frame, cpu_state.fpu.frame + skip, save_size);
        expected_frame[0] = 0x41;
        expected_frame[1] = save_size - 4;
        expected_frame[2] = expected_frame[3] = 0;
    }
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10008);
    assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    unsigned address = physical(0x20100);
    assert(!memcmp(ram + address, expected_frame, save_size));
    for (unsigned i = save_size; i < 100; ++i)
        assert(ram[address + i] == 0xa5);
    assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
    assert(before.fpcr == cpu_state.fpu.fpcr && before.fpsr == cpu_state.fpu.fpsr &&
           before.fpiar == cpu_state.fpu.fpiar);

    if (busy == 2 && expected_vector == 53 && flags_kind == 3) {
        /* The handler has acknowledged the older overflow. Restore its saved
           frame again with the younger SNAN still pending. */
        cpu_state.fpu.fpsr &= ~0x1000u;
        cpu.pc = 0x10000;
        EM_A0 = 0x20100;
        require_direct_restore = config & 1;
        assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
        require_direct_restore = 0;
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
        assert(EM_A0 == 0x20100 + post * size);
        assert(cpu_state.fpu.frame_size == size && cpu_state.fpu.pending_vector == 54);
        assert((cpu_state.fpu.frame[0x48] & 6) == 4);
        before.regs[0] = (Syn68kFP80){0x3fff, UINT64_C(0x8000000000000000)};
        assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
        assert(before.fpcr == cpu_state.fpu.fpcr && (before.fpsr & ~0x1000u) == cpu_state.fpu.fpsr &&
               before.fpiar == cpu_state.fpu.fpiar);
    }
}

static void software_writeback_case(unsigned config, unsigned page, unsigned post, unsigned precision, unsigned valid)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    const unsigned frame = 0x20040, base = physical(frame);
    memset(ram + base, 0, 100);
    put32(base, 0x41600000);
    put32(base + 0x18, 0x3fff0000);
    put32(base + 0x1c, 0xc0000000); /* Handler repaired WBTEMP to 1.5. */
    put32(base + 0x28, 0x13572468);
    put32(base + 0x34, (valid ? 0x01b2u : 0x01b1u) << 16);
    put32(base + 0x40, 0x05a60000); /* FSCALE.X FP1,FP3 with a software-generated CMDREG3. */
    ram[base + 0x48] = 3;           /* E3 and S */
    ram[base + 0x49] = 0x80;        /* X */
    cpu_state.fpu.fpcr = precision << 6;
    cpu_state.fpu.fpsr = 0x08980088; /* The handler has acknowledged the arithmetic exception. */
    cpu_state.fpu.fpiar = 0x12345678;
    cpu_state.fpu.regs[3] = (Syn68kFP80){0x4001, UINT64_C(0x8000000000000000)};
    Syn68kFPUState before = cpu_state.fpu;
    EM_A0 = frame;
    code_word(0x10000, post ? 0xf358 : 0xf350);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    require_direct_restore = (config & 1) && valid;
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    require_direct_restore = 0;
    if (valid) {
        assert(run.reason == SYN68K_MAPPED_BUDGET && cpu.pc == 0x10002);
        assert(EM_A0 == frame + 100 * post && !cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
        before.regs[3] = (Syn68kFP80){0x3fff, UINT64_C(0xc000000000000000)};
        assert(!memcmp(before.regs, cpu_state.fpu.regs, sizeof before.regs));
        assert(cpu_state.fpu.fpsr == before.fpsr && cpu_state.fpu.fpcr == before.fpcr &&
               cpu_state.fpu.fpiar == before.fpiar && !cpu_state.fpu.null_state);
    }
    else {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 14);
        assert(cpu.pc == 0x10000 && EM_A0 == frame && !memcmp(&before, &cpu_state.fpu, sizeof before));
    }
}

static void operr_integer_endpoint(unsigned config, unsigned page, unsigned width, unsigned interrupted, unsigned endpoint)
{
    memory.native = NULL;
    memory.cache = NULL;
    fixture(page, 1);
    const unsigned operand = 0x20200, output = 0x20600, stack = 0x20400;
    const unsigned access_handler = 0x10100, operr_handler = 0x10140, next = 0x10004;
    unsigned format = width == 8 ? 6 : width == 16 ? 4 : 0;
    uint32_t integer = UINT32_MAX << (width - 1);
    uint64_t mantissa = UINT64_MAX << (width - 1);
    unsigned source_exp = 0x3ffe + width + !endpoint;
    cpu_state.fpu.regs[0] = (Syn68kFP80){0x8000 | source_exp, UINT64_C(0x8000000000000000)};
    EM_A0 = operand;
    EM_A1 = output;
    EM_A7 = stack;
    EM_D0 = integer;
    cpu_state.vbr = 0x20800;
    put32(physical(cpu_state.vbr + 8), access_handler);
    put32(physical(cpu_state.vbr + 52 * 4), operr_handler);
    code_word(0x10000, 0xf210);
    code_word(0x10002, 0x6000 | format << 10); /* FMOVE.B/W/L FP0,(A0). */
    code_word(access_handler, width == 8 ? 0x1080 : width == 16 ? 0x3080 : 0x2080); /* Complete WB1. */
    code_word(access_handler + 2, 0x4e73);
    code_word(operr_handler, 0xf311); /* FSAVE (A1). */
    code_word(operr_handler + 2, 0x4e73);
    memset(ram + physical(operand), 0xa5, 4);
    memset(ram + physical(output), 0xa5, 100);
    Syn68kMMU040Native native;
    if (config & 2)
        assert(syn68k_native040_memory(&memory, &native, (Syn68kNative040RAM){0}));
    Syn68kMappedCPU cpu = {.pc = 0x10000, .memory = &memory, .native = config & 1};
    Syn68kMappedRun run;
    Syn68kMappedDelivery delivery;
    if (interrupted)
        fail_physical = physical(operand);
    assert(syn68k_mapped_cpu_run(&cpu, 1, &run));
    if (interrupted) {
        assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 2 && run.step.fpu_vector == 52);
        assert(run.step.fpu_ea == operand && run.step.access.value == (integer & (UINT32_MAX >> (32 - width))));
        fail_physical = UINT32_MAX;
        assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
        assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == access_handler && EM_A7 == stack - 60);
        assert(ram[physical(EM_A7 + 12)] & 0x80); /* CP */
        assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
    }
    assert(run.reason == SYN68K_MAPPED_EXCEPTION && run.step.vector == 52 && run.step.format == 3 &&
           cpu.pc == next && run.step.exception_pc == next && run.step.fault_address == operand);
    assert(syn68k_mapped_exception_enter(&cpu, &run.step, 0, &delivery));
    assert(delivery.reason == SYN68K_DELIVERY_COMPLETE && cpu.pc == operr_handler && EM_A7 == stack - 12);
    assert(syn68k_mapped_cpu_run(&cpu, 2, &run));
    assert(run.reason == SYN68K_MAPPED_BUDGET && run.completed == 2 && cpu.pc == next && EM_A7 == stack);
    assert(!cpu_state.fpu.frame_size && !cpu_state.fpu.pending_vector);
    unsigned address = physical(operand);
    assert(ram[address] == 0x80);
    for (unsigned i = 1; i < 4; ++i)
        assert(ram[address + i] == (i < width / 8 ? 0 : 0xa5));

    const unsigned frame = physical(output);
    assert(ram[frame] == 0x41 && ram[frame + 1] == 0x60);
    assert(ram[frame + 0x58] == ((0x8000 | source_exp) >> 8) && ram[frame + 0x59] == (source_exp & 0xff) &&
           ram[frame + 0x5c] == 0x80); /* ETEMP retains the original source. */
    const unsigned offsets[] = {0x18, 0x4c}; /* WBTEMP and FPTEMP */
    for (unsigned i = 0; i < sizeof offsets / sizeof *offsets; ++i) {
        unsigned field = frame + offsets[i];
        uint64_t significand = 0;
        for (unsigned byte = 0; byte < 8; ++byte)
            significand = significand << 8 | ram[field + 4 + byte];
        int special = ram[field] == 0xc0 && !ram[field + 1] && significand == mantissa;
        assert(special == (int)endpoint);
    }
    memory.native = NULL;
}

int main(int argc, char** argv)
{
    assert(argc == 1 || argc == 3);
    assert(!_putenv_s("SYN68K_AOT_CACHE", argc == 3 ? argv[1] : ""));
    uint64_t compiled = syn68k_native_compile_count(), hits = syn68k_aot_hit_count();
    unsigned count = 0;
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned width = 8; width <= 32; width *= 2)
                for (unsigned interrupted = 0; interrupted < 2; ++interrupted)
                    for (unsigned endpoint = 0; endpoint < 2; ++endpoint) {
                        operr_integer_endpoint(config, page, width, interrupted, endpoint);
                        ++count;
                    }
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned busy = 0; busy < 6; ++busy)
                for (unsigned post = 0; post < 2; ++post)
                    for (unsigned precision = 0; precision < 3; ++precision)
                        for (unsigned rounding = 0; rounding < 4; ++rounding)
                            for (unsigned mask = 0; mask < 5; ++mask)
                                for (unsigned command = 0; command < 3; ++command)
                                    for (unsigned flags = 0; flags < 4; ++flags)
                                        for (unsigned oldstate = 0; oldstate < 3; ++oldstate) {
                                            if (busy == 3 && (mask != 3 || flags != 3))
                                                continue; /* A pending E3 needs no arithmetic writeback. */
                                            completion_case(config, page, busy, post, precision, rounding, mask,
                                                            command, flags, oldstate);
                                            ++count;
                                        }
    for (unsigned config = 0; config < 4; ++config)
        for (unsigned page = 0; page < 2; ++page)
            for (unsigned post = 0; post < 2; ++post)
                for (unsigned precision = 0; precision < 3; ++precision)
                    for (unsigned valid = 0; valid < 2; ++valid) {
                        software_writeback_case(config, page, post, precision, valid);
                        ++count;
                    }
    uint64_t emitted = syn68k_native_compile_count() - compiled, loaded = syn68k_aot_hit_count() - hits;
    if (argc == 3)
        assert(atoi(argv[2]) ? !emitted && loaded : emitted);
    printf("%u FPSP-completed E1/mask/flags/idle/next-instruction/save/OPERR cases passed; emitted=%llu hits=%llu\n", count,
           (unsigned long long)emitted, (unsigned long long)loaded);
    return 0;
}
