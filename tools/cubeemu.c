// SPDX-License-Identifier: GPL-2.0-or-later
// One WOWCube module for the Doom app: runs the ARM code in Unicorn and plays the OS (imports, ticks, redraws).
// Time is virtual: instructions / MIPS + the redraw and page costs measured on the cube (docs/notes.md).
#include <unicorn/unicorn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "offs.h"
#define APP 0x103C0000u
#define TRAP 0x20000000u
#define BACK 0x20100000u
#define OSSP 0x20210000u
#define RET (TRAP + 0x8000u)
#define NI ((int)(sizeof(IMPORTS) / sizeof(IMPORTS[0])))
static uc_engine* uc;
static uint8_t *image; static long image_n; static int page0;
static uint32_t pool, cap, nspr, exports[32];
static uint64_t insn, insn_total; static double now;       // seconds
static int quarter, ori, pages_drawn, unknown_calls[256];
static double mips = 72, t_redraw = 16.8e-3, t_link = 0.165e-3;
static uint16_t back[14400], side[14400];                 // side: the text on the last side display drawn
static int top, turn; static float gx, gy;               // the tilt this tick, in the face's own x and y
static int (*script)[3]; static int script_n, tick_no, script_at = -1;
static float untilt(int v) { double t = (abs(v) + 0.5) / 100, a = (-0.4 + sqrt(0.16 + 2.4 * t)) / 1.2; return v ? (float)((v < 0 ? -1 : 1) * (0.07 + a * 0.35)) : 0; }
static uint32_t reg(int r) { uint32_t v; uc_reg_read(uc, r, &v); return v; }
static void setreg(int r, uint32_t v) { uc_reg_write(uc, r, &v); }
static uint32_t rd32(uint32_t a) { uint32_t v = 0; uc_mem_read(uc, a, &v, 4); return v; }
static uint32_t rdn(uint32_t a, int n) { uint32_t v = 0; uc_mem_read(uc, a, &v, n); return v; }
static void wr(uint32_t a, uint32_t v, int n) { uc_mem_write(uc, a, &v, n); }
static uint32_t* hot;                                     // --hot FILE: instructions per address, for a profile by function
static void on_block(uc_engine* u, uint64_t a, uint32_t size, void* d) { if (a >= APP) { insn += (size * 2 + 4) / 5; if (hot && a < APP + 0x40000) hot[(a - APP) >> 1] += (size * 2 + 4) / 5; } }   // 2.5 bytes per instruction
static const char* str(uint32_t a, char* b, int n) { for (int i = 0; i < n - 1; i++) { uc_mem_read(uc, a + i, b + i, 1); if (!b[i]) return b; } b[n - 1] = 0; return b; }
static uint8_t card[1 << 15]; static double sync_done; static int bottom, sounds; static int twist, twid = 3, level; static const char *copy_out, *copy_in;   // the save area; --twist: a twist at that tick of the script
static void on_trap(uc_engine* u, uint64_t a, uint32_t size, void* d) {
    if (a == RET) { uc_emu_stop(u); return; }
    int i = (int)(a - TRAP) / 4; if (i >= NI) { fprintf(stderr, "bad trap\n"); exit(2); }
    const char* n = IMPORTS[i].name; uint32_t r0 = reg(UC_ARM_REG_R0), ret = 0;
    if (!strcmp(n, "restart")) { pool = r0; cap = reg(UC_ARM_REG_R1); if (reg(UC_ARM_REG_R2) != S_SIZE) { fprintf(stderr, "sprite size\n"); exit(2); } nspr = 1; ret = 1; }
    else if (!strcmp(n, "add")) {
        // add(layer, twistable, plane, float x, float y, a, loop, bmpfrom, bmpto, framelen): x, y in s0, s1
        uint32_t sp = reg(UC_ARM_REG_SP), s = pool + nspr * S_SIZE, from = rd32(sp + 4);
        if (nspr >= cap) { fprintf(stderr, "pool full\n"); exit(2); }
        wr(s + S_Layer, r0, 1); wr(s + S_Frame, from, 2); wr(s + S_FrameFrom, from, 2); wr(s + S_FrameTo, from, 2); ret = nspr++;
    } else if (!strcmp(n, "screen_quad")) { static const int side[6][2] = {{1, 2}, {0, 2}, {0, 1}, {0, 2}, {0, 1}, {1, 2}}; ret = (uint32_t)(r0 == 0 ? (bottom ? (top == 0 ? 5 : top == 5 ? 0 : ((top + 1) & 3) + 1) : top) * 4 + quarter : side[top][r0 - 1] * 4); }   // two faces that touch it
    else if (!strcmp(n, "tm_top_side")) ret = top;
    else if (!strcmp(n, "tm_face_up")) ret = (int)r0 == top ? turn * 90 : 0;
    else if (!strncmp(n, "tm_gravity_", 11)) {
        float g = n[11] == 'n' ? ((int)r0 == top ? -0.9f : 0.f) : n[11] == 'x' ? gx : gy; uc_reg_write(uc, UC_ARM_REG_S0, &g); return; }
    else if (!strcmp(n, "calendar_time")) ret = 1800000000u + (uint32_t)now;
    else if (!strcmp(n, "trace")) {
        char f[256], s[128]; str(reg(UC_ARM_REG_R1), f, 256); uint32_t sp = reg(UC_ARM_REG_SP); int k = 0;
        printf("[%6.2f] ", now);
        for (char* p = f; *p; p++) { if (*p != '%') { putchar(*p); continue; } char c = 0; int w = 0; for (p++; strchr("0123456789", *p); p++) w = 1; c = *p;
            uint32_t v = k < 2 ? reg(UC_ARM_REG_R2 + k) : rd32(sp + 4 * (k - 2)); k++; if (c == 's') printf("%s", str(v, s, 128)); else printf(c == 'x' ? (w ? "%08x" : "%x") : c == 'd' ? "%d" : "%u", v); }
    }
    else if (!strcmp(n, "snd_play")) { ret = 1; sounds++; }
    else if (!strcmp(n, "save_write")) { uc_mem_read(uc, r0, card + reg(UC_ARM_REG_R1), reg(UC_ARM_REG_R2)); if (copy_out) { FILE* g = fopen(copy_out, "wb"); fwrite(card, 1, sizeof(card), g); fclose(g); copy_out = 0; } }
    else if (!strcmp(n, "save_read")) { ret = reg(UC_ARM_REG_R2); uc_mem_write(uc, r0, card + reg(UC_ARM_REG_R1), ret); }
    else if (!strcmp(n, "save_sync")) { sync_done = now + 0.3; if (copy_in && script_at >= 0) { FILE* g = fopen(copy_in, "rb"); if (!g || fread(card, 1, sizeof(card), g) != sizeof(card)) { fprintf(stderr, "no copy\n"); exit(2); } fclose(g); } }
    else unknown_calls[i]++;
    setreg(UC_ARM_REG_R0, ret);
}
static int bad_mem(uc_engine* u, uc_mem_type t, uint64_t a, int n, int64_t v, void* d) {
    fprintf(stderr, "[%.2f] BAD MEMORY type %d address %08llx pc %08x lr %08x sp %08x\n", now, t, a, reg(UC_ARM_REG_PC), reg(UC_ARM_REG_LR), reg(UC_ARM_REG_SP)); return 0; }
static void call(uint32_t fn) {
    if (!fn) return;
    setreg(UC_ARM_REG_LR, RET | 1); insn = 0;
    uc_err e = uc_emu_start(uc, fn | 1, 0, 0, 0);
    if (e) { fprintf(stderr, "[%.2f] EMU %s pc %08x lr %08x\n", now, uc_strerror(e), reg(UC_ARM_REG_PC), reg(UC_ARM_REG_LR)); exit(3); }
    insn_total += insn; now += insn / (mips * 1e6);
}
static int src(int o, int w, int h, int r, int c) { int x0 = (120 - w) / 2, y0 = (120 - h) / 2, y, x;
    switch (o) { case 0: y = y0 + r; x = x0 + c; break; case 1: y = x0 + c; x = y0 + h - 1 - r; break; case 2: y = y0 + h - 1 - r; x = x0 + w - 1 - c; break; default: y = x0 + w - 1 - c; x = y0 + r; }
    return y * 120 + x; }
static void draw_reader(uint32_t idx) { uint32_t z = 0; setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, BACK); setreg(UC_ARM_REG_R1, idx); setreg(UC_ARM_REG_R2, 0); setreg(UC_ARM_REG_R3, 0); wr(OSSP, z, 4); call(exports[10]); }
static void save(const char* dir, const char* name, int o) {
    char p[600]; snprintf(p, 600, "%s/%s.ppm", dir, name); FILE* f = fopen(p, "wb"); if (!f) return; fprintf(f, "P6 120 120 255\n");
    for (int r = 0; r < 120; r++) for (int c = 0; c < 120; c++) { uint16_t v = back[src(o, 120, 120, r, c)]; uint8_t q[3] = {(v >> 11) << 3, ((v >> 5) & 63) << 2, (v & 31) << 3}; fwrite(q, 3, 1, f); } fclose(f); }
int main(int c, char** v) {
    double seconds = 30, shots[256]; int nshots = 0, shot = 0; const char* dir = "."; int log = 0; const char* hotf = 0;
    FILE* f = fopen(v[2], "rb"); fseek(f, 0, 2); image_n = ftell(f); rewind(f); image = malloc(image_n); fread(image, 1, image_n, f); fclose(f);
    page0 = atoi(v[3]); uint32_t stack = strtoul(v[4], 0, 16), bs = strtoul(v[5], 0, 16), be = strtoul(v[6], 0, 16); int until_done = 0;
    for (int i = 7; i < c; i++) {
        if (!strcmp(v[i], "--seconds")) seconds = atof(v[++i]); else if (!strcmp(v[i], "--quarter")) quarter = atoi(v[++i]); else if (!strcmp(v[i], "--ori")) ori = atoi(v[++i]);
        else if (!strcmp(v[i], "--mips")) mips = atof(v[++i]); else if (!strcmp(v[i], "--out")) dir = v[++i]; else if (!strcmp(v[i], "--top")) top = atoi(v[++i]); else if (!strcmp(v[i], "--turn")) turn = atoi(v[++i]);
        else if (!strcmp(v[i], "--card")) { FILE* g = fopen(v[++i], "rb"); if (!g || fread(card, 1, sizeof(card), g) != sizeof(card)) return 1; fclose(g); }     // as the last run (--copy-out) left it
        else if (!strcmp(v[i], "--level")) level = atoi(v[++i]) - 1;      // chosen with twists of the bottom, for top 0
        else if (!strcmp(v[i], "--script")) { FILE* g = fopen(v[++i], "r"); script = malloc(12 * 100000); while (fscanf(g, "%d %d %d", script[script_n], script[script_n] + 1, script[script_n] + 2) == 3) script_n++; fclose(g); }
        else if (!strcmp(v[i], "--bottom")) bottom = 1; else if (!strcmp(v[i], "--twist")) twist = atoi(v[++i]); else if (!strcmp(v[i], "--twid")) twid = atoi(v[++i]); else if (!strcmp(v[i], "--copy-out")) copy_out = v[++i]; else if (!strcmp(v[i], "--copy-in")) copy_in = v[++i];
        else if (!strcmp(v[i], "--hot")) { hotf = v[++i]; hot = calloc(0x20000, 4); } else if (!strcmp(v[i], "--log")) log = 1; else if (!strcmp(v[i], "--free")) t_redraw = t_link = 0;
        else if (!strcmp(v[i], "--shots")) { for (char* p = strtok(v[++i], ","); p && nshots < 256; p = strtok(0, ",")) shots[nshots++] = atof(p); } else { fprintf(stderr, "? %s\n", v[i]); return 1; } }
    uint8_t* app = calloc(1, 0x40000); f = fopen(v[1], "rb"); long n = fread(app, 1, 0x40000, f); fclose(f);
    for (uint32_t a = bs - APP; a < 0x40000; a++) app[a] = 0xA5;                              // memory is not clean on the cube
    if (uc_open(UC_ARCH_ARM, UC_MODE_THUMB | UC_MODE_MCLASS, &uc)) return 1; uc_ctl_set_cpu_model(uc, UC_CPU_ARM_CORTEX_M4);
    uc_mem_map(uc, APP, 0x40000, UC_PROT_ALL); uc_mem_write(uc, APP, app, 0x40000); uc_mem_map(uc, TRAP, 0x10000, UC_PROT_ALL); uc_mem_map(uc, BACK, 0x8000, UC_PROT_ALL); uc_mem_map(uc, OSSP - 0x10000, 0x11000, UC_PROT_ALL);
    uint32_t cp = 0; uc_reg_read(uc, UC_ARM_REG_FPEXC, &cp); cp |= 0x40000000; uc_reg_write(uc, UC_ARM_REG_FPEXC, &cp); uint32_t cpacr = 0xF << 20; uc_mem_map(uc, 0xE000E000, 0x1000, UC_PROT_ALL); uc_reg_write(uc, UC_ARM_REG_C1_C0_2, &cpacr);
    for (int i = 0; i < 0x10000 / 4; i++) wr(TRAP + 4 * i, 0xBF004770, 4);                   // bx lr; nop
    for (int i = 0; i < NI; i++) wr(APP + 0x64 + IMPORTS[i].off, (TRAP + 4 * i) | 1, 4);
    uc_mem_read(uc, APP, exports, sizeof(exports)); printf("magic %08x, %ld bytes, %d imports\n", exports[0], n, NI);
    uc_hook h1, h2, h3; uc_hook_add(uc, &h1, UC_HOOK_BLOCK, on_block, 0, 1, 0); uc_hook_add(uc, &h2, UC_HOOK_CODE, on_trap, 0, TRAP, TRAP + 0xFFFF);
    uc_hook_add(uc, &h3, UC_HOOK_MEM_READ_UNMAPPED | UC_HOOK_MEM_WRITE_UNMAPPED | UC_HOOK_MEM_FETCH_UNMAPPED, bad_mem, 0, 1, 0);
    setreg(UC_ARM_REG_SP, OSSP); call(exports[4]); insn_total = 0;
    uint8_t probe[4096]; double next_tick = 0; long redraws = 0; uint32_t key[2] = {~0u, ~0u}; uint64_t mark = 0; double tm = 0; now = 0;
    while (now < seconds) {
        while (next_tick <= now) { next_tick += 0.05;
            if (sync_done > 0) { if (now < sync_done) continue; sync_done = 0; setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, 0); call(exports[S_EXP_on_save_synced]); }   // the game is held until then
            if (script_at >= 0 && twist && script_at == twist) { setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, 3); call(exports[S_EXP_on_pretwisted]); }
            if (script_at >= 0 && twist && script_at == twist + 8) { setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, twid); setreg(UC_ARM_REG_R1, 0); call(exports[S_EXP_on_twisted]); }
            if (script_n) {                                                       // the start tap after 1 s, then the script
                float r = 0, u = -0.2f; int tap = 0;                              // the cube is held leaning towards the player
                if (tick_no < level) { setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, 11); setreg(UC_ARM_REG_R1, 0); call(exports[S_EXP_on_twisted]); }
                if (++tick_no == 20) { tap = 1; script_at = 0; } 
                if (script_at >= 0 && script_at < script_n) { r = untilt(script[script_at][1]); u += untilt(script[script_at][0]); if (tick_no > 20) tap = script[script_at][2]; }
                static const int R[4][2] = {{1, 0}, {0, 1}, {-1, 0}, {0, -1}};    // the picture's right in the face
                if (tick_no == 20) { r = 0; u = -0.2f; }
                gx = r * R[turn][0] - u * R[turn][1]; gy = r * R[turn][1] + u * R[turn][0];
                if (tap) { setreg(UC_ARM_REG_SP, OSSP); setreg(UC_ARM_REG_R0, top); setreg(UC_ARM_REG_R1, 1); call(exports[8]); }
                if (tick_no > 20) {} 
            }
            setreg(UC_ARM_REG_SP, OSSP); call(exports[5]); if (script_n && script_at >= 0) script_at++; }
        int chain_end = 0; memset(back, 0, sizeof(back)); now += t_redraw; redraws++;
        static uint8_t hid[1024]; for (uint32_t i = 1; i < nspr && i < 1024; i++) hid[i] = rdn(pool + i * S_SIZE + S_AgeMark + 2, 1) >> 1 & 1;   // decided at the start
        for (uint32_t i = 1; i + 1 < nspr; i += 2) { if (hid[i]) continue;                                         // tile, reader
            uint32_t t = pool + i * S_SIZE, r = t + S_SIZE, fr = rdn(t + S_Frame, 2); int num = (int16_t)rdn(r + S_Number, 2), text = i + 4 >= nspr;
            if (text) { uint32_t k = rdn(r + S_DrawKey, 2); int w = (i + 2 < nspr - 1) ? 0 : 1; if (k == key[w]) continue; key[w] = k; memset(back, 0, sizeof(back)); }
            now += t_link;
            for (int y = 0; y < 16; y++) for (int x = 0; x < 32; x++) { int p = y * 32 + x; uint16_t px = (int)fr >= page0 ? ((uint16_t*)image)[(fr - page0) * 512 + p] : p + 1; back[src(ori, 32, 16, y, x)] = px; }
            uc_mem_write(uc, BACK, back, sizeof(back)); draw_reader(i + 1); uc_mem_read(uc, BACK, back, sizeof(back));
            if (text) { save(dir, i + 4 == nspr ? "text0" : "text1", ori); memcpy(side, back, sizeof(back)); }
            else if (i + 6 >= nspr) { while (shot < nshots && now >= shots[shot]) { char nm[64]; snprintf(nm, 64, "q%d_%g", quarter, shots[shot]); save(dir, nm, ori); uint16_t was[14400]; memcpy(was, back, sizeof(was)); memcpy(back, side, sizeof(back)); snprintf(nm, 64, "s%d_%g", quarter, shots[shot++]); save(dir, nm, ori); memcpy(back, was, sizeof(back)); } }
        }
        if (log && now - tm >= 5) { printf("[%6.2f] cpu %4.1f%%  redraws %ld\n", now, 100.0 * (insn_total - mark) / (mips * 1e6) / (now - tm), redraws); mark = insn_total; tm = now; }
    }
    uc_mem_read(uc, stack, probe, 4096); int s = 4; while (s < 4096 && !probe[s]) s++;
    printf("[%6.2f] end: redraws %ld, instructions %.1fM (%.1f%% cpu), engine stack used %d of 4096, sounds %d\n", now, redraws, insn_total / 1e6, 100.0 * insn_total / (mips * 1e6) / now, 4096 - s, sounds);
    for (int i = 0; i < NI; i++) if (unknown_calls[i]) printf("  import %s x%d (ignored)\n", IMPORTS[i].name, unknown_calls[i]);
    if (hot) { FILE* g = fopen(hotf, "w"); for (int i = 0; i < 0x20000; i++) if (hot[i]) fprintf(g, "%x %u\n", APP + 2 * i, hot[i]); fclose(g); }
    return 0; }
