#!/bin/bash
set -e

echo "[1/4] Assembling bootloader..."
nasm -f bin boot/boot.asm -o boot.bin

echo "[2/4] Compiling kernel..."
nasm -f elf32 boot/kernel_entry.asm -o kernel_entry.o
gcc -m32 -ffreestanding -fno-pie -c kernel/kernel.c             -o kernel.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/video.c    -o video.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/idt.c      -o idt.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/keyboard.c -o keyboard.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/terminal.c -o terminal.o

echo "[3/4] Linking..."
ld -m elf_i386 -Ttext 0x1000 --oformat binary kernel_entry.o kernel.o idt.o keyboard.o video.o terminal.o -o kernel.bin
cat boot.bin kernel.bin > os.img
truncate -s 65536 os.img

echo "[4/4] Starting QEMU..."
qemu-system-i386 -drive format=raw,file=os.img
