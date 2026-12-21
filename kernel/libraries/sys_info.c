#include "sys_info.h"
#include <stdint.h>
#include "asm_functions.h"
#include "terminal.h"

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

static const char* get_vendor_name(uint16_t vendor) {
    switch (vendor) {
        case 0x10DE: return "NVIDIA";
        case 0x1002: return "AMD / ATI";
        case 0x1022: return "AMD";
        case 0x8086: return "Intel";
        case 0x1234: return "QEMU";
        case 0x1AF4: return "VirtIO";
        case 0x10EC: return "Realtek";
        case 0x144D: return "Samsung";
        case 0x1987: return "Phison";
        case 0x15B7: return "Sandisk / WD";
        default:     return "Unknown Vendor";
    }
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
                print_hex16(vendor, COLOR_ERROR);
                terminal_print(":0x", COLOR_TEXT);
                print_hex16(device, COLOR_ERROR);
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

                // Класс 0x03 — Display Controller (видеокарта)
                if (class_code == 0x03) {
                    uint16_t device = (reg0 >> 16) & 0xFFFF;
                    const char *vname = get_vendor_name(vendor);

                    int pos = 0;
                    while (vname[pos] != '\0') {
                        out_buf[pos] = vname[pos];
                        pos++;
                    }
                    out_buf[pos++] = ' ';
                    out_buf[pos++] = '(';
                    out_buf[pos++] = '0';
                    out_buf[pos++] = 'x';
                    for (int i = 12; i >= 0; i -= 4) out_buf[pos++] = hex_chars[(vendor >> i) & 0x0F];
                    out_buf[pos++] = ':';
                    out_buf[pos++] = '0';
                    out_buf[pos++] = 'x';
                    for (int i = 12; i >= 0; i -= 4) out_buf[pos++] = hex_chars[(device >> i) & 0x0F];
                    out_buf[pos++] = ')';
                    out_buf[pos]   = '\0';
                    return;
                }
            }
        }
    }

    const char *fallback = "Not detected";
    int i = 0;
    while (fallback[i] != '\0') {
        out_buf[i] = fallback[i];
        i++;
    }
    out_buf[i] = '\0';
}


uint32_t get_ram_mb(void)
{
    uint16_t count = *(volatile uint16_t*)0x0700;
    e820_entry_t *entries = (e820_entry_t*)0x0704;

    if (count == 0 || count > 64) {
        return 0;
    }

    uint64_t total_bytes = 0;

    for (uint16_t i = 0; i < count; i++) {
        if (entries[i].type == 1) {
            total_bytes += entries[i].length;
        }
    }

    return (uint32_t)(total_bytes >> 20);
}

uint32_t get_disk_size_mb(void)
{

    uint8_t status = inb(0x1F7);
    if (status == 0xFF || status == 0x00) {
        return 0;
    }

    outb(0x1F6, 0xA0);

    outb(0x1F2, 0);
    outb(0x1F3, 0);
    outb(0x1F4, 0);
    outb(0x1F5, 0);

    outb(0x1F7, 0xEC);

    status = inb(0x1F7);
    if (status == 0) return 0;

    while (inb(0x1F7) & 0x80);
    while (!(inb(0x1F7) & 0x08)) {
        if (inb(0x1F7) & 0x01) return 0;
    }

    uint16_t data[256];
    for (int i = 0; i < 256; i++) {
        data[i] = inw(0x1F0);
    }

    uint32_t sectors = ((uint32_t)data[61] << 16) | data[60];

    return sectors / 2048;
}


void get_cpu_brand(char* brand_out)
{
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
