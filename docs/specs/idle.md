**English** · [Русский](../ru/specs/idle.md)

# 14.2.5.1. Idle thread design

**Approved design.** The [kernel at step 14.2.5.8](../architecture.md) prepares the Idle context and supports a blocking transfer between ordinary threads in tests. Tests also run Idle and wake Boot via IRQ0. See the [roadmap](../roadmap.md) and [IRQ exit design](preemption.md). Scope is one i386 CPU, Ring 0, one address space and maskable PIC interrupts. Blocking APIs, termination, SMP and changes to Shell are separate work.

## When does the CPU need Idle?

[Boot initialization](../../src/kernel/core/main.c) calls thread_init() after heap setup. Boot is a normal participant. Today the [scheduler](../../src/kernel/thread.c) keeps the running thread when no peer is ready. That remains correct while the caller can run. Only a caller that must stop running and has no ready successor needs Idle. An ordinary yield or quantum expiry alone must never send a runnable thread to sleep.

## Lifetime and first entry

Prepare one private static struct thread and a static 8192-byte stack aligned to 16 bytes. This costs permanent kernel memory, preserves the seven heap-backed workers in the stress test and needs no allocation during an IRQ. Keep Idle outside the normal list with next = NULL. Identify it by pointer. Reserve UINT32_MAX for diagnostics, reject that ID before ordinary allocation, keep Boot at 0 and the first worker at 1.

In thread_init() with IF=DF=0, reject repeated initialization first. Prepare Idle in THREAD_NEW with [thread_prepare_context()](../../src/arch/i386/cpu/context_prepare.c), a dedicated non-returning void idle_loop(void) and thread_fallback. Publish only after success. On failure return false without publishing Boot or Idle. Reset any staged state before retry. Never free, block or terminate Idle.

The initial 24 bytes hold EDI, ESI, EBX, EBP, idle_loop and the fallback. The existing [context_switch()](../../src/arch/i386/cpu/context.asm) restores four registers and RET enters C with (ESP + 4) mod 16 = 0. This direct entry keeps IF clear for the first scan. The ordinary trampoline can enable interrupts before invoking a worker. No new assembly or frame format is needed.

## Selection and handoff

Choose with IF=DF=0 outside IRQ handlers and both guards. Require an enabled scheduler and a usable wake source before blocking the last runnable thread. Reject blocking before changing state if these conditions fail.

| Current situation | Decision |
|---|---|
| Ordinary thread, another READY thread | Scan after current, wrap once, select first READY peer |
| Ordinary RUNNING thread, no peer | Continue and refresh its quantum |
| Ordinary thread entering BLOCKED, no peer | Transfer to Idle |
| Idle, normal READY thread exists | Select first READY from head |
| Idle, no normal READY thread | Stay on this stack and wait |

The normal scan stops when it reaches current again. From Idle scan head to NULL once, including an empty list. Searching for Idle in the list would never terminate. Idle alternates between THREAD_READY off-list and THREAD_RUNNING on CPU. Prevent manual selection of Idle while ordinary work can run.

Public thread_switch_to() uses THREAD_READY for the outgoing thread. Internal switch_to() also accepts THREAD_BLOCKED. It validates the target before changing states. A blocked thread stays linked. States and current_thread change before ESP with IRQs disabled. Exactly one thread runs after handoff. Only ordinary threads receive a full five-tick quantum at this stage. Termination needs a separate policy.

### 14.2.5.3. Selection contract

The call `scheduler_pick_next(head, current, idle)` requires non-null current and idle. The list is acyclic and stable. An ordinary current thread occurs exactly once, while Idle is always outside the list. Only Idle can be current with an empty list. NULL means continue on the current stack. If an ordinary current thread is already marked THREAD_BLOCKED and no peer is ready, the result points to Idle. Tests model this state on local descriptors. Production code does not yet block the current thread.

### 14.2.5.4. Blocking with a ready peer

In THREAD_TESTS=1, thread_test_block(false) saves IF and selects a peer while the caller is still RUNNING. No ready peer means rejection. BLOCKED is committed only at handoff. This avoids rollback and premature selection of Idle. To test wakeup the peer explicitly sets READY with IF=0. The call returns true after the caller resumes and false on rejection. Both paths restore the original IF. The normal build exposes no blocking API.

## Waiting without losing a wakeup

The idle_loop function uses the [CPU helpers](../../src/arch/i386/cpu/cpu.asm). The scan and handoff below are internal scheduler operations.

1. Disable local IRQs and scan the normal list.
2. If a thread is ready, transfer to it with IF=0. On return restart at step 1.
3. Otherwise call cpu_enable_and_halt() with IF=0. After return restart at step 1.

An IRQ between an unprotected empty check and HLT could publish work and return before the CPU sleeps. Starting with IF=0, STI sets IF and defers maskable interrupt delivery through the next instruction, HLT. A pending unmasked IRQ can then wake the CPU. Keep STI and HLT adjacent. A separate STI and RET would spend the delay on RET. CLI does not mask NMI or CPU exceptions. With all wake sources masked, waiting may last indefinitely.

On same-ring interrupt entry the CPU saves EFLAGS, CS and the return EIP after HLT. The interrupt gate clears IF. The [IRQ stub](../../src/arch/i386/interrupts/irq_stubs.asm) saves registers and clears DF. A wake handler first publishes THREAD_READY, then calls scheduler_request(). Only the outer safe exit after required EOI can switch. Keep the pending request until selection. When Idle resumes, the stub restores registers and IRET restores EIP, CS and EFLAGS. The helper returns with IF set. An IRQ before the next CLI is harmless because the loop checks again.

PIT still counts IRQ0 while Idle runs. Skip quantum accounting for Idle. A wakeup can run immediately at safe IRQ exit without waiting for five ticks. A tick with no work returns to the loop without a self-switch. [Shell](../../src/kernel/shell/shell.c) currently waits on its own stack. Its empty input queue does not imply an empty run queue.

## Planned verification

Use THREAD_TESTS=1, QEMU and GDB with an external timeout. The architecture records the context and selection checks. Three passes via thread_test_block(true) verified a pending IRQ0 before STI followed by two six-tick waits. Two further passes verified Idle → A → B → Boot for both wake orders.

- Verify alignment, stack bounds, distinct IDs, repeated initialization, reserved ID rejection and unchanged heap statistics.
- With only Boot runnable, exercise yield and PIT expiry. Confirm no entry to Idle. Repeat with several workers and check Round Robin.
- In a test-only handoff, block Boot with IF=0. Keep IRQ0 unmasked. Verify Boot stays BLOCKED, Idle runs and several ticks cause no self-switch. Have a test handler wake Boot once. Verify one EOI per real IRQ0 and a full quantum on return.
- Make IRQ0 pending after the empty scan before STI. Verify wakeup without a second tick. Inspect IF, saved EIP, ESP and the restored Boot marker. Repeat with two ready workers and verify list order.
- Re-run the 1000-round stress test and normal Shell boot. Review changes separately before enabling production blocking.

**14.2.5.8 results.** At 32, 64 and 128 MiB, 1000 Boot → Idle → Boot rounds took 2000 ticks. The normal Shell was verified through GRUB at 64 MiB. See [results and limitations](../architecture.md).
