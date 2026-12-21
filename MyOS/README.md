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
not implemented yet. `whoami` reports `root`, the system's only current
identity. `reboot` requests a reset through the keyboard controller; `exit`
requests a system shutdown and falls back to halting the processor.

Use the mouse wheel to scroll through recent terminal output. Scrolling back
does not stop new output; scrolling down to the latest lines returns to the
live terminal view. The terminal keeps up to 256 lines of history.

At startup, GRUB displays a menu with MyOS as the default entry and boots it
after five seconds if no selection is made.

## Prototype limits

The VFS currently stores files in RAM with fixed limits of 32 nodes, 16 open
descriptors, and 1 KiB per file; its contents are lost on reboot. It does not
yet have a disk-backed filesystem driver. The heap, virtual-memory, and
physical-memory files remain scaffolding. The current page tables identity-map
only the first 1 GiB, and the terminal expects VGA text mode. This is a
development starting point, not a general-purpose or secure operating system.

## Memory management and kernel scheduling

The kernel includes a bitmap-based physical page allocator (PMM), page mapping
helpers for the active x86-64 page tables (VMM), and a page-backed kernel heap.
The PMM currently manages physical memory below 1 GiB because the boot entry
identity-maps that range. The `pmm` shell command reports allocator totals and
free pages.

A fixed-size, single-CPU round-robin kernel scheduler is also included. Timer
interrupts save the interrupted register frame and may resume another task.
Kernel tasks use statically reserved 16 KiB stacks; `scheduler_sleep()` blocks
a task for a number of PIT ticks. The `threads` shell command lists task IDs,
states, and names. This is kernel-thread scheduling only: user mode, process
address spaces, isolation, and inter-process communication are not implemented.
