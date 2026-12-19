#!/bin/bash
set -e

echo "[1/4] Assembling bootloader..."
nasm -f bin boot/boot.asm -o boot.bin

echo "[2/4] Compiling kernel..."
nasm -f elf32 boot/kernel_entry.asm -o kernel_entry.o
gcc -m32 -ffreestanding -fno-pie -c kernel/kernel.c -o kernel.o

echo "[3/4] Linking..."
ld -m elf_i386 -Ttext 0x1000 --oformat binary kernel_entry.o kernel.o -o kernel.bin
cat boot.bin kernel.bin > os.img
truncate -s 10240 os.img

echo "[4/4] Starting QEMU..."
qemu-system-i386 -drive format=raw,file=os.img
