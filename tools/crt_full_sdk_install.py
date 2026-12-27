"""Bind a CLI-installable Full SDK's archive, profile and portable toolchain."""

import json
from pathlib import Path

import ci_sdk_release as verify
import crt_dev_profile
import crt_full_profile
import crt_full_toolchain
import crt_sdk_install_metadata as metadata

STAGE = "06-web"
CONTRACT_KIND = "toolchain"
MAX_ENTRIES = 100000
MAX_BYTES = 8 << 30
MAX_FILE_BYTES = 2 << 30
MAX_CONTRACT_BYTES = 8 << 20
COMPILE = {"compile_c", "compile_cxx"}
LINK = {"link_c", "link_cxx"}
MODES = {"executable-static": COMPILE | LINK, "executable-shared": COMPILE | LINK,
         "static-library": COMPILE | {"archive"}, "shared-library": COMPILE | LINK}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def read(path):
    document = json.loads(path.read_text(encoding="utf-8"))
    require(isinstance(document, dict), f"{path.name}: expected a JSON object")
    return document


def archive_format(archive_name):
    if archive_name.endswith(".zip"):
        return "zip"
    require(archive_name.endswith(".tar.xz"), "unsupported Full SDK archive format")
    return "tar.xz"


def contract_name(archive_name):
    suffix = "." + archive_format(archive_name)
    return archive_name[:-len(suffix)] + "-toolchain.json"


def profile_pin(sdk):
    return {"path": crt_full_profile.SIDECAR, "sha256": verify.sha256_file(sdk / crt_full_profile.SIDECAR)}


def asset_table(manifest):
    assets = manifest.get("assets")
    require(isinstance(assets, list), "Full SDK release manifest has no asset table")
    entries = {}
    for asset in assets:
        name = asset.get("name") if isinstance(asset, dict) else None
        require(isinstance(name, str) and name not in ("", ".", "..") and name == Path(name).name
                and "\\" not in name and ":" not in name and name not in entries,
                "invalid or duplicate Full SDK release asset name")
        entries[name] = asset
    return entries


def describe(manifest, archive_name):
    """Validate the declared identity and bounds before looking at the archive."""
    entries = asset_table(manifest)
    target, version, commit = (manifest.get(key) for key in ("target", "version", "source_commit"))
    require(manifest.get("profile") == "full" and isinstance(target, dict)
            and (target.get("os"), target.get("arch")) in verify.SUPPORTED
            and target.keys() == {"os", "arch"} and target == manifest.get("host") and verify.VERSION_RE.fullmatch(str(version))
            and verify.COMMIT_RE.fullmatch(str(commit)) and commit == manifest.get("commit")
            and manifest.get("working_tree_dirty") is False, "invalid CLI-installable Full SDK release identity")
    expected_archive = f"crt-{version}-{target['os']}-{target['arch']}-{STAGE}."
    expected_archive += "zip" if target["os"] == "windows" else "tar.xz"
    require(archive_name == expected_archive, "Full SDK archive does not match the release identity")
    archive = entries.get(archive_name, {})
    install = archive.get("install")
    require(archive.get("kind") == "sdk" and archive.get("stage") == STAGE
            and all(archive.get(key) == value for key, value in target.items())
            and isinstance(install, dict), "Full SDK archive has no install metadata or has the wrong stage/target")
    fixed = {"format": 1, "archive_format": archive_format(archive_name), "root": STAGE, "version": version,
             "stage": STAGE, "profile": "full", "target": target}
    require(all(install.get(key) == value for key, value in fixed.items()), "Full SDK install identity mismatch")
    profile = install.get("profile_sidecar")
    require(isinstance(profile, dict) and profile.get("path") == crt_full_profile.SIDECAR
            and verify.HEX64.fullmatch(str(profile.get("sha256")))
            and verify.HEX64.fullmatch(str(install.get("content_sha256"))),
            "Full SDK install metadata is missing the profile or content pin")
    limits = {"entries": MAX_ENTRIES, "files": MAX_ENTRIES, "directories": MAX_ENTRIES, "symlinks": MAX_ENTRIES,
              "max_depth": 256, "max_path_bytes": 32768, "uncompressed_bytes": MAX_BYTES,
              "max_file_bytes": MAX_FILE_BYTES}
    require(all(type(install.get(key)) is int and 0 <= install[key] <= limit for key, limit in limits.items())
            and install["entries"] == install["files"] + install["directories"] + install["symlinks"]
            and install["directories"] >= 1 and install["files"] >= 1
            and install["max_file_bytes"] <= install["uncompressed_bytes"],
            "invalid Full SDK install extraction bounds")
    name = contract_name(archive_name)
    entry = entries.get(name, {})
    require(archive.get("contract") == name and entry.get("kind") == CONTRACT_KIND,
            "Full SDK has no bound portable toolchain asset")
    for asset in (archive, entry):
        require(type(asset.get("size")) is int and asset["size"] > 0
                and verify.HEX64.fullmatch(str(asset.get("sha256"))), f"{asset['name']}: invalid release asset pin")
    require(entry["size"] <= MAX_CONTRACT_BYTES, "Full SDK toolchain asset exceeds the contract size limit")
    return install, entry


def verify_commands(policy, target):
    modes = policy.get("modes")
    require(isinstance(modes, dict) and modes.keys() == MODES.keys()
            and all(isinstance(modes[name], dict) and modes[name].keys() == operations
                    and all(isinstance(vector, list) and vector and all(isinstance(arg, str) for arg in vector)
                            for vector in modes[name].values()) for name, operations in MODES.items())
            and policy.get("commands") == modes["executable-static"], "incomplete Full toolchain command vectors")
    os_sdk = {"macos": "macos-xcode-sdk", "windows": "windows-um-import-libraries"}.get(target["os"])
    require(policy.get("os_sdk") == ({"kind": os_sdk} if os_sdk else None),
            "Full toolchain OS SDK discovery does not match the target")


def check_asset(path, entry):
    require(path.name == entry["name"] and not path.is_symlink() and path.is_file()
            and path.stat().st_size == entry["size"] and verify.sha256_file(path) == entry["sha256"],
            f"{entry['name']}: release asset differs from its manifest pin")


def verify_tree(sdk, manifest, archive_name, contract, observed=None):
    """Verify against actual extracted bytes, not the producer's install metadata."""
    sdk = sdk.resolve()
    install, entry = describe(manifest, archive_name)
    check_asset(contract, entry)
    archive_manifest = read(sdk / "manifest.json")
    require(not (sdk / crt_dev_profile.SIDECAR).exists() and sdk.name == STAGE
            and archive_manifest.get("stage") == STAGE and archive_manifest.get("target") == install["target"]
            and archive_manifest.get("source_commit") == manifest["source_commit"]
            and (sdk / "VERSION").read_text(encoding="utf-8").strip() == install["version"],
            "extracted SDK has the wrong Full root, stage, target, version or producer")
    require((sdk / crt_full_profile.SIDECAR).is_file() and not (sdk / crt_full_profile.SIDECAR).is_symlink()
            and install["profile_sidecar"] == profile_pin(sdk), "extracted Full profile differs from its pin")
    profile = read(sdk / crt_full_profile.SIDECAR)
    provenance = {"producer_working_tree_dirty": False, "base_source_commit": manifest["source_commit"],
                  "compile_provenance": {"source_commit": manifest["source_commit"], "working_tree_dirty": False}}
    require(all(profile.get(key) == value for key, value in provenance.items()), "Full profile producer is not clean")
    problems = crt_full_profile.check(sdk, archive_manifest)
    require(not problems, "; ".join(problems))
    observed = verify.inventory(sdk) if observed is None else observed
    require(all(install.get(key) == value for key, value in observed.items()),
            "Full install metadata differs from the extracted archive")
    problems = verify.Problems()
    verify.check_contract(contract, observed["content_sha256"], manifest["source_commit"],
                          [str(sdk), sdk.as_posix()], problems)
    require(not problems, "; ".join(problems))
    policy = read(contract)
    sdk_inventory = policy.get("sdk_inventory")
    require(policy.get("target") == install["target"] and policy.get("provenance") == provenance
            and isinstance(sdk_inventory, list)
            and metadata.content_sha256(sdk_inventory) == observed["content_sha256"],
            "Full toolchain target, inventory or provenance mismatch")
    verify_commands(policy, install["target"])
    libs = crt_full_toolchain.library_paths(sdk, install["target"]["os"])
    require(isinstance(policy.get("libraries"), dict)
            and all(policy["libraries"].get(name) == choice for name, choice in libs.items())
            and policy.get("full") == crt_full_toolchain.full_policy(sdk, archive_manifest, profile, libs),
            "Full toolchain component, profile or runtime policy mismatch")
    return {"content_sha256": observed["content_sha256"], "profile_sha256": install["profile_sidecar"]["sha256"],
            "toolchain_sha256": entry["sha256"]}
