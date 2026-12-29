#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Links engine.a (tools/buildengine.py) with the app into build/cube/app_doomcube.{elf,bin} and dist/doom_cube.oct.
The page cache gets all the memory the code leaves. usage: buildcube.py [--spare BYTES] [-D NAME=V] [--no-oct]"""
import argparse, re, shutil, subprocess, sys
from pathlib import Path
root = Path(__file__).resolve().parent.parent; kit = root / "vendor/wowcube-create"; app = root / "app_doomcube"; out = root / "build/cube"
ap = argparse.ArgumentParser(); ap.add_argument("--spare", type=int, default=512); ap.add_argument("--no-oct", action="store_true"); ap.add_argument("-D", action="append", default=[])
a = ap.parse_args()
cpu = "-mcpu=cortex-m4 -mthumb -mfloat-abi=hard -mfpu=fpv4-sp-d16".split()
cxx = cpu + """-std=c++20 -Os -Wall -Werror=float-conversion -Werror=double-promotion -Werror -ffreestanding -fno-builtin -fsingle-precision-constant
 -fmerge-all-constants -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-threadsafe-statics -fno-use-cxa-atexit -g -DOCT_APP_MODULE""".split()
def run(c): 
    r = subprocess.run([str(x) for x in c], capture_output=True, text=True)
    if r.returncode: sys.exit((r.stdout + r.stderr)[-5000:])
    return r.stdout
def link(pages):
    o = out / "app_module.o"; elf = out / "app_doomcube.elf"
    run(["arm-none-eabi-g++", *cxx, f"-DPG_PAGES={pages}", *(f"-D{d}" for d in a.D), f"-I{app / 'src'}", f"-I{root / 'port/cube'}", f"-I{kit / 'api/include'}", "-c", kit / "api/apps/src/app_module.cpp", "-o", o])
    run(["arm-none-eabi-g++", *cpu, "-T", kit / "api/apps/src/app_module.ld", "-nostdlib", "-nostartfiles", "-Wl,--no-warn-rwx-segments", "-Wl,--build-id", "-Wl,--gc-sections", "-Wl,-u,cube_mem",
         f"-Wl,-Map={out / 'app_doomcube.map'}", o, out / "engine.a", "-lgcc", "-o", elf])
    return elf, int(re.search(r"([0-9a-f]+) \w+ _end\n", run(["arm-none-eabi-nm", elf])).group(1), 16) - 0x103C0000
_, base = link(16); free = 256 * 1024 - base - a.spare; pages = min(254, 16 + free // (1024 + 6))
elf, used = link(pages); bin_ = out / "app_doomcube.bin"
run(["arm-none-eabi-objcopy", "-O", "binary", "-R", ".note.gnu.build-id", elf, bin_])
print(run(["arm-none-eabi-size", elf]).splitlines()[1].split()[:3], "text data bss;", f"cache {pages} pages, {256 * 1024 - used} bytes free")
if not a.no_oct:
    (app / "out").mkdir(exist_ok=True)
    for x in (elf, bin_): shutil.copy(x, app / "out" / x.name)
    py = sys.executable; oct_ = root / "dist/doom_cube.oct"
    oct_.parent.mkdir(exist_ok=True)
    print(run([py, kit / "scripts/pack_beta.py", "--build-oct", "--app-dir", app, "--code", app / "out/app_doomcube.bin", "--out", oct_])[-300:])
    print(run([py, kit / "scripts/pack_beta.py", "--verify-oct", oct_, "--app-dir", app, "--code", app / "out/app_doomcube.bin"])[-900:])
    want = int(re.search(r"sizeof\(syncRecord_t\) == (\d+),", (app / "src/app_save.h").read_text()).group(1)); got = int.from_bytes(oct_.read_bytes()[184:188], "little")
    if want != got: sys.exit(f"the pack declares a save area of {got} bytes, the app needs {want}")
    print("save area", got, "bytes")
