.section .text.startup
.global _start
.extern main

.equ SYSCALL_EXIT, 1

_start:
	call main
	mov ebx, eax
	mov eax, SYSCALL_EXIT
	int 0x80

1:
	hlt
	jmp 1b
