/* SPDX-License-Identifier: GPL-2.0-only */
.syntax unified
.arm
.arch armv5te
.section .text, "ax"
.global _start
_start:
    msr cpsr_c, #0xd3                @ Supervisor mode, IRQ and FIQ masked.

    mov r0, #0
    mov r1, #0x04000000
    str r0, [r1, #0x208]            @ Disable the DS interrupt controller.
    str r0, [r1, #0x210]
    mvn r2, #0
    str r2, [r1, #0x214]
    str r0, [r1, #0xb8]             @ Disable all four ARM9 DMA channels.
    str r0, [r1, #0xc4]
    str r0, [r1, #0xd0]
    str r0, [r1, #0xdc]

    @ Clean and invalidate the 4 KiB, four-way, 32-byte-line DS data cache.
    mov r2, #0
1:  mov r3, #0
2:  orr r4, r3, r2, lsl #30
    mcr p15, 0, r4, c7, c14, 2
    add r3, r3, #32
    cmp r3, #1024
    bne 2b
    add r2, r2, #1
    cmp r2, #4
    bne 1b
    mcr p15, 0, r0, c7, c10, 4
    mcr p15, 0, r0, c7, c5, 0

    @ Disable cache and MPU, and map writable ITCM at the low vector address.
    mov r2, #0x1c
    mcr p15, 0, r2, c9, c1, 1
    mrc p15, 0, r2, c1, c0, 0
    ldr r3, =0x000b300d
    bic r2, r2, r3
    orr r2, r2, #0x40000
    mcr p15, 0, r2, c1, c0, 0

    ldr sp, =0x023f0000
    mov r0, sp
    add r2, r0, #0x1000
    mov r3, #0
5:  str r3, [r0], #4
    cmp r0, r2
    bne 5b
    bl sd_prepare
    mov r1, #0x04000000

    @ Initialize the main screen to black for the kernel console.
    add r2, r1, #0x300
    ldrh r3, [r2, #4]
    orr r3, r3, #0x8000           @ Route the main engine to the top LCD.
    orr r3, r3, #3
    strh r3, [r2, #4]
    mov r2, #0x80
    strb r2, [r1, #0x240]          @ Route VRAM bank A to LCD scanout.
    mov r2, #0x06800000
    add r3, r2, #0x18000          @ 256 * 192 RGB555 pixels.
    mov r4, #0
3:  str r4, [r2], #4
    cmp r2, r3
    bne 3b
    mov r2, #0x20000
    str r2, [r1]

    mov r0, #0
    mvn r1, #0                    @ Device-tree-only machine.
    ldr r2, =device_tree
    ldr r3, =kernel_image
    bx r3
    .ltorg

.org 0x1000
device_tree:
    .space 0x1000
.org 0x2000
sd_prepare:
    .space 0x4000
.org 0x6000
    .word 0xbf8da5ed
    .asciz " Chishm"
    .byte 1, 13, 0, 13
    .asciz "Default (No interface)"
.org 0x6040
    .word 0x02006000, 0x02006080
    .word 0, 0, 0, 0, 0, 0
    .ascii "DLDI"
    .word 0, 0, 0, 0, 0, 0, 0
.org 0x8000
kernel_image:

