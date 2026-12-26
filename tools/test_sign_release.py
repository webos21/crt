#!/usr/bin/env python3
"""sign_release.py against a fake GitHub and a throwaway key."""

import contextlib
import copy
import hashlib
import io
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest
from unittest import mock

import release_signing as rs
import sign_release

TAG = "v0.6.0+full.linux.x64"


@unittest.skipUnless(shutil.which("openssl"), "openssl is required")
class SignReleaseTest(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.key, self.public = self.root / "key.pem", self.root / "key.pub"
        subprocess.run(["openssl", "genpkey", "-algorithm", "RSA", "-pkeyopt", "rsa_keygen_bits:2048",
                        "-out", str(self.key)], check=True, capture_output=True)
        subprocess.run(["openssl", "pkey", "-in", str(self.key), "-pubout", "-out", str(self.public)],
                       check=True, capture_output=True)
        der = rs.run("openssl", "pkey", "-pubin", "-in", self.public, "-outform", "DER")

        self.files = {"a.tar.xz": b"alpha", "SHA256SUMS-linux-x86_64": b"sums"}
        assets = {name: {"id": index, "size": len(data), "sha256": hashlib.sha256(data).hexdigest()}
                  for index, (name, data) in enumerate(self.files.items(), 1)}
        self.view = {"tag": TAG, "commit": "0" * 40, "draft": True, "assets": assets}
        self.receipt = {"run_id": 7, "release_id": 1, "draft": copy.deepcopy(self.view)}

        for patch in (mock.patch.object(rs, "PUBLISHER_SPKI", hashlib.sha256(der).hexdigest()),
                      mock.patch.object(rs, "release_view", lambda *_: copy.deepcopy(self.view)),
                      mock.patch.object(rs, "gh", self.gh),
                      mock.patch.object(sign_release, "receipts", lambda _: iter([self.receipt]))):
            patch.start()
            self.addCleanup(patch.stop)

    def gh(self, *args):
        if args[1] == "download":
            name = args[args.index("--pattern") + 1]
            (Path(args[args.index("--dir") + 1]) / name).write_bytes(self.files[name])
        elif args[1] == "upload":
            for path in args[args.index("--clobber") + 1:]:
                self.view["assets"][path.name] = {"id": 100, "size": 256, "sha256": rs.sha256(path)}
        return b""

    def run_tool(self, *extra):
        output = io.StringIO()
        with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
            status = sign_release.main(["--version", "0.6.0", "--host", "linux.x64", "--key", str(self.key),
                                        "--public-key", str(self.public), "--work", str(self.root / "work"), *extra])
        return status, output.getvalue()

    def test_signs_uploads_and_repeats(self):
        for _ in range(2):
            status, output = self.run_tool("--upload")
            self.assertEqual(status, 0, output)
            self.assertIn("stage_run_id=7", output)
        self.assertEqual(set(self.view["assets"]), set(self.files) | {name + ".sig" for name in self.files})

    def test_without_upload_the_draft_is_untouched(self):
        status, output = self.run_tool()
        self.assertEqual(status, 0, output)
        self.assertEqual(set(self.view["assets"]), set(self.files))
        self.assertTrue((self.root / "work" / TAG / "a.tar.xz.sig").is_file())

    def test_changed_draft_is_refused_before_signing(self):
        self.view["assets"]["a.tar.xz"]["sha256"] = "f" * 64
        status, output = self.run_tool("--upload")
        self.assertEqual(status, 1, output)
        self.assertFalse((self.root / "work").exists())

    def test_another_key_is_refused(self):
        with mock.patch.object(rs, "PUBLISHER_SPKI", "0" * 64):
            status, output = self.run_tool("--upload")
        self.assertEqual(status, 1, output)
        self.assertEqual(set(self.view["assets"]), set(self.files))


if __name__ == "__main__":
    unittest.main()
