BITS 16
ORG 0x7C00

KERNEL_OFFSET  equ 0x1000
VBE_INFO_ADDR  equ 0x0600       ; 0x0600..0x06FF (256 байт под структуру VBE)
RAM_COUNT_ADDR equ 0x0700       ; 0x0700..0x0701 (2 байта: количество записей E820)
RAM_TABLE_ADDR equ 0x0704       ; 0x0704..0x0FFF (таблица регионов памяти по 24 байта)

start:
        cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        mov [BOOT_DRIVE], dl

        call vbe_init           ; Включаем VBE (пока мы в 16-бит Real Mode)
        sti

        ; --- Получаем 64-битную карту памяти через BIOS INT 0x15 (EAX = 0xE820) ---
        xor ebx, ebx
        xor bp, bp
        mov di, RAM_TABLE_ADDR

.e820_loop:
        mov eax, 0xE820
        mov edx, 0x534D4150
        mov ecx, 24
        mov dword [di + 20], 1
        int 0x15
        jc .e820_done
        cmp eax, 0x534D4150
        jne .e820_done

        inc bp
        add di, 24
        test ebx, ebx
        jnz .e820_loop

.e820_done:
        mov [RAM_COUNT_ADDR], bp

        ; Читаем ядро с диска через LBA (int 0x13, ah = 0x42)
        mov si, dap
        mov ah, 0x42
        mov dl, [BOOT_DRIVE]
        int 0x13
        jc disk_error

        cli

        ; Включаем линию A20
        in al, 0x92
        or al, 2
        out 0x92, al

        ; Загружаем GDT (0x0500..0x0517) и переходим в 32-битный Protected Mode
        mov si, gdt_start
        mov di, 0x0500
        mov cx, gdt_end - gdt_start
        rep movsb

        lgdt [gdt_descriptor]

        mov eax, cr0
        or eax, 1
        mov cr0, eax

        jmp CODE_SEG:init_pm

; --- ПОДПРОГРАММА НАСТРОЙКИ VBE ---
vbe_init:
        mov ax, 0x4F01
        mov cx, 0x118
        mov di, VBE_INFO_ADDR
        int 0x10
        cmp ax, 0x004F
        jne vbe_error

        mov ax, 0x4F02
        mov bx, 0x118 | 0x4000
        int 0x10
        cmp ax, 0x004F
        jne vbe_error

        ret

vbe_error:
        mov ah, 0x0E
        mov al, 'V'
        int 0x10
        cli
        hlt
        jmp vbe_error

disk_error:
        mov ah, 0x0E
        mov al, 'E'
        int 0x10
        cli
        hlt
        jmp disk_error

BOOT_DRIVE db 0

align 4
dap:
        db 0x10
        db 0
        dw 45
        dw KERNEL_OFFSET
        dw 0x0000
        dq 1

gdt_start:
        dq 0x0

gdt_code:
        dw 0xFFFF
        dw 0x0000
        db 0x00
        db 10011010b
        db 11001111b
        db 0x00

gdt_data:
        dw 0xFFFF
        dw 0x0000
        db 0x00
        db 10010010b
        db 11001111b
        db 0x00

gdt_end:

gdt_descriptor:
        dw gdt_end - gdt_start - 1
        dd 0x0500

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

[bits 32]
init_pm:
        mov ax, DATA_SEG
        mov ds, ax
        mov ss, ax
        mov es, ax
        mov fs, ax
        mov gs, ax

        mov ebp, 0x90000
        mov esp, ebp

        push VBE_INFO_ADDR
        call KERNEL_OFFSET

.halt:
        hlt
        jmp .halt

times 510 - ($ - $$) db 0
dw 0xAA55
