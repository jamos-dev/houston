#ifndef HOUSTON_I386_CONTEXT_H
#define HOUSTON_I386_CONTEXT_H

#include <stdint.h>

/* Cooperative i386 cdecl switch, Ring 0, shared address space and segments.
 * Enter and resume with IF=0 and DF=0. Each caller restores its own IF.
 * old_esp points to writable storage for the outgoing saved stack pointer.
 * new_esp points to a valid frame on a distinct stack, in ascending order:
 * EDI, ESI, EBX, EBP, return EIP. Respect C stack alignment on first entry.
 * Returns to this caller only when its saved stack is resumed.
 * EAX, ECX, EDX and arithmetic flags are volatile. No FPU/SIMD save.
 */
void context_switch(uint32_t **old_esp, uint32_t *new_esp);

#endif /* HOUSTON_I386_CONTEXT_H */
