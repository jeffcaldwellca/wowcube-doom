#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Compiles the Doom engine for the cube: build/cube/engine.a. usage: buildengine.py [-O Oz|Os|O2] [--arena N]
Sources: vendor/dmc100-doom (copied and patched here), generated tables of the converter (build/dmc/gen)."""
import argparse, os, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
root = Path(__file__).resolve().parent.parent
ap = argparse.ArgumentParser(); ap.add_argument("-O", default="Oz"); ap.add_argument("--arena", type=int, default=10240); ap.add_argument("--fast", default=""); ap.add_argument("--lib", default=""); ap.add_argument("--mac", action="store_true", help="for this Mac: build/cube/mac/engine.dylib"); ap.add_argument("-D", action="append", default=[])
a = ap.parse_args()
llvm = Path(os.environ.get("LLVM_BIN", "/opt/homebrew/opt/llvm/bin")); out = root / "build/cube"; src = out / ("mac/src" if a.mac else "src" + a.lib)
shutil.rmtree(src, ignore_errors=True)
for d in ("engine", "port", "platform"): shutil.copytree(root / "vendor/dmc100-doom" / d, src / d)
shutil.copytree(root / "build/dmc/gen", src / "gen"); shutil.copytree(root / "port/cube", src / "cube")
def patch(p, pairs):
    f = src / p; s = f.read_text()
    for x, y in pairs: assert s.count(x) == 1, (p, x, s.count(x)); s = s.replace(x, y)
    f.write_text(s)
# only the view columns this module shows
patch("engine/r_bsp.c", [("void R_ClearClipSegs (void)\n{\n", "int r_half (int hi);\nvoid R_ClearClipSegs (void)\n{\n"),
    ("solidsegs[0].last = -1;", "solidsegs[0].last = r_half (0) - 1;"), ("solidsegs[1].first = viewwidth;", "solidsegs[1].first = r_half (1);")])
patch("port/render/r_frame.c", [("        R_DrawStrip(s0, s1);\n", "        extern int r_half(int);\n        if (s1 > r_half(0) && s0 < r_half(1))\n            R_DrawStrip(s0, s1);\n")])
# the level arena is an array of port/cube/glue.c, and the upper modules do not show the status band
patch("port/obj/things.h", [("extern byte\t\t__ram_end[];\n#define O_ARENA_END\t__ram_end\n", "extern byte\t\tcube_arena[];\n#define O_ARENA_END\t(cube_arena + CUBE_ARENA)\n")])
patch("port/render/r_band.c", [("void R_BandFlush(int hud, int bar)\n{\n", "int r_noband(void);\nvoid R_BandFlush(int hud, int bar)\n{\n    if (r_noband())\n        return;\n")])
t = (src / "platform/text.c").read_text(); f = t[t.index("int plat_vfmt("):t.index("int plat_fmt(")]
(src / "cube/vfmt.c").write_text("#include <stdarg.h>\n#include <stdint.h>\n" + f)
skip = {"am_map", "z_zone", "m_argv", "w_wad", "w_file", "wi_stuff", "f_finale", "m_menu", "d_event"}
files = [f for f in sorted((src / "engine").glob("*.c")) if f.stem not in skip] + [src / "engine/d_event.c", src / "platform/rt.c", src / "port/math/trig.c", src / "port/game/libc_dmc.c", src / "cube/glue.c", src / "cube/state.c", src / "cube/mem.c", src / "cube/vfmt.c", src / "platform/font8x8.c"]
files += [src / f"port/data/{n}.c" for n in ("cache", "rec", "fetch")] + sorted((src / "port/render").glob("*.c")) + sorted((src / "port/obj").glob("*.c"))
files += [src / f"gen/{n}.c" for n in ("info", "colormap", "trig_tables", "view")]
inc = [f"-I{src / d}" for d in ("engine/stub/include", "engine", "port/data", "port/render", "port/obj", "port/math", "platform", "port/game", "port/ovl", "gen", "cube")]
base = ["--target=thumbv7em-none-eabi", "-mcpu=cortex-m4", "-mthumb", "-mfloat-abi=hard", "-mfpu=fpv4-sp-d16", "-ffunction-sections", "-fdata-sections",
        "-ffreestanding", "-fno-common", "-fwrapv", "-fsigned-char", "-std=gnu11", "-w", "-DDMC_FW", "-DDMC_SINE_L1", "-DR_FRAME_HOST=15216", f"-DCUBE_ARENA={a.arena}"] + [f"-D{d}" for d in a.D]
if a.mac:                                 # 64-bit pointers: larger tables than on the cube
    base = ["-g", "-fwrapv", "-fsigned-char", "-std=gnu11", "-w", "-fPIC", "-DDMC_FW", "-DDMC_SINE_L1", "-DR_FRAME_HOST=196608", "-DCUBE_ARENA=65536"] + [f"-D{d}" for d in a.D]; a.O = "O2"
    files = [f for f in files if f.stem not in ("rt", "libc_dmc", "vfmt", "mem")]
    inc = [i for i in inc if "stub/include" not in i]
objd = out / ("mac/obj" if a.mac else "obj" + a.lib); shutil.rmtree(objd, ignore_errors=True); objd.mkdir(parents=True)
FAST = {"r_inner", "mem"} | set(a.fast.split(","))   # by the profile (cubeemu.py --hot); every KB of code is a page of cache less
def cc(f):
    opt = "-O2" if f.stem in FAST else f"-{a.O}"; o = objd / (f.relative_to(src).as_posix().replace("/", "_") + ".o")
    x = [*base, opt] + (["-fno-unroll-loops"] if f.stem == "r_inner" else []) + (["-fno-builtin"] if f.stem in ("rt", "mem") else [])
    r = subprocess.run(["clang" if a.mac else llvm / "clang", *x, *inc, "-c", f, "-o", o], capture_output=True, text=True)
    return o, r.returncode, r.stderr
with ThreadPoolExecutor(os.cpu_count()) as ex: res = list(ex.map(cc, files))
bad = [e for _, c, e in res if c]
if bad: sys.exit("\n".join(bad)[:6000])
if a.mac:
    subprocess.run(["clang", "-dynamiclib", "-install_name", str(out / "mac/engine.dylib"), "-o", out / "mac/engine.dylib", *(o for o, _, _ in res)], check=True); print("engine.dylib:", len(res), "objects"); sys.exit()
lib = out / f"engine{a.lib}.a"; lib.unlink(missing_ok=True)
subprocess.run([llvm / "llvm-ar", "rcs", lib, *(o for o, _, _ in res)], check=True)
print("engine.a:", len(res), "objects")
