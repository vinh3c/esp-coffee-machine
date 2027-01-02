"""Draw the pixel-art app icon and write every file the firmware embeds.

After editing the art, bump the ?v= number in index.html and the manifest, then run:
uv run python scripts/render_icons.py
"""
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
WEB = ROOT / "web" / "public"
# Background, phosphor green, dark green, blood red.
COLORS = ["#030a05", "#33ff66", "#0f7a35", "#ff3347"]


def grid(size, *boxes):
    """Cells of a square grid, painted by (color, x, y, width, height) boxes."""
    cells = [[0] * size for _ in range(size)]
    for color, x, y, width, height in boxes:
        for row in cells[y:y + height]:
            row[x:x + width] = [color] * width
    return cells


def steam(x, top, bottom, width):
    """A column that steps sideways every two rows, like notes on a piano roll."""
    return [(1, x + (bottom - y) // 2 % 2, y, width, 1) for y in range(top, bottom + 1)]


# 32 x 32, kept inside the maskable safe circle.
LARGE = grid(32,
    *steam(10, 7, 11, 2), *steam(14, 4, 11, 2), *steam(18, 6, 11, 2),
    (1, 8, 13, 13, 9), (1, 9, 22, 11, 1), (1, 10, 23, 9, 1),     # cup
    (2, 9, 14, 11, 1), (2, 19, 15, 2, 7), (2, 18, 22, 2, 1),     # coffee and shade
    (1, 21, 16, 3, 1), (1, 23, 17, 2, 3), (1, 21, 20, 3, 1),     # handle
    (1, 9, 25, 11, 1), (2, 11, 26, 7, 1),                        # saucer
    (3, 11, 13, 3, 1), (3, 11, 14, 2, 1), (3, 11, 15, 1, 3), (3, 11, 18, 2, 2))
# 16 x 16 for browser tabs: the same cup with fewer details.
SMALL = grid(16,
    *steam(4, 1, 5, 1), *steam(8, 1, 5, 1),
    (1, 2, 7, 10, 6), (1, 3, 13, 8, 1), (2, 10, 8, 2, 5),
    (1, 12, 8, 2, 1), (1, 13, 9, 2, 2), (1, 12, 11, 2, 1),
    (3, 4, 7, 2, 1), (3, 4, 8, 1, 3))


def png(cells, size):
    """Nearest-neighbor at a whole scale, centered on background, so edges stay sharp."""
    scale = size // len(cells)
    margin = (size - scale * len(cells)) // 2

    def cell(x, y):
        x, y = (x - margin) // scale, (y - margin) // scale
        return cells[y][x] if 0 <= x < len(cells) and 0 <= y < len(cells) else 0

    rows = b"".join(b"\0" + bytes(cell(x, y) for x in range(size)) for y in range(size))
    palette = bytes.fromhex("".join(color[1:] for color in COLORS))

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", size, size, 8, 3, 0, 0, 0))
            + chunk(b"PLTE", palette) + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def ico(sizes):
    images = [(size, png(SMALL, size)) for size in sizes]
    header = struct.pack("<HHH", 0, 1, len(images))
    offset = len(header) + 16 * len(images)
    for size, data in images:
        header += struct.pack("<BBBBHHII", size, size, 0, 0, 1, 8, len(data), offset)
        offset += len(data)
    return header + b"".join(data for _, data in images)


def svg(cells):
    paths = "".join(
        f'<path fill="{color}" d="' + "".join(f"M{x} {y}h1v1h-1z" for y, row in enumerate(cells)
                                               for x, cell in enumerate(row) if cell == index) + '"/>\n'
        for index, color in enumerate(COLORS) if index)
    size = len(cells)
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {size} {size}" shape-rendering="crispEdges">\n'
            f'<rect width="{size}" height="{size}" fill="{COLORS[0]}"/>\n{paths}</svg>\n')


if __name__ == "__main__":
    (ROOT / "assets" / "icon.svg").write_text(svg(LARGE), encoding="utf-8", newline="\n")
    for name, size in (("apple-touch-icon", 180), ("icon-192", 192), ("icon-512", 512)):
        (WEB / f"{name}.png").write_bytes(png(LARGE, size))
    (WEB / "favicon.ico").write_bytes(ico((16, 32, 48)))
