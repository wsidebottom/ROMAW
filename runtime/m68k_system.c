/*+===================================================================
  File:      m68k_system.c

  Summary:   Runs a mapped 68040 from a physical RAM image.
  Classes:   None.
  Functions: ROMlib_run_m68k_system.
  Origin:    Original ROMAW integration with the Syn68k mapped 68040.
  Copyright and Legal notices: Applicable license: COPYING.
===================================================================+*/

#include "rsys/common.h"
#include "rsys/m68k_system.h"
#include "rsys/osutil.h"
#include "../syn68k/src/runtime/include/mapped-cpu.h"
#include "../syn68k/src/runtime/include/native040.h"
#include "syn68k_public.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned char* bytes;
    uint64_t size;
} M68kRAM;

static unsigned char* ram_span(M68kRAM* ram, uint32_t address, unsigned size)
{
    return (uint64_t)address + size <= ram->size ? ram->bytes + address : NULL;
}

static int read_ram(void* opaque, uint32_t address, unsigned char* bytes, unsigned size, uint32_t attributes,
                    unsigned fc)
{
    (void)attributes;
    (void)fc;
    const unsigned char* source = ram_span(opaque, address, size);
    if (!source)
        return 0;
    memcpy(bytes, source, size);
    return 1;
}

static int write_ram(void* opaque, uint32_t address, const unsigned char* bytes, unsigned size, uint32_t attributes,
                     unsigned fc)
{
    (void)attributes;
    (void)fc;
    unsigned char* target = ram_span(opaque, address, size);
    if (!target)
        return 0;
    memcpy(target, bytes, size);
    return 1;
}

static uint32_t load_long(const unsigned char* bytes)
{
    return (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3];
}

static int read_table(void* opaque, uint32_t address, uint32_t* value)
{
    const unsigned char* word = ram_span(opaque, address, 4);
    if (!word)
        return 0;
    *value = load_long(word);
    return 1;
}

static int update_table(void* opaque, uint32_t address, uint32_t value, int locked)
{
    unsigned char* word = ram_span(opaque, address, 4);
    if (!word)
        return 0;
    /* The standalone board runs all bus transactions on a single thread. */
    if (locked)
        value |= load_long(word);
    for (unsigned i = 0; i < 4; ++i)
        word[i] = value >> (24 - i * 8);
    return 1;
}

static int load_image(const char* path, M68kRAM* ram)
{
    FILE* file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "Unable to open 68040 RAM image %s.\n", path);
        return 0;
    }
    int loaded = 0;
    if (!_fseeki64(file, 0, SEEK_END)) {
        int64_t length = _ftelli64(file);
        if (length >= 8 && (uint64_t)length <= UINT64_C(0x100000000) && !_fseeki64(file, 0, SEEK_SET)) {
            ram->size = length;
            ram->bytes = malloc((size_t)length);
            loaded = ram->bytes && fread(ram->bytes, 1, (size_t)length, file) == (size_t)length;
        }
    }
    fclose(file);
    if (!loaded)
        fprintf(stderr, "Unable to load 68040 RAM image %s. The image must contain 8 bytes to 4 GiB.\n", path);
    return loaded;
}

typedef struct {
    Syn68kMMU040Memory* memory;
    uint32_t argument[2];
    unsigned fc;
    Syn68kMMU040Access access;
} M68kStringTrap;

static int read_string_byte(void* opaque, unsigned input, unsigned offset, unsigned char* byte)
{
    M68kStringTrap* source = opaque;
    uint32_t value = 0;
    source->access = syn68k_mmu040_read(source->memory, source->argument[input] + offset, source->fc, 1, 0, &value);
    if (source->access.bus_error || source->access.translation.fault != MMU040_OK)
        return 0;
    *byte = (unsigned char)value;
    return 1;
}

/* The RAM board can opt into these two register-based OS traps. All other
   A-line instructions still enter the guest's vector 10. */
static void mapped_string_trap(Syn68kMappedCPU* cpu, Syn68kMappedRun* run)
{
    unsigned opcode = run->opcode, selector = opcode & 0xf8ff;
    if (run->reason != SYN68K_MAPPED_EXCEPTION || run->step.vector != 10 || (selector != 0xa03c && selector != 0xa050))
        return;

    M68kStringTrap source = {.memory = cpu->memory, .argument = {EM_A0, EM_A1}, .fc = cpu_state.sr & 0x2000 ? 5 : 1};
    LONGINT relation;
    uint32_t pc = cpu->pc;
    if (!ROMlib_relstring_read(read_string_byte, &source, !!(opcode & 0x400), !(opcode & 0x200), EM_D0, &relation)) {
        uint16_t ssw;
        int cache_push = syn68k_mmu040_cache_push_ssw(&source.access, &ssw);
        run->step = (Syn68kIntegerStep){.next = pc,
                                        .exception_pc = pc,
                                        .fault_address = source.access.logical,
                                        .vector = 2,
                                        .format = 7,
                                        .access = source.access,
                                        .restartable_read = !cache_push,
                                        .cache_restart = cache_push};
        return;
    }

    EM_D0 = selector == 0xa03c ? relation != 0 : relation;
    cpu_state.ccc = cpu_state.ccv = 0;
    cpu_state.ccn = cpu_state.regs[0].sw.n < 0;
    cpu_state.ccnz = cpu_state.regs[0].sw.n != 0;
    cpu->pc = pc + 2;
    if (cpu_state.sr & 0x8000) {
        run->step = (Syn68kIntegerStep){
            .next = cpu->pc, .exception_pc = cpu->pc, .fault_address = pc, .vector = 9, .format = 2};
    }
    else {
        run->reason = SYN68K_MAPPED_BUDGET;
        ++run->completed;
    }
}

static int run_board(M68kRAM* ram, unsigned steps, int native, int toolbox)
{
    Syn68kMMU040 mmu = {0};
    Syn68kCache040 cache = {0};
    Syn68kMMU040Cache binding = {.state = &cache, .cacr = &cpu_state.cacr};
    Syn68kMMU040Memory memory = {.mmu = &mmu,
                                 .tables = {ram, read_table, update_table},
                                 .opaque = ram,
                                 .read = read_ram,
                                 .write = write_ram,
                                 .cache = &binding};
    Syn68kMMU040Native dispatch;
    if (native && !syn68k_native040_memory(&memory, &dispatch, (Syn68kNative040RAM){ram->bytes, 0, ram->size})) {
        fprintf(stderr, "Unable to initialize native 68040 execution.\n");
        return 1;
    }

    Syn68kMappedCPU cpu = {.memory = &memory, .native = !!native};
    Syn68kMappedDelivery delivery;
    if (!syn68k_mapped_cpu_reset(&cpu, &delivery) || delivery.reason != SYN68K_DELIVERY_COMPLETE) {
        fprintf(stderr, "68040 reset failed at $%08" PRIx32 ".\n", delivery.access.logical);
        return 1;
    }

    unsigned retired = 0;
    while (steps) {
        Syn68kMappedRun run;
        if (!syn68k_mapped_cpu_run(&cpu, steps, &run)) {
            fprintf(stderr, "Unable to run the mapped 68040 at $%08" PRIx32 ".\n", cpu.pc);
            return 1;
        }
        if (toolbox)
            mapped_string_trap(&cpu, &run);
        retired += run.completed;
        steps -= run.completed;
        if (run.reason == SYN68K_MAPPED_STOPPED) {
            printf("68040 STOP at $%08" PRIx32 ", retired=%u, compiled=%" PRIu64 ", aot_hits=%" PRIu64 "\n", cpu.pc,
                   retired, (uint64_t)syn68k_native_compile_count(), (uint64_t)syn68k_aot_hit_count());
            return 0;
        }
        if (run.reason == SYN68K_MAPPED_BUDGET)
            continue;
        if (run.reason != SYN68K_MAPPED_EXCEPTION && run.reason != SYN68K_MAPPED_INTERRUPT) {
            fprintf(stderr, "Mapped 68040 stopped at $%08" PRIx32 " with runtime status %d.\n", cpu.pc, run.reason);
            return 1;
        }
        if (!steps)
            break;
        /* Count exception entry in the budget even when no instruction retired. */
        --steps;
        if (run.reason == SYN68K_MAPPED_INTERRUPT)
            run.step = (Syn68kIntegerStep){.vector = 24 + run.interrupt_level, .exception_pc = cpu.pc};
        if (!syn68k_mapped_exception_enter(&cpu, &run.step, run.interrupt_level, &delivery) ||
            delivery.reason != SYN68K_DELIVERY_COMPLETE) {
            fprintf(stderr, "68040 exception vector %u could not be delivered at $%08" PRIx32 " (status %d).\n",
                    run.step.vector, cpu.pc, delivery.reason);
            return 1;
        }
    }
    fprintf(stderr, "68040 step budget exhausted at $%08" PRIx32 ".\n", cpu.pc);
    return 1;
}

int ROMlib_run_m68k_system(const char* image, unsigned steps, int native, int toolbox)
{
    M68kRAM ram = {0};
    int status = load_image(image, &ram) ? run_board(&ram, steps, native, toolbox) : 1;
    free(ram.bytes);
    return status;
}
