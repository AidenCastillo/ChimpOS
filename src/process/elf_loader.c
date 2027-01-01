#include <elf.h>

#include <memory.h>
#include <process.h>

#define ELF32_MAGIC_0 0x7fu
#define ELF32_MAGIC_1 'E'
#define ELF32_MAGIC_2 'L'
#define ELF32_MAGIC_3 'F'
typedef struct {
	uint32_t virtual_address;
	uint32_t memory_size;
	uint32_t file_offset;
	uint32_t file_size;
	uint32_t flags;
} load_segment_t;

static int range_contains(uint32_t start, uint32_t size,
	uint32_t range_start, uint32_t range_size)
{
	if (size == 0 || start < range_start || size > range_size) {
		return 0;
	}
	return start - range_start <= range_size - size;
}

int elf32_load_fixed_image(const void* image, size_t image_size,
	void* text_region, size_t text_region_size,
	void* data_region, size_t data_region_size, uint32_t* entry_point)
{
	if (image == NULL || text_region == NULL || data_region == NULL ||
		entry_point == NULL || image_size < sizeof(elf32_header_t) ||
		image_size > PROCESS_EXEC_ELF_MAX_SIZE ||
		text_region_size == 0 || data_region_size == 0 ||
		(uintptr_t)text_region > UINT32_MAX ||
		(uintptr_t)data_region > UINT32_MAX ||
		text_region_size > UINT32_MAX || data_region_size > UINT32_MAX) {
		return -1;
	}

	elf32_header_t header;
	memcpy(&header, image, sizeof(header));
	if (header.ident[0] != ELF32_MAGIC_0 ||
		header.ident[1] != ELF32_MAGIC_1 ||
		header.ident[2] != ELF32_MAGIC_2 ||
		header.ident[3] != ELF32_MAGIC_3 ||
		header.ident[4] != ELF32_CLASS_32 ||
		header.ident[5] != ELF32_DATA_LSB ||
		header.ident[6] != ELF32_VERSION_CURRENT ||
		header.type != ELF32_TYPE_EXEC ||
		header.machine != ELF32_MACHINE_386 ||
		header.version != ELF32_VERSION_CURRENT ||
		header.header_size != sizeof(elf32_header_t) ||
		header.program_header_size != sizeof(elf32_program_header_t) ||
		header.program_header_count == 0 ||
		header.program_header_count > ELF32_MAX_PROGRAM_HEADERS ||
		header.program_header_offset > image_size ||
		header.program_header_count >
			(image_size - header.program_header_offset) /
				sizeof(elf32_program_header_t)) {
		return -1;
	}

	load_segment_t segments[ELF32_MAX_PROGRAM_HEADERS];
	size_t segment_count = 0;
	int entry_is_executable = 0;
	const uint8_t* image_bytes = (const uint8_t*)image;

	for (uint16_t i = 0; i < header.program_header_count; i++) {
		elf32_program_header_t program_header;
		size_t header_offset = (size_t)header.program_header_offset +
			(size_t)i * sizeof(program_header);
		memcpy(&program_header, image_bytes + header_offset,
			sizeof(program_header));

		if (program_header.type == ELF32_PROGRAM_DYNAMIC ||
			program_header.type == ELF32_PROGRAM_INTERP ||
			program_header.type == ELF32_PROGRAM_TLS) {
			return -1;
		}
		if (program_header.type != ELF32_PROGRAM_LOAD) {
			continue;
		}

		if (program_header.memory_size == 0 ||
			program_header.file_size > program_header.memory_size ||
			program_header.offset > image_size ||
			program_header.file_size > image_size - program_header.offset ||
			(program_header.flags & ~(ELF32_PROGRAM_FLAG_READ |
				ELF32_PROGRAM_FLAG_WRITE | ELF32_PROGRAM_FLAG_EXECUTE)) != 0 ||
			(program_header.alignment > 1 &&
				(((program_header.alignment & (program_header.alignment - 1u)) != 0) ||
					((program_header.virtual_address ^ program_header.offset) &
						(program_header.alignment - 1u)) != 0))) {
			return -1;
		}

		uint32_t region_start;
		uint32_t region_size;
		if ((program_header.flags & ELF32_PROGRAM_FLAG_EXECUTE) != 0) {
			if ((program_header.flags & ELF32_PROGRAM_FLAG_WRITE) != 0 ||
				(program_header.flags & ELF32_PROGRAM_FLAG_READ) == 0) {
				return -1;
			}
			region_start = (uint32_t)(uintptr_t)text_region;
			region_size = (uint32_t)text_region_size;
		} else {
			if ((program_header.flags & ELF32_PROGRAM_FLAG_WRITE) == 0) {
				return -1;
			}
			region_start = (uint32_t)(uintptr_t)data_region;
			region_size = (uint32_t)data_region_size;
		}

		if (!range_contains(program_header.virtual_address,
			program_header.memory_size, region_start, region_size)) {
			return -1;
		}

		if ((program_header.flags & ELF32_PROGRAM_FLAG_EXECUTE) != 0 &&
			header.entry >= program_header.virtual_address &&
			header.entry - program_header.virtual_address <
				program_header.file_size) {
			entry_is_executable = 1;
		}

		uint32_t segment_end = program_header.virtual_address +
			program_header.memory_size;
		for (size_t j = 0; j < segment_count; j++) {
			uint32_t existing_end = segments[j].virtual_address +
				segments[j].memory_size;
			if (program_header.virtual_address < existing_end &&
				segments[j].virtual_address < segment_end) {
				return -1;
			}
		}

		load_segment_t* segment = &segments[segment_count++];
		segment->virtual_address = program_header.virtual_address;
		segment->memory_size = program_header.memory_size;
		segment->file_offset = program_header.offset;
		segment->file_size = program_header.file_size;
		segment->flags = program_header.flags;
	}

	if (!entry_is_executable || segment_count == 0) {
		return -1;
	}

	memset(text_region, 0, text_region_size);
	memset(data_region, 0, data_region_size);
	for (size_t i = 0; i < segment_count; i++) {
		load_segment_t* segment = &segments[i];
		uint8_t* region = (segment->flags & ELF32_PROGRAM_FLAG_EXECUTE) != 0
			? (uint8_t*)text_region
			: (uint8_t*)data_region;
		uint32_t region_start = (uint32_t)(uintptr_t)region;
		uint32_t destination_offset = segment->virtual_address - region_start;
		memcpy(region + destination_offset, image_bytes + segment->file_offset,
			segment->file_size);
	}

	*entry_point = header.entry;
	return 0;
}
