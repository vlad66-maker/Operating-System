#ifndef SYSINFO_H
#define SYSINFO_H

#include <stdint.h>

void get_cpu_brand(char* brand_out);
uint32_t get_disk_size_mb(void);
uint32_t get_ram_mb(void);
void pci_scan_all(void);
void pci_get_gpu_info(char *out_buf);

#endif
