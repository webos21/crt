from pathlib import Path
import sys
import unittest

sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_libc_exports as check

ROOT = Path(__file__).resolve().parent.parent


class Manifest(unittest.TestCase):
    def test_names_are_read_past_comments(self):
        text = "# note; not a name\nCRT_1.0 {\n  global:\n    a; # used by x\n    _b;\n  local:\n    *;\n};\n"
        self.assertEqual(["a", "_b"], check.manifest_names(text))

    def test_a_pattern_or_a_missing_local_catch_all_is_refused(self):
        for text in ("CRT_1.0 {\n  global: *;\n};\n", "CRT_1.0 {\n  global:\n    __crt_*;\n  local:\n    *;\n};\n",
                     "CRT_1.0 {\n  global: a;\n};\n"):
            with self.assertRaises(ValueError):
                check.manifest_names(text)

    def test_the_checked_in_manifest_parses_and_has_no_duplicates(self):
        names = check.manifest_names((ROOT / "libc/libc.map.txt").read_text(encoding="utf-8"))
        self.assertGreater(len(names), 800)
        self.assertEqual(len(names), len(set(names)))


class Check(unittest.TestCase):
    def test_only_file_scope_non_static_declarations_count(self):
        tree = {"kind": "TranslationUnitDecl", "inner": [
            {"kind": "FunctionDecl", "name": "open", "mangledName": "open"},
            {"kind": "FunctionDecl", "name": "helper", "storageClass": "static"},
            {"kind": "VarDecl", "name": "environ", "storageClass": "extern"},
            {"kind": "FunctionDecl", "name": "outer", "storageClass": "static",
             "inner": [{"kind": "VarDecl", "name": "local"}]}]}
        self.assertEqual({"open", "environ"}, check.declared_names(tree))

    def test_a_declared_definition_that_is_not_exported_and_an_unlisted_export_are_reported(self):
        found = check.problems(["a"], {"a", "leak", "CRT_1.0"}, {"a", "pselect", "sin"}, {"a", "pselect", "internal"})
        self.assertEqual(2, len(found), found)
        self.assertIn("pselect", found[0])
        self.assertIn("leak", found[1])

    def test_without_a_manifest_only_the_gap_is_reported(self):
        found = check.problems(None, {"a", "extra"}, {"a", "pselect"}, {"a", "pselect"})
        self.assertEqual(1, len(found), found)
        self.assertIn("pselect", found[0])

    def test_names_are_compared_as_c_spells_them(self):
        self.assertEqual(("_Exit", "__errno", "open"), (check.c_name("__Exit", "macos"),
                         check.c_name("___errno", "macos"), check.c_name("open@@CRT_1.0", "linux")))

    def test_a_matching_library_has_no_problems(self):
        self.assertEqual([], check.problems(["a"], {"a", "CRT_1.0"}, {"a", "sin"}, {"a", "internal"}))


if __name__ == "__main__":
    unittest.main()
