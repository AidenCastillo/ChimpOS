# Process Execution Guide

## Running a user program

The filesystem is populated with the built-in programs during startup. Run
either from the shell:

```
exec terminalProg
exec helloworld
```

`terminalProg` demonstrates `syscall_write()` and `helloworld` demonstrates
returning an exit code. The `exec` command accepts ELF32 i386 static executables
and the older fixed-layout image format. ELF loadable segments are copied into
the existing user code/data pages before entering ring 3. Returning from `main()`
calls the user exit syscall and returns the status to the shell.

## Adding a program

Add a C source file under `src/bin/`, then add its start/end symbols and a name
to the `programs` table in `include/programs.h`. The Makefile builds each
program as an ELF32 executable with `user_program.ld` and the shared
`src/bin/user_entry.s` startup stub. Rebuild the ISO and boot it; the ELF file
will be copied into the RAM disk and can be run with `exec <name>`.

`compile_program.sh <source.c>` still produces the older raw image format. To
run that program from the booted OS, it must still be included in the embedded
program table and rebuilt into the ISO.

User programs can include `syscalls.h` and call `syscall_write("text\n")`.
Returning from `main()` exits through the exit syscall; code should not call kernel
functions directly.

## Kernel process scheduling

`process_init()` registers the kernel bootstrap task. Kernel tasks can be created
with `process_create_on_node(parent, priority, entry_point)`, which allocates an
8 KiB kernel stack and starts the task in the ready state. The PIT timer
preempts kernel-mode tasks and schedules them round-robin; a task that returns
becomes terminated. `process_schedule()` yields, while
`process_block_current()` blocks the caller until `process_wake()` makes it
runnable again. `process_destroy()` releases a task's stack after it is no
longer running.

These are kernel tasks, not isolated user processes. User programs still share
the current fixed user code/data pages and are not independently preempted.

## Image layout and limits

ELF loading is intentionally limited to ELF32, little-endian, i386 `ET_EXEC`
files with at most 16 program headers. Static `PT_LOAD` segments must fit the
existing fixed user code and data pages; writable-executable, overlapping,
dynamic, interpreter, and TLS segments are rejected. This is a loader
foundation, not general-purpose ELF support: it does not allocate/map pages,
relocate executables, load shared libraries, or support arguments or
independent address spaces. User-mode exception recovery is not implemented,
so an unexpected fault can reset the machine.
