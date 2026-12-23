**English** · [Русский](../ru/specs/preemption.md)

# IRQ0 and kernel preemption (14.2.4.1–14.2.4.3)

**Approved design.** This study describes the baseline before 14.2.4.4. See the [architecture](../architecture.md) and [roadmap](../roadmap.md) for implementation status and limitations.

## Current path

1. [PIT channel 0](../../src/arch/i386/timer/pit.c) receives command 0x36 on port 0x43 and divisor 11931 (1193182 / 100 with integer division) low byte first on port 0x40. Mode 3 gives approximately 100 Hz. [PIC initialization](../../src/arch/i386/interrupts/pic.c) maps IRQ0 to vector 32 and registers `timer_handler()`. [Normal boot](../../src/kernel/core/main.c) unmasks IRQ0 before Shell. Thread tests keep IF clear.
2. On delivery via [IDT](../../src/arch/i386/interrupts/idt.c) gate 0x8E, selector 0x08, the CPU pushes EFLAGS, CS and EIP on the current Ring 0 stack and clears live IF and TF. IRQ0 has no CPU error code. No privilege transition means no saved SS or ESP. The saved flags retain the interrupted IF. See [Intel 80386, §9.6 (English)](https://www.scs.stanford.edu/05au-cs240c/lab/i386/s09_06.htm).
3. [pic_stub_0](../../src/arch/i386/interrupts/irq_stubs.asm) pushes zero and 32. The common stub uses PUSHAD and CLD. EBX holds the frame address F across the C call. The stub rounds ESP down to 16 bytes, subtracts 12 and pushes F. Before CALL, ESP is aligned. On entry to `pic_handler`, ESP = (F & ~15) − 20 and [ESP+4] holds F. The outgoing EBX is already in the frame.
4. The dispatcher subtracts 32, calls the registered handler and then calls `pic_send_eoi(0)`. The handler increments the unsigned 32-bit tick counter only. IRQ0 sends exactly one EOI, value 0x20 to master port 0x20. Moving to another thread before EOI could leave IRQ0 in service and stall subsequent timer delivery. Preserve the special IRQ7 and IRQ15 paths.
5. The stub restores ESP from EBX. POPAD skips the saved ESP slot. ADD discards 8 bytes. IRET restores EIP, CS and EFLAGS, including the interrupted IF and DF. EOI does not enable interrupts.

## Frame and GDB evidence

[struct interrupt_frame](../../include/arch/i386/idt.h) occupies 52 bytes. Each slot below occupies 4 bytes. Values are hexadecimal from the third IRQ0 in a normal QEMU boot with 64 MiB. Exact addresses and unrelated flags vary by build and run.

```text
F = 0x0014DA98
+00 EDI  00001000   +04 ESI  00000000   +08 EBP 0014DB28   +12 esp_orig 0014DAB8
+16 EBX  00009500   +20 EDX  00000000   +24 ECX 00000720   +28 EAX      00000001
+32 vec  00000020   +36 err  00000000   +40 EIP 00101047   +44 CS       00000008
+48 EFLAGS 00010202
```

Offsets are decimal. `esp_orig = F + 32` points to the vector. Pre-IRQ ESP = F + 52 = 0x0014DACC. Shell waited via STI and HLT. The saved EIP points to the following RET. At stub entry ESP was 0x0014DAC0 and live EFLAGS 0x2. C entry ESP was 0x0014DA7C, so ESP modulo 16 was 12. The tick count advanced from 2 to 3 before OUT. The master ISR changed from 0x01 to 0x00 by IRET. Immediately before IRET the seven general registers matched entry, ESP was 0x0014DAC0 and live EFLAGS 0x16. After one instruction ESP was 0x0014DACC, EIP 0x00101047 and EFLAGS 0x10202 with IF set.

Rebuild the normal ELF and start GDB from the repository root. Use a fresh session. Check the IRET offset in the disassembly before using +22.

```sh
make -B build
gdb -nx build/houston.elf
```

```gdb
target remote | qemu-system-i386 -kernel build/houston.elf -m 64 -display none -S -gdb stdio
hbreak *pic_stub_0
ignore 1 2
continue
info registers
x/3wx $esp
monitor info pic
x/12i pic_stub_common
thbreak *pic_handler
continue
info registers esp ebx eflags
x/13wx $ebx
thbreak *timer_handler
continue
p *(unsigned*)&tick_count
thbreak *outb
continue
p *(unsigned*)&tick_count
x/3wx $esp
thbreak *pic_stub_common+22
continue
monitor info pic
info registers
si
info registers
monitor quit
```

## Options for one CPU

**A. Switch IRQ frames.** Return the selected frame pointer to ASM and restore it via POPAD and IRET. The current stub unconditionally restores ESP from EBX, so changing a C pointer alone cannot work. A single return format suits future user-mode entry, but first launch and voluntary yield need compatible frames or an explicit bridge. The current 24-byte initial stack layout cannot be consumed as a 52-byte IRQ frame.

**B. Suspend the IRQ return path.** After EOI with IF=0, make an ordinary aligned call to the existing [switch helper](../../src/kernel/thread.c). The interrupted registers, flags and EIP stay on that thread's stack. The inner [context_switch](../../src/arch/i386/cpu/context.asm) saves only the cooperative continuation. Its RET resumes the appropriate caller. Eventually the original IRQ path unwinds and its IRET restores the interrupted state. This preserves the existing first-entry format but increases stack use and requires separate IF rules for each return path.

**C. Defer the decision.** The timer requests rescheduling when a quantum expires. Checking only on voluntary calls leaves a compute loop uninterruptible by the scheduler. Checking at a safe outer IRQ exit after EOI can preempt that loop if IF was enabled. C specifies when to switch and can use A or B to perform it.

**Approved combination C + B.** Keep the timer callback short. At the end of PIC dispatch after EOI, complete any IRQ bookkeeping before switching. Allow only outermost, initialized, preemptible Ring 0 contexts with no critical section active and a valid ready peer. Never carry a global IRQ-depth count or lock into another thread. Keep a deferred request if switching is unsafe. Define request consumption, quantum reset and no-peer behavior before implementation. A suspended IRQ return must never send a second EOI.

Keep IF=DF=0 during handoff. The interrupted path relies on IRET. A voluntary caller must save and restore its own prior IF around the switch. A fresh trampoline needs an explicit enable point after publication and handoff. Otherwise a new CPU-bound worker starts with IF=0 and cannot be preempted. Keep cooperative tests isolated. Shared segment selectors and CR3 are assumed. Forbid FPU/SIMD use until saved. Ring 3 will require a per-thread kernel stack selected through TSS. On entry from user mode the CPU also saves old SS and ESP. Revisit segment handling and return validation then.

## Critical sections and validation before enabling preemption

- Protect thread list edits, state changes, current pointer and stack transfer as one operation. On one CPU use short sections with [saved IF](../../src/arch/i386/cpu/cpu.asm), restore in reverse order and never yield while protecting shared data. CLI alone cannot prevent voluntary switches or exceptions.
- Respect the [heap contract](../../include/kernel/memory/heap.h) during split, merge and validation. Protect [PMM](../../src/kernel/memory/pmm.c) bitmap and counter updates together. Serialize [VMM](../../src/kernel/memory/vmm.c) walks against mapping changes, TLB invalidation and frame reuse. Avoid allocation, freeing and long scans on IRQ exit.
- Serialize [VGA](../../src/drivers/video/vga.c) cursor, scrolling and multi-character output. Keep normal printk off the timer path. Preserve the [keyboard queue](../../src/drivers/input/keyboard.c) IF contract and [Shell](../../src/kernel/shell/shell.c) empty-check through STI/HLT. HLT stops the CPU even when peers are ready. Start with isolated workers. Review Shell waiting before mixing workloads.
- Protect PIC mask read-modify-write operations and handler registration. Never wait for ticks with IF=0. Long masked intervals can lose timer events. Measure stack headroom on 8 KiB stacks with the IRQ and C frames present. Test two non-yielding loops, mixed voluntary returns, repeated timer delivery, IRQ1, blocked peers, protected updates and register restoration. These are future tests.

## 14.2.4.2. Approved context design (C + B)

The timer requests scheduling. The outer IRQ exit may switch only after EOI and completion of global IRQ bookkeeping. The suspended continuation belongs entirely to its thread. The current kernel has no IRQ scheduling hook. All interrupt-driven transitions below are design checks.

### Stack contract

Keep [context_switch()](../../src/arch/i386/cpu/context.asm) and the single [saved_esp field](../../include/kernel/thread.h). Let S denote the incoming saved ESP. The switch stores the outgoing ESP after four pushes, loads S, pops four registers and executes a near RET. The caller must hold distinct valid stacks and keep IF=DF=0 across selection, publication of the new current pointer and transfer. The running descriptor's saved pointer may be stale.

```text
S +  0   EDI
S +  4   ESI
S +  8   EBX
S + 12   EBP
S + 16   EIP for RET
S + 20   ESP after RET
```

**N — new.** The [initial frame](../../src/arch/i386/cpu/context_prepare.c) occupies 24 bytes. S = top − 24. Four zeros precede the trampoline address. RET leaves ESP = top − 4 pointing at the emergency fallback. Thus (ESP + 4) mod 16 = 0 at C entry. A new thread has no interrupted EFLAGS. Enable interrupts explicitly in the trampoline only for preemptible starts after handoff is complete and immediately before invoking the worker. Preserve IF=0 for cooperative tests.

**Y — voluntary.** Before selecting, the future yield path must save its own flags and clear IF with `cpu_interrupts_save()`. Keep that snapshot in the suspended call's local state. Restore only its IF via `cpu_interrupts_restore()` on resumption and on the no-peer path. The existing yield requires IF=0. Never yield inside protected updates. A cdecl caller treats EAX, ECX, EDX and arithmetic flags as volatile.

**I — interrupted.** For the same-ring case let P be the interrupted ESP. The [IRQ frame](../../src/arch/i386/interrupts/irq_stubs.asm) starts at F = P − 52. In increasing addresses the stack contains the switch prefix at S, live C calls and padding, then F through P − 1. No fixed S-to-F offset exists. EBX carries F at the ASM/C boundary. The C ABI preserves it across the whole call even when inner functions temporarily reuse EBX. After resumption the C calls unwind past the already acknowledged IRQ, then MOV ESP, EBX restores F. POPAD restores all seven interrupted general registers, skipping esp_orig. ADD ESP, 8 removes vector and placeholder. IRET loads EIP, CS and EFLAGS and leaves ESP = P. Keep IF clear until IRET. CLD protects C while the original DF remains in the hardware frame.

For Y and I, RET returns inside `thread_switch_to()` with ESP mod 16 = 0 at the caller's post-CALL position. The same EIP can occur in both. The remaining call chain selects the return path without a type tag. RET itself never restores EFLAGS. Never load S directly into the IRQ epilogue or pass F as S.

### Six transitions

The source keeps its own Y or I continuation for a later resume. The destination alone determines the immediate return. N can only be a destination until first entry.

- Y → N   RET → trampoline → worker (start IF policy)
- Y → Y   RET → target yield → restore target IF
- Y → I   RET → target IRQ exit → IRET (target EFLAGS)
- I → N   EOI → switch → RET → trampoline → worker (start IF policy)
- I → Y   EOI → switch → RET → target yield → restore target IF
- I → I   EOI → switch → RET → target IRQ exit → IRET (target EFLAGS)

The EOI shown belongs to the outgoing IRQ only. With no ready peer, Y restores its own IF and I returns through its own IRET. No stack switch occurs. Never transfer a global saved IF value between threads.

### Measurements and stack budget

Use separate 64 MiB sessions with the GDB transport above. For `make -B build THREAD_TESTS=1` use `build/thread-tests/houston.elf` in both GDB and QEMU. Verify offsets with disassembly. At `hbreak *context_switch+14` the outgoing pointer has been stored but ESP has not changed stacks. Compare `x/5wx $esp` and `x/6wx $edx` on the first hit. Inspect only five incoming words on a resume. Use `hbreak *context_switch+20` and `si` to observe RET.

- Y → N. Boot saved S = 0x001556EC. A received S = 0xC0002018, EIP = 0x0010153D and fallback = 0x00101085. Trampoline ESP = 0xC000202C.
- Y → Y. A saved and reloaded S = 0xC0001F2C. Just before RET, ESP = 0xC0001F3C. After RET, EIP = 0x001016C7 and ESP = 0xC0001F40. IF=DF=0. Compare high addresses as unsigned 32-bit values.
- Normal ELF, IRQ0 without switching. P = 0x0014DACC, F = 0x0014DA98. ESP at pic_handler, timer_handler and EOI outb was 0x0014DA7C, 0x0014DA5C and 0x0014DA2C respectively. At `pic_handler+144` after EOI argument cleanup, ESP = 0x0014DA60 and EBX = F. IRET restored P and IF=1.

Observed depth at outb was 160 bytes. After cleanup it was 108 bytes. For illustration, a direct aligned call from that position could add 16 bytes for argument and padding, 4 for CALL, 28 for the current switch helper prologue, 16 for its outgoing arguments and padding and 20 for the switch prefix. Total 192 bytes below P in this model. Do not add the completed EOI call again. This excludes worker usage, extra scheduling frames and compiler changes. Measure actual high-water usage on 8192-byte stacks after implementation. The four transitions involving I remain untested at runtime.

## 14.2.4.3. Critical sections on one CPU

The protection policy is approved. Step 14.2.4.4 implements counters and deferred requests. Time slices belong to 14.2.4.5.

### Two kinds of exclusion

- **I.** For data shared with IRQ handlers, save flags and mask local IRQs before the first dependent read. Restore the caller's IF after the final write or rollback on every exit. Keep each snapshot local and unwind in reverse order. CLI cannot exclude faults, NMI or explicit calls. Never yield, sleep or wait for a tick inside the section.
- **P.** For longer operations shared only by threads, propose `void preempt_disable(void)` and `void preempt_enable(void)`. IRQs can still run. An IRQ must never touch the protected data or wait for its owner. Masking every operation instead could delay keyboard input and lose timer events. A counter alone cannot protect an IRQ queue.

Keep a single CPU-local `uint32_t preempt_count` for nested P sections. Only thread code changes it. Use a short I section around each check and update, restoring the incoming IF. Reject increment at UINT32_MAX and decrement at zero before changing anything. Treat imbalance and explicit yield while protected as fatal programming errors. No thread may switch with a positive count, so it never travels with a suspended thread. No SMP guarantee.

For checked I sections, track nesting separately from P and from IRQ dispatch. IF alone does not identify the owner or nesting. Use the raw [CPU helpers](../../src/arch/i386/cpu/cpu.asm) internally for atomic bookkeeping and the switch itself. They must never schedule on their own. Audit raw CLI callers before enabling preemption. Do not put a reschedule hook into the generic restore assembly. Keep boot, fatal paths and the Shell wait sequence explicit.

### Request lifetime and safe points

1. On quantum expiry IRQ0 sets a CPU-local `bool need_reschedule`. Repeated requests coalesce. While IF=0 the timer cannot execute, so a masked interval does not generate software requests by itself. A pending hardware IRQ can arrive on unmasking.
2. Check at outer IRQ exit after the required EOI and dispatch cleanup, or at the last P or checked I release before restoring an enabled IF. On IRQ exit use the interrupted frame's IF. On thread exit from protection use the saved caller IF. Live IF must remain zero through the check and switch. With saved IF=0 defer to the next eligible outer release or IRQ exit. Do not insert a check between an empty queue test and STI/HLT.
3. Require initialized and enabled scheduling, a running current thread, zero IRQ depth, no active I or P section, DF=0 and a pending request. On a failed guard keep the request. Never switch inside a device callback, exception or NMI. An inner IRQ cannot switch even after its own EOI.
4. Select with IF=0. Consume the request and reset the slice before transfer, even if no peer is ready. In that case continue the current thread. A successful voluntary handoff also satisfies a pending request. Never clear the flag after returning from a switch because another thread may have received a new request. A rejected ready target is fatal. An IRQ continuation returns via IRET. A thread-side continuation restores its own IF after resumption.

Example with IF initially set. Enter P twice, expire the slice, send EOI and return via IRET with the request pending. Releasing the inner P leaves depth one. Releasing the outer P masks IRQs, reaches zero, consumes the request and switches if possible. If an outer I remains active, its release owns the next check. No shared counter or lock stays held across the switch.

### Audit and proposed boundaries

- [Threads](../../src/kernel/thread.c) and [list](../../src/kernel/thread_list.c) — I. Keep the current IF=0 creation contract from ID check through allocation, frame setup, append and ID advance or rollback. Protect removal through link repair. For scheduling, finish all protection bookkeeping first, then keep raw IF=0 from selection through state and current-pointer updates to ESP transfer. No IRQ may observe the new pointer on the old stack.
- [Heap](../../src/kernel/memory/heap.c) — I under its existing contract, outside IRQ. Include validation, first fit and split, or pointer lookup and both merges. Protect statistics for the entire walk. Measure latency before considering P. Never silently relax the existing contract.
- [PMM](../../src/kernel/memory/pmm.c) — P for thread-only use. Cover bitmap search, reservation checks, bit changes and used-frame count as one transaction. Protect free and consistent snapshots too. Otherwise two callers may claim one frame. Boot initialization stays isolated.
- [VMM](../../src/kernel/memory/vmm.c) and [paging](../../src/arch/i386/memory/paging.c) — P with nested PMM protection. Cover lookup through PTE update and TLB flush. A new PDE becomes visible before its table is cleared via the recursive alias. Keep that range unused by IRQs and other threads through initialization or rollback. Protect empty-table checks through release or PDE restoration. Translation alone does not pin the returned frame.
- [PIT](../../src/arch/i386/timer/pit.c) and [PIC](../../src/arch/i386/interrupts/pic.c) — I. IRQ0 owns tick increments. Guard multi-field slice accounting, request consumption, handler replacement and complete mask read-modify-write sequences. Preserve spurious IRQ handling and EOI ownership. No tick waits with interrupts masked.
- [Keyboard](../../src/drivers/input/keyboard.c) and [Shell](../../src/kernel/shell/shell.c) — I for the IRQ1 queue. The producer writes data before publishing head. The consumer already saves IF through the check, copy and tail update. Keep one owner of the line editor. Shell already snapshots PMM and heap under saved IF and prints after restoring it. HLT can stall ready workers. Keep Shell separate from the first preemption tests until its wait path is redesigned.
- [VGA](../../src/drivers/video/vga.c) and [printk](../../src/kernel/console/printk.c) — PIC currently prints unhandled IRQ diagnostics. P alone cannot prevent interleaving. Initially use I across shared output including cursor index/data pairs, scroll and cursor state. Limit output length. Consider P for whole messages only after removing returning IRQ writers. Fatal exceptions must never wait on an interrupted owner.

### Evidence and limits

In the normal 64 MiB QEMU ELF, GDB stopped at `cpu_interrupts_save`, both restore paths and `cpu_enable_and_halt`. The Shell keyboard read saved 0x6, restored with live flags 0x12 and reached STI/HLT with IF=0. In a separate controlled VM at `pit_init` with both PIC masks set, GDB directed execution through two saves and two reverse restores, stopping before each RET. For starting flags 0x47 and 0x247 the IF sequences were 0 → 0 → 0 → 0 → 0 and 1 → 0 → 0 → 0 → 1. Setting live flags to 0x92 before each restore produced final values 0x92 and 0x292. Only IF came from the saved argument.

A separate Python model checked 128 Boolean combinations of pending request, positive depth, outer exit, completed IRQ cleanup, scheduler readiness, permission to resume with interrupts enabled and ready peer. It also exercised 1452 traces at depths 1–5 with 0–2 expiry requests per level, both release IF values and both peer cases. It rejected underflow and overflow and accepted both adjacent legal transitions. This checks the proposed rules only. Future kernel tests must inject ticks around publication, protected updates and final release, verify no lost request or double EOI and measure IRQ latency.
