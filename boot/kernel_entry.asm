
[bits 32]
[extern kmain]

global _start

_start:
    mov al, 'K'
    out 0xE9, al

    mov eax, [esp + 4]
    push eax
    call kmain

    add esp, 4
    jmp $

extern irq1_handler_c
global irq1_stub

irq1_stub:
    pushad
    call irq1_handler_c
    popad
    iretd

extern timer_handler
global irq0_stub

irq0_stub:
    pushad
    call timer_handler
    popad
    iretd
