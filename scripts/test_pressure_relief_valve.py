"""Compile the firmware valve functions against a recording GPIO driver."""
from pathlib import Path
import subprocess
import tempfile
import unittest

from host_compiler import compile_host


class PressureReliefValveTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[1]
        fixture = root / "tests" / "valve"
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.binary = compile_host(directory.name, "valve", [
            root / "main" / "pressure_relief_valve.cpp",
            fixture / "test_pressure_relief_valve.cpp"], [fixture / "include", root / "main"])

    def test_initialize_preloads_gpio4_high_before_enabling_output(self):
        subprocess.run([self.binary, "initialize"], check=True)

    def test_turn_on_sets_gpio4_low(self):
        subprocess.run([self.binary, "turn_on"], check=True)

    def test_turn_off_restores_gpio4_high(self):
        subprocess.run([self.binary, "turn_off"], check=True)
