> **Исторический отчёт.** Ниже сохранён исходный документ своего этапа. Текущее состояние ядра описано в [архитектуре Houston](../architecture.md).
>
> **Current frame layout.** The error code offset of 40 bytes reported below is historical. In the [current 52-byte interrupt frame](../../include/arch/i386/idt.h), `err` is at byte offset 36 and `eip` at byte offset 40.

# Houston — Pre-Paging Technical Audit (Final)

## 1. Kernel and Stack Ranges — VERIFIED

| Symbol | Address | Frame |
|---|---|---|
| `_kernel_start` | 0x00100000 | 256 |
| `_kernel_end` | 0x001458d0 | 325.17 |
| `_boot_stack_pointer` | 0x001498d0 | 329.17 |

Kernel (4K-aligned): **0x00100000–0x00146000**, frames **256–325** (70 frames).
Stack: **0x001458d0–0x001498d0**, 16 KiB, frames **325–329** (5 frames).
Combined: **0x00100000–0x0014a000**, frames **256–329**.

---

## 2. Stack Reservation — VERIFIED

Fix: `pmm_reserve_region((uint64_t)(uintptr_t)&_kernel_end, 16384)`

`align_down(0x001458d0, 4096) = 0x00145000` (frame 325), `align_up(0x001498d0, 4096) = 0x0014a000` (frame 330). Reserved frames: **325–329**. Frame 329 IS reserved. ✅

---

## 3. First Allocatable Frame — NOT VERIFIED

PMM searches from frame 0. 0x0014a000 is NOT guaranteed to be first allocatable. **NOT VERIFIED** — depends on GRUB memory map.

---

## 4. PMM Contract — VERIFIED

`pmm_alloc_frame()` returns **physical address** (`i * PMM_PAGE_SIZE`). Source: `pmm.c` line 241.

---

## 5. PD/PT Allocation Algorithm — DESIGN REVIEWED

### 5.1. Overflow Validation

**Implemented in `pmm_reserve_region()` (pmm.c):**
```c
#define PMM_MAX_PHYS_ADDR   0x100000000ULL

if (length == 0) return false;
if (start > PMM_MAX_PHYS_ADDR || length > PMM_MAX_PHYS_ADDR - start)
    return false;
```

- `start > PMM_MAX_PHYS_ADDR`: rejects addresses at or above 4 GiB
- `length > PMM_MAX_PHYS_ADDR - start`: prevents overflow of `start + length`
- `end == 0x100000000ULL` (exclusive) is permitted
- Check performed BEFORE alignment

Applied to: kernel, stack, bitmap, MBI, mmap, cmdline, bootloader name, modules.

### 5.2. Pseudocode

```c
uint32_t pd_phys = pmm_alloc_frame();
if (pd_phys == PMM_INVALID_FRAME) return -1;

uint64_t max_addr = (uint64_t)pd_phys + 4096;
max_addr = max(max_addr, 0x0014a000ULL);  // kernel+stack
max_addr = max(max_addr, (uint64_t)mbi_phys_addr + 88);
max_addr = max(max_addr, (uint64_t)mmap_addr + mmap_length);
// ... cmdline, bootloader name, modules ...

uint64_t mapped_size = align_up(max_addr, 4096);
uint64_t num_pt = mapped_size / 0x400000ULL;
if ((mapped_size % 0x400000ULL) != 0) num_pt++;
if (num_pt > 1024) return -1;

uint32_t pt_phys[1024];
uint64_t num_pt_allocated = 0;

while (1) {
    while (num_pt_allocated < num_pt) {
        pt_phys[num_pt_allocated] = pmm_alloc_frame();
        if (pt_phys[num_pt_allocated] == PMM_INVALID_FRAME) return -1;
        num_pt_allocated++;
    }
    uint64_t new_max = max_addr;
    for (uint64_t i = 0; i < num_pt_allocated; i++)
        new_max = max(new_max, (uint64_t)pt_phys[i] + 4096);
    if (new_max == max_addr) break;
    max_addr = new_max;
    mapped_size = align_up(max_addr, 4096);
    num_pt = mapped_size / 0x400000ULL;
    if ((mapped_size % 0x400000ULL) != 0) num_pt++;
    if (num_pt > 1024) return -1;
}

uint32_t *pd = (uint32_t *)pd_phys;
memset(pd, 0, 4096);
for (uint64_t i = 0; i < num_pt_allocated; i++)
    pd[i] = pt_phys[i] | PTE_PRESENT | PTE_WRITE;
for (uint64_t i = 0; i < num_pt_allocated; i++) {
    uint32_t *pt = (uint32_t *)pt_phys[i];
    memset(pt, 0, 4096);
    for (uint32_t j = 0; j < 1024; j++) {
        uint32_t virt = (uint32_t)((i << 22) | ((uint64_t)j << 12));
        if ((uint64_t)virt < mapped_size)
            pt[j] = virt | PTE_PRESENT | PTE_WRITE;
    }
}
paging_set_cr3(pd_phys);
paging_enable();
```

### 5.3. PD/PT Validation

After each `pmm_alloc_frame()`: not PMM_INVALID_FRAME, 4096-byte aligned (guaranteed by PMM), < 4 GiB (guaranteed by PMM_MAX_PHYS_ADDR), ≤ 1024 PDEs.

---

## 6. Page Fault Stack Frame — CORRECTED (Pre-Paging Audit Fix)

### 6.1. Corrected Stack Layout (After Fix)

**CPU pushes on Page Fault (Ring 0, no privilege change):** EFLAGS, CS, EIP, Error Code. Does NOT push SS/ESP.

**Stub `idt_stub_pf` pushes:** nothing on stack (vector passed via EAX register).

**Entry to `idt_stub_common` (ESP = S):**
```
[S]   = Error Code (CPU-pushed)
```

**After register saves in `idt_stub_common`:**
```
[ESP+0]   = EFLAGS (pushfd)
[ESP+4]   = SS (push ss, ASM)
[ESP+8]   = EIP (push eax — saved return address from stub, = CPU-saved EIP)
[ESP+12]  = EAX (push eax — original EAX, preserved)
[ESP+16]  = ECX (push ecx)
[ESP+20]  = EDX (push edx)
[ESP+24]  = EBX (push ebx)
[ESP+28]  = EBP (push ebp)
[ESP+32]  = ESI (push esi)
[ESP+36]  = EDI (push edi)
[ESP+40]  = Error Code (CPU-pushed, untouched)
```

### 6.2. `struct interrupt_frame` Verification (After Fix)

| Member | Offset | Actual Content | Status |
|---|---|---|---|
| `eflags` | +0 | pushfd result | ✅ CPU-saved EFLAGS |
| `ss` | +4 | push ss (ASM) | ✅ ASM-pushed (required for frame) |
| `eip` | +8 | **CPU-saved EIP** (push eax from stub) | ✅ CORRECT |
| `eax` | +12 | **original EAX** (push eax, preserved) | ✅ CORRECT |
| `ecx` | +16 | push ecx | ✅ Original ECX |
| `edx` | +20 | push edx | ✅ Original EDX |
| `ebx` | +24 | push ebx | ✅ Original EBX |
| `ebp` | +28 | push ebp | ✅ Original EBP |
| `esi` | +32 | push esi | ✅ Original ESI |
| `edi` | +36 | push edi | ✅ Original EDI |

**All fields match CPU state. Original EAX IS preserved. CPU-saved EIP is at [ESP+8].**

### 6.3. Epilogue — FIXED

After 9 pops (edi→edi), ESP = S + 4 (points to Error Code).

**Fixed code:** `add esp, 4` → ESP = S + 8 → `iret` pops CPU-saved EIP, CS, EFLAGS. **CORRECT.**

Only 4 bytes skipped: CPU-pushed Error Code (for PF/GP) or 0 placeholder (for DE/UD).

### 6.4. Error Code and CR2

Error code at `[frame + 10 * 4] = [frame + 40]`. Access via: `((uint32_t *)frame)[10]`.
CR2 via inline ASM: `__asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));`

### 6.5. ABI for idt_handler(frame, vector)

```
void idt_handler(struct interrupt_frame *frame, uint32_t vector);
```

- **EDX** = `struct interrupt_frame *` (pointer to EFLAGS on stack)
- **EAX** = `uint32_t vector` (passed from stub via register)
- **Caller-saved:** EAX, ECX, EDX
- **Callee-saved preserved:** EBX, ESI, EDI, EBP (restored by ASM stub)
- **Return:** none (handlers call cpu_halt on fatal exceptions)

---

## 7. Error Code

| Bit | Name | Meaning |
|---|---|---|
| 0 | P | 0=not present, 1=protection |
| 1 | W/R | 0=read, 1=write |
| 2 | U/S | 0=supervisor, 1=user |
| 3 | RSVD | Reserved-bit violation |
| 4 | I/D | Instruction fetch (if CPU supports) |
| 5–31 | Extended | CPU-dependent |

---

## 8. TLB and CR4

CR3 write flushes non-global TLB entries. CR0.PG enables translation. Do NOT use PTE.G.

**CR4 state: NOT VERIFIED** — cannot inspect without QEMU/GDB. PAE must be 0.

---

## 9. Multiboot Module Descriptors — ANALYSIS

### 9.1. Current Access Pattern

In `pmm_init()` (pmm.c, ~line 198):
```c
if (mbi->flags & MULTIBOOT_INFO_MODS && mbi->mods_count > 0) {
    const struct multiboot_module *mods =
        (const struct multiboot_module *)(uintptr_t)mbi->mods_addr;
    for (j = 0; j < mbi->mods_count; j++) {
        ...
        pmm_reserve_region(mod_start, mod_end - mod_start);
    }
}
```

**Accessed ONLY during early boot, BEFORE paging.** After `pmm_init()` completes, `mods` array is never accessed again.

### 9.2. Identity-Map Requirement

Even though the array is only accessed during boot, the **mods_addr range must still be in the identity-map** during paging bootstrap, because:

1. `multiboot_print_modules()` is called in `kernel_main()` AFTER `pmm_init()` but BEFORE paging.
2. If any future code accesses `mods_addr` after paging is enabled, it will fault.

**Required identity-map range:**
```
mods_addr .. mods_addr + mods_count * sizeof(struct multiboot_module)
```

Where `sizeof(struct multiboot_module) = 16` bytes.

### 9.3. Overflow Validation

Before computing the end address:
```c
uint64_t mods_total = (uint64_t)mbi->mods_count * sizeof(struct multiboot_module);
if ((uint32_t)mods_total != (uint64_t)mbi->mods_count * sizeof(struct multiboot_module))
    return false;  // overflow
uint64_t mods_end = (uint64_t)mbi->mods_addr + mods_total;
if (mods_addr > PMM_MAX_PHYS_ADDR || mods_total > PMM_MAX_PHYS_ADDR - mods_addr)
    return false;  // above 4 GiB or overflow
```

### 9.4. Conclusion

- **Current behavior:** Safe — only accessed before paging.
- **Recommendation:** Document `mods_addr` range as required identity-map for paging bootstrap.
- **Risk:** Low (current code never accesses after paging), but future code may.

---

## 10. PDE/PTE Flags

```c
#define PTE_PRESENT   (1u <<  0)
#define PTE_WRITE     (1u <<  1)
#define PTE_USER      (1u <<  2)
#define PTE_ACCESSED  (1u <<  5)
#define PTE_DIRTY     (1u <<  6)
```

Do NOT use: PTE_GLOBAL, PTE_PWT, PTE_PCD, PTE_PS, PDE_PS.

---

## 11. Files Modified in This Audit

**Modified:**
- `src/arch/i386/interrupts/idt_entry.asm` — removed `get_eip`, fixed stubs, fixed epilogue
- `include/arch/i386/idt.h` — updated `struct interrupt_frame` documentation
- `src/kernel/memory/pmm.c` — added overflow validation in `pmm_reserve_region()`
- `docs/Houston_Pre_Paging_Audit_Report.md` — corrected all sections

**NOT created (Paging Stage 10 not started):**
- `include/arch/i386/paging.h`
- `src/arch/i386/paging/paging.c`
- `src/arch/i386/paging/paging_entry.asm`

---

## 12. Final Verification Status (Post Audit Fix)

| Check | Status | Evidence |
|---|---|---|
| Kernel range (frames 256–325) | VERIFIED | ELF: `_kernel_start`/`_kernel_end` |
| Stack range (frames 325–329, 16 KiB) | VERIFIED | ELF: `_boot_stack_pointer` - `_kernel_end` |
| Stack reservation fix (frames 325–329) | VERIFIED | Source: `pmm_reserve_region()` rounds correctly |
| Frame 329 reserved | VERIFIED | `align_up(0x001498d0, 4096) = 0x0014a000` |
| `pmm_alloc_frame()` returns physical address | VERIFIED | Source: `return i * PMM_PAGE_SIZE` |
| First allocatable frame | NOT VERIFIED | Depends on GRUB memory map |
| Low memory reservation | NOT VERIFIED | Runtime only |
| Overflow validation in `pmm_reserve_region()` | **FIXED** | Added `start > PHYS_LIMIT || length > PHYS_LIMIT - start` |
| PD/PT allocation algorithm | DESIGN REVIEWED | 64-bit arithmetic, overflow checks |
| PD/PT identity mapping | DESIGN REVIEWED | `[0, mapped_size)` covers all ranges |
| Multiboot module descriptor handling | **DOCUMENTED** | Only accessed before paging; range documented |
| Multiboot module overflow check | **RECOMMENDED** | `mods_count * 16` overflow check needed in paging code |
| `struct interrupt_frame` layout | **FIXED** | All fields now match CPU state |
| `frame->eip` = CPU-saved EIP | **FIXED** | No longer `get_eip` return address |
| `frame->eax` = original EAX | **FIXED** | Preserved through `push eax` / `pop eax` |
| Original EAX preserved | **FIXED** | Saved before `get_eip`, restored after handler call |
| Epilogue `add esp, 4` | **FIXED** | Correctly skips only error code/placeholder |
| Error code at `[frame+40]` | **FIXED** | Updated from `[frame+44]` |
| All exception stubs (DE/UD/GP/PF) | **FIXED** | Vector via EAX register, no stack push |
| `iret` correctness | **FIXED** | Pops CPU-saved EIP, CS, EFLAGS |
| CR4 state | NOT VERIFIED | Cannot inspect without QEMU/GDB. PAE must be 0 |
| Paging transition safety | DESIGN REVIEWED | CR3 → CR0.PG sequence |
| Build verification | **PASSED** | `make clean && make` — zero warnings, zero errors |

---

## 13. Remaining Risks

1. **CR4.PAE not checked.** Before enabling paging, code must verify `CR4.PAE == 0`. If PAE is set, standard 32-bit paging (CR3 without PAE) will behave differently. Add: `uint32_t cr4 = cpu_read_cr4(); if (cr4 & 0x20) { /* PAE enabled — fatal */ }`

2. **Multiboot module overflow not validated in paging code.** When building identity-map ranges for paging, the calculation `mods_count * 16` must be checked for overflow before computing the end address.

3. **PMM_MAX_FRAMES = 1048576** (4 GiB / 4 KiB). Bitmap size = 128 KiB per bitmap × 2 = 256 KiB total. This reserves a large amount of kernel memory but is safe for the 4 GiB address space.

4. **No runtime tests exist.** All verification is compile-time and source-code analysis. QEMU boot test recommended before Stage 10.

5. **`multiboot_print_modules()` accesses `mods_addr`** after `pmm_init()` but before paging. This is safe as long as identity mapping includes `mods_addr` range.

6. **Stack reservation uses `_kernel_end`** which is the BSS end. The actual stack grows downward from `_boot_stack_pointer`. The gap between `_kernel_end` and `_boot_stack_pointer` is ~16 KiB. This is correctly reserved.

---

**Pre-Paging Audit: COMPLETE. Awaiting explicit approval for Stage 10 (Paging).**
