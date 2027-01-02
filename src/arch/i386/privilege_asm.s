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

.extern timer_irq_handler
.extern process_yield_handler
.extern process_run_current

.global timer_irq_interrupt
.type timer_irq_interrupt, @function
timer_irq_interrupt:
	push 0
	push 32
	pusha
	jmp interrupt_save_segments_timer

.global process_yield_interrupt
.type process_yield_interrupt, @function
process_yield_interrupt:
	push 0
	push 0x81
	pusha
	jmp interrupt_save_segments_yield

interrupt_save_segments_timer:
	xor eax, eax
	mov ax, ds
	push eax
	mov ax, es
	push eax
	mov ax, fs
	push eax
	mov ax, gs
	push eax
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	push esp
	call timer_irq_handler
	add esp, 4
	mov esp, eax
	jmp interrupt_restore_context

interrupt_save_segments_yield:
	xor eax, eax
	mov ax, ds
	push eax
	mov ax, es
	push eax
	mov ax, fs
	push eax
	mov ax, gs
	push eax
	mov ax, 0x10
	mov ds, ax
	mov es, ax
	mov fs, ax
	mov gs, ax
	push esp
	call process_yield_handler
	add esp, 4
	mov esp, eax

interrupt_restore_context:
	pop eax
	mov gs, ax
	pop eax
	mov fs, ax
	pop eax
	mov es, ax
	pop eax
	mov ds, ax
	popa
	add esp, 8
	iret

.global process_bootstrap
.type process_bootstrap, @function
process_bootstrap:
	call process_run_current
1:
	int 0x81
	jmp 1b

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
/*
Exceptions 6, 13, and 14:
   6  = Invalid Opcode (#UD), no CPU error code
   13 = General Protection Fault (#GP), CPU pushes error code
   14 = Page Fault (#PF), CPU pushes error code
*/

.extern exception_handler

.global invalid_opcode_interrupt
.type invalid_opcode_interrupt, @function
invalid_opcode_interrupt:
    push 0
    push 6
    jmp exception_common

.global general_protection_interrupt
.type general_protection_interrupt, @function
general_protection_interrupt:
    /* push 0 */
    push 13
    jmp exception_common

.global page_fault_interrupt
.type page_fault_interrupt, @function
page_fault_interrupt:
    /* push 0 */
    push 14
    jmp exception_common

.global exception_common
.type exception_common, @function
exception_common:
    /* save general purpose registers */
    pusha
    /* Save segment registers as 32-bit stack entries */
    xor eax, eax
    mov ax, ds
    push eax

    xor eax, eax
    mov ax, es
    push eax

    xor eax, eax
    mov ax, fs
    push eax

    xor eax, eax
    mov ax, gs
    push eax

    /* Switch to kernel data segments */
    mov ax, 0x10
    mov ds, ax
    mov es, ax
    mov fs, ax
    mov gs, ax

    /* Pass pointer to saved exception frame */
    push esp
    call exception_handler
    add esp, 4

    /* Restore segment registers */
    pop eax
    mov gs, ax

    pop eax
    mov fs, ax

    pop eax
    mov es, ax

    pop eax
    mov ds, ax

    /* Restore general-purpose registers */
    popa

    /* Remove exception vector and error code */
    add esp, 8

    /* Return from exception */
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
	push 0x202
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
