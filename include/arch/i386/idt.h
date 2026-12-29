/* Houston - Interrupt Descriptor Table */

#ifndef IDT_H
#define IDT_H

#include <stddef.h>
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

/* Common exception and IRQ frame, starting at the saved EDI. */
struct interrupt_frame {
    uint32_t edi;
    uint32_t esi;
    uint32_t ebp;
    uint32_t esp_orig; /* ESP before PUSHAD, pointing at vector */
    uint32_t ebx;
    uint32_t edx;
    uint32_t ecx;
    uint32_t eax;
    uint32_t vector;
    uint32_t err;
    uint32_t eip;
    uint32_t cs;
    uint32_t eflags;
};

_Static_assert(sizeof(struct interrupt_frame) == 52, "Invalid exception frame size");
_Static_assert(offsetof(struct interrupt_frame, vector) == 32, "Invalid vector offset");
_Static_assert(offsetof(struct interrupt_frame, err) == 36, "Invalid error code offset");
_Static_assert(offsetof(struct interrupt_frame, eip) == 40, "Invalid EIP offset");
_Static_assert(offsetof(struct interrupt_frame, eflags) == 48, "Invalid EFLAGS offset");

/* Only present on a Ring 3 to Ring 0 transition in protected mode. */
struct user_interrupt_frame {
    struct interrupt_frame common;
    uint32_t user_esp;
    uint32_t user_ss; /* Only the low 16 bits hold the selector. */
};

_Static_assert(sizeof(struct user_interrupt_frame) == 60, "Invalid user frame size");
_Static_assert(offsetof(struct user_interrupt_frame, user_esp) == 52, "Invalid user ESP offset");
_Static_assert(offsetof(struct user_interrupt_frame, user_ss) == 56, "Invalid user SS offset");

/* The saved CS identifies the interrupted context, not the current handler. */
static inline uint32_t interrupt_frame_cpl(const struct interrupt_frame *frame)
{
    return frame->cs & 3u;
}

#define IDT_INT_GATE_RING0    0x8E  /* Interrupt gate, Ring 0 */
#define IDT_TRAP_GATE_RING0   0x8F  /* Trap gate, Ring 0 */

#define IDT_INT_GATE_RING3    0xEE  /* Present 32-bit interrupt gate, DPL 3 */
#define IDT_VECTOR_SYSCALL    0x80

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
