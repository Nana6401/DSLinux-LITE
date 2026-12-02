#!/bin/sh
set -eu
clang --target=arm-none-eabi -mcpu=arm946e-s -c arm9.S -o arm9.o
clang --target=arm-none-eabi -mcpu=arm7tdmi -c arm7.S -o arm7.o
clang --target=arm-none-eabi -mcpu=arm7tdmi -marm -Os -ffreestanding -fno-builtin -fno-unwind-tables -fno-asynchronous-unwind-tables -c arm7-touch.c -o arm7-touch.o
ld.lld -Ttext=0x02000000 -e _start arm9.o -o arm9.elf
ld.lld -Ttext=0x03800000 -e _start arm7.o arm7-touch.o -o arm7.elf
llvm-objcopy -O binary --only-section=.text arm9.elf arm9.bin
llvm-objcopy -O binary --only-section=.text --only-section=.rodata arm7.elf arm7.bin
ndstool -c dslinux-7.3.5-mono.nds -9 arm9.bin -r9 0x02000000 -e9 0x02000000     -7 arm7.bin -r7 0x03800000 -e7 0x03800000
