/* Houston - Interrupt Descriptor Table */

#ifndef IDT_H
#define IDT_H

/* IDT entry — 8 bytes */
struct idt_entry {
    unsigned short base_low;    /* Base 15..0 */
    unsigned short selector;    /* GDT selector */
    unsigned char zero;         /* Always 0 */
    unsigned char type_attr;    /* Gate type + attributes */
    unsigned short base_high;   /* Base 31..16 */
} __attribute__((packed));

/* IDT pointer for lidt instruction — 6 bytes */
struct idt_ptr {
    unsigned short limit;       /* IDT size - 1 */
    unsigned int base;          /* Base address */
    unsigned int reserved;      /* Reserved, must be 0 */
} __attribute__((packed));

/* Interrupt frame — stack layout when entering C handler.
 * ESP points to EFLAGS (top of stack).
 */
struct interrupt_frame {
    unsigned int eflags;        /* [ESP+0] — pushfd */
    unsigned int ss;            /* [ESP+4] — push ss */
    unsigned int eip;           /* [ESP+8] — EIP at interrupt time */
    unsigned int eax;           /* [ESP+12] — original EAX */
    unsigned int ecx;           /* [ESP+16] — original ECX */
    unsigned int edx;           /* [ESP+20] — original EDX */
    unsigned int ebx;           /* [ESP+24] — original EBX */
    unsigned int ebp;           /* [ESP+28] — original EBP */
    unsigned int esi;           /* [ESP+32] — original ESI */
    unsigned int edi;           /* [ESP+36] — original EDI */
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
