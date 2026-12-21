# Kernel heap design

**English** · [Русский](../ru/decisions/heap.md)

Design from step 11.1.1. Step 11.1.2 implements initialization points 1–3. Step 11.1.3 implements point 4, block sizing and validation. Step 11.1.4 implements first fit. Step 11.1.5 implements block splitting. Step 11.1.6 implements `kfree()`. Step 11.1.7 adds coalescing of adjacent free blocks. See the [current architecture](../architecture.md) and [roadmap](../roadmap.md).

## Virtual layout

| Range (end excluded) | Purpose |
|---|---|
| [0x00000000, 0x00400000) | Existing identity mapping |
| [0xC0000000, 0xC0010000) | Initial heap, 16 pages of 4096 bytes |
| [0xC0010000, 0xC0400000) | Unmapped space for possible growth |
| [0xFFC00000, 0x100000000) | Existing recursive mapping |

Choose PDE[768] for the heap alone. This high, aligned window leaves low addresses available and fits 4 MiB in one table. The last endpoint denotes the 32-bit address space limit and cannot fit in a pointer. The base is virtual. Even a machine with 32 MiB of RAM can supply scattered frames through the PMM if enough are free.

Start with a fixed 64 KiB to exercise cross-page blocks at modest cost. Exhaustion returns `NULL`. Future growth could map consecutive pages at the upper end and merge them with a free tail only after all mappings succeed. No automatic growth or page reclamation in this version.

## Initialization and ownership

1. Call `bool heap_init(void)` once after `paging_init()` and any successful VMM tests. The tests expect all dynamic PDEs to be empty on completion. Reject a nonzero PDE[768] without modifying it.
2. For each page, call `pmm_alloc_frame()`, check for `PMM_INVALID_FRAME` and pass the frame to `vmm_map_page()` with `PAGING_WRITABLE`. Paging owns the new table. The heap owns the data. Total cost is 17 frames. The CPU translates supervisor addresses through the PDE and PTE. VMM already flushes the TLB through NASM. No new assembly is needed.
3. On mapping failure, return the pending frame. On either allocation or mapping failure, walk installed pages backwards. Save each frame with `vmm_translate()`, call `vmm_unmap_page()`, then `pmm_free_frame()`. Release the newly created empty table with `paging_release_empty_table()`. Return false. Stop with a diagnostic if cleanup fails. Never free a still-mapped heap frame.
4. Publish the heap only after writing one free block spanning all pages. Use a single CPU with IF=0 and exclude interrupt handlers.

## Blocks and API

Use an 8-byte header with two `uint32_t` fields, total block size including the header and a free flag. Blocks tile the heap in address order. Adding the size finds the next header without a link. Verify the header size at compile time.

- `void *kmalloc(size_t size)` returns `NULL` for zero, an unavailable heap, requests over 65528 bytes or no fit. Check the bound before arithmetic. Round payload up to 8 bytes, add 8 and take the first sufficiently large free block (first fit). Return the address after the header. Split only if at least 16 bytes remain. Otherwise keep the spare bytes in the allocation.
- `void kfree(void *ptr)` ignores `NULL`. Scan from the start. Accept only the exact payload start of a live block. Diagnose and ignore invalid or repeated frees. A stale pointer after address reuse cannot be distinguished. Track the previous block during the walk. Merge with a free right neighbor first, then combine the result with a free left neighbor. This reduces external fragmentation but cannot combine holes separated by live blocks.

Both operations are linear. Validate sizes before advancing (multiple of 8, at least 16, within remaining bytes). As of step 11.1.8, two adjacent free blocks also indicate corruption. Report the reason and address, reject the operation and preserve the layout. There is no automatic repair. A complete walk must end exactly at the heap limit.

## Planned checks

Compare free frame counts before initialization, after success and after forced failure on the first and last pages. Verify all 16 translations and the absent next page. On a fresh heap, requests of 1, 8, 9 and 4096 bytes need 16, 16, 24 and 4104 bytes respectively. Check alignment and write across a page boundary. Test 65528, 65529 and `SIZE_MAX`. Free three adjacent blocks in different orders and verify recovery of one 65536-byte block. Check interior pointers and double free without changing the layout.
