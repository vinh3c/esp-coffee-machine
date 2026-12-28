"""Entry point installed as __main__.py in the downloadable firmware ZIP."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import venv
import zipfile


def flash_extracted(directory, port):
    from serial.tools.list_ports import comports
    from flash_manifest import flash_arguments

    if not port:
        devices = sorted(p.device for p in comports() if (p.vid, p.pid) == (0x303A, 0x1001))
        if len(devices) != 1:
            found = ", ".join(devices) or "none"
            raise RuntimeError(f"Expected one Espressif USB Serial/JTAG port, found {found}. "
                               "Connect one board or select its port with --port.")
        port = devices[0]
    args = flash_arguments(directory, port, 460800, "esp32s3")
    print(f"Flashing ESP32-S3 on {port}...", flush=True)
    subprocess.run([sys.executable, "-m", "esptool", *args], check=True)


def main():
    parser = argparse.ArgumentParser(description="Flash the bundled ESP32-S3 firmware over USB.")
    parser.add_argument("--port", help="serial port (default: detect one Espressif USB Serial/JTAG device)")
    args = parser.parse_args()
    entry = Path(sys.argv[0]).resolve()
    if entry.suffix == ".py":
        flash_extracted(entry.parent, args.port)
        return

    with tempfile.TemporaryDirectory() as temp:
        work = Path(temp)
        firmware = work / "firmware"
        with zipfile.ZipFile(entry) as archive:
            archive.extractall(firmware)
        print("Preparing the Python flashing tool...", flush=True)
        env = work / "venv"
        venv.EnvBuilder(with_pip=True).create(env)
        python = env / ("Scripts/python.exe" if os.name == "nt" else "bin/python")
        subprocess.run([python, "-m", "pip", "install", "--disable-pip-version-check",
                        "esptool==4.8.1", "pyserial==3.5"], check=True)
        subprocess.run([python, firmware / "__main__.py", *sys.argv[1:]], check=True)


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(error.returncode)
    except (RuntimeError, OSError, ValueError, zipfile.BadZipFile) as error:
        sys.exit(f"Error: {error}")
