"""Checks of the page that the firmware embeds."""
import gzip
from pathlib import Path
import re
import tempfile
import unittest

import build_web


class BuildWebTest(unittest.TestCase):
    def test_page_needs_only_what_the_board_serves(self):
        page = build_web.page()
        server = (build_web.WEB.parent / "web_server.cpp").read_text(encoding="utf-8")
        loaded = re.findall(r'<(?:script|link|img)[^>]*?(?:src|href)="([^"]+)"', page)
        self.assertTrue(any(path.startswith("/vue.js?v=") for path in loaded))
        for path in loaded:
            self.assertIn('{"' + path.split("?")[0] + '", HTTP_GET', server)

    def test_output(self):
        with tempfile.TemporaryDirectory() as folder:
            build_web.build(folder)
            self.assertEqual((Path(folder) / "index.html").read_text(encoding="utf-8"), build_web.page())
            self.assertEqual(gzip.decompress((Path(folder) / "vue.js.gz").read_bytes()), build_web.library())


if __name__ == "__main__":
    unittest.main()
