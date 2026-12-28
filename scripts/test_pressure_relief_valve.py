"""Compile the firmware valve functions against a recording GPIO driver."""
from pathlib import Path
import os
import shutil
import subprocess
import tempfile
import unittest


class PressureReliefValveTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[1]
        fixture = root / "tests" / "valve"
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.binary = Path(directory.name) / ("valve.exe" if os.name == "nt" else "valve")
        sources = [root / "main" / "pressure_relief_valve.cpp",
                   fixture / "test_pressure_relief_valve.cpp"]
        compiler = shutil.which("g++") or shutil.which("clang++")
        if compiler:
            args = [compiler, "-std=c++11", "-I", fixture / "include", "-I", root / "main",
                    *sources, "-o", cls.binary]
        elif shutil.which("cl"):
            args = ["cl", "/nologo", "/EHsc", "/UNDEBUG", f"/I{fixture / 'include'}",
                    f"/I{root / 'main'}", *sources, f"/Fe:{cls.binary}"]
        else:
            raise RuntimeError("Install a native C++ compiler (g++, clang++, or MSVC) to run valve tests.")
        subprocess.run(args, cwd=directory.name, check=True)

    def test_initialize_preloads_gpio4_high_before_enabling_output(self):
        subprocess.run([self.binary, "initialize"], check=True)

    def test_turn_on_sets_gpio4_low(self):
        subprocess.run([self.binary, "turn_on"], check=True)

    def test_turn_off_restores_gpio4_high(self):
        subprocess.run([self.binary, "turn_off"], check=True)
