[bits 32]
[extern kmain]

global _start
_start:
    mov eax, [esp + 4]
    push eax
    call kmain

    add esp, 4
    jmp $

extern irq1_handler_c
global irq1_stub

irq1_stub:
    pushad              ; сохраняем все регистры общего назначения
    call irq1_handler_c ; вызываем обработчик на C
    popad               ; восстанавливаем регистры
    iretd               ; возврат из прерывания (32-бит)

extern timer_handler
global irq0_stub

irq0_stub:
    pushad
    call timer_handler
    popad
    iretd
