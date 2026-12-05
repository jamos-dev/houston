/* Houston - Interrupt Descriptor Table */

#ifndef IDT_H
#define IDT_H

/* IDT entry — 8 bytes
 *
 * IDT descriptor format (8 bytes):
 *   Base Low     [15..0]   — lower 16 bits of handler address
 *   Selector     [15..0]   — segment selector (GDT_CODE = 0x08)
 *   Zero         [7..0]    — always 0
 *   Type Attr    [7..0]    — gate type + attributes (see constants below)
 *   Base High    [15..0]   — upper 16 bits of handler address
 */
struct idt_entry {
    unsigned short base_low;    /* Base 15..0 */
    unsigned short selector;    /* GDT selector */
    unsigned char zero;         /* Always 0 */
    unsigned char type_attr;    /* Type + attributes */
    unsigned short base_high;   /* Base 31..16 */
} __attribute__((packed));

/* IDT pointer for lidt instruction — 6 bytes
 *
 * IDT pointer format (used by lidt instruction):
 *   Limit  [15..0]   — IDT size - 1 (256 * 8 - 1 = 2047)
 *   Base   [31..0]   — physical address of IDT table
 */
struct idt_ptr {
    unsigned short limit;       /* Size of IDT - 1 */
    unsigned int base;          /* Base address */
    unsigned int reserved;      /* Reserved, must be 0 */
} __attribute__((packed));

/* Interrupt frame — stack layout when entering C handler
 *
 * Register order is determined by explicit push sequence in ASM stub:
 *   push edi, push esi, push ebp, push ebx, push edx, push ecx, push eax (EIP)
 *   push ss, pushfd
 *
 * ESP points to EFLAGS (top of stack). Frame fields correspond to stack positions:
 *   [ESP+0] = EFLAGS, [ESP+4] = SS, [ESP+8] = EIP, etc.
 */
struct interrupt_frame {
    unsigned int eflags;        /* [ESP+0] — pushfd */
    unsigned int ss;            /* [ESP+4] — push ss */
    unsigned int eip;           /* [ESP+8] — push eax (EIP from call/pop) */
    unsigned int eax;           /* [ESP+12] — push eax (original EAX) */
    unsigned int ecx;           /* [ESP+16] — push ecx */
    unsigned int edx;           /* [ESP+20] — push edx */
    unsigned int ebx;           /* [ESP+24] — push ebx */
    unsigned int ebp;           /* [ESP+28] — push ebp */
    unsigned int esi;           /* [ESP+32] — push esi */
    unsigned int edi;           /* [ESP+36] — push edi */
};

/* Type attributes — type_attr byte of IDT descriptor
 *
 * Bit structure [7..0]:
 *   Bit 7 (P):    Present = 1 (descriptor is in memory)
 *   Bits 6-5 (DPL): Descriptor Privilege Level = 00 (Ring 0)
 *   Bit 4 (S):    Segment type = 0 (gate descriptor, not segment)
 *   Bits 3-0 (Type):
 *     1110 (0xE) = interrupt gate — auto-disables interrupts on entry
 *     1111 (0xF) = trap gate  — does not disable interrupts on entry
 *
 * 0x8E = 1000 1110 = P(1) | DPL(00) | S(0) | Type(1110) = interrupt gate, Ring 0
 * 0x8F = 1000 1111 = P(1) | DPL(00) | S(0) | Type(1111) = trap gate, Ring 0
 *
 * Difference: interrupt gate disables interrupts on entry (safer),
 * trap gate does not (needed for some exceptions like #PF).
 */
#define IDT_INT_GATE_RING0    0x8E  /* Interrupt gate, Ring 0 */
#define IDT_TRAP_GATE_RING0   0x8F  /* Trap gate, Ring 0 */

#define IDT_ENTRIES 256

/* GDT selector для kernel code segment (используется во всех IDT gate) */
#define GDT_CODE_SELECTOR     0x08

/* Mask для извлечения младших 16 бит адреса */
#define LOW16_MASK            0xFFFF

/* Initialize IDT */
void idt_init(void);

/* ASM function to load IDT */
void idt_load(struct idt_ptr *ptr);

#endif /* IDT_H */
