#include "syscalls.h"
#include "terminal.h"

extern uint8_t __user_text_start[];
extern uint8_t __user_data_start[];
extern uint8_t __user_stack_start[];
extern uint8_t __user_stack_end[];
extern void user_mode_return(void);

void syscall_handler(registers_t* regs) {
    switch (regs->eax) {
        case SYSCALL_WRITE: {
            const char* text = (const char*)regs->ebx;
            uintptr_t address = (uintptr_t)text;
            uintptr_t end;
            uintptr_t remaining;

            if (address >= (uintptr_t)__user_text_start &&
                address < (uintptr_t)__user_text_start + 4096u) {
                end = (uintptr_t)__user_text_start + 4096u;
            } else if (address >= (uintptr_t)__user_data_start &&
                address < (uintptr_t)__user_data_start + 4096u) {
                end = (uintptr_t)__user_data_start + 4096u;
            } else if (address >= (uintptr_t)__user_stack_start &&
                address < (uintptr_t)__user_stack_end) {
                end = (uintptr_t)__user_stack_end;
            } else {
                regs->eax = (uint32_t)-1;
                break;
            }

            remaining = end - address;
            for (uintptr_t i = 0; i < remaining; i++) {
                if (text[i] == '\0') {
                    terminal_write(text, i);
                    regs->eax = (uint32_t)i;
                    return;
                }
            }
            regs->eax = (uint32_t)-1;
            break;
        }
        case SYSCALL_EXIT:
            regs->eax = regs->ebx;
            regs->eip = (uint32_t)(uintptr_t)user_mode_return;
            regs->cs = 0x08u;
            break;
        default:
            regs->eax = (uint32_t)-1;
    }
}
