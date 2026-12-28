"""Build an esptool command from an ESP-IDF firmware manifest."""
import json


def flash_arguments(build_dir, port, baud, chip):
    manifest = build_dir / "flasher_args.json"
    if not manifest.is_file():
        raise RuntimeError(f"No firmware in {build_dir}. Build first or use --build-dir with extracted CI artifacts.")
    data = json.loads(manifest.read_text(encoding="utf-8"))
    manifest_chip = data.get("extra_esptool_args", {}).get("chip", chip)
    if manifest_chip != chip:
        raise RuntimeError(f"Firmware is for {manifest_chip}, but the selected chip is {chip}.")
    args = ["--chip", chip, "--port", port, "--baud", str(baud),
            "--before", "default_reset", "--after", "hard_reset", "write_flash",
            *data["write_flash_args"]]
    for offset, name in data["flash_files"].items():
        binary = (build_dir / name).resolve()
        if not binary.is_relative_to(build_dir.resolve()) or not binary.is_file():
            raise RuntimeError(f"Missing or invalid flash binary: {name}")
        args.extend([offset, str(binary)])
    return args
