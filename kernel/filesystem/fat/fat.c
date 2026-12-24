#include "kernel/filesystem/fat/fat.h"
#include "kernel/drivers/ata/ata.h"
#include "kernel/drivers/display/terminal.h"
#include <stdint.h>

static uint32_t part_start_lba;
static uint16_t bytes_per_sector;
static uint8_t  sectors_per_cluster;
static uint16_t reserved_sectors;
static uint8_t  fat_count;
static uint16_t root_entries;
static uint16_t sectors_per_fat;

static uint32_t fat_start_lba;
static uint32_t root_dir_lba;
static uint32_t root_dir_sectors;
static uint32_t data_start_lba;
static uint16_t current_dir_cluster = 0;
static int fat_ready = 0;

static uint16_t read_u16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t read_u32(const uint8_t *p) {
    return (uint32_t)p[0]
         | ((uint32_t)p[1] << 8)
         | ((uint32_t)p[2] << 16)
         | ((uint32_t)p[3] << 24);
}

static int parse_bpb_sector(const uint8_t *sec, uint32_t lba) {
    if (sec[510] != 0x55 || sec[511] != 0xAA) return -1;

    uint16_t bps      = read_u16(&sec[11]);
    uint8_t  spc      = sec[13];
    uint16_t res      = read_u16(&sec[14]);
    uint8_t  fats     = sec[16];
    uint16_t root_ent = read_u16(&sec[17]);
    uint16_t spf      = read_u16(&sec[22]);

    if (bps != 512 || spc == 0 || fats == 0 || spf == 0 || root_ent == 0) {
        return -1;
    }

    part_start_lba      = lba;
    bytes_per_sector    = bps;
    sectors_per_cluster = spc;
    reserved_sectors    = res;
    fat_count           = fats;
    root_entries        = root_ent;
    sectors_per_fat     = spf;

    fat_start_lba       = part_start_lba + reserved_sectors;
    root_dir_lba        = fat_start_lba + ((uint32_t)fat_count * sectors_per_fat);
    root_dir_sectors    = ((uint32_t)root_entries * 32 + 511) / 512;
    data_start_lba      = root_dir_lba + root_dir_sectors;
    current_dir_cluster = 0;
    return 0;
}

static void format_to_83(const char *input, char out_name[8], char out_ext[3]) {
    for (int i = 0; i < 8; i++) out_name[i] = ' ';
    for (int i = 0; i < 3; i++) out_ext[i]  = ' ';

    if (input[0] == '.' && input[1] == '\0') {
        out_name[0] = '.';
        return;
    }
    if (input[0] == '.' && input[1] == '.' && input[2] == '\0') {
        out_name[0] = '.';
        out_name[1] = '.';
        return;
    }

    int i = 0, j = 0;
    while (input[i] != '\0' && input[i] != '.' && j < 8) {
        char c = input[i++];
        if (c >= 'a' && c <= 'z') c -= 32;
        out_name[j++] = c;
    }

    while (input[i] != '\0' && input[i] != '.') i++;
    if (input[i] == '.') {
        i++;
        j = 0;
        while (input[i] != '\0' && j < 3) {
            char c = input[i++];
            if (c >= 'a' && c <= 'z') c -= 32;
            out_ext[j++] = c;
        }
    }
}

static void get_cur_dir_geometry(uint32_t *start_lba, uint32_t *sec_count) {
    if (current_dir_cluster == 0) {
        *start_lba = root_dir_lba;
        *sec_count = root_dir_sectors;
    } else {
        *start_lba = data_start_lba + (uint32_t)(current_dir_cluster - 2) * sectors_per_cluster;
        *sec_count = sectors_per_cluster;
    }
}

int fat_init(void) {
    uint8_t sector[512];
    fat_ready = 0;

#ifdef FAT_PARTITION_LBA
    if (FAT_PARTITION_LBA > 0) {
        if (ata_read_sector(FAT_PARTITION_LBA, sector) == 0) {
            if (parse_bpb_sector(sector, FAT_PARTITION_LBA) == 0) {
                fat_ready = 1;
                return 0;
            }
        }
    }
#endif

    if (ata_read_sector(0, sector) < 0) {
        terminal_print("FAT16 error: ATA read failed (no IDE disk)\n", COLOR_ERROR);
        return -1;
    }

    if (parse_bpb_sector(sector, 0) == 0) {
        fat_ready = 1;
        return 0;
    }

    if (sector[510] == 0x55 && sector[511] == 0xAA) {
        for (int p = 0; p < 4; p++) {
            const uint8_t *entry = &sector[0x1BE + p * 16];
            uint8_t type = entry[4];
            uint32_t lba_start = read_u32(&entry[8]);

            if ((type == 0x04 || type == 0x06 || type == 0x0E || type == 0x01) && lba_start > 0) {
                uint8_t vbr[512];
                if (ata_read_sector(lba_start, vbr) == 0 && parse_bpb_sector(vbr, lba_start) == 0) {
                    fat_ready = 1;
                    return 0;
                }
            }
        }
    }

    terminal_print("FAT16 error: valid FAT16 partition not found\n", COLOR_ERROR);
    return -1;
}

static uint16_t fat_next_cluster(uint16_t cluster) {
    uint32_t fat_offset = (uint32_t)cluster * 2;
    uint32_t fat_sector = fat_start_lba + (fat_offset / 512);
    uint32_t ent_offset = fat_offset % 512;

    uint8_t sector[512];
    if (ata_read_sector(fat_sector, sector) < 0) return 0xFFFF;
    return read_u16(&sector[ent_offset]);
}

static uint16_t fat_alloc_cluster(void) {
    uint8_t sector[512];
    for (uint32_t s = 0; s < sectors_per_fat; s++) {
        if (ata_read_sector(fat_start_lba + s, sector) < 0) return 0;
        uint16_t *entries = (uint16_t *)sector;

        for (int i = 0; i < 256; i++) {
            uint16_t cluster = (uint16_t)(s * 256 + i);
            if (cluster < 2) continue;

            if (entries[i] == 0x0000) {
                entries[i] = 0xFFFF;
                for (uint8_t f = 0; f < fat_count; f++) {
                    ata_write_sector(fat_start_lba + (uint32_t)f * sectors_per_fat + s, sector);
                }
                return cluster;
            }
        }
    }
    return 0;
}

static void fat_free_chain(uint16_t start_cluster) {
    uint8_t sector[512];
    uint16_t cluster = start_cluster;

    while (cluster >= 0x0002 && cluster < 0xFFF8) {
        uint32_t fat_offset = (uint32_t)cluster * 2;
        uint32_t s = fat_offset / 512;
        uint32_t idx = (fat_offset % 512) / 2;

        if (ata_read_sector(fat_start_lba + s, sector) < 0) break;
        uint16_t *entries = (uint16_t *)sector;
        uint16_t next = entries[idx];
        entries[idx] = 0x0000;

        for (uint8_t f = 0; f < fat_count; f++) {
            ata_write_sector(fat_start_lba + (uint32_t)f * sectors_per_fat + s, sector);
        }
        cluster = next;
    }
}

void fat_list_dir(void) {
    if (!fat_ready) {
        terminal_print("FAT16 not initialized!\n", COLOR_ERROR);
        return;
    }

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    int found = 0;

    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return;

        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;
        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00) goto end_list;
            if ((uint8_t)entries[i].name[0] == 0xE5) continue;
            if (entries[i].attr == 0x0F || (entries[i].attr & 0x08)) continue;

            uint32_t name_color = (entries[i].attr & 0x10) ? COLOR_INFO : COLOR_TEXT;

            for (int n = 0; n < 8 && entries[i].name[n] != ' '; n++) {
                terminal_putchar(entries[i].name[n], name_color);
            }
            if (entries[i].ext[0] != ' ') {
                terminal_putchar('.', name_color);
                for (int e = 0; e < 3 && entries[i].ext[e] != ' '; e++) {
                    terminal_putchar(entries[i].ext[e], name_color);
                }
            }

            if (entries[i].attr & 0x10) {
                terminal_print("  <DIR>\n", COLOR_INFO);
            } else {
                terminal_print("  (", COLOR_INFO);
                print_uint(entries[i].file_size, COLOR_TEXT);
                terminal_print(" bytes)\n", COLOR_INFO);
            }
            found++;
        }
    }

end_list:
    if (found == 0) terminal_print("(empty)\n", COLOR_TEXT);
}

int fat_cd(const char *dirname) {
    if (!fat_ready) return -1;

    if (dirname[0] == '/' && dirname[1] == '\0') {
        current_dir_cluster = 0;
        return 0;
    }

    char target_name[8], target_ext[3];
    format_to_83(dirname, target_name, target_ext);

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return -1;
        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;

        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00) return -1;
            if ((uint8_t)entries[i].name[0] == 0xE5) continue;

            int match = 1;
            for (int n = 0; n < 8; n++) if (entries[i].name[n] != target_name[n]) match = 0;
            for (int e = 0; e < 3; e++) if (entries[i].ext[e]  != target_ext[e])  match = 0;

            if (match && (entries[i].attr & 0x10)) {
                current_dir_cluster = entries[i].first_cluster_low;
                return 0;
            }
        }
    }
    return -1;
}


int fat_mkdir(const char *dirname) {
    if (!fat_ready || !dirname || dirname[0] == '\0') return -1;

    uint16_t new_cluster = fat_alloc_cluster();
    if (new_cluster == 0) return -1;

    uint32_t cluster_lba = data_start_lba + (uint32_t)(new_cluster - 2) * sectors_per_cluster;
    uint8_t zero_sec[512];
    for (int b = 0; b < 512; b++) zero_sec[b] = 0;

    for (uint8_t sec = 1; sec < sectors_per_cluster; sec++) {
        ata_write_sector(cluster_lba + sec, zero_sec);
    }

    fat_dir_entry_t *dot_entries = (fat_dir_entry_t *)zero_sec;
    for (int n = 0; n < 8; n++) dot_entries[0].name[n] = (n == 0) ? '.' : ' ';
    for (int e = 0; e < 3; e++) dot_entries[0].ext[e]  = ' ';
    dot_entries[0].attr = 0x10;
    dot_entries[0].first_cluster_low = new_cluster;

    for (int n = 0; n < 8; n++) dot_entries[1].name[n] = (n < 2) ? '.' : ' ';
    for (int e = 0; e < 3; e++) dot_entries[1].ext[e]  = ' ';
    dot_entries[1].attr = 0x10;
    dot_entries[1].first_cluster_low = current_dir_cluster;

    ata_write_sector(cluster_lba, zero_sec);

    char target_name[8], target_ext[3];
    format_to_83(dirname, target_name, target_ext);

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return -1;
        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;

        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00 || (uint8_t)entries[i].name[0] == 0xE5) {
                for (int b = 0; b < 32; b++) ((uint8_t *)&entries[i])[b] = 0;
                for (int n = 0; n < 8; n++) entries[i].name[n] = target_name[n];
                for (int e = 0; e < 3; e++) entries[i].ext[e]  = target_ext[e];

                entries[i].attr = 0x10;
                entries[i].first_cluster_low = new_cluster;
                entries[i].file_size = 0;

                ata_write_sector(dir_lba + s, sector);
                return 0;
            }
        }
    }
    return -1;
}

int fat_read_file(const char *filename, uint8_t *out_buf, uint32_t max_size) {
    if (!fat_ready) return -1;

    char target_name[8], target_ext[3];
    format_to_83(filename, target_name, target_ext);

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return -1;
        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;

        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00) return -1;
            if ((uint8_t)entries[i].name[0] == 0xE5 || (entries[i].attr & 0x10)) continue;

            int match = 1;
            for (int n = 0; n < 8; n++) if (entries[i].name[n] != target_name[n]) match = 0;
            for (int e = 0; e < 3; e++) if (entries[i].ext[e]  != target_ext[e])  match = 0;

            if (match) {
                uint16_t cluster = entries[i].first_cluster_low;
                uint32_t remaining = entries[i].file_size;
                if (remaining > max_size) remaining = max_size;

                uint32_t bytes_read = 0;
                while (cluster >= 0x0002 && cluster < 0xFFF8 && remaining > 0) {
                    uint32_t first_lba = data_start_lba + (uint32_t)(cluster - 2) * sectors_per_cluster;

                    for (uint8_t sec = 0; sec < sectors_per_cluster && remaining > 0; sec++) {
                        if (ata_read_sector(first_lba + sec, sector) < 0) return -1;
                        uint32_t to_copy = (remaining < 512) ? remaining : 512;
                        for (uint32_t b = 0; b < to_copy; b++) out_buf[bytes_read++] = sector[b];
                        remaining -= to_copy;
                    }
                    cluster = fat_next_cluster(cluster);
                }
                return (int)bytes_read;
            }
        }
    }
    return -1;
}


int fat_delete_file(const char *filename) {
    if (!fat_ready) return -1;

    char target_name[8], target_ext[3];
    format_to_83(filename, target_name, target_ext);

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return -1;
        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;

        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00) return -1;
            if ((uint8_t)entries[i].name[0] == 0xE5) continue;

            int match = 1;
            for (int n = 0; n < 8; n++) if (entries[i].name[n] != target_name[n]) match = 0;
            for (int e = 0; e < 3; e++) if (entries[i].ext[e]  != target_ext[e])  match = 0;

            if (match) {
                fat_free_chain(entries[i].first_cluster_low);
                entries[i].name[0] = (char)0xE5;
                ata_write_sector(dir_lba + s, sector);
                return 0;
            }
        }
    }
    return -1;
}

int fat_write_file(const char *filename, const uint8_t *data, uint32_t size) {
    if (!fat_ready || !filename || filename[0] == '\0') return -1;

    fat_delete_file(filename);

    uint32_t max_cluster_bytes = (uint32_t)sectors_per_cluster * 512;
    if (size > max_cluster_bytes) size = max_cluster_bytes;

    uint16_t cluster = 0;
    if (size > 0 && data != 0) {
        cluster = fat_alloc_cluster();
        if (cluster == 0) return -1;

        uint32_t first_lba = data_start_lba + (uint32_t)(cluster - 2) * sectors_per_cluster;
        uint8_t sec_buf[512];
        uint32_t written = 0;

        for (uint8_t sec = 0; sec < sectors_per_cluster; sec++) {
            for (int b = 0; b < 512; b++) {
                sec_buf[b] = (written < size) ? data[written++] : 0;
            }
            if (ata_write_sector(first_lba + sec, sec_buf) < 0) return -1;
        }
    }

    char target_name[8], target_ext[3];
    format_to_83(filename, target_name, target_ext);

    uint32_t dir_lba, dir_secs;
    get_cur_dir_geometry(&dir_lba, &dir_secs);

    uint8_t sector[512];
    for (uint32_t s = 0; s < dir_secs; s++) {
        if (ata_read_sector(dir_lba + s, sector) < 0) return -1;
        fat_dir_entry_t *entries = (fat_dir_entry_t *)sector;

        for (int i = 0; i < 16; i++) {
            if (entries[i].name[0] == 0x00 || (uint8_t)entries[i].name[0] == 0xE5) {
                for (int b = 0; b < 32; b++) ((uint8_t *)&entries[i])[b] = 0;
                for (int n = 0; n < 8; n++) entries[i].name[n] = target_name[n];
                for (int e = 0; e < 3; e++) entries[i].ext[e]  = target_ext[e];

                entries[i].attr = 0x20;
                entries[i].first_cluster_low = cluster;
                entries[i].file_size = size;

                ata_write_sector(dir_lba + s, sector);
                return 0;
            }
        }
    }
    return -1;
}
