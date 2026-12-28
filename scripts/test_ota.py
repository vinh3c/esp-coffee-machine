"""Network update checks against a local stand-in for the device."""
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
import json
from pathlib import Path
import tempfile
import threading
import unittest
from unittest.mock import patch

import ota


class Device(BaseHTTPRequestHandler):
    def reply(self, status, data):
        body = json.dumps(data).encode()
        self.send_response(status)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path == "/api/status":
            self.reply(200, {"version": "v1.2", "update": {"state": "idle"},
                             "password_required": self.server.password_required})
        else:
            allowed = self.headers.get(ota.HEADER) == "secret" or not self.server.password_required
            self.reply(200 if allowed else 401, [] if allowed else {"error": "password"})

    def do_POST(self):
        self.server.uploads.append(self.rfile.read(int(self.headers["Content-Length"])))
        self.reply(*self.server.result)

    def log_message(self, *args):
        pass


class UpdateTests(unittest.TestCase):
    def setUp(self):
        self.server = ThreadingHTTPServer(("127.0.0.1", 0), Device)
        self.server.uploads = []
        self.server.password_required = True
        self.server.result = (202, {})
        threading.Thread(target=self.server.serve_forever, daemon=True).start()
        self.addCleanup(self.server.server_close)
        self.addCleanup(self.server.shutdown)
        self.host = f"127.0.0.1:{self.server.server_port}"
        directory = tempfile.TemporaryDirectory()
        self.addCleanup(directory.cleanup)
        self.binary = Path(directory.name) / "app.bin"
        self.binary.write_bytes(b"firmware" * 1000)
        for target in ("ota.time.sleep", "builtins.print"):
            patcher = patch(target)
            patcher.start()
            self.addCleanup(patcher.stop)

    def test_uploads_the_image(self):
        ota.update(self.host, self.binary, "secret")
        self.assertEqual(self.server.uploads, [self.binary.read_bytes()])

    def test_wrong_password_stops_before_uploading(self):
        with self.assertRaisesRegex(RuntimeError, "Wrong web password"):
            ota.update(self.host, self.binary, "guess")
        self.assertEqual(self.server.uploads, [])

    def test_open_device_does_not_prompt(self):
        self.server.password_required = False
        with patch.dict("os.environ"), patch("ota.getpass.getpass") as prompt:
            ota.os.environ.pop("FW_DEVICE_PASSWORD", None)
            ota.update(self.host, self.binary)
        prompt.assert_not_called()
        self.assertEqual(len(self.server.uploads), 1)

    def test_rejected_image_is_an_error(self):
        self.server.result = (400, {"error": "invalid_image"})
        with self.assertRaisesRegex(RuntimeError, "invalid_image"):
            ota.update(self.host, self.binary, "secret")
