
BITS 16
ORG 0x7C00

KERNEL_OFFSET  equ 0x10000
DISK_INFO_ADDR equ 0x0520
VBE_INFO_ADDR  equ 0x0600
RAM_COUNT_ADDR equ 0x0700
RAM_TABLE_ADDR equ 0x0704

start:
        cli
        xor ax, ax
        mov ds, ax
        mov es, ax
        mov ss, ax
        mov sp, 0x7C00
        mov [BOOT_DRIVE], dl
        sti

        mov ax, 0x0E41
        xor bx, bx
        int 0x10

        mov word [RAM_COUNT_ADDR], 0
        xor ebx, ebx
        xor bp, bp
        mov di, RAM_TABLE_ADDR
        mov si, 128

.e820_loop:
        cmp di, 0x0FC8
        jae .e820_done
        mov dword [di + 16], 0
        mov dword [di + 20], 1
        mov eax, 0xE820
        mov edx, 0x534D4150
        mov ecx, 24
        int 0x15
        jc .e820_done
        cmp eax, 0x534D4150
        jne .e820_done

        cmp dword [di + 16], 1
        jne .e820_skip

        inc bp
        add di, 24
        cmp di, 0x0FE0
        jae .e820_done

.e820_skip:
        dec si
        jz .e820_done
        test ebx, ebx
        jnz .e820_loop

.e820_done:
        mov [RAM_COUNT_ADDR], bp
        mov dl, 0x80
        mov di, DISK_INFO_ADDR + 2
        xor cx, cx

.disk_loop:
        push cx
        push dx
        push di

        mov word [0x0580], 30
        mov si, 0x0580
        mov ah, 0x48
        int 0x13

        pop di
        pop dx
        pop cx
        jc .disk_next

        mov eax, [0x0580 + 16]
        mov [di], eax
        mov eax, [0x0580 + 20]
        mov [di + 4], eax

        add di, 8
        inc cx

.disk_next:
        inc dl
        cmp dl, 0x84
        jb .disk_loop

        mov [DISK_INFO_ADDR], cx
        mov si, dap
        mov ah, 0x42
        mov dl, [BOOT_DRIVE]
        int 0x13
        jc err_disk

        mov ax, 0x0E42
        xor bx, bx
        int 0x10
        call vbe_init

        cli

        in al, 0x92
        or al, 2
        out 0x92, al

        mov si, gdt_start
        mov di, 0x0500
        mov cx, gdt_end - gdt_start
        rep movsb

        lgdt [gdt_descriptor]

        mov eax, cr0
        or eax, 1
        mov cr0, eax

        mov al, 'G'
        out 0xE9, al

        jmp dword CODE_SEG:init_pm

err_disk:
        mov ax, 0x0E44
        int 0x10
        cli
.disk_halt:
        hlt
        jmp .disk_halt

.error_halt:
        hlt
        jmp .error_halt

vbe_init:
        mov ax, 0x4F01
        mov cx, 0x118
        mov di, VBE_INFO_ADDR
        int 0x10
        cmp ax, 0x004F
        jne err_halt

        mov ax, 0x4F02
        mov bx, 0x118 | 0x4000
        int 0x10
        cmp ax, 0x004F
        jne err_halt
        ret

err_halt:
        mov ax, 0x0E45
        int 0x10
        cli
        hlt
        jmp err_halt

BOOT_DRIVE db 0

align 4
dap:
        db 0x10
        db 0
        dw 57
        dw 0x0000
        dw 0x1000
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

        mov al, 'P'
        out 0xE9, al

        mov al, 'C'
        out 0xE9, al

        push VBE_INFO_ADDR
        call KERNEL_OFFSET

.halt:
        hlt
        jmp .halt

times 510-($-$$) db 0
dw 0xAA55
