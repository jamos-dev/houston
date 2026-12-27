**English** · [Русский](../ru/specs/thread_exit.md)

# 14.2.6.1. Kernel thread termination

**Approved design.** [Step 14.2.6.3](../architecture.md) implements public `thread_exit()` and termination on return from `entry(arg)`. See the [roadmap](../roadmap.md). Scope is one i386 CPU, Ring 0 and one address space.

**Update after 14.2.7.** The test conditions below describe stage 14.2.6. [Reclamation](thread_reclamation.md) in thread_create() or Idle can now release the stack and descriptor before the caller resumes. Do not access them after possible collection.

## Contract

Declaration in [thread.h](../../include/kernel/thread.h) for GNU C99:

```c
void thread_exit(void) __attribute__((noreturn));
```

Only the running worker created by `thread_create()` can end itself. The worker must release its locks and finish using shared resources first. There is no result, cancellation of another thread, join or automatic cleanup of `arg`. The caller supplying the argument owns its lifetime.

In [thread.c](../../src/kernel/thread.c), `thread_trampoline()` calls `thread_exit()` when the entry function returns. A worker can also call it directly. The synthetic return address of the trampoline remains `thread_fallback`. An unexpected RET there executes CLI and loops on HLT without assuming a C caller frame.

## Handoff with interrupts disabled

1. Require thread context, DF=0 and either initial IF value. Call `cpu_interrupts_disable()` before reading scheduler state. CLI prevents maskable IRQ delivery on this CPU. It does not block exceptions or NMI. Never call exit from either. An IRQ before CLI may preempt the still-running worker safely.
2. Reject a missing current thread, Boot, Idle, any state except `THREAD_RUNNING`, or nonzero `irq_depth`, `irq_guard_depth` or `preempt_count`. Exiting inside a guard would strand its nesting count. Use the existing fatal scheduler path for invalid calls. Never return an error to the dying worker.
3. Keep the worker running and linked during selection. Call `scheduler_pick_next()` once. Search after the current worker, then wrap to the head, considering only `THREAD_READY`. For exit only, map NULL to [Idle](idle.md) if scheduling is enabled. Before `scheduler_enable()`, allow a ready peer such as Boot for manual switching. Without one, fail before changing state. Idle needs a configured wake source for useful progress.
4. Extend private `switch_to()` to admit `THREAD_TERMINATED` as an outgoing state for ordinary workers only. Permit Idle as a target for blocking or termination with scheduling enabled. Preserve existing yield, direct-switch and blocking restrictions. Validate a distinct ready target with a saved frame before any mutation.
5. With IF=0, `start_quantum()` consumes any pending request and resets the budget. Mark the worker `THREAD_TERMINATED`, the target `THREAD_RUNNING`, then update `current_thread` and invoke `context_switch()`. No allocation, output, IRQ acknowledgement or IF restoration on this successful exit path. A rejected switch or any return to the exiting call is fatal.

## Where execution continues

The existing [i386 cdecl switch](../../src/arch/i386/cpu/context.asm) saves EBP, EBX, ESI and EDI and records ESP even for the dead worker. After loading the target ESP it pops EDI, ESI, EBX and EBP. RET takes EIP from the target stack. This software switch creates no hardware interrupt frame.

A fresh worker starts in the trampoline, fresh Idle in its loop. A suspended voluntary caller restores its own flags. A suspended [IRQ exit](preemption.md) finishes unwinding through IRET, which restores EIP, CS and EFLAGS in Ring 0. EOI was already sent before that switch. No new ASM interface is needed.

## Lifetime

`THREAD_RUNNING → THREAD_TERMINATED` is final. Leave the descriptor in the list with its stack allocated. Selection skips it, direct switching requires READY and wakeups must accept only BLOCKED threads. A saved ESP does not grant permission to resume. Keep list links and IDs unchanged.

The old stack carries live calls and receives four pushes before ESP changes. The descriptor receives the saved ESP. Freeing either early can corrupt memory. The existing `thread_free()` is for unpublished allocations only. Reclamation from another stack, unlinking and outstanding references belong to the next resource-management stage. Until then repeated creation can exhaust the 64 KiB heap.

## Acceptance test plan

Use `make -B THREAD_TESTS=1`, QEMU with an external timeout and GDB. See [architecture](../architecture.md) for 14.2.6.2–14.2.6.4 results and reproduction commands. The separate exit_stress scenario covers preemption and a pending request at exit. After seven workers, 7792 free bytes remain and the eighth stack cannot fit. Resource reclamation remains a separate task.

- In a fresh VM, return from A and explicitly exit B. Verify A → B → Boot, exactly one entry each, no execution after exit, intact list links and two terminal states. Check direct-switch rejection and repeated skips on yield and PIT expiry. Include a manual return to Boot before enabling scheduling.
- With Boot blocked and a timed wakeup armed, let the last worker exit to Idle. Wake only Boot via IRQ0. Verify one EOI per real IRQ0, IF, restored ESP, stack markers and a fresh quantum. In GDB inspect the state before the ESP change and the target EIP after RET.
- Exercise initial IF=0 and IF=1, a pending reschedule and timer preemption around exit. Compare heap and PMM statistics after creation and after exit. Expect retained allocations. Use separate runs for exhaustion and for invalid calls from Boot, Idle, IRQ, both guard types and a disabled scheduler without a ready peer. Expect a fatal stop before partial handoff on invalid calls.
- In [thread tests](../../src/kernel/tests/thread_test.c) a failed CHECK halts the kernel and exit_order marks successful progress. Never revive a real terminated worker. The old selection fixture temporarily edits states before any switch. Keep the 1000-round Idle regression, test 32, 64 and 128 MiB and boot the normal Shell.
