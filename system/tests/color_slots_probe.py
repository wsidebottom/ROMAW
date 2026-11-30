# +===================================================================
#   File:      color_slots_probe.py
#
#   Summary:   Verify native color slots in initialized ROMAW and reload them from its preferences resource fork.
#
#   Classes:   None.
#
#   Functions: number, main (GDB Python entry point).
#
#   Origin:    ROMAW native color-dialog persistence regression fixture.
#
#   Copyright and Legal notices: Applicable repository license: COPYING.
# ===================================================================+

import struct
import traceback

import gdb


def number(expression):
    return int(gdb.parse_and_eval(expression))


def main():
    memory = gdb.selected_inferior()
    scratch = number("(void *)_NewPtr_flags(128,0,1)")
    assert scratch
    expected = struct.pack("<48H", *(i * 0x505 for i in range(48)))
    previous = number("(int)C_CurResFile()")
    memory.write_memory(scratch, bytes(128))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
    if number("$color_reload"):
        assert bytes(memory.read_memory(scratch, 96)) == expected
    else:
        assert bytes(memory.read_memory(scratch, 96)) == bytes(96)
        memory.write_memory(scratch, expected)
        assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,1)" % scratch) == 1
        memory.write_memory(scratch, bytes(96))
        assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
        assert bytes(memory.read_memory(scratch, 96)) == expected
    # Malformed and protected saved resources must not be replaced.
    resource = number("(void *)C_GetResource(0x77436c72,128)")
    assert resource
    attributes = number("(int)C_GetResAttrs((void *)%d)" % resource)
    gdb.execute("call (void)C_SetResAttrs((void *)%d,%d)" % (resource, attributes | 8))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,1)" % scratch) == 0
    gdb.execute("call (void)C_SetResAttrs((void *)%d,%d)" % (resource, attributes))
    gdb.execute("call (void)SetHandleSize((void *)%d,95)" % resource)
    memory.write_memory(scratch, bytes([0x5A]) * 96)
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 0
    assert bytes(memory.read_memory(scratch, 96)) == bytes([0x5A]) * 96
    gdb.execute("call (void)SetHandleSize((void *)%d,96)" % resource)
    memory.write_memory(scratch, expected)
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,1)" % scratch) == 1
    assert number("(int)C_CurResFile()") == previous
    gdb.execute("call (void)DisposPtr((void *)%d)" % scratch)
    print("COLOR_SLOTS_OK: all 16 RGB slots and the current resource file survived save/reload")


try:
    main()
except Exception:
    traceback.print_exc()
    raise
