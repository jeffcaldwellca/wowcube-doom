#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Builds and runs the ARM module (build/cube/app_doomcube.bin) in a CPU emulator that plays one module's OS.
usage: cubeemu.py [-j] [--seconds S] [--quarter 0..3] [--ori 0..3] [--mips M] [--shots t,t,..] [--out DIR] ...   (see tools/cubeemu.c)"""
import re, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent; out = root / "build/cube"; uc = next((root / "build/venv").glob("lib/python*/site-packages/unicorn"))
exe = out / "cubeemu"; src = root / "tools/cubeemu.c"
def build():
    api = root / "vendor/wowcube-create/api/include"; h = (api / "oct_app_module.h").read_text()
    body = h[h.index("typedef struct"):h.index("} octAppImports_t;")]
    names = re.findall(r"^\s*[\w\s\*]+?\(\*\s*(\w+)\)\s*\(", re.sub(r"//.*", "", body), re.M)
    spr = ["Frame", "FrameFrom", "FrameTo", "Layer", "Procedural", "Number", "DrawKey", "AgeMark"]
    probe = out / "offs.cpp"; probe.write_text('#define OCT_APP_MODULE\n#include <stddef.h>\n#include "oct_app_module.h"\nvoid f(){\n' +
        "".join(f'asm("@@I {n} %c0"::"i"(offsetof(octAppImports_t,{n})));\n' for n in names) + "".join(f'asm("@@S {n} %c0"::"i"(offsetof(octSprite_t,{n})));\n' for n in spr) +
        "".join(f'asm("@@S EXP_{n} %c0"::"i"(offsetof(octAppExports_t,{n})/4));\n' for n in ("on_pretwisted", "on_twisted", "on_save_synced")) +
        'asm("@@S SIZE %c0"::"i"(sizeof(octSprite_t)));}\n')
    r = subprocess.run(["arm-none-eabi-g++", "-std=c++20", "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16", "-ffreestanding", "-w", f"-I{api}", "-S", probe, "-o", "-"], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stderr[:3000])
    I = re.findall(r"@@I (\w+) #?(\d+)", r.stdout); S = re.findall(r"@@S (\w+) #?(\d+)", r.stdout)
    (out / "offs.h").write_text("static const struct { const char* name; int off; } IMPORTS[] = {" + ",".join(f'{{"{n}",{o}}}' for n, o in I) + "};\n" + "".join(f"#define S_{n} {o}\n" for n, o in S))
    subprocess.run(["clang", "-O2", "-w", f"-I{uc}/include", f"-I{out}", src, f"{uc}/lib/libunicorn.2.dylib", f"-Wl,-rpath,{uc}/lib", "-o", exe], check=True)
if not exe.exists() or exe.stat().st_mtime < src.stat().st_mtime or exe.stat().st_mtime < Path(__file__).stat().st_mtime: build()
ids = dict(re.findall(r"#define (\w+) (\d+)", (root / "app_doomcube/src/app_doomcube_ids.h").read_text()))
nm = {n: int(v, 16) for v, n in re.findall(r"^([0-9a-f]+) \w (\w+)$", subprocess.run(["arm-none-eabi-nm", out / "app_doomcube.elf"], capture_output=True, text=True).stdout, re.M)}
stack = next(v for n, v in nm.items() if "pg_stack" in n and "ok" not in n)
sys.exit(subprocess.run([exe, out / "app_doomcube.bin", out / "image.bin", ids["BMP_PAGE0"], hex(stack), hex(nm["__bss_start__"]), hex(nm["__bss_end__"]), *sys.argv[1:]]).returncode)
