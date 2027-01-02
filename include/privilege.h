#ifndef PRIVILEGE_H
#define PRIVILEGE_H

#include <stddef.h>

int privilege_initialize(void);
void userland_demo_run(void);
int exec_user_binary(const void* image, size_t size);
int exec_user_elf(const void* image, size_t size);
void privilege_user_exit(void);

#endif
