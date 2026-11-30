# +===================================================================
#   File:      color_slots_probe.py
#
#   Summary:   Verify standard clut slots, legacy migration, ResEdit edits and preferences resource-fork reload.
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
    values = [0x1234 + i * 0x503 for i in range(48)]
    expected = struct.pack("<48H", *values)
    offset = number("ROMlib_offset")

    def data_address(handle):
        return offset + int.from_bytes(memory.read_memory(handle, 4), "big")

    def invoke(expression):
        gdb.execute("call (void)" + expression)

    previous = number("(int)C_CurResFile()")
    memory.write_memory(scratch, bytes(128))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
    if number("$color_reload"):
        assert bytes(memory.read_memory(scratch, 96)) == expected
    else:
        assert bytes(memory.read_memory(scratch, 96)) == bytes(96)
        # Simulate a palette saved by the earlier wClr implementation.
        legacy = number("(void *)_NewHandle_flags(96,1,0)")
        assert legacy
        memory.write_memory(data_address(legacy), struct.pack(">48H", *values))
        invoke("C_UseResFile(0)")
        invoke("C_AddResource((void *)%d,0x77436c72,128,(void *)%d)" % (legacy, scratch + 100))
        assert number("(int)C_ResError()") == 0
        invoke("C_ChangedResource((void *)%d)" % legacy)
        invoke("C_UpdateResFile(%d)" % number("(int)C_CurResFile()"))
        assert number("(int)C_ResError()") == 0
        invoke("C_UseResFile(%d)" % previous)
        memory.write_memory(scratch, bytes(96))
        assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
        assert bytes(memory.read_memory(scratch, 96)) == expected
    # Malformed and protected saved resources must not be replaced.
    resource = number("(void *)C_GetResource(0x636c7574,128)")
    assert resource
    assert number("(int)GetHandleSize((void *)%d)" % resource) == 136
    data = data_address(resource)
    raw = bytes(memory.read_memory(data, 136))
    assert struct.unpack_from(">IHH", raw) == (0, 0, 15)
    for i in range(16):
        assert struct.unpack_from(">4H", raw, 8 + i * 8) == (i, *values[i * 3 : i * 3 + 3])
    # Device color tables use entry order rather than ColorSpec values.
    memory.write_memory(data + 4, struct.pack(">H", 0x8000))
    for i in range(16):
        memory.write_memory(data + 8 + i * 8, bytes(2))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
    assert bytes(memory.read_memory(scratch, 96)) == expected
    memory.write_memory(data, raw)
    # ResEdit may rearrange ColorSpecs; slot values determine their meaning.
    memory.write_memory(data + 8, raw[16:24] + raw[8:16])
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
    assert bytes(memory.read_memory(scratch, 96)) == expected
    edited = values.copy()
    edited[15:18] = [0xABCD, 0x1234, 0xFFFF]
    memory.write_memory(data + 10 + 5 * 8, struct.pack(">3H", *edited[15:18]))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 1
    assert bytes(memory.read_memory(scratch, 96)) == struct.pack("<48H", *edited)
    memory.write_memory(data, raw)
    # Reject bad counts, duplicate slots and out-of-range ColorSpec values atomically.
    for field, invalid in ((6, 14), (8, 1), (8, 16)):
        memory.write_memory(data + field, struct.pack(">H", invalid))
        memory.write_memory(scratch, bytes([0x5A]) * 96)
        assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 0
        assert bytes(memory.read_memory(scratch, 96)) == bytes([0x5A]) * 96
        memory.write_memory(data, raw)
    attributes = number("(int)C_GetResAttrs((void *)%d)" % resource)
    gdb.execute("call (void)C_SetResAttrs((void *)%d,%d)" % (resource, attributes | 8))
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,1)" % scratch) == 0
    gdb.execute("call (void)C_SetResAttrs((void *)%d,%d)" % (resource, attributes))
    gdb.execute("call (void)SetHandleSize((void *)%d,135)" % resource)
    memory.write_memory(scratch, bytes([0x5A]) * 96)
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,0)" % scratch) == 0
    assert bytes(memory.read_memory(scratch, 96)) == bytes([0x5A]) * 96
    gdb.execute("call (void)SetHandleSize((void *)%d,136)" % resource)
    memory.write_memory(scratch, expected)
    assert number("(int)ROMlib_color_picker_custom_colors((void *)%d,1)" % scratch) == 1
    assert number("(int)C_CurResFile()") == previous
    gdb.execute("call (void)DisposPtr((void *)%d)" % scratch)
    print("COLOR_SLOTS_OK: standard clut, legacy migration, ResEdit edits, validation and restart persistence passed")


try:
    main()
except Exception:
    traceback.print_exc()
    raise
