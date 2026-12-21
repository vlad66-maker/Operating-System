// keyboard.c
#include "keyboard.h"
#include "asm_functions.h"
#include "video.h"

#define KBD_BUFFER_SIZE 128

static volatile uint8_t kbd_buffer[KBD_BUFFER_SIZE];
static volatile uint8_t head = 0;
static volatile uint8_t tail = 0;

volatile uint8_t kbd_ctrl  = 0;
volatile uint8_t kbd_alt   = 0;
volatile uint8_t kbd_shift = 0;

static uint8_t caps_lock = 0;
static uint8_t e0_prefix = 0;
static const char scancode_lower[128] = {
    0,  27, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0', '-', '=', '\b',
    '\t','q', 'w', 'e', 'r', 't', 'y', 'u', 'i', 'o', 'p', '[', ']', '\n',
    0,   'a', 's', 'd', 'f', 'g', 'h', 'j', 'k', 'l', ';', '\'','`',
    0,   '\\','z', 'x', 'c', 'v', 'b', 'n', 'm', ',', '.', '/', 0,
    '*', 0,   ' '
};

static const char scancode_upper[128] = {
    0,  27, '!', '@', '#', '$', '%', '^', '&', '*', '(', ')', '_', '+', '\b',
    '\t','Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', '{', '}', '\n',
    0,   'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', ':', '"', '~',
    0,   '|', 'Z', 'X', 'C', 'V', 'B', 'N', 'M', '<', '>', '?', 0,
    '*', 0,   ' '
};

static void buffer_push(char c) {
    uint8_t next = (head + 1) % KBD_BUFFER_SIZE;
    if (next != tail) {
        kbd_buffer[head] = c;
        head = next;
    }
}

// Вызывается из irq1_stub при каждом нажатии или отпускании клавиши
void irq1_handler_c(void) {
     uint8_t sc = inb(0x60);

    if (sc == 0xE0) {
        e0_prefix = 1;
        outb(0x20, 0x20);
        return;
    }

    // 2. Обработка расширенных клавиш (после 0xE0)
    if (e0_prefix) {
        e0_prefix = 0; // сбрасываем префикс

        if (sc == 0x1D)      kbd_ctrl = 1; // Right Ctrl нажат
        else if (sc == 0x9D) kbd_ctrl = 0; // Right Ctrl отпущен
        else if (sc == 0x38) kbd_alt  = 1; // Right Alt (AltGr) нажат
        else if (sc == 0xB8) kbd_alt  = 0; // Right Alt отпущен
        else if ((sc & 0x80) == 0) {       // Нажатие стрелок / Delete
            switch (sc) {
                case 0x48: buffer_push(KEY_UP);    break;
                case 0x50: buffer_push(KEY_DOWN);  break;
                case 0x4B: buffer_push(KEY_LEFT);  break;
                case 0x4D: buffer_push(KEY_RIGHT); break;
                case 0x53: buffer_push(KEY_DEL);   break;
            }
        }
        outb(0x20, 0x20);
        return;
    }

    // 3. Обработка обычных модификаторов (Left Shift, Left Ctrl, Left Alt, Caps Lock)
    if (sc == 0x2A || sc == 0x36)      kbd_shift = 1;
    else if (sc == 0xAA || sc == 0xB6) kbd_shift = 0;
    else if (sc == 0x1D)               kbd_ctrl  = 1; // Left Ctrl нажат
    else if (sc == 0x9D)               kbd_ctrl  = 0; // Left Ctrl отпущен
    else if (sc == 0x38)               kbd_alt   = 1; // Left Alt нажат
    else if (sc == 0xB8)               kbd_alt   = 0; // Left Alt отпущен
    else if (sc == 0x3A)               caps_lock = !caps_lock;
    else if ((sc & 0x80) == 0 && sc < 128) {
        char ch = kbd_shift ? scancode_upper[sc] : scancode_lower[sc];

        if (caps_lock) {
            if (ch >= 'a' && ch <= 'z') ch -= 32;
            else if (ch >= 'A' && ch <= 'Z') ch += 32;
        }

        // Пример комбинации Ctrl+L (очистка экрана) или Ctrl+C:
        // Если зажат Ctrl, можно проверять (kbd_ctrl && ch == 'l') прямо в консоли
        if (ch != 0) {
            buffer_push((uint8_t)ch);
        }
    }

    outb(0x20, 0x20);
}

char keyboard_getchar(void) {
    while (head == tail) {
        __asm__ volatile ("hlt"); // ждём следующее прерывание без нагрузки на CPU
    }
    char c = kbd_buffer[tail];
    tail = (tail + 1) % KBD_BUFFER_SIZE;
    return c;
}

void keyboard_readline(uint8_t *screen, int32_t x, int32_t y, char *buffer, uint32_t max_len, uint32_t color) {
    uint32_t idx = 0;
    int32_t cur_x = x;

    while (1) {
        char c = keyboard_getchar();

        if (c == '\n') {
            buffer[idx] = '\0';
            return;
        } else if (c == '\b') {
            if (idx > 0) {
                idx--;
                cur_x -= 8;
                // Стираем последний символ чёрным квадратом 8x8
                for (int32_t dy = 0; dy < 8; dy++) {
                    for (int32_t dx = 0; dx < 8; dx++) {
                        put_pixel(screen, cur_x + dx, y + dy, 0x000000);
                    }
                }
            }
        } else if (idx + 1 < max_len) {
            buffer[idx++] = c;
            char tmp[2] = { c, '\0' };
            draw_string(screen, cur_x, y, tmp, color);
            cur_x += 8;
        }
    }
}

void keyboard_init(void) {
    kbd_ctrl  = 0;
    kbd_alt   = 0;
    kbd_shift = 0;
    caps_lock = 0;
    e0_prefix = 0;
    head      = 0;
    tail      = 0;

    // Вычитываем все застрявшие байты из контроллера PS/2
    while (inb(0x64) & 0x01) {
        inb(0x60);
    }
}
