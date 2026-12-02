#!/bin/sh
set -eu

: "${ZIG:=zig}"
: "${FATFS_SOURCE:?Set FATFS_SOURCE to the extracted FatFs R0.15 source directory}"
: "${PYTHON:=python3}"

for file in ff.c ff.h ffunicode.c diskio.h; do
    cp "$FATFS_SOURCE/$file" "fatfs/$file"
done

"$ZIG" cc -target arm-freestanding-eabi -mcpu=arm946e_s -Os \
    -ffreestanding -ffunction-sections -fdata-sections -Ifreestanding -Ifatfs \
    -nostdlib -T sd.ld -Wl,-e,sd_prepare -Wl,--gc-sections \
    sd-prepare.c fatfs/ff.c fatfs/ffunicode.c freestanding/string.c -o sd.elf
"$ZIG" cc -target arm-freestanding-eabi -mcpu=arm946e_s \
    -nostdlib -T arm9.ld -Wl,-e,_start arm9.S -o arm9.elf
"$ZIG" cc -target arm-freestanding-eabi -mcpu=arm7tdmi -marm -Os \
    -ffreestanding -fno-builtin -nostdlib -T arm7.ld -Wl,-e,_start \
    arm7.S arm7-touch.c -o arm7.elf
"$PYTHON" extract-text.py sd.elf arm9.elf arm7.elf
"$PYTHON" - <<'PYTHON'
from pathlib import Path

arm9 = bytearray(Path("arm9.bin").read_bytes())
dtb = Path("nintendo-ds.dtb").read_bytes()
sd = Path("sd.bin").read_bytes()
assert len(arm9) == 0x8000 and len(dtb) <= 0x1000 and len(sd) <= 0x4000
arm9[0x1000:0x1000 + len(dtb)] = dtb
arm9[0x2000:0x2000 + len(sd)] = sd
arm9.extend(Path("Image").read_bytes())
Path("arm9.bin").write_bytes(arm9)
PYTHON
ndstool -c DSLinux-LITE-1.1.2.nds \
    -9 arm9.bin -r9 0x02000000 -e9 0x02000000 \
    -7 arm7.bin -r7 0x03800000 -e7 0x03800000
