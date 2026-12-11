#!/usr/bin/env python3
"""CI driver: assemble, pack, verify and replay the independent host-tools bundle on the native host.

Runs on native Linux (x86_64, aarch64), macOS/arm64 and Windows (x64, arm64). Downloads the pinned public Dev SDK
(`.github/ci/host-tools-sdk-pins.json`) with `gh`, verifies the manifest and archive with the pinned publisher key and digests,
extracts the SDK with a safe extractor (tar.xz or zip, whichever the release manifest declares), and runs
create_host_tools.py (--promotion preview), create_host_tools_release.py pack/verify and the host's replay driver. Nothing is
published: the outputs are workflow artifacts for a maintainer to review before a deliberate release.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import platform
import re
import subprocess
import sys
import tarfile
import zipfile

import release_signing

HERE = Path(__file__).resolve().parent
PINS = HERE.parent / '.github/ci/host-tools-sdk-pins.json'
PUBLISHER_KEY = HERE.parent / 'docs/security/crt-release-publisher.pub'
HOSTS = ('linux-x86_64', 'linux-aarch64', 'macos-aarch64', 'windows-x86_64', 'windows-aarch64')
RELEASE_VERSION = 'v0.6.0'
REPLAYS = {'linux': 'replay_host_tools_linux.py', 'macos': 'replay_host_tools_macos.py', 'windows': 'replay_host_tools_windows.py'}


def host_key():
    os_name = {'Linux': 'linux', 'Darwin': 'macos', 'Windows': 'windows'}.get(platform.system())
    arch = {'x86_64': 'x86_64', 'amd64': 'x86_64', 'aarch64': 'aarch64', 'arm64': 'aarch64'}.get(platform.machine().lower())
    key = '{}-{}'.format(os_name, arch)
    if key not in HOSTS:
        raise SystemExit('this driver runs on native ' + ', '.join(HOSTS) + ' only, not ' + key)
    return key


def version_for(key, date, revision):
    if key not in HOSTS:
        raise ValueError('unsupported host-tools host: ' + str(key))
    if not re.fullmatch(r'[0-9]{8}', date) or not re.fullmatch(r'[1-9][0-9]*', revision):
        raise ValueError('invalid host-tools date or revision')
    return f'{RELEASE_VERSION}-hosttools.{date}.{key}.{revision}'


def sha256(path):
    h = hashlib.sha256()
    with Path(path).open('rb') as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def pin_for(key, pins_path=PINS):
    pins = json.loads(Path(pins_path).read_text(encoding='utf-8'))
    entry = pins['hosts'].get(key)
    if not entry or not re.fullmatch(r'[0-9a-f]{64}', entry.get('release_manifest_sha256', '')):
        raise ValueError('no pinned Dev SDK for ' + key)
    return entry


def safe_member(name):
    """A relative archive member name that stays inside the extraction root on every host."""
    posix = PurePosixPath(name.replace('\\', '/'))
    if not name or posix.is_absolute() or '..' in posix.parts or re.match(r'^[A-Za-z]:', name) or name.startswith(('/', '\\')):
        raise ValueError('unsafe archive member: ' + name)
    return posix


def extract_sdk(archive, archive_format, destination):
    """Extract the pinned SDK archive; refuses members that escape the root. Windows SDKs are zips, the others tar.xz."""
    destination = Path(destination)
    if archive_format == 'tar.xz':
        with tarfile.open(archive, 'r:xz') as tar:
            for member in tar.getmembers():
                safe_member(member.name)
            tar.extractall(destination, filter='data')
    elif archive_format == 'zip':
        with zipfile.ZipFile(archive) as bundle:
            for info in bundle.infolist():
                safe_member(info.filename)
                if (info.external_attr >> 16) & 0o170000 == 0o120000:
                    raise ValueError('SDK zip contains a symlink member: ' + info.filename)
            bundle.extractall(destination)
    else:
        raise ValueError('unsupported SDK archive format: ' + str(archive_format))


def run(argv, **kwargs):
    print('+', ' '.join(map(str, argv)), flush=True)
    subprocess.run(argv, check=True, **kwargs)


def download_signed_asset(entry, download, name):
    if not release_signing.ASSET.fullmatch(name):
        raise ValueError('invalid SDK asset name: ' + name)
    run(['gh', 'release', 'download', entry['sdk_tag'], '-R', entry['repository'], '-D', str(download),
         '-p', name, '-p', name + '.sig'])
    release_signing.verify_signatures(download, [name], PUBLISHER_KEY)
    return download / name


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--date', required=True, help='yyyymmdd of the release version')
    parser.add_argument('--revision', required=True, help='revision number of the release version')
    parser.add_argument('--work', type=Path, required=True, help='new work directory')
    parser.add_argument('--allow-dirty', action='store_true', help='rehearsal only')
    args = parser.parse_args()
    key = host_key()
    os_name, arch = key.split('-', 1)
    entry = pin_for(key)
    version = version_for(key, args.date, args.revision)
    work = args.work.resolve(); work.mkdir(parents=True)
    download = work / 'sdk-download'; download.mkdir()
    manifest_path = download_signed_asset(entry, download, entry['release_manifest'])
    if sha256(manifest_path) != entry['release_manifest_sha256']:
        raise SystemExit('the SDK release manifest differs from its pin')
    release = json.loads(manifest_path.read_text(encoding='utf-8'))
    package = [a for a in release['assets'] if 'install' in a]
    if (release.get('profile') != 'dev' or len(package) != 1
            or package[0]['install'].get('version') != RELEASE_VERSION
            or package[0]['install'].get('target') != {'os': os_name, 'arch': arch}):
        raise SystemExit(f'the pinned release does not describe exactly one native {RELEASE_VERSION} Dev SDK archive')
    archive = download_signed_asset(entry, download, package[0]['name'])
    if archive.stat().st_size != package[0]['size'] or sha256(archive) != package[0]['sha256']:
        raise SystemExit('the SDK archive differs from its release manifest')
    extracted = work / 'sdk'; extracted.mkdir()
    extract_sdk(archive, package[0]['install']['archive_format'], extracted)
    sdk = extracted / package[0]['install']['root']
    bundle, release_out, unpacked, replay = work / 'bundle', work / 'release', work / 'verified', work / 'replay'
    tools = [sys.executable, '-E', '-s']
    assemble = [*tools, str(HERE / 'create_host_tools.py'), '--sdk-root', str(sdk), '--output', str(bundle), '--version', version, '--promotion', 'preview']
    run(assemble)
    pack = [*tools, str(HERE / 'create_host_tools_release.py'), 'pack', '--bundle', str(bundle), '--sdk-release-manifest', str(manifest_path),
            '--output', str(release_out), '--tag', version]
    if args.allow_dirty:
        pack.append('--allow-dirty')
    run(pack)
    record = release_out / 'host-tools-release-record-{}.json'.format(key)
    run([*tools, str(HERE / 'create_host_tools_release.py'), 'verify', '--archive', str(release_out / 'crt-{}.tar.xz'.format(version)),
         '--record', str(record), '--extract-to', str(unpacked)])
    replay_args = [*tools, str(HERE / REPLAYS[os_name]), '--bundle', str(unpacked / 'crt-host-tools-{}'.format(key)),
                   '--output', str(replay)]
    if os_name == 'windows':
        replay_args.append('--check-sigterm')
    run(replay_args)
    print(json.dumps(json.loads(record.read_text(encoding='utf-8'))['consumer_pin'], indent=2))


if __name__ == '__main__':
    main()
