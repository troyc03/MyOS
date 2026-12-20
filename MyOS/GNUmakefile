
CC = gcc
ASM = nasm
LD = ld

CFLAGS = \
	-std=gnu11 \
	-O2 \
	-Wall \
	-Wextra \
	-ffreestanding \
	-fno-stack-protector \
	-fno-pic \
	-fno-pie \
	-m64 \
	-mcmodel=small \
	-mno-red-zone \
	-fno-asynchronous-unwind-tables \
	-fno-unwind-tables \
	-Iinclude \
	-Ikernel

ASMFLAGS = -f elf64

LDFLAGS = \
	-nostdlib \
	-z max-page-size=0x1000

KERNEL = build/myos.elf
ISO = build/myos.iso

OBJECTS = \
	build/entry.o \
	build/cpu.o \
	build/interrupts_asm.o \
	build/main.o \
	build/shell.o \
	build/terminal.o \
	build/keyboard.o \
	build/timer.o \
	build/meminfo.o \
	build/gdt.o \
	build/idt.o \
	build/interrupts.o \
	build/pic.o

.PHONY: all check run clean

all: $(ISO)

# Build directory

build:
	mkdir -p build

# Assembly files

build/entry.o: boot/entry.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@

build/cpu.o: boot/cpu.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@

build/interrupts_asm.o: boot/interrupts.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@

# Main kernel

build/main.o: kernel/main.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Shell

build/shell.o: kernel/shell/shell.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Terminal

build/terminal.o: kernel/terminal/terminal.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Keyboard driver

build/keyboard.o: kernel/drivers/keyboard.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Timer driver

build/timer.o: kernel/drivers/timer.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Memory information

build/meminfo.o: kernel/memory/meminfo.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# GDT

build/gdt.o: kernel/arch/x86_64/gdt.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# IDT

build/idt.o: kernel/arch/x86_64/idt.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Interrupt dispatcher

build/interrupts.o: kernel/arch/x86_64/interrupts.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Programmable Interrupt Controller

build/pic.o: kernel/arch/x86_64/pic.c | build
	$(CC) $(CFLAGS) -c $< -o $@

# Link kernel

$(KERNEL): $(OBJECTS) linker.ld
	$(LD) $(LDFLAGS) -T linker.ld -o $@ $(OBJECTS)

# Verify Multiboot2

check: $(KERNEL)
	grub-file --is-x86-multiboot2 $(KERNEL)
	@echo "Multiboot2 kernel verified successfully!"

# Create bootable ISO

$(ISO): $(KERNEL) iso_root/boot/grub/grub.cfg
	mkdir -p iso_root/boot
	cp $(KERNEL) iso_root/boot/myos.elf
	grub-mkrescue -o $(ISO) iso_root

# Run in QEMU

run: $(ISO)
	qemu-system-x86_64 \
		-m 512M \
		-cdrom $(ISO) \
		-boot d

# Clean generated files

clean:
	rm -rf build
