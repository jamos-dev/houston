**English** · [Русский](../ru/specs/paging.md)

# Houston — Paging specification (Stage 10)

**Historical specification.** The original design is preserved below. See the [architecture](../architecture.md) for the current kernel.

## Reading the original design

- **Sections 2–3.** For 4 KiB pages the frame address occupies bits 31–12 (mask `0xFFFFF000`). Bits 10 and 11 are outside the address. Global pages depend on PGE, not PAT. Houston leaves global pages disabled. See the [paging definitions](../../include/arch/i386/paging.h).
- **Sections 4–7.** Treat `max_addr` as an exclusive end when rounding up. Use 64-bit arithmetic for the 4 GiB boundary. For a mapping starting at zero, covering the full VGA range in section 12 requires `mapped_size >= 0xBA000`. The exclusive upper bound is `0xB8000 + 8192 = 0xBA000`. [Startup](../../src/arch/i386/memory/paging.c) identity maps the first 4 MiB using one table and reserves PDE[1023] for recursive access.
- **Sections 7 and 10.** PAE being clear is a constraint of this design. [NASM](../../src/arch/i386/memory/paging_cpu.asm) implements one cdecl call, `paging_enable(uint32_t directory_phys)`. It reads the argument at `[esp + 4]`, loads CR3 and sets CR0.PG, changing EAX and arithmetic flags.
- **Section 11.** Do not use the example's `ec_ptr[6]`. It reads beyond the [52-byte frame](../../include/arch/i386/idt.h). The error code is at offset 36 and EIP at 40. The [handler](../../src/arch/i386/interrupts/idt.c) uses `frame->err` and `paging_read_cr2()`.

## Original document

```text
/* Houston — Paging Specification (Stage 10)

This document specifies the paging implementation for Stage 10.
It is a DESIGN document ONLY — no code is implemented here.

Architecture: i386, 32-bit paging, non-PAE, 4 KiB pages.
Address space: 32-bit (0x00000000 – 0xFFFFFFFF).
Maximum physical address: 4 GiB (0x100000000).
*/

#ifndef HOUSTON_PAGING_SPECIFICATION_H
#define HOUSTON_PAGING_SPECIFICATION_H

/*
 * ===================================================================
 * 1. OVERVIEW
 * ===================================================================
 *
 * Paging translates 32-bit virtual addresses to 32-bit physical
 * addresses using a two-level page table:
 *
 *   Virtual Address (32 bits)
 *   ┌──────────┬──────────┬──────────────┐
 *   │ PDE idx  │ PT idx   │ Offset       │
 *   │ bits 31-22│bits 21-12│bits 11-0    │
 *   │ 10 bits  │ 10 bits  │ 12 bits      │
 *   └──────────┴──────────┴──────────────┘
 *
 *   PDE (Page Directory Entry) — 4 bytes, 1024 entries
 *   PTE (Page Table Entry)     — 4 bytes, 1024 entries per PT
 *
 * Each PT maps 4 MiB (1024 × 4 KiB). A single PD can map 4 GiB.
 *
 * ===================================================================
 * 2. PDE/PTE FORMAT (non-PAE, 32-bit)
 * ===================================================================
 *
 * PDE (4 KiB page, bit 7 = 0):
 *   Bit 0   (P):      Present
 *   Bit 1   (R/W):    Read/Write
 *   Bit 2   (U/S):    User/Supervisor
 *   Bit 3   (PWT):    Write-Through
 *   Bit 4   (PCD):    Cache Disable
 *   Bit 5   (A):      Accessed (set by CPU)
 *   Bit 6   (D):      Dirty (ignored for PDE)
 *   Bit 7   (PS):     Page Size = 0 (4 KiB page)
 *   Bit 8   (G):      Global (ignored without PAT)
 *   Bit 9   (IDL):    Ignored
 *   Bits 10-31:       Physical page frame number (bits 31-12)
 *
 * PTE (4 KiB page):
 *   Same layout as PDE, but bit 6 (D) is valid.
 *
 * ===================================================================
 * 3. REQUIRED FLAGS
 * ===================================================================
 *
 * #define PTE_PRESENT  (1u <<  0)  // Page is present in memory
 * #define PTE_WRITE     (1u <<  1)  // Writable (0 = read-only)
 * #define PTE_USER      (1u <<  2)  // User accessible (Ring 3)
 * #define PTE_ACCESSED  (1u <<  5)  // Set by CPU on access
 * #define PTE_DIRTY     (1u <<  6)  // Set by CPU on write
 *
 * DO NOT USE:
 *   PTE_GLOBAL   — requires PAT support, not needed yet
 *   PTE_PWT      — write-through caching, not needed yet
 *   PTE_PCD      — cache disable, not needed yet
 *   PTE_PS       — must be 0 for PTE (only valid in PDE for 4 MiB pages)
 *
 * ===================================================================
 * 4. PHYSICAL ALLOCATION OF PD AND PT
 * ===================================================================
 *
 * 4.1 Page Directory (PD)
 *
 *   Allocate ONE frame from PMM:
 *     uint32_t pd_phys = pmm_alloc_frame();
 *
 *   Validation after allocation:
 *     - pd_phys != PMM_INVALID_FRAME (0xFFFFFFFF)
 *     - pd_phys % 4096 == 0 (4 KiB aligned, guaranteed by PMM)
 *     - pd_phys < 0x100000000 (below 4 GiB, guaranteed by PMM_MAX_PHYS_ADDR)
 *
 *   The PD itself must be identity-mapped so it is accessible after
 *   paging is enabled.
 *
 * 4.2 Page Tables (PT)
 *
 *   Each PT maps 4 MiB of virtual address space (1024 × 4 KiB pages).
 *   The number of PTs needed depends on the highest address that must
 *   be mapped.
 *
 *   Algorithm (iterative):
 *
 *     Step 1: Determine max_addr — the highest address that must be
 *             identity-mapped (see Section 5).
 *
 *     Step 2: Calculate initial num_pt:
 *             mapped_size = align_up(max_addr, 4096)
 *             num_pt = (mapped_size + 0x3FFFFF) / 0x400000
 *             (round up: mapped_size / 4MiB, with ceiling)
 *
 *     Step 3: Allocate num_pt PTs from PMM.
 *             For each PT:
 *               pt_phys = pmm_alloc_frame()
 *               if pt_phys == PMM_INVALID_FRAME → ERROR
 *
 *     Step 4: Validate all PT addresses (aligned, < 4 GiB).
 *
 *     Step 5: If PT allocation fails partway:
 *             - Free all previously allocated PTs
 *             - Free the PD
 *             - Return error
 *
 *     Step 6: If newly allocated PTs extend max_addr (because PT
 *             frames are above the current max_addr):
 *             - Recalculate num_pt with the new max_addr
 *             - If num_pt increased, allocate more PTs
 *             - Repeat until no new PTs are needed
 *
 *     Step 7: If num_pt > 1024 → ERROR (cannot exceed PD size)
 *
 * ===================================================================
 * 5. IDENTITY-MAP RANGES
 * ===================================================================
 *
 * All ranges below must be identity-mapped (virtual == physical).
 *
 * 5.1 Kernel Code and Data
 *   [kernel_start, kernel_end)
 *   Aligned: align_down(kernel_start, 4096) to align_up(kernel_end, 4096)
 *
 * 5.2 Boot Stack
 *   [stack_start, stack_end)
 *   Aligned: align_down(stack_start, 4096) to align_up(stack_end, 4096)
 *
 * 5.3 Multiboot Information Structure (MBI)
 *   [mbi_phys_addr, mbi_phys_addr + 88)
 *   If copied to kernel memory before paging AND never accessed
 *   again, the original MBI buffer need NOT be identity-mapped.
 *   DOCUMENT THIS DECISION CLEARLY.
 *
 * 5.4 Multiboot Memory Map
 *   [mmap_addr, mmap_addr + mmap_length)
 *   If copied to kernel memory before paging AND never accessed
 *   again, the original mmap buffer need NOT be identity-mapped.
 *   DOCUMENT THIS DECISION CLEARLY.
 *
 * 5.5 Command Line
 *   [cmdline_phys, cmdline_phys + cmdline_len)
 *   Only if MULTIBOOT_INFO_CMDLINE is set and cmdline != 0.
 *   If copied to kernel memory before paging AND never accessed
 *   again, the original need NOT be identity-mapped.
 *
 * 5.6 Boot Loader Name
 *   [boot_loader_name_phys, boot_loader_name_phys + name_len)
 *   Only if MULTIBOOT_INFO_BOOT_LOADER is set and name != 0.
 *   If copied to kernel memory before paging AND never accessed
 *   again, the original need NOT be identity-mapped.
 *
 * 5.7 Boot Modules
 *   For each module i:
 *   [mods[i].mod_start, mods[i].mod_end)
 *   If modules are loaded into kernel-controlled memory before paging
 *   AND original mods_addr array is never accessed again after copy,
 *   the original mods_addr buffer need NOT be identity-mapped.
 *   HOWEVER, each module's [mod_start, mod_end) MUST be mapped.
 *
 * 5.8 PMM Structures
 *   [pmm_usage_bitmap, pmm_usage_bitmap + PMM_BITMAP_SIZE)
 *   [pmm_reservation_bitmap, pmm_reservation_bitmap + PMM_BITMAP_SIZE)
 *
 * 5.9 Page Directory and Page Tables
 *   [pd_phys, pd_phys + 4096)
 *   [pt_phys[i], pt_phys[i] + 4096) for each allocated PT
 *
 * 5.10 GDT and IDT
 *   [gdt_ptr.base, gdt_ptr.base + gdt_ptr.limit + 1)
 *   [idt_ptr.base, idt_ptr.base + idt_ptr.limit + 1)
 *
 * 5.11 IDT Entry Stubs and PIC Stubs
 *   [stub_start, stub_end) where stubs reside in .text section
 *   (covered by kernel range if .text is within kernel image)
 *
 * 5.12 VGA Text Buffer
 *   [0xB8000, 0xB8000 + 8192) — 80×25 text mode buffer
 *   (covered by identity map if kernel range extends here, but
 *   typically kernel is at 1 MiB, so VGA must be explicitly mapped)
 *
 * ===================================================================
 * 6. OVERFLOW VALIDATION FOR ALL RANGES
 * ===================================================================
 *
 * Before computing any range end address:
 *
 *   #define PHYS_LIMIT 0x100000000ULL
 *
 *   if (start > PHYS_LIMIT) return ERROR;
 *   if (length > PHYS_LIMIT - start) return ERROR;
 *   uint64_t end = start + length;
 *
 * This applies to:
 *   - Kernel range: kernel_end - kernel_start
 *   - Stack range: stack_end - stack_start
 *   - MBI: sizeof(struct multiboot_info) = 88
 *   - Mmap: mmap_length from MBI
 *   - Cmdline: strlen(cmdline)
 *   - Boot loader name: strlen(name)
 *   - Each module: mod_end - mod_start
 *   - PMM bitmaps: PMM_BITMAP_SIZE
 *   - mods_addr array: mods_count * sizeof(struct multiboot_module)
 *     (check: mods_count * 16 does not overflow)
 *
 * ===================================================================
 * 7. TRANSITION SEQUENCE
 * ===================================================================
 *
 * 7.1 Pre-conditions
 *   - PMM initialized and at least (1 + num_pt) frames available
 *   - All required ranges identified and validated
 *   - max_addr computed
 *
 * 7.2 Steps
 *
 *   Step 1: Check CR4.PAE
 *     uint32_t cr4 = cpu_read_cr4();
 *     if (cr4 & 0x20) { /* PAE is enabled — not supported */ }
 *     PAE must be 0 for standard 32-bit paging.
 *
 *   Step 2: Allocate PD
 *     pd_phys = pmm_alloc_frame();
 *     if (pd_phys == PMM_INVALID_FRAME) → ERROR
 *
 *   Step 3: Allocate PTs (iterative algorithm, Section 4.2)
 *     For each PT, validate address and free on failure.
 *
 *   Step 4: Initialize PD
 *     uint32_t *pd = (uint32_t *)(uintptr_t)pd_phys;
 *     memset(pd, 0, 4096);
 *     for (i = 0; i < num_pt; i++)
 *       pd[i] = pt_phys[i] | PTE_PRESENT | PTE_WRITE;
 *
 *   Step 5: Initialize each PT
 *     for (i = 0; i < num_pt; i++) {
 *       uint32_t *pt = (uint32_t *)(uintptr_t)pt_phys[i];
 *       memset(pt, 0, 4096);
 *       for (j = 0; j < 1024; j++) {
 *         uint32_t virt = (uint32_t)((i << 22) | ((uint64_t)j << 12));
 *         if (virt < mapped_size)
 *           pt[j] = virt | PTE_PRESENT | PTE_WRITE;
 *       }
 *     }
 *
 *   Step 6: Load CR3
 *     paging_set_cr3(pd_phys);
 *     (ASM: mov cr3, eax)
 *
 *   Step 7: Enable paging
 *     paging_enable();
 *     (ASM: mov eax, cr0 / or eax, 0x80000000 / mov cr0, eax)
 *
 *   CR0.PG (bit 31) = 1 enables paging.
 *   This bit can ONLY be set when PAE (CR4 bit 5) = 0.
 *
 *   Step 8: Verify paging is active
 *     uint32_t cr0 = cpu_read_cr0();
 *     if (!(cr0 & 0x80000000)) { /* paging not enabled — fatal */ }
 *
 * ===================================================================
 * 8. ERROR HANDLING
 * ===================================================================
 *
 * 8.1 If pmm_alloc_frame() fails for PD:
 *     - No frames allocated yet
 *     - Return error to caller
 *     - Kernel halts (no paging, no safe operation)
 *
 * 8.2 If pmm_alloc_frame() fails for a PT (partway through):
 *     - Free all previously allocated PTs
 *     - Free the PD
 *     - Return error to caller
 *     - Kernel halts
 *
 * 8.3 If iterative allocation requires more PTs (because PT frames
 *     extend max_addr):
 *     - Continue allocating until stable
 *     - If num_pt > 1024 → ERROR, free everything, halt
 *     - If pmm_alloc_frame() fails during extension → free everything, halt
 *
 * 8.4 If CR4.PAE is set:
 *     - Cannot enable standard 32-bit paging
 *     - Kernel halts (PAE support is out of scope for Stage 10)
 *
 * 8.5 If identity-map cannot be fully constructed:
 *     - Kernel halts (no partial paging — would crash on first access
 *       to unmapped memory)
 *
 * ===================================================================
 * 9. TLB MANAGEMENT
 * ===================================================================
 *
 * - Writing CR3 automatically flushes non-global TLB entries.
 * - PTE.G (global bit) must NOT be used (out of scope).
 * - No explicit TLB flush (invlpg) needed during bootstrap.
 *
 * ===================================================================
 * 10. ASM INTERFACES
 * ===================================================================
 *
 * 10.1 paging_set_cr3(uint32_t pd_physical)
 *     Input:  EAX = physical address of page directory (4 KiB aligned)
 *     Effect: mov cr3, eax
 *     Clobbers: none
 *
 * 10.2 paging_enable(void)
 *     Input:  none
 *     Effect: mov eax, cr0 / or eax, 0x80000000 / mov cr0, eax
 *     Clobbers: none
 *     Note: Must be called AFTER paging_set_cr3().
 *
 * 10.3 cpu_read_cr4(void) (if not already present)
 *     Input:  none
 *     Output: EAX = CR4 value
 *     Effect: mov eax, cr4
 *
 * ===================================================================
 * 11. PAGE FAULT HANDLER (already exists, needs enhancement)
 * ===================================================================
 *
 * The existing page_fault_handler in idt.c handles Page Fault
 * (vector 14) but currently only prints diagnostic info and halts.
 *
 * After paging is enabled, the handler should:
 *   - Read CR2 to get the faulting virtual address
 *   - Decode the error code (Section 6.4 of audit report)
 *   - Print: faulting address, error code bits, faulting EIP
 *   - Halt on fatal faults (e.g., kernel page fault)
 *
 * Example:
 *   void page_fault_handler(struct interrupt_frame *frame) {
 *       uint32_t cr2;
 *       __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));
 *       uint32_t *ec_ptr = (uint32_t *)&frame[1];
 *       uint32_t error_code = ec_ptr[6]; // [frame + 40]
 *       printk("PAGE FAULT at 0x%08x, error code: 0x%08x\n", cr2, error_code);
 *       printk("  EIP: 0x%08x  EFLAGS: 0x%08x\n", frame->eip, frame->eflags);
 *       cpu_halt();
 *   }
 *
 * ===================================================================
 * 12. VGA TEXT MODE BUFFER
 * ===================================================================
 *
 * VGA text mode buffer: physical address 0xB8000, size 8192 bytes.
 * This is BELOW the kernel (which starts at 0x100000 = 1 MiB).
 *
 * Must be explicitly identity-mapped. It falls in the first 4 MiB
 * range, so it will be covered by PT[0] if mapped_size > 0.
 *
 * ===================================================================
 * END OF SPECIFICATION
 * ===================================================================
 */

#endif /* HOUSTON_PAGING_SPECIFICATION_H */
```
