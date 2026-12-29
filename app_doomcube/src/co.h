// SPDX-License-Identifier: GPL-2.0-or-later
// One coroutine per module: the engine runs on its own stack, so a blocking read can pause it
// until the renderer brings the page. co_swap saves the callee-saved registers and switches sp.
#pragma once
#include <stdint.h>
extern "C" void co_swap(void** save_sp, void* load_sp);
#if defined(__arm__)
#define CO_STACK 4096
// 8 core words (r4-r11 + lr = 9) and s16-s31; naked, so the compiler adds nothing
extern "C" __attribute__((naked, noinline, used)) void co_swap(void** save_sp, void* load_sp) {
    __asm__ volatile("push {r4-r11, lr}\n vpush {s16-s31}\n str sp, [r0]\n mov sp, r1\n vpop {s16-s31}\n pop {r4-r11, pc}\n");
}
static inline void* co_make(uint8_t* stack, uint32_t size, void (*fn)(void)) {
    uint32_t* sp = (uint32_t*)(((uintptr_t)stack + size) & ~(uintptr_t)7);
    *--sp = 0;                              // keeps sp 8-byte aligned at entry
    *--sp = 0;
    *--sp = (uint32_t)(uintptr_t)fn;        // pc (Thumb bit is in the pointer)
    for (int i = 0; i < 8 + 16; i++) *--sp = 0;
    return sp;
}
#elif defined(__aarch64__)
#define CO_STACK 65536
__asm__(".text\n.p2align 2\n"
#if defined(__APPLE__)
        ".globl _co_swap\n_co_swap:\n"
#else
        ".globl co_swap\nco_swap:\n"
#endif
        "sub sp, sp, #160\n stp x19, x20, [sp]\n stp x21, x22, [sp, #16]\n stp x23, x24, [sp, #32]\n"
        "stp x25, x26, [sp, #48]\n stp x27, x28, [sp, #64]\n stp x29, x30, [sp, #80]\n"
        "stp d8, d9, [sp, #96]\n stp d10, d11, [sp, #112]\n stp d12, d13, [sp, #128]\n stp d14, d15, [sp, #144]\n"
        "mov x9, sp\n str x9, [x0]\n mov sp, x1\n"
        "ldp x19, x20, [sp]\n ldp x21, x22, [sp, #16]\n ldp x23, x24, [sp, #32]\n"
        "ldp x25, x26, [sp, #48]\n ldp x27, x28, [sp, #64]\n ldp x29, x30, [sp, #80]\n"
        "ldp d8, d9, [sp, #96]\n ldp d10, d11, [sp, #112]\n ldp d12, d13, [sp, #128]\n ldp d14, d15, [sp, #144]\n"
        "add sp, sp, #160\n ret\n");
static inline void* co_make(uint8_t* stack, uint32_t size, void (*fn)(void)) {
    uint64_t* sp = (uint64_t*)(((uintptr_t)stack + size) & ~(uintptr_t)15);
    sp -= 20;
    for (int i = 0; i < 20; i++) sp[i] = 0;
    sp[11] = (uint64_t)(uintptr_t)fn;       // x30
    return sp;
}
#else
#error "co.h: add a co_swap for this CPU"
#endif
