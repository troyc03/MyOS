# MyOS

MyOS is a small x86-64 hobby operating-system prototype. It boots through
GRUB 2 using the Multiboot2 protocol and currently provides a framebuffer
terminal with VGA text-mode fallback, a keyboard-driven shell, PIT timer, and
basic PIC/IDT interrupt setup.

## Build and run

Required tools: GCC, NASM, GNU make, GNU ld, GRUB utilities, and QEMU.

```sh
make
make check
make run
```

The ISO is written to `build/myos.iso`. At the `MyOS>` prompt, use `help` to
see available commands. `cpuinfo` reports CPUID vendor/model information;
`meminfo` reports usable physical-memory ranges and PMM free-memory totals.
`pmm` reports physical-page allocator statistics. `whoami` reports `root`,
the system's only current identity. `reboot` requests a reset through the
keyboard controller; `exit` requests a system shutdown and falls back to
halting the processor.

Use the mouse wheel to scroll through recent terminal output. Scrolling back
does not stop new output; scrolling down to the latest lines returns to the
live terminal view. The terminal keeps up to 256 lines of history.

At startup, GRUB displays a menu with MyOS as the default entry and boots it
after five seconds if no selection is made. The shell is rendered on the
framebuffer so it remains visible while framebuffer applications are enabled.

## Prototype limits

The VFS currently stores files in RAM with fixed limits of 32 nodes, 16 open
descriptors, and 1 KiB per file; its contents are lost on reboot. It does not
yet have a disk-backed filesystem driver. The kernel has basic heap, virtual-memory, and physical-page allocation
implementations, but they have not been comprehensively stress-tested. The
boot page tables identity-map the first 4 GiB to support common framebuffer
addresses; the PMM's managed range remains limited to its configured region.
This is a development starting point, not a general-purpose or secure
operating system.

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
states, and names. The scheduler still schedules kernel tasks; it does not yet provide per-process address spaces or isolation.

## Graphical applications

The shell can open the framebuffer-backed applications when GRUB provides the
requested 1024x768x32 framebuffer:

- `snake` opens Snake. Use W/A/S/D to steer, Space to pause/resume, R to
  restart after a game over, and Escape or the red X to close the window.
- `stopwatch` opens the stopwatch. Use Space or the Start/Pause button to
  start or pause, R or Reset to reset, and Escape or the red X to close.
- `windows` reports the active graphical application when queried from the
  shell. `close` prints the in-window close instructions.

The first version displays one foreground application window at a time. The
framebuffer desktop is drawn while an application is running; the existing
VGA shell remains the command interface. The boot entry identity-maps the first 4 GiB so common PCI/VBE framebuffer
addresses can be accessed. Physical page allocation remains limited to its
existing managed range. Multiple simultaneously interactive windows and a
persistent desktop/window task manager are future work.

## Initial Ring 3 groundwork

The `feature/ring3-foundation` branch adds user code/data GDT descriptors,
a 64-bit TSS with a dedicated initial Ring 0 entry stack, a one-way
`user_mode_enter(rip, rsp)` transition primitive, and a DPL 3 `int 0x80`
syscall gate. The syscall ABI supports terminal output, timer queries, terminal clearing,
task exit, sleeping, non-blocking keyboard polling, mouse-state reads, and
framebuffer information/clear/rectangle/text operations. User pointers are
checked against user-accessible 4 KiB mappings before the kernel reads or writes
them. `MyOS/user/include/myos.h` provides the matching C wrappers and data
structures for future user applications. The `ring3test` shell command
maps a small code/data/stack set, starts a scheduled task, enters Ring 3, writes
one line through `int 0x80`, and exits through the syscall dispatcher. The
scheduler updates TSS.RSP0 when switching between its bootstrap kernel thread
and task stacks.

This remains bring-up code, not a usable or secure process system. User pages
are mapped into the kernel's current address space; there are no per-process
page tables, ELF loader, general user allocator, recoverable user faults, or
complete process lifecycle. Snake and Stopwatch are still kernel applications:
they have not yet been rebuilt as Ring 3 programs or launched through a user
process loader. The Ring 3 test is intentionally a single fixed-address smoke
test and has not been verified in QEMU. Do not treat this as a security
boundary or a tested Ring 3 release.
