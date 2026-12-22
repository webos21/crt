#!/usr/bin/env python3
"""Unit tests of the build-host fixture, separate from the CRT browser acceptance gate."""
import http.client
import os
import socket
import ssl
import subprocess
import sys
import tempfile
import threading
import unittest
from pathlib import Path
from unittest.mock import patch

import test_crtweb_network as fixture


class FixtureTest(unittest.TestCase):
    def test_http_routes(self):
        server = fixture.http.server.ThreadingHTTPServer(("127.0.0.1", 0), fixture.Handler)
        thread = threading.Thread(target=server.serve_forever)
        thread.start()
        try:
            def request(method, path, body=None, headers=None):
                connection = http.client.HTTPConnection("127.0.0.1", server.server_port, timeout=5)
                connection.request(method, path, body, headers or {})
                response = connection.getresponse()
                result = response.status, dict(response.getheaders()), response.read()
                connection.close()
                return result
            self.assertEqual(request("GET", "/start")[1]["Location"], "/page")
            page = request("GET", "/page")
            self.assertIn("HttpOnly", page[1]["Set-Cookie"])
            self.assertIn(b"probe.js", page[2])
            self.assertIn(b"fetch", request("GET", "/probe.js")[2])
            self.assertEqual(request("POST", "/redirect-post", "crt-body")[0], 307)
            echo = request("POST", "/echo", "crt-body", {"Cookie": "crt=network", "X-CRT-Probe": "yes"})
            self.assertEqual(fixture.json.loads(echo[2]), {"method": "POST", "body": "crt-body",
                                                        "cookie": "crt=network", "header": "yes"})
        finally:
            server.shutdown()
            server.server_close()
            thread.join()

    def test_pki(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            fixture.make_pki(directory, "openssl")
            for name, expected in (("good", True), ("wrong", False), ("expired", False)):
                completed = subprocess.run(["openssl", "verify", "-x509_strict", "-CAfile", str(directory / "ca.pem"),
                                            "-verify_ip", "127.0.0.1", str(directory / (name + ".pem"))],
                                           capture_output=True, timeout=10)
                self.assertEqual(completed.returncode == 0, expected, name)
            unrelated = subprocess.run(["openssl", "verify", "-CAfile", str(directory / "other.pem"),
                                        str(directory / "good.pem")], capture_output=True, timeout=10)
            self.assertNotEqual(unrelated.returncode, 0)

    def test_idle_tcp_client_does_not_block_tls_request(self):
        with tempfile.TemporaryDirectory() as temp:
            directory = Path(temp)
            fixture.make_pki(directory, "openssl")
            context = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
            context.load_cert_chain(directory / "good.pem", directory / "good.key")
            trust = ssl.create_default_context(cafile=str(directory / "ca.pem"))
            trust.verify_flags |= ssl.VERIFY_X509_STRICT
            with fixture.ThreadingTLSServer(("127.0.0.1", 0), context) as server:
                thread = threading.Thread(target=server.serve_forever)
                thread.start()
                try:
                    with socket.create_connection(server.server_address, timeout=3):
                        connection = http.client.HTTPSConnection(*server.server_address, timeout=3, context=trust)
                        try:
                            connection.request("GET", "/page")
                            with connection.getresponse() as response:
                                self.assertEqual(response.status, 200)
                                self.assertIn(b"network:pending", response.read())
                        finally:
                            connection.close()
                finally:
                    server.shutdown()
                    thread.join()

    def test_gate_records_each_case(self):
        commands = []
        def run(command, **kwargs):
            commands.append((command, kwargs["env"]))
            marker = "crtweb_network_test" if command[0] == "fake-browser" else "crtweb_webview_test"
            return subprocess.CompletedProcess(command, 0, marker + ": ok\n", "")
        with patch.object(fixture, "run_case", side_effect=run):
            result = fixture.run_gate("fake-browser", webview_program="fake-webview")
        self.assertTrue(result["passed"])
        self.assertEqual(len(commands), 15)
        self.assertEqual(commands[0][0][1], "default")
        self.assertEqual(result["cases"]["https_wrong_san"]["returncode"], 0)
        self.assertEqual(commands[5][0][1], "insecure")
        self.assertEqual(commands[9][0][1], "reset")
        self.assertNotIn("CRTWEB_WEBVIEW_TLS_CA_FILE", commands[10][1])
        self.assertTrue(commands[11][1]["CRTWEB_WEBVIEW_TLS_CA_FILE"].endswith("ca.pem"))
        self.assertEqual(commands[13][1]["CRTWEB_WEBVIEW_TLS_INSECURE"], "1")
        self.assertEqual(commands[14][1]["CRTWEB_WEBVIEW_TLS_EXPECT_START_FAILURE"], "1")

    def test_a_stalled_case_is_reported_and_keeps_its_result(self):
        program = [sys.executable, "-c", "import time; time.sleep(3); print('late')"]
        with patch.object(fixture, "snapshot", return_value="process tree") as snapshot, \
                patch("builtins.print") as printed:
            completed = fixture.run_case(program, stall=1, timeout=30)
        self.assertEqual((completed.returncode, completed.stdout), (0, "late\n"))
        if os.name == "nt":
            snapshot.assert_called_once()
            self.assertIn("process tree", printed.call_args.args[0])

    def test_configuration_is_local_and_caller_environment_is_unchanged(self):
        with tempfile.TemporaryDirectory() as directory, \
                patch.dict(os.environ, {"OPENSSL_CONF": "absent-global-config"}), \
                patch("test_crtweb_network.subprocess.run") as run:
            root = Path(directory).resolve()
            fixture.make_pki(root, "openssl")
            self.assertTrue((root / "openssl.cnf").is_file())
            for call in run.call_args_list:
                self.assertEqual(call.kwargs["env"]["OPENSSL_CONF"], str(root / "openssl.cnf"))
                self.assertEqual(call.kwargs["cwd"], root)
            self.assertEqual(os.environ["OPENSSL_CONF"], "absent-global-config")


if __name__ == "__main__":
    unittest.main()
