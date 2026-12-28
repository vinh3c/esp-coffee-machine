"""Host checks for release comparison and the setup network's DNS replies."""
from pathlib import Path
import subprocess
import tempfile
import unittest

from host_compiler import compile_host


class NetworkTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[1]
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        main = root / "main"
        cls.binary = compile_host(directory.name, "network", [
            main / "version.cpp", main / "dns_reply.cpp",
            root / "tests" / "network" / "test_network.cpp"], [main])

    def test_only_a_newer_release_is_offered(self):
        subprocess.run([self.binary, "version"], check=True)

    def test_dns_replies_and_malformed_queries(self):
        subprocess.run([self.binary, "dns"], check=True)
