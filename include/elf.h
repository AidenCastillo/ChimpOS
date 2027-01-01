#ifndef ELF_H
#define ELF_H

#include <stddef.h>
#include <stdint.h>

#define ELF32_IDENT_SIZE 16u
#define ELF32_CLASS_32 1u
#define ELF32_DATA_LSB 1u
#define ELF32_VERSION_CURRENT 1u
#define ELF32_TYPE_EXEC 2u
#define ELF32_MACHINE_386 3u
#define ELF32_PROGRAM_LOAD 1u
#define ELF32_PROGRAM_DYNAMIC 2u
#define ELF32_PROGRAM_INTERP 3u
#define ELF32_PROGRAM_TLS 7u
#define ELF32_PROGRAM_FLAG_EXECUTE 0x1u
#define ELF32_PROGRAM_FLAG_WRITE 0x2u
#define ELF32_PROGRAM_FLAG_READ 0x4u
#define ELF32_MAX_PROGRAM_HEADERS 16u

typedef struct __attribute__((packed)) {
	uint8_t ident[ELF32_IDENT_SIZE];
	uint16_t type;
	uint16_t machine;
	uint32_t version;
	uint32_t entry;
	uint32_t program_header_offset;
	uint32_t section_header_offset;
	uint32_t flags;
	uint16_t header_size;
	uint16_t program_header_size;
	uint16_t program_header_count;
	uint16_t section_header_size;
	uint16_t section_header_count;
	uint16_t section_name_index;
} elf32_header_t;

typedef struct __attribute__((packed)) {
	uint32_t type;
	uint32_t offset;
	uint32_t virtual_address;
	uint32_t physical_address;
	uint32_t file_size;
	uint32_t memory_size;
	uint32_t flags;
	uint32_t alignment;
} elf32_program_header_t;

int elf32_load_fixed_image(const void* image, size_t image_size,
	void* text_region, size_t text_region_size,
	void* data_region, size_t data_region_size, uint32_t* entry_point);

#endif
