CC = gcc
ASM = nasm
LD = ld
OBJCOPY = objcopy

CFLAGS = \
	-std=gnu11 \
	-O2 \
	-Wall \
	-Wextra \
	-ffreestanding \
	-fno-builtin \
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

USER_CFLAGS = \
	-std=gnu11 \
	-O2 \
	-Wall \
	-Wextra \
	-ffreestanding \
	-fno-builtin \
	-fno-stack-protector \
	-fno-pic \
	-fno-pie \
	-m64 \
	-mcmodel=large \
	-mno-red-zone \
	-fno-asynchronous-unwind-tables \
	-fno-unwind-tables \
	-Iuser

ASMFLAGS = -f elf64
LDFLAGS = -nostdlib -z max-page-size=0x1000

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
	build/mouse.o \
	build/timer.o \
	build/meminfo.o \
	build/pmm.o \
	build/vmm.o \
	build/heap.o \
	build/vfs.o \
	build/framebuffer.o \
	build/apps.o \
	build/syscall.o \
	build/printf.o \
	build/string.o \
	build/gdt.o \
	build/idt.o \
	build/interrupts.o \
	build/scheduler.o \
	build/schedtest.o \
	build/pic.o \
	build/user_process.o \
	build/user_program.o \
	build/user_snake_program.o \
	build/user_stopwatch_program.o

.PHONY: all check run clean
all: $(ISO)

build:
	mkdir -p build

build/entry.o: boot/entry.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@
build/cpu.o: boot/cpu.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@
build/interrupts_asm.o: boot/interrupts.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@

build/main.o: kernel/main.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/shell.o: kernel/shell/shell.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/terminal.o: kernel/terminal/terminal.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/keyboard.o: kernel/drivers/keyboard.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/mouse.o: kernel/drivers/mouse.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/timer.o: kernel/drivers/timer.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/meminfo.o: kernel/memory/meminfo.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/pmm.o: kernel/memory/pmm.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/vmm.o: kernel/memory/vmm.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/heap.o: kernel/memory/heap.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/vfs.o: kernel/fs/vfs.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/framebuffer.o: kernel/graphics/framebuffer.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/apps.o: kernel/graphics/apps.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/syscall.o: syscall/syscall.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/printf.o: kernel/lib/printf.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/string.o: kernel/lib/string.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/gdt.o: kernel/arch/x86_64/gdt.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/idt.o: kernel/arch/x86_64/idt.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/interrupts.o: kernel/arch/x86_64/interrupts.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/scheduler.o: kernel/arch/x86_64/scheduler.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/schedtest.o: kernel/arch/x86_64/schedtest.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/pic.o: kernel/arch/x86_64/pic.c | build
	$(CC) $(CFLAGS) -c $< -o $@
build/user_process.o: kernel/process/user_process.c | build
	$(CC) $(CFLAGS) -c $< -o $@

build/user_start.o: user/start.asm | build
	$(ASM) $(ASMFLAGS) $< -o $@
build/user_runtime.o: user/lib/syscall.c user/lib/syscall.h | build
	$(CC) $(USER_CFLAGS) -c user/lib/syscall.c -o $@
build/user_demo_app.o: user/demo.c user/lib/syscall.h | build
	$(CC) $(USER_CFLAGS) -c user/demo.c -o $@
build/user_snake_app.o: user/snake.c user/lib/syscall.h | build
	$(CC) $(USER_CFLAGS) -c user/snake.c -o $@
build/user_stopwatch_app.o: user/stopwatch.c user/lib/syscall.h | build
	$(CC) $(USER_CFLAGS) -c user/stopwatch.c -o $@

build/user_demo.elf: build/user_start.o build/user_runtime.o build/user_demo_app.o user/user.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T user/user.ld -o $@ \
		build/user_start.o build/user_demo_app.o build/user_runtime.o
build/user_snake.elf: build/user_start.o build/user_runtime.o build/user_snake_app.o user/user.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T user/user.ld -o $@ \
		build/user_start.o build/user_snake_app.o build/user_runtime.o
build/user_stopwatch.elf: build/user_start.o build/user_runtime.o build/user_stopwatch_app.o user/user.ld
	$(LD) -nostdlib -z max-page-size=0x1000 -T user/user.ld -o $@ \
		build/user_start.o build/user_stopwatch_app.o build/user_runtime.o

build/user_program.o: build/user_demo.elf
	cd build && $(LD) -r -b binary user_demo.elf -o user_program.o
build/user_snake_program.o: build/user_snake.elf
	cd build && $(LD) -r -b binary user_snake.elf -o user_snake_program.o
build/user_stopwatch_program.o: build/user_stopwatch.elf
	cd build && $(LD) -r -b binary user_stopwatch.elf -o user_stopwatch_program.o

$(KERNEL): $(OBJECTS) linker.ld | build
	$(LD) $(LDFLAGS) -T linker.ld -o $@ $(OBJECTS)

check: $(KERNEL)
	grub-file --is-x86-multiboot2 $(KERNEL)
	@echo "Multiboot2 kernel verified successfully!"

$(ISO): $(KERNEL) iso_root/boot/grub/grub.cfg
	mkdir -p iso_root/boot
	cp $(KERNEL) iso_root/boot/myos.elf
	grub-mkrescue -o $(ISO) iso_root

run: $(ISO)
	qemu-system-x86_64 -m 512M -cdrom $(ISO) -boot d

clean:
	rm -rf build
