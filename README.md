# OS System from Scratch `v0.0.3`

A lightweight, custom 32-bit x86 operating system written from scratch in C and Assembly. Designed to boot on both modern UEFI hardware and legacy BIOS systems via GRUB2 (Multiboot2), featuring a Full HD framebuffer terminal, custom memory management, and a FAT16 file system.

![OS Screenshot](preview.png)

## ✨ Features

* **Modern Boot Architecture:** Uses GRUB2 and the Multiboot2 protocol to initialize 32-bit Protected Mode and negotiate high-resolution UEFI GOP / VBE framebuffers.
* **High-Resolution Graphics & Double Buffering:** Supports up to `1920x1080` (32-bit color) with a RAM-backed double buffer (`rep movsl` blitting), dirty-rectangle updates, and smooth typewriter-style terminal output.
* **Memory Management Subsystem:**
  * **Physical Memory Manager (PMM):** Bitmap/page-array allocator tracking available RAM regions.
  * **Virtual Memory Manager (VMM):** 32-bit x86 paging (`CR0`/`CR3`) with dynamic page directory/table allocation and `invlpg` TLB invalidation.
  * **Kernel Heap:** Dynamic `kmalloc` and `kfree` implementation with block splitting and coalescing.
* **Interactive Shell & Userland:**
  * Built-in terminal with command history (`Up`/`Down`), cursor navigation (`Left`/`Right`), `Ctrl+L` clear, and `Ctrl+C` interrupt handling.
  * Built-in `nano`-like text editor for creating and editing files on disk.
  * Hardware inspection (`info` command displaying CPU brand, GPU PCI info, RAM size, and resolution).
* **Storage & Audio:**
  * ATA PIO disk driver (`0x1F0`) with full FAT16 read/write/delete/directory support (`ls`, `cd`, `mkdir`, `touch`, `write`, `cat`, `rm`).
  * Programmable Interval Timer (PIT at 1000 Hz) and PC Speaker driver with startup melody.
* **Crash Diagnostics:** Full 32-exception IDT handler with a graphical **Kernel Panic** screen dumping CPU registers (`EIP`, `CR2`, `EAX`–`EDX`, `ESP`, `EBP`, `EFLAGS`).

---

## 🚀 Changelog (`v0.0.3`)

* **Bootloader & UEFI Support:** Migrated from a custom 16-bit sector bootloader to **GRUB2 (Multiboot2)**, enabling native UEFI booting and proper linear framebuffer initialization on modern GPUs (e.g., NVIDIA RTX series).
* **Full HD Display & Smooth Rendering:** Upgraded default resolution to **1920x1080x32**, expanded terminal grid to `240x108`, and implemented **Double Buffering** with hardware-accelerated `rep movsl` screen swaps and smooth character rendering.
* **Complete Memory Subsystem:** Added `pmm`, `vmm` (paging), and dynamic kernel heap (`kmalloc`/`kfree`) mapped at `0x40000000` to avoid PCIe MMIO address collisions.
* **Kernel Stability:** Added `.bss` zero-initialization in `kernel_entry.asm`, direction flag (`cld`) enforcement across ISRs/IRQs, and decoupled virtual storage (`disk.img`) from the bootable hybrid ISO (`os.iso`).

---

## 📁 Project Structure

```text
Operating-System/
├── boot/
│   └── kernel_entry.asm        # Multiboot2 header, .bss clearing, GDT/stack setup & IRQ stubs
├── fs/
│   └── fat/
│       ├── fat.c               # FAT16 file system implementation
│       └── fat.h               # FAT16 BPB & directory entry structures
├── iso/
│   └── boot/
│       └── grub/
│           ├── fonts/          # GRUB2 Unicode fonts
│           └── grub.cfg        # GRUB2 boot menu & graphics configuration
├── kernel/
│   ├── arch/
│   │   └── x86/
│   │       ├── idt/            # IDT setup, ISR/IRQ assembly wrappers & Kernel Panic UI
│   │       ├── asm_functions.h # Port I/O (inb, outb, inw, outw) inline wrappers
│   │       ├── timer.c         # PIT 1000Hz timer & sleep functions
│   │       └── timer.h
│   ├── core/
│   │   ├── kernel.c            # Kernel entry point (kmain) & Multiboot2 tag parser
│   │   ├── sys_info.c          # CPUID & PCI GPU detection
│   │   └── sys_info.h
│   ├── drivers/
│   │   ├── ata/                # Primary ATA PIO disk driver
│   │   ├── display/            # Framebuffer primitives, 8x8 bitmap font & terminal emulator
│   │   ├── keyboard/           # PS/2 keyboard driver with modifier keys
│   │   └── sound/              # PC Speaker driver & startup melody
│   ├── memory/
│   │   ├── memory_map/         # System memory map parser
│   │   ├── pmm/                # Physical page frame allocator
│   │   ├── vmm/                # 32-bit paging & virtual address mapper
│   │   ├── mem_functions.c     # Dynamic kernel heap (kmalloc / kfree)
│   │   └── memory.c            # Unified memory subsystem initializer
│   └── userland/
│       └── nano/               # Built-in console text editor
├── linker.ld                   # Linker script placing kernel at 1MB (0x100000)
└── start.sh                    # Build script generating os.iso, disk.img & launching QEMU
```

---

## 🛠️ Building & Running

### Prerequisites (Ubuntu / Debian / Kali WSL)
```bash
sudo apt update
sudo apt install -y build-essential nasm grub-pc-bin grub-efi-amd64-bin xorriso mtools qemu-system-x86
```

### Build & Run in QEMU
```bash
chmod +x start.sh
./start.sh
```
The script compiles the kernel, generates a hybrid bootable **`os.iso`**, creates a 16 MB FAT16 virtual drive **`disk.img`** (if not present), and launches QEMU.

### Running on Real Hardware
1. Flash **`os.iso`** to a USB drive using **Rufus** or `dd` (`sudo dd if=os.iso of=/dev/sdX bs=4M status=progress`).
2. Boot from the USB drive in **UEFI** mode via your motherboard's boot menu.
