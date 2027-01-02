ENTRY(_start)

PHDRS
{
	code PT_LOAD FLAGS(5);
	data PT_LOAD FLAGS(6);
}

SECTIONS
{
	.usertext 0x220000 :
	{
		LONG(0x55494d47)
		*(.text.startup)
		*(.text*)
		*(.rodata*)
		. = 0x1000;
	} :code

	.userdata 0x221000 :
	{
		*(.data*)
		*(.bss*)
		*(COMMON)
		. = 0x1000;
	} :data

	ASSERT(SIZEOF(.usertext) == 4096,
		"user program code/read-only-data image must be one page")
	ASSERT(SIZEOF(.userdata) == 4096,
		"user program writable-data image must be one page")
}
