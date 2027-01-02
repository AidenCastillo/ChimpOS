#include <stddef.h>
#include <stdint.h>

#include "privilege.h"
#include "elf.h"
#include "memory.h"
#include "process.h"
#include "terminal.h"

#define PAGE_SIZE 4096u
#define PAGE_PRESENT 0x001u
#define PAGE_WRITABLE 0x002u
#define PAGE_USER 0x004u

#define KERNEL_CODE_SELECTOR 0x08u
#define KERNEL_DATA_SELECTOR 0x10u
#define TSS_SELECTOR 0x28u

typedef struct __attribute__((packed)) {
	uint16_t limit_low;
	uint16_t base_low;
	uint8_t base_middle;
	uint8_t access;
	uint8_t granularity;
	uint8_t base_high;
} gdt_entry_t;

typedef struct __attribute__((packed)) {
	uint16_t limit;
	uint32_t base;
} table_pointer_t;

typedef struct __attribute__((packed)) {
	uint16_t previous_task;
	uint16_t padding_start;
	uint32_t esp0;
	uint16_t ss0;
	uint16_t padding0;
	uint32_t esp1;
	uint16_t ss1;
	uint16_t padding1;
	uint32_t esp2;
	uint16_t ss2;
	uint16_t padding2;
	uint32_t cr3;
	uint32_t eip;
	uint32_t eflags;
	uint32_t eax;
	uint32_t ecx;
	uint32_t edx;
	uint32_t ebx;
	uint32_t esp;
	uint32_t ebp;
	uint32_t esi;
	uint32_t edi;
	uint16_t es;
	uint16_t padding3;
	uint16_t cs;
	uint16_t padding4;
	uint16_t ss;
	uint16_t padding5;
	uint16_t ds;
	uint16_t padding6;
	uint16_t fs;
	uint16_t padding7;
	uint16_t gs;
	uint16_t padding8;
	uint16_t ldt;
	uint16_t padding9;
	uint16_t trap;
	uint16_t iomap_base;
} tss_entry_t;

typedef struct __attribute__((packed)) {
	uint16_t offset_low;
	uint16_t selector;
	uint8_t zero;
	uint8_t flags;
	uint16_t offset_high;
} idt_entry_t;

static gdt_entry_t gdt[6];
static table_pointer_t gdt_pointer;
static tss_entry_t tss;
static idt_entry_t idt[256];
static table_pointer_t idt_pointer;

static uint32_t page_directory[1024] __attribute__((aligned(PAGE_SIZE)));
static uint32_t page_tables[4][1024] __attribute__((aligned(PAGE_SIZE)));
static uint8_t kernel_interrupt_stack[PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
static uint8_t user_data[PAGE_SIZE]
	__attribute__((section(".userdata"), aligned(PAGE_SIZE), used));
static uint8_t user_stack[PAGE_SIZE]
	__attribute__((section(".userstack"), aligned(PAGE_SIZE), used));

#define USER_ADDRESS_SPACE_COUNT 8u

typedef struct {
	uint32_t page_directory[1024] __attribute__((aligned(PAGE_SIZE)));
	uint32_t page_table[1024] __attribute__((aligned(PAGE_SIZE)));
	uint8_t text_page[PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
	uint8_t data_page[PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
	uint8_t stack_page[PAGE_SIZE] __attribute__((aligned(PAGE_SIZE)));
	int allocated;
} user_address_space_t;

static user_address_space_t user_address_spaces[USER_ADDRESS_SPACE_COUNT];
static user_address_space_t* active_user_address_space;

volatile uint32_t privilege_resume_esp;

extern void load_gdt(const table_pointer_t* pointer);
extern void load_idt(const table_pointer_t* pointer);
extern void load_task_register(uint16_t selector);
extern void syscall_interrupt(void);
extern int enter_user_mode(uint32_t entry, uint32_t stack);
extern void user_mode_return(void);

extern void invalid_opcode_interrupt(void);
extern void general_protection_interrupt(void);
extern void page_fault_interrupt(void);
extern void timer_irq_interrupt(void);
extern void process_yield_interrupt(void);

extern void exception_handler(uint32_t* frame);

extern uint8_t __user_text_start[];
extern uint8_t __user_text_end[];
extern uint8_t __user_data_start[];
extern uint8_t __user_data_end[];
extern uint8_t __user_stack_start[];
extern uint8_t __user_stack_end[];
extern uint8_t __kernel_end[];

static void gdt_set_gate(unsigned int index, uint32_t base, uint32_t limit,
	uint8_t access, uint8_t granularity)
{
	gdt[index].base_low = (uint16_t)(base & 0xffffu);
	gdt[index].base_middle = (uint8_t)((base >> 16) & 0xffu);
	gdt[index].base_high = (uint8_t)((base >> 24) & 0xffu);
	gdt[index].limit_low = (uint16_t)(limit & 0xffffu);
	gdt[index].granularity = (uint8_t)(((limit >> 16) & 0x0fu) |
		(granularity & 0xf0u));
	gdt[index].access = access;
}

static void idt_set_gate(unsigned int index, uintptr_t handler, uint16_t selector,
	uint8_t flags)
{
	idt[index].offset_low = (uint16_t)(handler & 0xffffu);
	idt[index].selector = selector;
	idt[index].zero = 0;
	idt[index].flags = flags;
	idt[index].offset_high = (uint16_t)((handler >> 16) & 0xffffu);
}

static void initialize_gdt(void)
{
	gdt_pointer.limit = sizeof(gdt) - 1;
	gdt_pointer.base = (uint32_t)(uintptr_t)gdt;

	gdt_set_gate(1, 0, 0xffffffffu, 0x9au, 0xcfu);
	gdt_set_gate(2, 0, 0xffffffffu, 0x92u, 0xcfu);
	gdt_set_gate(3, 0, 0xffffffffu, 0xfau, 0xcfu);
	gdt_set_gate(4, 0, 0xffffffffu, 0xf2u, 0xcfu);

	tss.ss0 = KERNEL_DATA_SELECTOR;
	tss.esp0 = (uint32_t)(uintptr_t)(kernel_interrupt_stack + sizeof(kernel_interrupt_stack));
	tss.iomap_base = sizeof(tss);
	gdt_set_gate(5, (uint32_t)(uintptr_t)&tss, sizeof(tss) - 1, 0x89u, 0x00u);

	load_gdt(&gdt_pointer);
	load_task_register(TSS_SELECTOR);
}


static void initialize_idt(void)
{
    for (size_t i = 0; i < sizeof(idt) / sizeof(idt[0]); i++) {
        idt[i].offset_low = 0;
        idt[i].selector = 0;
        idt[i].zero = 0;
        idt[i].flags = 0;
        idt[i].offset_high = 0;
    }

    /* CPU exceptions: kernel-only interrupt gates */
    idt_set_gate(6u,
        (uintptr_t)invalid_opcode_interrupt,
        KERNEL_CODE_SELECTOR, 0x8eu);

    idt_set_gate(13u,
        (uintptr_t)general_protection_interrupt,
        KERNEL_CODE_SELECTOR, 0x8eu);

    idt_set_gate(14u,
        (uintptr_t)page_fault_interrupt,
        KERNEL_CODE_SELECTOR, 0x8eu);

    /* Programmable interrupt controller: IRQ 0 (timer). */
    idt_set_gate(32u,
        (uintptr_t)timer_irq_interrupt,
        KERNEL_CODE_SELECTOR, 0x8eu);

    idt_set_gate(0x81u,
        (uintptr_t)process_yield_interrupt,
        KERNEL_CODE_SELECTOR, 0x8eu);

    /* System calls: callable from user mode */
    idt_set_gate(0x80u,
        (uintptr_t)syscall_interrupt,
        KERNEL_CODE_SELECTOR, 0xeeu);

    idt_pointer.limit = sizeof(idt) - 1;
    idt_pointer.base = (uint32_t)(uintptr_t)idt;

    load_idt(&idt_pointer);
}

static int initialize_paging(void)
{
	if ((uintptr_t)__kernel_end > 16u * 1024u * 1024u ||
		(uintptr_t)__user_text_start != 0x220000u ||
		(uintptr_t)__user_data_start != 0x221000u ||
		((uintptr_t)__user_text_start & (PAGE_SIZE - 1u)) != 0 ||
		(uintptr_t)__user_text_start >= (uintptr_t)__user_text_end ||
		(uintptr_t)__user_text_end - (uintptr_t)__user_text_start > PAGE_SIZE ||
		((uintptr_t)__user_data_start & (PAGE_SIZE - 1u)) != 0 ||
		(uintptr_t)__user_data_end - (uintptr_t)__user_data_start != PAGE_SIZE ||
		((uintptr_t)__user_stack_start & (PAGE_SIZE - 1u)) != 0 ||
		(uintptr_t)__user_stack_end - (uintptr_t)__user_stack_start != PAGE_SIZE) {
		return -1;
	}

	for (uint32_t directory_index = 0; directory_index < 4; directory_index++) {
		page_directory[directory_index] =
			(uint32_t)(uintptr_t)page_tables[directory_index] |
			PAGE_PRESENT | PAGE_WRITABLE;

		for (uint32_t table_index = 0; table_index < 1024; table_index++) {
			uint32_t physical_address =
				(directory_index * 1024u + table_index) * PAGE_SIZE;
			page_tables[directory_index][table_index] =
				physical_address | PAGE_PRESENT | PAGE_WRITABLE;
		}
	}

	uintptr_t user_text_page = (uintptr_t)__user_text_start;
	uintptr_t user_data_page = (uintptr_t)__user_data_start;
	uintptr_t user_stack_page = (uintptr_t)__user_stack_start;
	uintptr_t user_pages[] = {
		user_text_page,
		user_data_page,
		user_stack_page
	};
	uint32_t user_page_flags[] = {
		PAGE_PRESENT | PAGE_USER,
		PAGE_PRESENT | PAGE_USER | PAGE_WRITABLE,
		PAGE_PRESENT | PAGE_USER | PAGE_WRITABLE
	};

	for (size_t i = 0; i < sizeof(user_pages) / sizeof(user_pages[0]); i++) {
		uint32_t address = (uint32_t)user_pages[i];
		uint32_t directory_index = address >> 22;
		uint32_t table_index = (address >> 12) & 0x3ffu;

		if (directory_index >= 4) {
			return -1;
		}
		page_directory[directory_index] |= PAGE_USER;
		page_tables[directory_index][table_index] =
			(address & 0xfffff000u) | user_page_flags[i];
	}

	uint32_t page_directory_address = (uint32_t)(uintptr_t)page_directory;
	uint32_t cr0;
	__asm__ volatile ("mov %0, %%cr3" : : "r"(page_directory_address) : "memory");
	__asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
	cr0 |= 0x80010000u;
	__asm__ volatile ("mov %0, %%cr0" : : "r"(cr0) : "memory");
	return 0;
}

static user_address_space_t* allocate_user_address_space(void)
{
	for (uint32_t i = 0; i < USER_ADDRESS_SPACE_COUNT; i++) {
		if (!user_address_spaces[i].allocated) {
			user_address_spaces[i].allocated = 1;
			return &user_address_spaces[i];
		}
	}
	return NULL;
}

static int activate_user_address_space(user_address_space_t* address_space)
{
	if (address_space == NULL) {
		return -1;
	}

	memcpy(address_space->page_directory, page_directory,
		sizeof(address_space->page_directory));
	memcpy(address_space->page_table, page_tables[0],
		sizeof(address_space->page_table));
	address_space->page_directory[0] =
		(uint32_t)(uintptr_t)address_space->page_table |
		PAGE_PRESENT | PAGE_WRITABLE | PAGE_USER;

	uint32_t text_address = (uint32_t)(uintptr_t)__user_text_start;
	uint32_t data_address = (uint32_t)(uintptr_t)__user_data_start;
	uint32_t stack_address = (uint32_t)(uintptr_t)__user_stack_start;

	address_space->page_table[(text_address >> 12) & 0x3ffu] =
		(uint32_t)(uintptr_t)address_space->text_page |
		PAGE_PRESENT | PAGE_USER;
	address_space->page_table[(data_address >> 12) & 0x3ffu] =
		(uint32_t)(uintptr_t)address_space->data_page |
		PAGE_PRESENT | PAGE_USER | PAGE_WRITABLE;
	address_space->page_table[(stack_address >> 12) & 0x3ffu] =
		(uint32_t)(uintptr_t)address_space->stack_page |
		PAGE_PRESENT | PAGE_USER | PAGE_WRITABLE;

	__asm__ volatile ("mov %0, %%cr3"
		: : "r"(address_space->page_directory) : "memory");
	active_user_address_space = address_space;
	return 0;
}

void privilege_user_exit(void)
{
	if (active_user_address_space != NULL) {
		active_user_address_space->allocated = 0;
		active_user_address_space = NULL;
	}
	__asm__ volatile ("mov %0, %%cr3"
		: : "r"(page_directory) : "memory");
}

static void set_user_page_writable(uintptr_t address, int writable)
{
	uint32_t directory_index = (uint32_t)(address >> 22);
	uint32_t table_index = (uint32_t)((address >> 12) & 0x3ffu);
	uint32_t* entry;
	if (active_user_address_space != NULL && directory_index == 0u) {
		entry = &active_user_address_space->page_table[table_index];
	} else {
		entry = &page_tables[directory_index][table_index];
	}

	if (writable) {
		*entry |= PAGE_WRITABLE;
	} else {
		*entry &= ~PAGE_WRITABLE;
	}
	__asm__ volatile ("invlpg (%0)" : : "r"(address) : "memory");
}

int privilege_initialize(void)
{
	initialize_gdt();
	initialize_idt();
	if (initialize_paging() != 0) {
		return -1;
	}
	return 0;
}


void exception_handler(uint32_t* frame)
{
    uint32_t vector = frame[12];
    uint32_t error_code = frame[13];
    uint32_t faulting_eip = frame[14];
    uint32_t cs = frame[15];

    if ((cs & 0x3u) == 0x3u) {
        terminal_writestring("\nUserland exception detected!\n");

        if (vector == 6u) {
            terminal_writestring("Invalid opcode (#UD)\n");
        } else if (vector == 13u) {
            terminal_writestring("General protection fault (#GP)\n");
        } else if (vector == 14u) {
            terminal_writestring("Page fault (#PF)\n");
        }

        (void)error_code;
        (void)faulting_eip;

        /* Abandon the faulting user task and return to kernel. */
        privilege_user_exit();
        user_mode_return();
        return;
    }

    terminal_writestring("\nFATAL: Kernel exception!\n");

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}

int exec_user_binary(const void* image, size_t size)
{
	if (image == NULL || size < PROCESS_EXEC_IMAGE_MIN_SIZE ||
		size > PROCESS_EXEC_IMAGE_MAX_SIZE) {
		return -1;
	}

	const uint8_t* image_bytes = (const uint8_t*)image;
	uint32_t image_magic = (uint32_t)image_bytes[0] |
		((uint32_t)image_bytes[1] << 8) |
		((uint32_t)image_bytes[2] << 16) |
		((uint32_t)image_bytes[3] << 24);
	if (image_magic != PROCESS_EXEC_IMAGE_MAGIC) {
		return -1;
	}

	user_address_space_t* address_space = allocate_user_address_space();
	if (address_space == NULL ||
		activate_user_address_space(address_space) != 0) {
		return -1;
	}

	set_user_page_writable((uintptr_t)__user_text_start, 1);
	memset(__user_text_start, 0, 2u * PAGE_SIZE);
	memcpy(__user_text_start, image, (uint32_t)size);
	set_user_page_writable((uintptr_t)__user_text_start, 0);
	memset(__user_stack_start, 0, PAGE_SIZE);

	return enter_user_mode((uint32_t)(uintptr_t)__user_text_start +
		PROCESS_EXEC_ENTRY_OFFSET,
		(uint32_t)(uintptr_t)__user_stack_end);
}

// Execute a user ELF binary image in ring 3
int exec_user_elf(const void* image, size_t size)
{
	if (image == NULL || size > PROCESS_EXEC_ELF_MAX_SIZE) {
		return -1;
	}

	user_address_space_t* address_space = allocate_user_address_space();
	if (address_space == NULL ||
		activate_user_address_space(address_space) != 0) {
		return -1;
	}

	uint32_t entry_point;
    // Set the user text page to be writable temporarily to load the ELF image
	set_user_page_writable((uintptr_t)__user_text_start, 1);
    // Load the ELF image into the user text and data regions
	int load_result = elf32_load_fixed_image(image, size,
		__user_text_start, PAGE_SIZE,
		__user_data_start, PAGE_SIZE, &entry_point);
    // Set the user text page back to read-only after loading the ELF image
	set_user_page_writable((uintptr_t)__user_text_start, 0);
	if (load_result != 0) {
		privilege_user_exit();
		return -1;
	}
    // Clear the user stack page before entering user mode
	memset(__user_stack_start, 0, PAGE_SIZE);
	return enter_user_mode(entry_point, (uint32_t)(uintptr_t)__user_stack_end);
}

void userland_demo_run(void)
{
	terminal_writestring("Entering ring 3...\n");
	int exit_code = enter_user_mode((uint32_t)(uintptr_t)__user_text_start,
		(uint32_t)(uintptr_t)__user_stack_end);

	if (exit_code == 42) {
		terminal_writestring("User task exited with code 42\n");
	} else {
		terminal_writestring("User task exited with an unexpected code\n");
	}
}
