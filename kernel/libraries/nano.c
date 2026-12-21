#include "nano.h"
#include "fat.h"
#include "keyboard.h"
#include "terminal.h"
#include <stdint.h>

#define NANO_MAX_BUF 4096

static char text_buf[NANO_MAX_BUF];
static uint32_t text_len = 0;
static uint32_t cursor_pos = 0;

// Перерисовка экрана редактора
static void nano_render(const char *filename, const char *status_msg) {
    // Очищаем экран (если у вас есть функция terminal_clear() в terminal.c — используйте её)
    extern void terminal_clear(void);
    terminal_clear();

    // Верхняя панель (Header)
    terminal_print("=== MYOS NANO 1.0  |  File: ", COLOR_INFO);
    terminal_print(filename, COLOR_WARN);
    terminal_print(" ===\n\n", COLOR_INFO);

    // Вывод текста с визуальным курсором '_'
    for (uint32_t i = 0; i <= text_len; i++) {
        if (i == cursor_pos) {
            terminal_putchar('_', COLOR_SUCCESS); // Курсор в текущей позиции
        }
        if (i < text_len) {
            terminal_putchar(text_buf[i], COLOR_TEXT);
        }
    }

    // Нижняя панель подсказок (Footer)
    terminal_print("\n\n--------------------------------------------------\n", COLOR_INFO);
    terminal_print("[Ctrl+S] Save    [Ctrl+X / ESC] Exit\n", COLOR_INFO);
    if (status_msg && status_msg[0] != '\0') {
        terminal_print(status_msg, COLOR_SUCCESS);
        terminal_putchar('\n', COLOR_TEXT);
    }
}

void nano_open(const char *filename) {
    if (!filename || filename[0] == '\0') {
        terminal_print("Usage: nano <filename>\n", COLOR_WARN);
        return;
    }

    // Загружаем существующий файл, если он есть на диске
    int bytes = fat_read_file(filename, (uint8_t *)text_buf, NANO_MAX_BUF - 1);
    if (bytes >= 0) {
        text_len = (uint32_t)bytes;
    } else {
        text_len = 0; // Новый пустой файл
    }
    text_buf[text_len] = '\0';
    cursor_pos = text_len;

    const char *status = (bytes >= 0) ? "[ File loaded ]" : "[ New file ]";
    nano_render(filename, status);

    while (1) {
        char c = keyboard_getchar();

        // Выход: Ctrl+X (kbd_ctrl && 'x') или клавиша ESC (27)
        if ((kbd_ctrl && (c == 'x' || c == 'X')) || c == 27) {
            extern void terminal_clear(void);
            terminal_clear();
            return;
        }

        // Сохранение: Ctrl+S
        if (kbd_ctrl && (c == 's' || c == 'S')) {
            if (fat_write_file(filename, (const uint8_t *)text_buf, text_len) == 0) {
                nano_render(filename, "[ Saved to FAT16 disk! ]");
            } else {
                nano_render(filename, "[ Save ERROR! ]");
            }
            continue;
        }

        // Перемещение курсора влево/вправо
        if ((uint8_t)c == KEY_LEFT) {
            if (cursor_pos > 0) cursor_pos--;
            nano_render(filename, "");
            continue;
        }
        if ((uint8_t)c == KEY_RIGHT) {
            if (cursor_pos < text_len) cursor_pos++;
            nano_render(filename, "");
            continue;
        }

        // Удаление символа перед курсором (Backspace)
        if (c == '\b') {
            if (cursor_pos > 0) {
                for (uint32_t i = cursor_pos - 1; i < text_len; i++) {
                    text_buf[i] = text_buf[i + 1];
                }
                text_len--;
                cursor_pos--;
            }
            nano_render(filename, "");
            continue;
        }

        // Вставка символа или перевода строки Enter
        if ((c == '\n' || (c >= 32 && c <= 126)) && text_len + 1 < NANO_MAX_BUF) {
            for (uint32_t i = text_len + 1; i > cursor_pos; i--) {
                text_buf[i] = text_buf[i - 1];
            }
            text_buf[cursor_pos] = c;
            text_len++;
            cursor_pos++;
            nano_render(filename, "");
        }
    }
}
