# SPDX-License-Identifier: GPL-2.0-or-later
"""Frame rate on the cube from page counts per tic and frame: one-screen costs measured 2026-12-28."""
FIXED, LINKS = 16.8, 119
def page_ms(kb): return 0.085 + 0.08 * kb          # 2 KB 0.245 measured; other sizes from the 8 KB tiles
def fps(t, f, kb, cpu_frame, cpu_tic, tics=35):
    F = 0.0
    while F < 35:
        n = tics * t + F * f; redraws = max(F, n / LINKS)
        if redraws * FIXED + n * page_ms(kb) + F * cpu_frame + tics * cpu_tic > 1000: return F
        F += 0.1
    return 35.0
