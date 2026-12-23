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

At startup, GRUB displays a menu with MyOS as the default entry and boots it
after five seconds if no selection is made.

## Ring 3 demo

Run `userdemo` from the shell to start a small embedded program in Ring 3. It
uses a private user address-space root with separate user code and stack pages,
prints through `SYS_WRITE`, and exits through `SYS_EXIT`. Kernel mappings are
shared but remain supervisor-only. User syscall buffers are validated and
copied through kernel helpers before use. This is a fixed demonstration, not
an ELF loader or a general process API.

## Prototype limits

The filesystem and heap remain prototype implementations. PMM/VMM support
basic physical-page allocation and mapping, but the boot page tables identity
map only the first 4 GiB. The Ring 3 path is limited to the fixed demo program;
it is not a general ELF loader or general-purpose operating system.

