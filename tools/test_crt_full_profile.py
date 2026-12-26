#!/usr/bin/env python3
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crt_full_profile as full  # noqa: E402
import crt_utility_ports as utility  # noqa: E402
from crt_elf import runtime_paths  # noqa: E402
from test_crt_elf import write_elf  # noqa: E402

COMMIT = "a" * 40


class FullProfileTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.sdk = Path(temp.name)
        self.manifest = {"stage": "06-web", "target": {"os": "linux", "arch": "x86_64"}, "source_commit": COMMIT}
        for name in full.REQUIRED:
            path = self.sdk / name
            if path.suffix:
                path.parent.mkdir(parents=True, exist_ok=True)
                path.write_text("x")
            else:
                path.mkdir(parents=True, exist_ok=True)
        (self.sdk / "lib").mkdir()
        (self.sdk / "lib/libc.so").write_bytes(b"libc")
        (self.sdk / "VERSION").write_text("v0.6.0\n")
        (self.sdk / "manifest.json").write_text(json.dumps(self.manifest))
        # The port rules are the Development profile's (test_dev_sdk).
        patch = mock.patch.object(full.dev, "port_problems", return_value=[])
        self.port_problems = patch.start()
        self.addCleanup(patch.stop)

    def profile(self):
        return json.loads((self.sdk / full.SIDECAR).read_text())

    def test_write_then_check(self):
        full.write(self.sdk, COMMIT, False)
        self.assertEqual(full.check(self.sdk, self.manifest), [])
        self.assertFalse(self.profile()["producer_working_tree_dirty"])
        self.assertIn("json-sha2-1", self.profile()["capabilities"])

    def test_missing_utility_port_fails(self):
        full.write(self.sdk, COMMIT, False)
        self.port_problems.return_value = ["Full SDK missing static/shared cjson dependency"]
        self.assertIn("Full SDK missing static/shared cjson dependency", full.check(self.sdk, self.manifest))

    def test_another_packaging_tree_is_dirty(self):
        full.write(self.sdk, "b" * 40, False)
        self.assertTrue(self.profile()["producer_working_tree_dirty"])

    def test_no_update_in_place(self):
        full.write(self.sdk, COMMIT, False)
        with self.assertRaises(ValueError):
            full.write(self.sdk, COMMIT, False)

    def test_other_stage_is_refused(self):
        (self.sdk / "manifest.json").write_text(json.dumps(dict(self.manifest, stage="05-ui")))
        with self.assertRaises(ValueError):
            full.write(self.sdk, COMMIT, False)

    def test_changed_runtime_and_missing_content_fail(self):
        full.write(self.sdk, COMMIT, False)
        (self.sdk / "lib/libc.so").write_bytes(b"other")
        (self.sdk / "libexec/crtweb").rmdir()
        problems = full.check(self.sdk, self.manifest)
        self.assertIn("Full SDK runtime digest mismatch", problems)
        self.assertIn("Full SDK is missing libexec/crtweb", problems)


class UtilityPortRelocationTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.sdk = self.root / "sdk"
        self.web = self.sdk / "libexec/crtweb/WebProcess"
        self.web.parent.mkdir(parents=True)
        (self.sdk / "lib/pkgconfig").mkdir(parents=True)
        self.inherited_la = self.sdk / "lib/libold.la"
        self.inherited_la.write_text("# libtool library\n", encoding="utf-8")
        self.port = self.sdk / "lib/libcjson.so"
        self.pc = self.sdk / "lib/pkgconfig/libcjson.pc"
        self.elf_build_lib = "/build/staged/sdk/lib"
        write_elf(self.web, self.elf_build_lib)

    def add(self, port_rpath):
        def install(*args):
            write_elf(self.port, port_rpath)
            self.pc.write_text(f"prefix={self.sdk}\nlibdir={self.sdk}/lib\n", encoding="utf-8")

        with mock.patch.object(utility.media, "fetch_port_sources"), \
                mock.patch.object(utility, "build", side_effect=install), \
                mock.patch.object(utility, "records", return_value=[]):
            utility.add(self.root, self.sdk, self.root / "work",
                        {"target": {"os": "linux"}}, {}, jobs=1, test=True)

    def test_relocates_new_port_but_leaves_web_and_inherited_text_alone(self):
        old = self.web.read_bytes()
        self.add(f"$ORIGIN:{self.elf_build_lib}")
        self.assertEqual(self.web.read_bytes(), old)
        self.assertTrue(self.inherited_la.is_file())
        self.assertEqual(runtime_paths(self.port), ["$ORIGIN"])
        self.assertEqual(self.pc.read_text(encoding="utf-8"),
                         "prefix=${pcfiledir}/../..\nlibdir=${prefix}/lib\n")

    def test_rejects_a_new_library_without_a_relative_runtime_path(self):
        with self.assertRaisesRegex(ValueError, r"only usable runtime path .*libcjson.so"):
            self.add(self.elf_build_lib)


if __name__ == "__main__":
    unittest.main()
