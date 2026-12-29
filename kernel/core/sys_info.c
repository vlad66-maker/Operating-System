#include "kernel/core/sys_info.h"
#include <stdint.h>
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/drivers/display/terminal.h"

void print_hex16(uint16_t num, uint32_t color) {
    const char hex_chars[] = "0123456789ABCDEF";
    for (int i = 12; i >= 0; i -= 4) {
        terminal_putchar(hex_chars[(num >> i) & 0x0F], color);
    }
}

void print_hex32(uint32_t num, uint32_t color) {
    const char hex_chars[] = "0123456789ABCDEF";
    for (int i = 28; i >= 0; i -= 4) {
        terminal_putchar(hex_chars[(num >> i) & 0x0F], color);
    }
}

typedef struct {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t acpi_ext;
} __attribute__((packed)) e820_entry_t;

uint32_t pci_read_config(uint8_t bus, uint8_t slot, uint8_t func, uint8_t offset) {
    uint32_t address = (uint32_t)((1U << 31)
                     | ((uint32_t)bus  << 16)
                     | ((uint32_t)slot << 11)
                     | ((uint32_t)func << 8)
                     | (offset & 0xFC));

    outl(0xCF8, address);
    return inl(0xCFC);
}

static int append_str_local(char *dst, int pos, const char *src) {
    while (*src != '\0') {
        dst[pos++] = *src++;
    }
    return pos;
}

static const char* get_vendor_name(uint16_t vendor) {
    switch (vendor) {
        case 0x10DE: return "NVIDIA";
        case 0x1002: return "AMD / ATI";
        case 0x1022: return "AMD";
        case 0x8086: return "Intel";
        case 0x1234: return "QEMU";
        case 0x10EC: return "Realtek";
        case 0x144D: return "Samsung";
        default:     return "Unknown";
    }
}

static const char* get_gpu_model_name(uint16_t vendor, uint16_t device) {
    if (vendor == 0x1234 && device == 0x1111) return "QEMU Standard VGA (Bochs)";
    if (vendor == 0x15AD && device == 0x0405) return "VMware SVGA II";
    if (vendor == 0x80EE && device == 0xBEEF) return "VirtualBox Graphics Adapter";

    if (vendor == 0x10DE) {
        switch (device) {
            case 0x2684: return "NVIDIA GeForce RTX 4090";
            case 0x2704: return "NVIDIA GeForce RTX 4080";
            case 0x2782: return "NVIDIA GeForce RTX 4070 Ti";
            case 0x2786: return "NVIDIA GeForce RTX 4070";
            case 0x2860: return "NVIDIA GeForce RTX 4070 Max-Q";
            case 0x2882: return "NVIDIA GeForce RTX 4060";
            case 0x2204: return "NVIDIA GeForce RTX 3090";
            case 0x2206: return "NVIDIA GeForce RTX 3080";
            case 0x2484: return "NVIDIA GeForce RTX 3070";
            case 0x2504: return "NVIDIA GeForce RTX 3060";
            case 0x2544: return "NVIDIA GeForce RTX 3060 (GA106)";
            case 0x1F08: return "NVIDIA GeForce RTX 2060";
            case 0x2184: return "NVIDIA GeForce GTX 1660";
            case 0x1C82: return "NVIDIA GeForce GTX 1050 Ti";
            default:     return "NVIDIA GeForce GPU";
        }
    }

    if (vendor == 0x1002) {
        switch (device) {
            case 0x744C: return "AMD Radeon RX 7900 XTX";
            case 0x7480: return "AMD Radeon RX 7600";
            case 0x73BF: return "AMD Radeon RX 6800 / 6900 XT";
            case 0x73DF: return "AMD Radeon RX 6700 XT";
            case 0x73FF: return "AMD Radeon RX 6600";
            case 0x67DF: return "AMD Radeon RX 570 / 580";
            case 0x1638: return "AMD Radeon Graphics (Vega)";
            default:     return "AMD Radeon GPU";
        }
    }

    if (vendor == 0x8086) {
        return "Intel HD / UHD / Arc Graphics";
    }

    return "Unknown GPU";
}

static const char* get_class_name(uint8_t class_code, uint8_t subclass) {
    if (class_code == 0x03) return "VGA / GPU";
    if (class_code == 0x02) return "Network Controller";
    if (class_code == 0x04) return "Audio / Multimedia";
    if (class_code == 0x01) {
        if (subclass == 0x08) return "NVMe SSD Controller";
        if (subclass == 0x06) return "SATA AHCI Controller";
        return "Storage Controller";
    }
    if (class_code == 0x0C && subclass == 0x03) return "USB Controller";
    if (class_code == 0x06) return "PCI Bridge";
    return "Other Device";
}

void pci_scan_all(void) {
    terminal_print("\n=== PCI Devices ===\n", COLOR_INFO);

    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint8_t slot = 0; slot < 32; slot++) {
            for (uint8_t func = 0; func < 8; func++) {
                uint32_t reg0 = pci_read_config((uint8_t)bus, slot, func, 0x00);
                uint16_t vendor = reg0 & 0xFFFF;

                if (vendor == 0xFFFF) {
                    if (func == 0) break;
                    continue;
                }

                uint16_t device = (reg0 >> 16) & 0xFFFF;
                uint32_t reg2   = pci_read_config((uint8_t)bus, slot, func, 0x08);
                uint8_t class_code = (reg2 >> 24) & 0xFF;
                uint8_t subclass   = (reg2 >> 16) & 0xFF;

                terminal_print(get_class_name(class_code, subclass), COLOR_INFO);
                terminal_print(": ", COLOR_TEXT);
                terminal_print(get_vendor_name(vendor), COLOR_TEXT);
                terminal_print(" [0x", COLOR_TEXT);
                print_hex16(vendor, COLOR_WARN);
                terminal_print(":0x", COLOR_TEXT);
                print_hex16(device, COLOR_WARN);
                terminal_print("]\n", COLOR_TEXT);
            }
        }
    }
    terminal_putchar('\n', COLOR_TEXT);
}

void pci_get_gpu_info(char *out_buf) {
    const char hex_chars[] = "0123456789ABCDEF";

    for (uint16_t bus = 0; bus < 256; bus++) {
        for (uint8_t slot = 0; slot < 32; slot++) {
            for (uint8_t func = 0; func < 8; func++) {
                uint32_t reg0 = pci_read_config((uint8_t)bus, slot, func, 0x00);
                uint16_t vendor = reg0 & 0xFFFF;

                if (vendor == 0xFFFF) {
                    if (func == 0) break;
                    continue;
                }

                uint32_t reg2 = pci_read_config((uint8_t)bus, slot, func, 0x08);
                uint8_t class_code = (reg2 >> 24) & 0xFF;

                if (class_code == 0x03) {
                    uint16_t device = (reg0 >> 16) & 0xFFFF;
                    const char *model = get_gpu_model_name(vendor, device);

                    int pos = 0;
                    pos = append_str_local(out_buf, pos, model);
                    pos = append_str_local(out_buf, pos, " [0x");
                    for (int i = 12; i >= 0; i -= 4) out_buf[pos++] = hex_chars[(vendor >> i) & 0x0F];
                    pos = append_str_local(out_buf, pos, ":0x");
                    for (int i = 12; i >= 0; i -= 4) out_buf[pos++] = hex_chars[(device >> i) & 0x0F];
                    out_buf[pos++] = ']';
                    out_buf[pos]   = '\0';
                    return;
                }
            }
        }
    }

    int pos = append_str_local(out_buf, 0, "Not detected");
    out_buf[pos] = '\0';
}

uint32_t get_ram_mb(void) {
    uint16_t count = *(volatile uint16_t*)0x0700;
    e820_entry_t *entries = (e820_entry_t*)0x0704;

    if (count == 0 || count > 256) return 0;

    uint64_t total_bytes = 0;
    for (uint16_t i = 0; i < count; i++) {
        if (entries[i].type == 1) {
            total_bytes += entries[i].length;
        }
    }
    return (uint32_t)(total_bytes >> 20);
}
uint16_t get_bios_disk_count(void) {
    uint16_t count = *(volatile uint16_t*)0x0520;
    return (count > 4) ? 0 : count;
}

uint32_t get_bios_disk_mb(uint16_t idx) {
    uint64_t *sectors_arr = (uint64_t*)0x0522;
    return (uint32_t)(sectors_arr[idx] >> 11);
}

uint32_t get_disk_size_mb(void) {
    uint16_t bios_disks = get_bios_disk_count();
    if (bios_disks > 0) {
        return get_bios_disk_mb(0);
    }
    return 0;
}

void get_cpu_brand(char* brand_out) {
    uint32_t* ptr = (uint32_t*)brand_out;
    uint32_t max_ext, unused;
    cpuid_full(0x80000000, &max_ext, &unused, &unused, &unused);

    if (max_ext < 0x80000004) {
        const char* fallback = "Unknown x86 CPU";
        int i = 0;
        while (fallback[i] != '\0') {
            brand_out[i] = fallback[i];
            i++;
        }
        brand_out[i] = '\0';
        return;
    }

    cpuid_full(0x80000002, &ptr[0], &ptr[1], &ptr[2], &ptr[3]);
    cpuid_full(0x80000003, &ptr[4], &ptr[5], &ptr[6], &ptr[7]);
    cpuid_full(0x80000004, &ptr[8], &ptr[9], &ptr[10], &ptr[11]);
    brand_out[48] = '\0';
}
