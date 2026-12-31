#include "syscalls.h"

static const char userland_message[]
	__attribute__((section(".userrodata"), used)) =
		"Hello from ring 3 via int 0x80!\n";

void userland_entry(void)
	__attribute__((section(".usertext"), used, noreturn));

void userland_entry(void)
{
	syscall_write(userland_message);
	syscall_exit(42);

	for (;;) {
		__asm__ volatile ("hlt");
	}
}
