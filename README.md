# Operating System from Scratch v0.1🖥️

An experimental operating system built from scratch in **C** and **Assembly (NASM)** for the x86 architecture. This project is created to explore low-level programming, bootloaders, memory management, and graphics modes.

![Preview](preview.png)
<!-- Replace preview.png with an actual screenshot of QEMU running your OS -->

## ✨ Features

- **Custom Bootloader (`boot/`):** Initializes hardware, switches the CPU into 32-bit Protected Mode, and loads the kernel into memory.
- **C Kernel (`kernel/`):** Core system logic written in a freestanding environment without the standard library.
- **Graphics Output (VESA / VBE):** Configures a high-resolution video mode, passes the `vbe_mode_info` structure to the kernel, and supports pixel rendering (`putpixel`).
- **Terminal / Text Output:** Basic character rendering and screen handling.
- **Automated Build:** Includes a `start.sh` script for quick compilation and launching in an emulator.

## 📁 Project Structure

```text
Operating-System/
├── boot/        # Bootloader source code (Assembly)
├── kernel/      # Kernel source code (C / Assembly)
├── start.sh     # Build and run script for QEMU
└── LICENSE      # MIT License
```

## 🛠️ Prerequisites

To build and run the project on Linux or WSL (Ubuntu/Debian/Kali), you will need:

- `nasm` — Assembler for compiling the bootloader.
- `gcc` (or a cross-compiler like `i686-elf-gcc`) — C compiler for building the kernel.
- `ld` — GNU Linker.
- `qemu-system-x86` — Emulator for running the OS image.

Install dependencies on Ubuntu / Debian / WSL:
```bash
sudo apt update
sudo apt install nasm gcc binutils qemu-system-x86
```

## 🚀 Build & Run

1. Clone the repository:
   ```bash
   git clone https://github.com
   cd Operating-System
   ```

2. Make the build script executable (if needed) and run it:
   ```bash
   chmod +x start.sh
   ./start.sh
   ```

## 📄 License

This project is licensed under the **MIT License**. See the [LICENSE](LICENSE) file for details.
