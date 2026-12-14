#!/usr/bin/env python3
"""The built-in Mach-O symbol renaming used where Xcode has no llvm-objcopy (macOS only)."""

import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

from namespace_crtui_lvgl import is_macho_archive, rename_macho_archive


@unittest.skipUnless(sys.platform == "darwin", "needs the Xcode toolchain")
class MachoRenameTest(unittest.TestCase):
    def test_renames_definitions_and_references_across_members(self):
        sources = {
            "a_definition_with_a_long_member_name.c": "int lv_value(void) { return 42; }\n",
            "user.c": "int lv_value(void); int main(void) { return lv_value() != 42; }\n",
        }
        with tempfile.TemporaryDirectory() as directory:
            work = Path(directory)
            objects = []
            for name, text in sources.items():
                (work / name).write_text(text, encoding="utf-8")
                objects.append(work / (name + ".o"))
                subprocess.run(["xcrun", "clang", "-c", work / name, "-o", objects[-1]], check=True)
            archive, result = work / "in.a", work / "out.a"
            subprocess.run(["xcrun", "ar", "rcs", archive, *objects], check=True)
            self.assertTrue(is_macho_archive(archive))

            rename_macho_archive(archive, result, {"_lv_value": "_crtui_private_lv_value"})
            subprocess.run(["xcrun", "ranlib", result], check=True)

            symbols = subprocess.check_output(["xcrun", "nm", "-j", result], text=True).split()
            self.assertNotIn("_lv_value", symbols)
            self.assertEqual(symbols.count("_crtui_private_lv_value"), 2)
            program = work / "program"
            subprocess.run(["xcrun", "clang", result, "-Wl,-u,_main", "-o", program], check=True)
            subprocess.run([program], check=True)


if __name__ == "__main__":
    unittest.main()
