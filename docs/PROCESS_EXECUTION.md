# Process Execution Guide

## Running a user program

The filesystem is populated with the built-in programs during startup. Run
either from the shell:

```
exec terminalProg
exec helloworld
```

`terminalProg` demonstrates `syscall_write()` and `helloworld` demonstrates
returning an exit code. The `exec` command loads a fixed-layout image from the
filesystem, copies it into the user code/data pages, and enters ring 3. Returning
from `main()` calls the user exit syscall and returns the status to the shell.

## Adding a program

Add a C source file under `src/bin/`, then add its start/end symbols and a name
to the `programs` table in `include/programs.h`. The Makefile builds each
program with `user_program.ld` and the shared `src/bin/user_entry.s` startup
stub. Rebuild the ISO and boot it; the program will be copied into the RAM disk
and can be run with `exec <name>`.

`compile_program.sh <source.c>` also produces an image in this format. To run
that program from the booted OS, it must still be included in the embedded
program table and rebuilt into the ISO.

User programs can include `syscalls.h` and call `syscall_write("text\n")`.
Returning from `main()` exits through syscall 2; code should not call kernel
functions directly.

## Image layout and limits

The current executable format is a raw, fixed-address, two-page image with a
small magic value. Code and read-only data share one page; writable data and
BSS use the second page. The image is linked for the user code address used by
the current i386 identity map, and images larger than those pages are rejected.
This is not ELF and does not support arguments, independent address spaces, or
a scheduler. User-mode exception recovery is not implemented, so an unexpected
fault can reset the machine.
