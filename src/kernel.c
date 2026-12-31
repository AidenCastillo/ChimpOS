#include <stdbool.h>

#include "terminal.h"
#include "filesystem.h"
#include "keyboard.h"
#include "shell.h"
#include "memory.h"
#include "test_framework.h"
#include "debug.h"
#include "graphics.h"

log_suite_t KERNEL = { .level = LOG_INFO };

/* Forward declaration of graphics demo */
void graphics_demo(void);
void tetris_main(void);

void kernel_main(void) 
{
	/* Initializations */
	heap_initialize();
	// graphics_demo();
	graphics_initialize();
	terminal_initialize();
	terminal_writestring("Kernel initializing...\n");
	debug_init();

	if (fs_init()) {
		LOG_ERROR("Filesystem initialization failed");
	}
	
	shell_initialize();
	test_framework_init();

	int ran_tests = 0;

	while (true) {
		if (DEBUG && ran_tests == 0) {
			shell_process_command("test");
			ran_tests = 1;

			// run tetris demo
			// tetris_main();
		}
		terminal_writestring("user@host:/$ ");
		terminal_save_position();
		
		
		char line[100];
		read_line(line, 100);
		shell_process_command(line);
	}

}
