#include <stdint.h>

void kmain() {
	volatile uint16_t* vga=(volatile uint16_t*)0xB8000;
	for (int i=0;i<80*25;i++) {
		vga[i]=(0x07 <<8) | ' ';
	}
	const char* msg = "Hello from 32-bit C Kernel!";
    	for (int i = 0; msg[i] != '\0'; i++) {
        	vga[i] = (0x0A << 8) | (uint8_t)msg[i];
    	}
}
