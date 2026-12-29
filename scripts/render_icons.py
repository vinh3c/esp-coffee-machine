"""Render the PNG and ICO icons the firmware embeds from assets/icon.svg.

Run after editing the SVG, then bump the ?v= number in index.html and the manifest:
uv run --no-project --with playwright --with pillow python scripts/render_icons.py
Uses installed Microsoft Edge.
"""
import io
from pathlib import Path
import struct

from PIL import Image
from playwright.sync_api import sync_playwright

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "main" / "web"
SVG = (ROOT / "assets" / "icon.svg").read_text(encoding="utf-8")
# At tab size the art fills more of the square and the steam is heavier.
SMALL = (SVG.replace('<g id="art">', '<g id="art" transform="translate(256 256) scale(1.25) translate(-267 -261)">')
         .replace('stroke-width="20"', 'stroke-width="30"').replace('stroke-opacity=".8"', 'stroke-opacity="1"'))


def render(page, svg, size):
    page.set_viewport_size({"width": size, "height": size})
    page.set_content(f"<style>body{{margin:0}}svg{{display:block;width:{size}px;height:{size}px}}</style>{svg}")
    image = Image.open(io.BytesIO(page.screenshot())).convert("RGB")
    output = io.BytesIO()
    image.quantize(64, dither=Image.Dither.NONE).save(output, "PNG", optimize=True)
    return output.getvalue()


def ico(images):
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = len(header) + 16 * len(images)
    for size, data in images:
        header += struct.pack("<BBBBHHII", size, size, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    return header + b"".join(data for _, data in images)


with sync_playwright() as playwright:
    browser = playwright.chromium.launch(channel="msedge", headless=True)
    page = browser.new_page()
    for name, size in (("apple-touch-icon", 180), ("icon-192", 192), ("icon-512", 512)):
        (WEB / f"{name}.png").write_bytes(render(page, SVG, size))
    (WEB / "favicon.ico").write_bytes(ico([(size, render(page, SMALL, size)) for size in (16, 32, 48)]))
    browser.close()
