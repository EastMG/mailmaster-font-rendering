#!/usr/bin/env python3
"""Build MailMaster Font Rendering with the Windhawk 1.7.3 bundled clang.

Usage (from any directory, on Windows with Windhawk installed):
    python scripts/build_mod.py [path-to-Windhawk]

No Python packages are required. Output is written to build/ next to dist/.
"""
from __future__ import annotations

from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
SOURCE = ROOT / "mods" / "mailmaster-font-rendering.wh.cpp"
OUT_DIR = ROOT / "build"
OUT = OUT_DIR / "local@mailmaster-font-rendering_1.1.0_240003.dll"


def main() -> int:
    windhawk = Path(sys.argv[1]) if len(sys.argv) > 1 else Path(r"C:\Program Files\Windhawk")
    compiler = windhawk / "Compiler"
    engine = windhawk / "Engine" / "1.7.3"
    clang = compiler / "bin" / "clang++.exe"
    lib = engine / "32" / "windhawk.lib"
    for required in (clang, lib, SOURCE):
        if not required.is_file():
            print(f"missing required file: {required}", file=sys.stderr)
            return 2
    OUT_DIR.mkdir(exist_ok=True)
    args = [
        "-std=c++23", "-O2", "-shared", "-DUNICODE", "-D_UNICODE",
        "-DWINVER=0x0A00", "-D_WIN32_WINNT=0x0A00", "-D_WIN32_IE=0x0A00",
        "-DNTDDI_VERSION=0x0A000008", "-D__USE_MINGW_ANSI_STDIO=0", "-DWH_MOD",
        '-DWH_MOD_ID=L"local@mailmaster-font-rendering"',
        '-DWH_MOD_VERSION=L"1.1.0"',
        str(lib),
        "-x", "c++", "-", "-include", "windhawk_api.h",
        "-target", "i686-w64-windows-gnu", "-Wl,--export-all-symbols",
        "-o", str(OUT), "-lkernel32", "-luser32", "-Wl,--strip-all",
    ]
    result = subprocess.run(
        [str(clang), *args], cwd=compiler, input=SOURCE.read_bytes(), capture_output=True
    )
    sys.stdout.buffer.write(result.stdout)
    sys.stderr.buffer.write(result.stderr)
    print(f"exit={result.returncode} output={OUT} size={OUT.stat().st_size if OUT.exists() else 0}")
    return result.returncode


if __name__ == "__main__":
    raise SystemExit(main())
