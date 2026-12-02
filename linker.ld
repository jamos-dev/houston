/* Houston - Linker script for i386 kernel */

ENTRY(entry)

SECTIONS
{
    . = 1M;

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
        BOOT_STACK_POINTER = (. + 16K);
        *(COMMON)
        *(.bss)
        *(.bss.*)
    }
}
