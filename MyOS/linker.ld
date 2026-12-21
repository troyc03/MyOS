
ENTRY(_start)

SECTIONS
{
    /* Start the kernel at 1 MiB. */
    . = 0x00100000;
    __kernel_start = .;

    /* Multiboot2 header must remain near the beginning. */
    .multiboot ALIGN(8) :
    {
        KEEP(*(.multiboot))
    }

    /* Executable code. */
    .text ALIGN(0x1000) :
    {
        *(.text)
        *(.text.*)
    }

    /* Read-only data. */
    .rodata ALIGN(0x1000) :
    {
        *(.rodata)
        *(.rodata.*)
    }

    /* Initialized data. */
    .data ALIGN(0x1000) :
    {
        *(.data)
        *(.data.*)
    }

    /* Uninitialized data. */
    .bss ALIGN(0x1000) :
    {
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }

    __kernel_end = .;

    /* Discard unnecessary metadata. */
    /DISCARD/ :
    {
        *(.comment)
        *(.eh_frame)
        *(.note.GNU-stack)
    }
}
