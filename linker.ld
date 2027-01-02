/* The bootloader will look at this image and start execution at the symbol
   designated as the entry point. */
ENTRY(_start)

/* Tell where the various sections of the object files will be put in the final
   kernel image. */
SECTIONS
{
	/* It used to be universally recommended to use 1M as a start offset,
	   as it was effectively guaranteed to be available under BIOS systems.
	   However, UEFI has made things more complicated, and experimental data
	   strongly suggests that 2M is a safer place to load. In 2016, a new
	   feature was introduced to the multiboot2 spec to inform bootloaders
	   that a kernel can be loaded anywhere within a range of addresses and
	   will be able to relocate itself to run from such a loader-selected
	   address, in order to give the loader freedom in selecting a span of
	   memory which is verified to be available by the firmware, in order to
	   work around this issue. This does not use that feature, so 2M was
	   chosen as a safer option than the traditional 1M. */
	. = 2M;

	/* First put the multiboot header, as it is required to be put very early
	   in the image or the bootloader won't recognize the file format.
	   Next we'll put the .text section. */
	.text BLOCK(4K) : ALIGN(4K)
	{
		*(.multiboot)
		*(.text)
	}

	/* Reserve 128 KiB from the kernel base before fixed-address user pages. */
	.usertext 0x220000 :
	{
		__user_text_start = .;
		*(.usertext)
		__user_code_end = .;
		__user_rodata_start = .;
		*(.userrodata)
		__user_rodata_end = .;
		__user_text_end = .;
	}

	.userdata 0x221000 (NOLOAD) :
	{
		__user_data_start = .;
		*(.userdata)
		. = ALIGN(4K);
		__user_data_end = .;
	}

	/* Read-only data. */
	.rodata BLOCK(4K) : ALIGN(4K)
	{
		*(.rodata)
	}

	/* Read-write data (initialized) */
	.data BLOCK(4K) : ALIGN(4K)
	{
		*(.data)
	}

	/* Read-write data (uninitialized) and stack */
	.bss BLOCK(4K) : ALIGN(4K)
	{
		*(COMMON)
		*(.bss)
	}

	.userstack ALIGN(4K) (NOLOAD) :
	{
		__user_stack_start = .;
		*(.userstack)
		. = ALIGN(4K);
		__user_stack_end = .;
	}

	__kernel_end = .;
	ASSERT((__user_text_end - __user_text_start) <= 4096,
		"ring-3 demo code and data must fit in one page")
	ASSERT(__user_text_start == 0x220000,
		"user program image is linked for address 0x220000")
	ASSERT(__user_data_start == 0x221000,
		"user program data is linked for address 0x221000")
	ASSERT((__user_data_end - __user_data_start) == 4096,
		"user data area must be one page")
	ASSERT(__kernel_end <= 16M,
		"kernel must fit inside the initial 16 MiB identity map")

	/* The compiler may produce other sections, by default it will put them in
	   a segment with the same name. Simply add stuff here as needed. */

	.test_registry : {
		__test_registry_start = .;
		*(.test_registry)
		__test_registry_end = .;
	}
}
