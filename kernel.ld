/* Linker script for Reissue Linux 0.0.1 x86_64 kernel */

ENTRY(_start)

SECTIONS
{
    /* Kernel starts at 2MB */
    . = 0x200000;

    /* Text section (code) */
    .text : ALIGN(4K) {
        *(.text)
        *(.text.*)
    }

    /* Read-only data */
    .rodata : ALIGN(4K) {
        *(.rodata)
        *(.rodata.*)
    }

    /* Read-write data (initialized) */
    .data : ALIGN(4K) {
        *(.data)
        *(.data.*)
    }

    /* Uninitialized read-write data */
    .bss : ALIGN(4K) {
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }

    /* Discard sections we don't need */
    /DISCARD/ : {
        *(.comment)
        *(.eh_frame)
        *(.note.GNU-stack)
    }
}