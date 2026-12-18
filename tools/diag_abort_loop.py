#!/usr/bin/env python3
"""Diagnostic branch only: repeat the network probe to catch its silent SIGABRT at startup.

usage: diag_abort_loop.py PROBE OUTDIR PLAIN_SECONDS CDB_SECONDS  (the caller's environment runs the probe)
The first pass runs the probe directly (with the 15 s stall observer), the second under cdb with a
breakpoint that prints every stack when a process is about to end with the CRT's SIGABRT status.
"""
import http.server
import os
from pathlib import Path
import ssl
import subprocess
import sys
import tempfile
import threading
import time

import test_crtweb_network as net

ABORT_STATUS = 0x4B110006


def cdb_path():
    arch = "arm64" if os.environ.get("PROCESSOR_ARCHITECTURE") == "ARM64" else "x64"
    path = Path(os.environ["ProgramFiles(x86)"]) / "Windows Kits/10/Debuggers" / arch / "cdb.exe"
    return path if path.exists() else None


def write_cdb_scripts(directory, status):
    """Every process (the CRT may start itself again, and WebKit starts children) gets the breakpoint."""
    arm = os.environ.get("PROCESSOR_ARCHITECTURE") == "ARM64"
    register = "@x1" if arm else "@rdx"
    caller = "@lr" if arm else "poi(@rsp)"
    scripts = {name: (directory / (name + ".txt")) for name in ("onexit", "onabort", "setbp", "main")}
    # These DLLs carry DWARF unwind tables, so k stops at the first CRT frame: keep the raw stack
    # words (dps) and every module base (lm) to find the callers afterwards.
    scripts["onexit"].write_text(
        f".if (({register} & 0xffffffff) == {status:#x}) {{ .echo CRT-ABORT; |.; !peb; r; "
        "dps @$csp L1000; ~*kn 60; lm }\ngc\n")
    scripts["onabort"].write_text(f".echo CRT-ABORT-CALL; |.; ~.; ln {caller}; r; dps @$csp L200\ngc\n")
    scripts["setbp"].write_text(
        f'bp ntdll!NtTerminateProcess "$$<{scripts["onexit"].as_posix()}"\n'
        f'bu libc!abort "$$<{scripts["onabort"].as_posix()}"\nbl\ng\n')
    scripts["main"].write_text(
        f'sxe -c "$$<{scripts["setbp"].as_posix()}" ibp\n$$<{scripts["setbp"].as_posix()}\n')
    return scripts["main"]


def main():
    probe, out, plain_seconds, cdb_seconds = (Path(sys.argv[1]).resolve(), Path(sys.argv[2]).resolve(),
                                              float(sys.argv[3]), float(sys.argv[4]))
    out.mkdir(parents=True, exist_ok=True)
    os.environ["CRTWEB_STALL_DIR"] = str(out)
    with tempfile.TemporaryDirectory(prefix="crtweb-abort-") as temp:
        directory = Path(temp)
        net.make_pki(directory, "openssl")
        servers = []
        for name in ("http", "good", "wrong", "expired"):
            if name == "http":
                server = http.server.ThreadingHTTPServer(("127.0.0.1", 0), net.Handler)
            else:
                context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
                context.load_cert_chain(directory / (name + ".pem"), directory / (name + ".key"))
                server = net.ThreadingTLSServer(("127.0.0.1", 0), context)
            servers.append(server)
            threading.Thread(target=server.serve_forever, daemon=True).start()
        urls = [("http" if i == 0 else "https") + "://127.0.0.1:%d/start" % s.server_port
                for i, s in enumerate(servers)]
        cases = [(mode, "-" if ca == "-" else str(directory / ca), urls[u], expected) for mode, ca, u, expected in (
            ("default", "-", 0, "success"), ("default", "-", 1, "failure"), ("verify", "ca.pem", 1, "success"),
            ("verify", "other.pem", 1, "failure"), ("verify", "ca.pem", 2, "failure"), ("insecure", "-", 2, "success"),
            ("verify", "-", 1, "failure"), ("verify", "ca.pem", 3, "failure"),
            ("verify", "malformed.pem", 1, "failure"), ("reset", "ca.pem", 1, "failure"))]
        env = dict(os.environ, NO_PROXY="127.0.0.1,localhost", no_proxy="127.0.0.1,localhost")
        for key in ("http_proxy", "https_proxy", "all_proxy", "HTTP_PROXY", "HTTPS_PROXY", "ALL_PROXY"):
            env.pop(key, None)

        runs = bad = 0
        stop = time.monotonic() + plain_seconds
        while time.monotonic() < stop:
            case = cases[runs % len(cases)]
            runs += 1
            done = net.observed_run([str(probe), *case], f"plain-{runs}", env, out, 60)
            if done.returncode != 0:
                bad += 1
                text = f"plain run {runs} {case[0]} exit {done.returncode:#x}\n{done.stdout}{done.stderr}"
                print(text, flush=True)
                (out / f"plain-{runs}-failed.log").write_text(text, encoding="utf-8")
        print(f"plain: {runs} runs, {bad} failed", flush=True)

        cdb = cdb_path()
        if not cdb:
            print("cdb is not installed; skipping the debugger pass", flush=True)
            return 0
        script = write_cdb_scripts(directory, ABORT_STATUS)
        runs = bad = 0
        stop = time.monotonic() + cdb_seconds
        while time.monotonic() < stop:
            case = cases[runs % len(cases)]
            runs += 1
            try:
                done = subprocess.run([str(cdb), "-o", "-G", "-hd", "-cf", str(script), str(probe), *case],
                                      env=env, cwd=out, capture_output=True, timeout=120)
                text = (done.stdout + done.stderr).decode(errors="replace")
            except subprocess.TimeoutExpired as error:
                text = "cdb timed out\n" + (error.stdout or b"").decode(errors="replace")
            caught = any(line.strip() == "CRT-ABORT" for line in text.splitlines())
            if caught or "crtweb_network_test: ok" not in text:
                bad += 1
                print(f"cdb run {runs} {case[0]}: {'abort caught' if caught else 'no ok line'}", flush=True)
                if bad <= 20:
                    (out / f"cdb-{runs}.log").write_text(text, encoding="utf-8")
        print(f"cdb: {runs} runs, {bad} abnormal", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
