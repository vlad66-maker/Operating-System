#ifndef FAT_H
#define FAT_H

#include <stdint.h>

#define FAT_PARTITION_LBA 100

typedef struct {
    uint8_t  jmp[3];
    char     oem[8];
    uint16_t bytes_per_sector;
    uint8_t  sectors_per_cluster;
    uint16_t reserved_sectors;
    uint8_t  fat_count;
    uint16_t root_entries;
    uint16_t total_sectors_16;
    uint8_t  media_type;
    uint16_t sectors_per_fat;
    uint16_t sectors_per_track;
    uint16_t head_count;
    uint32_t hidden_sectors;
    uint32_t total_sectors_32;
    uint8_t  drive_number;
    uint8_t  reserved1;
    uint8_t  boot_signature;
    uint32_t volume_id;
    char     volume_label[11];
    char     fs_type[8];
} __attribute__((packed)) fat_bpb_t;

typedef struct {
    char     name[8];
    char     ext[3];
    uint8_t  attr;             // 0x10 = Папка (Directory), 0x20 = Файл (Archive)
    uint8_t  reserved;
    uint8_t  create_time_tenth;
    uint16_t create_time;
    uint16_t create_date;
    uint16_t last_access_date;
    uint16_t first_cluster_high;
    uint16_t write_time;
    uint16_t write_date;
    uint16_t first_cluster_low;
    uint32_t file_size;
} __attribute__((packed)) fat_dir_entry_t;

int  fat_init(void);
void fat_list_dir(void);                                                  // ls (текущая папка)
int  fat_cd(const char *dirname);                                         // cd <папка> или cd ..
int  fat_mkdir(const char *dirname);                                      // mkdir <папка>
int  fat_read_file(const char *filename, uint8_t *out_buf, uint32_t max); // cat / nano
int  fat_write_file(const char *filename, const uint8_t *data, uint32_t size); // touch / write / nano
int  fat_delete_file(const char *filename);                               // rm

#endif
