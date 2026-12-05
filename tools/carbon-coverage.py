# +===================================================================
#   File:      carbon-coverage.py
#
#   Summary:   Audit native Carbon bindings against local PEF metadata, without executing it.
#
#   Classes:   ReferenceBodies.
#
#   Functions: native_entries, application_imports, trace_symbols, reference_exports, audit, main
#
#   Origin:    Existing repository source in tools; original attribution and provenance comments are preserved below.
#
#   Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
# ===================================================================+

"""Audit native Carbon bindings against local PEF metadata, without executing it.

The report measures bindings, not behavioral compatibility. Apple reference
metadata, application bytes and generated reports remain local ignored assets.
"""

import argparse
from collections import Counter
import importlib.util
import json
from pathlib import Path
import re
import struct

ROOT = Path(__file__).resolve().parents[1]


def native_entries(source):
    entries = {}
    companion_scopes = set()
    pattern = (
        r'\{\s*"([^"]+)"\s*,[^{}]*?,\s*(0x[0-9a-fA-F]+)'
        r'(?:\s*,\s*(?:"([^"]+)"|NULL))?(?:\s*,\s*([A-Z_]+(?:\s*\|\s*[A-Z_]+)*))?\s*\}'
    )
    for name, offset, library, flags in re.findall(pattern, source, re.S):
        flags = [flag.strip() for flag in flags.split("|")] if flags else []
        if len(set(flags)) != len(flags) or set(flags) - {
            "ROMLIB_CARBON_PPC_ONLY",
            "ROMLIB_CARBON_COMPANION_ONLY",
            "ROMLIB_CARBON_EXTENSION",
            "ROMLIB_CARBON_PRELOAD_REFERENCE",
            "ROMLIB_CARBON_REQUIRE_REFERENCE",
            "ROMLIB_CARBON_REFERENCE_RETURN",
            "ROMLIB_CARBON_MULTIMEDIA_IMPORT",
        }:
            raise ValueError(f"Unrecognized native binding flags: {name}")
        if {"ROMLIB_CARBON_PRELOAD_REFERENCE", "ROMLIB_CARBON_REQUIRE_REFERENCE"}.intersection(flags) and not library:
            raise ValueError(f"Reference preload needs a source library: {name}")
        companion_only = "ROMLIB_CARBON_COMPANION_ONLY" in flags
        scope = (library, name)
        key = scope if companion_only else name
        if key in entries or (library and scope in companion_scopes):
            raise ValueError(f"Duplicate native binding: {name}")
        if library:
            companion_scopes.add(scope)
        entry = {"offset": int(offset, 16), "library": library or None}
        if companion_only:
            if not library:
                raise ValueError(f"Companion binding needs a source library: {name}")
            entry["companion_only"] = True
        if "ROMLIB_CARBON_EXTENSION" in flags:
            if library or entry["offset"] != 0xFFFFFFFF or companion_only:
                raise ValueError(f"Extension binding cannot declare a reference location: {name}")
            entry["extension"] = True
        if "ROMLIB_CARBON_REFERENCE_RETURN" in flags:
            if companion_only or entry.get("extension") or "ROMLIB_CARBON_PPC_ONLY" not in flags:
                raise ValueError(f"Reference return needs a CarbonLib PPC binding: {name}")
            entry["reference_return"] = True
        entries[key] = entry
    if len(entries) != len(re.findall(r'\{\s*"([^"]+)"\s*,', source)):
        raise ValueError("Unparsed native binding; update the audit for its registry format")
    data_pattern = (
        r'CARBON_DATA\(\s*"([^"]+)"\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*"([^"]+)"\s*,'
        r"\s*0x[0-9a-fA-F]{1,8}\s*,\s*0x[0-9a-fA-F]{1,8}\s*\)"
    )
    callback_pattern = (
        r'CARBON_CALLBACK_DATA\(\s*"([^"]+)"\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*"([^"]+)"\s*,'
        r"\s*ROMLIB_CARBON_DATA_(?:TYPE_CALLBACKS|TYPE_HASH_CALLBACKS|STRING_HASH_CALLBACKS)\s*,\s*(0x[0-9a-fA-F]+)\s*\)"
    )
    allocator_pattern = (
        r'CARBON_SYSTEM_ALLOCATOR_DATA\(\s*"([^"]+)"\s*,\s*(0x[0-9a-fA-F]+)\s*,\s*"([^"]+)"\s*,'
        r"\s*(0x[0-9a-fA-F]+)\s*\)"
    )
    layout_data = re.findall(callback_pattern, source) + re.findall(allocator_pattern, source)
    local_data_pattern = (
        r'CARBON_LOCAL_DATA\(\s*"([^"]+)"\s*,\s*(0x[0-9a-f]+)\s*,'
        r"\s*ROMLIB_CARBON_DATA_(?:PM_LOG_CONTROLS|PM_MUTEX_TABLE)\s*\)"
    )
    layout_data += [(name, offset, None, offset) for name, offset in re.findall(local_data_pattern, source)]
    pm_class_pattern = (
        r'CARBON_PM_CLASS_DATA\(\s*"([^"]+)"\s*,\s*(0x[0-9a-f]+)\s*,'
        r"\s*ROMLIB_CARBON_PM_(?:MUTEX|DICTIONARY|MUTABLE_DICTIONARY|THREAD|CONDITION|SEMAPHORE|RWLOCK)\s*\)"
    )
    layout_data += [(name, offset, None, offset) for name, offset in re.findall(pm_class_pattern, source)]
    data_rows = re.findall(data_pattern, source) + [row[:3] for row in layout_data]
    if len(data_rows) != len(re.findall(r"^\s+CARBON_(?:(?:CALLBACK|SYSTEM_ALLOCATOR|LOCAL|PM_CLASS)_)?DATA\(", source, re.M)):
        raise ValueError("Unparsed native data binding")
    for name, offset, library in data_rows:
        if name in entries:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[name] = {"offset": int(offset, 16), "library": library, "data": True}
    for name, _, _, offset in layout_data:
        entries[name]["data_offset"] = int(offset, 16)
    # clang-format may merge consecutive initializer macros onto one line or wrap their arguments.
    invocations = re.sub(r"^[ \t]*#[^\n]*", "", source, flags=re.M)
    key_rows = re.findall(
        r'\bCARBON_CF_KEY(?:_ALIAS)?\(\s*"([^"]+)"\s*,\s*(0x[0-9a-f]+)\s*,'
        r'\s*(0x[0-9a-f]+)\s*,\s*(?:"[^"]+"|0x[0-9a-f]+)\s*\)',
        invocations,
    )
    if len(key_rows) != len(re.findall(r"\bCARBON_CF_KEY(?:_ALIAS)?\(", invocations)):
        raise ValueError("Unparsed CoreFoundation key binding")
    singleton_rows = re.findall(
        r'\bCARBON_CF_SINGLETON\(\s*"([^"]+)"\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*\)',
        invocations,
    )
    if len(singleton_rows) != len(re.findall(r"\bCARBON_CF_SINGLETON\(", invocations)):
        raise ValueError("Unparsed CoreFoundation singleton binding")
    for name, index, slot in key_rows + singleton_rows:
        if name in entries:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[name] = {
            "offset": int(index, 16),
            "library": "CoreFoundationLib",
            "data": True,
            "data_offset": int(slot, 16),
        }
    telephone_rows = re.findall(
        r"\bCARBON_TEL\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*0x[0-9a-f]+\s*,"
        r"\s*telephone_(?:void|byte|error|long)"
        r"(?:\s*,\s*TEL_FIELD\(\s*\d+\s*,\s*\d+\s*,\s*[124]\s*\))*\s*\)",
        invocations,
    )
    if len(telephone_rows) != len(re.findall(r"\bCARBON_TEL\(", invocations)):
        raise ValueError("Unparsed Telephone Manager binding")
    for name, offset in telephone_rows:
        scope = ("TelephoneLib", name)
        if scope in companion_scopes:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[scope] = {"offset": int(offset, 16), "library": "TelephoneLib", "companion_only": True}
        companion_scopes.add(scope)
    low_memory_pattern = (
        r"\bPRIVATE_LOW_MEMORY(?P<shape>_INDEXED|_ADDRESS|_RECORD)?\("
        r"\s*(?P<name>LM(?:Get|Set)\w+)\s*,\s*(?P<offset>0x[0-9a-f]+)\s*,\s*0x[0-9a-f]+"
        r"(?P<arguments>[^()]*)\)"
    )
    low_memory_rows = []
    for entry in re.finditer(low_memory_pattern, invocations):
        shape = entry["shape"]
        if shape == "_ADDRESS":
            argument_pattern = r"\s*"
        elif shape == "_RECORD":
            argument_pattern = r"\s*,\s*\d+\s*,\s*private_(?:(?:read|write)_(?:forward|backward)|write_block_move(?:_data)?)\s*"
        else:
            argument_pattern = r"\s*,\s*private_(?:load_(?:signed_)?(?:byte|word|long)|store_(?:byte|word|long))\s*"
        if re.fullmatch(argument_pattern, entry["arguments"]):
            low_memory_rows.append((entry["name"], entry["offset"]))
    if len(low_memory_rows) != len(re.findall(r"\bPRIVATE_LOW_MEMORY(?:_INDEXED|_ADDRESS|_RECORD)?\(", invocations)):
        raise ValueError("Unparsed Private InterfaceLib low-memory binding")
    for name, offset in low_memory_rows:
        scope = ("PrivateInterfaceLib", name)
        if scope in companion_scopes:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[scope] = {"offset": int(offset, 16), "library": "PrivateInterfaceLib", "companion_only": True}
        companion_scopes.add(scope)
    companion_vector_rows = re.findall(
        r"\bCARBON_COMPANION_VECTOR\(\s*(PrivateInterfaceLib|DisplayLib|PCCardLib|InterfaceLib|CursorDevicesLib|QuickdrawLib)\s*,\s*(\w+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*u?int(?:8|16|32)_t\s*\)",
        invocations,
    )
    if len(companion_vector_rows) != len(re.findall(r"\bCARBON_COMPANION_VECTOR\(", invocations)):
        raise ValueError("Unparsed companion Toolbox vector binding")
    sound_plugin_rows = re.findall(
        r"\bCARBON_SOUND_PLUGIN\(\s*(SndHWPluginMgrLib|SndIOLib)\s*,\s*(\w+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*[0-4]\s*,\s*[0-4]\s*,\s*(?:-?\d+|sound_plugin_void)"
        r"\s*,\s*(?:uint32_t|int16_t)\s*\)",
        invocations,
    )
    if len(sound_plugin_rows) != len(re.findall(r"\bCARBON_SOUND_PLUGIN\(", invocations)):
        raise ValueError("Unparsed Sound plug-in binding")
    companion_os_rows = re.findall(
        r"\bCARBON_COMPANION_OS_VECTOR\(\s*(PrivateInterfaceLib|InterfaceLib)\s*,\s*(\w+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*[01]\s*,\s*0x[0-9a-f]+"
        r"\s*,\s*u?int(?:8|16|32)_t\s*\)",
        invocations,
    )
    if len(companion_os_rows) != len(re.findall(r"\bCARBON_COMPANION_OS_VECTOR\(", invocations)):
        raise ValueError("Unparsed companion OS trap binding")
    interface_memory_rows = re.findall(
        r"\bCARBON_INTERFACE_LOW_MEMORY\(\s*(LM(?:Get|Set)\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*0x[0-9a-f]+"
        r"\s*,\s*interface_(?:(?:load|store)_(?:signed_)?(?:byte|word|long)|copy_long|cursor_(?:read|write))\s*\)",
        invocations,
    )
    if len(interface_memory_rows) != len(re.findall(r"\bCARBON_INTERFACE_LOW_MEMORY\(", invocations)):
        raise ValueError("Unparsed InterfaceLib low-memory binding")
    overlay_rows = companion_os_rows + [("InterfaceLib", name, offset) for name, offset in interface_memory_rows]
    for library, name, offset in companion_vector_rows + sound_plugin_rows + overlay_rows:
        scope = (library, name)
        if scope in companion_scopes:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[scope] = {"offset": int(offset, 16), "library": library, "companion_only": True}
        companion_scopes.add(scope)
    multimedia_rows = re.findall(
        r"\bMULTIMEDIA_UPP\(\s*(\w+UPP)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*,"
        r"\s*0x[0-9a-f]+\s*,\s*\d+\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*\w+\s*\)",
        invocations,
    )
    if len(multimedia_rows) != len(re.findall(r"\bMULTIMEDIA_UPP\(", invocations)):
        raise ValueError("Unparsed QuickTime UPP binding")
    for name, *offsets in multimedia_rows:
        library = "Apple;Carbon;Multimedia"
        for operation, offset in zip(("New", "Dispose", "Invoke"), offsets):
            symbol = operation + name
            key = (library, symbol)
            if key in entries or key in companion_scopes:
                raise ValueError(f"Duplicate native binding: {symbol}")
            entries[key] = {"offset": int(offset, 16), "library": library, "companion_only": True}
            companion_scopes.add(key)
    quicktime_rows = re.findall(
        r"\bCARBON_QUICKTIME_COMPONENT\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*,"
        r"\s*0x[0-9a-f]+\s*,\s*0[124]{0,8}\s*\)",
        invocations,
    )
    if len(quicktime_rows) != len(re.findall(r"\bCARBON_QUICKTIME_COMPONENT\(", invocations)):
        raise ValueError("Unparsed QuickTime component binding")
    quicktime_trap_rows = re.findall(
        r"\bCARBON_QUICKTIME_TRAP\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x(?:aaa3|aaaa|abc2)\s*,\s*0x[0-9a-f]+\s*,\s*0x[0-9a-f]+\s*,\s*(?:uint32_t|int16_t|uint8_t)\s*\)",
        invocations,
    )
    if len(quicktime_trap_rows) != len(re.findall(r"\bCARBON_QUICKTIME_TRAP\(", invocations)):
        raise ValueError("Unparsed QuickTime Toolbox trap binding")
    quicktime_vr_rows = re.findall(
        r"\bCARBON_QTVR\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*,",
        invocations,
    )
    if len(quicktime_vr_rows) != len(re.findall(r"\bCARBON_QTVR\(", invocations)):
        raise ValueError("Unparsed QuickTime VR binding")
    quicktime_stream_rows = re.findall(
        r"\bCARBON_QTS\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*\)",
        invocations,
    )
    if len(quicktime_stream_rows) != len(re.findall(r"\bCARBON_QTS\(", invocations)):
        raise ValueError("Unparsed QuickTime streaming binding")
    quicktime_stream_component_rows = re.findall(
        r"\bCARBON_QTS_COMPONENT\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*0[124]{0,7}\s*,\s*(?:presentation|stream|count)\s*\)",
        invocations,
    )
    if len(quicktime_stream_component_rows) != len(re.findall(r"\bCARBON_QTS_COMPONENT\(", invocations)):
        raise ValueError("Unparsed QuickTime streaming component binding")
    quicktime_stream_state_rows = re.findall(
        r"\bCARBON_QTS_STATE\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*0[124]{1,7}\s*,\s*0x[0-9a-f]+\s*,\s*\d+\s*,\s*\d+\s*,\s*(?:true|false)\s*\)",
        invocations,
    )
    if len(quicktime_stream_state_rows) != len(re.findall(r"\bCARBON_QTS_STATE\(", invocations)):
        raise ValueError("Unparsed QuickTime presentation state binding")
    quicktime_vr_custom_rows = re.findall(
        r"\bCARBON_QTVR_CUSTOM\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*\)",
        invocations,
    )
    if len(quicktime_vr_custom_rows) != len(re.findall(r"\bCARBON_QTVR_CUSTOM\(", invocations)):
        raise ValueError("Unparsed QuickTime VR coordinate binding")
    quicktime_custom_component_rows = re.findall(
        r"\bCARBON_QUICKTIME_CUSTOM_COMPONENT\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)\s*\)",
        invocations,
    )
    if len(quicktime_custom_component_rows) != len(re.findall(r"\bCARBON_QUICKTIME_CUSTOM_COMPONENT\(", invocations)):
        raise ValueError("Unparsed QuickTime custom component binding")
    quicktime_wide_rows = re.findall(
        r"\bCARBON_QUICKTIME_WIDE\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*(0x[0-9a-f]+)"
        r"\s*,\s*0x[0-9a-f]+\s*,\s*0[24]{13,14}\s*,\s*0x[0-9a-f]+\s*\)",
        invocations,
    )
    if len(quicktime_wide_rows) != len(re.findall(r"\bCARBON_QUICKTIME_WIDE\(", invocations)):
        raise ValueError("Unparsed wide QuickTime image-compression binding")
    provider_rows = [
        ("QuickTimeLib", name, offset, index) for name, offset, index in quicktime_rows + quicktime_trap_rows + quicktime_custom_component_rows + quicktime_wide_rows
    ] + [("QuickTimeVRLib", name, offset, index) for name, offset, index in quicktime_vr_rows + quicktime_vr_custom_rows] + [
        ("QTStreamLib", name, offset, index) for name, offset, index in quicktime_stream_rows + quicktime_stream_component_rows + quicktime_stream_state_rows
    ]
    for provider, name, offset, index in provider_rows:
        multimedia = "Apple;Carbon;Multimedia"
        for library, location in ((provider, offset), (multimedia, index)):
            scope = (library, name)
            if scope in companion_scopes:
                raise ValueError(f"Duplicate native binding: {name}")
            entries[scope] = {"offset": int(location, 16), "library": library, "companion_only": True}
            companion_scopes.add(scope)
        entries[multimedia, name]["reexport_provider"] = provider
    sdk_component_rows = re.findall(
        r"\bCARBON_SDK_COMPONENT\(\s*(QuickTimeLib|QTStreamLib|IsochronousDataHandlerLib)\s*,\s*(\w+)\s*,"
        r"\s*(0x[0-9a-f]+)\s*,\s*0x[0-9a-f]+\s*,\s*0[124]{0,21}\s*\)",
        invocations,
    )
    if len(sdk_component_rows) != len(re.findall(r"\bCARBON_SDK_COMPONENT\(", invocations)):
        raise ValueError("Unparsed SDK component binding")
    for provider, name, index in sdk_component_rows:
        for library in (provider, "Apple;Carbon;Multimedia"):
            scope = (library, name)
            if scope in companion_scopes:
                raise ValueError(f"Duplicate native binding: {name}")
            entries[scope] = {
                "offset": int(index, 16), "library": library, "companion_only": True,
                "sdk_component_provider": provider,
            }
            companion_scopes.add(scope)
    qts_direct_rows = re.findall(
        r"\bCARBON_QTS_DIRECT\(\s*(\w+)\s*,\s*(0x[0-9a-f]+)\s*,\s*0x[0-9a-f]+\s*,\s*0[124]{0,21}\s*\)",
        invocations,
    )
    if len(qts_direct_rows) != len(re.findall(r"\bCARBON_QTS_DIRECT\(", invocations)):
        raise ValueError("Unparsed QTStreamLib direct component binding")
    for name, offset in qts_direct_rows:
        scope = ("QTStreamLib", name)
        if scope in companion_scopes:
            raise ValueError(f"Duplicate native binding: {name}")
        entries[scope] = {"offset": int(offset, 16), "library": scope[0], "companion_only": True}
        companion_scopes.add(scope)
    nqd_rows = re.findall(
        r"\bNQD_(?:COMPANION_)?(?:TOOLBOX|OFFSCREEN)\(\s*(NQD\w+)\s*,\s*0x[0-9a-f]+\s*,"
        r"\s*0x[0-9a-f]+\s*,\s*\w+\s*,\s*(0x[0-9a-f]+)\s*\)",
        invocations,
    )
    if len(nqd_rows) != len(re.findall(r"\bNQD_(?:COMPANION_)?(?:TOOLBOX|OFFSCREEN)\(", invocations)):
        raise ValueError("Unparsed NQD Toolbox binding")
    nqd_native_rows = re.findall(r"\bNQD_(?:COMPANION_)?NATIVE\(\s*(\w+)\s*,\s*\w+\s*,\s*(0x[0-9a-f]+)\s*\)", invocations)
    if len(nqd_native_rows) != len(re.findall(r"\bNQD_(?:COMPANION_)?NATIVE\(", invocations)):
        raise ValueError("Unparsed NQD native binding")
    for name, offset in nqd_rows + nqd_native_rows:
        scope = ("NQD", name)
        if scope in companion_scopes:
            raise ValueError(f"Duplicate native binding: {name}")
        companion_scopes.add(scope)
        entries[scope] = {"offset": int(offset, 16), "library": "NQD", "companion_only": True}
    if not entries:
        raise ValueError("No native bindings found")
    return entries


def application_imports(path):
    spec = importlib.util.spec_from_file_location("classic_disassemble", ROOT / "tools/classic-disasm/disassemble.py")
    parser = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(parser)
    sections, imports, _, _, _ = parser.parse_pef(path.read_bytes())
    loader = next(section["payload"] for section in sections if section["kind"] == 4)
    symbols = 56 + parser.u32(loader, 24) * 24
    return [
        dict(item, weak=bool(parser.u32(loader, symbols + 4 * item["index"]) & 0x80000000))
        for item in imports
        if item["library"] == "CarbonLib"
    ]


def trace_symbols(trace):
    return set(re.findall(r"PPC service CarbonLib:([^\s]+)", trace))


def reference_exports(reference):
    exports = {}
    for item in reference["exports"]:
        name = item["name"]
        if name in exports:
            raise ValueError(f"Duplicate reference export: {name}")
        exports[name] = item
    return exports


class ReferenceBodies:
    """Describe stored data and classify the first instructions of local code."""

    def __init__(self, paths):
        self.paths = paths
        self.sections = {}

    def section_bytes(self, library, section):
        key = (library, section)
        if key not in self.sections:
            path = self.paths.get(library)
            blob = path.with_name(f"section-{section}.bin") if path else None
            self.sections[key] = blob.read_bytes() if blob and blob.is_file() else b""
        return self.sections[key]

    def describe(self, library, export):
        if export["symbol_class"] == 1:
            entry = {"kind": "data"}
            section, offset = export.get("section"), export.get("offset")
            if isinstance(section, int) and section >= 0 and isinstance(offset, int) and offset >= 0:
                entry.update(data_section=section, data_offset=offset)
                data = self.section_bytes(library, section)
                if offset + 4 <= len(data):
                    entry["unrelocated_word"] = struct.unpack_from(">I", data, offset)[0]
            return entry
        if export["symbol_class"] not in (0, 2):
            return {"kind": "other"}
        if export.get("section") == -3:
            return {"kind": "unresolved_reexport"}
        section = export.get("code_section")
        offset = export.get("code_offset")
        if section is None and export["symbol_class"] == 0:
            section = export.get("section")
            offset = export.get("offset")
        if not isinstance(section, int) or section < 0 or not isinstance(offset, int) or offset < 0 or offset % 4:
            return {"kind": "code_unavailable"}
        data = self.section_bytes(library, section)
        if offset + 4 > len(data):
            return {"kind": "code_unavailable"}
        entry = {"code_section": section, "code_offset": offset}
        (first,) = struct.unpack_from(">I", data, offset)
        if first == 0x4E800020:  # blr
            return dict(entry, kind="return_only")
        if first >> 16 == 0x3860 and offset + 8 <= len(data):
            (second,) = struct.unpack_from(">I", data, offset + 4)
            if second == 0x4E800020:  # li r3, signed immediate; blr
                return dict(entry, kind="constant_return", value=struct.unpack_from(">h", data, offset + 2)[0])
        return dict(entry, kind="executable")


def audit(reference, native, imports=(), observed=(), companions=None, reference_bodies=None,
          partial_companions=()):
    if "CarbonLib" in (companions or {}):
        raise ValueError("CarbonLib metadata belongs in the main reference, not companion metadata")
    companion_imports = {
        name: {item["index"]: item for item in metadata.get("imports", ())}
        for name, metadata in (companions or {}).items()
        if metadata.get("imports")
    }
    companions = {name: reference_exports(metadata) for name, metadata in (companions or {}).items()}
    exports = reference_exports(reference)
    definitions = [(key[1] if isinstance(key, tuple) else key, item) for key, item in native.items()]
    main_native = {
        name: item for name, item in native.items() if not item.get("companion_only") and not item.get("extension")
    }
    extensions = {name: item for name, item in native.items() if item.get("extension")}
    imported = {item["index"]: item for item in reference.get("imports", [])}
    for name, location in definitions:
        if location.get("extension"):
            if name in exports:
                raise ValueError(f"Extension binding also appears in the main reference: {name}")
            continue
        if location.get("companion_only"):
            library = location["library"]
            provider = location.get("sdk_component_provider")
            if provider:
                multimedia = "Apple;Carbon;Multimedia"
                index = location["offset"]
                export = companions.get(multimedia, {}).get(name, {})
                origin = companion_imports.get(multimedia, {}).get(index, {})
                if (export.get("section") != -3 or export.get("offset") != index
                        or export.get("symbol_class") not in (0, 2)
                        or origin.get("library") != provider or origin.get("name") != name
                        or origin.get("symbol_class") not in (0, 2)):
                    raise ValueError(f"Invalid SDK component import: {library}:{name}")
                continue
            item = companions.get(library, {}).get(name)
            if item is None and library in partial_companions:
                continue
            if not item or item.get("symbol_class") not in (0, 2):
                raise ValueError(f"Missing or mismatched companion reference: {library}:{name}")
            provider = location.get("reexport_provider")
            if provider:
                origin = companion_imports.get(library, {}).get(location["offset"], {})
                if (item.get("section") != -3 or item.get("offset") != location["offset"]
                        or origin.get("library") != provider or origin.get("name") != name
                        or origin.get("symbol_class") not in (0, 2)):
                    raise ValueError(f"Missing or mismatched companion re-export: {library}:{name}")
            elif item.get("code_offset") != location["offset"]:
                raise ValueError(f"Missing or mismatched companion reference: {library}:{name}")
            continue
        if name not in exports:
            raise ValueError(f"Native binding absent from reference: {name}")
        item = exports[name]
        offset, library = location["offset"], location["library"]
        classes = (1,) if location.get("data") else (0, 2)
        if library and item.get("section") == -3:
            origin = imported.get(offset, {})
            matched = (
                item.get("offset") == offset
                and origin.get("library") == library
                and origin.get("name") == name
                and origin.get("symbol_class") in classes
            )
        elif location.get("data"):
            matched = item.get("section") == 1 and item.get("offset") == location.get("data_offset") == offset
        elif location.get("data"):
            matched = item.get("section") == 1 and item.get("offset") == location.get("data_offset") == offset
        elif location.get("data"):
            matched = item.get("section") == 1 and item.get("offset") == location.get("data_offset") == offset
        elif location.get("data"):
            matched = item.get("section") == 1 and item.get("offset") == location.get("data_offset") == offset
        elif location.get("data"):
            matched = item.get("section") == 1 and item.get("offset") == location.get("data_offset") == offset
        else:
            matched = item.get("code_offset") == offset
        if item["symbol_class"] not in classes or not matched:
            raise ValueError(f"Native/reference symbol mismatch: {name}")
    rows = []
    for item in imports:
        binding = main_native.get(item["name"]) or extensions.get(item["name"])
        classes = (1,) if binding and binding.get("data") else (0, 2)
        implemented = binding is not None and item["symbol_class"] in classes
        called = item["name"] in observed and item["symbol_class"] in (0, 2)
        rows.append(
            dict(item, native_archive=implemented, native_call_observed=called, in_reference=item["name"] in exports)
        )
    pending = []
    pending_by_origin = {}
    referenced_companions = {item["library"] for item in native.values() if item["library"]}
    for name, item in sorted(exports.items()):
        library = "CarbonLib"
        if item.get("section") == -3:
            origin = imported.get(item["offset"])
            if not origin or not origin.get("library"):
                raise ValueError(f"Missing reference re-export origin: {item['name']}")
            library = origin["library"]
            referenced_companions.add(library)
        if name not in main_native:
            row = dict(item, library=library)
            if reference_bodies is not None:
                provider = item if library == "CarbonLib" else companions.get(library, {}).get(name)
                row["reference_body"] = (
                    reference_bodies.describe(library, provider) if provider else {"kind": "provider_unavailable"}
                )
            pending.append(row)
            pending_by_origin[library] = pending_by_origin.get(library, 0) + 1
    libraries = {
        "CarbonLib": {
            "reference_exports": len(exports),
            "native_archive_exports": len(main_native),
            "pending_reference_exports": len(pending),
        }
    }
    unverified_companion_reexports = []
    unverified_partial_companion_bindings = []
    for library, items in companions.items():
        bindings = {name: item for name, item in definitions if item["library"] == library}
        for name, binding in bindings.items():
            classes = (1,) if binding.get("data") else (0, 2)
            item = items.get(name)
            # CarbonLib's import table proves the re-export's origin. The
            # separately saved companion may be from another System release.
            if item is None and name in main_native and exports[name].get("section") == -3:
                unverified_companion_reexports.append({"library": library, "name": name})
                continue
            if item is None and (library in partial_companions or binding.get("sdk_component_provider")):
                unverified_partial_companion_bindings.append({"library": library, "name": name})
                continue
            item = item or {}
            if item.get("symbol_class") not in classes:
                raise ValueError(f"Native symbol absent from companion reference: {library}:{name}")
            if "data_offset" in binding and (item.get("offset") != binding["data_offset"] or item.get("section") != 1):
                raise ValueError(f"Native data record offset mismatch: {library}:{name}")
        verified_bindings = bindings.keys() & items.keys()
        libraries[library] = {
            "reference_exports": len(items),
            "native_archive_exports": len(verified_bindings),
            "pending_reference_exports": len(items) - len(verified_bindings),
        }
    return {
        "scope": "CarbonLib main PEF fragment and supplied companion metadata; application counts cover CarbonLib imports",
        "claims_full_compatibility": False,
        "reference_exports": len(exports),
        "native_archive_exports": len(main_native),
        "native_archive_total_exports": len(native),
        "native_companion_only_exports": len(native) - len(main_native) - len(extensions),
        "native_sdk_component_dispatchers": sum(
            item.get("sdk_component_provider") is not None and item["library"] == "Apple;Carbon;Multimedia"
            for _, item in definitions
        ),
        "native_extension_exports": sorted(extensions),
        "native_code_exports": sum("code_offset" in exports[name] for name in main_native),
        "native_data_exports": sum(bool(item.get("data")) for item in main_native.values()),
        "native_reference_return_exports": sorted(name for name, item in main_native.items() if item.get("reference_return")),
        "native_reexport_exports": sum(exports[name].get("section") == -3 for name in main_native),
        "libraries": libraries,
        "unverified_companion_libraries": sorted(referenced_companions - companions.keys()),
        "unverified_companion_reexports": sorted(
            unverified_companion_reexports, key=lambda item: (item["library"], item["name"])
        ),
        "partial_companion_libraries": sorted(partial_companions),
        "unverified_partial_companion_bindings": sorted(
            unverified_partial_companion_bindings, key=lambda item: (item["library"], item["name"])
        ),
        "pending_reference_exports": len(pending),
        "application_imports": len(rows),
        "application_native_imports": sum(row["native_archive"] for row in rows),
        "application_other_native_calls_observed": sum(
            row["native_call_observed"] and not row["native_archive"] for row in rows
        ),
        "application_pending_strong": sum(not row["native_archive"] and not row["weak"] for row in rows),
        "application_pending_weak": sum(not row["native_archive"] and row["weak"] for row in rows),
        "application": sorted(rows, key=lambda row: (row["native_archive"], row["weak"], row["name"])),
        "pending_exports_by_origin": dict(sorted(pending_by_origin.items())),
        "pending_reference_body_counts": dict(
            sorted(Counter(row["reference_body"]["kind"] for row in pending if "reference_body" in row).items())
        ),
        "pending": pending,
        "note": "Pending entries may already have native bridge delegates or real PEF fallback; neither is counted as a new archive implementation.",
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--reference", type=Path, required=True, help="Local CarbonLib pef.json")
    parser.add_argument(
        "--companion-reference",
        action="append",
        default=[],
        metavar="LIBRARY=PATH",
        help="Companion PEF metadata; otherwise discover sibling data-LIBRARY/pef.json",
    )
    parser.add_argument(
        "--partial-companion-reference",
        action="append",
        default=[],
        metavar="LIBRARY=PATH",
        help="PEF overlay metadata for a subset of the library exports",
    )
    parser.add_argument("--application", type=Path, help="Optional local PPC PEF application")
    parser.add_argument(
        "--trace", type=Path, help="Optional ROMAW stderr trace, measuring calls rather than API completeness"
    )
    parser.add_argument("--output", type=Path, default=ROOT / "build/carbon-coverage.json")
    args = parser.parse_args()
    sources = [
        ROOT / "carbonlib/src" / name
        for name in ("exports.c", "cf_key_entries.h", "nqd_entries.h", "multimedia_upp_entries.h", "telephone_entries.h",
                     "private_low_memory_entries.h", "companion_vector_entries.h", "sound_plugin_entries.h", "interface_overlay_entries.h",
                     "quicktime_component_entries.h", "quicktime_sdk_component_entries.h", "quicktime_trap_entries.h",
                     "quicktime_vr_entries.h", "quicktime_stream_components.h", "quicktime_stream_direct_entries.h", "quicktime_wide_entries.h")
    ]
    native = native_entries("\n".join(source.read_text() for source in sources))
    companion_paths = {}
    for item in args.companion_reference + args.partial_companion_reference:
        name, separator, path = item.partition("=")
        if not separator or not name or not path or name == "CarbonLib" or name in companion_paths:
            parser.error("Companion references must use distinct non-CarbonLib LIBRARY=PATH names")
        companion_paths[name] = Path(path)
    partial_companions = {item.partition("=")[0] for item in args.partial_companion_reference}
    for item in native.values():
        library = item["library"]
        if library and library not in companion_paths:
            candidate = args.reference.parent.parent / f"data-{library}" / "pef.json"
            if candidate.is_file():
                companion_paths[library] = candidate
    companions = {name: json.loads(path.read_text()) for name, path in companion_paths.items()}
    imports = application_imports(args.application) if args.application else []
    observed = trace_symbols(args.trace.read_text(errors="replace")) if args.trace else ()
    bodies = ReferenceBodies({"CarbonLib": args.reference, **companion_paths})
    report = audit(json.loads(args.reference.read_text()), native, imports, observed, companions, bodies,
                   partial_companions=partial_companions)
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(report, indent=2, ensure_ascii=True) + "\n", encoding="utf-8", newline="\n")
    print(json.dumps({key: value for key, value in report.items() if key not in {"pending", "application"}}, indent=2))


if __name__ == "__main__":
    main()
