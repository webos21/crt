#!/usr/bin/env python3
import json
from pathlib import Path
import sys
import tempfile
import unittest
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parent))
import crt_full_profile as full  # noqa: E402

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


if __name__ == "__main__":
    unittest.main()
