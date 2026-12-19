BITS 16
ORG 0x7C00

KERNEL_OFFSET equ 0x1000

start:
	cli
	xor ax,ax
	mov ds,ax
	mov es,ax
	mov ss,ax
	mov sp,0x7C00
	mov [BOOT_DRIVE], dl
	sti

	mov bx,KERNEL_OFFSET
	mov ah,0x02
	mov al, 15              ; читаем 15 секторов (с запасом для C-ядра)
        mov ch, 0               ; цилиндр 0
        mov dh, 0               ; головка 0
        mov cl, 2               ; начинаем со 2-го сектора (1-й — это сам бутсектор)
        mov dl, [BOOT_DRIVE]    ; номер диска
        int 0x13
        jc disk_error
	cli

	in al,0x92
	or al,2
	out 0x92,al

	lgdt [gdt_descriptor]

	mov eax, cr0
	or eax,1
	mov cr0,eax

	jmp CODE_SEG:init_pm

disk_error:
	mov ah,0x0E
	mov al,'E'
	int 0x10
BOOT_DRIVE db 0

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
	dw gdt_end -gdt_start - 1
	dd gdt_start

CODE_SEG equ gdt_code - gdt_start
DATA_SEG equ gdt_data - gdt_start

[bits 32]
init_pm:
	mov ax,DATA_SEG
	mov ds, ax
        mov ss, ax
        mov es, ax
        mov fs, ax
        mov gs, ax

	mov ebp, 0x90000
	mov esp,ebp


	call KERNEL_OFFSET

.halt:
	hlt
	jmp .halt

times 510 - ($ - $$) db 0
dw 0xAA55
