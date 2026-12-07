import json
from pathlib import Path
import sys
import tempfile
import unittest
import zipfile

sys.path.insert(0, str(Path(__file__).parent))
import dev_sdk_abi_gate as gate


def state(**binaries):
    return {"binaries": {name: {"sha256": name, **value} for name, value in binaries.items()}, "aliases": {}}


def kinds(rows):
    return sorted(row["kind"] for row in rows)


SHARED = {"exports": [["a@@CRT_1.0", "FUNC", "GLOBAL", "DEFAULT", None], ["table@@CRT_1.0", "OBJECT", "GLOBAL", "DEFAULT", 8]],
          "imports": [], "needed": ["libc.so"], "soname": "libx.so"}


class Classification(unittest.TestCase):
    def test_identical_snapshots_have_no_findings(self):
        old = state(libx=SHARED)
        self.assertEqual(([], []), gate.classify(old, old))

    def test_additions_pass_and_are_listed(self):
        new = {**SHARED, "exports": SHARED["exports"] + [["b", "FUNC", "GLOBAL", "DEFAULT", None]]}
        breaking, review = gate.classify(state(libx=SHARED), state(libx=new, liby=SHARED))
        self.assertEqual([], breaking)
        self.assertEqual(["export-added", "image-added"], kinds(review))

    def test_a_removed_export_a_resized_object_and_a_removed_image_fail(self):
        new = {**SHARED, "exports": [["table@@CRT_1.0", "OBJECT", "GLOBAL", "DEFAULT", 16]]}
        breaking, review = gate.classify(state(libx=SHARED, liby=SHARED), state(libx=new))
        self.assertEqual(["export-changed", "export-removed", "image-removed"], kinds(breaking))
        self.assertEqual([], review)

    def test_exports_lost_by_a_program_are_for_review_but_its_dependencies_still_fail(self):
        for marker in ({"file_type": "execute"}, {"elf_type": 2}, {"interpreter": "/lib/ld.so"}):
            old = {**SHARED, **marker}
            breaking, review = gate.classify(state(sh=old), state(sh={**old, "exports": [], "needed": []}))
            self.assertEqual(["dependency-removed"], kinds(breaking), marker)
            self.assertEqual(["executable-export-removed"] * 2, kinds(review), marker)

    def test_a_library_that_turns_into_a_program_keeps_its_exports_protected(self):
        old, new = {**SHARED, "file_type": "dll"}, {**SHARED, "file_type": "execute", "exports": []}
        self.assertEqual(["export-removed", "export-removed", "load-metadata-changed"],
                         kinds(gate.classify(state(x=old), state(x=new))[0]))

    def test_a_removed_static_definition_fails(self):
        breaking, _ = gate.classify(state(a={"static_symbols": [["pselect", "T"]]}), state(a={"static_symbols": []}))
        self.assertEqual(["definition-removed"], kinds(breaking))

    def test_dependency_and_load_metadata_changes_fail(self):
        new = {**SHARED, "needed": ["libc.so", "libm.so"], "soname": "libx.so.2"}
        breaking, _ = gate.classify(state(libx=SHARED), state(libx=new))
        self.assertEqual(["dependency-added", "load-metadata-changed"], kinds(breaking))

    def test_a_new_pe_dll_fails_but_a_new_symbol_of_a_known_dll_is_for_review(self):
        old = state(x={"exports": [], "imports": [["kernel32.dll", "Sleep"]]})
        same_dll = state(x={"exports": [], "imports": [["kernel32.dll", "Sleep"], ["kernel32.dll", "Beep"]]})
        breaking, review = gate.classify(old, same_dll)
        self.assertEqual(([], ["import-added"]), (breaking, kinds(review)))
        new_dll = state(x={"exports": [], "imports": [["kernel32.dll", "Sleep"], ["ws2_32.dll", "send"]]})
        self.assertEqual(["dependency-added"], kinds(gate.classify(old, new_dll)[0]))

    def test_macho_current_versions_are_for_review_but_compatibility_versions_fail(self):
        def image(current, compatibility, sdk):
            return {"sdk": sdk, "dylib_versions": {"LC_LOAD_DYLIB libS": {"current": current, "compatibility": compatibility}}}
        old = state(x=image("1.1", "1.0", "15.0"))
        breaking, review = gate.classify(old, state(x=image("1.2", "1.0", "15.2")))
        self.assertEqual(([], ["build-sdk-changed", "dylib-current-version"]), (breaking, kinds(review)))
        self.assertEqual(["load-metadata-changed"], kinds(gate.classify(old, state(x=image("1.1", "2.0", "15.0")))[0]))

    def test_a_field_the_gate_does_not_know_fails(self):
        self.assertEqual(["load-metadata-changed"], kinds(gate.classify(state(x={"new_field": 1}), state(x={"new_field": 2}))[0]))


class Acceptance(unittest.TestCase):
    FINDING = {"path": "lib/libc.so", "kind": "export-removed", "item": ["a", "FUNC"]}

    def test_only_an_exact_entry_for_this_host_with_a_reason_accepts_a_finding(self):
        entry = {"host": "linux-x86_64", **self.FINDING, "reason": "reviewed"}
        failing, allowed, unused = gate.apply_accepted([self.FINDING], [entry], "linux-x86_64")
        self.assertEqual(([], 1, []), (failing, len(allowed), unused))
        self.assertEqual([self.FINDING], gate.apply_accepted([self.FINDING], [entry], "linux-aarch64")[0])
        other = {**entry, "item": ["b", "FUNC"]}
        self.assertEqual(([self.FINDING], [], [other]), gate.apply_accepted([self.FINDING], [other], "linux-x86_64"))
        with self.assertRaises(gate.GateError):
            gate.apply_accepted([self.FINDING], [{**entry, "reason": ""}], "linux-x86_64")

    def test_an_items_list_accepts_each_name_and_reports_the_stale_one(self):
        entry = {"host": "linux-x86_64", "path": "lib/libc.so", "kind": "export-removed",
                 "items": [["a", "FUNC"], ["gone", "FUNC"]], "reason": "reviewed"}
        failing, allowed, unused = gate.apply_accepted([self.FINDING], [entry], "linux-x86_64")
        self.assertEqual(([], 1, [["gone", "FUNC"]]), (failing, len(allowed), [row["item"] for row in unused]))


class Baseline(unittest.TestCase):
    def test_every_supported_host_has_a_pinned_signed_release(self):
        pins = json.loads(gate.PINS.read_text(encoding="utf-8"))
        self.assertEqual({"linux-x86_64", "linux-aarch64", "macos-aarch64", "windows-x86_64", "windows-aarch64"},
                         set(pins["hosts"]))
        for host, pin in pins["hosts"].items():
            self.assertIn(host, pin["asset"])
            self.assertEqual(pin["asset"] + ".sig", pin["signature"]["name"])
            self.assertEqual((64, 256), (len(pin["sha256"]), pin["signature"]["size"]))

    def test_a_zip_that_escapes_its_directory_is_refused(self):
        with tempfile.TemporaryDirectory() as raw:
            archive = Path(raw) / "a.zip"
            with zipfile.ZipFile(archive, "w") as bundle:
                bundle.writestr("../outside", "x")
            with self.assertRaises(gate.GateError):
                gate.extract(archive, Path(raw) / "out")
            self.assertFalse((Path(raw) / "outside").exists())

    def test_a_baseline_that_does_not_match_its_pin_is_never_extracted(self):
        pins = json.loads(gate.PINS.read_text(encoding="utf-8"))
        with tempfile.TemporaryDirectory() as raw:
            root = Path(raw)
            pin = pins["hosts"]["linux-x86_64"]
            for name in (pin["asset"], pin["signature"]["name"]):
                (root / name).write_bytes(b"tampered")
            (root / "work").mkdir()
            if not gate.shutil.which("openssl"):
                self.skipTest("openssl is not installed")
            with self.assertRaises(gate.signed.SmokeError):
                gate.fetch_baseline(pins, "linux-x86_64", root / "work", root)
            self.assertFalse((root / "work/baseline").exists())


if __name__ == "__main__":
    unittest.main()
