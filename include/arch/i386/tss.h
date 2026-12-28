/* Houston - Fixed part of the 32-bit i386 Task State Segment */

#ifndef HOUSTON_I386_TSS_H
#define HOUSTON_I386_TSS_H

#include <stddef.h>
#include <stdint.h>

struct tss_entry {
    uint16_t previous_task;
    uint16_t reserved0;

    /* Stack pointers and selectors for privilege changes. */
    uint32_t esp0;
    uint16_t ss0;
    uint16_t reserved1;
    uint32_t esp1;
    uint16_t ss1;
    uint16_t reserved2;
    uint32_t esp2;
    uint16_t ss2;
    uint16_t reserved3;

    /* Hardware task switching state, unused by our software scheduler. */
    uint32_t cr3;
    uint32_t eip;
    uint32_t eflags;
    uint32_t eax;
    uint32_t ecx;
    uint32_t edx;
    uint32_t ebx;
    uint32_t esp;
    uint32_t ebp;
    uint32_t esi;
    uint32_t edi;

    uint16_t es;
    uint16_t reserved4;
    uint16_t cs;
    uint16_t reserved5;
    uint16_t ss;
    uint16_t reserved6;
    uint16_t ds;
    uint16_t reserved7;
    uint16_t fs;
    uint16_t reserved8;
    uint16_t gs;
    uint16_t reserved9;
    uint16_t ldt;
    uint16_t reserved10;

    uint16_t trap;       /* Bit 0 is T. Bits 1-15 are reserved. */
    uint16_t iomap_base; /* Byte offset from the start of the TSS. */
} __attribute__((packed));

_Static_assert(sizeof(struct tss_entry) == 104, "Invalid i386 TSS size");
_Static_assert(offsetof(struct tss_entry, esp0) == 4, "Invalid TSS ESP0 offset");
_Static_assert(offsetof(struct tss_entry, ss0) == 8, "Invalid TSS SS0 offset");
_Static_assert(offsetof(struct tss_entry, iomap_base) == 102, "Invalid TSS I/O map offset");

/* i386 cdecl, CPL 0. Load TR once with an available TSS in the active GDT. */
void tss_load(uint16_t selector);

#endif /* HOUSTON_I386_TSS_H */
