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
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/timer.c    -o timer.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/sys_info.c -o sys_info.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/ata.c      -o ata.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/fat.c      -o fat.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/sound.c    -o sound.o
gcc -m32 -ffreestanding -fno-pie -c kernel/libraries/nano.c     -o nano.o

echo "[3/4] Linking & Creating FAT16 Disk..."
ld -m elf_i386 -Ttext 0x1000 --oformat binary kernel_entry.o kernel.o ata.o sound.o fat.o idt.o keyboard.o video.o terminal.o timer.o sys_info.o nano.o -o kernel.bin

dd if=/dev/zero of=os.img bs=1M count=16 status=none
dd if=boot.bin of=os.img conv=notrunc status=none
dd if=kernel.bin of=os.img bs=512 seek=1 conv=notrunc status=none

mkfs.vfat -F 16 --offset=100 -n "MYOS" os.img >/dev/null

echo "[4/4] Starting QEMU..."
"/mnt/c/Program Files/qemu/qemu-system-i386.exe" -audiodev sdl,id=snd0 -machine pcspk-audiodev=snd0 -drive format=raw,file=os.img
