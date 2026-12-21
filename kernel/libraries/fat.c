#include "fat.h"
#include "ata.h"
#include "terminal.h"
#include <stdint.h>

static fat_bpb_t bpb;
static uint32_t fat_start_lba;
static uint32_t root_dir_lba;
static uint32_t root_dir_sectors;
static uint32_t data_start_lba;
static uint16_t current_dir_cluster = 0; // 0 = корень диска
static int fat_ready = 0;

// Преобразование имени в формат FAT 8.3 (с поддержкой специальных имён "." и "..")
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

// Возвращает стартовый LBA и число секторов для текущей директории (корень или подпапка)
static void get_cur_dir_geometry(uint32_t *start_lba, uint32_t *sec_count) {
    if (current_dir_cluster == 0) {
        *start_lba = root_dir_lba;
        *sec_count = root_dir_sectors;
    } else {
        *start_lba = data_start_lba + (current_dir_cluster - 2) * bpb.sectors_per_cluster;
        *sec_count = bpb.sectors_per_cluster;
    }
}

int fat_init(void) {
    uint8_t sector[512];
    if (ata_read_sector(FAT_PARTITION_LBA, sector) < 0) return -1;

    uint8_t *dst = (uint8_t *)&bpb;
    for (uint32_t i = 0; i < sizeof(fat_bpb_t); i++) dst[i] = sector[i];

    if (bpb.bytes_per_sector != 512 || bpb.sectors_per_cluster == 0) return -1;

    fat_start_lba       = FAT_PARTITION_LBA + bpb.reserved_sectors;
    root_dir_lba        = fat_start_lba + (bpb.fat_count * bpb.sectors_per_fat);
    root_dir_sectors    = (bpb.root_entries * 32 + 511) / 512;
    data_start_lba      = root_dir_lba + root_dir_sectors;
    current_dir_cluster = 0;

    fat_ready = 1;
    return 0;
}

static uint16_t fat_next_cluster(uint16_t cluster) {
    uint32_t fat_offset = cluster * 2;
    uint32_t fat_sector = fat_start_lba + (fat_offset / 512);
    uint32_t ent_offset = fat_offset % 512;

    uint8_t sector[512];
    if (ata_read_sector(fat_sector, sector) < 0) return 0xFFFF;
    return *(uint16_t *)&sector[ent_offset];
}

static uint16_t fat_alloc_cluster(void) {
    uint8_t sector[512];
    for (uint32_t s = 0; s < bpb.sectors_per_fat; s++) {
        if (ata_read_sector(fat_start_lba + s, sector) < 0) return 0;
        uint16_t *entries = (uint16_t *)sector;

        for (int i = 0; i < 256; i++) {
            uint16_t cluster = s * 256 + i;
            if (cluster < 2) continue;

            if (entries[i] == 0x0000) {
                entries[i] = 0xFFFF;
                for (uint8_t f = 0; f < bpb.fat_count; f++) {
                    ata_write_sector(fat_start_lba + f * bpb.sectors_per_fat + s, sector);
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
        uint32_t fat_offset = cluster * 2;
        uint32_t s = fat_offset / 512;
        uint32_t idx = (fat_offset % 512) / 2;

        if (ata_read_sector(fat_start_lba + s, sector) < 0) break;
        uint16_t *entries = (uint16_t *)sector;
        uint16_t next = entries[idx];
        entries[idx] = 0x0000;

        for (uint8_t f = 0; f < bpb.fat_count; f++) {
            ata_write_sector(fat_start_lba + f * bpb.sectors_per_fat + s, sector);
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

    // 1. Очищаем кластер новой папки нулями и записываем "." и ".."
    uint32_t cluster_lba = data_start_lba + (new_cluster - 2) * bpb.sectors_per_cluster;
    uint8_t zero_sec[512];
    for (int b = 0; b < 512; b++) zero_sec[b] = 0;

    for (uint8_t sec = 1; sec < bpb.sectors_per_cluster; sec++) {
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

    // 2. Добавляем запись о новой папке в текущий каталог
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

                entries[i].attr = 0x10; // Directory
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
                    uint32_t first_lba = data_start_lba + (cluster - 2) * bpb.sectors_per_cluster;

                    for (uint8_t sec = 0; sec < bpb.sectors_per_cluster && remaining > 0; sec++) {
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

    uint32_t max_cluster_bytes = bpb.sectors_per_cluster * 512;
    if (size > max_cluster_bytes) size = max_cluster_bytes;

    uint16_t cluster = 0;
    if (size > 0 && data != 0) {
        cluster = fat_alloc_cluster();
        if (cluster == 0) return -1;

        uint32_t first_lba = data_start_lba + (cluster - 2) * bpb.sectors_per_cluster;
        uint8_t sec_buf[512];
        uint32_t written = 0;

        for (uint8_t sec = 0; sec < bpb.sectors_per_cluster; sec++) {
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
