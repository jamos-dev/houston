/* Houston - Interrupt Descriptor Table */

#ifndef IDT_H
#define IDT_H

#include <stdint.h>

/* IDT entry — 8 bytes */
struct idt_entry {
    uint16_t base_low;    /* Base 15..0 */
    uint16_t selector;    /* GDT selector */
    uint8_t zero;         /* Always 0 */
    uint8_t type_attr;    /* Gate type + attributes */
    uint16_t base_high;   /* Base 31..16 */
} __attribute__((packed));

/* IDT pointer for lidt instruction — 6 bytes */
struct idt_ptr {
    uint16_t limit;       /* IDT size - 1 */
    uint32_t base;        /* Base address */
    uint32_t reserved;    /* Reserved, must be 0 */
} __attribute__((packed));

/* Interrupt frame — stack layout when entering C handler.
 * ESP points to EFLAGS (top of stack).
 */
struct interrupt_frame {
    uint32_t eflags;        /* [ESP+0] — pushfd */
    uint32_t ss;            /* [ESP+4] — push ss */
    uint32_t eip;           /* [ESP+8] — EIP at interrupt time */
    uint32_t eax;           /* [ESP+12] — original EAX */
    uint32_t ecx;           /* [ESP+16] — original ECX */
    uint32_t edx;           /* [ESP+20] — original EDX */
    uint32_t ebx;           /* [ESP+24] — original EBX */
    uint32_t ebp;           /* [ESP+28] — original EBP */
    uint32_t esi;           /* [ESP+32] — original ESI */
    uint32_t edi;           /* [ESP+36] — original EDI */
};

/* Gate type attributes:
 * Bit 7 (P):    Present = 1
 * Bits 6-5 (DPL): 00 = Ring 0
 * Bit 4 (S):    0 = gate descriptor
 * Bits 3-0 (Type): 1110 = interrupt gate, 1111 = trap gate
 */
#define IDT_INT_GATE_RING0    0x8E  /* Interrupt gate, Ring 0 */
#define IDT_TRAP_GATE_RING0   0x8F  /* Trap gate, Ring 0 */

#define IDT_ENTRIES 256
#define GDT_CODE_SELECTOR     0x08
#define LOW16_MASK            0xFFFF

/* Exception vector numbers */
#define IDT_VECTOR_DIVIDE_ERROR       0
#define IDT_VECTOR_INVALID_OPCODE     6
#define IDT_VECTOR_GENERAL_PROTECT    13
#define IDT_VECTOR_PAGE_FAULT         14

/* PIC IRQ vector range (set by PIC remap) */
#define PIC_VECTOR_SHIFT              32

void idt_init(void);
void idt_load(struct idt_ptr *ptr);
void idt_register_pic(void);

#endif /* IDT_H */
