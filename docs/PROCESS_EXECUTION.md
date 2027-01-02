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

These are kernel tasks, not isolated user processes. Each synchronous user
program execution uses its own backing pages for code, data, and stack, but
user programs are not independently preempted.

## Current user-process limitations

`exec_user_elf()` loads each executable at the same fixed virtual code and
data addresses, but maps those addresses to a private set of backing pages
and clears a private stack page. It does not create a schedulable `process_t`.
As a result, `exec` is synchronous: one program runs, exits back to the shell,
and then its address-space slot can be reused by the next program. Multiple
user programs cannot stay running at the same time.

The timer handler counts ticks in ring 3 but deliberately does not switch
processes from a user-mode interrupt frame. The scheduler only switches
kernel-mode tasks. That restriction matters because ring-3 entries currently
share one TSS interrupt stack and the global `privilege_resume_esp` used to
return from user mode. There is no per-user-task saved context or kernel-entry
stack to restore.

The ELF loader copies static load segments into fixed one-page virtual code and
data regions, which are backed by the current execution's private pages.
Syscall pointer checks accept only the fixed user code/data/stack ranges. This
does not provide concurrent user processes or scheduler-level isolation;
supervisor-only mappings remain inaccessible at ring 3.

## What independent user address spaces require

1. Add an address-space object to each process, backed by allocated physical
   frames. Keep kernel mappings supervisor-only and shared, but map each
   process's user code, data, stack, and later heap to its own frames. The same
   virtual addresses may be reused in different processes because each has a
   different page directory.
2. Make ELF loading target that process's mappings instead of the global
   linker sections. Record mapped ranges and permissions so loading, zeroed
   BSS, unmapping, and cleanup are process-specific.
3. Extend the context switch to restore the selected process's CR3 and update
   `TSS.esp0` to its kernel-stack top. Save and restore the full user interrupt
   frame, including user ESP/SS, and replace the global user-return stack with
   per-process exit/return state before scheduling ring-3 frames.
4. Validate syscall pointers against the current process's mapped user ranges.
   Copy user data through checked kernel helpers rather than trusting global
   address bounds. Exit should mark only that process terminated and let the
   scheduler/reaper release its mappings and stacks.
5. Test two user programs running and being preempted together, with different
   values at the same virtual addresses. Also test that one cannot read or
   write the other's pages or supervisor mappings, and that exit/fault cleanup
   returns its frames.

Until those pieces exist, kernel tasks can be preempted and context-switched,
but user executables must remain one-at-a-time.

## Image layout and limits

ELF loading is intentionally limited to ELF32, little-endian, i386 `ET_EXEC`
files with at most 16 program headers. Static `PT_LOAD` segments must fit the
fixed user code and data virtual pages; writable-executable, overlapping,
dynamic, interpreter, and TLS segments are rejected. This is a loader
foundation, not general-purpose ELF support: it does not allocate arbitrary
pages,
relocate executables, load shared libraries, or support arguments or
independent address spaces. User-mode exception recovery is not implemented,
so an unexpected fault can reset the machine.
