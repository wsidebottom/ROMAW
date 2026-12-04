# +===================================================================
#   File:      test_carbon_coverage.py
#
#   Summary:   Synthetic binding audits: no Apple reference files are needed.
#
#   Classes:   CoverageTests
#
#   Functions: No public module functions.
#
#   Origin:    Existing repository source in tools; original attribution and provenance comments are preserved below.
#
#   Copyright and Legal notices: File-specific notices, where present, are retained below. License reference: COPYING.
# ===================================================================+

"""Synthetic binding audits: no Apple reference files are needed."""

import importlib.util
from pathlib import Path
import struct
import tempfile
import unittest

spec = importlib.util.spec_from_file_location("carbon_coverage", Path(__file__).with_name("carbon-coverage.py"))
coverage = importlib.util.module_from_spec(spec)
spec.loader.exec_module(coverage)


class CoverageTests(unittest.TestCase):
    def test_native_reference_returns_remain_separately_reported(self):
        binding = (
            '{"ClassicReturn", fn, ROMLIB_CARBON_PPC_FRAME, 0x1234, NULL, '
            'ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_REFERENCE_RETURN},'
        )
        rows = coverage.native_entries(binding)
        reference = {"exports": [{"name": "ClassicReturn", "symbol_class": 2, "code_offset": 0x1234}]}
        report = coverage.audit(reference, rows)
        self.assertEqual(report["native_archive_exports"], 1)
        self.assertEqual(report["native_reference_return_exports"], ["ClassicReturn"])
        self.assertFalse(report["claims_full_compatibility"])
        with self.assertRaisesRegex(ValueError, "Reference return needs a CarbonLib PPC binding"):
            coverage.native_entries(binding.replace("ROMLIB_CARBON_PPC_ONLY | ", ""))

    def test_pending_reference_bodies_are_evidence_not_bindings(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)
            main, companion = root / "carbon", root / "companion"
            main.mkdir()
            companion.mkdir()
            (main / "section-0.bin").write_bytes(struct.pack(">4I", 0x3860FFFC, 0x4E800020, 0x60000000, 0x4E800020))
            (companion / "section-0.bin").write_bytes(struct.pack(">I", 0x4E800020))
            (main / "section-1.bin").write_bytes(struct.pack(">2I", 0, 0xE908))
            bodies = coverage.ReferenceBodies({"CarbonLib": main / "pef.json", "Companion": companion / "pef.json"})
            reference = {
                "exports": [
                    {"name": "ReturnsError", "symbol_class": 2, "code_section": 0, "code_offset": 0},
                    {"name": "HasCode", "symbol_class": 0, "section": 0, "offset": 8},
                    {"name": "SharedData", "symbol_class": 1, "section": 1, "offset": 4},
                    {"name": "Empty", "symbol_class": 2, "section": -3, "offset": 1},
                    {"name": "MissingProvider", "symbol_class": 2, "section": -3, "offset": 2},
                    {"name": "Unavailable", "symbol_class": 2, "code_section": 0, "code_offset": 16},
                ],
                "imports": [
                    {"index": 1, "name": "Empty", "library": "Companion"},
                    {"index": 2, "name": "MissingProvider", "library": "Companion"},
                ],
            }
            companions = {"Companion": {"exports": [{"name": "Empty", "symbol_class": 0, "section": 0, "offset": 0}]}}
            report = coverage.audit(reference, {}, companions=companions, reference_bodies=bodies)
            rows = {row["name"]: row["reference_body"] for row in report["pending"]}
            self.assertEqual(report["native_archive_exports"], 0)
            self.assertEqual(report["pending_reference_exports"], 6)
            self.assertEqual(
                rows["ReturnsError"], {"kind": "constant_return", "code_section": 0, "code_offset": 0, "value": -4}
            )
            self.assertEqual(rows["HasCode"]["kind"], "executable")
            self.assertEqual(rows["Empty"]["kind"], "return_only")
            self.assertEqual(
                rows["SharedData"], {"kind": "data", "data_section": 1, "data_offset": 4, "unrelocated_word": 0xE908}
            )
            self.assertEqual(rows["MissingProvider"]["kind"], "provider_unavailable")
            self.assertEqual(rows["Unavailable"]["kind"], "code_unavailable")
            self.assertEqual(sum(report["pending_reference_body_counts"].values()), 6)

    def test_local_data_binding_is_validated_against_its_section_offset(self):
        native = coverage.native_entries('    CARBON_LOCAL_DATA("pmLogControls", 0xe910, ROMLIB_CARBON_DATA_PM_LOG_CONTROLS),')
        export = {"name": "pmLogControls", "symbol_class": 1, "section": 1, "offset": 0xE910}
        self.assertEqual(coverage.audit({"exports": [export]}, native)["native_data_exports"], 1)
        with self.assertRaisesRegex(ValueError, "Native/reference symbol mismatch"):
            coverage.audit({"exports": [dict(export, section=2)]}, native)

    def test_pm_class_table_and_telephone_entry_preserve_binding_scope(self):
        source = (
            '    CARBON_PM_CLASS_DATA("_rttivtbl__8PMThread", 0xe960, ROMLIB_CARBON_PM_THREAD),\n'
            "CARBON_TEL(InitTEL, 0x1c0, 0x601, telephone_error)\n"
            "CARBON_TEL(TELActivate, 0x14b8, 0x653, telephone_void, TEL_FIELD(0, 4, 4), TEL_FIELD(1, 2, 1))\n"
        )
        rows = coverage.native_entries(source)
        self.assertEqual(rows["_rttivtbl__8PMThread"]["data_offset"], 0xE960)
        self.assertEqual(rows["TelephoneLib", "InitTEL"]["offset"], 0x1C0)
        self.assertTrue(rows["TelephoneLib", "TELActivate"]["companion_only"])
        self.assertNotIn("InitTEL", rows)
        with self.assertRaisesRegex(ValueError, "Unparsed Telephone Manager binding"):
            coverage.native_entries(source.replace("1, 2, 1", "1, 2, 3"))

    def test_private_low_memory_transfer_forms_keep_the_companion_scope(self):
        source = (
            "PRIVATE_LOW_MEMORY(LMGetFontFlag, 0xcac, 0x15e, private_load_signed_byte)\n"
            "PRIVATE_LOW_MEMORY_ADDRESS(LMGetExtraPrint, 0x16d0, 0x947)\n"
            "PRIVATE_LOW_MEMORY_INDEXED(LMGetOmegaSANE, 0x1bf4, 0xb6c, private_load_signed_word)\n"
            "PRIVATE_LOW_MEMORY_RECORD(LMSetKeyMap, 0xd0c, 0x174, 16, private_write_block_move_data)\n"
        )
        rows = coverage.native_entries(source)
        self.assertEqual(len(rows), 4)
        self.assertEqual(rows["PrivateInterfaceLib", "LMSetKeyMap"]["offset"], 0xD0C)
        self.assertTrue(rows["PrivateInterfaceLib", "LMGetFontFlag"]["companion_only"])
        with self.assertRaisesRegex(ValueError, "Unparsed Private InterfaceLib"):
            coverage.native_entries(source.replace("16, private_write_block_move_data", "16, invalid"))

    def test_trace_is_evidence_of_calls_only(self):
        trace = "trace: PPC service CarbonLib:Fallback r3=0\ntrace: PPC service InterfaceLib:Other r3=0\n"
        self.assertEqual(coverage.trace_symbols(trace), {"Fallback"})

    def test_multiline_native_entries_and_duplicates(self):
        source = '{"Native", function,\n (1 | (5 << 3)), 0x1234},'
        self.assertEqual(coverage.native_entries(source), {"Native": {"offset": 0x1234, "library": None}})
        for invalid in ("", source + source):
            with self.assertRaises(ValueError):
                coverage.native_entries(invalid)

    def test_formatted_corefoundation_macro_invocations(self):
        source = (
            "#define CARBON_CF_KEY(name, index, slot, literal) CARBON_CF_SINGLETON(name, index, slot)\n"
            '    CARBON_CF_SINGLETON("First", 0xd6, 0x3160) CARBON_CF_SINGLETON(\n'
            '        "Second", 0x39, 0x3168)\n'
            "    CARBON_CF_KEY_ALIAS(\n"
            '        "Third", 0x14c, 0x316c, 0x1)\n'
        )
        rows = coverage.native_entries(source)
        self.assertEqual(set(rows), {"First", "Second", "Third"})
        self.assertEqual(rows["Second"]["data_offset"], 0x3168)
        self.assertEqual(rows["Third"]["library"], "CoreFoundationLib")
        with self.assertRaisesRegex(ValueError, "Unparsed CoreFoundation singleton"):
            coverage.native_entries(source.replace("0x3168", "invalid"))

    def test_direct_ppc_entries_have_explicit_null_library(self):
        source = '{"LMGetMemTop", function, 4, 0xa7250, NULL, ROMLIB_CARBON_PPC_ONLY},'
        self.assertEqual(coverage.native_entries(source), {"LMGetMemTop": {"offset": 0xA7250, "library": None}})
        for flag in ("UNKNOWN_FLAG", "ROMLIB_CARBON_COMPANION_ONLY", "NULL"):
            with self.assertRaises(ValueError):
                coverage.native_entries(source.replace("ROMLIB_CARBON_PPC_ONLY", flag))

    def test_nqd_macro_binds_only_the_companion_export(self):
        source = (
            "NQD_TOOLBOX(NQDNewRgn, 0x0d8, 0x30, uint32_t, 0x1234)\n"
            "NQD_NATIVE(NQDSetPt, carbon_SetPt, 0x5678)\n"
            "NQD_OFFSCREEN(NQDLockPixels, 0x3d8, 0x40001, uint8_t, 0x9abc)\n"
            "NQD_COMPANION_TOOLBOX(NQDEmptyRgn, 0x0e2, 0xd0, uint8_t, 0x1957c)"
        )
        native = coverage.native_entries(source)
        reference = {"exports": []}
        companions = {
            "NQD": {
                "exports": [
                    {"name": "NQDNewRgn", "symbol_class": 2, "code_offset": 0x1234},
                    {"name": "NQDSetPt", "symbol_class": 2, "code_offset": 0x5678},
                    {"name": "NQDLockPixels", "symbol_class": 2, "code_offset": 0x9ABC},
                    {"name": "NQDEmptyRgn", "symbol_class": 2, "code_offset": 0x1957C},
                ]
            }
        }
        report = coverage.audit(reference, native, companions=companions)
        self.assertEqual(report["native_archive_exports"], 0)
        self.assertEqual(report["libraries"]["NQD"]["native_archive_exports"], 4)
        with self.assertRaisesRegex(ValueError, "Unparsed NQD Toolbox binding"):
            coverage.native_entries(source.replace("0x1234", "offset"))
        with self.assertRaisesRegex(ValueError, "Unparsed NQD native binding"):
            coverage.native_entries(source.replace("0x5678", "offset"))
        with self.assertRaisesRegex(ValueError, "Unparsed NQD Toolbox binding"):
            coverage.native_entries(source.replace("0x1957c", "offset"))
        with self.assertRaisesRegex(ValueError, "Duplicate native binding"):
            coverage.native_entries(source.replace("NQDEmptyRgn", "NQDNewRgn"))

    def test_extension_satisfies_import_without_counting_as_reference_coverage(self):
        source = '{"Optional", fn, 4, 0xffffffff, NULL, ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_EXTENSION},'
        native = coverage.native_entries(source)
        imports = [{"name": "Optional", "symbol_class": 2, "weak": True}]
        reference = {"exports": [{"name": "Original", "symbol_class": 2, "code_offset": 0x1234}]}
        report = coverage.audit(reference, native, imports)
        self.assertEqual(report["native_archive_exports"], 0)
        self.assertEqual(report["native_companion_only_exports"], 0)
        self.assertEqual(report["native_extension_exports"], ["Optional"])
        self.assertEqual(report["pending_reference_exports"], 1)
        self.assertEqual(report["application_native_imports"], 1)
        self.assertEqual(report["application_pending_weak"], 0)
        self.assertFalse(report["application"][0]["in_reference"])
        for invalid in (source.replace("0xffffffff", "0x4321"), source.replace("NULL", '"CoreFoundationLib"')):
            with self.assertRaises(ValueError):
                coverage.native_entries(invalid)
        reference["exports"][0]["name"] = "Optional"
        with self.assertRaises(ValueError):
            coverage.audit(reference, native, imports)

    def test_audit_distinguishes_data_weak_and_missing_reference(self):
        reference = {
            "exports": [
                {"name": "Native", "symbol_class": 2, "code_offset": 0x1234},
                {"name": "Fallback", "symbol_class": 2, "section": -3, "offset": 7},
                {"name": "Data", "symbol_class": 1},
            ],
            "imports": [{"name": "Fallback", "library": "ExampleLib", "symbol_class": 2, "index": 7}],
        }
        imports = [
            {"name": name, "symbol_class": kind, "weak": weak}
            for name, kind, weak in [
                ("Native", 2, False),
                ("Fallback", 2, False),
                ("Data", 1, False),
                ("NewerOptional", 2, True),
            ]
        ]
        result = coverage.audit(
            reference, {"Native": {"offset": 0x1234, "library": None}}, imports, {"Fallback", "Data"}
        )
        self.assertEqual(result["native_archive_exports"], 1)
        self.assertEqual(result["pending_reference_exports"], 2)
        self.assertEqual(result["application_native_imports"], 1)
        self.assertEqual(result["application_pending_strong"], 2)
        self.assertEqual(result["application_pending_weak"], 1)
        self.assertEqual(result["pending_exports_by_origin"], {"CarbonLib": 1, "ExampleLib": 1})
        self.assertEqual(
            [(item["name"], item["library"]) for item in result["pending"]],
            [("Data", "CarbonLib"), ("Fallback", "ExampleLib")],
        )
        self.assertEqual(result["application_other_native_calls_observed"], 1)
        self.assertFalse(result["claims_full_compatibility"])
        self.assertFalse(result["application"][2]["in_reference"])
        for bad in ({"Unknown": 0}, {"Native": 0}, {"Data": 0}):
            with self.assertRaises(ValueError):
                coverage.audit(reference, {name: {"offset": offset, "library": None} for name, offset in bad.items()})

    def test_reexports_require_matching_import_identity(self):
        flagged = '{"CFArrayApplyFunction", fn, (4 << 3), 0x1c1, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY},'
        self.assertEqual(
            coverage.native_entries(flagged),
            {"CFArrayApplyFunction": {"offset": 0x1C1, "library": "CoreFoundationLib"}},
        )
        with self.assertRaises(ValueError):
            coverage.native_entries(flagged.replace("ROMLIB_CARBON_PPC_ONLY", "UNKNOWN_FLAG"))
        with self.assertRaises(ValueError):
            coverage.native_entries(
                '{"Native", fn, 4, 0x1234},' + flagged.replace("ROMLIB_CARBON_PPC_ONLY", "UNKNOWN_FLAG")
            )
        native = coverage.native_entries('{"PLstrcmp", function, 0x1234, 0xbf7, "StdCLib"},')
        reference = {
            "exports": [{"name": "PLstrcmp", "symbol_class": 2, "section": -3, "offset": 0xBF7}],
            "imports": [{"index": 0xBF7, "name": "PLstrcmp", "library": "StdCLib", "symbol_class": 2}],
        }
        result = coverage.audit(reference, native)
        self.assertEqual(result["native_reexport_exports"], 1)
        self.assertEqual(result["native_code_exports"], 0)
        self.assertEqual(result["unverified_companion_libraries"], ["StdCLib"])
        for field, wrong in (("library", "Other"), ("name", "Other"), ("index", 0), ("symbol_class", 1)):
            original = reference["imports"][0][field]
            reference["imports"][0][field] = wrong
            with self.assertRaises(ValueError):
                coverage.audit(reference, native)
            reference["imports"][0][field] = original
        reference["exports"][0]["section"] = 1
        with self.assertRaises(ValueError):
            coverage.audit(reference, native)

    def test_unbound_reexport_provider_requires_companion_audit(self):
        reference = {
            "exports": [{"name": "Fallback", "symbol_class": 2, "section": -3, "offset": 7}],
            "imports": [{"index": 7, "name": "Fallback", "symbol_class": 2, "library": "CompanionLib"}],
        }
        result = coverage.audit(reference, {})
        self.assertEqual(result["unverified_companion_libraries"], ["CompanionLib"])
        self.assertEqual(result["pending_reference_exports"], 1)
        companion = {"exports": [{"name": "Fallback", "symbol_class": 2, "code_offset": 32}]}
        result = coverage.audit(reference, {}, companions={"CompanionLib": companion})
        self.assertEqual(result["unverified_companion_libraries"], [])
        self.assertEqual(result["libraries"]["CompanionLib"]["native_archive_exports"], 0)
        self.assertEqual(result["libraries"]["CompanionLib"]["pending_reference_exports"], 1)
        reference["imports"].clear()
        with self.assertRaisesRegex(ValueError, "Missing reference re-export origin: Fallback"):
            coverage.audit(reference, {})

    def test_reexport_missing_from_saved_companion_is_reported(self):
        native = {"NewExport": {"library": "CompanionLib", "offset": 7}}
        reference = {
            "exports": [{"name": "NewExport", "symbol_class": 2, "section": -3, "offset": 7}],
            "imports": [{"name": "NewExport", "symbol_class": 2, "library": "CompanionLib", "index": 7}],
        }
        companion = {"exports": [{"name": "OlderExport", "symbol_class": 2, "code_offset": 16}]}
        result = coverage.audit(reference, native, companions={"CompanionLib": companion})
        self.assertEqual(result["native_archive_exports"], 1)
        self.assertEqual(result["libraries"]["CompanionLib"]["native_archive_exports"], 0)
        self.assertEqual(result["libraries"]["CompanionLib"]["pending_reference_exports"], 1)
        self.assertEqual(result["unverified_companion_reexports"], [{"library": "CompanionLib", "name": "NewExport"}])

    def test_data_reexports_require_data_in_both_libraries(self):
        source = '    CARBON_DATA("Epoch", 0xc9, "CoreFoundationLib", 0x41cd27e4, 0x00000000),'
        native = coverage.native_entries(source)
        imports = [{"name": "Epoch", "symbol_class": 1, "weak": False}]
        original = {"name": "Epoch", "symbol_class": 1}
        reference = {
            "exports": [dict(original, section=-3, offset=0xC9)],
            "imports": [dict(original, index=0xC9, library="CoreFoundationLib")],
        }
        companions = {"CoreFoundationLib": {"exports": [original]}}
        report = coverage.audit(reference, native, imports, companions=companions)
        self.assertEqual(report["native_data_exports"], 1)
        self.assertEqual(report["application_native_imports"], 1)
        self.assertEqual(report["application_other_native_calls_observed"], 0)
        for row in (reference["exports"][0], reference["imports"][0], original):
            row["symbol_class"] = 2
            with self.assertRaises(ValueError):
                coverage.audit(reference, native, imports, companions=companions)
            row["symbol_class"] = 1
        with self.assertRaises(ValueError):
            coverage.native_entries(source + "\n" + source)
        with self.assertRaises(ValueError):
            coverage.native_entries(source.replace("0x00000000", "numeric_word"))

    def test_callback_reexports_are_data_records(self):
        source = (
            '    CARBON_CALLBACK_DATA("Callbacks", 0xe3, "CoreFoundationLib", '
            "ROMLIB_CARBON_DATA_TYPE_CALLBACKS, 0x3234),"
        )
        self.assertEqual(
            coverage.native_entries(source),
            {"Callbacks": {"offset": 0xE3, "library": "CoreFoundationLib", "data": True, "data_offset": 0x3234}},
        )
        with self.assertRaises(ValueError):
            coverage.native_entries(source.replace("TYPE_CALLBACKS", "UNKNOWN"))

    def test_shared_corefoundation_key_slots(self):
        source = 'CARBON_CF_KEY("Key", 0x100, 0x200, "Key text")\nCARBON_CF_KEY_ALIAS("Alias", 0x101, 0x204, 0x200)'
        native = coverage.native_entries(source)
        self.assertEqual(
            native["Key"], {"offset": 0x100, "data_offset": 0x200, "data": True, "library": "CoreFoundationLib"}
        )
        self.assertEqual(
            native["Alias"], {"offset": 0x101, "data_offset": 0x204, "data": True, "library": "CoreFoundationLib"}
        )
        with self.assertRaises(ValueError):
            coverage.native_entries(source.replace('"Key text"', "invalid"))

    def test_system_allocator_reexport_checks_the_shared_data_offset(self):
        native = coverage.native_entries(
            '    CARBON_SYSTEM_ALLOCATOR_DATA("Allocator", 0x15d, "CoreFoundationLib", 0x3164),'
        )
        reference = {
            "exports": [{"name": "Allocator", "section": -3, "symbol_class": 1, "offset": 0x15D}],
            "imports": [{"name": "Allocator", "index": 0x15D, "library": "CoreFoundationLib", "symbol_class": 1}],
        }
        row = {"name": "Allocator", "section": 1, "symbol_class": 1, "offset": 0x3164}
        companions = {"CoreFoundationLib": {"exports": [row]}}
        result = coverage.audit(reference, native, companions=companions)
        self.assertEqual(result["native_data_exports"], 1)
        row["offset"] += 4
        with self.assertRaises(ValueError):
            coverage.audit(reference, native, companions=companions)

    def test_quicktime_component_validates_provider_body_and_multimedia_reexport(self):
        source = "CARBON_QUICKTIME_COMPONENT(MCIdle, 0x11c94, 0x62c, 0x1a, 0)"
        native = coverage.native_entries(source)
        provider, multimedia = "QuickTimeLib", "Apple;Carbon;Multimedia"
        companions = {
            provider: {"exports": [{"name": "MCIdle", "symbol_class": 2, "code_offset": 0x11c94}]},
            multimedia: {
                "exports": [{"name": "MCIdle", "symbol_class": 2, "section": -3, "offset": 0x62c}],
                "imports": [{"name": "MCIdle", "library": provider, "symbol_class": 2, "index": 0x62c}],
            },
        }
        result = coverage.audit({"exports": []}, native, companions=companions)
        self.assertEqual(result["native_companion_only_exports"], 2)
        companions[multimedia]["imports"][0]["library"] = "OtherLib"
        with self.assertRaisesRegex(ValueError, "Missing or mismatched companion re-export"):
            coverage.audit({"exports": []}, native, companions=companions)

    def test_sdk_component_needs_matching_multimedia_import(self):
        native = coverage.native_entries(
            "CARBON_SDK_COMPONENT(QTStreamLib, QTSSourcerSetInfo, 0x6d4, 0x507, 044)"
        )
        source = "Apple;Carbon;Multimedia"
        companions = {
            source: {
                "exports": [{"name": "QTSSourcerSetInfo", "symbol_class": 2, "section": -3, "offset": 0x6d4}],
                "imports": [{"name": "QTSSourcerSetInfo", "library": "QTStreamLib", "symbol_class": 2, "index": 0x6d4}],
            },
        }
        report = coverage.audit({"exports": []}, native, companions=companions)
        self.assertEqual(report["native_sdk_component_dispatchers"], 1)
        self.assertEqual(report["libraries"][source]["native_archive_exports"], 1)
        self.assertNotIn("QTStreamLib", report["libraries"])
        companions[source]["imports"][0]["library"] = "QuickTimeLib"
        with self.assertRaisesRegex(ValueError, "Invalid SDK component import"):
            coverage.audit({"exports": []}, native, companions=companions)

    def test_partial_companion_checks_present_symbols_and_records_missing_bindings(self):
        native = coverage.native_entries(
            '{"Resident", fn, 0, 0x10, "InterfaceLib", ROMLIB_CARBON_COMPANION_ONLY},'
            '{"Overlay", fn, 0, 0x20, "InterfaceLib", ROMLIB_CARBON_COMPANION_ONLY},'
        )
        companions = {"InterfaceLib": {"exports": [{"name": "Overlay", "symbol_class": 2, "code_offset": 0x20}]}}
        with self.assertRaisesRegex(ValueError, "Missing or mismatched companion reference"):
            coverage.audit({"exports": []}, native, companions=companions)
        report = coverage.audit(
            {"exports": []}, native, companions=companions, partial_companions={"InterfaceLib"}
        )
        self.assertEqual(report["partial_companion_libraries"], ["InterfaceLib"])
        self.assertEqual(report["libraries"]["InterfaceLib"]["native_archive_exports"], 1)
        self.assertEqual(
            report["unverified_partial_companion_bindings"], [{"library": "InterfaceLib", "name": "Resident"}]
        )
        companions["InterfaceLib"]["exports"][0]["symbol_class"] = 1
        with self.assertRaisesRegex(ValueError, "InterfaceLib:Overlay"):
            coverage.audit({"exports": []}, native, companions=companions, partial_companions={"InterfaceLib"})

    def test_companion_only_exports_keep_distinct_scope_and_require_metadata(self):
        source = (
            '{"Private", fn, 4, 0x461fc, "CoreFoundationLib", ROMLIB_CARBON_PPC_ONLY | ROMLIB_CARBON_COMPANION_ONLY},'
        )
        native = coverage.native_entries(source)
        self.assertTrue(native["CoreFoundationLib", "Private"]["companion_only"])
        reference = {"exports": [{"name": "Private", "symbol_class": 2, "code_offset": 99}]}
        companion = {
            "exports": [
                {"name": "Private", "symbol_class": 2, "code_offset": 0x461FC},
                {"name": "Data", "symbol_class": 1},
            ]
        }
        imports = [{"name": "Private", "symbol_class": 2, "weak": False}]
        result = coverage.audit(reference, native, imports, companions={"CoreFoundationLib": companion})
        self.assertEqual(result["native_archive_exports"], 0)
        self.assertEqual(result["native_archive_total_exports"], 1)
        self.assertEqual(result["native_companion_only_exports"], 1)
        self.assertEqual(result["pending_reference_exports"], 1)
        self.assertEqual(result["application_native_imports"], 0)
        self.assertEqual(result["unverified_companion_libraries"], [])
        self.assertEqual(
            result["libraries"]["CoreFoundationLib"],
            {"reference_exports": 2, "native_archive_exports": 1, "pending_reference_exports": 1},
        )
        both = coverage.native_entries(source + '{"Private", main_fn, 4, 0x63},')
        both_result = coverage.audit(reference, both, imports, companions={"CoreFoundationLib": companion})
        self.assertEqual(both_result["native_archive_exports"], 1)
        self.assertEqual(both_result["native_archive_total_exports"], 2)
        self.assertEqual(both_result["native_companion_only_exports"], 1)
        self.assertEqual(both_result["application_native_imports"], 1)
        with self.assertRaisesRegex(ValueError, "Duplicate native binding"):
            coverage.native_entries(source + '{"Private", main_fn, 4, 0x63, "CoreFoundationLib"},')
        with self.assertRaises(ValueError):
            coverage.audit(reference, native)
        for field, value in (("symbol_class", 1), ("code_offset", 0)):
            old = companion["exports"][0][field]
            companion["exports"][0][field] = value
            with self.assertRaises(ValueError):
                coverage.audit(reference, native, companions={"CoreFoundationLib": companion})
            companion["exports"][0][field] = old
        with self.assertRaises(ValueError):
            coverage.native_entries('{"Private", fn, 4, 0x461fc, ROMLIB_CARBON_COMPANION_ONLY},')


if __name__ == "__main__":
    unittest.main()
