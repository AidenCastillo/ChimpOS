#include "syscalls.h"

static const char userland_message[]
	__attribute__((section(".userrodata"), used)) =
		"Hello from ring 3 via int 0x80!\n";

void userland_entry(void)
	__attribute__((section(".usertext"), used, noreturn));

void userland_entry(void)
{

    /* Vector 6: #UD */
    // __asm__ volatile ("ud2");

    /* Vector 13: #GP — CLI is not allowed at CPL 3 with IOPL 0 */
    // __asm__ volatile ("cli");

    /* Vector 14: #PF — try writing to the user code page, which is read-only */
    // *(volatile uint32_t*)0x00206000u = 0;


	syscall_write(userland_message);
	syscall_exit(42);

	for (;;) {
		__asm__ volatile ("hlt");
	}
}
