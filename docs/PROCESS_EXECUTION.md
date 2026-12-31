# Process Execution Guide

## Overview
The kernel now has an initial ring-3 execution demonstration. At boot it runs a
small built-in user task using a dedicated user code page, a user stack page,
and the `int 0x80` write/exit calls.

This is an architecture prototype, not yet a general process or executable
loader. The shell's existing `exec` command still runs raw code in kernel mode
and must not be used for untrusted binaries.

## Current ring-3 demonstration

1. `privilege_initialize()` installs kernel/user GDT entries, a TSS, the
   syscall interrupt gate, and identity paging.
2. The initial page tables keep memory supervisor-only except for the demo's
   read-only user code/data page and writable user stack page.
3. `userland_demo_run()` enters ring 3. `syscall_write()` accepts strings only
   from the demo's user page, and `syscall_exit()` returns to the kernel.

## Limitations

* The demo is a single built-in task; there is no scheduler or per-process page
  directory.
* Only `write` and `exit` are implemented. The write call is bounded to the
  demo's mapped user code/read-only-data pages.
* User-mode exception recovery is not implemented; an unexpected fault can
  reset the machine.
* There is no ELF loader, user heap, argument/environment handling, or general
  user-program loading from the filesystem.
* The initial identity map covers the first 16 MiB and assumes the kernel and
  its static data fit there.
* The existing shell `exec` path is not a user-mode execution facility.
