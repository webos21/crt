#!/usr/bin/env python3
"""Start the programs of an extracted Development SDK with only what the SDK and the host OS provide.

The distribution check reads how bin/curl is linked; this proves the loader also finds what it links. Library search
variables are dropped, Windows searches only System32 besides the program's own directory, and the program runs from
an empty directory. A Linux loader still falls back to the host's libcurl, so the reported libcurl must be the
SDK's: the program's own version with mbedTLS.
"""

import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile


def environment(windows):
    env = {name: value for name, value in os.environ.items()
           if not name.upper().startswith(("LD_", "DYLD_", "CRT_")) and name.upper() != "PATH"}
    env["PATH"] = os.path.join(os.environ["SystemRoot"], "System32") if windows else "/usr/bin:/bin"
    return env


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--sdk-root", required=True, type=Path, help="extracted Development SDK")
    args = parser.parse_args(argv)
    windows = os.name == "nt"
    curl = args.sdk_root.resolve() / "bin" / ("curl.exe" if windows else "curl")
    with tempfile.TemporaryDirectory() as empty:
        result = subprocess.run([curl, "--version"], cwd=empty, env=environment(windows), capture_output=True,
                                text=True, errors="replace", timeout=60)
    print(result.stdout + result.stderr, end="")
    if result.returncode != 0:
        raise SystemExit("%s --version failed with exit status %d" % (curl.name, result.returncode))
    if not re.match(r"curl (\S+) .*\blibcurl/\1 mbedTLS/", result.stdout):
        raise SystemExit("%s did not load the SDK's own libcurl" % curl.name)
    print("OK: %s starts from the extracted SDK" % curl.name)


if __name__ == "__main__":
    main()
