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
        too_short = work / "short.img"
        too_short.write_bytes(b"\0" * 7)
        assert "Unable to load 68040 RAM image" in launch("short-image", board=too_short, expected=1)
        bad_reset = work / "odd-reset.img"
        bad_data = firmware()
        struct.pack_into(">I", bad_data, 4, 0x8001)
        bad_reset.write_bytes(bad_data)
        assert "68040 reset failed at $00008001" in launch("reset-fault", board=bad_reset, expected=1)
    print("ROMAW mapped 68040 boot, paging, guest repair and RTE passed in checked, JIT and cold/warm AOT modes.")


if __name__ == "__main__":
    main()
