.section .text.startup
.global _start
.extern main

_start:
	call main
	mov ebx, eax
	mov eax, 2
	int 0x80

1:
	hlt
	jmp 1b
