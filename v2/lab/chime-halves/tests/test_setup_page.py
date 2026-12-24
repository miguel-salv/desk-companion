#!/usr/bin/env python3
"""Treats the setup page's web server badly. Uses the real simulator, without a window."""
import json
import socket
import subprocess
import tempfile
import time
import unittest
from pathlib import Path

SIM = Path(__file__).resolve().parents[1] / "sim" / "build" / "clock_sim"


def free_port():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


class SetupPage(unittest.TestCase):
    def start(self, script="wait 30000", *options):
        self.port = free_port()
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.saved = Path(folder.name) / "clock.txt"
        self.sim = subprocess.Popen([SIM, "--saved", self.saved, "--new", "--page-port", str(self.port), "--realtime",
                                     "--script", script, *options], stdout=subprocess.DEVNULL)
        self.addCleanup(lambda: (self.sim.kill(), self.sim.wait()))
        for _ in range(100):
            try:
                self.connect().close()
                return
            except OSError:
                time.sleep(0.05)
        self.fail("the page never came up")

    def connect(self):
        return socket.create_connection(("127.0.0.1", self.port), timeout=5)

    def send(self, raw, pieces=1):
        with self.connect() as s:
            size = max(1, len(raw) // pieces)
            for i in range(0, len(raw), size):
                s.sendall(raw[i:i + size])
                if pieces > 1:
                    time.sleep(0.02)
            out = b""
            try:
                while part := s.recv(65536):
                    out += part
            except ConnectionError:
                pass
            return out

    def ask(self, method, path, body="", pieces=1, host=None, mark="X-Setup: 1\r\n"):
        body = body.encode()
        head = f"{method} {path} HTTP/1.1\r\nHost: {host or f'127.0.0.1:{self.port}'}\r\n{mark}Content-Length: {len(body)}\r\n\r\n"
        return self.send(head.encode() + body, pieces)

    def state(self):
        return json.loads(self.ask("GET", "/api/state").split(b"\r\n\r\n", 1)[1])

    def test_requests_in_pieces(self):
        self.start()
        self.assertIn(b'"ok":true', self.ask("POST", "/api/save", '{"city":"Oslo,NO"}', pieces=20))
        self.assertEqual(self.state()["city"], "Oslo,NO")

    def test_junk_is_dropped_and_the_page_survives(self):
        self.start()
        port = f"Host: 127.0.0.1:{self.port}\r\nX-Setup: 1\r\n"
        for raw in (b"\x16\x03\x01\x02\x00\x01\x00\r\n\r\n", b"GET\r\n\r\n", b"A" * 20000,
                    f"POST /api/save HTTP/1.1\r\n{port}Content-Length: 999999\r\n\r\n".encode(),
                    f"POST /api/save HTTP/1.1\r\n{port}Content-Length: -5\r\n\r\n".encode(),
                    f"POST /api/save HTTP/1.1\r\n{port}Transfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n0\r\n\r\n".encode()):
            self.assertEqual(self.send(raw), b"", raw[:40])
        self.assertIn(b'"ok":false', self.ask("POST", "/api/save", "[" * 3000))
        self.assertEqual(self.state()["wifi"], "")

    def test_silent_connections_do_not_block_the_page(self):
        self.start()
        idle = []
        self.addCleanup(lambda: [s.close() for s in idle])
        for _ in range(12):
            idle.append(self.connect())
            time.sleep(0.03)
        self.assertIn(b"Content-Encoding: gzip", self.ask("GET", "/"))
        self.assertEqual(self.state()["join"], "")

    def test_phones_and_other_sites(self):
        self.start()
        self.assertIn(b"Location: http://127.0.0.1", self.ask("GET", "/generate_204", host="connectivitycheck.gstatic.com", mark=""))
        self.assertIn(b"404", self.ask("POST", "/api/save", '{"city":"Rome,IT"}', mark="").split(b"\r\n")[0])
        self.assertEqual(self.state()["city"], "")

    def test_erasing_starts_a_new_clock_on_the_same_page(self):
        self.start("wait 2500; erase; wait 30000")
        self.ask("POST", "/api/save", '{"city":"Oslo,NO","key":"abc"}')
        self.assertTrue(self.state()["has_key"])
        time.sleep(3)
        after = {}
        for _ in range(60):
            try:
                after = self.state()
                break
            except (OSError, IndexError, ValueError):
                time.sleep(0.1)
        self.assertEqual((after.get("city"), after.get("has_key"), after.get("paired")), ("", False, False))


if __name__ == "__main__":
    unittest.main()
