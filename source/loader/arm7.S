/* SPDX-License-Identifier: GPL-2.0-only */
.syntax unified
.arm
.arch armv4t
.section .text, "ax"
.global _start
_start:
    msr cpsr_c, #0xd3
    mov r0, #0
    mov r1, #0x04000000
    str r0, [r1, #0x208]
    str r0, [r1, #0x210]
    mvn r2, #0
    str r2, [r1, #0x214]
    str r0, [r1, #0xb8]
    str r0, [r1, #0xc4]
    str r0, [r1, #0xd0]
    str r0, [r1, #0xdc]
    ldr sp, =0x0380ff00
    bl touch_main
1:  b 1b
    .ltorg
