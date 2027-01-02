"""Join the files of main/web into what the firmware embeds.

Run by the firmware build: python scripts/build_web.py <output folder>
Our own style and scripts go inside the page, so a browser can never combine a
page with the script of another firmware. Vue changes rarely: it stays a file of
its own, compressed, that browsers keep. Nothing is transformed.
"""
import gzip
from pathlib import Path
import re
import sys


WEB = Path(__file__).resolve().parents[1] / "main" / "web"
STYLE = re.compile(r'<link rel="stylesheet" href="([\w-]+\.css)">')
SCRIPT = re.compile(r'<script src="([\w-]+\.js)"></script>')
LIBRARY = re.compile(r'<script src="/vue\.js\?v=([\d.]+)"></script>')


def read(name):
    return (WEB / name).read_text(encoding="utf-8").strip("\n")


def script(match):
    text = read(match[1])
    if "</script" in text:
        raise ValueError(f"{match[1]} must not contain </script")
    return f"<script>\n{text}\n</script>"


def page():
    """The page with its markers, which the firmware fills in."""
    return SCRIPT.sub(script, STYLE.sub(lambda match: f"<style>\n{read(match[1])}\n</style>", read("index.html"))) + "\n"


def library():
    """Vue, in the version that the page asks for."""
    version = LIBRARY.search(read("index.html"))[1]
    return (WEB / "vendor" / f"vue-{version}" / "vue.global.prod.js").read_bytes()


def build(output):
    output = Path(output)
    output.mkdir(parents=True, exist_ok=True)
    (output / "index.html").write_bytes(page().encode())
    # A fixed time keeps firmware builds reproducible.
    (output / "vue.js.gz").write_bytes(gzip.compress(library(), 9, mtime=0))


if __name__ == "__main__":
    build(sys.argv[1])
