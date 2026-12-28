"""Exercise the control mailbox, flash interlocks and cutoffs with a simulated clock."""
from pathlib import Path
import subprocess
import tempfile
import unittest

from host_compiler import compile_host


class FunctionTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        root = Path(__file__).resolve().parents[1]
        fixture = root / "tests" / "function_tests"
        directory = tempfile.TemporaryDirectory()
        cls.addClassCleanup(directory.cleanup)
        cls.binary = compile_host(directory.name, "function_tests", [
            root / "main" / "function_tests.cpp", root / "main" / "boiler_heater.cpp",
            fixture / "test_function_tests.cpp"],
            [fixture / "include", root / "main", root / "tests" / "valve" / "include"])

    def test_pulse_switches_off_at_two_seconds(self):
        subprocess.run([self.binary, "timeout"], check=True)

    def test_duplicate_start_does_not_extend_pulse(self):
        subprocess.run([self.binary, "duplicate"], check=True)

    def test_stop_cancels_queued_start_or_stops_by_next_cycle(self):
        subprocess.run([self.binary, "stop"], check=True)

    def test_stale_callback_does_not_stop_new_test(self):
        subprocess.run([self.binary, "stale_callback"], check=True)

    def test_timer_failure_keeps_outputs_off_and_allows_retry(self):
        subprocess.run([self.binary, "timer_failure"], check=True)

    def test_heater_boot_timeout_stop_and_valve_interlock(self):
        subprocess.run([self.binary, "heater"], check=True)

    def test_periodic_fallback_stops_when_interrupt_does_not_run(self):
        subprocess.run([self.binary, "fallback"], check=True)

    def test_flash_waits_for_cutoff_and_blocks_new_output_commands(self):
        subprocess.run([self.binary, "flash"], check=True)
