"""Compile firmware sources that run on the development machine."""
import os
from pathlib import Path
import shutil
import subprocess


def compile_host(directory, name, sources, includes):
    binary = Path(directory) / (name + (".exe" if os.name == "nt" else ""))
    compiler = shutil.which("g++") or shutil.which("clang++")
    if compiler:
        args = [compiler, "-std=c++11", *(f"-I{path}" for path in includes), *sources, "-o", binary]
    elif shutil.which("cl"):
        args = ["cl", "/nologo", "/EHsc", "/UNDEBUG", *(f"/I{path}" for path in includes),
                *sources, f"/Fe:{binary}"]
    else:
        raise RuntimeError("Install a native C++ compiler (g++, clang++, or MSVC) to run firmware tests.")
    subprocess.run(args, cwd=directory, check=True)
    return binary
