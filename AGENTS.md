# Working on ESP32-S3 Super Mini

- Communicate with the user in Vietnamese. Keep this file in English.
- Record modules and pin assignments for the person wiring the hardware in
  `README.md`. Distinguish confirmed connections from planned wiring.
- Keep the template independent of peripherals and local credentials.
- Use native Windows, macOS, and Linux workflows and short `uv run fw ...` commands.
  No WSL or Docker requirement. Preserve ESP-IDF v5.4.1 and Python 3.11.13 unless
  an upgrade is requested or required for the task.
- `main/app_main.cpp` is the app; `main/CMakeLists.txt` lists dependencies.
  `sdkconfig.defaults` holds generic defaults. `targets.json` is shared by CLI/CI;
  the configured default is ESP32-S3, 4 MB flash, USB Serial/JTAG console.
- `web/` is the page: Preact and TypeScript, built by Vite into the single `web/dist/index.html` that
  the firmware embeds. Keep it one file, so that a stored page opens while the board is off. Requests
  belong in `web/src/api`, shared state in `web/src/stores`. Keep exact dependency versions.
  After changes run `uv run fw web` and `tests/web/check_ui.py`.
- `scripts/project.py` handles SDK bootstrap, build/menuconfig, serial and flash.
  The SDK is in `.tools/sdk` or `ESP_SDK_ROOT`; do not depend on sibling projects.
  Use the base Python interpreter to create the SDK venv, not a nested project venv.
- Build output is `build/<target>/native-<platform>-<architecture>/` by default.
  Never mix CMake caches between hosts or targets. Firmware names follow targets.
- Flash using `flasher_args.json` offsets and binaries. Preserve artifact layout.
  Do not flash/erase hardware, push, tag, or publish without relevant authorization.
- For firmware changes, build the configured target. For tooling changes, run
  `uv run fw test` and affected commands. Do not add trivial tests for log wording.
  Report build, CI, flash, and runtime verification separately.
- CI builds only on Ubuntu and uploads the flashable artifact named after its target.
  Tag builds also attach it to the GitHub release as `<target>.zip`, plus `<target>.bin`,
  which devices download for OTA. The tag becomes the firmware version.
- `partitions.csv` cannot change over OTA; changing it forces a USB flash of every device.
  Do not claim unobserved CI success.
- Keep generated output, SDKs, virtualenvs, caches and local secrets out of source.
