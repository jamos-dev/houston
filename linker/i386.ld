/* Houston - Linker script for i386 kernel */

ENTRY(entry)

SECTIONS
{
    . = 1M;

    /* Kernel physical address boundaries for PMM reservation */
    _kernel_start = .;

    .multiboot ALIGN(4K) : ALIGN(4K)
    {
        *(.multiboot_header)
    }

    .text : ALIGN(4K)
    {
        *(.text)
        *(.text.*)
    }

    .rodata : ALIGN(4K)
    {
        *(.rodata)
        *(.rodata.*)
    }

    .data : ALIGN(4K)
    {
        *(.data)
        *(.data.*)
    }

    .bss : ALIGN(4K)
    {
        *(COMMON)
        *(.bss)
        *(.bss.*)

        . = ALIGN(16);
        _boot_stack_pointer = . + 16K;
    }

    /* Kernel physical address boundaries for PMM reservation */
    _kernel_end = .;
}
