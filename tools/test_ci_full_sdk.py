"""Offline coverage for Full SDK byte qualification and protected promotion."""
import copy
import hashlib
import io
import json
from pathlib import Path
import tarfile
import tempfile
from types import SimpleNamespace
import unittest
from unittest.mock import patch

import ci_full_sdk as full
import crt_full_sdk_install as install
import crt_sdk_release as collector
import release_signing as signing

COMMIT = "a" * 40
REPO = "owner/crt"
VERSION = full.sdk_publish.SDK_VERSION


def write_json(path, data):
    path.write_text(json.dumps(data), encoding="utf-8")


def write_tar_json(path, name, data):
    payload = json.dumps(data).encode()
    with tarfile.open(path, "w:xz") as archive:
        entry = tarfile.TarInfo(name)
        entry.size = len(payload)
        archive.addfile(entry, io.BytesIO(payload))


class ByteQualification(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.assets = self.root / "assets"
        self.assets.mkdir()
        self.info = full.identity("linux-x64", "2", VERSION)
        self.target = self.info["target"]
        self.web = {"development_candidate": False, "reasons": [], "approval": {"approved_by": "owner"}}
        self.kinds = full.expected_assets(self.info)
        for name in self.kinds:
            (self.assets / name).write_bytes(name.encode())
        self.write_manifest()

    def write_manifest(self):
        entries = []
        for name, kind in self.kinds.items():
            path = self.assets / name
            item = {"name": name, "kind": kind, "size": path.stat().st_size, "sha256": signing.sha256(path)}
            if kind == "sdk":
                item.update(stage=full.STAGE, **self.target)
            entries.append(item)
        write_json(self.assets / self.info["manifest"], {
            "commit": COMMIT, "host": self.target, "version": VERSION, "working_tree_dirty": False,
            "assets": entries, "web_release": self.web,
        })
        (self.assets / self.info["sums"]).write_text(full.release.format_sha256sums(
            [(entry["name"], entry["sha256"]) for entry in entries]), encoding="utf-8")

    def test_full_version_and_repository_tags_keep_distinct_identities(self):
        self.assertEqual(f"{VERSION}+full.linux.x64.2", self.info["tag"])
        self.assertEqual(f"{VERSION}+full.macos.arm64", full.identity("macos-arm64", "1", VERSION)["tag"])
        self.assertTrue(full.identity("windows-x64", "1", VERSION)["archive"].endswith("06-web.zip"))
        pre = VERSION + "-full.ci.12345.1"
        self.assertEqual(pre, full.identity("linux-x64", "1", pre)["tag"])
        arm = full.identity("linux-arm64", "1", VERSION)
        self.assertEqual(f"{VERSION}+full.linux.arm64", arm["tag"])
        self.assertEqual({"os": "linux", "arch": "aarch64"}, arm["target"])
        windows = full.identity("windows-arm64", "1", VERSION)
        self.assertEqual(f"{VERSION}+full.windows.arm64", windows["tag"])
        self.assertEqual({"os": "windows", "arch": "aarch64"}, windows["target"])
        self.assertTrue(windows["archive"].endswith("windows-aarch64-06-web.zip"))

    def test_windows_arm64_package_refuses_emulated_x64_images(self):
        path = self.root / "tool.dll"

        def pe(machine):
            return b"MZ" + bytes(58) + (64).to_bytes(4, "little") + b"PE\0\0" + machine.to_bytes(2, "little") + bytes(18)

        path.write_bytes(pe(0xAA64))
        self.assertEqual(1, full.windows_arm64_images(self.root))
        (self.root / "emulated-tool").write_bytes(pe(0x8664))
        with self.assertRaisesRegex(signing.SigningError, "expected ARM64 PE image: emulated-tool"):
            full.windows_arm64_images(self.root)

    def test_manifest_sums_and_exact_asset_set(self):
        files = full.byte_inventory(self.assets, self.info, COMMIT)
        self.assertEqual(set(self.kinds) | {self.info["manifest"], self.info["sums"]}, files.keys())
        (self.assets / self.info["archive"]).write_bytes(b"changed")
        with self.assertRaisesRegex(signing.SigningError, "file bytes differ"):
            full.byte_inventory(self.assets, self.info, COMMIT)
        (self.assets / "unreviewed.sig").touch()
        with self.assertRaisesRegex(signing.SigningError, "unexpected"):
            full.byte_inventory(self.assets, self.info, COMMIT)

    def test_wrong_commit_and_development_candidate_cannot_qualify_as_final(self):
        with self.assertRaisesRegex(signing.SigningError, "clean producer commit"):
            full.byte_inventory(self.assets, self.info, "b" * 40)
        self.web["development_candidate"] = True
        self.write_manifest()
        with self.assertRaisesRegex(signing.SigningError, "development candidate"):
            full.byte_inventory(self.assets, self.info, COMMIT)

    def test_source_recipe_tag_correspondence_and_clean_source_metadata(self):
        sdk = self.root / full.STAGE
        recipes = sdk / "stages/recipes"
        recipes.mkdir(parents=True)
        config = full.crt_source_offer.load_config(full.ROOT)
        offer = sdk / full.crt_source_offer.OFFER_RELATIVE
        offer.parent.mkdir(parents=True)
        url = full.crt_source_offer.release_url(config, self.info["tag"])
        offer.write_text(url, encoding="utf-8")
        components = full.crt_source_offer.components_from_root(full.ROOT, full.STAGE, True)
        bundle = self.assets / full.crt_source_offer.bundle_name(VERSION)
        write_tar_json(bundle, f"crt-{VERSION}/CORRESPONDING-SOURCE.json", {
            "commit": COMMIT, "version": VERSION, "release": url, "repository": config["repository_url"],
            "upstream_archives": [{"name": item["name"], "version": item["version"], **item["archive"]}
                                  for item in components],
        })
        sources = []
        for stage in full.SOURCE_STAGES:
            source = self.assets / f"crt-{VERSION}-linux-{stage}-source.tar.xz"
            target = {"os": "linux"}
            write_tar_json(source, "stage.json", {
                "stage": stage, "target": target, "source_commit": COMMIT, "working_tree_dirty": False,
            })
            sources.append(source)
            write_json(recipes / f"{stage}.json", {
                "output_stage": stage, "target": target,
                "source": {"archive": source.name, "source_commit": COMMIT, "sha256": signing.sha256(source),
                           "url": f"{config['repository_url']}/releases/download/{self.info['tag']}/{source.name}"},
            })
        manifest = {"target": self.target, "source_commit": COMMIT,
                    "built_from": {"source_sha256": signing.sha256(sources[-1])},
                    "web_runtime": {"development_candidate": False, "release_decision": self.web}}
        (sdk / "share/crt").mkdir(parents=True)
        write_json(sdk / "share/crt/web-source-correspondence.json", {
            "source_commit": next(item["commit"] for item in components if item["name"] == "WPE WebKit"),
            "stage_source_sha256": manifest["built_from"]["source_sha256"],
        })
        with patch.object(full.release, "check_sdk", return_value=(manifest, sources)), \
             patch.object(full.crt_source_offer, "components_from_sdk", return_value=components):
            full.verify_extracted(sdk, self.assets, self.info, COMMIT)
            write_tar_json(sources[-1], "stage.json", {
                "stage": "06-web", "target": {"os": "linux"}, "source_commit": COMMIT, "working_tree_dirty": True,
            })
            with self.assertRaisesRegex(signing.SigningError, "clean producer commit"):
                full.verify_extracted(sdk, self.assets, self.info, COMMIT)
            recipe = recipes / "06-web.json"
            document = full.read_json(recipe)
            document["source"]["url"] = document["source"]["url"].replace("+full.linux.x64.2", "+linux.x64")
            write_json(recipe, document)
            with self.assertRaisesRegex(signing.SigningError, "inconsistent source recipe"):
                full.verify_extracted(sdk, self.assets, self.info, COMMIT)

    def test_receipt_is_written_only_after_native_replay(self):
        archive = self.assets / self.info["archive"]
        write_tar_json(archive, "06-web/manifest.json", {"stage": "06-web"})
        self.write_manifest()
        args = SimpleNamespace(host="linux-x64", serial="2", version=VERSION, commit=COMMIT,
                               assets=self.assets, work=self.root / "extract",
                               receipt=self.root / full.RECEIPT, run_id="42", attempt=3)
        with patch.object(full, "verify_extracted") as verify, patch.object(full, "native_smoke") as native:
            native.side_effect = signing.SigningError("failed native test")
            with self.assertRaisesRegex(signing.SigningError, "failed native test"):
                full.build_receipt(args)
            self.assertFalse(args.receipt.exists())
            args.work = self.root / "retry"
            native.side_effect = None
            full.build_receipt(args)
            verify.assert_called_with(args.work / "06-web", self.assets, self.info, COMMIT)
            native.assert_called_with(args.work / "06-web", args.work / "smoke", self.target)
        receipt = full.read_json(args.receipt)
        self.assertEqual(full.NATIVE_CHECKS, receipt["native_checks"])
        self.assertEqual(full.byte_inventory(self.assets, self.info, COMMIT), receipt["assets"])

    def test_write_gate_uses_the_same_receipt_and_asset_ids(self):
        verified = self.root / "verified"
        verified.mkdir()
        receipt_path = verified / full.RECEIPT
        receipt = {"format": 1, "profile": "full", "stage": full.STAGE, "identity": self.info, "commit": COMMIT,
                   "run_id": 42, "attempt": 3, "native_checks": full.NATIVE_CHECKS, "content_sha256": "e" * 64,
                   "assets": full.byte_inventory(self.assets, self.info, COMMIT)}
        write_json(receipt_path, receipt)
        args = SimpleNamespace(repo=REPO, ci_run="42", commit=COMMIT, attempt=3, assets_id=13, verified_id=17,
                               assets=self.assets, verified=verified, work=self.root / "draft",
                               receipt=self.root / "stage.json", dry_run=True)
        template = "\n".join(full.sdk_publish.NOTES_TOKENS)
        inputs = self.info, COMMIT, 3, {"assets": 13, "verified": 17}, template
        with patch.object(full, "publication_inputs", return_value=inputs), \
             patch.object(full.sdk_publish, "gh", return_value=SimpleNamespace(returncode=1)), \
             patch.object(signing, "stage") as stage:
            full.stage_draft(args)
            stage.assert_called_once()
            self.assertEqual(self.info["tag"], stage.call_args.args[1])
            self.assertEqual(set(receipt["assets"]), {path.name for path in stage.call_args.args[5]})
            self.assertFalse(stage.call_args.kwargs["prerelease"])
            stage.reset_mock()
            args.assets_id = 99
            with self.assertRaisesRegex(signing.SigningError, "selection has changed"):
                full.stage_draft(args)
            args.assets_id = 13
            receipt["assets"][self.info["manifest"]]["sha256"] = "0" * 64
            write_json(receipt_path, receipt)
            with self.assertRaisesRegex(signing.SigningError, "qualified CI receipt"):
                full.stage_draft(args)
            receipt["identity"] = full.identity("linux-x64", "2", VERSION + "-full.ci.42.3")
            write_json(receipt_path, receipt)
            with self.assertRaisesRegex(signing.SigningError, "final Full SDK"):
                full.stage_draft(args)
            stage.assert_not_called()


class CliInstallBinding(unittest.TestCase):
    def setUp(self):
        scratch = tempfile.TemporaryDirectory()
        self.addCleanup(scratch.cleanup)
        self.root = Path(scratch.name)
        self.assets = self.root / "assets"
        self.assets.mkdir()
        self.info = full.identity("linux-x64", "2", VERSION, cli_installable=True)
        self.target = self.info["target"]
        self.sdk = self.root / full.STAGE
        self.profile = self.sdk / install.crt_full_profile.SIDECAR
        self.profile.parent.mkdir(parents=True)
        self.provenance = {"producer_working_tree_dirty": False, "base_source_commit": COMMIT,
                           "compile_provenance": {"source_commit": COMMIT, "working_tree_dirty": False}}
        write_json(self.profile, {"profile": "full", "producer_source_commit": COMMIT, **self.provenance})
        write_json(self.sdk / "manifest.json", {"target": self.target, "stage": full.STAGE, "source_commit": COMMIT})
        (self.sdk / "VERSION").write_text(VERSION)
        self.archive = full.release.archive_directory(self.sdk, full.STAGE, VERSION, "linux", "x86_64", self.assets)
        self.contract = self.assets / self.info["contract"]
        for module, name, value in ((install.crt_full_profile, "check", []),
                                    (install.crt_full_toolchain, "library_paths", {}),
                                    (install.crt_full_toolchain, "full_policy", {"profile": "full"})):
            call = patch.object(module, name, return_value=value)
            call.start()
            self.addCleanup(call.stop)

    def make_contract(self, sdk, archive, metadata):
        modes = {name: {key: ["@SDK@"] for key in fields} for name, fields in install.MODES.items()}
        write_json(self.contract, {"schema": "crt.experimental.native-toolchain", "format": 1,
                                  "target": self.target, "producer_source_commit": COMMIT,
                                  "sdk_content_sha256": metadata["content_sha256"], "provenance": self.provenance,
                                  "sdk_inventory": install.metadata.inventory(sdk), "libraries": {},
                                  "full": {"profile": "full"}, "modes": modes, "commands": modes["executable-static"]})
        return self.contract

    def collect(self):
        manifest = {"version": VERSION, "host": self.target, "commit": COMMIT, "working_tree_dirty": False,
                    "web_release": {"development_candidate": False}, "assets": []}
        for name, kind in full.expected_assets(self.info).items():
            if kind == install.CONTRACT_KIND:
                continue
            path = self.assets / name
            entry = {"name": name, "kind": kind}
            if kind == "sdk":
                entry.update(stage=full.STAGE, **self.target)
            else:
                path.write_bytes(name.encode())
            manifest["assets"].append(dict(entry, sha256=signing.sha256(path), size=path.stat().st_size))
        with patch.object(collector, "run") as verify_distribution, \
             patch.object(collector, "toolchain_contract", side_effect=self.make_contract) as export:
            collector.attach_full_install(self.assets, manifest)
            self.assertEqual(["--profile", "full"], verify_distribution.call_args.args[0][-2:])
            self.assertNotEqual(self.sdk, export.call_args.args[0])
        return manifest

    def verify(self, manifest):
        return install.verify_tree(self.sdk, manifest, self.archive.name, self.contract)

    def test_producer_and_fresh_runner_verify_the_bound_archive(self):
        manifest = self.collect()
        archive = install.asset_table(manifest)[self.archive.name]
        self.assertEqual("06-web", archive["install"]["root"])
        self.assertEqual(install.profile_pin(self.sdk), archive["install"]["profile_sidecar"])
        self.assertEqual(self.info["contract"], archive["contract"])
        args = SimpleNamespace(host="linux-x64", serial="2", version=VERSION, commit=COMMIT, cli_installable=True,
                               assets=self.assets, work=self.root / "fresh", receipt=self.root / full.RECEIPT,
                               run_id="42", attempt=3)
        with patch.object(full, "verify_extracted"), patch.object(full, "native_smoke") as smoke:
            full.build_receipt(args)
            smoke.assert_called_once()
        receipt = full.read_json(args.receipt)
        self.assertEqual(self.verify(manifest), receipt["install_binding"])
        verified = self.root / "verified"
        verified.mkdir()
        write_json(verified / full.RECEIPT, receipt)
        full.read_receipt(verified, self.info, COMMIT, "42", 3)
        del receipt["install_binding"]
        write_json(verified / full.RECEIPT, receipt)
        with self.assertRaisesRegex(signing.SigningError, "qualified Full SDK install binding"):
            full.read_receipt(verified, self.info, COMMIT, "42", 3)
        with self.assertRaisesRegex(signing.SigningError, "unexpected Full SDK release file set"):
            full.byte_inventory(self.assets, full.identity("linux-x64", "2", VERSION), COMMIT)
        self.contract.unlink()
        args.work, args.receipt = self.root / "bad", self.root / "bad-receipt"
        with self.assertRaisesRegex(signing.SigningError, "unexpected Full SDK release file set"):
            full.build_receipt(args)
        self.assertFalse(args.receipt.exists())

    def test_missing_or_mismatched_metadata_is_rejected(self):
        manifest = self.collect()
        for field in ("install", "contract"):
            changed = copy.deepcopy(manifest)
            del install.asset_table(changed)[self.archive.name][field]
            with self.subTest(field=field), self.assertRaises(ValueError):
                self.verify(changed)
        for key, value in (("profile", "dev"), ("root", "dev"), ("entries", -1), ("content_sha256", "d" * 64)):
            changed = copy.deepcopy(manifest)
            install.asset_table(changed)[self.archive.name]["install"][key] = value
            with self.subTest(key=key), self.assertRaises(ValueError):
                self.verify(changed)
        self.profile.write_text("{}")
        with self.assertRaisesRegex(ValueError, "Full profile differs from its pin"):
            self.verify(manifest)

    def test_toolchain_pin_and_payload_must_both_match(self):
        manifest = self.collect()
        document = full.read_json(self.contract)
        mutations = {"sdk_content_sha256": "1" * 64, "sdk_inventory": [], "full": {}, "modes": {},
                     "external_os_sdk": "/host/SDK"}
        for key, value in mutations.items():
            write_json(self.contract, {**document, key: value})
            with self.subTest(key=key), self.assertRaisesRegex(ValueError, "differs from its manifest pin"):
                self.verify(manifest)
            changed = copy.deepcopy(manifest)
            entry = install.asset_table(changed)[self.contract.name]
            entry.update(sha256=signing.sha256(self.contract), size=self.contract.stat().st_size)
            with self.subTest(key=key, repinned=True), self.assertRaises(ValueError):
                self.verify(changed)

    def test_protected_staging_requires_the_same_binding_as_the_native_receipt(self):
        manifest = self.collect()
        binding = self.verify(manifest)
        verified = self.root / "verified"
        verified.mkdir()
        receipt = {"format": 1, "profile": "full", "stage": full.STAGE, "identity": self.info, "commit": COMMIT,
                   "run_id": 42, "attempt": 3, "native_checks": full.NATIVE_CHECKS,
                   "content_sha256": binding["content_sha256"], "install_binding": binding,
                   "assets": full.byte_inventory(self.assets, self.info, COMMIT)}
        args = SimpleNamespace(repo=REPO, ci_run="42", commit=COMMIT, attempt=3, assets_id=13, verified_id=17,
                               assets=self.assets, verified=verified, work=self.root / "draft",
                               receipt=self.root / "stage.json", dry_run=True)
        inputs = self.info, COMMIT, 3, {"assets": 13, "verified": 17}, "\n".join(full.sdk_publish.NOTES_TOKENS)
        with patch.object(full, "publication_inputs", return_value=inputs), \
             patch.object(full.sdk_publish, "gh", return_value=SimpleNamespace(returncode=1)), \
             patch.object(signing, "stage") as stage:
            write_json(verified / full.RECEIPT, receipt)
            full.stage_draft(args)
            self.assertIn(self.contract, stage.call_args.args[5])
            stage.reset_mock()
            binding["profile_sha256"] = "0" * 64
            write_json(verified / full.RECEIPT, receipt)
            with self.assertRaisesRegex(signing.SigningError, "install binding differs"):
                full.stage_draft(args)
            stage.assert_not_called()

    def test_original_full_release_serial_is_reserved(self):
        with self.assertRaisesRegex(signing.SigningError, "new serial"):
            full.identity("linux-x64", "1", "v0.6.0", cli_installable=True)
        self.assertNotIn("contract", full.identity("linux-x64", "1", "v0.6.0"))


class CrossRunTrust(unittest.TestCase):
    def setUp(self):
        self.run = {"id": 42, "head_sha": COMMIT, "head_repository": {"full_name": REPO},
                    "head_branch": "main", "path": ".github/workflows/sdk-full-ci.yml@refs/heads/main",
                    "event": "workflow_dispatch", "status": "completed", "conclusion": "success", "run_attempt": 3}
        names = [f"full-sdk-{kind}-{host}-3" for host in full.HOSTS for kind in ("assets", "verified")]
        self.items = [{"name": name, "id": i, "expired": False} for i, name in enumerate(names, 11)]

    def select(self):
        with patch.object(signing, "api", side_effect=(self.run, [{"artifacts": self.items}])):
            return full.artifact_ids(REPO, "42")

    def test_select_all_targets_from_the_latest_attempt(self):
        commit, attempt, ids = self.select()
        self.assertEqual((COMMIT, 3, 2 * len(full.HOSTS)), (commit, attempt, len(ids)))
        self.items[-1]["name"] = self.items[-1]["name"][:-1] + "2"
        with self.assertRaisesRegex(signing.SigningError, "latest attempt"):
            self.select()

    def test_wrong_workflow_fork_branch_and_failure_are_not_trusted(self):
        original = copy.deepcopy(self.run)
        for changed in ({"path": ".github/workflows/sdk-integration.yml"},
                        {"head_repository": {"full_name": "fork/crt"}},
                        {"head_branch": "topic"}, {"conclusion": "failure"}):
            with self.subTest(changed=changed):
                self.run = {**original, **changed}
                with self.assertRaisesRegex(signing.SigningError, "successful Full SDK CI"):
                    self.select()

    def test_expired_and_duplicate_artifacts_fail(self):
        self.items[-1]["expired"] = True
        with self.assertRaisesRegex(signing.SigningError, "expired artifact"):
            self.select()
        self.items[-1]["expired"] = False
        self.items.append(self.items[-1].copy())
        with self.assertRaisesRegex(signing.SigningError, "duplicate"):
            self.select()


class PublicDownloads(unittest.TestCase):
    def test_anonymous_public_full_downloads_are_checked_by_size_and_sha(self):
        payload = b"signed payload"
        files = {"payload.zip": {"size": len(payload), "sha256": hashlib.sha256(payload).hexdigest()}}
        tag = full.identity("windows-x64", "1", VERSION)["tag"]

        def response(data):
            stream = io.BytesIO(data)
            stream.geturl = lambda: "https://release-assets.githubusercontent.com/asset"
            return stream

        with patch.object(signing, "urlopen", return_value=response(payload)) as fetch:
            signing.verify_public_downloads(REPO, tag, files)
            self.assertIn("v0.6.0%2Bfull.windows.x64/payload.zip", fetch.call_args.args[0])
        with patch.object(signing, "urlopen", return_value=response(b"x" * len(payload))):
            with self.assertRaisesRegex(signing.SigningError, "public download differs"):
                signing.verify_public_downloads(REPO, tag, files)


if __name__ == "__main__":
    unittest.main()
