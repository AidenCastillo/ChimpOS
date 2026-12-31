#include "syscalls.h"
#include "terminal.h"

extern uint8_t __user_text_start[];
extern uint8_t __user_data_start[];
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
        case SYSCALL_WRITE_INT: {
            int32_t value = (int32_t)regs->ebx;
            char buffer[12];
            int i = 11;
            buffer[i] = '\0';

            // Handle INT32_MIN safely without signed overflow
            uint32_t uval = (value < 0) ? (0u - (uint32_t)value) : (uint32_t)value;

            do {
                buffer[--i] = (char)('0' + (uval % 10u));
                uval /= 10u;
            } while (uval > 0);

            if (value < 0) {
                buffer[--i] = '-';
            }

            size_t len = (size_t)(11 - i);
            terminal_write(&buffer[i], len);
            regs->eax = (uint32_t)len;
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
