**English** · [Русский](../ru/specs/thread_reclamation.md)

# 14.2.7.1. Reclaiming terminated kernel threads

**Approved design.** In the [kernel at step 14.2.7.4](../architecture.md) thread_create() collects terminated workers before allocation in both builds. [Termination](thread_exit.md) retains the stack and descriptor until collection. Idle collects after CLI before ready selection. Early wakeup before CLI defers collection. See the [roadmap](../roadmap.md). Scope is one i386 CPU, Ring 0, a shared address space and the existing heap.

## Why the stack must survive exit

[thread_exit()](../../src/kernel/thread.c) clears IF and switches away. The scheduler publishes the new current pointer while ESP still belongs to the old worker. The [NASM switch](../../src/arch/i386/cpu/context.asm) pushes EBP, EBX, ESI and EDI there, then writes ESP through the old descriptor. Freeing either allocation before those writes risks corrupting the heap. Comparing the current pointer alone cannot establish safety during handoff.

After loading ESP, the CPU pops registers and RET takes EIP from the incoming stack. A new worker enters the trampoline, a voluntary caller resumes in C and a preempted thread may still be completing [IRQ exit](preemption.md) through IRET. A call placed after context_switch() runs in the resumed caller with its own old locals and misses fresh stacks. Keep allocation out of ASM, IRQ handlers and their return paths.

## Alternatives

| Option | When memory becomes available | Cost and failure mode |
|---|---|---|
| Next running thread | Potentially on the first handoff | Must cover fresh worker, fresh Idle, voluntary return and deferred IRQ return. A single pending pointer can be overwritten if another worker exits before collection. |
| Idle alone | When no ordinary thread can run | Simple, but a runnable Boot creating workers can keep Idle out forever. |
| Dedicated reaper | When scheduled | Needs a stack, wakeup protocol and scheduling policy. A heap-backed worker would occupy one of seven slots. |
| Deferred queue | At the next safe drain | Handles bursts, but needs a drain policy and either a second link or detachment during exit. The existing next link belongs to the ordinary list. |

## Agreed design

Scan the existing list for `THREAD_TERMINATED` at safe thread-context points. The 64 KiB heap currently fits seven worker pairs. Even repeated linear removal is bounded at this scale. No extra queue, thread, state, ASM changes or scheduler hooks are needed.

Internal C interface in [thread.c](../../src/kernel/thread.c):

```c
static void thread_reap_terminated(void);
```

- Call in `thread_create()` after validating the current thread, entry and ID supply, before the first allocation. A valid creation attempt can collect old workers even if the new allocation fails. A failed attempt still publishes nothing and consumes no ID.
- Call in [Idle](idle.md) after CLI and before the ready scan, including the first entry. Keep the empty scan and STI/HLT sequence intact. An Idle stack suspended in IRQ exit must finish that return first.
- Require a stable running thread on its own stack, IF=0, DF=0 and thread context outside IRQs. No switch, blocking, scheduling request or IF restoration during the scan. Never call from exit, the stack transition or the allocator. Tests may expose the same helper under THREAD_TESTS for an explicit final drain.
- No deadline is guaranteed. If runnable code never creates another worker or reaches Idle, dead allocations remain and unrelated heap requests can fail. A general collection API or a reaper would require separate agreement. Measure IRQ latency before extending this policy to larger lists.

## Removal and ownership

1. Start at the list head. Save the successor before removal because [thread_list_remove()](../../src/kernel/thread_list.c) clears the removed link. Leave live entries in their original order.
2. Only a listed, terminated, heap-backed worker is eligible. Never release Boot, Idle or the current thread. Treat a terminal protected descriptor, missing stack or failed unlink as an invariant violation. Stop before freeing that candidate.
3. Remove exactly once, preserving head and tail. Release the original stack_base allocation, then the descriptor. Never free saved_esp, the aligned top, entry or arg. Continue from the saved successor without inspecting the released object.
4. Keep the [thread_free() contract](../../include/kernel/thread.h) for unpublished allocations. Factor its two releases into a private helper shared with the collector. The [heap](../../src/kernel/memory/heap.c) validates and merges blocks. kfree returns void, so a diagnostic is a test failure and cannot support rollback or a blind retry. A second scan cannot find already detached entries.

The kernel owns both allocations. Treat pointers from thread_create() and thread_current() as borrowed. Do not retain a worker pointer across an opportunity for that worker to exit and be collected. Copy its numeric ID while valid for tracing. After a switch, enabling IRQs or collection, re-establish lifetime before using any saved reference. A reused address can identify a different worker. Reading an old state or ID through a dangling pointer is already invalid. No join, external references, automatic argument cleanup or ID reuse is proposed. Keep arg alive for all worker use and never place another live worker's data on a retiring stack.

## Verification plan

- First test explicit collection with automatic calls disabled. Cover an empty eligible set, adjacent dead workers, middle and tail removal, mixed READY/BLOCKED survivors, repeated collection and unchanged Boot. Check head, tail, order, saved ESP and stack markers of survivors. Test failures on protected descriptors in an isolated fixture.
- Before enabling Idle collection, adapt [thread tests](../../src/kernel/tests/thread_test.c). The C → Idle → Boot case can release A, B and C before Boot checks them. Record completion in independent storage. Check list membership by walking live entries and comparing copied IDs. Never pass a released pointer to thread_switch_to(). Preserve direct rejection tests before collection.
- Replace the retained-worker exhaustion expectation in exit_stress. With a fresh heap run 1000 create/exit rounds without Idle, alternating return and explicit exit. Check increasing IDs, one completion each and bounded heap use. After an explicit drain expect one free block with 65528 payload bytes and unchanged PMM counts. The 16 mapped pages remain allocated. Separately keep seven workers alive, verify failure and rollback on the eighth, then terminate, collect and retry.
- Exercise preemption, pending rescheduling, a fresh and a resumed Idle, and return to Boot. In GDB verify ESP outside the victim stack at both frees, IF=0, no IRQ execution and no double release. Run `make -B THREAD_TESTS=1` and QEMU at 32, 64 and 128 MiB with external timeouts, then boot the normal Shell via GRUB. The architecture records explicit, creation-time and Idle collection results.

## Final verification of 14.2.7

Both builds passed the Multiboot 1 check on the final run. The normal suite and exit_stress passed at 32, 64 and 128 MiB in QEMU. Each stress run covered 1000 exits without Idle, failure with seven live workers followed by successful retry and 1000 exits with Idle collection. Only Boot remained, with one free block of 65528 payload bytes and unchanged PMM counts.

At 64 MiB GDB recorded 2000 calls to kfree() on the Idle stack with IF=0 and irq_depth=0 and 1000 IRQ0 acknowledgements. The normal Shell via GRUB handled help, ticks (381 and 466) and mem. See [architecture](../architecture.md) for the commands and early wakeup case. IRQ latency was not measured. Callers manage the lifetime of borrowed references.
