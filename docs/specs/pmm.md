**English** · [Русский](../ru/specs/pmm.md)

> **Historical technical specification.** This is an English translation of the original assignment. See the [Houston architecture](../architecture.md) for the current implementation.
>
> The [current implementation](../../src/kernel/memory/pmm.c) uses two 128 KiB bitmaps, one for allocations and one for reservations. The [public API](../../include/kernel/memory/pmm.h) reports frame counts. The three byte-count functions in section 7 remain proposals.

# Houston OS — Physical Memory Manager (PMM) specification

- **Stage** — Physical memory management
- **Architecture** — x86 / i386, 32-bit protected mode
- **Languages** — Freestanding C and NASM
- **Bootloader** — GRUB 2, Multiboot 1
- **Kernel format** — ELF32
- **Test environment** — QEMU

---

## 1. Stage goal

Implement a physical memory manager (PMM), a kernel subsystem that manages physical memory in blocks of 4096 bytes (4 KiB).

The PMM must meet the following requirements.

- Read the physical memory map from the Multiboot 1 information structure (MBI).
- Consider only `MULTIBOOT_MEMORY_AVAILABLE` regions (`type == 1`) eligible for allocation.
- Treat all unknown and reserved regions as occupied.
- Protect the memory used by the kernel, bootloader, MBI, modules and other active components.
- Allocate and free physical frames.
- Provide statistics.
- Detect invalid requests and prevent bitmap corruption.

**Expected result.** The kernel safely allocates and frees physical pages. Virtual memory and the heap are outside this stage.

## 2. Preserving the existing implementation

Before making changes, the agent must study the current project layout and code.

Keep the following components intact unless changes are necessary.

- Multiboot entry point;
- Passing `magic` and the MBI address.
- Stack.
- GDT and IDT.
- Existing screen output.
- The linker script and build system as a whole.

Integrate with the existing architecture. Reuse existing symbols and interfaces wherever available.

The agent must obtain separate user confirmation before starting the next stage.

## 3. Constraints and assumptions

- Page size is `4096` bytes.
- The initial version manages addresses `0x00000000`–`0xFFFFFFFF` (4 GiB).
- PAE and addresses beyond 4 GiB are outside the current scope.
- Use `uint64_t` for all range address and memory map entry length calculations, even though the bitmap covers only the first 4 GiB.
- Do not use `malloc`, `calloc`, `free` or any other libc function.
- Leave paging disabled and defer the VMM and kernel heap.
- The PMM returns **physical addresses**. A physical address may be inaccessible through a C pointer. Verify that a suitable mapping exists before dereferencing it.
- The code must build in freestanding mode for i386.

## 4. Bitmap allocator design

Use one bitmap bit per 4 KiB physical frame.

Bit values

- `1` means occupied or reserved.
- `0` means free.

For a 4 GiB address space, use these constants.

```c
#define PAGE_SIZE       4096u
#define MAX_PHYS_ADDR   0x100000000ULL
#define MAX_FRAMES      (MAX_PHYS_ADDR / PAGE_SIZE)  /* 1 048 576 */
#define BITMAP_SIZE     (MAX_FRAMES / 8)             /* 131 072 bytes */
```

The bitmap occupies 128 KiB. Place it in static kernel storage or another area set aside in advance. The PMM cannot allocate its own bitmap before initialization.

Mark all frames as occupied initially. Release only pages that fit entirely within available memory map regions and remain outside all subsequent reservations.

## 5. Multiboot 1 Memory Map

### 5.1. MBI validation

Before reading the map, verify the following conditions.

- `magic == MULTIBOOT_BOOTLOADER_MAGIC` (`0x2BADB002`);
- The `MULTIBOOT_INFO_MEM_MAP` bit (`1u << 6`) is set in `mbi->flags`.
- `mmap_addr != 0`;
- `mmap_length` is nonzero.
- The memory map buffer fits within the address space and is accessible to the kernel.

If the memory map is missing or invalid, PMM initialization must fail with an explicit error. Never silently treat all memory as free.

### 5.2. Entry format

The Multiboot 1 memory map uses variable-length entries.

```c
typedef struct __attribute__((packed)) {
    uint32_t size;   /* number of bytes following this field */
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} multiboot_mmap_entry_t;
```

The minimum `size` is 20 bytes. A standard entry occupies 24 bytes including the `size` field.

The next entry starts at the following address.

```c
next = current + sizeof(entry->size) + entry->size;
```

Entries may extend beyond 24 bytes. Before reading each entry, verify that the remaining buffer contains the `size` field, that `size >= 20` and that the computed end lies at or before `mmap_addr + mmap_length`.

### 5.3. Region types

| `type` | Meaning | PMM action |
|---:|---|---|
| 1 | Available RAM | Candidate for release |
| 2 | Reserved | Keep occupied |
| 3 | ACPI reclaimable | Keep occupied for now |
| 4 | ACPI NVS | Keep occupied |
| 5 | Bad RAM | Keep occupied |
| Other | Unknown type | Keep occupied |

Treat types 3–5 as unavailable at this stage.

### 5.4. Computing page boundaries

For an available range `[base, end)`, release only pages entirely inside the range.

```text
aligned_start = align_up(base, PAGE_SIZE)
aligned_end   = align_down(end, PAGE_SIZE)
```

Use 64-bit arithmetic. Check for overflow before computing `end = base + len`. Clip the range at `MAX_PHYS_ADDR`. Skip ranges that are empty after alignment.

When entries overlap or conflict, reservations take precedence. One approach is to collect available candidates first and then reserve all unusable ranges again. Never leave a frame free if it overlaps a reserved region.

## 6. Reserving occupied memory

Initialize the PMM in this order for safety.

1. Fill the bitmap with ones to mark everything occupied.
2. Mark available pages from the memory map as free.
3. Reserve all known occupied regions.
4. Only then allow calls to `pmm_alloc_frame()`.

Reserve all of the following.

- The first 1 MiB of physical memory.
- The entire physical kernel range, including `.text`, `.rodata`, `.data`, `.bss` and the stack.
- The bitmap itself.
- Multiboot Information Structure;
- The memory map buffer.
- The command line, bootloader name and any other MBI data still in use.
- Each Multiboot module from `mod_start` to `mod_end`.
- Any other physical regions already in use by the kernel.

Export separate kernel boundary symbols such as `kernel_start` and `kernel_end` from the linker script. Check whether these represent physical addresses under the current link layout. A future higher-half configuration may use different virtual and physical addresses.

Round the start down and the end up when reserving a range to protect every overlapping page. Use safe 64-bit arithmetic.

In addition to the MBI structure itself, reserve the buffers referenced by its fields if the kernel will use them after PMM startup. For modules, check `mod_start <= mod_end`.

## 7. Public API

Create `kernel/include/memory/pmm.h` or use the corresponding existing location.

Recommended interface

```c
#ifndef HOUSTON_PMM_H
#define HOUSTON_PMM_H

#include <stdint.h>
#include <stdbool.h>

#define PMM_PAGE_SIZE 4096u
#define PMM_INVALID_FRAME 0xFFFFFFFFu

bool pmm_init(uint32_t multiboot_magic, uint32_t mbi_phys_addr);

uint32_t pmm_alloc_frame(void);
bool pmm_free_frame(uint32_t physical_address);

bool pmm_reserve_region(uint64_t start, uint64_t length);

uint32_t pmm_get_total_frames(void);
uint32_t pmm_get_used_frames(void);
uint32_t pmm_get_free_frames(void);

uint64_t pmm_get_total_bytes(void);
uint64_t pmm_get_used_bytes(void);
uint64_t pmm_get_free_bytes(void);

#endif
```

The agent may adapt signatures to project conventions but must document changes and preserve unambiguous semantics.

`pmm_init()` reports success or failure. If the project uses another error mechanism, apply it consistently.

### 7.1. `pmm_alloc_frame()`

- Find a free bit.
- Mark it occupied atomically within the current single-CPU implementation.
- Update the counters.
- Return the physical address `frame_index * PAGE_SIZE`.

If no free frames remain, return `PMM_INVALID_FRAME`.

Until multithreading and IRQ control are available, explicitly document that the API is unsafe for SMP or concurrent threads. If interrupt handlers may call these functions, protect the critical section or prohibit those calls until synchronization is available.

### 7.2. `pmm_free_frame()`

Check all of these conditions.

- The address is aligned to 4096 bytes.
- The address lies in the managed range.
- The frame is currently occupied.
- The frame is outside reserved regions.

Reject attempts to free reserved pages or free a frame twice. Return `false` on an invalid request and print a diagnostic message when possible.

Prefer a separate reservation bitmap or an equally reliable state representation to distinguish allocated frames from reserved frames. A single occupied/free bit cannot establish whether a frame can safely be released.

### 7.3. `pmm_reserve_region()`

Reserve every frame overlapping `[start, start + length)`. Handle unaligned addresses, zero length and overflow. Repeated reservations of occupied regions must preserve counter accuracy.

### 7.4. Statistics

The counters must satisfy this invariant.

```text
total_frames = used_frames + free_frames
```

Define and document the meaning of `total_frames`. Prefer the number of frames in the managed range (up to 4 GiB), with `free_frames` counting frames actually available to the PMM. If using different semantics, apply them consistently in the functions and their output.

## 8. Recommended file layout

```text
kernel/
├── include/
│   └── memory/
│       ├── pmm.h
│       └── multiboot_memory.h
└── memory/
    ├── pmm.c
    └── multiboot_memory.c
```

If the project already has a Multiboot parser, extend it and reuse its structures and parsing code.

## 9. Integration with kernel initialization

Initialize the PMM after the kernel validates the Multiboot magic value and gains access to the MBI, but before starting components that require dynamically allocated physical pages.

Example initialization sequence

```c
void kernel_main(uint32_t magic, uint32_t mbi_addr)
{
    /* Keep the existing early initialization unchanged. */

    if (!pmm_init(magic, mbi_addr)) {
        /* Use the existing kernel_panic or error path. */
        kernel_panic("PMM initialization failed");
    }

    /* PMM diagnostics and tests. */
}
```

This example illustrates the sequence. Preserve the project's actual `kernel_main()` signature.

Before enabling paging, dereference a physical address as a pointer only if the current configuration provides identity access to that region. Verify this for the MBI, memory map and pages to be allocated later.

## 10. Diagnostics

Print the following information on successful initialization.

```text
[PMM] Initializing Physical Memory Manager
[PMM] Page size:       4096 bytes
[PMM] Managed frames:  <calculated>
[PMM] Used frames:     <calculated>
[PMM] Free frames:     <calculated>
[PMM] Bitmap size:     131072 bytes (maximum 4 GiB map)
[PMM] Initialization successful
```

Compute the values at runtime. On failure, identify the cause, such as an incorrect magic value, missing memory map, invalid entry, inaccessible buffer, overflow or reservation failure.

## 11. Testing in QEMU

Design tests that preserve kernel memory. Before writing any test data to allocated physical addresses, establish that those addresses are accessible and safe to use.

### Test A — Initialization

- The PMM obtains the memory map successfully.
- Counters stay within bounds.
- `total == used + free`.
- No reserved frame counts as free.

### Test B — Allocation

- Allocate two frames.
- Verify that neither result equals `PMM_INVALID_FRAME`.
- Check that both addresses are aligned.
- Check that the addresses differ.
- Verify that the free frame count decreased by 2.

### Test C — Release

- Free an allocated frame.
- Verify that the function returned `true`.
- Verify that the counter returned to its previous value.
- Freeing the same frame again must return `false`.

### Test D — Reservation

- Reserve a test range that avoids the code, stack, MBI and bitmap.
- Verify that the free frame count decreased by the number of previously free frames in the range.
- Verify that the allocator never hands out these frames.

### Test E — Memory exhaustion

- Allocate frames until none remain.
- Check for a return value of `PMM_INVALID_FRAME`.
- Free all frames allocated during the test.
- Verify that the statistics return to their original values.

Use a preallocated, fixed-size address array for this bulk test. Avoid dynamic memory and keep all accesses within array bounds.

### Test F — Invalid inputs

Verify that the following cases leave the state intact.
- An unaligned address passed for release.
- An address outside the 4 GiB range.
- A double free.
- An attempt to free a reserved page.
- A zero-length reservation.
- Overflow in `start + length`.
- An invalid memory map entry size.

## 12. Build and verification

The agent must complete these checks.

1. Build the kernel with the project's standard command.
2. Verify that the ELF remains an ELF32 image for i386.
3. Check Multiboot 1 compatibility with the project's standard check (`grub-file --is-x86-multiboot`).
4. Start QEMU with GRUB 2.
5. Check PMM diagnostics.
6. Run the tests.
7. Verify that the compiler emits no new warnings.

Keep the Multiboot header flags unchanged unless necessary. The current project configuration expects the previously agreed value `0x00000003`.

## 13. Outside this stage

Defer the following components.

- Paging;
- Virtual Memory Manager (VMM);
- Kernel Heap (`kmalloc`/`kfree`);
- buddy allocator;
- slab allocator;
- User address spaces.
- swap;
- SMP and complex synchronization.

These components will have separate stages.

## 14. Acceptance criteria

- [ ] The PMM uses the Multiboot 1 memory map from the MBI.
- [ ] The kernel checks the magic value, MBI flags and buffer bounds.
- [ ] The parser supports variable-length entries.
- [ ] All range calculations guard against overflow.
- [ ] Only pages entirely within available type 1 regions can become free.
- [ ] Reserved and unknown regions remain occupied.
- [ ] Reservations cover the kernel, bitmap, MBI, memory map, modules and the first 1 MiB.
- [ ] Allocation, release and reservation are implemented.
- [ ] The PMM rejects freeing a reserved frame or freeing a frame twice.
- [ ] Statistics are consistent.
- [ ] QEMU tests pass.
- [ ] The existing boot sequence, entry point, stack, GDT and IDT still work.
- [ ] API documentation and limitations are up to date.

## 15. Agent report

After implementation, provide the following information.

1. Files created.
2. Files modified.
3. How the bitmap algorithm works.
4. How the memory map is processed.
5. Reserved regions and how their boundaries are determined.
6. API description.
7. Build and run commands.
8. Actual QEMU output.
9. Results of each test.
10. Known limitations and unresolved issues.

**Stop after completing the task and wait for user confirmation before starting the next stage.**

---

## 16. References

- [Multiboot Specification — Multiboot 1 memory map](https://www.gnu.org/software/grub/manual/multiboot/multiboot.html)
- [OSDev Wiki — Physical Memory Manager](https://wiki.osdev.org/Physical_Memory_Manager)

