#!/usr/bin/env python3
"""Run programs built with a published Dev SDK against a candidate libc.so (Linux).

An export the candidate libc.so drops is not noticed by anything rebuilt with the candidate SDK. This builds the
shared-runtime C provider programs and the shared C++ consumer with a disposable copy of the baseline SDK, replaces
only lib/libc.so with the candidate's and runs them with immediate binding. The baseline directory is the one
tools/dev_sdk_abi_gate.py extracted after checking the publisher signature.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import platform
import shutil
import subprocess
import sys

TOOLS = Path(__file__).resolve().parent
# The C provider cases that load libc.so; the static one has nothing to replace.
C_PROGRAMS = ("shared-sdk-static", "shared-sdk-shared", "shared-project-dso", "shared-explicit-provider")


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def check_c_program(code, output, libc):
    """A run passes only if it succeeded and the libc.so it mapped is the replaced file."""
    mapped = {line.split(maxsplit=5)[5] for line in output.splitlines()
              if line[:1] in "0123456789abcdef" and line.endswith("/libc.so")}
    if code or "sdk_c_provider: ok" not in output:
        raise ValueError("exit %d without the success marker: %s" % (code, output[-2000:]))
    if mapped != {str(libc)}:
        raise ValueError("expected only the replaced libc.so to be mapped, found %s" % sorted(mapped))


def run(argv, **kwargs):
    print("+", " ".join(str(item) for item in argv), flush=True)
    subprocess.run([str(item) for item in argv], check=True, timeout=900, **kwargs)


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    for name in ("baseline", "candidate", "output"):
        parser.add_argument("--" + name, required=True, type=Path)
    args = parser.parse_args(argv)
    if platform.system() != "Linux":
        parser.error("native Linux only")
    candidate, work = args.candidate.resolve() / "lib/libc.so", args.output.resolve()
    work.mkdir(parents=True)  # never reuse evidence
    wanted = sha256(candidate)

    c_sdk, cxx_sdk = work / "baseline-c", work / "baseline-cxx"
    for copy in (c_sdk, cxx_sdk):
        shutil.copytree(args.baseline.resolve(), copy, symlinks=True)
    if sha256(c_sdk / "lib/libc.so") == wanted:
        parser.error("the candidate libc.so is the baseline's own file; nothing would be tested")

    contract = work / "baseline-toolchain.json"
    run([sys.executable, TOOLS / "export_cli_toolchain.py", "--portable", "--sdk-root", c_sdk, "--output", contract])
    run([sys.executable, TOOLS / "test_c_shared_provider.py", "--sdk-root", c_sdk, "--contract", contract,
         "--contract-sha256", sha256(contract), "--output", work / "c"])
    shutil.copyfile(candidate, c_sdk / "lib/libc.so")
    for name in C_PROGRAMS:
        done = subprocess.run([str(work / "c" / name)], env={"PATH": "/nonexistent", "LD_BIND_NOW": "1"},
                              capture_output=True, text=True, timeout=120)
        check_c_program(done.returncode, done.stdout + done.stderr, (c_sdk / "lib/libc.so").resolve())
        print("old C program with the candidate libc.so: %s ok" % name, flush=True)

    run([sys.executable, TOOLS / "test_dev_sdk_consumer.py", "--sdk-root", cxx_sdk, "--output", work / "cxx",
         "--run-with-libc", candidate], env=dict(os.environ, LD_BIND_NOW="1"))
    if sha256(cxx_sdk / "lib/libc.so") != wanted:
        raise ValueError("the C++ consumer did not run with the candidate libc.so")
    (work / "result.json").write_text(json.dumps(
        {"passed": True, "candidate_libc_sha256": wanted, "c_programs": list(C_PROGRAMS), "cxx": "shared"},
        indent=2) + "\n", encoding="utf-8")
    print("Programs built with the baseline SDK run with the candidate libc.so")
    return 0


if __name__ == "__main__":
    sys.exit(main())
