# Operating System from Scratch v0.0.1 🖥️

An experimental operating system built from scratch in **C** and **Assembly (NASM)** for the x86 architecture. This project is created to explore low-level programming, bootloaders, memory management, filesystems, and graphics modes.

![Preview](preview.png)
<!-- Replace preview.png with an actual screenshot of QEMU running your OS -->

## ✨ Features

- **Custom Bootloader (`boot/`):** Initializes VBE graphics, detects system RAM via BIOS `INT 0x15` (`E820`), switches the CPU into 32-bit Protected Mode, and loads the kernel into memory.
- **C Kernel (`kernel/`):** Core system logic written in a freestanding environment without the standard library.
- **Graphics Output (VESA / VBE):** Configures a 1024×768 high-resolution video mode and supports pixel and font rendering.
- **Storage & FAT16 Filesystem:** Includes an ATA PIO disk driver (`LBA28`) and a custom FAT16 implementation supporting subdirectories and file operations.
- **Hardware Detection & Sound:** Detects CPU brand (`CPUID`), total RAM, and PCI devices (GPU/controllers), plus PC Speaker audio playback (`PIT`).
- **Interactive Shell & Built-in Commands:**
  - `ls` — Lists files and subdirectories in the current directory.
  - `cd` — Changes the current working directory.
  - `mkdir` — Creates a new directory on the FAT16 disk.
  - `touch` — Creates a new empty file.
  - `write` — Writes text directly into a specified file.
  - `cat` — Reads and displays the contents of a file.
  - `rm` — Deletes a file and frees its disk clusters.
  - `nano` — Full-screen text editor with file saving (`Ctrl+S`) and exit (`Ctrl+X`).
  - `info` — Displays system specifications (CPU, GPU, RAM, Disk, and screen resolution).
  - `reboot` — Restarts the system via the PS/2 keyboard controller.
  - `shutdown` — Powers off the virtual machine via ACPI ports.
- **Automated Build:** Includes a `start.sh` script for compiling, formatting the FAT16 disk image, and launching QEMU.

## 📁 Project Structure

```text
Operating-System/
├── boot/              # Bootloader & kernel entry point (Assembly)
├── kernel/
│   ├── kernel.c       # Main kernel initialization
│   └── libraries/     # Drivers & modules (VBE, IDT, PIT, PS/2, ATA, FAT16, PCI, Sound, Nano, Terminal)
├── start.sh           # Build, FAT16 formatting, and QEMU launch script
└── LICENSE            # MIT License
```

## 🛠️ Prerequisites

To build and run the project on Linux or WSL (Ubuntu/Debian/Kali), you will need:

- `nasm` — Assembler for compiling the bootloader.
- `gcc` — C compiler for building the kernel (`-m32 -ffreestanding`).
- `ld` — GNU Linker.
- `dosfstools` — Utilities for formatting the FAT16 partition (`mkfs.vfat`).
- `qemu-system-x86` — Emulator for running the OS image.

Install dependencies on Ubuntu / Debian / WSL:
```bash
sudo apt update
sudo apt install nasm gcc binutils dosfstools qemu-system-x86
```

## 🚀 Build & Run

1. Clone the repository:
   ```bash
   git clone https://github.com/vlad66-maker/Operating-System
   cd Operating-System
   ```

2. Make the build script executable (if needed) and run it:
   ```bash
   chmod +x start.sh
   ./start.sh
   ```

## 📄 License

This project is licensed under the **MIT License**. See the [LICENSE](LICENSE) file for details.
