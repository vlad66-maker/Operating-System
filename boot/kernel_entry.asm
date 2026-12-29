[bits 32]
[extern kmain]
[extern _bss_start]
[extern _bss_end]

; === ЗАГОЛОВОК MULTIBOOT2 (для GRUB2 UEFI / BIOS) ===
section .multiboot
align 8
mb2_header_start:
    dd 0xE85250D6                                   ; Магическое число Multiboot2
    dd 0                                            ; Архитектура: 0 = 32-bit i386
    dd mb2_header_end - mb2_header_start            ; Длина заголовка
    dd -(0xE85250D6 + 0 + (mb2_header_end - mb2_header_start)) ; Контрольная сумма

    ; Тег запроса графического режима (Framebuffer tag = 5)
    align 8
    dw 5                                            ; Тип тега: Framebuffer
    dw 1                                            ; Флаг 1 = желаемый режим (если нет 1080p, GRUB даст лучший доступный)
    dd 20                                           ; Размер тега (20 байт)
    dd 1920                                         ; Ширина 1920
    dd 1080                                         ; Высота 1080
    dd 32                                           ; Глубина цвета (32 бита)

    ; Завершающий тег (End tag = 0)
    align 8
    dw 0
    dw 0
    dd 8
mb2_header_end:

; === ТОЧКА ВХОДА В ЯДРО ===
section .text
global _start
_start:
    cli
    cld

    mov esp, 0x200000

    push ebx
    push eax

    mov edi, _bss_start
    mov ecx, _bss_end
    sub ecx, edi
    xor eax, eax
    rep stosb

    pop eax
    pop ebx
    push ebx
    push eax
    call kmain

.halt:
    cli
    hlt
    jmp .halt

; === Обработчики прерываний ===
extern irq1_handler_c
global irq1_stub
irq1_stub:
    pushad
    cld
    call irq1_handler_c
    popad
    iretd

extern timer_handler
global irq0_stub
irq0_stub:
    pushad
    cld
    call timer_handler
    popad
    iretd
