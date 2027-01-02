"""Build the HTTPS copy of the web page into dist/, for Cloudflare Workers.

Run: python3 scripts/build_pwa.py
Uses only the standard library. The boards serve the same main/web/index.html.
"""
import hashlib
import json
import os
from pathlib import Path
import shutil


ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "main" / "web"
NAME = "Coffee"
ICONS = ("apple-touch-icon.png", "icon-192.png", "icon-512.png", "favicon.ico")
HEADERS = """/*
  X-Frame-Options: DENY
  X-Content-Type-Options: nosniff
  Referrer-Policy: no-referrer
  X-Robots-Tag: noindex
"""


def build(output=ROOT / "dist", device_url=""):
    """device_url is the HTTPS address of the board API, or empty while there is none."""
    device_url = device_url.rstrip("/")
    if device_url and not device_url.startswith("https://"):
        raise ValueError("DEVICE_URL must start with https://; browsers block anything else here.")
    page = (WEB / "index.html").read_text(encoding="utf-8")
    for marker, value in {
        '<meta name="page-host" content="board">': '<meta name="page-host" content="cloud">',
        '<meta name="device-url" content="">': f'<meta name="device-url" content="{device_url}">',
    }.items():
        if page.count(marker) != 1:
            raise ValueError(f"Expected one {marker} in index.html")
        page = page.replace(marker, value)
    manifest = (WEB / "manifest.webmanifest").read_text(encoding="utf-8").replace("__NAME__", NAME)
    worker = (WEB / "sw.js").read_text(encoding="utf-8")
    icons = {name: (WEB / name).read_bytes() for name in ICONS}

    # Any change to a file gives a new worker, which is what makes browsers update.
    digest = hashlib.sha256()
    for part in (page.encode(), manifest.encode(), worker.encode(), *icons.values()):
        digest.update(hashlib.sha256(part).digest())
    build_id = digest.hexdigest()[:16]
    page = page.replace("__NAME__", NAME).replace("__VERSION__", "").replace("__BUILD__", build_id)
    files = ["/", "/manifest.webmanifest", *(f"/{name}" for name in ICONS)]
    worker = worker.replace("__BUILD__", build_id).replace("__FILES__", json.dumps(files))

    output = Path(output)
    shutil.rmtree(output, ignore_errors=True)
    output.mkdir(parents=True)
    for name, text in {"index.html": page, "manifest.webmanifest": manifest,
                       "sw.js": worker, "_headers": HEADERS}.items():
        (output / name).write_bytes(text.encode())
    for name, data in icons.items():
        (output / name).write_bytes(data)
    return build_id


if __name__ == "__main__":
    print(f"Built dist/ as {build(device_url=os.environ.get('DEVICE_URL', ''))}")
