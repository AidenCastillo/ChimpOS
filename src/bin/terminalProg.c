#include "syscalls.h"

int main(void) {
    syscall_write("Hello from user program terminalProg!\n");
    return 0;
}
