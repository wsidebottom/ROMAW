# +===================================================================
# File:      m68k-system-test.py
#
# Summary:   Exercises ROMAW's mapped 68040 RAM-image startup and guest restart.
# Classes:   None.
# Functions: main and local fixture helpers.
# Origin:    Original ROMAW synthetic firmware fixture.
# Copyright and Legal notices: Applicable license: COPYING.
# ===================================================================+

import os
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile


def firmware():
    data = bytearray(0xE000)

    def put(address, *words):
        struct.pack_into(f">{len(words)}H", data, address, *words)

    put(0, 0, 0xA080, 0, 0x8000, 0, 0x6000)
    put(0x1000, 0, 0x2002)
    put(0x2000, 0, 0x3002)
    for page, physical in ((0, 0), (3, 0x3000), (6, 0x6000), (8, 0x9000), (10, 0xB000)):
        put(0x3000 + page * 4, 0, physical | 0x41)

    # Select the supervisor root and enable translation. The next instruction
    # lives in a different physical page after MOVEC writes TC.
    put(0x8000, 0x203C, 0, 0x1000, 0x4E7B, 0x0807, 0x223C, 0, 0x8000, 0x4E7B, 0x1003)
    put(0x8014, 0x4E72, 0x2700)
    put(0x9014, 0xF23C, 0x5800, 0xA502)  # FMOVE.B #2,FP0
    put(0x901A, 0x2439, 2, 0)  # MOVE.L $20000.L,D2, initially nonresident
    put(0x9020, 0x0C82, 0x1234, 0x5678, 0x6610)  # CMPI.L / BNE.S failure
    put(0x9028, 0xF200, 0x6000, 0x0C80, 0, 2, 0x6604)  # FMOVE.L FP0,D0 / compare
    put(0x9034, 0x4E72, 0x2700, 0x4E72, 0x2700)  # success and failure STOPs

    # Repair the missing data page without host intervention, then retry the
    # faulting MOVE.L through the guest's format-7 frame.
    put(0x6000, 0x23FC, 0, 0xD041, 0, 0x3080, 0xF518, 0x4E73)
    put(0xD000, 0x1234, 0x5678)
    return data


def string_board():
    data = firmware()
    data.extend(bytes(0x2000))

    def put(address, *words):
        struct.pack_into(f">{len(words)}H", data, address, *words)

    put(10 * 4, 0, 0x7000)
    put(0x301C, 0, 0x7041)  # Map the guest A-line handler when host services are disabled.
    put(0x307C, 0, 0xC041)  # Last byte of this page is the first input byte.
    put(0x3084, 0, 0xE041)
    put(0x7000, 0x4E72, 0x2700)
    data[0xCFFF] = ord("A")
    data[0xD000:0xD003] = b"bCd"
    data[0xE000:0xE004] = b"abcd"
    data[0xE010:0xE014] = b"Zzzz"

    # The first mismatch must finish without asking for the nonresident tail.
    words = [0x41F9, 1, 0xFFFF, 0x43F9, 2, 0x1010, 0x203C, 4, 4, 0xA03C]
    fail_branches = []

    def fail_if(condition):
        fail_branches.append((len(words), condition))
        words.append(0)

    fail_if(0x6700)  # BEQ.S, EqualString sets Z only for equality.
    words.extend((0x4AB9, 0, 0x3080))  # TST.L $3080.L, still nonresident.
    fail_if(0x6600)

    # A matching prefix must read the next page. The guest vector-2 code
    # repairs it and RTE reexecutes the same A-line instruction.
    words.extend((0x43F9, 2, 0x1000, 0x203C, 4, 4, 0xA03C))
    fail_if(0x6600)
    words.extend((0x203C, 4, 4, 0xA450))  # RelString with case sensitivity.
    fail_if(0x6700)
    words.extend((0x4E72, 0x2700))
    failure = len(words)
    words.extend((0x4E72, 0x2700))
    for pos, condition in fail_branches:
        words[pos] = condition | (failure - pos - 1) * 2
    put(0x9014, *words)
    return data, 0x8014 + failure * 2


def fpu_board():
    data = firmware()
    values = (
        (0x8000, 0, 0),  # Negative zero.
        (0x8000, 0x8000000000000001, 0x8000000000000001),
        (0x7FFF, 0, 0),  # Infinity with the integer bit clear.
        (0xFFFF, 0x40123456789ABCDE, 0x40123456789ABCDE),
        (0x7FFF, 0x80123456789ABCDE, 0xC0123456789ABCDE),  # Masked signaling NaN.
    )
    words = [0x41F9, 0, 0xA040, 0x43F9, 0, 0xA000]  # Source A0 and result A1.
    fail_branches = []
    for index, (exponent, source, result) in enumerate(values):
        struct.pack_into(">HHQ", data, 0xB040 + 12 * index, exponent, 0, source)
        # Raw FMOVEM loads FP0, then FMOVE copies it to FP1 and stores FP1.
        words.extend((0xF218, 0xD080, 0xF200, 0x0080, 0xF211, 0x6880))
        for offset, bits in ((0, exponent << 16), (4, result >> 32), (8, result & 0xFFFFFFFF)):
            words.extend((0x0CB9, bits >> 16, bits & 0xFFFF, 0, 0xA000 + offset))
            fail_branches.append(len(words))
            words.extend((0x6600, 0))
    words.extend((0x41F9, 0, 0xA100))
    for index, stage in enumerate((0, 2)):
        frame = 0xB100 + 100 * index
        struct.pack_into(">I", data, frame, 0x41600000)
        data[frame + 8] = 0xFE  # FPSP continuation.
        struct.pack_into(">H", data, frame + 0x40, 0x0022)  # FADD ETEMP to FPTEMP.
        data[frame + 0x48] = stage
        struct.pack_into(">HHQHHQ", data, frame + 0x4C, 0x4000, 0, 1 << 63, 0x3FFF, 0, 1 << 63)
        struct.pack_into(">HHQ", data, frame + 0x18, 0x3FFF, 0, 1 << 63)
        struct.pack_into(">H", data, frame + 0x34, 0x0012)  # E3 writeback to FP0.
        words.extend((0xF23C, 0x9000, 0, 0x4000))  # Enable SNAN.
        words.extend((0xF23C, 0x8800, 0, 0x4008))  # Saved FPSR has stale SNAN.
        words.extend((0xF358, 0xF200, 0x6000))  # FRESTORE (A0)+ and FMOVE.L FP0,D0.
        words.extend((0x0C80, 0, 3))
        fail_branches.append(len(words))
        words.extend((0x6600, 0))
    # Save the integer destination exception frame before returning to the
    # caller. Check the fields used by Motorola's OPERR handler.
    struct.pack_into(">I", data, 52 * 4, 0x6200)
    struct.pack_into(">HH", data, 0x6200, 0xF311, 0x4E73)  # FSAVE (A1); RTE
    words.extend((0x41F9, 0, 0xA200, 0x43F9, 0, 0xA240))
    for width, fmt in ((8, 6), (16, 4), (32, 0)):
        integer = (-1 << (width - 1)) & 0xFFFFFFFF
        words.extend((0xF23C, 0x4000, integer >> 16, integer & 0xFFFF))  # FMOVE.L #minimum,FP0
        words.extend((0xF210, 0x6000 | fmt << 10))  # FMOVE.B/W/L FP0,(A0)
        for field in (0x18, 0x4C):  # WBTEMP and FPTEMP
            for offset, bits in ((0, 0xC0000000), (4, 0xFFFFFFFF), (8, integer)):
                words.extend((0x0CB9, bits >> 16, bits & 0xFFFF, 0, 0xA240 + field + offset))
                fail_branches.append(len(words))
                words.extend((0x6600, 0))
    # A masked integer SNAN is still posted. The handler saves its frame
    # after the hardware write of the unrounded mantissa bits.
    struct.pack_into(">I", data, 54 * 4, 0x6200)
    struct.pack_into(">HHQ", data, 0xB3C0, 0xFFFF, 0, 0x8123456789ABCDEF)
    words.extend((0x45F9, 0, 0xA3C0, 0xF212, 0xD080))  # LEA; FMOVEM.X (A2),FP0
    words.extend((0xF23C, 0x9000, 0, 0))  # Disable all user exception enables.
    words.extend((0xF210, 0x6000))  # FMOVE.L FP0,(A0)
    for address, bits in (
        (0xA200, 0x81234567),  # Raw hardware result before FPSP repair.
        (0xA298, 0xFFFF0000),
        (0xA29C, 0xC1234567),
        (0xA2A0, 0x89ABCDEF),
    ):
        words.extend((0x0CB9, bits >> 16, bits & 0xFFFF, 0, address))
        fail_branches.append(len(words))
        words.extend((0x6600, 0))
    # Enable floating-format SNAN and observe the pre-instruction frame.
    struct.pack_into(">6H", data, 0x6220, 0x222F, 2, 0x342F, 6, 0xF311, 0x4E73)
    words.extend((0x23FC, 0, 0x6220, 0, 54 * 4))  # Install the observing handler.
    words.extend((0xF23C, 0x9000, 0, 0x4000))
    for command in (0x6400, 0x6800, 0x7400):  # FMOVE.S, FMOVE.X, FMOVE.D
        words.extend((0xF210, command))
        words.extend((0x0CB9, 0x8123, 0x4567, 0, 0xA200))
        fail_branches.append(len(words))
        words.extend((0x6600, 0))
        pending_pc = 0x8014 + 2 * len(words)
        words.extend((0xF280, 0, 0x0C81, 0, pending_pc))  # FNOP; CMP.L saved PC,D1.
        fail_branches.append(len(words))
        words.extend((0x6600, 0, 0x0C42, 0x00D8))  # Compare saved format/vector in D2.
        fail_branches.append(len(words))
        words.extend((0x6600, 0))
    # Register sources retain their sign and original payload in ETEMP.
    register_sources = (
        ((0x263C, 0xFFA1, 0x2345, 0xF203, 0x4480), 0xA1234500, 0),  # FMOVE.S D3,FP1
        ((0xF212, 0xD080, 0xF200, 0x0080), 0x81234567, 0x89ABCDEF),  # FMOVEM.X; FMOVE.X FP0,FP1
    )
    for program, payload_high, payload_low in register_sources:
        words.extend(program)
        pending_pc = 0x8014 + 2 * len(words)
        words.extend((0xF280, 0, 0x0C81, 0, pending_pc))
        fail_branches.append(len(words))
        words.extend((0x6600, 0, 0x0C42, 0x00D8))
        fail_branches.append(len(words))
        words.extend((0x6600, 0))
        for address, bits in (
            (0xA240, 0x41300000),
            (0xA268, 0xFFFF0000),
            (0xA26C, payload_high),
            (0xA270, payload_low),
        ):
            words.extend((0x0CB9, bits >> 16, bits & 0xFFFF, 0, address))
            fail_branches.append(len(words))
            words.extend((0x6600, 0))
    words.extend((0x4E72, 0x2700))
    failure = len(words)
    words.extend((0x4E72, 0x2700))
    for branch in fail_branches:
        words[branch + 1] = 2 * (failure - branch - 1)
    struct.pack_into(f">{len(words)}H", data, 0x9014, *words)
    return data, 0x8014 + 2 * failure


def windows_path(path):
    return subprocess.check_output(["wslpath", "-w", str(path)], text=True).strip()


def main():
    executable = Path(sys.argv[1]).resolve(strict=True)
    out = Path(sys.argv[2]).resolve()
    out.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="m68k-system-", dir=out) as temp:
        work = Path(temp)
        image = work / "paged-board.img"
        image.write_bytes(firmware())
        cache = work / "aot"
        cache.mkdir()
        home = work / "home"
        home.mkdir()

        def launch(name, *options, expected=0, aot=False, board=image):
            env = os.environ.copy()
            env["SYN68K_AOT_CACHE"] = windows_path(cache) if aot else ""
            env["USERPROFILE"] = windows_path(home)
            env["WSLENV"] = ":".join(filter(None, (env.get("WSLENV"), "SYN68K_AOT_CACHE", "USERPROFILE")))
            result = subprocess.run(
                [str(executable), "-m68k-system", windows_path(board), *options],
                cwd=work,
                env=env,
                text=True,
                capture_output=True,
                timeout=60,
                check=False,
            )
            report = result.stdout + result.stderr
            (out / f"{name}.log").write_text(report, encoding="utf-8")
            assert result.returncode == expected, report
            assert "win_exception" not in report, report
            return report

        def stopped(report):
            stats = re.search(r"68040 STOP at \$00008038, retired=15, compiled=(\d+), aot_hits=(\d+)", report)
            assert stats, report
            return tuple(map(int, stats.groups()))

        assert stopped(launch("checked", "-notnative")) == (0, 0)
        compiled, hits = stopped(launch("jit"))
        assert compiled and not hits
        compiled, _ = stopped(launch("cold-aot", aot=True))
        assert compiled
        compiled, hits = stopped(launch("warm-aot", aot=True))
        assert not compiled and hits

        strings = work / "string-board.img"
        data, stop = string_board()
        strings.write_bytes(data)

        def compared(report):
            stats = re.search(rf"68040 STOP at \${stop:08x}, retired=\d+, compiled=(\d+), aot_hits=(\d+)", report)
            assert stats, report
            return tuple(map(int, stats.groups()))

        assert "68040 STOP at $00007004" in launch("guest-aline", board=strings)
        assert compared(launch("toolbox-checked", "-m68k-toolbox", "-notnative", board=strings)) == (0, 0)
        compiled, hits = compared(launch("toolbox-jit", "-m68k-toolbox", board=strings))
        assert compiled and not hits
        compiled, _ = compared(launch("toolbox-cold-aot", "-m68k-toolbox", board=strings, aot=True))
        assert compiled
        compiled, hits = compared(launch("toolbox-warm-aot", "-m68k-toolbox", board=strings, aot=True))
        assert not compiled and hits
        fpu = work / "fpu-board.img"
        data, stop = fpu_board()
        fpu.write_bytes(data)
        assert compared(launch("fpu-checked", "-notnative", board=fpu)) == (0, 0)
        compiled, hits = compared(launch("fpu-jit", board=fpu))
        assert compiled and not hits
        compiled, _ = compared(launch("fpu-cold-aot", board=fpu, aot=True))
        assert compiled
        compiled, hits = compared(launch("fpu-warm-aot", board=fpu, aot=True))
        assert not compiled and hits
        assert "step budget exhausted at $00008006" in launch("budget", "-m68k-steps", "1", expected=1)
        assert "positive step budget" in launch("invalid-budget", "-m68k-steps", "0", expected=1)
        repeated_trap = work / "repeated-trap.img"
        trap_data = firmware()
        struct.pack_into(">I", trap_data, 32 * 4, 0x8000)
        struct.pack_into(">H", trap_data, 0x8000, 0x4E40)
        repeated_trap.write_bytes(trap_data)
        assert "step budget exhausted at $00008000" in launch(
            "exception-budget", "-m68k-steps", "4", board=repeated_trap, expected=1
        )
        for fault in ("stack", "vector", "refill", "cached-refill"):
            board = work / f"exception-{fault}-fault.img"
            data = firmware()
            outside_ram = len(data) + 0x100
            address_words = (outside_ram >> 16, outside_ram & 0xFFFF)
            if fault == "stack":
                words = (0x2E7C, *address_words, 0x4E40)  # MOVEA.L #address,A7; TRAP #0
            elif fault == "vector":
                words = (0x203C, *address_words, 0x4E7B, 0x0801, 0x4E40)  # MOVE.L; MOVEC D0,VBR; TRAP #0
            else:
                struct.pack_into(">I", data, 32 * 4, outside_ram)
                if fault == "cached-refill":
                    # Enable the instruction cache before TRAP #0.
                    words = (0x203C, 0, 0x8000, 0x4E7B, 0x0002, 0x4E40)
                else:
                    words = (0x4E40,)
            struct.pack_into(f">{len(words)}H", data, 0x8000, *words)
            board.write_bytes(data)
            if fault.endswith("refill"):
                # SYN68K_MAPPED_HALTED is runtime status 6.
                diagnostic = f"Mapped 68040 stopped at ${outside_ram:08x} with runtime status 6."
            else:
                resume = 0x8000 + 2 * len(words)
                # SYN68K_DELIVERY_DOUBLE_FAULT is status 2.
                diagnostic = f"68040 exception vector 32 could not be delivered at ${resume:08x} (status 2)."
            assert diagnostic in launch(f"{fault}-fault-checked", "-notnative", board=board, expected=1)
            assert diagnostic in launch(f"{fault}-fault-jit", board=board, expected=1)
            assert diagnostic in launch(f"{fault}-fault-cold-aot", board=board, expected=1, aot=True)
            assert diagnostic in launch(f"{fault}-fault-warm-aot", board=board, expected=1, aot=True)

        for fault, descriptor, value in (
            ("mmu-stack", 0x3028, 0),
            ("mmu-protected-stack", 0x3028, 0xB045),
            ("mmu-vector", 0x3000, 0),
        ):
            board = work / f"exception-{fault}-fault.img"
            data = firmware()
            struct.pack_into(">I", data, descriptor, value)
            # After enabling TC, logical $8014 fetches from physical $9014.
            struct.pack_into(">H", data, 0x9014, 0x4E40)  # TRAP #0
            board.write_bytes(data)
            diagnostic = "68040 exception vector 32 could not be delivered at $00008016 (status 2)."
            assert diagnostic in launch(f"{fault}-fault-checked", "-notnative", board=board, expected=1)
            assert diagnostic in launch(f"{fault}-fault-jit", board=board, expected=1)
            assert diagnostic in launch(f"{fault}-fault-cold-aot", board=board, expected=1, aot=True)
            assert diagnostic in launch(f"{fault}-fault-warm-aot", board=board, expected=1, aot=True)

        too_short = work / "short.img"
        too_short.write_bytes(b"\0" * 7)
        assert "Unable to load 68040 RAM image" in launch("short-image", board=too_short, expected=1)
        bad_reset = work / "odd-reset.img"
        bad_data = firmware()
        struct.pack_into(">I", bad_data, 4, 0x8001)
        bad_reset.write_bytes(bad_data)
        assert "68040 reset failed at $00008001" in launch("reset-fault", board=bad_reset, expected=1)
    print(
        "ROMAW mapped 68040 boot, FPU special values and continuation, paging, guest RTE and Toolbox strings passed in checked, JIT and cold/warm AOT modes."
    )


if __name__ == "__main__":
    main()
