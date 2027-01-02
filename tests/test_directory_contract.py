#!/usr/bin/env python3
"""Contract test suite running psynet_directory_probe against a real psynet_server binary."""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import time
import unittest


def find_free_udp_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
        s.bind(("127.0.0.1", 0))
        return s.getsockname()[1]


def udp_send_recv(sock: socket.socket, addr, payload: str, timeout: float = 2.0) -> str:
    sock.settimeout(timeout)
    sock.sendto(payload.encode("utf-8"), addr)
    data, _ = sock.recvfrom(1024)
    return data.decode("utf-8", errors="replace")


class DirectoryContractTest(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.server_bin = os.environ.get("PSYNET_SERVER_BIN", "")
        cls.probe_bin = os.environ.get("PSYNET_DIR_PROBE_BIN", "")
        if not cls.server_bin or not os.path.isfile(cls.server_bin):
            raise unittest.SkipTest("PSYNET_SERVER_BIN not set")
        if not cls.probe_bin or not os.path.isfile(cls.probe_bin):
            raise unittest.SkipTest("PSYNET_DIR_PROBE_BIN not set")

        cls.port = find_free_udp_port()
        cls.addr = ("127.0.0.1", cls.port)
        cls.server_arg = f"127.0.0.1:{cls.port}"
        cls.game_id = "contract_game"

        env = os.environ.copy()
        env["PSYNET_GAMES"] = "contract_game:8,dcote:8"
        env["PSYNET_NAME"] = "Contract Test Server"
        cls.proc = subprocess.Popen(
            [cls.server_bin, "--port", str(cls.port), "--games", "contract_game:8,dcote:8", "--name", "Contract Test Server"],
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
            env=env,
        )

        # Wait until the server answers STATS.
        deadline = time.monotonic() + 5.0
        ready = False
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as s:
            while time.monotonic() < deadline:
                if cls.proc.poll() is not None:
                    raise RuntimeError("psynet_server exited early")
                try:
                    rep = udp_send_recv(s, cls.addr, "PSYRELAY1|STATS", timeout=0.3)
                    if rep.startswith("PSYRELAY1|STATS|"):
                        ready = True
                        break
                except OSError:
                    time.sleep(0.05)
        if not ready:
            cls.tearDownClass()
            raise RuntimeError("psynet_server did not respond to STATS")

        # Register a public room on a persistent socket.
        cls.host_sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        reg = f"PSYRELAY1|REGISTER3|TEST01|2|4|coop|hub|Alice|1|0|Contract Room|{cls.game_id}|1"
        rep = udp_send_recv(cls.host_sock, cls.addr, reg)
        assert rep.startswith("PSYRELAY1|REGISTERED|TEST01|"), f"unexpected register reply: {rep}"

    @classmethod
    def tearDownClass(cls) -> None:
        if hasattr(cls, "host_sock"):
            try:
                cls.host_sock.sendto(b"PSYRELAY1|UNREGISTER|TEST01", cls.addr)
            except OSError:
                pass
            cls.host_sock.close()
        if hasattr(cls, "proc") and cls.proc.poll() is None:
            cls.proc.terminate()
            try:
                cls.proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                cls.proc.kill()

    def run_probe(self, *args: str) -> subprocess.CompletedProcess:
        return subprocess.run([self.probe_bin, *args], capture_output=True, text=True, timeout=10)

    def test_zero_traffic_when_closed(self) -> None:
        res = self.run_probe("zero-traffic", self.server_arg, self.game_id)
        self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
        self.assertIn("id=0 queued=0", res.stdout)

    def test_ping(self) -> None:
        res = self.run_probe("ping", self.server_arg, self.game_id)
        self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
        self.assertIn("ok=1", res.stdout)
        self.assertIn("pub=1", res.stdout)

    def test_list3_challenge(self) -> None:
        res = self.run_probe("list", self.server_arg, self.game_id)
        self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
        self.assertIn("ok=1", res.stdout)
        self.assertIn("LOBBY TEST01 2/4 coop hub Alice", res.stdout)

    def test_lookup3_found_and_notfound(self) -> None:
        found = self.run_probe("lookup", self.server_arg, self.game_id, "TEST01")
        self.assertEqual(found.returncode, 0, found.stderr + found.stdout)
        self.assertIn("ok=1 found=1", found.stdout)
        self.assertIn("code=TEST01 host=Alice", found.stdout)

        missing = self.run_probe("lookup", self.server_arg, self.game_id, "NOPE99")
        self.assertEqual(missing.returncode, 0, missing.stderr + missing.stdout)
        self.assertIn("ok=1 found=0 err=NOTFOUND", missing.stdout)

    def test_unsupported_game(self) -> None:
        res = self.run_probe("ping", self.server_arg, "unknown_game")
        self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
        self.assertIn("ok=0 err=UNSUPPORTED_GAME", res.stdout)

    def test_update_required_menu(self) -> None:
        res = self.run_probe("menu", self.server_arg, "dcote", "ProbePlayer")
        self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
        self.assertIn("ok=0 err=UPDATE_REQUIRED", res.stdout)

    def test_menu_presence_and_leave(self) -> None:
        peer = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        try:
            ch = udp_send_recv(peer, self.addr, f"PSYRELAY1|MENU|{self.game_id}|1|PeerOne|lobby:1")
            m = re.match(r"^PSYRELAY1\|LIST_CHALLENGE\|([0-9]+-[0-9]+)$", ch)
            self.assertIsNotNone(m, ch)
            tok = m.group(1)
            rep = udp_send_recv(peer, self.addr, f"PSYRELAY1|MENU|{self.game_id}|1|PeerOne|lobby:1|{tok}")
            self.assertTrue(rep.startswith("PSYRELAY1|MENU"), rep)

            res = self.run_probe("menu", self.server_arg, self.game_id, "ProbePlayer")
            self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
            self.assertIn("ok=1", res.stdout)
            self.assertIn("PLAYER PeerOne lobby:1", res.stdout)
        finally:
            try:
                peer.sendto(b"PSYRELAY1|MENU_LEAVE", self.addr)
            except OSError:
                pass
            peer.close()

    def test_showcase_session_file_and_status(self) -> None:
        """Verify live directory lookup plus offline showcase session/status file handling."""
        showcase_bin = os.environ.get("PSYNET_SHOWCASE_BIN", "")
        if not showcase_bin or not os.path.isfile(showcase_bin):
            raise unittest.SkipTest("PSYNET_SHOWCASE_BIN not set")

        # Live server discovery is exercised by psynet_directory_probe; psynet_ui_showcase
        # is intentionally offline and reports disconnected after validating the session file.
        lookup = self.run_probe("lookup", self.server_arg, self.game_id, "TEST01")
        self.assertEqual(lookup.returncode, 0, lookup.stderr + lookup.stdout)
        self.assertIn("ok=1 found=1", lookup.stdout)

        with tempfile.TemporaryDirectory() as tmp:
            session_path = os.path.join(tmp, "psynet-session.json")
            status_path = os.path.join(tmp, "psynet-status.json")
            session = {
                "schemaVersion": 1,
                "game_id": self.game_id,
                "protocol_version": 1,
                "action": "join",
                "room_code": "TEST01",
                "created_at_unix": int(time.time()),
                "ttl_seconds": 60,
            }
            with open(session_path, "w", encoding="utf-8") as fh:
                json.dump(session, fh)

            res = subprocess.run(
                [
                    showcase_bin,
                    "--session",
                    session_path,
                    "--write-status",
                    status_path,
                    "--simulate-stress",
                ],
                capture_output=True,
                text=True,
                timeout=15,
            )
            self.assertEqual(res.returncode, 0, res.stderr + res.stdout)
            self.assertIn("showcase=ok", res.stdout)
            self.assertIn("status_written=", res.stdout)
            with open(status_path, "r", encoding="utf-8") as fh:
                status = json.load(fh)
            self.assertEqual(status.get("game_id"), self.game_id)
            self.assertEqual(status.get("room_code"), "TEST01")
            self.assertEqual(status.get("state"), "disconnected")


if __name__ == "__main__":
    unittest.main()
