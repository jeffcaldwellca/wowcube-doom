#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-2.0-or-later
# Builds the DMC100-Doom host engine on macOS in build/dmc (a clone of vendor/dmc100-doom whose converter has run),
# with a binary trace of every storage read (env DMC_TRACE). usage: tools/hostbuild.sh [RC_SETS, default 32]
set -euo pipefail
cd "$(dirname "$0")/../build/dmc"
export PATH="${LLVM_BIN:-/opt/homebrew/opt/llvm/bin}:$PATH"
SETS=${1:-32}; O=build/hosttrace-$SETS; mkdir -p "$O"
python3 - <<'P'
def patch(p, pairs):
    s = open(p).read()
    for a, b in pairs:
        if b in s: continue
        assert s.count(a) == 1, (p, a, s.count(a)); s = s.replace(a, b)
    open(p, "w").write(s)
patch("port/data/cache.h", [("#define RC_SETS 32\n", "#ifndef RC_SETS\n#define RC_SETS 32\n#endif\n")])
# trace records, little endian: u32 offset, u16 length, u8 kind (0 tic 1 frame 2 ui, 16 + kind = end of it), u8 flags
patch("host/stats.c", [
 ("void img_stat_hook(uint32_t loff, uint32_t n, uint32_t tx)\n{\n", """static FILE *rd_trace;
static void trace_put(uint32_t off, uint32_t n, int kind, int flags)
{
    static int tried;
    if (!tried) { tried = 1; const char *p = getenv("DMC_TRACE"); if (p) rd_trace = fopen(p, "wb"); }
    if (!rd_trace) return;
    while (n > 65535) { uint32_t o[2] = { off, 65535u | (uint32_t)kind << 16 | (uint32_t)flags << 24 }; fwrite(o, 8, 1, rd_trace); off += 65535; n -= 65535; }
    uint32_t r[2] = { off, n | (uint32_t)kind << 16 | (uint32_t)flags << 24 };
    fwrite(r, 8, 1, rd_trace);
}

void img_stat_hook(uint32_t loff, uint32_t n, uint32_t tx)
{
    if (ctx >= 0)
        trace_put(loff, n, ctx, 0);
"""),
 ("    HS_Pause(c);\n    if (out)\n        fprintf(out, \"%c", "    HS_Pause(c);\n    trace_put((uint32_t)tic, 0, 16 + c, flags);\n    if (out)\n        fprintf(out, \"%c"),
])
# env DMC_CHAIN: prints the game state hash of port/cube/glue.c (chain) after every tic
patch("host/stats.c", [("    trace_put((uint32_t)tic, 0, 16 + c, flags);\n", """    trace_put((uint32_t)tic, 0, 16 + c, flags);
    if (c == 0 && getenv("DMC_CHAIN")) {
        extern int prndindex; static uint32_t h = 2166136261u, k; const mobj_t *mo = players[0].mo;
        if (mo) {
            uint32_t v[6] = { mo->x, mo->y, mo->z, mo->angle, players[0].health, prndindex };
            for (int i = 0; i < 6; i++) h = (h ^ v[i]) * 16777619u;
            fprintf(stderr, "chain %u %u\\n", ++k, h);
        }
    }
""")])
# env DMC_X0, DMC_X1: only the view columns a module shows (host measurement), the rest is culled in the BSP and not drawn
patch("engine/r_bsp.c", [("void R_ClearClipSegs (void)\n{\n", """#include <stdlib.h>
int r_half (int hi)
{
    static int x[2] = { -1, -1 };
    if (x[0] < 0) { const char *a = getenv ("DMC_X0"), *b = getenv ("DMC_X1"); x[0] = a ? atoi (a) : 0; x[1] = b ? atoi (b) : 9999; }
    return x[hi];
}
void R_ClearClipSegs (void)
{
"""), ("solidsegs[0].last = -1;", "solidsegs[0].last = r_half (0) - 1;"), ("solidsegs[1].first = viewwidth;", "solidsegs[1].first = viewwidth < r_half (1) ? viewwidth : r_half (1);")])
patch("port/render/r_frame.c", [("        R_DrawStrip(s0, s1);\n", "        extern int r_half(int);\n        if (s1 > r_half(0) && s0 < r_half(1))\n            R_DrawStrip(s0, s1);\n")])
s = open("host/stats.c").read()
if "#include <stdlib.h>" not in s: open("host/stats.c", "w").write(s.replace("#include <stdio.h>", "#include <stdio.h>\n#include <stdlib.h>", 1))
P
F="-O2 -w -fwrapv -fsigned-char -std=gnu11 -Iengine -Iport/data -Iport/render -Iport/obj -Iport/math -Iplatform -Iport/game -Iport/ovl -Igen -Ihost -Ioracle -Itests/lockstep -DDMC_STATS -DDMC_RSTATS -DDMC_HOST -DR_FRAME_HOST=196608 -DPLAT_HOST -DRC_SETS=$SETS"
ls engine/*.c port/data/*.c port/render/*.c port/math/trig.c port/obj/*.c host/{main_host,nor_file,stats,i_video_host}.c oracle/png.c \
   tests/lockstep/{hash,play,keys}.c port/game/{i_input,fe_glue,l_menu,l_wi,l_finale,l_save,g_save}.c port/ovl/{ovl,ovl_file}.c \
   gen/{info,colormap,trig_tables,view}.c | grep -vE 'engine/(w_wad|w_file)\.c' > "$O/src.txt"
< "$O/src.txt" xargs -P 8 -I{} sh -c 'o=$1/$(echo "$2" | tr / _).o; clang $3 -c "$2" -o "$o" || { echo "FAILED $2"; exit 255; }' _ "$O" {} "$F"
# ld --wrap by hand: where f is undefined it becomes __wrap_f, and __real_f becomes f
W="G_Ticker G_BuildTiccmd R_RenderPlayerView P_PlayerThink G_ExitLevel G_SecretExitLevel I_StartTic TryRunTics nor_erase nor_program"
for o in "$O"/*.o; do
    u=" $(llvm-nm -u "$o" | awk '{print $NF}' | tr '\n' ' ') "; : > "$O/map"
    for f in $W; do
        case "$u" in *" _$f "*) echo "_$f ___wrap_$f" >> "$O/map";; esac
        case "$u" in *" ___real_$f "*) echo "___real_$f _$f" >> "$O/map";; esac
    done
    [ -s "$O/map" ] && llvm-objcopy --redefine-syms="$O/map" "$o"
done
# overlays the host does not have are weak references (NULL), which ld for macOS wants listed
U=$(llvm-nm -u "$O/port_ovl_ovl.c.o" | awk '{print $NF}' | grep -E '^_ovl_(tab|cnt)_' | sort -u | sed 's/^/-Wl,-U,/')
clang -o "$O/dmcdoom" "$O"/*.o -lm $U
[ -f build/nor/E1.img ] || { mkdir -p build/nor; python3 -I tests/host/mknor.py build/packs/E1 build/nor/E1.img; }
echo "OK $O/dmcdoom"
