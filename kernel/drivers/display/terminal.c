#include "kernel/drivers/display/terminal.h"
#include "kernel/drivers/display/video.h"
#include "kernel/drivers/display/font.h"
#include "fs/fat/fat.h"
#include "kernel/userland/nano/nano.h"
#include "kernel/arch/x86/asm_functions.h"
#include "kernel/core/sys_info.h"
#include "kernel/drivers/keyboard/keyboard.h"
#include "kernel/drivers/sound/sound.h"
#include "kernel/arch/x86/timer.h"

#define MAX_COLS     240
#define MAX_ROWS     108
#define CHAR_W       8
#define LINE_H       10
#define LINE_MAX     128
#define HISTORY_MAX  16

#define COLOR_BG      0x101418
#define COLOR_TEXT    0xE0E0E0
#define COLOR_PROMPT  0x00FF66
#define COLOR_INFO    0x66CCFF
#define COLOR_ERR     0xFF5555
#define COLOR_ERROR   0xFF5555
#define COLOR_SUCCESS 0x00FF66
#define COLOR_WARN    0xFFFF55
static uint8_t  *screen = 0;
static uint32_t scr_w = 0;
static uint32_t scr_h = 0;
static uint8_t  scr_bpp = 0;

static uint32_t cols = 0;
static uint32_t rows = 0;

static char     text_buf[MAX_ROWS][MAX_COLS];
static uint32_t color_buf[MAX_ROWS][MAX_COLS];

static uint32_t cur_col = 0;
static uint32_t cur_row = 0;

static char     history[HISTORY_MAX][LINE_MAX];
static uint32_t history_count = 0;

static uint32_t str_len(const char *s) {
    uint32_t len = 0;
    while (s[len]) len++;
    return len;
}

static int str_cmp(const char *a, const char *b) {
    while (*a && (*a == *b)) {
        a++;
        b++;
    }
    return *(const unsigned char *)a - *(const unsigned char *)b;
}

static void str_copy(char *dst, const char *src, uint32_t max_len) {
    uint32_t i = 0;
    while (i + 1 < max_len && src[i]) {
        dst[i] = src[i];
        i++;
    }
    dst[i] = '\0';
}

static void draw_cell(uint32_t r, uint32_t c, uint8_t invert_cursor) {
    uint32_t fg = invert_cursor ? COLOR_BG : color_buf[r][c];
    uint32_t bg = invert_cursor ? COLOR_TEXT : COLOR_BG;
    draw_char_bg(screen, (int32_t)(c * CHAR_W), (int32_t)(r * LINE_H), (uint8_t)text_buf[r][c], fg, bg);
}

static void redraw_all(void) {
    for (uint32_t r = 0; r < rows; r++) {
        for (uint32_t c = 0; c < cols; c++) {
            draw_cell(r, c, 0);
        }
    }
}

void terminal_clear(void) {
    for (uint32_t r = 0; r < rows; r++) {
        for (uint32_t c = 0; c < cols; c++) {
            text_buf[r][c]  = ' ';
            color_buf[r][c] = COLOR_TEXT;
        }
    }
    cur_col = 0;
    cur_row = 0;
    fill_rect(screen, (COLOR_BG >> 16) & 0xFF, (COLOR_BG >> 8) & 0xFF, COLOR_BG & 0xFF, scr_w, scr_h);
}

static void terminal_newline(void) {
    cur_col = 0;
    cur_row++;

    if (cur_row >= rows) {
        video_swap();
        // 1. Сдвигаем текстовый и цветовой буферы в ОЗУ на 1 строку вверх
        for (uint32_t r = 0; r < rows - 1; r++) {
            for (uint32_t c = 0; c < cols; c++) {
                text_buf[r][c]  = text_buf[r + 1][c];
                color_buf[r][c] = color_buf[r + 1][c];
            }
        }
        for (uint32_t c = 0; c < cols; c++) {
            text_buf[rows - 1][c]  = ' ';
            color_buf[rows - 1][c] = COLOR_TEXT;
        }

        // 2. Быстро сдвигаем пиксели экрана вверх (не перерисовывая символы заново!)
        uint32_t used_h = rows * LINE_H;
        uint32_t scroll_bytes = (used_h - LINE_H) * pitch;
        uint32_t *dst = (uint32_t *)screen;
        uint32_t *src = (uint32_t *)(screen + LINE_H * pitch);
        uint32_t dwords = scroll_bytes / 4;

        for (uint32_t i = 0; i < dwords; i++) {
            dst[i] = src[i];
        }

        // 3. Очищаем только последнюю строку фоновым цветом COLOR_BG
        uint8_t *last_line = screen + (rows - 1) * LINE_H * pitch;
        uint32_t clear_h = scr_h - (rows - 1) * LINE_H;
        fill_rect(last_line, (COLOR_BG >> 16) & 0xFF, (COLOR_BG >> 8) & 0xFF, COLOR_BG & 0xFF, scr_w, clear_h);

        cur_row = rows - 1;
    }
}

void terminal_putchar(char ch, uint32_t color) {
    if (ch == '\n') {
        terminal_newline();
        return;
    }

    text_buf[cur_row][cur_col]  = ch;
    color_buf[cur_row][cur_col] = color;
    draw_cell(cur_row, cur_col, 0);

    cur_col++;
    if (cur_col >= cols) {
        terminal_newline();
    }
}

static void safe_sleep(uint32_t ms) {
    uint32_t eflags;
    __asm__ volatile ("pushf; pop %0" : "=r"(eflags));
    if (eflags & 0x200) {
        sleep(ms);
    }
}

void terminal_print(const char *s, uint32_t color) {
    while (*s) {
        uint32_t row_before = cur_row;
        char ch = *s++;
        terminal_putchar(ch, color);

        if (ch == '\n' || cur_row != row_before) {
            video_swap(); // Если экран прокрутился — обновляем целиком
        } else {
            video_swap_rect(cur_row * LINE_H, LINE_H); // Иначе обновляем только 1 строчку (в 100 раз быстрее!)
        }
        safe_sleep(1);
    }
}

void print_uint(uint32_t num, uint32_t color) {
    char buf[16];
    int i = 0;
    if (num == 0) {
        terminal_putchar('0', color);
        return;
    }
    while (num > 0) {
        buf[i++] = (char)('0' + (num % 10));
        num /= 10;
    }
    while (i > 0) {
        terminal_putchar(buf[--i], color);
    }
}

typedef void (*cmd_handler_t)(const char *args);

typedef struct {
    const char *name;
    const char *desc;
    cmd_handler_t func;
} command_t;

static void cmd_help(const char *args);
static void cmd_clear(const char *args);
static void cmd_echo(const char *args);
static void cmd_info(const char *args);
static void cmd_reboot(const char *args);
static void cmd_shutdown(const char *args);
static void cmd_ls(const char *args);
static void cmd_cd(const char *args);
static void cmd_mkdir(const char *args);
static void cmd_rm(const char *args);
static void cmd_nano(const char *args);
static void cmd_touch(const char *args);
static void cmd_cat(const char *args);
static void cmd_write(const char *args);
static void cmd_panic(const char *args);
static void cmd_beep(const char *args);

static const command_t commands[] = {
    { "help",    "Show available commands",        cmd_help     },
    { "clear",   "Clear screen (or press Ctrl+L)", cmd_clear    },
    { "echo",    "Print text to terminal",         cmd_echo     },
    { "info",    "Show system & hardware info",    cmd_info     },
    { "reboot",  "Reboot the system",              cmd_reboot   },
    { "shutdown","Shutdown the system",            cmd_shutdown },
    { "ls",      "List files in current folder",   cmd_ls       },
    { "cd",      "Change directory",               cmd_cd       },
    { "mkdir",   "Create a new directory",         cmd_mkdir    },
    { "touch",   "Create an empty file",           cmd_touch    },
    { "write",   "Write text to a file",           cmd_write    },
    { "cat",     "Print file contents",            cmd_cat      },
    { "rm",      "Delete a file",                  cmd_rm       },
    { "nano",    "Open text editor",               cmd_nano     },
    { "panic",   "Triggers kernel panic",          cmd_panic    },
    { "beep",    "Making a beep",                  cmd_beep     }
};

#define CMD_COUNT (sizeof(commands) / sizeof(commands[0]))

static void cmd_beep(const char *args) {
    (void)args;
    
}

static void cmd_panic(const char *args) {
    (void)args;
    __asm__ volatile ("ud2"); // Вызовет исключение №6 "Invalid Opcode"
}


static void cmd_ls(const char *args) {
    (void)args;
    fat_list_dir();
}

static void cmd_cd(const char *args) {
    if (!args || args[0] == '\0') {
        fat_cd("/");
        return;
    }
    if (fat_cd(args) < 0) {
        terminal_print("Directory not found.\n", COLOR_ERR);
    }
}

static void cmd_mkdir(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: mkdir <dirname>\n", COLOR_INFO);
        return;
    }
    if (fat_mkdir(args) == 0) {
        terminal_print("Directory created.\n", COLOR_PROMPT);
    } else {
        terminal_print("Failed to create directory.\n", COLOR_ERR);
    }
}

static void cmd_rm(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: rm <filename>\n", COLOR_INFO);
        return;
    }
    if (fat_delete_file(args) == 0) {
        terminal_print("Deleted.\n", COLOR_PROMPT);
    } else {
        terminal_print("File not found.\n", COLOR_ERR);
    }
}

static void cmd_nano(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: nano <filename>\n", COLOR_INFO);
        return;
    }
    nano_open(args);
}

static void cmd_touch(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: touch <filename>\n", COLOR_INFO);
        return;
    }
    if (fat_write_file(args, 0, 0) == 0) {
        terminal_print("File created.\n", COLOR_PROMPT);
    } else {
        terminal_print("Failed to create file.\n", COLOR_ERR);
    }
}

static void cmd_write(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: write <filename> <text>\n", COLOR_INFO);
        return;
    }

    char filename[32];
    int i = 0;
    while (args[i] != '\0' && args[i] != ' ' && i < 31) {
        filename[i] = args[i];
        i++;
    }
    filename[i] = '\0';

    const char *text = (args[i] == ' ') ? &args[i + 1] : "";
    uint32_t len = 0;
    while (text[len] != '\0') len++;

    if (fat_write_file(filename, (const uint8_t *)text, len) == 0) {
        terminal_print("Saved.\n", COLOR_PROMPT);
    } else {
        terminal_print("Write error.\n", COLOR_ERR);
    }
}

static void cmd_cat(const char *args) {
    if (!args || args[0] == '\0') {
        terminal_print("Usage: cat <filename>\n", COLOR_INFO);
        return;
    }
    static uint8_t output[4096];
    int bytes = fat_read_file(args, output, sizeof(output) - 1);
    if (bytes < 0) {
        terminal_print("File not found.\n", COLOR_ERR);
        return;
    }
    output[bytes] = '\0';
    terminal_print((const char *)output, COLOR_TEXT);
    terminal_putchar('\n', COLOR_TEXT);
}
static void cmd_shutdown(const char *args) {
    (void)args;
    terminal_print("Shutdown...", COLOR_TEXT);
    outw(0xB004, 0x2000);
    outw(0x604, 0x2000);
    outw(0x4004, 0x3400);
    outw(0x600, 0x34);
}

static void cmd_help(const char *args) {
    (void)args;
    terminal_print("Available commands:\n", COLOR_INFO);
    for (uint32_t i = 0; i < CMD_COUNT; i++) {
        terminal_print("  ", COLOR_TEXT);
        terminal_print(commands[i].name, COLOR_PROMPT);
        terminal_print(" - ", COLOR_TEXT);
        terminal_print(commands[i].desc, COLOR_TEXT);
        terminal_putchar('\n', COLOR_TEXT);
    }
}

void cmd_clear(const char *args) {
    (void)args;
    terminal_clear();
}

static void cmd_echo(const char *args) {
    terminal_print(args, COLOR_TEXT);
    terminal_putchar('\n', COLOR_TEXT);
}

static void cmd_info(const char *args) {
    (void)args;

    char cpu_brand[49];
    get_cpu_brand(cpu_brand);
    char gpu_name[64];
    pci_get_gpu_info(gpu_name);
    char *cpu = cpu_brand;
    while (*cpu == ' ') {
        cpu++;
    }

    uint32_t ram_mb  = get_ram_mb();

    terminal_print("\n=== System Information ===\n", COLOR_INFO);

    terminal_print("CPU:        ", COLOR_INFO);
    terminal_print(cpu, COLOR_TEXT);
    terminal_putchar('\n', COLOR_TEXT);
    terminal_print("GPU:        ", COLOR_INFO);
    terminal_print(gpu_name, COLOR_TEXT);
    terminal_putchar('\n', COLOR_TEXT);

    terminal_print("Memory:     ", COLOR_INFO);
    if (ram_mb > 0) {
        print_uint(ram_mb, COLOR_TEXT);
        terminal_print(" MB\n", COLOR_TEXT);
    } else {
        terminal_print("Unknown\n", COLOR_TEXT);
    }

    uint16_t disk_cnt = get_bios_disk_count();
    if (disk_cnt > 0) {
        for (uint16_t d = 0; d < disk_cnt; d++) {
            terminal_print("Disk ", COLOR_INFO);
            print_uint(d, COLOR_INFO);
            terminal_print(":     ", COLOR_INFO);
            print_uint(get_bios_disk_mb(d), COLOR_TEXT);
            terminal_print(" MB\n", COLOR_TEXT);
        }
    } else {
        terminal_print("Disk:       Not detected\n", COLOR_INFO);
    }


    terminal_print("Resolution: ", COLOR_INFO);
    print_uint(scr_w, COLOR_TEXT);
    terminal_putchar('x', COLOR_TEXT);
    print_uint(scr_h, COLOR_TEXT);
    terminal_print(" (", COLOR_TEXT);
    print_uint(scr_bpp, COLOR_TEXT);
    terminal_print(" bpp)\n\n", COLOR_TEXT);
}

static void cmd_reboot(const char *args) {
    (void)args;
    terminal_print("Rebooting...\n", COLOR_ERR);
    asm volatile("cli");

    uint8_t good = 0x02;
    while (good & 0x02) {
        good = inb(0x64);
    }
    outb(0x64, 0xFE);

    uint8_t cf9 = inb(0xCF9) & ~0x06;
    outb(0xCF9, cf9 | 0x02);
    outb(0xCF9, cf9 | 0x06);

    struct {
        uint16_t limit;
        uint32_t base;
    } __attribute__((packed)) null_idtr = { 0, 0 };

    asm volatile(
        "lidt %0\n\t"
        "int $0x03"
        : : "m"(null_idtr)
    );

    // Halt if everything somehow failed
    while (1) {
        asm volatile("hlt");
    }
}

static void execute_line(char *line) {
    while (*line == ' ') line++;
    if (*line == '\0') return;

    if (history_count < HISTORY_MAX) {
        str_copy(history[history_count++], line, LINE_MAX);
    } else {
        for (uint32_t i = 0; i < HISTORY_MAX - 1; i++) {
            str_copy(history[i], history[i + 1], LINE_MAX);
        }
        str_copy(history[HISTORY_MAX - 1], line, LINE_MAX);
    }

    char *cmd = line;
    char *args = line;
    while (*args != '\0' && *args != ' ') args++;

    if (*args == ' ') {
        *args = '\0';
        args++;
        while (*args == ' ') args++;
    }

    for (uint32_t i = 0; i < CMD_COUNT; i++) {
        if (str_cmp(cmd, commands[i].name) == 0) {
            commands[i].func(args);
            return;
        }
    }

    terminal_print("Unknown command: ", COLOR_ERR);
    terminal_print(cmd, COLOR_TEXT);
    terminal_print(" (type 'help')\n", COLOR_ERR);
}

static void render_input_line(uint32_t start_row, uint32_t start_col, const char *line, uint32_t len, uint32_t pos, uint32_t prev_len) {
    uint32_t clear_to = (len > prev_len) ? len : prev_len;

    for (uint32_t i = 0; i <= clear_to; i++) {
        uint32_t total_offset = start_col + i;
        uint32_t r = start_row + (total_offset / cols);
        uint32_t c = total_offset % cols;
        if (r >= rows) break;

        char ch = (i < len) ? line[i] : ' ';
        text_buf[r][c]  = ch;
        color_buf[r][c] = COLOR_TEXT;
        draw_cell(r, c, (i == pos) ? 1 : 0);
    }
    video_swap_rect(start_row * LINE_H, LINE_H * 2);
}

static void read_line(char *line) {
    uint32_t len = 0;
    uint32_t pos = 0;
    uint32_t prev_len = 0;
    int32_t  hist_idx = (int32_t)history_count;

    uint32_t start_row = cur_row;
    uint32_t start_col = cur_col;

    line[0] = '\0';
    render_input_line(start_row, start_col, line, len, pos, prev_len);

    while (1) {
        uint8_t key = keyboard_getchar();

        if (kbd_ctrl && (key == 'l' || key == 'L')) {
            terminal_clear();
            terminal_print("os> ", COLOR_PROMPT);
            start_row = cur_row;
            start_col = cur_col;
            render_input_line(start_row, start_col, line, len, pos, len);
            continue;
        }

        if (kbd_ctrl && (key == 'c' || key == 'C')) {
            render_input_line(start_row, start_col, line, len, len + 1, len);
            cur_row = start_row + ((start_col + len) / cols);
            terminal_print("^C\n", COLOR_ERR);
            line[0] = '\0';
            return;
        }

        if (key == '\n') {
            render_input_line(start_row, start_col, line, len, len + 1, len);
            uint32_t end_offset = start_col + len;
            cur_row = start_row + (end_offset / cols);
            cur_col = end_offset % cols;
            terminal_newline();
            line[len] = '\0';
            return;
        } else if (key == KEY_LEFT) {
            if (pos > 0) {
                pos--;
                render_input_line(start_row, start_col, line, len, pos, len);
            }
        } else if (key == KEY_RIGHT) {
            if (pos < len) {
                pos++;
                render_input_line(start_row, start_col, line, len, pos, len);
            }
        } else if (key == KEY_UP) {
            if (hist_idx > 0) {
                hist_idx--;
                prev_len = len;
                str_copy(line, history[hist_idx], LINE_MAX);
                len = str_len(line);
                pos = len;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            }
        } else if (key == KEY_DOWN) {
            if (hist_idx + 1 < (int32_t)history_count) {
                hist_idx++;
                prev_len = len;
                str_copy(line, history[hist_idx], LINE_MAX);
                len = str_len(line);
                pos = len;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            } else if (hist_idx + 1 == (int32_t)history_count) {
                hist_idx++;
                prev_len = len;
                line[0] = '\0';
                len = 0;
                pos = 0;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            }
        } else if (key == '\b') {
            if (pos > 0) {
                prev_len = len;
                for (uint32_t i = pos - 1; i < len; i++) {
                    line[i] = line[i + 1];
                }
                len--;
                pos--;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            }
        } else if (key == KEY_DEL) {
            if (pos < len) {
                prev_len = len;
                for (uint32_t i = pos; i < len; i++) {
                    line[i] = line[i + 1];
                }
                len--;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            }
        } else if (key >= 32 && key <= 126 && len + 1 < LINE_MAX) {
            uint32_t max_visible = (rows - start_row) * cols - start_col - 1;
            if (len < max_visible) {
                prev_len = len;
                for (uint32_t i = len + 1; i > pos; i--) {
                    line[i] = line[i - 1];
                }
                line[pos] = (char)key;
                len++;
                pos++;
                render_input_line(start_row, start_col, line, len, pos, prev_len);
            }
        }
    }
}

void terminal_init(uint8_t *fb, uint32_t width, uint32_t height, uint8_t bpp) {
    screen  = fb;
    scr_w   = width;
    scr_h   = height;
    scr_bpp = bpp;

    cols = width / CHAR_W;
    rows = height / LINE_H;
    if (cols > MAX_COLS) cols = MAX_COLS;
    if (rows > MAX_ROWS) rows = MAX_ROWS;

    terminal_clear();
}

void terminal_run(void) {
    char line[LINE_MAX];

    terminal_print("Welcome to Custom OS Terminal!\n", COLOR_INFO);
    terminal_print("Type 'help' for a list of commands.\n\n", COLOR_TEXT);

    while (1) {
        terminal_print("os> ", COLOR_PROMPT);
        read_line(line);
        execute_line(line);
    }
}
