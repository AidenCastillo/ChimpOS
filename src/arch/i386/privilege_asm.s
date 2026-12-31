.section .text
.global load_gdt
.type load_gdt, @function
load_gdt:
	mov eax, [esp + 4]
	lgdt [eax]
	push 0x08
	push offset gdt_flush
	retf
gdt_flush:
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	mov ss, ax
	ret

.global load_idt
.type load_idt, @function
load_idt:
	mov eax, [esp + 4]
	lidt [eax]
	ret

.global load_task_register
.type load_task_register, @function
load_task_register:
	mov ax, [esp + 4]
	ltr ax
	ret

.global syscall_interrupt
.type syscall_interrupt, @function
syscall_interrupt:
	push 0
	push 0x80
	pusha
	xor eax, eax
	mov ax, ds
	push eax
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	push esp
	call syscall_handler
	add esp, 4
	pop eax
	mov ds, ax
	mov es, ax
	popa
	add esp, 8
	iret

.global enter_user_mode
.type enter_user_mode, @function
enter_user_mode:
	push ebp
	push ebx
	push esi
	push edi
	mov [privilege_resume_esp], esp

	mov eax, [esp + 20]
	mov edx, [esp + 24]
	push 0x23
	push edx
	push 0x02
	push 0x1b
	push eax
	mov ax, 0x23
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	iret

.global user_mode_return
.type user_mode_return, @function
user_mode_return:
	mov esp, [privilege_resume_esp]
	pop edi
	pop esi
	pop ebx
	pop ebp
	ret
