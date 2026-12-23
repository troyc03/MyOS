# MyOS

MyOS is a small x86-64 hobby operating-system prototype. It boots through
GRUB 2 using the Multiboot2 protocol and currently provides a VGA text
terminal, keyboard-driven shell, PIT timer, and basic PIC/IDT interrupt setup.

## Build and run

Required tools: GCC, NASM, GNU make, GNU ld, GRUB utilities, and QEMU.

```sh
make
make check
make run
```

The ISO is written to `build/myos.iso`. At the `MyOS>` prompt, use `help` to
see available commands. `cpuinfo` reports CPUID vendor/model information;
`meminfo` reports usable physical-memory ranges from the Multiboot2 map.
`meminfo` does not report free memory because a physical-page allocator is
not implemented yet.

At startup, GRUB displays a menu with MyOS as the default entry and boots it
after five seconds if no selection is made.

## Kernel threads

The kernel scheduler supports a bounded set of kernel threads, each with its
own stack. Kernel code can create a thread with `scheduler_start_task()` and
destroy a non-running thread with `scheduler_destroy_task(pid)`. A thread can
terminate itself with `scheduler_exit_current()`. The shell's `threads`
command lists tasks, and `threadkill <pid>` destroys an inactive thread.
These are kernel threads, not isolated processes; process address spaces and
user-mode execution are not yet provided.

## Prototype limits

The filesystem, heap, virtual-memory, and physical-memory files are currently
scaffolding, not working subsystems. The current page tables identity-map only
the first 1 GiB, and the terminal expects VGA text mode. This is a development
starting point, not a general-purpose or secure operating system.

