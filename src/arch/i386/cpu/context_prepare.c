#include "arch/i386/context.h"
#include "kernel/thread.h"

#define FRAME_WORDS 6u
#define STACK_ALIGNMENT 16u

bool thread_prepare_context(struct thread *thread, void (*trampoline)(void),
                            void (*fallback)(void))
{
    if (!thread || !trampoline || !fallback || thread->state != THREAD_NEW ||
        thread->saved_esp || !thread->stack_base) {
        return false;
    }

    uintptr_t base = (uintptr_t)thread->stack_base;
    size_t size = thread->stack_size;
    if (size < FRAME_WORDS * sizeof(uint32_t) || size > UINTPTR_MAX - base ||
        (base + size) % STACK_ALIGNMENT != 0) {
        return false;
    }

    /* context_switch pops four registers, then RET enters the trampoline. */
    uint32_t *frame = (uint32_t *)(base + size - FRAME_WORDS * sizeof(uint32_t));
    frame[0] = 0; /* EDI */
    frame[1] = 0; /* ESI */
    frame[2] = 0; /* EBX */
    frame[3] = 0; /* EBP */
    frame[4] = (uintptr_t)trampoline;
    frame[5] = (uintptr_t)fallback;
    thread->saved_esp = frame;
    return true;
}
