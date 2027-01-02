"""Checks of the HTTPS copy of the web page."""
from pathlib import Path
import re
import tempfile
import unittest

import build_pwa


class BuildPwaTest(unittest.TestCase):
    def test_output_is_complete(self):
        with tempfile.TemporaryDirectory() as folder:
            output = Path(folder) / "dist"
            first = build_pwa.build(output)
            self.assertEqual(first, build_pwa.build(output))
            for name in ("index.html", "sw.js", "manifest.webmanifest"):
                self.assertIsNone(re.search(r"__(NAME|VERSION|BUILD|FILES)__",
                                            (output / name).read_text(encoding="utf-8")), name)
            self.assertNotEqual(first, build_pwa.build(output, "https://coffee.example.com/"))
            self.assertIn('content="https://coffee.example.com"',
                          (output / "index.html").read_text(encoding="utf-8"))

    def test_device_must_use_https(self):
        with tempfile.TemporaryDirectory() as folder, self.assertRaises(ValueError):
            build_pwa.build(Path(folder) / "dist", "http://coffee.local")


if __name__ == "__main__":
    unittest.main()
