# Houston architecture

**English** · [Русский](ru/architecture.md)

This document covers the kernel through step 17.3.5. Historical specifications and reports describe their respective stages. See the [roadmap](roadmap.md) for development status.

## 1. Purpose

Houston is an educational OS kernel developed in small, verifiable steps. The project prioritizes readable code so you can trace a C function down to a specific hardware operation. Start with [entry.asm](../src/arch/i386/boot/entry.asm) and [kernel_main](../src/kernel/core/main.c).

## 2. Architectural constraints

Houston targets i386 in 32-bit protected mode at Ring 0 with one CPU and one active address space. With flat segmentation, a segment offset equals the linear address. The linear address space spans 4 GiB. The GRUB memory map determines how much RAM is available.

The kernel boots via GRUB 2, Multiboot 1 and ELF32 and runs without libc. C implements algorithms and data structures, including i386 hardware tables. Separate NASM modules handle register operations, table loading, port I/O, interrupt entry and HLT. The kernel uses two-level paging without PAE and 4096-byte pages.

## 3. Repository layout

```text
houston/
├── .gitignore
├── AGENTS.md
├── LICENSE
├── Makefile
├── README.md
├── README.ru.md
├── boot/
│   └── grub.cfg
├── docs/
│   ├── architecture.md
│   ├── history/
│   │   ├── pre_paging_audit.md
│   │   └── source_reorganization.md
│   ├── notes.md
│   ├── roadmap.md
│   ├── ru/
│   │   ├── architecture.md
│   │   ├── notes.md
│   │   ├── roadmap.md
│   │   └── specs/
│   │       ├── multiboot1.md
│   │       ├── paging.md
│   │       └── pmm.md
│   └── specs/
│       ├── multiboot1.md
│       ├── paging.md
│       └── pmm.md
├── include/
│   ├── arch/
│   │   └── i386/
│   │       ├── context.h
│   │       ├── cpu.h
│   │       ├── gdt.h
│   │       ├── idt.h
│   │       ├── interrupt_debug.h
│   │       ├── io.h
│   │       ├── paging.h
│   │       ├── pic.h
│   │       ├── pit.h
│   │       ├── reboot.h
│   │       ├── tss.h
│   │       └── user_mode.h
│   ├── drivers/
│   │   ├── input/
│   │   │   └── keyboard.h
│   │   └── video/
│   │       └── vga.h
│   ├── kernel/
│   │   ├── thread.h
│   │   ├── boot/
│   │   │   └── multiboot.h
│   │   ├── console/
│   │   │   └── printk.h
│   │   ├── memory/
│   │   │   ├── heap.h
│   │   │   ├── multiboot_memory.h
│   │   │   ├── pmm.h
│   │   │   ├── user_stack.h
│   │   │   └── vmm.h
│   │   ├── shell/
│   │   │   └── shell.h
│   │   └── tests/
│   │       ├── heap_test.h
│   │       ├── ring3_test.h
│   │       ├── user_stack_test.h
│   │       └── vmm_test.h
│   └── lib/
│       └── string.h
├── linker/
│   └── i386.ld
├── scripts/
│   └── qemu_screenshot.py
└── src/
    ├── arch/
    │   └── i386/
    │       ├── boot/
    │       │   └── entry.asm
    │       ├── cpu/
    │       │   ├── context.asm
    │       │   ├── cpu.asm
    │       │   ├── gdt.c
    │       │   ├── gdt_load.asm
    │       │   ├── io.asm
    │       │   ├── reboot.c
    │       │   ├── tss_load.asm
    │       │   ├── user_code_test.asm
    │       │   └── user_mode.asm
    │       ├── interrupts/
    │       │   ├── idt.c
    │       │   ├── idt_entry.asm
    │       │   ├── interrupt_debug.c
    │       │   ├── irq_stubs.asm
    │       │   └── pic.c
    │       ├── memory/
    │       │   ├── paging.c
    │       │   └── paging_cpu.asm
    │       └── timer/
    │           └── pit.c
    ├── drivers/
    │   ├── input/
    │   │   └── keyboard.c
    │   └── video/
    │       └── vga.c
    ├── kernel/
    │   ├── boot/
    │   │   └── multiboot.c
    │   ├── console/
    │   │   └── printk.c
    │   ├── core/
    │   │   └── main.c
    │   ├── memory/
    │   │   ├── heap.c
    │   │   ├── multiboot_memory.c
    │   │   ├── pmm.c
    │   │   ├── user_stack.c
    │   │   └── vmm.c
    │   ├── shell/
    │   │   └── shell.c
    │   └── tests/
    │       ├── heap_test.c
    │       ├── ring3_test.c
    │       ├── user_stack_test.c
    │       └── vmm_test.c
    └── lib/
        └── string.c
```

| Directory | Purpose |
|---|---|
| `boot/` | GRUB configuration for the bootable ISO |
| `docs/` | Architecture, roadmap, notes, specifications in `specs/` and historical documents in `history/` |
| `include/` | Kernel module interfaces |
| `linker/` | Linker script for ELF section placement and memory boundary symbols |
| `scripts/` | Developer tools |
| `src/` | Kernel source in C and NASM |
| `build/` | Generated objects, ELF files and ISO images. Excluded from Git |

Within `src/arch/i386/`, `boot/` contains startup code, `cpu/` handles the GDT, CPU halt and port I/O, and `interrupts/` covers the IDT, exceptions, diagnostics and PIC. The `memory/` directory implements hardware paging and `timer/` contains the PIT driver.

The `src/kernel/` directory contains the startup sequence (`core/`), Multiboot data handling (`boot/`), `printk()` message formatting (`console/`), PMM, VMM and the heap (`memory/`), the command line buffer (`shell/`) and integration tests (`tests/`). Text output uses the VGA driver in `src/drivers/video/`. The kernel implements its own string and memory operations in `src/lib/`.

All project headers share one search root, `-Iinclude`. For example, `src/arch/i386/memory/paging.c` includes `"arch/i386/paging.h"`. Architecture interfaces share the flat `include/arch/i386/` directory. Kernel and driver headers are grouped by subsystem. Compiler headers such as `<stdint.h>` are included separately.

## 4. Boot and initialization order

1. [GRUB](../boot/grub.cfg) loads `/boot/houston.elf` from the ISO. The [linker script](../linker/i386.ld) sets `ENTRY(entry)`, places the Multiboot header before the code and defines the image boundaries. GRUB transfers control in protected mode with paging disabled.
2. In `entry.asm`, the entry code sets ESP to `_boot_stack_pointer`. The linker places the stack top 16 KiB above the aligned end of the image. The assembly code reserves 8 bytes for alignment and pushes EBX (physical address of the Multiboot Information structure, MBI), then EAX (bootloader magic), and calls `kernel_main(magic, mbi)`.
3. `vga_clear()` clears the screen and `printk()` prints a greeting. Next come `gdt_init()` and `idt_init()`.
4. The kernel calls `pic_init()`, `idt_register_pic()` and `pit_init()` in that order. Maskable hardware interrupts remain disabled.
5. `multiboot_init()` validates the boot data. The kernel then calls `multiboot_print_info()`, `multiboot_print_mmap()` and `multiboot_print_modules()`. These functions access physical addresses before paging starts.
6. `pmm_init()` parses the memory map and reserves occupied ranges. `paging_init()` obtains frames for the directory and first table from the PMM, sets up both initial mappings, enables paging and verifies recursive access.
7. Only the `VMM_TESTS=1` build calls `vmm_run_tests()`. A failed test halts the kernel before heap setup.
8. All builds call `heap_init()`, `user_stack_init()` and `thread_init()` in order and halt on failure. Only `HEAP_TESTS=1` runs `heap_run_tests()` after successful heap setup. Only the standard kernel calls `ramfs_init()` before `keyboard_init()` and, on success, calls `shell_init()`, unmasks IRQ0, enables interrupts, calls `ata_init()`, checks the BPB and layout on success and starts `shell_run()`. Test builds end in `cpu_halt()`. If Multiboot, PMM or paging initialization fails, the kernel prints diagnostics and halts early.

### Shell line buffer (13.1.1)

In the standard build [shell_init()](../src/kernel/shell/shell.c) sets `line_length = 0` and `line_buffer[0] = '\0'`. The static array holds 128 bytes including the terminating zero. A line of up to 127 bytes must satisfy `line_length < SHELL_LINE_SIZE` and `line_buffer[line_length] == '\0'`. The length and first zero define an empty string, so the remaining bytes need no clearing. The IRQ1 queue stays separate. Memory test builds omit the shell module.

At step 13.1.1 in QEMU with 64 MiB, GDB set the length to 127 and the first byte to X (88) at entry to `shell_init()`. At `cpu_halt()`, both `p *(unsigned *)&line_length` and `x/ub &line_buffer` returned zero. Pressing and releasing A, B, C produced six IRQ1 deliveries and bytes 97, 98, 99 in the keyboard queue. The line stayed empty.

### Shell loop (13.1.2)

On a single CPU, `shell_run()` executes CLI before calling `keyboard_try_read()`. The driver preserves the incoming `IF=0`. On a successful read the shell enables IRQs, stores the byte in `last_char` and increments `char_count`. These temporary variables expose input to GDB. The shell then calls `shell_process_char(ch)`.

When the queue is empty, [cpu_enable_and_halt()](../src/arch/i386/cpu/cpu.asm) executes adjacent `STI`, `HLT`, `RET` instructions. With `IF=0` on entry, the CPU defers maskable IRQ delivery through the instruction following STI. A pending IRQ1 therefore wakes the CPU. Enabling IRQs before the empty check and then sleeping without rechecking could let the handler enqueue a byte between the check and HLT. The shell checks the queue again after every wakeup.

QEMU with 64 MiB reported `HLT=1` while idle. After A, B, C, Enter and Backspace, checks at entry to `cpu_enable_and_halt()` confirmed `head=tail=5`, `char_count=5` and `last_char=8`. In GDB use `p *(unsigned *)&char_count` and `x/ub &last_char`. On a separate test ISO a wrapper waited for OBF on port 0x64 after the empty check with `IF=0`. One X press without a release produced byte 120 via a single IRQ1.

### Line editing (13.1.3)

The `shell_init()` function clears `line_ready`. While the flag is clear, `shell_process_char()` appends ASCII bytes from 0x20 through 0x7E inclusive if the length is below 127. Backspace (`'\b'`) removes the last character of a nonempty line. After appending or deleting, the function writes `'\0'` at the new `line_length` index. Backspace and Enter still work when the buffer is full. Other control characters are ignored.

Enter (`'\n'`) sets `line_ready` even at zero length. The newline stays out of the buffer. In QEMU with 64 MiB, step 13.1.3 covered an empty line, editing `help` and the length limit. Attempting to append the 128th character preserved the line and its terminator. Backspace made room for a space.

<a id="shell-line-overflow"></a>

#### Preventing execution of truncated commands

In [shell.c](../src/kernel/shell/shell.c) a line of exactly 127 characters is valid. Before overflow, Backspace frees space for another character. Attempting to append a printable character to the full buffer sets `line_overflow`. Losing the end of a path could otherwise make `rm` delete a different file. Backspace edits the visible prefix but cannot recover discarded input, so the flag stays set.

On Enter the shell skips parsing and execution of an overlong line, prints `Error: Command line too long` and returns to the prompt. This check covers the line editor only. It cannot detect input lost in the keyboard queue.

QMP checks in QEMU at 64 MiB covered VGA output and kernel memory. A `ticks` command padded to 127 characters ran, including after deleting and retyping the last space. Lines of 128 and 160 characters were rejected. Backspace after overflow left 126 characters and the line was still rejected. The next command ran and 17 words still produced `Too many arguments`.

### Repeated input (13.1.4)

The function `shell_clear_line()` sets `line_length = 0`, `line_buffer[0] = '\0'`, `line_ready = false` and `line_overflow = false`. Both `shell_init()` at startup and `shell_run()` after execution or rejection call it. Bytes beyond the first zero may retain old values. The keyboard queue and diagnostic counters are preserved.

In GDB, `break shell_clear_line if *(unsigned char *)&line_ready` skips the initial reset. After parsing, `x/s` shows only the bytes up to the first zero. Before clearing, inspect `x/s &line_buffer`, `p *(unsigned *)&line_length` and `x/ub &line_ready`. Repeat after `finish`. Expect an empty string, length 0 and flag 0.

One QEMU boot with 64 MiB and QMP covered 10 lines including `help`, three consecutive empty lines, Backspace after clearing and a 127-character line immediately followed by `z`. From 294 Set 1 bytes the shell received 147 characters including Enter and Backspace. Final checks showed `head == tail`, `error_count = 0` and `dropped_count = 0`.

### Command line parsing (13.1.5)

After Enter, if the line did not overflow, `shell_run()` calls `static int shell_parse_line(char *line, char **argv)`. It skips spaces, stores each word's starting address in `argv` and replaces the first space after each word with `'\0'`. ASCII 0x20 is the only separator. Quotes and backslashes are ordinary characters. No heap allocation is needed.

The local `argv` array contains 17 pointers. Up to 16 words include the command name in `argv[0]`. Success returns the word count with `argv[argc] == NULL`. Empty and space-only lines return 0. On finding a 17th word the function returns -1 and sets `argv[0] = NULL`. Ignore all other entries on error. Word pointers are valid only until the line is cleared.

In GDB set `break *shell_parse_line`. At i386 cdecl entry save the array address with `set $args = *(char ***)($esp + 8)`. After `finish` inspect `p/d (int)$eax`. For `echo hello world` expect 3. The commands `x/s $args[0]`, `x/s $args[1]`, `x/s $args[2]` show the three words and `p $args[3]` shows a null pointer.

In QEMU with 64 MiB, GDB and QMP verified 11 cases including a 127-character line, 16 and 17 words, and successful parsing of `mem` after overflow. A temporary isolated host test with AddressSanitizer and UndefinedBehaviorSanitizer checked 65 663 lines. It covered all space and letter patterns for lengths 0 through 15 and another 128 patterns of length 127.

### VGA screen boundaries (13.1.6.1)

In 80 × 25 text mode, video memory starts at `0xB8000`. Each cell occupies 2 bytes. Valid cursor positions range from 0 to 1999. In the [VGA driver](../src/drivers/video/vga.c), `vga_putchar()` checks the position after processing each character. Writing the final cell or starting a new line on the bottom row advances past the screen. Then `vga_scroll()` shifts 24 rows up, clears the bottom row and sets `vga_cursor_pos` to 1920. Finally `vga_update_cursor()` writes the position to VGA registers through ports `0x3D4` and `0x3D5`.

In QEMU with 64 MiB, GDB compared `p *(unsigned *)&vga_cursor_pos` and `p (unsigned)vga_get_cursor()`. Before the fix a bottom-right write yielded 2000 and 1999. Both now read 1920. The character moves to cell 1919, where Backspace erases it. Tests covered ordinary wrapping, carriage return, Backspace at the screen origin and 30 consecutive newlines. The 320 bytes immediately beyond the visible area remained unchanged during those newlines and the following Backspace. The driver does not track the start of shell input.

In VGA text mode the hardware cursor uses the foreground color of the current cell. With attribute `0x00` the cursor blended into the black background. Since step 13.3.1, `vga_clear()` and `vga_scroll()` fill empty cells with `0x0720`, a space `0x20` with attribute `0x07` (light gray on black). Cursor position and color are independent.

### Prompt and input echo (13.1.6.2)

At startup `shell_run()` leaves a blank row after the boot messages. The `shell_print_prompt()` function prints `Houston> ` with a trailing space. The prompt stays outside `line_buffer`. After reading the queue, the shell enables IRQs and calls `shell_process_char()`. The editor sends a printable character to `vga_putchar()` only after appending it to the buffer. Backspace erases a screen character only when the line is nonempty. Enter advances the cursor to the next row, then the shell parses the line, handles the command, clears the buffer and repeats the prompt.

In QEMU with 64 MiB, GDB and QMP checks covered video memory at `0xB8000`, the line buffer and both cursor positions. After 26 consecutive empty lines the bottom row had 71 cells left after the prompt. Character 71 triggered scrolling and Backspace moved the cursor from 1920 to 1919. After 127 characters an extra character left the screen unchanged. The prompt survived 128 Backspace presses.

### Command dispatch and help (13.2.1)

The `shell_run()` loop passes the parser result to `shell_execute(int argc, char **argv)` before clearing the line. For `argc < 0` the dispatcher prints `Too many arguments`. For `argc == 0` it returns immediately. Neither path reads the command name.

The comparison `strncmp(argv[0], "help", sizeof("help"))` checks 5 bytes including the terminator. This prevents `helper` and `HELP` from matching `help`. The handler `shell_cmd_help(int argc)` lists available commands for `argc == 1` and prints `Usage: help` otherwise. For unknown commands the dispatcher passes the name to `printk()` through `%s`, so percent signs in the name appear literally.

In QEMU with 64 MiB, GDB and QMP verified 23 input lines. Video memory checks covered empty lines, spaces, exact matching, `%s%x`, the boundary between 16 and 17 words and 10 consecutive `help` calls after an error. Error and drop counters stayed at zero. For debugging set `break *shell_execute`. At i386 cdecl entry `p *(int *)($esp + 4)` shows the word count or error code.

### Clearing the screen (13.2.2)

An exact match for `clear` calls `shell_cmd_clear(int argc)`. If `argc != 1`, the handler prints `Usage: clear` and returns. Otherwise [vga_clear()](../src/drivers/video/vga.c) fills 2000 VGA cells with spaces and returns both software and hardware cursors to position 0. The keyboard queue is preserved. The main loop then clears the input line and prints `Houston> ` once. Both cursors move to position 9.

In QEMU with 64 MiB, GDB and QMP verified all 4000 bytes of video memory starting at `0xB8000` three times before the prompt appeared. Tests also covered the `help` listing, rejection of `clear abc`, unknown commands `CLEAR`, `clear123`, `clea` and editing after clearing.

### The ticks command (13.2.3)

In the standard build `pic_unmask_irq(0)` unmasks PIT channel 0 with IF clear. Once Boot enables interrupts before ATA initialization, each delivered IRQ0 (vector 0x20) calls `timer_handler()`. The timer wakes the CPU from `HLT` even without input. The shell rechecks the queue and waits again if no character is available.

The handler `shell_cmd_ticks(int argc)` checks for `argc == 1` and then reads a snapshot via `uint32_t pit_get_ticks(void)` and prints it with `Ticks: %u`. Extra arguments produce `Usage: ticks`. The counter tracks handled interrupts. Individual pulses may be missed during prolonged masking. The counter wraps from 0xFFFFFFFF to 0 at 100 Hz after about 497 days.

In QEMU with 64 MiB the GDB command `monitor info pic` showed masks 0xFC/0xFF. With `-rtc clock=vm`, 10 seconds on the virtual clock at one-second resolution yielded 1000 ticks without spurious characters. Two calls to `ticks` showed 1026 and 1136. Before the increment in `timer_handler()`, GDB used `set {unsigned int}&tick_count = 0xfffffffe` to verify the transition through 0xFFFFFFFF to 0 and 1. The run handled 80 IRQ1 deliveries without errors or drops. Both memory test builds had IF=0, masks 0xFF/0xFF and a zero counter.

### The mem command (13.2.4.2)

The handler `shell_cmd_mem(int argc)` accepts only the command name. Extra arguments produce `Usage: mem`. Between `cpu_interrupts_save()` and `cpu_interrupts_restore()` it reads three PMM counters and calls `heap_get_stats()`. It restores IF before printing the report. If heap statistics are unavailable, the PMM section still appears and the heap section shows `Statistics unavailable`.

The `Bitmap capacity` field covers 1048576 frames of 4096 bytes each across the entire 32-bit address space. The sum of `Used/unavailable` and `Free frames` equals this capacity. Free memory in KiB is calculated as `free_frames * (PMM_PAGE_SIZE / 1024u)` to avoid overflow from an intermediate byte count. Free heap space lies inside physical frames already allocated by the PMM.

| QEMU, MiB | Used or unavailable frames | Free frames | Free KiB |
|---|---:|---:|---:|
| 32 | 1040769 | 7807 | 31228 |
| 64 | 1032577 | 15999 | 63996 |
| 128 | 1016193 | 32383 | 129532 |

These results apply to the tested image. GDB checks compared VGA output with the union of the PMM bitmaps and the heap block headers. Repeated calls preserved both bitmaps and all 65536 heap bytes. At 64 MiB, `kmalloc(9)` yielded 16 used bytes, 65504 free bytes and 16 header bytes. After `kfree()` the free payload returned to 65528 bytes. Clearing `heap_ready` in the test VM verified failure handling and restoring the flag verified recovery.

### The reboot command (13.2.5.3)

An exact match for `reboot` dispatches to `shell_cmd_reboot(argc)`. Extra arguments make the handler print `Usage: reboot` and return. With `argc == 1` it prints `Rebooting...` and calls `cpu_reboot()`. If the controller stays busy, the function returns with IF restored. The shell prints `Reboot failed: controller busy` and a fresh prompt.

In QEMU with 64 MiB, VGA memory checks covered `help`, `reboot x` and `rebootx`. A separate build simulated a busy controller by replacing `inb()` only in `reboot.o`. The `ticks` command worked both after the error and after rebooting the standard kernel.

### The halt command (13.2.6)

With extra arguments `shell_cmd_halt()` prints `Usage: halt` and returns. With `argc == 1` it prints `System halted.`, calls `cpu_interrupts_disable()` and then `cpu_halt()`. In Ring 0 CLI clears IF. HLT suspends execution while power stays on. Maskable IRQs cannot wake the CPU with IF=0. If an NMI handler returns, the following JMP takes the CPU back to HLT.

In QEMU with 64 MiB, inspect `monitor info registers` and `monitor info pic` from GDB after `halt`. Compare `p *(unsigned *)&tick_count` before a keypress and one second later. The test showed HLT=1, IF=0, EIP=cpu_halt+1 and 146 on both reads. The master PIC showed IRR=0x03 with IMR=0xFC. IRQ0 and IRQ1 were pending and the screen stayed unchanged.

## 5. Physical memory and the PMM

The [physical memory manager](../src/kernel/memory/pmm.c) manages 4096-byte frames. The [parser](../src/kernel/memory/multiboot_memory.c) reads variable-length Multiboot memory map entries, validates their boundaries, clips ranges at 4 GiB and separates usable RAM from reserved regions. It uses 64-bit values to compute exclusive upper bounds.

Two static bitmaps cover 1,048,576 possible frames. Each occupies 128 KiB.

- `pmm_usage_bitmap` marks frames allocated through the PMM.
- `pmm_reservation_bitmap` marks unavailable and reserved frames. Both bits must be clear for a frame to be eligible for allocation.

All frames start reserved. The PMM clears reservations only for whole pages inside usable ranges. It then reserves every page that overlaps an unavailable range, even partially. Reservations take precedence where map entries overlap. Gaps remain reserved.

The PMM also reserves the first MiB, the kernel image from `_kernel_start` to `_kernel_end`, the stack from `_kernel_end` to `_boot_stack_pointer`, both bitmaps, the MBI and the memory map buffer. When the relevant fields are present, it covers the command line, bootloader name, module descriptor array and modules themselves. The linker defines the image and stack boundaries.

[PMM interface](../include/kernel/memory/pmm.h)

```c
bool pmm_init(uint32_t multiboot_magic, uint32_t mbi_phys_addr);
uint32_t pmm_alloc_frame(void);
bool pmm_free_frame(uint32_t physical_address);
bool pmm_reserve_region(uint64_t start, uint64_t length);
uint32_t pmm_get_total_frames(void);
uint32_t pmm_get_used_frames(void);
uint32_t pmm_get_free_frames(void);
```

Allocation returns the physical address of the first free frame or `PMM_INVALID_FRAME` on exhaustion. The PMM rejects attempts to free an unaligned address, an unallocated frame or a reserved frame. It does not track virtual mappings.

`total` is the bitmap capacity. `used` counts the union of allocated and reserved frames, including addresses with no RAM, without counting overlaps twice. `free = total - used`. Compare the counters before and after an operation to measure its cost.

## 6. Virtual memory

| Inclusive range | Purpose |
|---|---|
| `0x00000000–0x003FFFFF` | Identity mapping of the first 4 MiB, including page zero |
| `0x00400000–0xFFBFFFFF` | Dynamic mappings, initially absent |
| `0xFFC00000–0xFFFFFFFF` | Recursive mapping of the active paging structures |

### How the CPU finds a page

The page directory contains 1024 page directory entries (PDEs). An ordinary present PDE points to the physical frame of a page table with 1024 page table entries (PTEs). Each table covers 4 MiB of linear addresses. Each 4-byte entry holds an aligned frame address and flags.

| Address bits | Role |
|---|---|
| 31–22 | PDE index |
| 21–12 | PTE index |
| 11–0 | Offset within the frame |

On a translation lookaside buffer (TLB) miss, the CPU starts the page walk at the physical directory base in CR3. It checks presence and access rights at both levels and adds the offset to the data frame base. The CPU may set the Accessed and Dirty bits. A missing page or protection violation raises a page fault.

### Initial mappings

The [paging code](../src/arch/i386/memory/paging.c) clears the directory and first table before enabling translation. PDE[0] points to the first table. Its 1024 entries map the first 4 MiB to identical physical addresses with supervisor-only, writable access. This keeps the code, stack and video memory accessible when paging starts. The mapping alone does not make all these frames available for allocation.

Before enabling paging, the kernel checks that the stack and initial paging structures fit within the first 4 MiB. The physical addresses of the directory and table depend on PMM allocation. PDE[1023] points back to the directory. The [NASM routine](../src/arch/i386/memory/paging_cpu.asm) loads CR3 and sets CR0.PG. In the standard configuration CR0.WP remains 0, so clearing WRITABLE in a PTE does not prevent Ring 0 code from writing to the page.

### Recursive access and the TLB

With directory index 1023, the CPU uses the directory itself as the second-level table. Table `i` has virtual address `0xFFC00000 + i * 4096` when its PDE is present. For `i = 1023`, this gives the directory address `0xFFFFF000`. For example, table 1 is accessible at `0xFFC01000` only while it exists.

After paging starts, the recursive region provides access to dynamic tables even if their frames lie above 4 MiB. Editing a PDE or PTE can leave a stale translation in use. `paging_flush_tlb()` reloads the current CR3 to invalidate cached translations in this configuration.

## 7. Interfaces and frame ownership

The [paging layer](../include/arch/i386/paging.h) manages hardware tables. The main declarations and inline function signatures appear below without function bodies.

```c
void paging_init(void);
static inline volatile page_directory_t *paging_get_directory(void);
static inline volatile page_table_t *paging_get_table(uint32_t directory_index);
volatile page_table_t *paging_create_table(uint32_t directory_index, bool user);
bool paging_release_empty_table(uint32_t directory_index);
extern void paging_enable(uint32_t directory_phys);
extern uint32_t paging_read_cr2(void);
extern void paging_flush_tlb(void);
```

For indices 1–1022, `paging_create_table()` requires a zero PDE. The paging layer allocates a frame, sets the PDE, flushes the TLB, clears the table through the recursive mapping and flushes the TLB again. The corresponding range must remain unused until the operation completes. With `user = true`, only indices 1–767 are valid. Paging sets U/S in the PDE after clearing the table and before the second TLB flush.

`paging_release_empty_table()` checks all 1024 PTEs. Any nonzero entry prevents release, even with PRESENT clear. For an empty table, the paging layer saves the frame address, clears the PDE, flushes the TLB and returns the frame to the PMM. If the PMM refuses, the paging layer restores the PDE and flushes again. After successful removal, the old table pointer is invalid.

[VMM interface](../include/kernel/memory/vmm.h)

```c
bool vmm_translate(uint32_t virt, uint32_t *phys);
bool vmm_map_page(uint32_t virt, uint32_t phys, uint32_t flags);
bool vmm_unmap_page(uint32_t virt);
```

The [VMM](../src/kernel/memory/vmm.c) uses the active i386 tables. `vmm_translate()` checks presence, includes the offset and leaves the output parameter unchanged on failure. It does not check write permission.

`vmm_map_page()` requires aligned virtual and physical addresses. Flags may be zero or any combination of `PAGING_USER` and `PAGING_WRITABLE`. User mappings are restricted to `[0x00400000, 0xC0000000)`. The upper bound `PAGING_USER_END` excludes the kernel heap. Identity and recursive mappings are protected against changes in both modes.

All present PTEs in a table must match the PDE's U/S bit. VMM rejects conflicts without changing permissions and fills only a zero PTE. The PDE permits writes while each PTE specifies its own R/W bit. `vmm_unmap_page()` clears a present PTE with matching U/S. Both operations flush the TLB on success. `vmm_translate()` does not check U/S. Callers must select safe physical frames and clear sensitive contents before Ring 3 access. VMM does not verify frame ownership.

**Who frees the memory?** The paging layer owns page table frames. The caller retains ownership of the data frame. One frame can have multiple virtual addresses. Removing a mapping leaves both the data frame and the table allocated. Releasing an empty table requires an explicit call. The caller returns a data frame to the PMM only after all use has stopped and all dynamic mappings of that frame have been removed. The VMM does not count references.

For example, allocating data for a new page takes one frame. If its table is absent, mapping the page takes another frame for the table. Both remain allocated after unmapping. Explicitly releasing the table and returning the data to the PMM recover one frame each.

### Initial heap region

Following the [heap design](decisions/heap.md), [heap_init()](../src/kernel/memory/heap.c) requires an empty PDE[768] and maps 16 writable supervisor pages in [0xC0000000, 0xC0010000). The PMM supplies 16 data frames and one table frame. A repeat call returns false without changing mappings.

If VMM fails, the kernel first returns the pending unmapped frame. On PMM or VMM failure, `rollback_pages()` walks installed pages backwards, translates each address, removes the mapping and returns the frame. It then releases the empty table if created. Cleanup failure halts the kernel. The message `[HEAP] Mapped 16 pages` confirms that the pages are ready. The message follows validation of the initial block. The payload is not zeroed.

### Block header and alignment

After mapping all pages, `heap_init()` writes a `heap_block_t` header at `0xC0000000`. Its two `uint32_t` fields hold the total size `size = 65536` and the free flag `is_free = 1` (0 means occupied). In GDB after initialization, `x/2uw 0xC0000000` should show 65536 and 1. The payload starts at `0xC0000008`.

`block_size()` returns 0 for a zero request or more than 65528 bytes. Checking before addition prevents overflow. The payload rounds up to a multiple of 8 before adding the 8-byte header. The minimum block occupies 16 bytes.

`heap_validate()` requires a mapped heap. Before reading a header it checks address alignment and room for a minimum block. It then checks the flag, size divisibility by 8 and size bounds against the remaining bytes. The walk must end exactly at `0xC0010000`. Validation failure during initialization rolls back all pages. Structural checks cannot detect corruption that preserves a valid layout.

### Allocation and block splitting

Call [`void *kmalloc(size_t size)`](../include/kernel/memory/heap.h) with IF=0 outside interrupt handlers. After validating the initial block, `heap_init()` sets `heap_ready`. Before that point, for zero bytes or for requests above 65528 bytes, the function returns `NULL` without touching headers.

First, `heap_validate()` checks the entire heap. Even an error detected in the last block makes `kmalloc()` return `NULL` with headers unchanged. First fit then scans in ascending address order. The first free block large enough for the result of `block_size()` gets `is_free = 0`. The expression `block + 1` skips one header and yields an 8-byte aligned payload address. The payload is uninitialized. If no block fits, the result is `NULL`.

Before marking the block occupied, `split_block()` subtracts the aligned request including its header from the block size. The search has already checked that the request fits. For a remainder of 0 or 8 bytes, the block retains its original size. With at least `block_size(1)` (16 bytes) left, the function writes a free header at `(uintptr_t)block + required` and shrinks the original block to `required`. Both sizes are multiples of 8 and add up to the original size, keeping the next block in place.

On a fresh heap, `kmalloc(128)` returns `0xC0000008`. In GDB after this call, `x/2uw 0xC0000000` should show 136 and 0, and `x/2uw 0xC0000088` should show 65400 and 1. Then `kmalloc(256)` returns `0xC0000090` and leaves a free block of 65136 bytes.

### Freeing a block

Call `void kfree(void *ptr)` with IF=0 outside interrupt handlers. `kfree(NULL)` always returns silently. For other addresses the function checks heap readiness, the range [0xC0000008, 0xC0010000), 8-byte alignment and the entire layout through `heap_validate()`.

The function walks headers from the heap base and compares `ptr` with `block + 1` without dereferencing the supplied pointer. Only an exact match with a live payload start sets `is_free` to 1. Errors and double frees produce a diagnostic and leave the layout unchanged. Once an address is reused, a stale pointer is indistinguishable from the new one.

For example, after `a = kmalloc(128)` and `b = kmalloc(256)`, calling `kfree(a)` leaves a free 136-byte block. In GDB, `x/2uw 0xC0000000` should show 136 and 1. Then `kmalloc(64)` returns the same address and leaves 64 bytes free. Do not use the old pointer after release. Data remains intact until overwritten, pages stay mapped and the heap retains its frames.

### Coalescing free blocks

During the search, `kfree()` remembers the previous block. After releasing a block it adds the size of the right neighbor if its header lies below `0xC0010000` and it is free. If the previous block exists and is free, its size then increases by the entire combined size. The boundary check prevents reading past the heap. Sizes include headers, so absorbed headers become part of the free payload. Live objects stay in place.

Checking one neighbor on each side suffices. The heap starts with one block, splitting leaves at most one free remainder and each release immediately merges adjacent free blocks. A live block can still separate two free regions.

On a fresh heap allocate 128, 256 and 512 bytes. Free the first and third blocks, then the middle one. In GDB, `x/2uw 0xC0000000` should show 65536 and 1. Now `kmalloc(65528)` can use the entire heap again.

### Heap error checks

As of step 11.1.8, `heap_validate()` tracks whether the previous block was free. Two consecutive free blocks violate the coalescing invariant. `heap_error()` prints the reason and virtual address of the first violation detected. For example, `[HEAP] Adjacent free blocks at 0xc0000088` identifies the second header in the pair. If only 8 bytes remain, `[HEAP] Incomplete block at 0xc000fff8` identifies the start of the remainder without reading it.

The 65528-byte request limit is checked before rounding. The walk compares each size to the remaining space before adding it to the offset. Splitting subtracts only a size known to fit, and merged blocks span at most 65536 bytes in total. These guarantees assume no concurrent heap changes.

On detected corruption, `kmalloc()` and `kfree()` leave every heap byte unchanged. After coalescing, a repeated free of an absorbed block produces `Not a block start in kfree`, while the surviving free block start produces `Double free`.

### Heap statistics (13.2.4.1)

Call [`bool heap_get_stats(heap_stats_t *stats)`](../include/kernel/memory/heap.h) with `IF=0` outside interrupt handlers. Pass a writable structure, for example a local variable. On `NULL`, before initialization or if `heap_validate()` fails, the function returns `false` and leaves the output unchanged. As with the allocator, all initialized heap pages must remain mapped.

After validation the function walks the blocks again and copies the accumulated values to `*stats`. It allocates no heap memory. Runtime is proportional to the block count. The layout must remain stable across both passes.

| Field | Meaning |
|---|---|
| `total_bytes` | All 65536 mapped heap bytes |
| `used_bytes` | Allocated capacity excluding headers, including alignment padding and unsplit tails |
| `free_bytes` | Sum of free payloads excluding headers. Fragmentation can prevent a single request of this size |
| `metadata_bytes` | 8 bytes per block header |
| `block_count` | All blocks |
| `free_block_count` | Free blocks |

The invariant `total_bytes == used_bytes + free_bytes + metadata_bytes` also holds for an empty heap. One free block provides 65528 payload bytes. After `kmalloc(1)`, 8 bytes are used, 65512 are free and two headers occupy 16 bytes.

## 8. Exceptions and hardware interrupts

The GDT defines flat Ring 0 code (selector `0x08`) and data (`0x10`) segments. `gdt_load()` loads GDTR, updates the segment registers and performs a far jump to reload CS. The IDT associates vectors with entry points. `idt_load()` loads IDTR.

The [exception entry points](../src/arch/i386/interrupts/idt_entry.asm) handle division by zero or quotient overflow (#DE, 0), invalid opcode (#UD, 6), general protection (#GP, 13) and page fault (#PF, 14). When the privilege level stays the same, the CPU pushes EFLAGS, CS and EIP. For #GP and #PF it also pushes an error code. For #DE and #UD the assembly stub pushes zero in its place. The stub then saves the vector number and general-purpose registers.

[struct interrupt_frame](../include/arch/i386/idt.h) describes these 52 bytes starting at the saved EDI. The fields are EDI, ESI, EBP, the original ESP before PUSHAD, EBX, EDX, ECX, EAX, vector, error code, EIP, CS and EFLAGS. Exceptions and hardware IRQs share this frame format in Ring 0 without a privilege change.

The [C exception dispatcher](../src/arch/i386/interrupts/idt.c) prints diagnostics and halts the kernel. For #DE, #UD and #GP it calls `debug_print_interrupt_frame()`. On #PF the CPU records the faulting linear address in CR2. The handler reads it through NASM and prints the address, EIP, CS, EFLAGS and error code. The low bits distinguish a missing page from a protection violation, a read from a write and supervisor access from user access. The handler does not recover the page automatically.

### Port I/O and IRQ handling

[Port I/O](../src/arch/i386/cpu/io.asm) uses NASM. F1 corrected how `outb()` reads its second argument. Under i386 cdecl each of these arguments occupies a four-byte slot. On entry, the routine reads the port from `[ESP+4]` and the data byte from `[ESP+8]`.

The [IRQ stubs](../src/arch/i386/interrupts/irq_stubs.asm) push a zero error code and the vector. After `PUSHAD`, `pic_stub_common` passes the address of `pic_handler` in EAX and jumps to `interrupt_dispatch`. Exceptions pass the address of `idt_handler` in EAX. Both handlers take a frame pointer using i386 cdecl. See section 15.2.1.

### PIC and PIT

The [master PIC](../src/arch/i386/interrupts/pic.c) handles IRQ0–7 on vectors 32–39 and the slave PIC handles IRQ8–15 on vectors 40–47. The cascade uses IRQ2. In ICW3, the master uses `0x04` as a line mask and the slave uses `0x02` as the line number. Automatic EOI is disabled.

The dispatcher `pic_handler()` validates `frame->vector` and computes the IRQ number. For a normal IRQ it calls the registered handler if present, then calls `pic_send_eoi()` even if there was no handler. For IRQ0–7 the master receives the end-of-interrupt command (EOI). For IRQ8–15 the slave receives it first, then the master.

Only for IRQ7 and IRQ15 does the dispatcher first check bit 7 of the corresponding controller's in-service register (ISR). If clear, it skips the device handler. A spurious IRQ7 needs no EOI. For a spurious IRQ15 only the master receives an EOI to finish servicing cascade line IRQ2.

The [PIT](../src/arch/i386/timer/pit.c) uses channel 0 in mode 3. For a target of 100 Hz, divisor 11931 gives a calculated frequency of about 100.006873 Hz. On each IRQ0, `timer_handler()` increments `static volatile uint32_t tick_count` and calls `scheduler_tick()`. The PIC dispatcher acknowledges the IRQ.

### Test results and coverage limits

All 10/10 F3 checks passed in QEMU with 64 MiB of RAM and one vCPU. The IRQ0 delivery rate was approximately 100.049446 Hz over 20 seconds measured with the host's monotonic clock.

- Mask control passed for 16/16 lines. The `CLI`/`STI` checks and IRQ0 masking with IF=1 also passed.
- The kernel handled 1100/1100 hardware IRQ0 events. Exactly 1100 master PIC EOIs accompanied 1100 handler calls. The CPU woke from `HLT` in 100/100 cycles.
- The VMM regression suite passed 8/8 tests, 256/256 repeated lifecycles and 64/64 page table operations. No physical frames leaked and no unexpected exceptions occurred.

The tests did not exercise hardware delivery of IRQ1–IRQ15, including the slave PIC lines, or reproduce actual spurious IRQ7 and IRQ15 events. F2.1 exercised the corresponding branches with software `INT` instructions and used GDB to simulate a set ISR bit for normal IRQ7 and IRQ15.

### PIC masks and local IF control

Since 12.1.2, call `pic_init()` with IF=0. It calls `pic_mask_all()` before and after the initialization commands because initialization resets the mask registers. Writing 0xFF to ports 0x21 and 0xA1 masks all 16 lines. VMM and heap tests keep IF=0 and masks 0xFF/0xFF. The standard kernel changes these after heap setup. Registering the PIT callback does not unmask IRQ0. Do not call `pit_delay()` while timer ticks cannot advance.

The [CPU interface](../include/arch/i386/cpu.h) calls [NASM routines](../src/arch/i386/cpu/cpu.asm) in Ring 0 using i386 cdecl. Only `cpu_interrupts_save()` changes a general register, returning the PUSHFD image in EAX. It executes CLI after PUSHFD. Protection begins after CLI. An IRQ can still arrive between those instructions when IF was set.

- `cpu_interrupts_disable()` executes CLI. `cpu_interrupts_enable()` executes STI. On a transition from IF=0 the following RET executes before maskable IRQ delivery.
- `cpu_interrupts_restore(flags)` takes bit 9 (0x200) from the argument at [ESP+8] after PUSHFD. It modifies that bit in the current stack image, then uses POPFD. Arithmetic flags come from the current image. An IRQ can arrive before RET if POPFD enables IF. Restore nested snapshots in reverse order.
- This protects one CPU from maskable IRQs only. Exceptions and NMIs remain possible. The kernel has no SMP support.

At step 12.1.2 in QEMU at 32, 64 and 128 MiB, `info pic` showed IMR=0xFF and ISR=0x00 on both PICs. A temporary test enabled IF with all lines masked. After `sendkey a 200`, IRQ0 and IRQ1 were pending (master IRR=0x03) without delivery. GDB at 64 MiB showed EFLAGS changing from 0x212 to 0x12 across restore with argument 0x02. See the Intel 80386 reference for [STI](https://www.scs.stanford.edu/05au-cs240c/lab/i386/STI.htm) and [POPFD](https://www.scs.stanford.edu/05au-cs240c/lab/i386/POPF.htm) (English).

### Reset via i8042

[void cpu_reboot(void)](../include/arch/i386/reboot.h) runs in Ring 0. The [implementation](../src/arch/i386/cpu/reboot.c) saves IF, disables maskable IRQs and reads port 0x64 up to 10,000 times. If bit 1 stays set, it restores IF and returns without writing. The limit counts polls. With IF=0 the IRQ0 handler cannot update the tick counter.

Once the input buffer is empty, writing 0xFE to port 0x64 requests a low pulse on controller output bit 0. Then cpu_halt() waits for reset with IF=0. If the platform ignores the command, the CPU stays in the HLT loop. There is no fallback reset method.

At step 13.2.5.2 a temporary QEMU build with 64 MiB simulated a busy buffer via `--wrap=inb` and verified return after 10,000 polls with IF=0 and IF=1. With actual guest I/O, the `pckbd_kbd_write_command` trace showed one 0xFE write, QMP reported two `guest-reset` events and the kernel booted again through GRUB. The cause of the second event remains unknown.

### PS/2 keyboard input

In the standard build [keyboard_init()](../src/drivers/input/keyboard.c) runs once with IF clear. It discards up to 32 pending bytes, registers the callback and unmasks IRQ1. A status of 0xFF or more pending data at the limit causes a fatal stop with IF clear. Firmware must already have configured scanning and interrupts. After success the kernel prints `[PS/2] IRQ1 ready`, initializes the line, unmasks IRQ0, enables interrupts, calls `ata_init()`, checks the BPB and layout on success and starts the shell loop. The masks are 0xFC/0xFF.

IRQ1 wakes the CPU. IDT[0x21] leads through `pic_stub_1` and `pic_handler()` to `keyboard_handler()`. It reads status at 0x64, consumes at most one byte at 0x60 when OBF is set and discards AUX or erroneous input. The dispatcher sends one master EOI. IRET restores IF and the return address. On wakeup this points just past HLT. The [keyboard decision](decisions/ps2_keyboard.md) describes debugging and limits. Neither memory test build links the driver.

At step 12.1.4 `keyboard_decode()` receives each accepted byte before the IRQ callback returns. The private `keyboard_event_t` stores the low seven bits in `scancode`, the inverse of bit 7 in `pressed` and a repeated make in `repeat`. The driver checks the old `key_down[128]` entry before updating it. A break clears that entry. Separate entries allow simultaneous keys. Extended keys are skipped. The driver retains `last_event` and increments `event_count` on each emitted event.

For each event, `keyboard_ascii()` returns an ASCII character on press or repeat and zero on release or for unmapped keys. Main Enter yields LF (10) and Backspace yields BS (8) regardless of Shift and Caps Lock. The decoder skips keypad Enter as an extended sequence. The driver tracks both Shift keys via `key_down`. Only a fresh Caps Lock press toggles `caps_lock`. Letters are uppercase when exactly one of Shift and Caps Lock is active. Only Shift affects digits and punctuation. Decoder resets preserve Caps Lock. In GDB, `last_ascii` corresponds to `last_event`. Skipped sequences leave both unchanged.

The IRQ1 handler passes nonzero characters to `enqueue_char()`. The static array `input_buffer[256]` stores up to 255 characters in arrival order. On overflow the driver drops the new character and increments `dropped_count`.

The function `bool keyboard_try_read(char *out)` preserves the original IF. For a non-null pointer it calls `cpu_interrupts_save()` before checking the queue and `cpu_interrupts_restore()` after reading or finding the queue empty. On a single CPU this prevents IRQ1 from interrupting the critical section. It removes the oldest character without waiting. An empty queue or null pointer returns `false` with no changes. The queue is read by `shell_run()`.

## 9. Build system

The [Makefile](../Makefile) uses GNU Make, i686-elf-gcc, NASM and i686-elf-ld. Explicit lists `ASM_SRCS` and `C_SRCS` determine the objects and their order. For both languages, object paths retain the source path relative to `src/` with the extension replaced by `.o`. The command `mkdir -p $(@D)` creates each object's directory before compilation.

| Command | Objects | ELF |
|---|---|---|
| `make iso` | `build/obj/` | `build/houston.elf` |
| `make iso RAMFS_TESTS=1` | `build/ramfs-tests/obj/` | `build/ramfs-tests/houston.elf` |
| `make iso RING3_TESTS=1` | `build/ring3-tests/obj/` | `build/ring3-tests/houston.elf` |
| `make iso VMM_TESTS=1` | `build/vmm-tests/obj/` | `build/vmm-tests/houston.elf` |
| `make iso HEAP_TESTS=1` | `build/heap-tests/obj/` | `build/heap-tests/houston.elf` |

The `iso` target copies the selected ELF and GRUB configuration into the image tree and runs `grub-mkrescue`. The shared file `build/houston.iso` holds the most recent ISO build. Switching configurations requires no cleanup. `make clean` removes standard build outputs and test build directories. It preserves `build/disk.img` and unrelated files in `build/`.

## 10. Integration tests

### VMM

Only with `VMM_TESTS=1` does Make include the test source and define the macro that enables the call to [vmm_run_tests()](../src/kernel/tests/vmm_test.c) after recursive mapping verification succeeds. The standard ELF omits the test module.

| No. | Scenario | What the test checks |
|---|---|---|
| 1 | Full lifecycle | Allocation, mapping, translation, reads and writes, unmapping and return of both frames |
| 2 | 16 pages | Independent data within one table and refusal to release a nonempty table |
| 3 | Table boundary | Four pages around 8 MiB and preservation of the second table after removing the first |
| 4 | Sparse addresses | Eight tables up to page `0xFFBFF000` and a different release order |
| 5 | Shared frame | Three mappings and data preservation as mappings are removed one by one |
| 6 | Reuse | 256 full cycles at `0x00400000` |
| 7 | Different tables | 64 consecutive cycles with indices 1–64 |
| 8 | User pages | Bounds, flags, PDE and PTE permissions, mode conflicts, table and frame release |
| 9 | Integrity | Original structure addresses, protected PDEs, absence of dynamic tables and restoration of PMM counters |

Each test saves both PMM counters before starting and checks that they return to their original values on success. Loops also check after each iteration. Reads and writes use `volatile` accesses through virtual addresses. Protected PDE comparisons account for hardware A/D bits. The first error stops the suite with `FAIL`. Success requires 9/9 tests and zero net frame consumption.

See the [README](../README.md) for run commands. At stage 7.7 the suite passed in QEMU with one CPU and 32, 64 and 128 MiB of RAM. R4 covered both builds with 64 MiB. These results come from previously accepted stages.

### Kernel heap

The [13 heap tests](../src/kernel/tests/heap_test.c) run only with `HEAP_TESTS=1`, which excludes `VMM_TESTS=1`. Tests 1–6 cover initial state, allocation, alignment, splitting, first fit and all four neighbor combinations. Tests 7–11 check cross-page data, size limits, invalid pointers, exhaustion and fragmentation. Test 12 allocates 4096 one-byte objects per pass and frees them in forward, reverse and permuted order. It derives addresses from verified 16-byte spacing to avoid a large stack array.

After each test, the test-only `heap_test_is_empty()` validates the layout and checks for one free block. The runner allocates and releases 65528 bytes, checks the empty heap again and compares both PMM counters to their initial values. Failure stops the suite. At step 11.2 QEMU passed 12/12 with 32, 64 and 128 MiB and one CPU, including a GRUB ISO check at 64 MiB.

Test 13 checks all statistics fields, `NULL`, alignment, fragmentation, coalescing and an unsplit 8-byte tail. At step 13.2.4.1, GRUB boots in QEMU with 32, 64 and 128 MiB passed Heap 13/13 and VMM 8/8 with zero leaked frames. A separate 64 MiB GDB run checked rejection before initialization and with a zero-sized first block, unchanged output on failure and byte-for-byte heap preservation during reads.

## 11. Current limitations

PIT preemption of kernel threads and a built-in Ring 3 program are available in separate test builds. The kernel supports `SYS_WRITE`. It has no separate process address spaces, demand paging, SMP, VFS, internal ELF loader or userspace. GRUB loads the kernel ELF.

<a id="thread-context"></a>
## 12. Kernel threads (14.1–14.3)

Threads defined in [thread.h](../include/kernel/thread.h) run on one CPU in Ring 0 with a shared CR3. Each has a private stack. Round Robin supports voluntary yields and preemption after 5 PIT ticks. The standard shell runs in Boot without preemption.

### Context and first entry

For a cooperative C call the compiler handles live values in EAX, ECX and EDX. The [NASM routine](../src/arch/i386/cpu/context.asm) saves EBP, EBX, ESI and EDI in that order, stores ESP through the outgoing thread's `&saved_esp` and loads the incoming `saved_esp`. It restores the registers in reverse order and executes `RET`. The return address comes from `CALL`. NASM needs no thread field offsets. Keep maskable IRQs disabled across the handoff. Each resumed caller restores its own IF. First entry needs an explicit IF policy. C requires DF=0.

The [interface](../include/arch/i386/context.h) is `void context_switch(uint32_t **old_esp, uint32_t *new_esp)`. Under i386 cdecl the routine reads arguments from `[ESP+4]` and `[ESP+8]` into EAX and EDX before the first PUSH. After four pushes it writes ESP through the writable pointer in EAX and loads ESP from EDX. The distinct incoming stack must hold EDI, ESI, EBX, EBP and EIP at offsets 0, 4, 8, 12 and 16 from the saved ESP. The original call returns when its stack resumes.

Entry and resumption require IF=0 and DF=0. Segments are shared. Treat EAX, ECX, EDX and arithmetic flags as volatile. FPU/SIMD state is unsaved. Checks covered linkage of a C probe and instruction order with `objdump -Mintel -d --disassemble=context_switch build/houston.elf`. Normal boot does not yet call this routine.

An IRQ can interrupt live calculations. In [irq_stubs.asm](../src/arch/i386/interrupts/irq_stubs.asm) the same-ring frame occupies 52 bytes. PUSHAD contributes 32 bytes, vector and error placeholder occupy 8, and the CPU saves EIP, CS and EFLAGS in 12. `esp_orig` points to the vector. Pre-IRQ ESP equals the frame address plus 52. POPAD skips the ESP slot. After removing 8 bytes, IRET restores the hardware frame.

### Descriptor and lifetime

| Byte offset | Field | Meaning |
|---:|---|---|
| 0 | `id` | Thread identifier |
| 4 | `saved_esp` | Resume frame, valid for a suspended thread |
| 8 | `stack_base` | Lowest usable stack address |
| 12 | `stack_size` | Usable bytes |
| 16 | `entry` | Function of type `void (*)(void *)` |
| 20 | `arg` | Caller keeps the argument alive during use |
| 24 | `state` | Scheduling state |
| 28 | `next` | Next thread or `NULL` |

Publish a fully initialized thread as `THREAD_READY`. The scheduler selects it as `THREAD_RUNNING`. Yield or preemption can return it to READY. Waiting moves it to `THREAD_BLOCKED`. Coordinate the condition check and blocking with wakeup to avoid losing an event. Wakeup returns it to READY. Only one thread runs at a time. The boot thread starts RUNNING. A completed thread becomes `THREAD_TERMINATED` and cannot resume. Reclaim owned resources from another stack outside IRQ handlers.

### Planned stacks

Keep the 16 KiB boot stack. Use static stacks for the first manual test. For dynamic stacks reserve 12 KiB slots starting at `0xD0000000` after checking for conflicts. Leave the bottom 4 KiB unmapped and map two writable supervisor pages through PMM/VMM. Check stack bounds and a canary. A guard fault on an exhausted kernel stack can cause a double fault. On failure unwind partial allocations. Unmap owned pages before returning their frames to PMM. Never free boot or static stacks.

For the proposed first launch, place EDI, ESI, EBX, EBP, the trampoline address and a fallback return address at increasing addresses from `stack_top - 24`. With a 16-byte aligned top, ESP on entry to the C trampoline is `stack_top - 4`. The trampoline calls `entry(arg)` and transfers control to thread termination if it returns.

Before adding `next`, the descriptor occupied 28 bytes. A separate GNU C99 probe with `i686-elf-gcc -m32 -ffreestanding` checked all offsets with `offsetof`, four bytes per field, size 28 and alignment 4. Repeat these checks when changing the ABI or enum options. The normal kernel booted to `Houston>` in QEMU with 64 MiB.

### Manual switch (14.1.8.1)

In a separate build after heap initialization and before shell startup, two 16-byte aligned static 8 KiB stacks received initial frames with zeroed registers and a shared entry address. Threads handed off directly with IF=0. QEMU with 64 MiB produced `K → A → B → A → B → A → B → K`, where K denotes the boot stack. Local counters advanced from 1 to 3, canaries survived and the `Houston>` prompt appeared.

In GDB at `context_switch` entry record ESP, EDI, ESI, EBX, EBP and the return address. Before RET check the saved pointer (entry ESP minus 16) and restored registers. After `si` check EIP and ESP (incoming frame plus 20). All 7 transfers passed. On both first entries ESP modulo 16 was 12. The test excludes scheduling, termination and stack reclamation.

### Switch stress test (14.1.8.2)

An isolated QEMU build ran two series of 100,000 and 1,000,000 transfers between A and B at each of 32, 64 and 128 MiB. Counts exclude kernel entry and return. A temporary NASM wrapper set EBP, EBX, ESI and EDI to values from 0xA0000001 through 0xA0000004 for A and 0xB0000001 through 0xB0000004 for B. On resumption it checked the registers, ESP against each stack's baseline and IF=DF=0. N transfers produced N−1 resumptions. The kernel checked B's final suspended frame and its position.

All 6 series passed. Alternation, local counters and canaries remained correct. On each 8192-byte stack the deepest observed change to the 0xAAAAAAAA pattern was 132 bytes below the top. This estimate applies to this test. It misses untouched space, writes matching the pattern and the cost of IRQ handling. At each RAM size the `Houston>` prompt appeared after both series.

### 14.2.1. Thread list

Create an empty list with `struct thread_list list = {0};`. Both pointers are `NULL`. Start at `head` and follow `next` until `NULL`. [The thread_list_append() function](../src/kernel/thread_list.c) appends in O(1). Every member has a successor or equals `tail`, so duplicate insertion returns `false`. The `thread_list_remove()` function finds the predecessor in O(n), updates links and clears `next`. Removal returns `false` for an absent thread. Both functions reject `NULL` arguments.

The caller clears `next` before first insertion, provides exclusive access and keeps the descriptor alive until removal. A thread may belong to only one list. The tail of another list cannot be detected automatically. Operations preserve thread state and allocate no memory.

Build with `make build THREAD_LIST_TESTS=1` and run `qemu-system-i386 -kernel build/thread-list-tests/houston.elf -m 64`. The result was `[thread list] PASS`. Checks covered links, failures, reuse, descriptor size 32 bytes and offsets of `saved_esp` (4) and `next` (28). In the normal build, `help` returned the command list and the `Houston>` prompt.

### 14.2.2.1. Kernel thread creation design

The interface is `struct thread *thread_create(thread_entry_t entry, void *arg);`. Call it after heap and thread initialization, outside IRQ handlers with IF=0. It preserves IF. A valid `entry` receives the borrowed `arg`, which may be `NULL`. The caller keeps the argument alive through its last use. Success returns a borrowed descriptor valid until reclamation. Creation never switches stacks.

The kernel thread module owns one private list of ordinary threads and a `current_thread` pointer. Initialize them once with a static boot descriptor (ID 0, `THREAD_RUNNING`, no entry function). Its linker-provided stack stays outside the heap. The first switch saves its ESP. Never free the boot descriptor or stack. Assign increasing 32-bit IDs from 1. Advance only after insertion. The last available ID is `UINT32_MAX - 1`. Idle reserves `UINT32_MAX`.

#### Allocation and publication

1. Reject a null entry, uninitialized module or exhausted IDs with `NULL`. Allocate the 32-byte descriptor, then the stack with `kmalloc(8200)`. If the descriptor allocation fails, return `NULL`. If the stack allocation fails, free the descriptor first.
2. Keep the exact allocation pointer in `stack_base`. Compute `top = ((uintptr_t)stack_base + 8200u) & ~(uintptr_t)15u`. Set `stack_size = top - (uintptr_t)stack_base`. The [heap](../src/kernel/memory/heap.c) aligns to 8 bytes, so rounding down loses 0 or 8 bytes. The usable range is `[stack_base, top)`, at least 8192 bytes. No guard page protects it.
3. Initialize ID, entry, argument and `next = NULL`. Build the frame below, set `saved_esp`, then set `THREAD_READY` and publish with `thread_list_append()`. On any failure after both allocations and before publication, call `kfree(stack_base)` then `kfree(thread)` and return `NULL`. Leave the list, current thread and next ID unchanged.

With two 8-byte headers the cost on an empty heap is `(32 + 8) + (8200 + 8) = 8248` bytes per thread. Seven fit in 65536 bytes, leaving a 7800-byte free block including its header. Eight require 65984 bytes. Other allocations and fragmentation can reduce capacity.

#### First entry and return

Before the manual switch, save the outgoing descriptor locally, mark the runnable outgoing thread `THREAD_READY`, mark the target `THREAD_RUNNING` and set `current_thread` to the target. Keep IF=0 and DF=0. Pass the outgoing saved ESP slot and incoming frame to [context_switch()](../src/arch/i386/cpu/context.asm).

At `saved_esp = top - 24` place six 32-bit words in increasing address order. Use zero for EDI, ESI, EBX and EBP, followed by the address of `thread_trampoline` and a fallback ASM halt entry. Four pops consume 16 bytes. RET loads EIP and advances ESP to `top - 4`, so `(ESP + 4) % 16 == 0` on C entry. The fallback must work without a C call frame.

The non-returning function `thread_trampoline` reads `current_thread` and calls `entry(arg)`. When the worker returns, the trampoline calls thread_exit(). Reclamation must wait until execution moves to another stack.

#### Planned verification

Check both alignments, all six frame words and unchanged heap statistics after each allocation failure. Reject a null entry and exhausted IDs without publishing a thread. In QEMU check argument delivery, the current descriptor and manual return to the boot stack. Test unexpected return in a separate VM.

### 14.2.2.2. Thread resource allocation

The internal [thread helpers](../src/kernel/thread.c) implement the allocation part of the design above. Call them after heap initialization with IF=0 outside IRQ handlers. `struct thread *thread_alloc(void)` returns `NULL` on either allocation failure and releases the descriptor if stack allocation fails. On success the 32-byte descriptor has state `THREAD_NEW`, a stack and zeroed remaining fields. Explicit initialization matters because enum value zero means `THREAD_READY`. The stack contents are unspecified. With `saved_esp == NULL`, switching to this thread is invalid.

Use `void thread_free(struct thread *thread)` only for unpublished, never-started allocations. It accepts `NULL` and otherwise frees the original stack pointer followed by the descriptor. The caller enforces ownership. Neither helper touches the list or calls ASM.

Run `make build THREAD_TESTS=1` and `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. The [tests](../src/kernel/tests/thread_test.c) reported `[thread] PASS` at 32, 64 and 128 MiB. Seven consecutive pairs of 8248 bytes alternate between 8192 and 8200 usable stack bytes. Tests checked alignment, disjoint ranges, endpoint writes, both failure paths and all six heap statistics after each of 1000 reuse cycles. Normal boots passed `help` at all three sizes. Thread list, heap and VMM tests passed at 64 MiB.

### 14.2.2.3. Initial i386 frame

[thread_prepare_context()](../src/arch/i386/cpu/context_prepare.c) implements the [context interface](../include/arch/i386/context.h). Supply a private `THREAD_NEW` descriptor, writable stack storage and two valid entry addresses. It returns false without writing for null inputs, a different state, an existing `saved_esp`, a stack shorter than 24 bytes, address overflow or a top misaligned to 16 bytes. The caller guarantees the mapped extent and executable targets.

On success the function returns true and leaves the state unchanged. Starting at `saved_esp = top - 24`, the words are zero for EDI, ESI, EBX and EBP, then the trampoline and fallback addresses. Four pops and RET in [context_switch()](../src/arch/i386/cpu/context.asm) would leave `ESP = top - 4` pointing at the fallback. Preparation never changes the active stack.

Repeat the thread tests from 14.2.2.2. QEMU reported `[thread] PASS` at 32, 64 and 128 MiB. Checks covered rejection, an exact 24-byte buffer, both stack sizes, all six words, untouched surrounding bytes and heap recovery. Test targets were address markers only.

#### Boot stack alignment fix

The local array in the frame test exposed a stack alignment error. [Boot entry](../src/arch/i386/boot/entry.asm) now executes `sub esp, 8` before the two pushes. ESP is a multiple of 16 before CALL. The CPU pushes a 4-byte return address, so `kernel_main` starts with `(ESP + 4) % 16 == 0`. On return, `add esp, 16` discards both arguments and the padding.

In GDB with 64 MiB, stop at `hbreak *entry`, record EAX and EBX, then stop at `hbreak *kernel_main` before the prologue and check `p/d ((unsigned)$esp & 15)` and `x/3wx $esp`. Direct ELF boot changed from a remainder of 4 to 12. GRUB ISO boot gave 12. In both cases the words after the return address matched the loader's EAX and EBX. The test again uses a local array aligned to 16 bytes. It and the normal GRUB boot with `help` passed at 32, 64 and 128 MiB.

### 14.2.2.4. First cooperative launch

After heap initialization, [thread_init()](../src/kernel/thread.c) registers a static boot descriptor (ID 0) once. Its stack belongs to the kernel image. Normal boot continues to the shell. Only the thread tests launch a worker. At step 14.2.2.4 with IF=DF=0, the test assigned ID 1, entry and a persistent argument to a private allocation. `thread_make_ready()` builds the frame and appends the ready worker. Since 14.2.2.5 the kernel assigns IDs. `thread_current()` returns the running descriptor.

Call `thread_switch_to()` only with a published target. It rejects null, self, non-ready and missing-frame targets. It marks the outgoing thread ready, the target running and updates the current pointer before [context_switch()](../src/arch/i386/cpu/context.asm). The call returns only when the original stack resumes. On first entry RET reaches `thread_trampoline()`, which calls `entry(arg)`. Since 14.2.6.3 a worker return calls thread_exit(). An unexpected RET from the trampoline itself reaches thread_fallback, where CLI clears IF and a HLT loop begins.

Run `make build THREAD_TESTS=1` and `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. At 32, 64 and 128 MiB the [test](../src/kernel/tests/thread_test.c) passed two round trips, checking the argument, states, current descriptor and local values. The suspended worker retains its stack and descriptor. No automatic termination or scheduling exists.

In the 64 MiB test ELF, GDB breakpoints at the first instructions of `context_switch`, `thread_trampoline` and `test_worker` showed ESP values 0x14E77C, 0xC000202C and 0xC0001FFC. Before RET back to boot ESP was 0x14E77C again. IF=DF=0 at all four stops. Addresses vary by build. In two separate VMs GDB redirected EIP at worker or trampoline entry to the RET instruction in the switch routine. Both reached HLT with IF=0. Only the worker return printed `FATAL: Thread returned unexpectedly`.

### 14.2.2.5. Creating a ready thread

Call [thread_create()](../include/kernel/thread.h) with IF=0 outside IRQ handlers. It returns a kernel-owned `THREAD_READY` descriptor without switching. Keep the argument alive while the worker uses it. A null argument is valid. Do not call `thread_free()` on a published descriptor.

The [implementation](../src/kernel/thread.c) rejects calls before initialization, null entry points and exhausted IDs. The private `thread_make_ready()` prepares the frame and inserts the descriptor. Failure returns `NULL` and releases any private allocations. Only successful insertion advances `next_thread_id`. The last available ID is `UINT32_MAX - 1`. Idle reserves `UINT32_MAX`.

Run `make build THREAD_TESTS=1` and `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. At 32, 64 and 128 MiB the [tests](../src/kernel/tests/thread_test.c) verified both allocation failures, heap recovery, list order, IDs 1 and 2 and no automatic switch. At step 14.2.2.5 only the first worker ran, completing two round trips. The second remained ready with a null argument. Both retained their resources. Separate GDB checks at 64 MiB covered pre-initialization rejection, ID exhaustion and simulated failures of frame preparation and insertion. Both injected failures preserved the list endpoints, the free block and the next ID.

### 14.2.2.6. Three-worker switching tests

Build with `make -B build THREAD_TESTS=1` and run `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. The [test](../src/kernel/tests/thread_test.c) creates A, B and C once. B receives a null argument. Boot enters A, the workers repeat A → B → C and the final C returns to Boot. Each series counts both boundary transfers. The test chooses each destination explicitly with IF=0. These manual series bypass the scheduler.

| Transfers | Visits per worker |
|---:|---:|
| 7 | 2 |
| 100000 | 33333 |
| 1000000 | 333333 |

Each worker visit checks order, the current descriptor, states, list links, suspended frame bounds, low stack canaries and local data. Checks include disjoint stack ranges before switching and unchanged heap statistics and PMM counts after each series. The three suspended workers retain their allocations. Canaries only detect writes that change the checked words.

All nine series printed PASS in QEMU at 32, 64 and 128 MiB. Shell, list, heap (13/13) and VMM (8/8) checks passed at each size. Both the thread suite and normal shell passed via GRUB ISO at 64 MiB. In the 64 MiB test ELF, GDB at `test_worker` showed ESP values 0xC0001FFC, 0xC000403C and 0xC000606C. At `cpu_halt` each counter was 366668, Boot was running and the three ready workers had saved ESP values 0xC0001F5C, 0xC0003F9C and 0xC0005FCC. Addresses depend on the build.

### 14.2.3.1. Cooperative Round Robin design

Selection and yield from the [roadmap](roadmap.md) live in [thread.c](../src/kernel/thread.c), alongside the private list and current pointer. Boot participates like any other thread.

Call `void thread_yield(void)` from a running thread after initialization, outside interrupt handlers, with DF=0. The caller must be able to resume later. The design assumes one CPU, Ring 0 and a shared address space. The list stays stable during selection, contains the caller exactly once and ends at `tail->next == NULL`. Only the caller is `THREAD_RUNNING`.

#### Selection

The private `scheduler_pick_next(head, current, idle)` reads the list without changing links, states or saved contexts. The following covers an ordinary running thread. See step 14.2.5.3 for Idle.

1. Start at the current descriptor. Advance to its successor, wrapping to the head when the successor is null.
2. If back at the current descriptor, return `NULL`. Otherwise return the candidate if its state is `THREAD_READY`.
3. Skip `THREAD_BLOCKED`, `THREAD_TERMINATED` and `THREAD_NEW` by repeating the advance and check. New descriptors normally remain private.

For n threads, at most n advances and n − 1 candidate checks are needed. Each other descriptor is visited at most once before returning to the caller. Time is O(n) and extra space is O(1). No allocation, list rotation or separate cursor is needed.

#### Handoff

With no candidate, yield returns immediately with the same current pointer, states and saved contexts. Otherwise call `thread_switch_to(next)` once. Keep the caller running throughout selection. The existing switch helper marks it ready, marks the target running and updates the current pointer before [context_switch()](../src/arch/i386/cpu/context.asm) saves the old ESP and restores the target registers and stack. RET enters the trampoline or resumes a suspended call. The original yield returns only when its caller runs again.

Every ready candidate must have a valid saved frame. A rejected handoff indicates an invariant violation. Report a fatal error and halt to expose the fault. Yield cannot implement blocking or termination because the yield path always makes the outgoing thread ready.

#### Expected cases and verification

Use list order Boot → A → B → C unless shortened. Other threads are ready unless stated otherwise.

| Case | Expected result |
|---|---|
| Boot alone or all peers blocked | Boot continues without a switch |
| Boot and A only | Boot → A → Boot |
| All participate | Boot → A → B → C → Boot |
| A running, B blocked | C |
| Boot running, A and B blocked | C |
| B running, C terminated, Boot blocked | A |
| C running, Boot and A blocked, B terminated | C continues without a switch |

A separate Python model checked 7737 cases for 1–6 descriptors, varying the current position and the four possible peer states. The result always matched the ready peer with the smallest positive cyclic distance, or no peer. Step 14.2.3.2 checks selection in the kernel. Step 14.2.3.4 covers blocked peers.

With a stable ready set and regular yields, each participant gets a turn per cycle. CPU time depends on how long each runs. A thread that never yields can stall all peers. PIT preemption, idle handling, priorities and SMP remain outside this step.

### 14.2.3.2. Ready thread selection

The private [scheduler_pick_next()](../src/kernel/thread.c) and its [test wrapper](../include/kernel/tests/thread_test.h) were both restricted to `THREAD_TESTS=1` in step 14.2.3.2. After initialization, advance from the current thread, wrap from the tail to the head and stop on reaching the current thread again. Return the first `THREAD_READY` peer or `NULL`. The selector never switches stacks or calls ASM.

Run `make -B build THREAD_TESTS=1` and `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. The [tests](../src/kernel/tests/thread_test.c) repeat each selection twice. Boot checks an empty choice, growing lists and temporarily unavailable workers. The test restores all states before manual switching. On first entry A selects B, B selects C and C selects Boot. The manual stress test still chooses its own targets.

At 32, 64 and 128 MiB, QEMU displayed `[thread] Round Robin selection: PASS` and the final `[thread] PASS`. Heap and PMM counters stayed unchanged across selection. At 64 MiB a separate GDB check compared memory before and after 22 calls to `thread_test_pick_next()`. Both list endpoints, all descriptors, the current pointer and the full suspended stacks remained unchanged.

### 14.2.3.3. Voluntary handoff

[thread_yield()](../include/kernel/thread.h) and the selector are linked in every build. Only the test wrapper requires `THREAD_TESTS=1`. The normal shell still runs on Boot. Call yield only after thread initialization, outside IRQ handlers with DF=0. The [implementation](../src/kernel/thread.c) returns immediately when no peer is ready. Otherwise it calls `thread_switch_to(next)` and returns when the caller resumes. A rejected switch prints `FATAL: Invalid scheduler transition` and halts. The switch helper rejects a null saved ESP but cannot validate arbitrary non-null frame addresses.

Run `make -B build THREAD_TESTS=1` and `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. At 32, 64 and 128 MiB the [tests](../src/kernel/tests/thread_test.c) reported `[scheduler] Single thread yield: PASS`, two Boot → A → B → C → Boot cycles and `[scheduler] Round Robin: PASS`. They checked order, local values, states, heap statistics and PMM counts. The long series at this step used manual switching.

At step 14.2.3.3 with 64 MiB GDB checked all nine entries to `thread_yield`, including the initial single-thread call. Exactly one thread was running, IF=DF=0 and `ESP % 16 == 12` at each entry. In a separate VM, clearing A's saved ESP at the second yield produced the fatal message and reached HLT with IF=0.

### 14.2.3.4. Skipping blocked workers

In the [thread tests](../src/kernel/tests/thread_test.c), Boot sets only suspended workers to `THREAD_BLOCKED` or `THREAD_READY` with IF=0. The workers stay linked. Each calls `thread_yield()` without naming its successor. This simulates availability changes. There is no blocking or wakeup API yet.

Run the commands in 14.2.3.3. The trace lists workers between Boot's yield and its resumption. Cases 1–9 produced `ABC`, `AC`, `BC`, `AB`, `C`, `B`, `A`, `Boot only`, `ABC`. Case 8 leaves Boot running with the same saved ESP. Case 9 restores all workers and checks that their local counters and arrays survived resumption.

Boot checks list order, states, visit counts, heap statistics and PMM counts. It compares each blocked worker's saved ESP and usable stack bytes before and after yielding. Static snapshots reserve 24600 bytes in the test build to avoid using the boot stack. All nine cases passed at 32, 64 and 128 MiB. A separate GDB run at 64 MiB confirmed execution order and unchanged blocked descriptors and stacks.

### 14.2.3.5. Cooperative scheduler stress tests

Build with `make -B build THREAD_TESTS=1` and run `qemu-system-i386 -kernel build/thread-tests/houston.elf -m 64`. The [test](../src/kernel/tests/thread_test.c) records actual arrivals and checks them against the enabled workers in list order on every return to Boot. One round starts with Boot yielding and ends when it regains control. A transfer counts a change of running thread.

| Boot rounds | Blocked masks | Transfers | Visits per worker |
|---:|---|---:|---:|
| 25000 | 0 | 100000 | 25000 |
| 250000 | 0 | 1000000 | 250000 |
| 100000 | 7 → 0 | 237500 | 50000 |

Bits 0, 1 and 2 block A, B and C. Boot repeats the eight masks 12500 times. Each pass gives 12 worker visits and 7 returns to Boot. Mask 7 produces no switch. Visit counts measure turns. CPU time can differ.

The [test-only NASM probe](../src/arch/i386/cpu/context_test.asm) follows the [i386 cdecl contract](../include/kernel/tests/thread_test.h). It saves four registers and reserves 12 bytes for scratch storage and alignment. Before calling `thread_yield()` it checks 16-byte alignment and loads EBP, EBX, ESI and EDI with a per-thread seed and the next three values. On return it checks ESP against its saved value and verifies all markers. IF and DF must be clear on both sides. An ESP mismatch goes directly to the halt fallback. Other failures return false. One extra cycle outside the counts lets all suspended probes finish before the manual tests.

All series passed at 32, 64 and 128 MiB with intact local arrays, stack canaries, saved frame bounds, list order and states. Heap statistics and PMM counts were unchanged at series boundaries. At 64 MiB both test and normal builds also booted through GRUB ISO. GDB sampled registers on both sides of the call. In a separate VM, overwriting EBX on Boot resumption triggered the expected failure. The test suite ends with `[thread] PASS` on success. These cooperative series precede the IRQ tests.

### 14.2.4.1. IRQ0 and preemption study

The [specification](specs/preemption.md) records GDB measurements, compares alternatives and lists critical sections. The normal build at 64 MiB confirmed the 52-byte IRQ0 frame, C call alignment, tick increment and clearing of the IRQ0 in-service bit before IRET.

### 14.2.4.2. Approved C + B design

Under the [specification](specs/preemption.md), the timer will request scheduling and a safe IRQ exit may switch after EOI. A single `saved_esp` points to a common 20-byte prefix. After RET a new thread enters the trampoline, a voluntary caller restores its own IF and a preempted thread unwinds through IRET. GDB verified the first two paths with IF=0 and an independent IRQ0 return without switching. This step covered design only.

### 14.2.4.3. Critical section design

The [subsystem audit](specs/preemption.md) proposes short IRQ-masked sections for data shared with handlers and nested preemption exclusion for longer thread-only operations. Check pending requests at safe outer IRQ exit after EOI or before restoring an enabled IF on final release. GDB verified the existing IF helpers.

### 14.2.4.4. Switching on IRQ exit

On one CPU, `scheduler_irq_enter()` tracks entry. After device handling and any required EOI, `scheduler_irq_exit()` decrements the depth. Only the outer exit with saved IF=1 may service a `scheduler_request()`. Requests coalesce. Selection consumes the request even without a ready peer. IF stays clear across the handoff. On resumption C returns to assembly, POPAD restores registers and IRET loads EIP, CS and EFLAGS. No second EOI occurs.

`preempt_disable()` and `preempt_enable()` prevent switching while allowing IRQ delivery. `thread_irq_save()` and `thread_irq_restore()` also mask IRQs. Restore IF copies in reverse order. The final exit with saved IF set checks for requests before restoring IF. `thread_yield()` preserves the caller's IF. Yielding inside a guard or IRQ is fatal.

Only `make -B THREAD_TESTS=1` activates the mechanism via `scheduler_enable()` and temporarily replaces the IRQ0 handler. In QEMU with 64 MiB GDB counted 6 calls to `pic_send_eoi()` for 6 IRQ0 deliveries. Tests cover no candidate, new thread startup, IRET and yield resumption, nested guards, seven registers, ESP, IF and DF. Expect `[scheduler] IRQ return and deferred requests: PASS` before the PIT tests. The normal build has no time slices. General activation requires protecting subsystems identified in the [audit](specs/preemption.md).

### 14.2.4.5. PIT time slice

One CPU needs one `ticks_left` counter. On scheduler activation, before a stack change and when no peer is ready, `start_quantum()` clears the request and loads `SCHEDULER_QUANTUM_TICKS` (5). This is about 50 ms at 100 Hz. Only delivered IRQ0 events count, so masking IRQs can extend actual execution time. With scheduling disabled only the system tick count advances.

On the fifth tick `scheduler_tick()` calls `scheduler_request()`. The decision follows EOI. During a guard the counter stays at zero until a safe exit. A voluntary handoff gives the next thread a full slice.

In `make -B THREAD_TESTS=1`, `single_tick_irq()` masks IRQ0 before calling the normal `timer_handler()` to check each tick separately. QEMU with 64 MiB verified 22 ticks (5 without a peer, 5 with a ready peer, 7 under protection, 5 after release). Expect `[scheduler] PIT quantum and deferred expiry: PASS` and `[thread] PASS`. The worker returns control via `thread_yield()`. In the normal shell after 10 ticks GDB showed `scheduler_enabled=0` and `ticks_left=0`.

### 14.2.4.6. Preemption without voluntary handoff

At the end of `make -B THREAD_TESTS=1`, Boot leaves four earlier workers blocked and creates A, B and C. Each executes [thread_test_spin](../src/arch/i386/cpu/context_test.asm) without calling functions or changing IF. The loop checks seven registers against private stack data and increments a per-worker counter. A mismatch leaves the counter at zero.

[observe_tick](../src/kernel/tests/thread_test.c) calls the normal `timer_handler()` and records the running thread before EOI. IRQ0 stays unmasked until tick 60. Boot verifies ownership of every tick, progress in every round, stack canaries, saved ESP bounds and its local marker. Over three rounds each participant receives three five-tick slices. Iteration counts depend on emulation speed.

QEMU with 32, 64 and 128 MiB reported `[scheduler] Boot A B C x 3, 60 ticks without yield: PASS` and `[thread] PASS`. GDB counted 88 calls to `pic_send_eoi()` across the suite. The first 6 IRQ0 deliveries used a test handler without timekeeping, while the next 22 and 60 produced 82 system ticks. Use an external timeout to detect a stall if preemption stops. The normal shell still runs without preemption.

In a separate 64 MiB VM, clearing EAX with GDB at the first entry to `thread_test_spin.loop` triggered the expected counter progress failure.

### 14.2.4.7. Stress and regression tests

In the current `make -B THREAD_TESTS=1` build, the [thread test](../src/kernel/tests/thread_test.c) extends the previous 3 rounds to 1000. First Boot holds two levels of preemption exclusion for 7 ticks, repeated 16 times. The slice expires on tick five. The worker stays suspended until the outer release, then runs exactly once and yields to Boot.

In the main series Boot, A, B and C run 4000 five-tick slices without yielding. On every IRQ0, `observe_tick()` compares the running thread with the expected owner and records the first mismatch in `first_bad_tick`. At the end of each worker slice its counter must have changed and be nonzero. The `last_progress` and `completed` arrays scale only with worker count. Boot then checks stacks and compares heap and PMM statistics with a snapshot taken after thread creation. All seven allocated stacks remain owned by their threads.

In QEMU with 32, 64 and 128 MiB and `-icount shift=9,sleep=off`, all three workers recorded 1000 active slices each, `first_bad_tick=0` and memory statistics stayed unchanged. The 20,000 ticks represent about 200 seconds of virtual time. At entry to `cpu_halt`, GDB showed 20,134 system ticks (22 + 16 × 7 + 20,000) and 20,140 calls to `pic_send_eoi()` including the initial 6 IRQ0 deliveries without timekeeping. For independent verification use `-trace enable=pic_ioport_write,file=build/pic.trace` and count writes of 0x20 to the master PIC command port after its last initialization with 0x11.

Expect `[scheduler] Boot A B C x 1000, 20000 ticks without yield: PASS` and `[thread] PASS`. At 64 MiB the normal shell reached `Houston>`, the thread list passed, the heap passed 13/13 and VMM passed 8/8. Both memory suites reported zero leaked frames. Preemption remains enabled only in tests.


### 14.2.5.1. Idle thread proposal

In the current kernel Boot keeps the CPU when no peer is ready. Shell waits for input on the Boot stack. The [Idle design](specs/idle.md) proposes a private stack and selecting Idle only when ordinary work cannot continue. Blocking and wakeup remain unimplemented.

### 14.2.5.2. Initial Idle context

[thread_init()](../src/kernel/thread.c) prepares a temporary THREAD_NEW descriptor using an 8192-byte static stack aligned to 16 bytes. After successful frame setup and Boot registration it copies the descriptor into idle_thread in state THREAD_READY. Only Boot is in the ordinary list. Repeated initialization fails. Direct switching to Idle is rejected. Until waiting is implemented, idle_loop calls the emergency thread_fallback.

In the normal ELF with 64 MiB GDB showed base 0x0010a020, top 0x0010c020 and saved_esp 0x0010c008. The first four words are zero, followed by idle_loop (0x00101472) and thread_fallback (0x00101085). Addresses depend on the build. In separate VMs GDB confirmed rejection at UINT32_MAX before thread_alloc() and no publication of either thread with a null entry address.

Run `make -B THREAD_TESTS=1` and `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf`. The thread_test_idle_context() helper checks the descriptor and six frame words before and after a repeated thread_init(), then after 1000 rounds. Results were `[thread] Idle context intact: PASS` and `[thread] PASS`. The heap still starts with 65528 free bytes. The idle_loop breakpoint was never hit.


### 14.2.5.3. Selection without switching to Idle

The [scheduler](../src/kernel/thread.c) takes the list head, current thread and separate Idle descriptor. For an ordinary thread it scans from the successor to the end, then from the head up to current. From Idle one pass from the head to NULL suffices. With no eligible THREAD_READY peer, only an ordinary THREAD_BLOCKED caller gets Idle as the target. Otherwise NULL means keep running. Time is O(n) and extra space is O(1). The [selection contract](specs/idle.md) requires no assembly changes.

The [test](../src/kernel/tests/thread_test.c) invokes the same algorithm through thread_test_select() on local descriptors. It covers an empty list, 8 readiness masks for A, B and C from Idle and 4 cases for B. Blocked B selects C, then A after wrapping, then Idle when no peers are ready. Running B with no ready peer gets NULL. The real Boot stays current. Direct entry to idle_loop remains prohibited.

In the `make -B THREAD_TESTS=1` build at 32, 64 and 128 MiB GDB counted 13 test wrapper calls per run. The idle_loop breakpoint never fired. All 1000 rounds (20,000 ticks) preserved order and the Idle frame. At 64 MiB the early VGA screen showed `[scheduler] Idle selection: PASS`. The normal shell reached `Houston>`.


### 14.2.5.4. Blocking handoff between ordinary threads

The [internal helper](../src/kernel/thread.c) `switch_to(next, outgoing)` accepts only THREAD_READY or THREAD_BLOCKED. Before clearing the request and refreshing the quantum it checks for inactive IRQ handling and guards, a THREAD_RUNNING source and a different ready destination with non-null saved_esp. Idle cannot block or be selected as a destination. The thread_switch_to() contract is unchanged. The caller remains responsible for list membership and validity of a non-null frame.

The [test](../src/kernel/tests/thread_test.c) checks four rejections — no peer, missing saved ESP, active preemption guard or IRQ guard via thread_irq_save(). Boot then calls [thread_test_block(false)](../include/kernel/tests/thread_test.h) with IF=1. On its own stack the peer verifies that yield skips blocked Boot and a direct switch rejects it. After explicitly setting Boot to READY, the peer yields back into the suspended call. It restores IF from a local copy. IRQ0 is masked at the PIC during this test. Wait queues and wakeup from IRQ remain future work.

With `make -B THREAD_TESTS=1` at 32, 64 and 128 MiB the results were `[scheduler] Blocking handoff and wakeup: PASS` and `[thread] PASS`. At 64 MiB GDB showed Boot in THREAD_BLOCKED and THREAD_RUNNING respectively at the two entries to context_switch(), with IF=0 both times. The Idle frame survived 1000 rounds.


### 14.2.5.5. Idle loop and IRQ0 wakeup

In the test build thread_test_block(true) permits handoff to Idle with scheduling enabled and no ready peers. The test installs a handler and unmasks IRQ0 first. Without a wake source the wait can last indefinitely. The normal Shell waits on its own stack.

In idle_loop() the CPU executes CLI via cpu_interrupts_disable(). The loop transfers control to a ready thread if available. Otherwise cpu_enable_and_halt() executes adjacent STI and HLT. With IF initially clear the CPU defers maskable IRQs through HLT. On return the loop scans again. PIT counts ticks without consuming an Idle quantum.

In QEMU with 64 MiB and THREAD_TESTS=1 GDB showed ESP = idle_stack + 8188 on first entry and IF=0 before STI. On both passes wake_boot() marks Boot READY on the sixth tick and calls scheduler_request(). After EOI the scheduler returns control to Boot. On the second entry Idle completes the suspended IRQ return via IRET. The test checks the Boot stack marker, IF=0 and tick count. Results were [scheduler] Idle wait and IRQ0 wakeup: PASS and [thread] PASS.

### 14.2.5.6. Pending IRQ0 before STI

In THREAD_TESTS=1 a first-IRQ0 wakeup now precedes the two six-tick passes. After an empty scan with IF=0, thread_test_before_halt() selects the master PIC IRR with OCW3 (0x0A) and waits for bit 0. The request may already predate the scan. A stopped PIT requires an external timeout.

In QEMU with 64 MiB and -icount shift=8,sleep=off, GDB monitor info pic showed irr=01 imr=fe isr=00 before STI. On entry to pic_stub_0 Idle ESP dropped from 0x10effc to 0x10eff0. The CPU saved EFLAGS with IF=1, CS=8 and EIP=0x101047 (RET after HLT). The handler had IF=0. Before CALL thread_test_block and immediately after return Boot had ESP=0x159780 and IF=0. Addresses apply to this build. The marker 0xabcdef01 survived and one tick was handled. Both runs reported `[scheduler] Pending IRQ0 before STI: PASS` and `[thread] PASS`.

### 14.2.5.7. Leaving Idle with two ready workers

With THREAD_TESTS=1, wake_pair() marks two preemption test workers READY on the first IRQ0 and calls scheduler_request(). The first pass writes A then B, the second B then A. Selection from Idle starts at the list head. A precedes B. On B's last tick the handler masks IRQ0 and marks Boot READY. Quantum expiry has already requested scheduling. Worker C stays blocked.

Run `make -B THREAD_TESTS=1` and `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf`. At wake_pair() entry GDB showed Idle (tick 0), A (ID 5, ticks 1–5), B (ID 6, ticks 6–10) on both passes. Before calling thread_test_block(true) and after returning, Boot (ID 0) had ESP=0x159770 in this build and IF=0. Checks covered the Boot marker, saved ESP bounds and stack markers for A and B, progress of the register-checking ASM loops and an unchanged C counter. With and without GDB the results were `[scheduler] Idle to A B Boot in both wake orders: PASS` and `[thread] PASS`.

### 14.2.5.8. Idle stress test

With THREAD_TESTS=1 Boot blocks 1000 times. On the first IRQ0 Idle returns via IRET and waits again. On the second, wake_boot() marks Boot READY. After EOI the scheduler switches stacks. Idle completes its suspended IRQ return on its next entry.

The test-only NASM function thread_test_idle_round(seed) calls thread_test_block(true) using i386 cdecl. The CHECK_SWITCH macro shared with thread_test_yield checks alignment before CALL, ESP, EBX, ESI, EDI, EBP and clear IF and DF. C checks thread states, two ticks per round, the Boot marker, the bottom marker on the Idle stack and saved ESP bounds. Heap statistics and free and used PMM frame counts matched before and after the test.

After `make -B THREAD_TESTS=1` run `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf` with an external timeout. At 32, 64 and 128 MiB the results were `[scheduler] Idle x 1000, 2000 ticks, context and memory: PASS` and `[thread] PASS`. The normal GRUB build in QEMU at 64 MiB handled help, ticks twice (376 and 461) and mem (65528 free heap payload bytes). The Houston> prompt returned. Tick readings depend on input timing. Boot blocking remains test-only.

### 14.2.6.2. Termination handoff

Following the [14.2.6.1 design](specs/thread_exit.md), private switch_to() now accepts THREAD_TERMINATED for ordinary workers. Boot can block and Idle can leave the CPU only as READY. Switching to Idle requires blocking or termination with scheduling enabled. Rejection precedes quantum reset, state changes and ESP writes. If a terminated call ever resumes after context_switch(), thread_fallback() halts the CPU.

Only in THREAD_TESTS=1, thread_test_terminate() selects a ready peer or Idle with IF=DF=0. Rejection returns false. Success retains the stack and descriptor and never returns.

After 1000 Idle rounds the test reuses three suspended workers. A terminates into B, then B into Boot. Boot blocks, C terminates into Idle and the second IRQ0 wakes Boot. Rejection checks cover Boot, Idle, IRQ0 and both guard types. To exercise Idle rejection with an eligible target, the test temporarily makes Boot ready with IF=0 and restores BLOCKED before STI. Checks cover list links, skipping terminated workers, direct switch rejection and unchanged heap and PMM statistics.

After `make -B THREAD_TESTS=1` run `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf` with an external timeout. At 32, 64 and 128 MiB the results were `[scheduler] Termination handoff to peer and Idle: PASS` and `[thread] PASS`. The normal Shell via GRUB at 64 MiB handled help, ticks (375 and 460) and mem.

### 14.2.6.3. Explicit exit and worker return

[thread_exit()](../include/kernel/thread.h) now terminates the current worker. After a normal return from entry(arg), thread_trampoline() calls it. The noreturn attribute tells GCC that control cannot return. The trampoline's emergency return address remains thread_fallback. Entry requires IF=0 or IF=1, DF=0, outside interrupts and guards.

In [thread.c](../src/kernel/thread.c), thread_exit() disables maskable interrupts and calls terminate_current(). On rejection scheduler_error() prints a diagnostic and calls thread_fallback() for CLI and a HLT loop. The test wrapper uses the same internal path and returns false on rejection. Successful handoff retains the descriptor and stack for future reclamation. The [specification](specs/thread_exit.md) lists the restrictions.

In [tests](../src/kernel/tests/thread_test.c) a failed CHECK disables IRQs, prints the line number and halts. The exit_order counter marks each worker's successful progress. In QEMU with 64 MiB GDB showed A returning through the trampoline (IF=1), B calling directly (IF=0) and C returning through the trampoline (IF=0) at thread_exit() entry. At context_switch() entry all three had IF=0 and outgoing state THREAD_TERMINATED with targets B, Boot and Idle respectively. After Boot wakes, the test repeats yield and delivers five consecutive IRQ0s with selection checks.

The build and run commands in 14.2.6.2 at 32, 64 and 128 MiB produced `[thread] Worker return and explicit exit: PASS` and `[thread] PASS`. The normal Shell via GRUB at 64 MiB handled help, ticks (373 and 458) and mem.

In separate VMs GDB redirected EIP to thread_exit(). Before scheduling was enabled, A handed off to Boot with B and C blocked. After RET Boot ESP matched the expected 0x15a6d0 in this build. A call from Boot, no ready peer before scheduler activation and individually setting irq_depth, irq_guard_depth and preempt_count to 1 each reached thread_fallback() with IF=0 and the same current thread still THREAD_RUNNING. These injected states complement the internal rejection checks inside real IRQ0 and guarded regions.

### 14.2.6.4. Preemption and memory exhaustion at exit

In the [test build](../src/kernel/tests/thread_test.c) test_exit_stress() runs instead of the normal suite in a fresh VM because each uses most of the heap. After `make -B THREAD_TESTS=1`, use QEMU with an external timeout and GDB with the test ELF. Run these commands in GDB for local debugging without a network port.

```gdb
file build/thread-tests/houston.elf
target remote | qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf -display none -serial none -monitor none -S -gdb stdio
tbreak *thread_run_tests
continue
set *(char*)&exit_stress = 1
tbreak *cpu_halt
tbreak *thread_fallback
continue
dump binary memory build/exit-stress.vga 0xb8000 0xb8fa0
```

VGA character bytes start at offset zero and alternate with attributes. Success reaches cpu_halt(). For tracing, break at thread_exit and context_switch before the final continue. At 32, 64 and 128 MiB the result was `[thread] Exit stress: 7 retained, 7792 free bytes: PASS`. Without setting exit_stress the normal suite reported `[thread] PASS` at all three sizes.

The first worker was preempted on tick five and Boot switched back to it. Registers and a local marker were checked after IRQ return. The second worker spent five ticks under preempt_disable() and called preempt_enable() with IF=0. GDB showed need_reschedule=1 and ticks_left=0 on entry to thread_exit(). Handoff to Boot changed these to 0 and 5. Seven runs caused 16 switches, two per worker plus two for preemption of the first. The pending request caused no extra switch.

Starting with 65528 free bytes, each pair consumed 8248 (32 descriptor, 8200 stack including alignment slack, 16 headers). The eighth attempt could not allocate a stack. After descriptor rollback heap statistics matched the pre-attempt snapshot. Used and free PMM frame counts stayed unchanged. Checks covered the seven descriptors in order, tail ID 7, terminal states, ESP bounds, stack markers and rejection of restarts. This is the stack allocation limit for this configuration. Smaller objects can still fit.

In a separate 64 MiB VM GDB set Boot to BLOCKED at the first thread_exit() entry, restored Boot to READY at idle_loop entry and redirected EIP to thread_exit(). Execution reached thread_fallback before switching with `FATAL: Invalid scheduler transition`. Idle stayed RUNNING, Boot READY and IF=0. This was an injected contract violation. The normal Shell via GRUB at 64 MiB handled help, ticks (364 and 449) and mem.

In the normal 64 MiB test run GDB recorded two calls to pic_send_eoi(0) for two IRQ0 ticks during C → Idle → Boot. Boot received a full 5-tick quantum. After RET EIP=0x101aa1, ESP=0x15b6f0 matched the expected value and IF=0. Addresses apply to this build.

### 14.2.7.2. Explicit reclamation

Following the [14.2.7.1 design](specs/thread_reclamation.md), in THREAD_TESTS=1 the thread_test_reap() wrapper calls private thread_reap_terminated() on the running thread's stack. It requires IF=DF=0 and thread context outside IRQs. cpu_interrupts_save() checks the original IF and leaves it clear. Invalid IF, nonzero irq_depth or no running thread causes a fatal halt. At step 14.2.7.2 collection was explicit only.

The scan in [thread.c](../src/kernel/thread.c) saves next before removal. A candidate must be THREAD_TERMINATED, own a stack and differ from Boot, Idle and the current thread. A terminated thread violating these constraints or failure of thread_list_remove() causes a halt before freeing that candidate. After removal release_thread_storage() calls kfree() first for stack_base and then for the descriptor. The same code serves thread_free() for unpublished objects. Tests discard references to terminated workers before collection.

Run `make -B THREAD_TESTS=1` and `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf` with an external timeout. At 32, 64 and 128 MiB after removing three adjacent workers the ready peer resumed and three blocked workers retained their links, ESP values and stack markers. Results were `[thread] Reap adjacent workers, preserve live contexts: PASS` and `[thread] PASS`.

Repeat the exit_stress scenario from 14.2.6.4 in a fresh VM. All three sizes covered an empty scan, removal of seven workers, repeated collection and removal of a new worker with ID 8. The heap went from 7792 free bytes back to one block with 65528 free bytes. PMM counts stayed unchanged. GDB showed 16 kfree() calls during collection of eight pairs, ESP outside the released stacks, IF=0, irq_depth=0 and Boot as the list tail. The result was `[thread] Reap seven, retry and reap one: PASS`.

In separate 64 MiB VMs GDB injected a terminated current thread, terminated Boot with a different current thread, terminated Idle in the list, irq_depth=1 and IF=1 at thread_test_reap() entry. All five reached thread_fallback() before kfree(). The normal Shell via GRUB at 64 MiB handled help, ticks (377 and 463) and mem.


### 14.2.7.3. Reclamation before thread creation

In both builds [thread_create()](../src/kernel/thread.c) calls thread_reap_terminated() after checking the current thread, entry and ID supply, before thread_alloc(). A null entry leaves the list and heap intact. For valid requests a later allocation failure does not undo reclamation. Failure returns NULL without consuming an ID. The explicit wrapper remains test-only. Idle collection follows in 14.2.7.4.

The [contract](../include/kernel/thread.h) treats thread pointers as borrowed. Copy the ID for diagnostics before possible termination and collection. Never read a stale descriptor even to check its ID. In GDB at 64 MiB ESP was 0x15c63c at the first automatic release. With IF=0 and irq_depth=0 the kfree() calls released stack 0xc0000030 and descriptor 0xc0000008 for worker 1. Worker 2 received the same addresses. Addresses apply to this build.

Run `make -B THREAD_TESTS=1` and repeat the GDB commands from 14.2.6.4 with exit_stress=1. The [updated test](../src/kernel/tests/thread_test.c) runs 1000 successive workers, returning for odd IDs and exiting explicitly for even IDs. After each exit before the next creation one pair remains allocated with 57280 bytes free. Seven live workers then leave 7792 bytes. The eighth attempt rolls back. After all seven exit, retry automatically collects all seven pairs and assigns ID 1008. The last worker is collected explicitly and the drain repeated. Boot remains with one free block of 65528 payload bytes and unchanged PMM counts.

QEMU at 32, 64 and 128 MiB reported `[thread] Automatic reclaim x 1000 without Idle: PASS` and `[thread] Live limit, rollback, automatic retry and final drain: PASS`. The idle_loop breakpoint never fired. GDB showed finished=1008, tail ID 0, next_thread_id=1009. The normal suite without exit_stress reported `[thread] PASS` in all three cases. The normal Shell via GRUB at 64 MiB handled help, ticks (375 and 461) and mem.


### 14.2.7.4. Reclamation in the Idle loop

In [idle_loop()](../src/kernel/thread.c) thread_reap_terminated() runs immediately after CLI and before ready selection. With no ready peer the STI/HLT pair stays intact. Initial entry and subsequent iterations share this path. Collection runs on the permanent Idle stack with IF=0 outside IRQs. It can increase IRQ latency. The [tests](../src/kernel/tests/thread_test.c) check direct switch rejection for A and B before C exits. References to A, B and C are cleared before Boot blocks. After wakeup the checks cover an independent completion counter, the order and stacks of four blocked peers and release of three pairs.

Run `make -B THREAD_TESTS=1` and launch the normal suite and separate exit_stress run using the commands in 14.2.6.4. The scenario without Idle is followed by 1000 Boot → last_worker → Idle → Boot rounds. Only in this check does IRQ0 stay masked at the PIC until the IRR check before STI. The test unmasks the pending request with IF=0. On every round Boot wakes after one IRQ0 and sees no successor and the original heap with 65528 free bytes before the next thread_create(). PMM counts stayed unchanged.

QEMU at 32, 64 and 128 MiB reported `[thread] PASS` and `[thread] Idle reclaimed last worker x 1000 with pending IRQ0: PASS`. At 64 MiB from first entry to idle_loop GDB counted 2000 kfree() calls on the Idle stack with IF=0 and irq_depth=0 and 1000 pic_send_eoi(0) calls, two frees before each acknowledgement. Last ID 2008, list tail Boot. The normal Shell via GRUB at 64 MiB handled help, ticks (381 and 467) and mem.

**Early wakeup.** The initial test unmasked IRQ0 in the worker. Under GDB Boot could wake before the scan. When Idle resumes, the old IRET restores IF=1 before the next CLI. In a separate VM GDB called thread_test_before_halt() at thread_exit() entry for worker 1010 to unmask a pending IRQ0 early. The wake_boot() handler ran before thread_reap_terminated(). Boot woke after one tick with worker 1010 still TERMINATED. Calling thread_create() from GDB collected it and left only worker 1011 after Boot. Production code does not change PIC masks for collection. Reclamation depends on reaching the next safe point.

### 14.3.2. Sustained preemption with two workers

After both short wake orders, [wake_pair()](../src/kernel/tests/thread_test.c) runs a third pass. Boot blocks and the first IRQ0 wakes A and B from Idle. For worker ticks 1 through 10000 the expected slot is `((tick - 1) / SCHEDULER_QUANTUM_TICKS) % 2`. A owns ticks 1–5, B owns 6–10 and the pattern repeats. On B's last tick the handler masks IRQ0 and makes Boot ready. Including the wakeup, the pass takes 10001 ticks.

At each quantum boundary the worker's counter must be nonzero and different from its previous sample. [thread_test_spin](../src/arch/i386/cpu/context_test.asm) checks seven registers against private stack data and stops progress on a mismatch. Boot checks both stack markers and saved ESP bounds, its own local marker, blocked C's unchanged counter, heap statistics and PMM frame counts.

After `make -B THREAD_TESTS=1`, repeat both runs from 14.2.6.4. The main suite and `exit_stress` passed in QEMU at 32, 64 and 128 MiB. In all three main runs, VGA — `[scheduler] A B x 1000, 10000 ticks without yield: PASS`, GDB — `pair_completed = {1000, 1000}`, `pair_failed = 0`.

### 14.3.3. Worker lifecycle under preemption

Build with `make -B THREAD_TESTS=1`. In a fresh VM follow 14.2.6.4, replacing the flag assignment with `set *(char*)&lifecycle_stress = 1` and saving VGA to `build/lifecycle-stress.vga`. Leave both flags clear for the main suite. Use an external timeout to catch a missing IRQ or a stalled handoff.

In [test_lifecycle_stress()](../src/kernel/tests/thread_test.c), Boot creates A and B with interrupts disabled and blocks. For each of 1000 iterations, lifecycle_irq() checks the running ID on every worker tick and verifies progress at each quantum boundary. A → B → A → B takes 20 ticks. On tick 20 the handler masks IRQ0. Expiry still switches to A because the current interrupt is already being handled. A returns through the trampoline. B resumes its interrupted context and calls thread_exit(). Both check their local ID and stack marker before recording completion outside the worker stacks.

Idle reclaims both workers before the test hook unmasks a pending IRQ0. This extra tick wakes Boot. The test controls interrupt delivery to guarantee this order. In normal operation an earlier wakeup is possible as described in 14.2.7.4. Boot checks 21 ticks per iteration, an empty list after Boot, one free heap block with 65528 usable bytes and unchanged PMM frame counts. Worker pointers are never used after reclamation.

The main suite, `exit_stress` and `lifecycle_stress` passed in QEMU at 32, 64 and 128 MiB. In the lifecycle test GDB confirmed `lifecycle_finished = 2000` at `cpu_halt`. Both list head and tail pointed to Boot.

### 14.3.4. Standard build acceptance

Run `make -B iso`, check `grub-file --is-x86-multiboot build/houston.elf` and boot the ISO with `qemu-system-i386 -cdrom build/houston.iso -m 64`. Repeat with 32 and 128 MiB. The acceptance run used ISO_FILE and ISOFS_DIR to isolate the image and staging directory.

The standard i386 ELF32 excludes integration test modules. At the shell prompt Boot is current, Idle is THREAD_READY outside the list and `scheduler_enabled = 0`. PIC masks `0xFC/0xFF` allow IRQ0 and IRQ1. Timer interrupts advance the tick count without switching threads. The test build exercises preemption separately.

In all three VMs the virtual keyboard drove `help`, two calls to `ticks`, then `mem`, `help abc`, `unknown`, `reboot` and another `help`. The shell printed `Usage: help` and `Unknown command: unknown`. The prompt returned after reset. Tick values depend on input timing and free frame counts depend on the build.

| RAM (MiB) | Ticks | Free frames | Free heap payload (bytes) |
|---:|---:|---:|---:|
| 32 | 90 → 142 | 7804 | 65528 |
| 64 | 85 → 137 | 15996 | 65528 |
| 128 | 85 → 137 | 32380 | 65528 |

<a id="tss-layout"></a>

### 15.1. 32-bit TSS layout

[struct tss_entry](../include/arch/i386/tss.h) describes the fixed 104 bytes of the i386 TSS. When an interrupt gate transfers control from Ring 3 to Ring 0, the CPU reads the kernel stack pointer `esp0` at offset 4 and selector `ss0` at offset 8 from the TSS. The `esp` field at offset 56 belongs to hardware task switching. Houston saves thread context in software.

At offset 102, `iomap_base` gives the byte offset of the I/O permission map from the start of the TSS. The static instance in [gdt.c](../src/arch/i386/cpu/gdt.c) sets this field to 104 with a limit of 103, so there is no map. `ss0` holds kernel data selector `0x10` and `esp0` holds the address of `_boot_stack_pointer` (the boot stack top). All remaining fields are zero.

[gdt.h](../include/arch/i386/gdt.h) defines six entries. `gdt_init()` sets up user code and data in entries 3 and 4. Entry 5 (selector `0x28`) holds the linear address of the TSS, byte limit `0x67` and access byte `0x89` (available 32-bit TSS, DPL 0). `LGDT` loads GDTR with limit `0x2F`. After `gdt_load()` returns, the kernel calls [tss_load(0x28)](../src/arch/i386/cpu/tss_load.asm) once. Under i386 cdecl, `LTR` reads the 16-bit selector from `[esp + 4]`, loads TR and sets Busy in the GDT. The current stack stays unchanged.

In QEMU with 64 MiB, GRUB boot reached `Houston>`. In GDB, set `hbreak *tss_load`. Inspect `x/6gx &gdt` before and after `si`. The access byte of entry 5 changes from `0x89` to `0x8B`. In `monitor info registers`, expect TR selector `0x28`, base `&tss` and limit `0x67`. QEMU may display `TSS32-avl` for TR. Check Busy in GDT memory.

The `gdt.c` module includes the header to check the size and three offsets with `_Static_assert`. Run `make -B` after header changes because the Makefile does not track header dependencies. After building, run these commands to inspect all fields in GDB.

```sh
i686-elf-gcc -std=gnu99 -m32 -ffreestanding -Wall -Wextra -Werror -Iinclude -g -fno-eliminate-unused-debug-types -x c -c include/arch/i386/tss.h -o build/tss-layout.o
gdb -nx -batch build/tss-layout.o -ex 'ptype /o struct tss_entry'
```

#### User segments in the GDT

Both segments have DPL 3, base 0 and effective limit `0xFFFFFFFF`. With G = 1, the encoded limit `0xFFFFF` uses 4 KiB units. Paging still restricts page access. The selector is `(index << 3) | 3`, where TI = 0 selects the GDT and RPL = 3 sets the requested privilege level.

| Entry | Type | Selector | Value in GDB |
|---|---|---|---|
| 3 | Readable code (`0xFA`) | `GDT_USER_CODE_SELECTOR` = `0x1B` | `0x00CFFA000000FFFF` |
| 4 | Writable data (`0xF2`) | `GDT_USER_DATA_SELECTOR` = `0x23` | `0x00CFF2000000FFFF` |

In QEMU with 64 MiB, `x/6gx &gdt` confirmed both entries before and after `LTR`. The current `CS` remained `0x08` (Ring 0). Booting through GRUB reached the `Houston>` prompt.

### 15.1.7.1. User pages

GRUB boots in QEMU at 32, 64 and 128 MiB passed VMM (9/9) and Heap (13/13), both with `Frame leak: 0`. The standard build reached `Houston>`. Ring 0 tests inspect permission bits in the tables. Hardware enforcement from Ring 3 remains untested.

### 15.1.7.2. First user stack

The [stack bounds](../include/kernel/memory/user_stack.h) define `[0xBFFFE000, 0xC0000000)`. The upper bound coincides with the kernel heap base. With initial ESP = `0xC0000000`, the first 32-bit PUSH will write at `0xBFFFFFFC`. Page `0xBFFFD000` stays unmapped. It catches accesses to that page but cannot detect ESP skipping over it.

With interrupts disabled, [user_stack_init()](../src/kernel/memory/user_stack.c) requires a zero PDE[767]. PMM supplies two data frames. VMM creates one table and maps PTE[1022–1023] as User RW. Before any user code runs, the kernel clears all 8192 bytes through their virtual addresses. The stack stays in the shared address space for the kernel lifetime. Current ESP and TSS.ESP0 remain unchanged.

On failure the kernel returns any pending unmapped frame, removes installed mappings in reverse order, returns data frames and releases the empty table. Cleanup failure halts the kernel. A repeat call fails without changes.

In GDB compare `x/2wx 0xFFFFFBFC` and `x/uw &pmm_used_frames` at entry to `user_stack_init` and `thread_init`. After initialization inspect `x/3wx 0xFFEFFFF4` and `dump binary memory build/user-stack.bin 0xBFFFE000 0xC0000000`. GRUB boots in QEMU at 32, 64 and 128 MiB consumed three more frames, preserved PDE[768], left PTE[1021] zero, cleared both pages completely and reached `Houston>`. At 64 MiB a simulated PMM failure on the second data page restored the frame count and zero PDE[767].

### 15.1.7.3. User stack integration tests

Build the [stack tests](../src/kernel/tests/user_stack_test.c) with `make -B VMM_TESTS=1`. Run `qemu-system-i386 -m 64 -kernel build/vmm-tests/houston.elf`. After nine VMM checks and heap setup, `user_stack_run_tests()` calls `user_stack_init()` with interrupts disabled. Only this test ELF uses GNU ld `--wrap` for `pmm_alloc_frame` and `vmm_map_page`. Calls pass through unchanged before the stack tests.

The suite injects failures at each of three allocations (first data frame, table, second data frame) and two mappings. Each failure must leave the stack PDE zero and restore both PMM counters. During successful creation the wrapper fills both pages with `0xA5` before clearing. The test checks all 8192 bytes, distinct frames, PDE and PTE permissions, the absent guard, both endpoints and a four-byte write across the page boundary. Repeated initialization must preserve data. The test clears the stack and verifies the three-frame cost, heap state and unchanged kernel PDEs ignoring A/D.

GRUB boots in QEMU at 32, 64 and 128 MiB produced `[VMM TEST] Passed: 9/9`, `[STACK TEST] Rollback: 5/5` and `[STACK TEST] SUCCESS`. The standard build reached `Houston>`. Ring 0 tests do not trigger a hardware #PF from Ring 3.

### 15.2.1. Interrupt frames and segment registers

On entry from Ring 3 to Ring 0 the CPU selects the stack from the TSS and saves the old SS and ESP before EFLAGS, CS and EIP. In [user_interrupt_frame](../include/arch/i386/idt.h) the 52-byte common frame precedes ESP at offset 52 and SS at offset 56. The full size is 60 bytes. `interrupt_frame_cpl()` reads the low two bits of the saved CS. [Diagnostics](../src/arch/i386/interrupts/interrupt_debug.c) read the extra fields only at source CPL 3. Only the low 16 bits of selectors are significant.

The [shared NASM entry](../src/arch/i386/interrupts/idt_entry.asm) keeps the frame address in EBX and saves DS, ES, FS and GS in four separate 32-bit slots below it. Houston's kernel SS is `0x10` and selects the flat data segment. The entry copies SS into these four registers, clears DF and aligns ESP to 16 bytes before CALL. On return from C it sets ESP to EBX − 16, pops the segments in reverse order, executes POPAD and skips the vector and error code. IRETD restores EIP, CS and EFLAGS, plus ESP and SS when returning to Ring 3.

Run `make -B THREAD_TESTS=1` followed by `qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf`. [thread_test_irq](../src/arch/i386/cpu/context_test.asm) loads null selectors 0, 1, 2, 3 into DS, ES, FS and GS, sets DF and checks restoration after IRQ. The main suite printed `[thread] PASS` at 32, 64 and 128 MiB. Two `ticks` commands showed an increasing count in the standard build at 64 MiB. Separate GDB runs for #DE, #UD, #GP and #PF confirmed all four registers held `0x10` and DF was clear on C entry. ESP and SS output was tested with a synthetic frame.

### 15.2.2. User code page

**Step 15.2.2 build.** The `make -B RING3_TESTS=1` build calls [ring3_run_tests()](../src/kernel/tests/ring3_test.c) after `thread_init()`. Labels `user_test_start` and `user_test_end` delimit the 15-byte [NASM program](../src/arch/i386/cpu/user_code_test.asm) in `.rodata`. The program has no relocations. It is designed to add 10 and 20, pass the result through the stack to ECX and execute HLT at offset 14.

`prepare_user_code()` requires a size of 1 through 4096 bytes and a zero PDE[1]. Code and table consume two frames. If mapping fails, the kernel returns the data frame. On success VMM sets User RW on the PDE and User RO on PTE[0]. With the current CR0.WP = 0 the kernel can zero the page and copy the image to `0x00400000`. Changing WP would require revisiting this write path. `verify_user_code()` checks permissions, program bytes and zero padding. The mapping remains until halt.

**Step 15.2.2 build.** GRUB boots in QEMU at 32, 64 and 128 MiB produced `[RING3 TEST] User RO at 0x00400000, 15 bytes: PASS`. In GDB at `cpu_halt` inspect `x/wx 0xFFFFF004`, `x/wx 0xFFC01000` and `x/6i 0x00400000`. Only PDE[1] changed in the directory. At 64 MiB simulated PMM failures for both frames, a VMM failure, sizes 0 and 4097 and an occupied PDE[1] all preserved the original used frame count and PDE[1].

### 15.2.3. First Ring 3 entry

Only in the `RING3_TESTS=1` build, C calls [user_mode_enter](../include/arch/i386/user_mode.h) after checking the code page. The [NASM routine](../src/arch/i386/cpu/user_mode.asm) receives the entry address, stack top, code selector and data selector via i386 cdecl. It builds the IRETD frame, loads DS, ES, FS and GS, clears seven general registers and transfers control without returning. IF and IOPL are zero. The previous Boot frames may be overwritten.

In GDB set `hbreak *0x00400000`, `hbreak *0x0040000E` and `hbreak *idt_stub_gp`. At the first stop CS = `0x1B`, SS and data selectors = `0x23`, ESP = `0xC0000000`, EFLAGS = `0x02`. Before HLT, EAX, EBX and ECX hold 30, 20 and 30. The command `x/wx 0xBFFFFFFC` shows 30 after PUSH and POP.

**Step 15.2.3 build.** HLT raises #GP(0). The CPU selects SS0:ESP0 from the TSS. At handler entry `x/6wx $esp` shows the error code, HLT address, CS, EFLAGS, old ESP and SS. ESP is 24 bytes below `_boot_stack_pointer`. After the vector push and PUSHAD, the [test](../src/kernel/tests/ring3_test.c) checks the 60-byte frame address against the stack top and validates the saved context. On success the kernel prints `[RING3 TEST] CPL 3, result 30, HLT #GP(0), TSS stack: PASS` and halts. Other #GP faults retain fatal diagnostics.

**Step 15.2.3 build.** GRUB boots in QEMU passed at 32, 64 and 128 MiB. At 64 MiB setting the target CS to 0 before IRETD or ECX to 0 before HLT in separate runs triggered fatal diagnostics without the final PASS. Resuming user code and IRQ0 from Ring 3 remain untested.

### 15.2.4.1. Sequential #GP faults (original six-case build)

In the `make -B RING3_TESTS=1` build the [NASM program](../src/arch/i386/cpu/user_code_test.asm) now occupies 40 bytes. After addition and PUSH/POP it runs six checks. Each prohibited instruction is followed by UD2 so unexpected fall-through raises #UD. With IF = 0 an unexpectedly successful HLT could stop the CPU. Bound QEMU runtime and require the final line for automated checks.

[ring3_handle_gp()](../src/kernel/tests/ring3_test.c) checks the current test index, CPL, vector, error code, EIP, CS, SS, ESP, EAX/EBX/ECX (30/20/30) and frame location relative to TSS.ESP0. Only a match permits changing the saved EIP to the NASM continuation label. IRETD returns to Ring 3. After the fifth fault the continuation first loads DX = `0x10`. Mismatches retain fatal diagnostics. After the sixth check the kernel halts in Ring 0.

| Operation | Fault EIP | #GP code | Resume EIP |
|---|---|---|---|
| `hlt` | `0x0040000E` | 0 | `0x00400011` |
| `cli` | `0x00400011` | 0 | `0x00400014` |
| `sti` | `0x00400014` | 0 | `0x00400017` |
| `mov eax, cr3` | `0x00400017` | 0 | `0x0040001C` |
| `in al, 0x64` | `0x0040001C` | 0 | `0x00400020` |
| `mov ds, dx` | `0x00400024` | `0x10` | — |

GRUB boots in QEMU at 32, 64 and 128 MiB printed `[RING3 TEST] #GP passed: 6/6`. In GDB set `thbreak *idt_stub_gp` before each fault and inspect `x/6wx $esp` at entry. All six hardware frames began 24 bytes below the boot stack top. For the first five returns set `thbreak` at the resume address and verify CS = `0x1B`, ESP = `0xC0000000`. Testing #PF and IRQ0 from Ring 3 remains separate work.

### 15.2.4.2. Page protection from Ring 3

The 15.2.4.2 `make -B RING3_TESTS=1` build used a 60-byte [NASM program](../src/arch/i386/cpu/user_code_test.asm). After the sixth #GP the kernel resumes at `0x00400028`. [ring3_handle_fault()](../src/kernel/tests/ring3_test.c) places the next memory probe address in saved EDI. POPAD restores it before IRETD. Reads use `mov edx, [edi]` and writes use `mov [edi], eax`. Passing kernel addresses to Ring 3 is limited to this test build.

The [#PF handler](../src/arch/i386/interrupts/idt.c) reads CR2 immediately. Resumption requires matching vector, error code, CR2, EIP, selectors, stack and calculation results. Mismatches retain fatal diagnostics. Error 5 means a protected read, 7 a protected write and 6 a write to an absent page. All three are user accesses.

| Operation | EIP | #PF code | CR2 |
|---|---|---|---|
| Kernel read | `0x00400028` | `0x05` | `0x00100000` |
| Heap block write | `0x0040002C` | `0x07` | `0xC0000008` |
| Code page padding write | `0x00400030` | `0x07` | `0x00400FFC` |
| Guard page write | `0x00400034` | `0x06` | `0xBFFFDFFC` |
| Page directory read | `0x00400038` | `0x05` | `0xFFFFF000` |

The heap address shown is specific to the tested build. Before entry the kernel allocates four bytes via `kmalloc()`, stores `0xA5A5A5A5` and retains this payload until halt. The probe avoids the heap header.

GRUB boots in QEMU at 32, 64 and 128 MiB printed `[RING3 TEST] Passed: 11/11`. In GDB use `thbreak *idt_stub_pf` for each entry and inspect `info registers cr2` and `x/6wx $esp`. All 11 kernel stack pointers were 24 bytes below TSS.ESP0. In 15.2.4.2 the final #PF ended the test in Ring 0.

### 15.2.4.3. Memory integrity and negative tests

In the `make -B RING3_TESTS=1` build, [save_memory_state()](../src/kernel/tests/ring3_test.c) saves both PMM counters, the directory and the identity, code, stack and heap tables before Ring 3 entry. The five page copies occupy 20 KiB of test kernel BSS. After 11 faults, `memory_intact()` compares all 5120 entries including the recursive PDE and guard PTE. Only hardware setting A/D in present entries is allowed. Clearing previously set bits fails the check.

Checks cover the heap control word, all 4096 code bytes including padding and all 8192 user stack bytes. PUSH/POP leaves 30 in the last word and all other words zero. A marker at the Boot stack floor (`_kernel_end`) complements the check of each frame against TSS.ESP0. The active stack changes during exception handling. PMM counters must match their values after program setup.

GRUB boots in QEMU at 32, 64 and 128 MiB printed `[RING3 TEST] Memory integrity: PASS` and `[RING3 TEST] Passed: 11/11`. A separate GDB comparison of the 64 KiB heap at entry to `user_mode_enter` and `cpu_halt` found identical dumps in all three cases.

In 14 separate QEMU runs at 64 MiB, GDB injections prevented final success. Changes affected guest memory or registers only. To reproduce, start a fresh VM with `-S -s` for each injection, use `target remote localhost:1234`, `thbreak *<address or symbol>` and `continue`. Apply one change and use `continue` to reach diagnostics.

| Stop location | One change per run | Result |
|---|---|---|
| First `ring3_handle_fault` | Vector 14 instead of 13 at offset 32 from the frame pointer | Fatal #GP |
| First `idt_stub_gp` | Error 16 at `[ESP]` or EIP `0x00400011` at `[ESP+4]` | Fatal #GP |
| `0x00400028` | `set $edi = 0x00100004` to obtain a different CR2 | Fatal #PF |
| IRETD in `user_mode_enter` | Zero CS at `[ESP+4]` | Fatal #GP from Ring 0 |
| `0x0040000E` | Replace HLT with NOP (`0x90`) | Fatal #UD on the next instruction |
| `memory_intact` | Change the heap marker, code page tail, first user stack word, Boot marker, PMM counter, guard PTE, PDE[2] or U/S in PDE[1023] | `FAIL: memory integrity` |

### 15.2.5.1. First IRQ0 from Ring 3

In the `RING3_TESTS=1` build, after 11 faults and the memory check, the kernel points saved EIP at the two-byte `jmp short user_test_wait_irq` loop at the end of the 62-byte program. It sets IF in saved EFLAGS, records the PIT count and unmasks IRQ0. Live IF remains clear until IRETD. A pending IRQ0 may arrive before the first loop instruction.

After tick processing, EOI and scheduler IRQ exit, `ring3_check_irq0()` checks the test phase, vector 32, user CS, loop EIP, saved IF and a tick increment of one. The test halts in Ring 0. If IRQ0 never arrives, the loop has no timeout.

QEMU boots through GRUB at 32, 64 and 128 MiB printed `[RING3 TEST] IRQ0 from Ring 3: PASS`. In GDB at `thbreak *pic_stub_0`, `x/5wx $esp` showed EIP = `0x0040003C`, CS = `0x1B`, EFLAGS = `0x00010206`, ESP = `0xC0000000`, SS = `0x23`. The command `info registers cs eflags` showed CS = `0x08` and IF = 0. At 64 MiB changing saved EIP with `set {unsigned int}$esp=0x400000` triggered `FAIL: unexpected IRQ0 frame or tick`.

### 15.2.5.2. TSS stack switch on IRQ0

On entry from Ring 3 the CPU loads SS0:ESP0 from the TSS and saves five 32-bit words without an error code. At `pic_stub_0`, increasing addresses hold EIP, CS, EFLAGS, user ESP and SS. The stub adds a dummy zero error code and vector 32. PUSHAD saves another 32 bytes including the pre-PUSHAD ESP pointing to the vector. The C frame therefore starts at ESP0 − 60 and EIP resides at ESP0 − 20.

Only in `RING3_TESTS=1`, `gdt_test_tss()` provides read-only access to the TSS. The NASM function `ring3_test_read_ss()` lies outside the user image and returns live SS in EAX. After CS validation, `irq0_stack_intact()` checks SS and SS0 against `0x10`, ESP0 against `_boot_stack_pointer`, frame placement, the zero error code and saved ESP and SS against `0xC0000000` and `0x23`. The function `user_stack_intact()` rechecks all 8192 user stack bytes.

QEMU boots through GRUB at 32, 64 and 128 MiB printed `[RING3 TEST] IRQ0 stack switch: PASS`. At 64 MiB in GDB at `thbreak *pic_stub_0`, `x/2wx (char*)&tss+4` and `info registers ss esp` showed ESP0 = `0x00155970`, SS0 = SS = `0x10`, ESP = `0x0015595C`. At `thbreak *ring3_check_irq0`, `x/wx $esp+4` showed the frame pointer `0x00155934`. Addresses depend on the build.

Seven separate 64 MiB runs changed one value each in GDB at entry to `ring3_check_irq0` — saved user ESP or SS, the first user stack word, SS0, ESP0, the ESP saved by PUSHAD or the dummy error code. All produced `FAIL: IRQ0 stack switch`. TSS fields were changed after the hardware transition. In 15.2.5.2 the test stopped before return from IRQ0.

### 15.2.5.3. Return from IRQ0 to Ring 3

In the 15.2.5.3 `RING3_TESTS=1` build after 11 checks the kernel sets seven distinct general register values and sets IF and DF in the return frame. In the 83-byte program, `jmp dword [esp-8]` at `0x0040003C` initially targets itself. After the first tick `ring3_check_irq0()` masks IRQ0, copies the frame into static storage before kernel stack reuse and changes only the jump target on the user stack to `0x00400040`. Saved EIP stays unchanged.

ASM pops the segment registers, restores general registers with POPAD and skips the vector and dummy error code. IRETD restores EIP, CS, EFLAGS and, on return to Ring 3, ESP and SS. In particular DF is set again after CLD in the handler. User code stores DS, ES, FS, GS at ESP offsets −8, −10, −12, −14 without changing flags and triggers #GP(0) with HLT at `0x00400050`.

Only in phase `WAIT_RETURN` does the kernel accept this final #GP separately from the 11 checks. It checks the HLT address, selectors, user ESP, seven registers, tick count and EFLAGS except RF, which the CPU may set in the saved flags on a fault. Success prints `[RING3 TEST] IRQ0 return to Ring 3: PASS` and halts.

QEMU boots through GRUB at 32, 64 and 128 MiB passed with and without GDB. In GDB stop at `thbreak *pic_stub_0`, run `x/5wx $esp`, then `thbreak *0x0040003C`, `continue` and `info registers`. At 64 MiB after return CS = `0x1B`, ESP = `0xC0000000`, SS, DS, ES, FS, GS = `0x23`, EFLAGS = `0x00010606`. Seven separate changes after return (EAX, EBP, DF, IF, FS, EIP skipping the selector stores, ESP) produced `FAIL: IRQ0 return context`.

### 15.2.5.4. Checking 1000 IRQ0 returns

In the current `RING3_TESTS=1` build, [ring3_check_irq0()](../src/kernel/tests/ring3_test.c) masks IRQ0 and changes the jump target only at tick 1000. The next entry from Ring 3 confirms each of the first 999 returns. The final HLT #GP confirms the last return. The test does not require an instruction to execute between consecutive IRQ0 entries. There is no timeout.

Before enabling IRQ0 the kernel saves a reference context. Each entry checks the PIT count increase since the start of the run (unsigned subtraction), vector, EIP, CS, seven registers, EFLAGS except RF, TSS, frame placement, user ESP and SS, all 8192 user stack bytes and the Boot stack marker. The function `irq_segments_intact()` reads the low 16 bits of the DS, ES, FS, GS slots saved by [interrupt_dispatch](../src/arch/i386/interrupts/idt_entry.asm) at 4, 8, 12 and 16 bytes below the PUSHAD frame.

Before the run and after the final #GP, `memory_intact()` checks the directory and four page tables, PMM counters, markers, code page, user stack and all 64 KiB of heap. The heap snapshot adds 64 KiB to the test build BSS. After return, four selector stores are expected at ESP offsets −8, −10, −12, −14. The high 16 bits of the jump target and the result 30 remain intact.

QEMU boots through GRUB at 32, 64 and 128 MiB printed `[RING3 TEST] IRQ0 memory integrity: PASS` and `[RING3 TEST] IRQ0 returns: 1000/1000`. For GDB run QEMU with `-m 64 -icount shift=8,sleep=off -kernel build/ring3-tests/houston.elf -S -s`. In a fresh GDB session with this ELF run `target remote :1234`, `thbreak *pic_stub_0`, `ignore 1 499`, `continue`. At entry 500, `p/d *(unsigned int*)&irq_count` gives 499. At `cpu_halt` in a successful run both `irq_count` and `tick_count` equal 1000.

Nine separate runs at entry 500 changed EAX, DF in saved EFLAGS (`set {unsigned int}($esp+8) &= ~0x400`), FS, the first user stack word, the PIT counter, the last heap byte, the last code page byte, the PMM used frame count or the guard PTE. The first five changes were caught at that entry and the remaining four during the final memory check. None printed `1000/1000`.

<a id="ring3-regression"></a>

### 15.2.6. Regression checks and section 15.2 acceptance

All six configurations built without warnings. For each configuration `readelf -h` confirmed ELF32 for Intel 80386 and `grub-file --is-x86-multiboot` confirmed Multiboot 1. Each ELF had a separate ISO built with `grub-mkrescue`. All 18 QEMU boots through GRUB passed at 32, 64 and 128 MiB. Results were checked in VGA text memory.

| Command | Result at each RAM size |
|---|---|
| `make -B` | `Houston>`, PS/2 input, increasing PIT counter, one free heap block with 65528 payload bytes |
| `make -B VMM_TESTS=1` | VMM 9/9, frame leak 0, stack creation rollback 5/5, `[STACK TEST] SUCCESS` |
| `make -B HEAP_TESTS=1` | 13/13, frame leak 0 |
| `make -B THREAD_LIST_TESTS=1` | `[thread list] PASS` |
| `make -B THREAD_TESTS=1` | `[thread] PASS`, including preemption, Idle wakeup and worker reclamation |
| `make -B RING3_TESTS=1` | 11/11, memory checks before and after IRQ0, 1000/1000 returns |

The standard build received `help`, two calls to `ticks`, `mem`, `clear`, the unknown command `bad` and another `ticks` through QEMU monitor `sendkey`. At 64 MiB the counter increased from 234 to 297 and then 515. Exact values depend on input timing. The output of `nm build/houston.elf` contained no test entry points or VMM wrappers.

Thread tests used `-icount shift=8,sleep=off`. Two additional runs at each RAM size used `-kernel build/thread-tests/houston.elf` with one GDB flag set at entry to `thread_run_tests` per run — `set *(char*)&exit_stress = 1` or `set *(char*)&lifecycle_stress = 1`. Both 1000 automatic reclaims without Idle and 1000 last-worker reclaims by Idle passed. After 1000 lifecycle rounds, `lifecycle_finished = 2000` with stable heap and PMM state.

In four separate standard ISO boots at 64 MiB, GDB temporarily replaced the first instructions of `shell_run` in guest memory with division by zero, UD2, loading a null SS or a read from `0x80000000`. Each run halted with the expected Ring 0 diagnostic — #DE (0), #UD (6), #GP (13), #PF (14). The #PF address matched and the error code was 0.

Section 15.2 is complete. Coverage includes one built-in Ring 3 program. System calls, arbitrary ELF loading and switching between user processes are outside this check.

<a id="syscall-abi"></a>

### 15.3.1. Minimal i386 syscall ABI

**Status.** This defines the contract between Ring 3 code and the kernel. The kernel implements [`SYS_WRITE`](#sys-write). The entry mechanism is specified in [step 15.3.2](#syscall-entry). The call number selects an operation inside the kernel independently of the entry mechanism. This ABI is specific to Houston.

#### Registers

Each argument occupies 32 bits. No additional arguments are passed on the user stack.

| Register | On entry | On success or error |
|---|---|---|
| `EAX` | Call number, `uint32_t` | Result, `int32_t` |
| `EBX` | Argument 1 | Preserved |
| `ECX` | Argument 2 | Preserved |
| `EDX` | Argument 3 | Preserved |

Unused arguments are ignored. The kernel preserves ESI, EDI, EBP, user ESP, SS, CS, DS, ES, FS, GS and resumes at the instruction following the call. Ordinary execution without debugging preserves arithmetic flags, DF and IF. The sign of EAX indicates an error. User code can execute `test eax, eax` followed by `js error`. There is no separate errno.

With the existing [interrupt frame](../include/arch/i386/idt.h), C reads saved EAX, EBX, ECX, EDX at byte offsets 28, 16, 24, 20 from the frame base. The result goes into `frame->eax` as the 32-bit representation of the signed value. On the [common return path](../src/arch/i386/interrupts/idt_entry.asm), POPAD loads EAX from the frame, overwriting any value left in the register by C. IRETD restores the user context. The kernel uses cdecl internally when ASM calls C.

#### First call and validation order

`SYS_WRITE = 1` sends a byte range to the console. EBX holds linear address `buf`, ECX holds byte count `len`, and EDX is ignored. The limit `SYS_WRITE_MAX = 256` keeps the work per call small. A buffer may cross a page boundary.

| Condition in evaluation order | EAX result |
|---|---|
| Unknown number, including 0 | `-1` (`0xFFFFFFFF`) |
| `len == 0` at any address | `0`, no memory access |
| `len > 256` using unsigned comparison | `-2` (`0xFFFFFFFE`) |
| Invalid range or inaccessible page | `-3` (`0xFFFFFFFD`) |
| Valid buffer | `len` |

For nonzero lengths require `0x00400000 <= buf < 0xC0000000` first and then `len <= 0xC0000000 - buf`. The lower bound excludes the first 4 MiB of identity mapping. The upper bound is [PAGING_USER_END](../include/arch/i386/paging.h). Subtraction after checking the address avoids overflowing the range end. Every covered page requires P and U/S in both PDE and PTE and PS = 0 in the PDE. Read-only pages are valid. Complete all checks before the first output byte. Errors produce no output.

Pass valid bytes in order to [vga_putchar](../src/drivers/video/vga.c), including zero bytes. The console handles control characters. Length is explicit and a percent sign has no formatting role. The result counts bytes, not cursor positions.

#### Verification criteria

With the Ring 3 test mappings, `(0xBFFFFFFF, 1)` should return `1` and `(0xBFFFFFFF, 2)` should return `-3`. With the second page absent, `(0x00400FFF, 2)` should return `-3` without partial output. The pair `(0xFFFFFFFF, 0)` returns `0` and `(0xFFFFFFFF, 257)` returns `-2`. An unknown number with the same arguments returns `-1`. Check registers and continued execution in Ring 3 for each outcome.

<a id="syscall-entry"></a>

### 15.3.2. Kernel entry through INT 0x80

**Decision.** Houston uses `int 0x80` (bytes `CD 80`) for i386 protected mode. Vector 128 selects the common kernel entry and EAX selects an operation under the [Houston ABI](#syscall-abi). For example, `SYS_WRITE` takes `1` in EAX. Step 15.3.3 installs the gate.

In the [IDT](../src/arch/i386/interrupts/idt.c), vectors 0–31 are reserved for CPU exceptions and 32–47 serve the PIC. The design assigns `IDT[128]` a 32-bit interrupt gate targeting a dedicated NASM entry point. The attribute byte `0xEE = 0x80 | (3 << 5) | 0x0E` specifies P = 1, DPL = 3, reserved bit 4 clear and type 14. Selector `0x08` references the kernel code segment with DPL = 0.

For software INT the CPU requires CPL ≤ gate DPL. This permits calls from Ring 3 and the target segment determines the transition to Ring 0. The gate also admits Ring 0 callers. Dispatch must check saved CS before reading user ESP and SS, which exist only on a privilege change. Hardware IRQs bypass the gate DPL check. Software INT works with IF = 0, bypasses the PIC and requires no EOI.

1. On entry from Ring 3 the CPU loads SS0:ESP0 from the TSS and saves old SS, ESP, EFLAGS, CS and the address following INT. The hardware frame occupies 20 bytes without an error code. Do not manually add 2 to saved EIP.
2. An interrupt gate clears live IF after saving flags. A trap gate would leave live IF unchanged. For a short handler the design avoids nested maskable IRQs. Waiting for PIT ticks with IF clear would stall the handler.
3. The stub adds a zero error code and vector 128, saves registers with PUSHAD and enters [interrupt_dispatch](../src/arch/i386/interrupts/idt_entry.asm) with the C handler address in EAX. The common path saves segments, loads kernel data segments and executes CLD. The C frame occupies 60 bytes excluding separate segment slots.
4. The handler writes the result to `frame->eax`. After register restoration IRETD resumes Ring 3 with the original IF.

**Pre-implementation check.** In QEMU at 64 MiB a dump of all 256 entries at `user_mode_enter` showed active vectors 0, 6, 13, 14 and 32–47. GDB command `x/8bx (char*)&idt+1024` showed eight zero bytes. In two separate runs at `thbreak *0x00400000`, replacing the first instruction with `set {unsigned short}0x00400000=0x20cd` or `set {unsigned short}0x00400000=0x80cd` triggered `#GP(0x102)` and `#GP(0x402)` respectively. At entry to `idt_stub_gp`, `x/6wx $esp` showed error code `(vector << 3) | 2` referencing the IDT and EIP = `0x00400000`. Once installed, the gate should allow `int 0x80` to return to `0x00400002` while `int 0x20` from Ring 3 should still raise #GP.

<a id="syscall-dispatch"></a>

### 15.3.3. Syscall dispatcher

In both builds, `idt_init()` installs gate `0x80`. The `idt_stub_syscall` stub passes the common frame to `syscall_dispatch(struct interrupt_frame *frame)`. At step 15.3.3, before the first operation was registered, every number yielded `EAX = -1`. The dispatcher uses only the saved registers for routing and skips the optional ESP/SS fields, so the common frame suffices even for Ring 0 entry.

Verified in QEMU with 64 MiB. The standard build reached `Houston>`. To repeat the test, run `make RING3_TESTS=1` and `qemu-system-i386 -m 64M -kernel build/ring3-tests/houston.elf`. After 11/11 protection checks and 1000/1000 IRQ0 returns, the test resumes Ring 3 at `int 0x80` with EAX = 0. The next `int 0x20` raises the expected `#GP(0x102)`. Its frame verifies EIP, CS, ESP, SS, the result, the other general-purpose registers and EFLAGS excluding RF. The final message is `INT 0x80 return and INT 0x20 denial: PASS`.

<a id="sys-write"></a>

### 15.3.4. Output via SYS_WRITE

The [dispatcher](../src/arch/i386/interrupts/idt.c) checks the privilege level in saved CS. Only call 1 from Ring 3 reaches `sys_write(EBX, ECX)`. Other numbers and Ring 0 entry return `-1`. After the [ABI](#syscall-abi) length checks, the function calls [paging_user_readable](../src/arch/i386/memory/paging.c) for the entire nonempty range. The PDE U/S check complements the P and PS checks in `paging_get_table()`. Each PTE needs P and U/S. Write permission is unnecessary.

Byte output starts only after successful validation. Mappings remain stable between validation and access under current kernel constraints. There is one CPU, IF is clear and the handler never switches tasks. Concurrent mapping changes would require protection against remapping during reads.

QEMU with 64 MiB using the commands in [15.3.3](#syscall-dispatch) reported `Syscalls: 14/14`. The [test](../src/kernel/tests/ring3_test.c) repeats the INT pair for each test case. Errors and zero length must leave the cursor unchanged. Successful calls check the cursor and VGA bytes accounting for scrolling. Cases include the last stack byte, 256 bytes spanning both stack pages with a `%` and a zero byte, and `Hello from Ring 3!` from the read-only code page. All 11/11 protection checks and 1000/1000 IRQ0 returns passed. The standard build reached `Houston>`.

<a id="stage15-acceptance"></a>

### 15.4. Ring 3, TSS and syscall acceptance

Stage 15 is complete. All six builds from [15.2.6](#ring3-regression) were repeated with `make -B` without warnings. Each ELF passed `readelf -h` (ELF32, Intel 80386) and `grub-file --is-x86-multiboot`. Each configuration had a separate ISO built by `grub-mkrescue` with `boot/grub.cfg`. All 18 GRUB 2 boots in QEMU at 32, 64 and 128 MiB passed. Thread tests used `-icount shift=8,sleep=off`.

| Build | Result at each RAM size |
|---|---|
| Standard | The shell handled `help`, `ticks` twice, `mem`, `clear`, `bad` and `ticks`. The counter increased. The heap had one free block with 65528 payload bytes. |
| `VMM_TESTS=1` | 9/9, frame leak 0, stack creation rollback 5/5 |
| `HEAP_TESTS=1` | 13/13, frame leak 0 |
| `THREAD_LIST_TESTS=1` | `[thread list] PASS` |
| `THREAD_TESTS=1` | `[thread] PASS`, including preemption, Idle wakeup and thread reclamation |
| `RING3_TESTS=1` | 11/11 faults, both memory checks, 1000/1000 IRQ0 returns, 14/14 syscall cases, INT 0x20 denied |

#### GDB checks at 64 MiB

Only guest memory and registers changed in separate boots. In the test build, bytes `CD 80` replaced the first instruction at `0x00400000` in Ring 3. Registers were set to EAX = 1, EBX = `0xBFFFEFFF`, ECX = 2 and EFLAGS = `0x602`. The bytes `AB` straddled the stack page boundary.

The GDT held code and data segments for both levels and a busy TSS with TR = `0x28`. IDT[128] had attributes `0xEE` and selector `0x08`. The CPU loaded SS0:ESP0 = `0x10:0x001659D0` from the TSS. At `idt_stub_syscall` entry ESP was `0x001659BC`. The command `x/5wx $esp` showed EIP = `0x00400002`, CS = `0x1B`, EFLAGS = `0x602`, ESP = `0xC0000000`, SS = `0x23`. Live flags were `0x402` after the CPU cleared IF. The stub cleared DF with CLD before C. IRETD restored user CS, SS, ESP and EFLAGS. Kernel stack addresses are specific to this build.

1. The control run returned EAX = 2. Only `AB` appeared in VGA memory.
2. Two other runs cleared only U/S at stub entry in the PDE at `0xFFFFFBFC` or the second page's PTE at `0xFFEFFFFC`. After reloading CR3 both calls returned `-3`. All 4000 VGA bytes stayed unchanged, including the first character position.
3. In the standard build, replacing the start of `shell_run` with `CD 80` using the same arguments returned `-1` with unchanged VGA memory. At CPL = 0 the CPU saved 12 bytes without switching stacks. ESP was restored and EIP advanced by 2.

These checks cover one built-in program and a shared address space. Isolation between separate processes is outside this stage.

## 16. RAMFS

<a id="ramfs-file"></a>

### 16.1.1. File structure

[ramfs.h](../include/kernel/ramfs.h) defines `struct ramfs_file`. On i386 it occupies 44 bytes excluding the file contents.

| Field | Byte offset | Bytes | Purpose |
|---|---:|---:|---|
| `name` | 0 | 32 | Up to 31 name bytes (`RAMFS_NAME_MAX`) and a trailing NUL |
| `data` | 32 | 4 | Pointer to the buffer owned by the file |
| `size` | 36 | 4 | Number of bytes of file contents |
| `capacity` | 40 | 4 | Allocated buffer size in bytes |

A new empty file needs no buffer:

```c
struct ramfs_file file = { .name = "hello.txt" };
```

C initializes the remaining fields to `data = NULL` and `size = capacity = 0`. The invariant is `size <= capacity`. The pointer `data` is `NULL` exactly when `capacity == 0`. The first `size` bytes hold the contents and may include zero bytes. For example, with `size = 5` and `capacity = 16`, the remaining 11 bytes are outside the file contents.

This step defines only the structure. See [file creation](#ramfs-create-file). A separate compilation with `i686-elf-gcc -std=gnu99 -m32 -ffreestanding` verified the size and offsets using `_Static_assert`, `sizeof` and `offsetof`. After `make -B` the standard kernel reached `Houston>` in QEMU with 64 MiB.

<a id="ramfs-dir"></a>

### 16.1.2. Directory structure

In [ramfs.h](../include/kernel/ramfs.h), `struct ramfs_dir` occupies 140 bytes on i386. A directory stores pointers to separate objects. The capacity of each directory is 16 files (`RAMFS_MAX_FILES`) and 8 subdirectories (`RAMFS_MAX_DIRS`).

| Field | Byte offset | Bytes |
|---|---:|---:|
| `name` | 0 | 32 |
| `parent` | 32 | 4 |
| `files` | 36 | 64 |
| `dirs` | 100 | 32 |
| `file_count` | 132 | 4 |
| `dir_count` | 136 | 4 |

```c
struct ramfs_dir root = { .name = "/" };
```

Only the root has `parent == NULL`. Each directory owns its immediate files and subdirectories. The non-owning `parent` link supports upward traversal. Each child belongs to one directory. Subdirectory links must be acyclic. Names are unique across all files and subdirectories in the same directory.

The first `file_count` entries of `files` and the first `dir_count` entries of `dirs` hold valid pointers. All remaining entries are `NULL`. Each count is bounded by the capacity of its array. Future RAMFS operations must enforce these rules.

A separate `i686-elf-gcc` test verified sizes and offsets with `_Static_assert`, `sizeof` and `offsetof`. For the global object above, `i686-elf-objcopy -O binary -j .data root.o root.bin` produced byte `0x2F` followed by 139 zero bytes. After `make -B` the kernel reached `Houston>` in QEMU with 64 MiB. See [root initialization](#ramfs-root).

<a id="ramfs-limits"></a>

### 16.1.3. RAMFS limits

[ramfs.h](../include/kernel/ramfs.h) defines limits for future operations. See [name validation](#ramfs-name). See also [memory accounting](#ramfs-memory).

**Names.** A name occupies 1 to 31 bytes (`RAMFS_NAME_MAX`) excluding the trailing NUL. Only ASCII `A-Z`, `a-z`, `0-9`, `_`, `-` and `.` are allowed. The names `.` and `..` are reserved. The name `.config` is valid. Comparisons are case-sensitive. Files and subdirectories share a namespace within each directory. Reject duplicates and invalid names without truncation.

**Directories and paths.** Only the root has the name `/` and depth 0. Each directory holds up to 16 files and 8 subdirectories. A directory at depth 8 (`RAMFS_MAX_DEPTH`) may contain files but cannot have subdirectories. Each component of an absolute file path begins with a `/` separator. Eight directories and a file name take up to `(8 + 1) * (31 + 1) = 288` bytes (`RAMFS_PATH_MAX`). The string needs 289 bytes including the trailing NUL.

**Files and memory.** File size is limited to 4096 bytes (`RAMFS_FILE_MAX_SIZE`). Matching the page size does not guarantee page alignment. The `RAMFS_MEMORY_LIMIT` budget is 32768 bytes with no advance reservation. Count all live RAMFS requests to the [heap](../include/kernel/memory/heap.h), including metadata, temporary allocations and the entire `capacity` of each buffer. For example, replacing a buffer counts both buffers until the old one is freed. Block headers and alignment consume additional heap space. Fragmentation or other heap users can cause `kmalloc()` to return `NULL` even within the budget.

**Errors.** On a limit violation or allocation failure, report an error, release temporary resources and preserve the original contents, pointers and counters. Partially created objects must never appear in the directory.

**Verification.** A separate compilation with `i686-elf-gcc` and `_Static_assert` verified the path size including NUL, overflow of the limit by one additional byte, the budget of half the 64 KiB heap and file and directory sizes (44 and 140 bytes). After `make -B` the kernel reached `Houston>` in QEMU with 64 MiB.

<a id="ramfs-root"></a>

### 16.1.4.1. RAMFS root initialization

In the standard build [kernel_main](../src/kernel/core/main.c) calls `bool ramfs_init(void)` after `thread_init()` and before `keyboard_init()`. Failure halts boot. The [RAMFS tests](#ramfs-tests) link [ramfs.c](../src/kernel/ramfs.c) and initialize the root inside the suite.

The root and readiness flag have static storage duration and reside in `.bss`. The loader zeroes this region when loading the ELF. The first call only needs to write `/` to `root.name[0]` and set the flag. The next byte is already zero, all pointers are `NULL` and both counts are zero. The first call returns `true`. Subsequent calls return `false` without changing state.

The function `struct ramfs_dir *ramfs_get_root(void)` returns `NULL` before initialization and a stable root address afterwards. Never pass the root to `kfree()`. Its 140 bytes do not count against the RAMFS dynamic allocation budget.

**Verification.** In QEMU with 64 MiB and GRUB 2, GDB verified the pre-initialization result, all 140 root bytes and preservation of the address and a marker in `name[31]` across a repeated call. Both 65536-byte heap snapshots matched. On a normal boot after `[RAMFS] Root directory ready`, the shell command `mem` reported 0 used and 65528 free payload bytes.

<a id="ramfs-name"></a>

### 16.1.4.2. RAMFS name validation

The function [`bool ramfs_name_valid(const char *name)`](../src/kernel/ramfs.c) checks one component against the [RAMFS rules](#ramfs-limits). It returns `false` for `NULL`, an empty string, `.`, `..`, a forbidden character or no NUL within the first 32 bytes. Both `.config` and `...` are valid. A `/` is forbidden even at the start. The root is initialized separately. Path parsing and duplicate lookup are outside this check.

The function works before RAMFS initialization, allocates no memory and leaves the string unchanged. The loop reads bytes as `unsigned char` through the first NUL, up to index `RAMFS_NAME_MAX` inclusive. The caller must guarantee that this range is readable. Never pass an unchecked Ring 3 pointer.

**Verification.** GDB ran 530 checks in QEMU at 64 MiB before executing `ramfs_init()`. The 18 basic cases were supplemented with all 256 byte values individually and between the letters `a` and `b`. An embedded NUL terminates the name, so it yields the valid name `a` in the second set. Buffers ended immediately before the unmapped page at `0x00400000`. The function accepted 31 letters followed by NUL and rejected 32 letters without NUL. All results matched expectations and the buffers stayed unchanged. Boot continued to `shell_run()`.

<a id="ramfs-lookup"></a>

### 16.1.4.3. RAMFS directory entry lookup

The [interface](../include/kernel/ramfs.h) and [implementation](../src/kernel/ramfs.c) operate on one directory and one name. Lookup never follows the parent link or descends into child directories.

```c
struct ramfs_file *ramfs_find_file(const struct ramfs_dir *dir, const char *name);
struct ramfs_dir *ramfs_find_dir(const struct ramfs_dir *dir, const char *name);
bool ramfs_entry_exists(const struct ramfs_dir *dir, const char *name);
```

After [name validation](#ramfs-name), lookup scans the active portion of the corresponding array. The [strncmp implementation](../src/lib/string.c) compares up to 32 bytes including the terminator and respects case. Thus `file`, `file.txt` and `File` are distinct. The directory retains ownership of the returned object. Lookup assumes the [directory invariants](#ramfs-dir), including correct counts and valid pointers.

The function `ramfs_entry_exists()` searches files first. If no file matches, it searches subdirectories. This takes at most 16 + 8 = 24 name comparisons. For a null directory pointer, an invalid name or a missing entry, the lookup functions return `NULL` and the existence check returns `false`. Creation must validate the directory and name separately.

**Verification.** GDB ran 47 cases for each of the three functions in QEMU at 64 MiB, yielding 141/141. Cases covered the empty root, every slot of a full directory, lookup inside a separate subdirectory, missing names, prefixes, case, lengths of 31 and 32 bytes and invalid arguments. Snapshots confirmed that the inputs, root and 65536 heap bytes remained unchanged. Boot continued to `shell_run()`.

<a id="ramfs-memory"></a>

### 16.1.4.4. RAMFS memory accounting

The function [`size_t ramfs_memory_used(void)`](../include/kernel/ramfs.h) returns the sum of requested bytes for live RAMFS allocations. It excludes the static root, heap headers and alignment padding. The `memory_used` counter starts at zero. The 32768-byte budget reserves no space in advance.

Both private functions in [ramfs.c](../src/kernel/ramfs.c) require IRQs disabled outside interrupt handlers under the [heap contract](../include/kernel/memory/heap.h).

- `ramfs_alloc(size_t size)` returns `NULL` for zero size, an over-limit counter or a request exceeding the remaining `RAMFS_MEMORY_LIMIT - memory_used`. Checking before addition prevents overflow. Only a successful `kmalloc()` increases the counter.
- `ramfs_free(void *ptr, size_t size)` ignores `NULL`, zero size and sizes exceeding current usage. Otherwise it calls `kfree()` and subtracts the original request size. Pass `capacity` for a buffer. The caller must provide a live RAMFS pointer and the exact size. Since `kfree()` returns no status, an incorrect size within the counter or a rejected free can invalidate accounting.

**Verification.** GDB in QEMU at 64 MiB before `keyboard_init()` with IF = 0 checked sizes 0, 1, 32768, 32769 and `SIZE_MAX`, subtraction underflow protection and rejection with an over-limit counter. A 1-byte request used 8 bytes of heap payload. Requests of 44, 4096 and 140 bytes accounted for 4280 bytes. With the heap exhausted, a 1-byte request returned `NULL` with zero RAMFS usage. After 256 cycles the counter was zero and the heap had one free block with 65528 payload bytes. Boot continued to `shell_run()`.

<a id="ramfs-create-file"></a>

### 16.1.4.5. Empty file creation

The [interface](../include/kernel/ramfs.h) and [implementation](../src/kernel/ramfs.c) take a live directory and one readable name. Call with IF = 0 outside interrupt handlers.

```c
enum ramfs_result ramfs_create_file(struct ramfs_dir *dir, const char *name);
```

| Result in check order | Condition |
|---|---|
| `RAMFS_ERR_INVALID_ARGUMENT` | RAMFS is uninitialized or either argument is `NULL` |
| `RAMFS_ERR_INVALID_NAME` | The [name rules](#ramfs-name) are violated |
| `RAMFS_ERR_EXISTS` | A file or subdirectory owns the name, even in a full directory |
| `RAMFS_ERR_DIR_FULL` | All 16 file slots are occupied |
| `RAMFS_ERR_NO_MEMORY` | The RAMFS budget or heap cannot satisfy the request |
| `RAMFS_OK` | The directory now contains the file |

After allocating 44 bytes the function zeroes the fields and copies the validated name including its terminator. The empty file has `data = NULL` and `size = capacity = 0`. Only after initialization does the function store the pointer in `files[file_count]` and increment the count. The directory takes ownership. Allocation failure leaves nothing to release.

**Verification.** GDB in QEMU at 64 MiB verified 31 cases. The 16 files included `hello.txt`, `HELLO.txt` and a 31-byte name. Each creation checked all file fields and lookups. Usage reached 704 bytes. Across all 15 rejections, including a subdirectory conflict, a 17th file and separate budget and heap exhaustion, the root, test data and full heap snapshots and the RAMFS counter remained unchanged.

<a id="ramfs-tests"></a>

### 16.1.4.6. File creation integration tests

Run `make run RAMFS_TESTS=1` to boot a separate build through GRUB 2. After `thread_init()` with IF = 0, [ramfs_run_tests()](../src/kernel/tests/ramfs_test.c) calls `ramfs_init()` itself. The kernel halts when the suite returns. The first failure reports the group number, source line and condition. This build skips the keyboard and shell.

Groups 1–5 check initialization, the root, name rules and boundaries, and empty directory lookup. Groups 6–11 check creation, metadata, duplicates, case sensitivity, a temporary subdirectory collision and invalid arguments. Groups 12–16 cover the budget, heap failure, directory capacity, object integrity and rejection of repeated initialization.

- The test calls `ramfs_test_alloc()` to consume the remaining budget. Creation returns `RAMFS_ERR_NO_MEMORY` without calling `kmalloc()`. Then `ramfs_test_free()` releases the temporary buffer.
- The GNU ld option `--wrap=kmalloc` routes requests to `__wrap_kmalloc()`. With budget available the test rejects one request. Other requests go to `__real_kmalloc()`. The next creation attempt with the same name succeeds. The standard ELF contains neither the wrapper nor the test interfaces.

**16.1.4 acceptance.** QEMU boots through GRUB 2 at 32, 64 and 128 MiB reported `Passed: 16/16`, `Frame leak: 0` and `SUCCESS`. The root holds 16 files until the kernel halts. RAMFS accounts for 704 bytes (16 × 44), while aligned heap payload occupies 768 bytes (16 × 48). Testing full reclamation awaits deletion support. In a separate 64 MiB run, GDB command `set *(unsigned char*)&fail_next=1` at entry to `ramfs_run_tests` produced the expected `FAIL group 6` and a halt without `SUCCESS`.

All seven builds passed `grub-file --is-x86-multiboot`. Make rejected each of the five combinations of RAMFS with another test configuration. In the standard build at 64 MiB the shell command `mem` reported 0 used and 65528 free payload bytes.

<a id="ramfs-read"></a>

### 16.1.5. Reading a RAMFS file

The [declaration](../include/kernel/ramfs.h) and [implementation](../src/kernel/ramfs.c) use an explicit byte offset from the beginning of the file. The file stores no read cursor.

```c
enum ramfs_result ramfs_read_file(const struct ramfs_file *file, size_t offset,
                                 void *buffer, size_t count, size_t *bytes_read);
```

- If `bytes_read == NULL`, the function returns `RAMFS_ERR_INVALID_ARGUMENT`. Otherwise it first clears `*bytes_read`. A missing file or `buffer == NULL` for a nonzero request gives the same error, even at EOF.
- For valid arguments, `count == 0` or `offset >= file->size` yields `RAMFS_OK` with zero bytes read. This also handles an empty file without a buffer.
- Otherwise `memcpy()` copies `min(count, file->size - offset)` bytes. Subtraction follows the offset check. The sum `offset + count` could overflow. The function stores the actual length in `*bytes_read` and returns `RAMFS_OK`. Embedded zeros are copied and no terminator is appended.

The kernel caller must keep the file stable and its data readable. The destination must hold the copied bytes. The destination and result counter must be writable and disjoint from each other, the metadata and the file buffer. This function does not validate Ring 3 pointers.

**Verification.** [Groups 17–21](../src/kernel/tests/ramfs_test.c) use an empty root file and a separate sample containing 5 data bytes in a 7-byte buffer. At offset 3 a request for `SIZE_MAX` returned 2 bytes. Checks covered EOF, invalid arguments, zero length, full and partial reads with `0x00` and `0xFF`, guard bytes, source integrity and absence of allocations. QEMU boots through GRUB 2 at 32, 64 and 128 MiB reported `Passed: 21/21`, `Memory used: 704 bytes` and `Frame leak: 0`. The standard build reached `Houston>` at 64 MiB.

<a id="ramfs-write"></a>

### 16.1.6.1. RAMFS file write contract

[ramfs.h](../include/kernel/ramfs.h) declares the interface. See the [implementation and verification](#ramfs-write-data) in 16.1.6.3.

```c
enum ramfs_result ramfs_write_file(struct ramfs_file *file, size_t offset,
                                  const void *buffer, size_t count, size_t *bytes_written);
```

Kernel callers run with IF = 0 outside interrupt handlers. The file must be live. The source must be readable and the result counter writable. They must be disjoint from each other, the metadata and the file buffer.

**Validation order**

1. If `bytes_written` is present, set `*bytes_written = 0`. If `file` or `bytes_written` is `NULL`, or the source is `NULL` for a nonzero length, return `RAMFS_ERR_INVALID_ARGUMENT`.
2. For `count == 0`, return `RAMFS_OK` without changing the file at any offset, including `SIZE_MAX`.
3. For nonzero writes check `offset > RAMFS_FILE_MAX_SIZE` first, then `count > RAMFS_FILE_MAX_SIZE - offset`. If either holds, return `RAMFS_ERR_FILE_TOO_LARGE`. Compute `end = offset + count` only after these checks. One byte at offset 4095 fits, while one byte at offset 4096 exceeds the limit.
4. If `end > capacity`, grow the buffer. Return `RAMFS_ERR_NO_MEMORY` on insufficient budget or heap allocation failure.

**Buffer growth.** An empty file starts without a buffer. For the first nonzero write start at 16 bytes (`RAMFS_INITIAL_CAPACITY`) and double until the required capacity is reached, up to 4096 bytes. For later growth start at the current capacity. Reuse a sufficient buffer. To replace it, allocate the new buffer first, copy the first `size` bytes of existing contents, update the pointer and capacity, then free the old buffer using its original capacity. Both buffers count against the [RAMFS budget](#ramfs-memory) until release.

**Result.** An overwrite preserves bytes outside the written range. Writing at EOF appends data. Writing beyond EOF fills the gap with zeros. For example, writing `XY` at offset 6 in `ABC` produces 8 bytes `41 42 43 00 00 00 58 59`. After a nonzero write the new size is `max(old_size, end)`. Neither size nor capacity shrinks. Success means `RAMFS_OK` and `*bytes_written = count`. On error the contents, size, capacity, pointer and RAMFS usage remain unchanged. Partial writes are unsupported.

**Contract verification.** The cross-compiler checked the signature, error codes, structure sizes and 8 capacity doublings. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the test build passed 21/21 creation and read groups. See the [write tests](#ramfs-write-tests) in 16.1.6.4.

<a id="ramfs-growth"></a>

### 16.1.6.2. File buffer growth

The private [ramfs_ensure_capacity](../src/kernel/ramfs.c) helper implements the [growth rules](#ramfs-write).

```c
static enum ramfs_result ramfs_ensure_capacity(struct ramfs_file *file, size_t required);
```

The caller supplies a live file and the required total capacity in bytes with IF = 0 outside interrupt handlers. A `NULL` file returns `RAMFS_ERR_INVALID_ARGUMENT`. Requests above 4096 bytes return `RAMFS_ERR_FILE_TOO_LARGE`. Sufficient capacity returns `RAMFS_OK` without changing the pointer or calling the heap.

Growth starts at the current capacity or 16 bytes for the first buffer. Before doubling, the helper checks half the limit. If doubling would exceed the limit, it selects the limit itself. It calls `ramfs_alloc()` once for the final capacity. Failure returns `RAMFS_ERR_NO_MEMORY` and preserves the old buffer. On success a nonempty file copies its first `size` bytes before updating `data` and `capacity`. The helper releases the old buffer through `ramfs_free()` with the original capacity. File size stays unchanged. Spare capacity beyond EOF remains uninitialized. Zero-filling gaps belongs to step 16.1.6.3.

**Verification.** GDB in QEMU through GRUB 2 at 64 MiB verified every growth step from 16 to 4096 bytes, binary data preservation and requests of 0, 4097 and `SIZE_MAX`. Growth from 16 to 32 bytes failed with only 16 budget bytes left. A separate check exhausted the heap. Both failures preserved the heap snapshot and RAMFS counter. After 32 cycles requesting 100 and 4095 bytes and releasing the test objects, one free block remained with 65528 payload bytes. Existing creation and read tests passed 21/21. See the [write tests](#ramfs-write-tests) in 16.1.6.4.

<a id="ramfs-write-data"></a>

### 16.1.6.3. Writing file data

The [ramfs_write_file](../src/kernel/ramfs.c) function implements the [write contract](#ramfs-write). After checking arguments and bounds it calls `ramfs_ensure_capacity(file, end)` before changing the first byte. This preserves existing contents on allocation failure even when a write starts inside the file and extends past EOF.

When `offset > file->size`, `memset()` clears the gap from the old EOF to the write offset. Then `memcpy()` copies exactly `count` bytes. The size increases only when `end > file->size`. The operation returns `RAMFS_OK` and stores the actual byte count in `*bytes_written`.

**GDB verification.** The standard build booted through GRUB 2 in QEMU at 64 MiB. A root file was created before `keyboard_init()` with IF = 0. Each successful nonzero write was checked through `ramfs_read_file()`. Cases covered initial creation of contents, append, overwrite preserving the suffix, binary data, gaps with and without growth, sizes 16, 17 and 4096 bytes, and writing the last byte at offset 4095. Spare capacity was filled with `0xA5` before the gap test without growth.

A zero-length write at offset `SIZE_MAX` left the file unchanged. Checks covered invalid arguments, oversized writes and addition overflow. With size and capacity both 16 bytes, writing 2 bytes at offset 15 required growth. Insufficient budget and separate heap exhaustion each returned `RAMFS_ERR_NO_MEMORY` with 0 bytes written. Root and full heap snapshots and RAMFS usage matched before and after each rejection. The full file accounted for 4140 RAMFS bytes (44 + 4096). Standard boot reached `Houston>`, and existing creation and read tests passed 21/21. See the [write tests](#ramfs-write-tests) in 16.1.6.4.

<a id="ramfs-write-tests"></a>

### 16.1.6.4. Write and read integration tests

Run `make run RAMFS_TESTS=1` for all [36 groups](../src/kernel/tests/ramfs_test.c). After creating 16 files and testing reads independently, `test_writes()` looks up two files through `ramfs_find_file()`. Two static 4096-byte arrays in the test build support data comparisons.

- Groups 22–28 cover first write, append, overwrite with suffix preservation, binary data, zero length, gap filling and buffer reuse. Before writing past EOF the test fills spare capacity with `0xA5`. Reading back the gap must yield zeros.
- Groups 29–31 grow the second file from 16 to 4096 bytes. At each step the test appends one byte past the previous boundary, then fills the remaining capacity. It checks the entire contents after each operation. Each step requires exactly one `kmalloc()` call. Checks include size, capacity, address, heap statistics, budget and free PMM frames.
- Groups 32–36 cover invalid arguments, `SIZE_MAX`, oversized writes, two allocation failures and final directory integrity. Writing 2 bytes at offset 15 in the first file requires a new 32-byte buffer. With 16 budget bytes left the request fails before reaching the heap. With sufficient budget `__wrap_kmalloc()` rejects one request. Both failures return `RAMFS_ERR_NO_MEMORY` and 0 bytes written. Checks cover original data, pointer, size, capacity and RAMFS usage.

**16.1.6 acceptance.** QEMU boots through GRUB 2 at 32, 64 and 128 MiB reported `Passed: 36/36`, `Frame leak: 0` and `SUCCESS`. The root retains 16 files. Two contain data and the other 14 are empty. RAMFS usage is 16 × 44 + 16 + 4096 = 4816 bytes. Aligned heap payload is 16 × 48 + 16 + 4096 = 4880 bytes. Testing full reclamation awaits deletion support.

All seven builds passed `grub-file --is-x86-multiboot`. Inspection with `nm` confirmed that the standard ELF excludes RAMFS test functions, the wrapper and test buffers. At 64 MiB the heap passed 13/13, VMM 9/9 and stack creation rollback 5/5. The standard shell command `mem` reported 0 used and 65528 free payload bytes.

<a id="ramfs-delete"></a>

### 16.1.7.1. File deletion contract

[ramfs.h](../include/kernel/ramfs.h) declares the interface.

```c
enum ramfs_result ramfs_delete_file(struct ramfs_dir *dir, const char *name);
```

Kernel callers run with IF = 0 outside interrupt handlers. They supply a live directory and one readable [name](#ramfs-name). Lookup is case-sensitive and limited to immediate children. All checks precede directory changes.

| Result | Condition |
|---|---|
| `RAMFS_ERR_INVALID_ARGUMENT` | RAMFS is uninitialized or either argument is `NULL` |
| `RAMFS_ERR_INVALID_NAME` | The name is invalid |
| `RAMFS_ERR_IS_DIRECTORY` | The name belongs to a subdirectory |
| `RAMFS_ERR_NOT_FOUND` | The name is absent, including a repeated deletion |
| `RAMFS_OK` | The file was deleted |

**Sequence.** Save the matching file pointer. Shift subsequent pointers in `files` one slot left, decrement `file_count` and set the vacated last slot to `NULL`. For example, deleting `b` from `[a, b, c]` leaves `[a, c, NULL]`. The index of file `c` changes while its structure retains its address. Subdirectories remain unchanged.

Call `ramfs_free(file->data, file->capacity)` first, then `ramfs_free(file, sizeof(*file))`. Reversing this order would require reading freed metadata. A file without a buffer releases only 44 metadata bytes. If a buffer exists, [RAMFS usage](#ramfs-memory) also drops by its entire capacity. Success invalidates all pointers to the deleted file, its fields and its data. A validation error preserves the directory, files and memory usage.

**Verification.** The cross-compiler confirmed the signature, existing values 0–6, new codes `RAMFS_ERR_NOT_FOUND = 7` and `RAMFS_ERR_IS_DIRECTORY = 8`, and structure sizes of 44 and 140 bytes. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the test build passed 36/36 creation, read and write groups. Step 16.1.7.3 added deletion tests.

<a id="ramfs-delete-impl"></a>

### 16.1.7.2. File deletion

In [ramfs.c](../src/kernel/ramfs.c), `ramfs_find_file()` and `ramfs_delete_file()` share `ramfs_find_file_index()`. It returns the file index or `SIZE_MAX`. In the latter case deletion checks for a subdirectory with the same name to select the error code. Deleting the last file skips the shift loop. If it was the only file, `file_count` becomes zero and `files[0]` becomes `NULL`.

**Verification.** `i686-elf-nm` confirmed that both builds contain `ramfs_delete_file`. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the `RAMFS_TESTS=1` build reported `Passed: 36/36`, `Frame leak: 0` and `SUCCESS`. These 36 groups did not call deletion.

<a id="ramfs-delete-tests"></a>

### 16.1.7.3. Deletion and memory reclamation tests

Run `make run RAMFS_TESTS=1` through GRUB 2. The [RAMFS tests](../src/kernel/tests/ramfs_test.c) check rejection before initialization and an attempt to delete a manually supplied subdirectory. Groups 37–43 start with a full root. They cover invalid arguments and names, repeated deletion, surviving file order and addresses, data preservation, name and slot reuse, and deletion of the first, middle, last and only entry.

Each of 64 cycles writes 7 bytes into a 16-byte buffer and deletes the file. After deletion `intact(root, 0)` checks empty slots, zero RAMFS usage, one free heap block with no used bytes and the original PMM free frame count. Frame counts alone cannot detect leaks within the mapped heap.

In QEMU at 32, 64 and 128 MiB the standard build reached `Houston>`. All three test runs reported `Files: 0/16`, `Memory used: 0 bytes`, `Frame leak: 0`, `Passed: 43/43` and `SUCCESS`.

<a id="ramfs-create-dir"></a>

### 16.1.8.1. Subdirectory creation contract

[ramfs.h](../include/kernel/ramfs.h) declares this function.

```c
enum ramfs_result ramfs_create_dir(struct ramfs_dir *parent, const char *name);
```

Call outside interrupt handlers with IF = 0. Supply a live parent in the RAMFS tree and one readable [name](#ramfs-name). The first matching condition determines the result. Errors leave the tree and memory usage unchanged.

| Result | Condition in check order |
|---|---|
| `RAMFS_ERR_INVALID_ARGUMENT` | RAMFS is uninitialized or either argument is NULL |
| `RAMFS_ERR_INVALID_NAME` | Invalid component, including a path containing a slash |
| `RAMFS_ERR_EXISTS` | An immediate file or directory has the same case-sensitive name |
| `RAMFS_ERR_DIR_FULL` | The parent already has 8 subdirectories, independent of its file count |
| `RAMFS_ERR_DEPTH_LIMIT` | The parent is at depth 8 |
| `RAMFS_ERR_NO_MEMORY` | The 32 KiB RAMFS budget or the heap cannot accommodate the directory |
| `RAMFS_OK` | The parent owns a new empty directory |

Count parent links iteratively up to the root (depth 0). A parent at depth 7 can have a child at depth 8. That child may contain files. No stored depth field is needed.

After validation, request `sizeof(struct ramfs_dir)` (140 bytes) via `ramfs_alloc()`. Clear both arrays and counts, copy the name including NUL and set the non-owning parent pointer. Append the initialized child to `parent->dirs` and increment `dir_count`. Look it up with `ramfs_find_dir(parent, name)`.

**Verification.** i686-elf-gcc confirmed the signature, codes 0–8, `RAMFS_ERR_DEPTH_LIMIT = 9` and file and directory sizes of 44 and 140 bytes. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the existing RAMFS tests passed 43/43. Step 16.1.8.3 added directory creation tests.

<a id="ramfs-create-dir-impl"></a>

### 16.1.8.2. Subdirectory creation

In [ramfs.c](../src/kernel/ramfs.c), `ramfs_dir_depth()` follows at most 8 parent links. This bounds the depth check even if links form a cycle. Callers must still supply a live directory. After validation and allocation, `ramfs_create_dir()` uses a C99 compound literal to set `.parent`. All remaining fields receive zero values. The parent receives the child pointer only after the name has been copied.

**Verification.** Both ELF files contain `ramfs_create_dir`. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the test build passed 43/43 groups. A separate temporary build checked creation and lookup at depths 1–8, parent links and counts. Eight directories consumed 1120 bytes of the RAMFS budget. Attempting a ninth level returned `RAMFS_ERR_DEPTH_LIMIT` with unchanged memory usage and child count.

<a id="ramfs-dir-tests"></a>

### 16.1.8.3. Directory creation tests

Run `make run RAMFS_TESTS=1` through GRUB 2. The first [RAMFS test](../src/kernel/tests/ramfs_test.c) checks rejection before initialization. After the root is emptied, groups 44–47 check arguments, initial state, name conflicts and independent directories at `/home/config` and `/system/config`. Groups 48–49 exhaust the RAMFS budget so the new directory request never reaches the heap, then simulate one failed `kmalloc()` with budget available.

Groups 50–53 fill all 8 root slots, check duplicate name error priority and extend a chain from `/tmp` to depth 8. A ninth level is rejected, but a file can be written and read at depth 8. The test walks back up the parent links and rereads `/home/documents/notes.txt`.

The tree retains 18 subdirectories, 2 files and 2 buffers. The static root is outside the budget. The `tree_memory_ok()` helper checks RAMFS usage (`18 × 140 + 2 × (44 + 16) = 2640` bytes), 22 allocated heap blocks and their aligned payload excluding headers (`18 × 144 + 2 × (48 + 16) = 2720` bytes). The PMM free frame count must remain unchanged.

In QEMU at 32, 64 and 128 MiB the standard build reached `Houston>` and the test build reported `Passed: 53/53`, `Memory used: 2640 bytes`, `Frame leak: 0` and `SUCCESS`.

<a id="ramfs-get-entry"></a>

### 16.1.9.1. Directory listing contract

[ramfs.h](../include/kernel/ramfs.h) declares a function to retrieve one entry.

```c
enum ramfs_result ramfs_get_entry(const struct ramfs_dir *dir, size_t index,
                                  struct ramfs_entry *entry);
```

The caller keeps the directory and its contents stable throughout enumeration and provides separate writable output outside RAMFS storage. The function leaves the directory unchanged, allocates no memory, and performs no sorting, recursion or console output.

Indices start at zero. Return `dirs[index]` when `index < dir_count`, then use `files[index - dir_count]` when `index < dir_count + file_count`. Each group retains creation order among surviving objects. With two directories and one file, indices 0 and 1 select directories, 2 selects the file and 3 marks the end. The maximum is 24 entries (8 + 16).

| Result | Condition in check order |
|---|---|
| `RAMFS_ERR_INVALID_ARGUMENT` | RAMFS is uninitialized or either `dir` or `entry` is `NULL` |
| `RAMFS_ERR_NOT_FOUND` | Index outside the list, including 0 for an empty directory and `SIZE_MAX` |
| `RAMFS_OK` | Entry retrieved |

Errors leave the output unchanged. On success, `type` is an `enum ramfs_entry_type`. For `RAMFS_ENTRY_DIR`, `size` is zero. For `RAMFS_ENTRY_FILE`, it holds the file length in bytes at the time of the call. The `name` pointer borrows the object's name without copying it. Do not use the pointer after the object is deleted.

**Verification.** i686-elf-gcc confirmed the signature, 12-byte `struct ramfs_entry`, offsets of `name`, `type`, `size` (0, 4, 8) and unchanged result codes 0–9. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the existing RAMFS tests passed 53/53. They do not call `ramfs_get_entry()`.

<a id="ramfs-get-entry-impl"></a>

### 16.1.9.2. Indexed entry lookup

In [ramfs.c](../src/kernel/ramfs.c), `ramfs_get_entry()` first checks initialization and pointers. An index below `dir_count` selects a subdirectory. Otherwise it is safe to subtract `dir_count`. The function checks the remaining index against `file_count` before accessing the file array. Even for `SIZE_MAX`, no addition to the index is needed. Both branches write the output only on success. Retrieving one entry takes O(1) time without allocation.

**Verification.** Both ELF files contain `ramfs_get_entry`. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and the test build passed 53/53 groups. A separate temporary build checked a call before initialization, an empty directory, two subdirectories and two files of 0 and 3 bytes. It verified order, types, name pointers and errors for indices 4 and `SIZE_MAX` and for `NULL` arguments. The previous entry survived the errors. The `kmalloc()` call count and RAMFS usage stayed unchanged during enumeration. Step 16.1.9.3 added permanent listing tests.

<a id="ramfs-list-tests"></a>

### 16.1.9.3. Directory listing tests

Run `make run RAMFS_TESTS=1` through GRUB 2. The first [RAMFS test](../src/kernel/tests/ramfs_test.c) checks a call before initialization. Groups 54–56 cover arguments, an empty directory, files only, directories only and all 24 entries of the full root. Indices 0–7 select directories and 8–23 select files `f0`–`f15`. File `f0` holds 7 bytes in a 16-byte buffer. The `listing_matches()` helper compares types, name addresses and sizes. The `listing_error()` helper checks the error code and unchanged output fields, including for the first index past the end and `SIZE_MAX`.

Group 57 lists the root 64 times. Checks cover root arrays and counts, `f0` data, `kmalloc()` calls, RAMFS usage, heap statistics and free PMM frames. Groups 58–60 verify the shift after deleting `f1`, its position at the end after recreation and removal of temporary files followed by rereading the nested `notes.txt`.

In QEMU at 32, 64 and 128 MiB the standard build reached `Houston>` and the test build reported `Passed: 60/60`, `Memory used: 2640 bytes`, `Frame leak: 0` and `SUCCESS`. In [main.c](../src/kernel/core/main.c) successful heap initialization precedes RAMFS startup. A separate `HEAP_TESTS=1` build at 64 MiB passed 13/13 groups with `Frame leak: 0`.

<a id="fs-api"></a>

### 16.2.1. Common file interface

[kernel/fs.h](../include/kernel/fs.h) declares six kernel operations for the shell. Step [16.2.4](#fs-create) implements file and directory creation. RAMFS is the only planned backend for this stage. No mount table, file descriptors, current directory, permissions or user pointers are involved.

| Operation | Contract |
|---|---|
| `fs_create(path)`, `fs_mkdir(path)` | Create one empty file or directory under an existing parent. An existing name, including root, yields `FS_ERR_EXISTS`. |
| `fs_remove(path)` | Delete a file. Directories, including root, yield `FS_ERR_IS_DIRECTORY`. |
| `fs_read(path, offset, buffer, count, bytes_read)` | Read at most count bytes. At or beyond EOF return `FS_OK` and zero bytes. |
| `fs_write(path, offset, buffer, count, bytes_written)` | Write all bytes or leave the file unchanged. Fill gaps with zeros and preserve any remaining tail. The current file limit is 4096 bytes. |
| `fs_get_entry(path, index, entry)` | List immediate children from zero in [RAMFS order](#ramfs-get-entry). Only `FS_OK` changes the output. `FS_END` means the directory exists but the index is outside the list. |

**Paths and storage.** Use absolute paths starting at `/`, up to 288 bytes plus NUL. Each [name](#ramfs-name) occupies up to 31 bytes. Reject empty components, trailing separators except at root, `.` and `..` with `FS_ERR_INVALID_PATH`. Walk one component at a time without recursion or heap allocation. Use stable, separate kernel storage for all inputs and outputs. A missing required pointer or uninitialized RAMFS yields `FS_ERR_INVALID_ARGUMENT`. The byte counter is mandatory and reports zero on error when supplied. Only a zero count permits a NULL buffer. Still resolve the file in that case, with no transfer or extension at any offset.

**Resolution.** Missing objects yield `FS_ERR_NOT_FOUND`. A file used as a directory yields `FS_ERR_NOT_DIRECTORY`. Reading or writing a directory yields `FS_ERR_IS_DIRECTORY`. Translate RAMFS results explicitly, including directory capacity, depth, file size and memory errors. The two enums have independent values.

**IRQ boundary.** [Shell](../src/kernel/shell/shell.c) dispatches commands with IF set. In kernel thread context only, validate inputs before entering the critical section. Pair [thread_irq_save() and thread_irq_restore()](../include/kernel/thread.h) on every path from the first tree access through the operation and output copy. On this single CPU the [NASM helpers](../src/arch/i386/cpu/cpu.asm) save EFLAGS, clear IF with CLI and restore the original IF. Maskable IRQ delivery is deferred. The outer restore may schedule another thread. Never print or wait inside the section.

Copy the name including NUL, type and length into the caller's 40-byte `struct fs_entry` before restoring IF. No borrowed RAMFS pointer escapes. Each call provides one snapshot. Changes between calls may shift indices.

**Verification.** i686-elf-gcc checked all six signatures, offsets 0/32/36, structure size and matching name and path limits. In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60. These runs cover the existing kernel only. See the [integration tests](#fs-tests) in 16.2.8.

<a id="fs-validate-path"></a>

### 16.2.2. Absolute path validation

The function `enum fs_result fs_validate_path(const char *path)` is declared in [fs.h](../include/kernel/fs.h) and implemented in [fs.c](../src/kernel/fs.c). It works before RAMFS initialization. It returns `FS_ERR_INVALID_ARGUMENT` for `NULL`, `FS_ERR_INVALID_PATH` for syntax errors and `FS_OK` for valid paths. The caller must provide readable storage through the first NUL or the end of the first 289 bytes, whichever comes first.

The root `/` is valid. After the leading slash the function collects one component in a 32-byte local array. At each slash or NUL it terminates the component and calls [ramfs_name_valid()](#ramfs-name). This accepts `/etc/.config` and rejects `/a//b`, `/a/`, `/.` and `/..`. The input byte index never exceeds 288. Missing NUL terminators cause an error. Time is linear in path length and space is constant. The function uses no heap storage and leaves IF unchanged. It does not check object existence or tree depth.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. A separate temporary build checked component lengths of 30, 31 and 32 bytes and path lengths of 287, 288 and 289 bytes before RAMFS initialization. The first two lengths in each set passed. Tests placed 289 unterminated bytes and a 288-byte path with NUL at the end of a page followed by an unmapped page. The result was `PATH CHECK PASS` with unchanged input and no `kmalloc()` calls.

<a id="fs-resolve"></a>

### 16.2.3. Object and parent lookup

Both functions are private to [fs.c](../src/kernel/fs.c). The caller first [validates the path](#fs-validate-path), then enters the [critical section](#fs-api). Keep the string stable. Neither helper changes IF. Finish using RAMFS pointers before restoring IF.

For `/home/documents/new.txt`, `fs_resolve_parent()` starts at the root and looks up `home` and `documents` in turn with `ramfs_find_dir()`. A 32-byte local buffer holds one intermediate name. When directory lookup fails, `ramfs_find_file()` distinguishes a file in directory position (`FS_ERR_NOT_DIRECTORY`) from a missing component (`FS_ERR_NOT_FOUND`). Success returns the parent and a pointer to `new.txt` in the input string. The final object need not exist.

The `fs_resolve()` helper also looks up the final name. On success exactly one pointer in `struct fs_node` is set, either `dir` or `file`. A missing final object yields `FS_ERR_NOT_FOUND`. The path `/` resolves directly to the root. Asking for its parent yields `FS_ERR_INVALID_PATH`. Errors leave outputs unchanged. Lookup neither creates objects nor allocates heap memory.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. A separate temporary build checked root lookup, identical names in different branches, case sensitivity, missing components, traversal through a file, the parent of a missing file and a file in a directory at depth 8. Snapshots of the root and all 65536 heap bytes matched before and after lookup. RAMFS usage and the `kmalloc()` call count were unchanged. The run reported `PATH RESOLVE PASS`.

<a id="fs-create"></a>

### 16.2.4. File and directory creation by path

In [fs.c](../src/kernel/fs.c), `fs_create()` and `fs_mkdir()` pass the path and object type to `fs_create_node()`. After [path validation](#fs-validate-path) it calls `thread_irq_save()`. For `/` it checks root availability inside the critical section. Before RAMFS initialization the result is `FS_ERR_INVALID_ARGUMENT`, afterwards it is `FS_ERR_EXISTS`.

For other paths [fs_resolve_parent()](#fs-resolve) finds the parent. A missing intermediate directory yields `FS_ERR_NOT_FOUND` and a file in its place yields `FS_ERR_NOT_DIRECTORY`. For example, create `/home` and `/home/docs` before calling `fs_create("/home/docs/file")`. Only successful lookup leads to `ramfs_create_file()` or `ramfs_create_dir()`. The `fs_from_ramfs()` helper explicitly translates between result enums. All exits after acquiring the guard pass through one `thread_irq_restore()` call.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. Two temporary builds checked preservation of the initial IF = 0 and IF = 1 after every call. Tests covered root and nested creation, path and name errors, depth and capacity limits, budget exhaustion and failed `kmalloc()`. Snapshots of the root and 65536 heap bytes matched before and after a series of invalid paths, conflicts and simulated allocation failures. Each run ended with 15 directories and 19 empty files using 2936 bytes of RAMFS budget and 3072 aligned heap payload bytes. The free PMM frame count stayed unchanged.

<a id="fs-io"></a>

### 16.2.5. Reads and writes by path

In [fs.c](../src/kernel/fs.c), `fs_read()` and `fs_write()` call `fs_validate_io()` to clear the required byte counter and check the buffer and path. Only a zero count permits a NULL buffer. After `thread_irq_save()`, `fs_resolve_file()` [resolves the object](#fs-resolve) even for a zero count and rejects directories with `FS_ERR_IS_DIRECTORY`. RAMFS performs the [read](#ramfs-read) or [write](#ramfs-write-data). The wrapper translates the result before `thread_irq_restore()`.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. Two temporary builds checked IF restoration after each call with IF initially clear and set. Tests covered binary data, overwrite, append, zero-filled gaps, partial reads, EOF, zero counts, invalid arguments and paths, `SIZE_MAX` and sizes of 4095, 4096 and 4097 bytes. A failed allocation and budget exhaustion preserved file contents, buffer address, length and capacity. Final RAMFS usage was 4280 bytes and aligned heap payload was 4288 bytes. The free PMM frame count stayed unchanged.

<a id="fs-remove"></a>

### 16.2.6. File removal by path

The `fs_remove()` function in [fs.c](../src/kernel/fs.c) [validates the path](#fs-validate-path) before disabling IRQs. After `thread_irq_save()` it [resolves the parent](#fs-resolve) and passes the parent and final name to [ramfs_delete_file()](#ramfs-delete-impl). For example, removing `/home/docs/b` preserves `/home/b`. Root and other directories yield `FS_ERR_IS_DIRECTORY`. Before RAMFS initialization a valid path yields `FS_ERR_INVALID_ARGUMENT`. All branches inside the critical section reach `thread_irq_restore()`. Repeated removal yields `FS_ERR_NOT_FOUND`.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. Two temporary builds with initial IF = 0 and IF = 1 checked IF restoration and zero `kmalloc()` calls for each removal. Each build ran 64 create, write and remove cycles alternating between 100 and 4096 bytes. After each cycle RAMFS usage was zero, the heap contained one free block and the free PMM frame count was unchanged. Tests also covered an empty file, path errors, directory rejection, surviving files and name reuse. Removing a nested 100-byte file reclaimed 172 budget bytes (44 + 128).

<a id="fs-list"></a>

### 16.2.7. Directory listing by path

The `fs_get_entry()` function in [fs.c](../src/kernel/fs.c) checks the output pointer and path, then calls `thread_irq_save()` and [resolves the object](#fs-resolve). A missing path yields `FS_ERR_NOT_FOUND` and a file in directory position yields `FS_ERR_NOT_DIRECTORY`. Only after successful directory lookup does `RAMFS_ERR_NOT_FOUND` from [ramfs_get_entry()](#ramfs-get-entry) mean end of list (`FS_END`). Thus index 0 in an empty directory yields `FS_END`. Only `FS_OK` changes the output.

Before `thread_irq_restore()`, the function translates the type, stores the size and copies the name including NUL into `struct fs_entry`. A static assertion ensures the buffer fits every RAMFS name. The snapshot survives object deletion, but indices may shift between calls.

**Verification.** In QEMU through GRUB 2 at 64 MiB the standard build reached `Houston>` and RAMFS passed 60/60 groups. Two temporary builds with initial IF = 0 and IF = 1 checked IF restoration, the root, empty and nested directories, all 24 entries, indices 24 and `SIZE_MAX`, path and argument errors. Errors and `FS_END` preserved every output byte. After deletion and creation of a different file, the snapshot retained the original 31-byte name and 7-byte size. The `kmalloc()` call count and RAMFS usage remained unchanged during listing. Snapshots of all 65536 heap bytes matched before and after listing the full directory.

<a id="fs-tests"></a>

### 16.2.8. Common file interface integration tests

Run `make run FS_TESTS=1` to select separate objects in `build/fs-tests/obj` and the ELF `build/fs-tests/houston.elf`. After Boot thread initialization [main.c](../src/kernel/core/main.c) calls [fs_run_tests()](../src/kernel/tests/fs_test.c) with IF clear. The suite checks calls before RAMFS initialization and then initializes RAMFS itself. On failure `CHECK` prints the group, line and condition. The kernel halts on return without starting the shell.

| Groups | Coverage |
|---|---|
| 1–3 | Syntax, 31- and 32-byte components, 287–289 byte paths, missing NUL and empty root |
| 4–5 | Nested creation, write, read, overwrite, listing and removal with IF = 0 and IF = 1 |
| 6–10 | Path and buffer errors, EOF, gaps, binary data, failed buffer growth, 4095–4097 bytes and `SIZE_MAX` |
| 11–12 | Depth 8, a file at maximum depth and budget exhaustion |
| 13–15 | All 8 directory and 16 file slots, order, `FS_END`, unchanged output and name snapshot after removal |
| 16 | 64 create, write, read and remove cycles alternating between 100 and 4096 bytes |

The `EXPECT_IF` macro samples IF immediately after each operation with `cpu_interrupts_save()`, returning the test to IF = 0. It checks flag restoration without simulating hardware IRQ delivery during the operation.

In group 9 linking with `--wrap=kmalloc` allows one growth allocation to fail so the test can check the original contents. In group 12 seven 4096-byte buffers are live. RAMFS rejects the eighth before reaching the heap, leaving the allocation count unchanged. Cleanup retains only 16 directories. The `only_directories()` helper checks 2240 RAMFS bytes, 2304 aligned heap payload bytes, 16 allocated blocks and the initial free PMM frame count. The static root is excluded.

**Verification.** At 32, 64 and 128 MiB in QEMU through GRUB 2 the standard kernel reached `Houston>`, RAMFS passed 60/60 groups and FS passed 16/16. Both suites reported `Frame leak: 0` and `SUCCESS`. All eight configurations built and passed Multiboot 1 validation. The standard ELF excludes both test entry points and the `kmalloc()` wrapper. Make rejects FS combined with any of the other six test modes.

<a id="shell-fs"></a>

### 16.3.1. Shell file commands

**Implementation status.** [mkdir](#shell-mkdir), [touch](#shell-touch), [write](#shell-write), [cat](#shell-cat), [ls](#shell-ls) and [rm](#shell-rm) are available. The [shell](../src/kernel/shell/shell.c) uses the [public file API](#fs-api) from Boot with IF set. The API restores IF before the shell prints results. IRQ1 continues to supply keyboard input. No command needs direct RAMFS access, a new interrupt handler or a system call.

| Syntax | API | Successful behavior |
|---|---|---|
| `mkdir <path>` | `fs_mkdir()` | Create one directory. The parent must exist. |
| `touch <path>` | `fs_create()` | Create an empty file. An existing name is an error. Preserve existing contents. |
| `write <path> <text...>` | `fs_write()` | Write one or more words at offset 0 in an existing file. Preserve any remaining tail. |
| `cat <path>` | `fs_read()` | Read successive chunks until a successful zero-byte read. Advance by the actual byte count. |
| `ls [path]` | `fs_get_entry()` | Default to `/`. Start at index 0 and stop at `FS_END`. |
| `rm <path>` | `fs_remove()` | Delete one file. Reject directories, including root. |

**Input.** Register each command in `help` when implemented. Match exact lowercase command names. Require [absolute paths](#fs-validate-path). No working directory, recursion, redirection or quote processing. For incorrect argument counts print `Usage: ` followed by the syntax above and skip the operation. The existing parser rejects more than 16 words including the command with `Too many arguments`. Successful changes produce no output before the next prompt.

The 128-byte line buffer accepts 127 printable ASCII characters plus NUL. Attempting to append another character [rejects the whole line](#shell-line-overflow). The 288-byte API path limit does not fit in a command line.

**Text.** Join the 1–14 text words with one ASCII space. Leading, repeated and trailing spaces are lost. Write once without a trailing NUL or newline. With single separators, `write /x ` leaves 118 bytes of text. For `cat`, output exactly the bytes read using the [VGA character interface](../src/drivers/video/vga.c), never as a format string. Preserve printable ASCII and LF. Display other bytes, including embedded NUL, as `.`. End nonempty output with a newline if the last byte was not LF. Empty files produce no data line.

**Listing.** Print one line per entry in [FS order](#fs-list), for example `[DIR]  docs` or `[FILE]  note  5 bytes`. Print `Empty directory` only for `FS_END` at index 0. Stop on any error. Each call returns one snapshot.

**Errors.** Print one English message and return to the prompt. A missing parent also yields `FS_ERR_NOT_FOUND`.

| Result | Message |
|---|---|
| `FS_ERR_INVALID_ARGUMENT` | `Error: Invalid argument` |
| `FS_ERR_INVALID_PATH` | `Error: Invalid path` |
| `FS_ERR_NOT_FOUND` | `Error: File not found` |
| `FS_ERR_NOT_DIRECTORY` | `Error: Not a directory` |
| `FS_ERR_IS_DIRECTORY` | `Error: Is a directory` |
| `FS_ERR_EXISTS` | `Error: Already exists` |
| `FS_ERR_DIR_FULL` | `Error: Directory full` |
| `FS_ERR_DEPTH_LIMIT` | `Error: Depth limit exceeded` |
| `FS_ERR_FILE_TOO_LARGE` | `Error: File too large` |
| `FS_ERR_NO_MEMORY` | `Error: Out of memory` |

**Example from [check 16.3.9](#stage16-acceptance).** Writes start at offset 0. The shorter write replaces the first two bytes and preserves the rest of the file.

```text
Houston> mkdir /home
Houston> touch /home/n
Houston> write /home/n hello   world
Houston> cat /home/n
hello world
Houston> write /home/n hi
Houston> cat /home/n
hillo world
Houston> write /home/n hello from houston
Houston> cat /home/n
hello from houston
Houston> ls /home
[FILE]  n  18 bytes
Houston> rm /home/n
Houston> rm /home/n
Error: File not found
Houston> ls /home
Empty directory
```

<a id="shell-fs-errors"></a>

### 16.3.2. Shared file operation error reporting

The private `shell_print_fs_error(enum fs_result result)` helper in [shell.c](../src/kernel/shell/shell.c) selects a message from the [command table](#shell-fs) using the [file API](../include/kernel/fs.h) result. It returns immediately for `FS_OK` and `FS_END`. The caller handles end of list. Unknown codes produce `Error: Unknown filesystem error`. Each error uses one `printk("Error: %s\n", message)` call after the file operation returns. The helper does not access RAMFS or change IF.

A temporary QEMU build booted through GRUB 2 at 64 MiB tested all 12 enum values and code 999 with IF = 0 and IF = 1. VGA memory comparison confirmed 11 lines for each state. IF was preserved after each call. The standard build passed checks for `help`, `clear`, `ticks`, `mem`, `halt` and `reboot`. The `Houston>` prompt returned after reboot. RAMFS passed 60/60 groups and FS passed 16/16.

<a id="shell-mkdir"></a>

### 16.3.3. Creating a directory from the shell

In [shell.c](../src/kernel/shell/shell.c) the dispatcher matches `mkdir` including the terminating NUL. The `shell_cmd_mkdir()` handler requires exactly one path. Otherwise it prints `Usage: mkdir <path>` without calling FS. With the correct argument count, [fs_mkdir(argv[1])](#fs-create) creates the directory and restores IF before [error reporting](#shell-fs-errors). Success returns directly to the prompt.

**Verification.** In QEMU through GRUB 2 at 64 MiB, QMP checks covered keyboard input, `help`, argument errors, invalid paths, a missing parent, duplicate creation and rejection of an overlong line. After `mkdir /home` and `mkdir /home/docs` the `Used payload` field in `mem` rose from 0 to 288 bytes. A ninth level and a ninth root subdirectory were rejected. Kernel memory checks verified names, order, counts and parent links. For 15 directories RAMFS reported 2100 bytes and aligned heap payload reached 2160 bytes. The `ticks` value increased and `dropped_count` remained zero. RAMFS passed 60/60 groups and FS passed 16/16.

<a id="shell-touch"></a>

### 16.3.4. Creating an empty file from the shell

In [shell.c](../src/kernel/shell/shell.c) the `touch <path>` command takes exactly one absolute path. For an incorrect argument count `shell_cmd_touch()` prints `Usage: touch <path>`. Otherwise it passes the result of [fs_create(argv[1])](#fs-create) to [shell_print_fs_error()](#shell-fs-errors). Success returns directly to the prompt. An existing name yields `Error: Already exists`. RAMFS stores no timestamps. Until the first nonempty write each file uses 44 bytes of RAMFS budget and 48 aligned heap payload bytes.

**Verification.** In QEMU through GRUB 2 at 64 MiB, QMP checks covered `help`, argument and path errors, line overflow, 31- and 32-byte names and conflicts with `mkdir`. Kernel memory checks covered 16 files in the root and one in `/home/docs`. All had `data == NULL`, `size == 0` and `capacity == 0`. Attempting a 17th root file produced `Error: Directory full`. The root structure and memory usage were unchanged. Including two directories, RAMFS used 1028 bytes and `mem` reported 1104 bytes of used heap payload. The `ticks` counter increased and `dropped_count` stayed zero. RAMFS passed 60/60 groups and FS passed 16/16.

<a id="shell-write"></a>

### 16.3.5. Writing text from the shell

In [shell.c](../src/kernel/shell/shell.c), `shell_cmd_write()` requires a path and at least one word. Otherwise it prints `Usage: write <path> <text...>`. For each word starting at `argv[2]` the handler checks that the word and separator fit in the 128-byte local buffer. It then calls [fs_write()](#fs-io) once at offset 0 with the actual text length excluding NUL and newline. A failed write preserves the entire file. After the API returns, the handler passes the result to [shell_print_fs_error()](#shell-fs-errors).

**Verification.** In QEMU through GRUB 2 at 64 MiB, QMP supplied keyboard input. Kernel memory contained `hillo world` after writing `hello   world` followed by `hi`. Buffer capacity grew from 16 to 32 and then 128 bytes. Both 14 words and a separate `write /x ` line with 118 text bytes succeeded. Attempts with 15 words or 119 text bytes for `/x` left the file unchanged. Checks covered argument and path errors, a missing file, a directory target and a nested file.

After writing to `/x` and `/home/n` in this scenario, RAMFS used 372 bytes and `mem` reported 392 bytes. The [heap](../src/kernel/memory/heap.c) reused a 64-byte block with an 8-byte header for the second file's metadata. A 44-byte request needs 48 aligned bytes, but the 8-byte remainder is smaller than the 16-byte minimum block. All 56 bytes after the header therefore count as used. RAMFS passed 60/60 groups and FS passed 16/16.

<a id="shell-cat"></a>

### 16.3.6. Reading a file from the shell

In [shell.c](../src/kernel/shell/shell.c), `shell_cmd_cat()` takes one path. For an incorrect argument count it prints `Usage: cat <path>`. Each [fs_read()](#fs-io) call fills up to 128 bytes of the local buffer and restores IF before output. The offset advances by `bytes_read`. A successful zero-byte read means EOF. An error stops the loop and goes to the [shared handler](#shell-fs-errors).

The [vga_putchar()](../src/drivers/video/vga.c) function receives one character at a time. Printable ASCII and LF pass through unchanged. Other bytes become dots so NUL cannot stop output and Backspace cannot erase text. Percent signs are literal. If the last byte displayed was not LF, the handler adds a newline before the prompt or error message. Empty files add no extra line.

**Verification.** In QEMU through GRUB 2 at 64 MiB, QMP checks covered `help`, empty and nested files, repeated reads, argument and path errors. Writing `hello world` followed by `hi` produced `hillo world`. A temporary build covered sizes of 127, 128, 129 and 4096 bytes, LF at offsets 127 and 128, binary data and literal `%s %u %x` output. For 4096 bytes the last 25 visible VGA rows were compared after scrolling. Displaying the test files made no `kmalloc()` calls. RAMFS passed 60/60 groups and FS passed 16/16.


<a id="shell-ls"></a>

#### 16.3.7. `ls [path]`

In [shell.c](../src/kernel/shell/shell.c), `shell_cmd_ls()` defaults to the root `/`. Extra arguments produce `Usage: ls [path]`. Starting at index 0, it calls [fs_get_entry()](#fs-list) once per entry. Directories (`[DIR]`) appear first, followed by files (`[FILE]`) with sizes in bytes. `FS_END` stops the loop and prints `Empty directory` only at index 0. On error the command calls [shell_print_fs_error()](#shell-fs-errors) and stops.

The API copies one entry to the caller's stack and restores IF before output. Indices may shift if another thread changes the directory between calls.

QEMU checks covered empty and nested directories, path errors, file size after a shorter overwrite and VGA scrolling with 8 directories and 16 files. Heap usage was unchanged after listing.

<a id="shell-rm"></a>

#### 16.3.8. `rm <path>`

In [shell.c](../src/kernel/shell/shell.c), `shell_cmd_rm()` requires exactly one argument. Otherwise it prints `Usage: rm <path>` and returns before accessing the filesystem. [fs_remove()](#fs-remove) removes a file by absolute path and restores IF before returning. [shell_print_fs_error()](#shell-fs-errors) prints only errors. The root and all other directories are protected from removal.

In QEMU, removing `/home/x` preserved the contents of `/x`. Heap usage returned from 272 to 208 bytes and RAMFS usage from 260 to 200 bytes. Repeating the command printed `Error: File not found`. Recreating the file produced a zero-byte file.

<a id="stage16-acceptance"></a>

#### 16.3.9. Shell and RAMFS acceptance

All seven [stage 16](roadmap.md) checks passed in QEMU i386 with 64 MiB of RAM. QMP supplied keyboard events and captured VGA text at `0xb8000` for comparison. After [creating, writing, reading, overwriting and deleting](#shell-fs) the file, heap usage returned from 224 to 144 bytes and RAMFS usage from 216 to 140 bytes. Duplicate creation, an invalid path and attempts to remove directories produced errors. The file contents remained intact.

- A 31-character name succeeded and 32 characters failed. A 16-word command succeeded and 17 words failed.
- The prefix `write /x ` plus 118 text characters filled the 127-character line. The shell rejected a 128-character line in full. In both cases `cat` showed the original 118 bytes.
- The root held 8 directories and 16 files. Adding one more of either type failed. All 24 entries and the prompt remained visible after VGA scrolling. Removing a file made room for a new one.
- The IRQ0 counter advanced from 284 to 1702. The keyboard dropped 0 events.

Separate builds passed [FS_TESTS](#fs-tests) (16/16) and [RAMFS_TESTS](#ramfs-tests) (60/60). Both reported `Frame leak: 0`. The file API tests cover the 4096-byte file limit because shell lines are shorter and each write starts at offset zero.

<a id="ata-pio"></a>

## 17.1.1. IDE disk and ATA PIO

[Stage 17](roadmap.md) targets a virtual IDE disk in QEMU. ATA PIO lets the CPU transfer data through I/O ports without setting up DMA. The first driver will poll device status with a timeout. The driver supports identification, single-sector reads and writes. The shell continues to use RAMFS.

On the `pc` machine with a `piix3-ide` controller, reserve the primary channel for `ide-hd` (`ide.0`, unit 0, ports `0x1F0–0x1F7` and `0x3F6`). The boot ISO stays on the secondary channel (`ide-cd`, `ide.1`, unit 0). The `-boot order=d` option selects CD-ROM boot.

The initial scope is LBA28 with 512-byte logical sectors. A zero-based sector number must be below both the device sector count and 2²⁸. Future write tests will use only a separate disposable image inside the repository. Never attach host disks.

### Configuration check

After building the ISO (`gmake iso` on macOS), check the layout without a disk file. The temporary 16 MiB `null-co` device discards writes. Its size is specific to this check.

```sh
qemu-system-i386 -machine pc -m 64 -display none -cdrom build/houston.iso \
  -drive if=none,id=testdisk,driver=null-co,size=16777216 \
  -device ide-hd,drive=testdisk,bus=ide.0,unit=0 -boot order=d -monitor stdio
```

In QEMU 11.2.0 the monitor commands `info qtree` and `info mtree` confirmed device placement and ports. A VGA dump at `0xB8000` showed the `Houston>` prompt. Enter `quit` to exit. This verifies ISO boot with the disk attached. This boot check did not exercise sector I/O.

<a id="word-io"></a>

## 17.1.3. 16-bit port I/O

The [C header](../include/arch/i386/io.h) declares two [NASM functions](../src/arch/i386/cpu/io.asm) for ports that support word access, including the [ATA PIO](specs/ata_pio.md) Data register. The kernel calls them in Ring 0. Each function performs one transfer without polling the device.

A near `call` pushes the return address. Under i386 cdecl each argument occupies 4 bytes. Both functions load the low 16 bits of the first argument from `[ESP+4]` into DX. The caller cleans up the arguments and must treat EAX and EDX as clobbered.

- `uint16_t inw(uint16_t port)` clears EAX before `in ax, dx` (bytes `66 ED`). AX receives the port value and the upper 16 bits of EAX remain zero.
- `void outw(uint16_t port, uint16_t val)` loads AX from `[ESP+8]` and executes `out dx, ax` (bytes `66 EF`).

In a separate test build, C code saved the QEMU standard VGA index (port `0x01CE`), wrote and read back `0x0000 0xFFFF 0xA55A 0x5AA5 0x0100 0x00FF`, then restored and verified the original index. The test left the VGA data port untouched and reported `WORD PASS`. The normal build reached `Houston>`. This check performed no disk operations.

<a id="ata-identify"></a>

## 17.1.4. IDENTIFY DEVICE

In the normal build Boot calls [ata_init()](../src/drivers/ata.c) once with IRQ0 enabled. The primary channel uses polling without IRQ14. After ISO boot the Device register held `0xB0` (slave) and status was `0x00`. Selecting the master (`0xA0`) changed status to `0x50`. The driver therefore accepts zero status before selection.

Wait phases are channel idle (0), device selected (1), data ready (2) and completion (3). Each ends after 200 PIT ticks (2 seconds at 100 Hz) or 1,000,000 polls, whichever comes first. After command `0xEC` the driver reads 256 words via [inw()](#word-io) into a stack buffer. [ata_sector_count()](../include/drivers/ata.h) returns 0 until the [response checks](specs/ata_pio.md) succeed. Valid capacities range from 1 to 2²⁸ logical sectors of 512 bytes. The MiB display rounds down.

QEMU without a disk reported `[ATA] No device detected`. [Temporary disks](#ata-pio) of 16 and 64 MiB reported 32768 and 131072 sectors. Both `ticks` and `ls` worked in all three cases. Separate builds used linker wrappers to simulate stuck BSY, stopped and wrapping counters, ERR, missing LBA, zero capacity and a longer logical sector. All reached the shell. This probe does not transfer user sectors.

<a id="ata-read"></a>

## 17.1.5. Reading one ATA sector

The [interface](../include/drivers/ata.h) is `enum ata_result ata_read_sector(uint32_t lba, void *buffer)`. A single caller with IRQ0 enabled supplies at least 512 writable bytes. No alignment is required. NULL, an absent disk or `lba >= ata_sector_count()` returns an error before any port access.

In the [driver](../src/drivers/ata.c), `select_device()` puts the top four LBA28 bits in Device. The three remaining bytes go into Low, Mid and High. Sector Count is 1. The `receive_block()` helper issues [READ SECTORS](specs/ata_pio.md) (`0x20`), waits for DRQ, reads 256 words through `inw()` onto the stack and checks completion. Only then does `memcpy()` copy the sector to the buffer. A hardware error or timeout sets usable capacity to zero until reboot to prevent further commands on a potentially busy channel.

A separate QEMU build used a sparse 9 GiB read-only raw image with a temporary QCOW2 overlay. Seven reads at LBAs `0, 1, 0x12345, 0x1000102, 0x11FFFFF, 0x12345, 0` matched all 512 bytes each. Checks covered an unaligned buffer, guard bytes, NULL, bounds and an absent disk. Linker wrappers simulated stuck BSY and ERR after transfer. The buffer stayed intact and no second command was issued. According to `qemu-img map` all three overlays had no guest-written blocks. The shell still uses RAMFS.

<a id="ata-write"></a>

## 17.1.6. Writing one ATA sector

The [interface](../include/drivers/ata.h) is `enum ata_result ata_write_sector(uint32_t lba, const void *buffer)`. One caller with IRQ0 enabled must supply 512 readable bytes. NULL, an offline disk, an invalid LBA or missing FLUSH CACHE support (IDENTIFY word 83) returns an error before issuing any command. A disk without flush support remains readable.

The [driver](../src/drivers/ata.c) shares `prepare_sector()` with reads. After [WRITE SECTORS](specs/ata_pio.md) (`0x30`) requests data, C combines each byte pair low byte first, even at an odd address. NASM `outw()` sends 256 words to `0x1F0`. Phase 5 waits for BSY and DRQ to clear and DRDY to be set. Only then does the driver issue FLUSH CACHE (`0xE7`). Phase 4 waits for completion without transferring data. Its limit is 60 seconds or 1,000,000 polls without tick progress. Other phases retain their original limits.

Only a successful flush returns `ATA_OK`. A device error or timeout takes the disk offline until reboot. The sector may already have changed. No automatic retry occurs.

A temporary test build wrote LBAs 0, 13398, 32767 and 13398 again on a new disposable 16 MiB RAW image. Each write was read back. A fresh QEMU process verified all three final sectors. The entire image matched the expected bytes after each shutdown. Linker wrappers simulated absent flush support, stuck BSY, write and flush errors and a flush timeout with accelerated ticks. Normal boot and the RAMFS shell do not issue writes.

<a id="ata-results"></a>

## 17.1.7. ATA results and timeouts

[ata_init(), ata_read_sector() and ata_write_sector()](../include/drivers/ata.h) return `enum ata_result`. Compare explicitly with `ATA_OK` (0). The previous boolean success test would invert the outcome.

| Result | Meaning |
|---|---|
| `ATA_OK` | Success, including cache flush on write |
| `ATA_ERR_INVALID_ARGUMENT` | NULL buffer |
| `ATA_ERR_NO_DEVICE` | No device response at probe or device disappeared |
| `ATA_ERR_OUT_OF_RANGE` | LBA at or beyond capacity |
| `ATA_ERR_UNSUPPORTED` | Unsupported IDENTIFY data or write without flush support |
| `ATA_ERR_TIMEOUT` | PIT deadline or poll limit reached |
| `ATA_ERR_DEVICE_FAULT` | DF set after BSY clears |
| `ATA_ERR_COMMAND_FAILED` | Command returned ERR without DF |
| `ATA_ERR_OFFLINE` | A previous hardware failure disabled the disk |

The [driver](../src/drivers/ata.c) checks the buffer, disk state, LBA and write capability in order. Validation errors preserve the state. After a hardware failure the first call returns the cause. Later requests with a valid buffer return `ATA_ERR_OFFLINE` before port access. An absent or unsupported device at boot retains its probe result.

Status and Error are hexadecimal. Phase numbers are decimal. A stale ERR before a command is ignored. Once BSY clears, DF takes priority and Error is sampled only with ERR set. For example, `phase=5 Status=51 Error=04` indicates an aborted write. The [polling limits](specs/ata_pio.md) also cover a stalled clock.

A temporary QEMU build checked all nine results with disposable images and linker wrappers, including stuck BSY with frozen ticks, an accelerated flush timeout, DF, ERR and repeat requests. A fresh QEMU process verified the written sectors. The entire 16 MiB image matched the expected contents.

<a id="test-disk"></a>

## 17.1.8. Test disk

The [Makefile](../Makefile) target `disk` creates a zero-filled 16 MiB RAW file at `build/disk.img` only if missing. It rejects symlinks, non-regular files and sizes other than 16777216 bytes. Use this path only for the disposable project image. Git ignores it. The disk starts without a partition table or file system.

Both `run-disk` and `debug-disk` depend on `disk` and `iso`. They attach the writable image to the [primary master](#ata-pio) and boot GRUB from CD-ROM. Debug mode pauses the CPU and listens on `127.0.0.1:1234`. Standard `run` and `debug` omit the disk. See the [launch instructions](../README.md).

In an isolated build a marker at byte 1048576 survived repeated creation, cleanup and rebuilding. In headless QEMU, `run` reported no disk. Both disk targets reached `Houston>` with 32768 sectors, after resuming the paused VM for debugging. The image contents remained unchanged.

<a id="fat16-choice"></a>

## 17.2.1. FAT16 selection

The [test disk](#test-disk) will use [FAT16](decisions/fat16.md). The first milestone covers reading files from the root via [ATA PIO](#ata-read). Boot checks the [BPB](#fat16-bpb) and [volume geometry](#fat16-layout). The image remains blank and the shell uses RAMFS.

<a id="fat16-bpb"></a>

## 17.2.3.1. Boot sector and BPB

In a normal boot, [kernel_main()](../src/kernel/core/main.c) calls [fat16_read_bpb()](../src/kernel/fat16.c) only after ATA identification succeeds. The reader calls `ata_read_sector(0, sector)` once. It checks bytes 510–511 for `55 AA` and decodes the [BPB fields](specs/fat16.md) using byte loads in `read_le16()` and `read_le32()`. The [fat16_bpb structure](../include/kernel/fat16.h) stores layout parameters in native form. Exactly one of the two sector totals must be nonzero. Its value must fit the device. Hidden sectors must be zero.

The function returns `FAT16_ERR_INVALID_ARGUMENT` for NULL, `FAT16_ERR_IO` on ATA failure, `FAT16_ERR_SIGNATURE` for missing signature bytes and `FAT16_ERR_BPB` for invalid or unsupported parameters. Only `FAT16_OK` updates the output. This does not establish FAT type, validate region boundaries or mount a volume. The shell still uses RAMFS.

QEMU reached the shell without a disk, with blank and reversed-signature sectors, with a 3-sector cluster and with a simulated read failure. Synthetic BPBs produced 32768 and 131072 sectors from the 16-bit and 32-bit fields respectively. A separate host test with an ATA stub checked all 256 cluster-size byte values and unchanged output on errors.

<a id="fat16-layout"></a>

## 17.2.3.2. FAT16 geometry

After reading the BPB, [check_fat16_geometry()](../src/kernel/core/main.c) calls [fat16_compute_layout()](../src/kernel/fat16.c). It rechecks the fields against the current ATA capacity without reading more sectors. Only success updates [struct fat16_layout](../include/kernel/fat16.h). The fields describe the first FAT, fixed root and data area in sectors, plus the number of complete data clusters.

The [layout formulas](specs/fat16.md) use 32-bit unsigned arithmetic. At most 255 copies of 65535 sectors and 65535 root entries of 32 bytes fit these calculations. Before advancing each start offset, the driver checks the remaining volume space. A region overrun or no complete data cluster yields `FAT16_ERR_LAYOUT`.

Counts below 4085 or at least 65525 yield `FAT16_ERR_FAT12_RANGE` or `FAT16_ERR_FAT32_RANGE`. These results classify a count only. A FAT32 BPB with zero FAT16 size already fails the field check. Each FAT copy must hold the cluster count plus two reserved entries or the result is `FAT16_ERR_FAT_TOO_SMALL`.

In QEMU the 16 MiB example produced FAT LBA 1, root LBA 65 (32 sectors), data LBA 97 and 8167 clusters. The shell started even with invalid geometry. A separate host test checked counts 1–65526, exact and insufficient FAT capacity, maximum field values and unchanged output on errors. Geometry alone cannot validate FAT contents or directory entries.

<a id="fat16-cluster-lba"></a>

## 17.2.3.3. First sector of a cluster

[fat16_cluster_to_lba()](../src/kernel/fat16.c) takes the [BPB, layout, cluster number and output pointer](../include/kernel/fat16.h). It repeats the [layout calculation](#fat16-layout) and compares all five fields. Calculation errors propagate to the caller. A mismatch returns `FAT16_ERR_LAYOUT`. No disk sectors are read.

NULL, numbers 0 and 1, values starting at `0xFFF0` and numbers beyond the volume return `FAT16_ERR_INVALID_ARGUMENT`. Only success stores `data_start + (cluster - 2) * sectors_per_cluster`. The index `cluster - 2` is below the number of complete clusters, so the product fits the data area and the last sector of the cluster is below `total_sectors`.

A temporary QEMU build checked all 8167 addresses on the test volume. Cluster 2 spans LBA 97–100 and cluster 8168 spans LBA 32761–32764. Sectors 32765–32767 cannot form a full cluster. A host test covered all 65536 values of a 16-bit cluster number, `UINT32_MAX`, NULL, corruption of each layout field and unchanged output on errors.

<a id="fat16-entry"></a>

## 17.2.3.4. Reading one FAT entry

[fat16_read_entry()](../src/kernel/fat16.c) shares cluster and layout validation with [fat16_cluster_to_lba()](#fat16-cluster-lba). Supply a data cluster and a writable [struct fat16_entry](../include/kernel/fat16.h) with IRQ0 enabled. Invalid inputs cause no disk access. The caller receives a result only after all checks pass.

FAT slots 0 and 1 occupy space, so the byte offset is `cluster * 2`. For cluster 300 in the [example volume](specs/fat16.md), offset 600 selects byte 88 in LBA 2 and 34. The reader reuses a single 512-byte buffer, comparing only the requested little-endian word. An ATA failure returns `FAT16_ERR_IO`. Different raw values return `FAT16_ERR_FAT_MISMATCH`, even if both mean EOC.

On `FAT16_OK`, inspect `kind` before using `value`. Only `FAT16_ENTRY_NEXT` names a valid data cluster. FREE, RESERVED, BAD and EOC describe markers. A link beyond the volume returns `FAT16_ERR_INVALID_LINK`. The function does not follow links or detect cycles.

A temporary QEMU build checked entries 2, 255, 256, 300 and 8168, all marker classes, a mismatched copy, an invalid link and injected ATA failures in each copy. A host test with an ATA stub checked all 65536 word values for 1, 2 and 3 FAT copies. Normal boot still stops the FAT16 checks after geometry validation.

<a id="fat16-chain"></a>

## 17.2.3.5. Validating a file cluster chain

[fat16_validate_chain()](../src/kernel/fat16.c) takes the [BPB, layout, first cluster and file size in bytes](../include/kernel/fat16.h). Call it with IRQ0 enabled and a stable FAT. It checks the layout even for an empty file, which requires first cluster 0 and no FAT reads. For a nonempty file the first cluster must be a valid data cluster.

For positive sizes, `1 + (file_size - 1) / cluster_bytes` rounds up without overflowing at `UINT32_MAX`. If this exceeds the volume cluster count, the file cannot fit. Otherwise the loop reads at most that many [entries](#fat16-entry), comparing the copies at every step. Only EOC on the expected last cluster succeeds. A 5000-byte file with 2048-byte clusters needs three entries, for example `13 → 300 → 8168 → EOC`.

| Result | Reason |
|---|---|
| `FAT16_ERR_CHAIN_SHORT` | File cannot fit or EOC occurs too early |
| `FAT16_ERR_CHAIN_LONG` | The expected last cluster links to another cluster, including a cycle |
| `FAT16_ERR_INVALID_LINK` | Invalid start or link, free, reserved or bad cluster |
| `FAT16_ERR_FAT_MISMATCH`, `FAT16_ERR_IO` | Copies disagree or a sector read fails |

In a stable FAT, revisiting a cluster repeats the same links forever. A cycle cannot reach EOC, so the length bound rejects it without recursion, allocation or a visited set. The result does not distinguish cycles from excess allocation. No file data is read.

A temporary QEMU build checked empty, single, contiguous and fragmented chains, early EOC, extra links, cycles, invalid markers, copy mismatch and an injected ATA timeout. A host test covered 625 small chain and size combinations, all eight EOC values and a chain of 8167 clusters with and without a cycle. Both full walks used 16334 sector reads across two FAT copies.

<a id="fat16-root-entry"></a>

## 17.2.3.6. Reading one root directory entry

[fat16_read_root_entry()](../src/kernel/fat16.c) takes the BPB, layout, zero-based physical slot index and a writable [struct fat16_dir_entry](../include/kernel/fat16.h). Call with IRQ0 enabled. After validating the layout, the function requires `index < root_entries`, even when the last sector has padding. It reads one sector at `root_start + index / 16` via ATA and decodes the [32-byte record](specs/fat16.md) at offset `(index % 16) * 32`. Errors leave the output unchanged.

On `FAT16_OK`, check `kind`. A sequential caller must stop at `FAT16_DIR_END` (0x00) or the slot limit. The function does not scan earlier slots. Skip `FAT16_DIR_DELETED` (0xE5), `FAT16_DIR_LFN`, `FAT16_DIR_VOLUME` and `FAT16_DIR_UNSUPPORTED`. The latter covers unsupported short names, including the OEM escape 0x05, invalid attribute combinations and a nonzero high cluster word on a short file or directory entry.

The raw attributes are preserved. For `FAT16_DIR_FILE` and `FAT16_DIR_SUBDIR`, the result includes the low cluster word, byte size and a NUL-terminated ASCII name. The decoder trims the base and extension independently and inserts a dot only for a nonempty extension. It does not validate the cluster chain.

A temporary QEMU build read HELLO.TXT, README and LONGNAME.BIN from a synthetic root, including slots 15 and 16 across LBA 65 and 66. It also checked a subdirectory, markers and an injected ATA timeout. A host test covered all 512 slots, 32 base and extension length combinations and a 17-slot root. Normal boot still checks only the BPB and layout.

<a id="fat16-find"></a>

## 17.2.4. File lookup in the FAT16 root

[fat16_find_file()](../src/kernel/fat16.c) takes the BPB, layout, one NUL-terminated ASCII name and a writable [fat16_dir_entry](../include/kernel/fat16.h). IRQ0 must be enabled. Supply a base of 1–8 characters and optionally a dot followed by 1–3 extension characters. Empty parts, spaces, extra dots, paths and unsupported characters return `FAT16_ERR_INVALID_NAME` before disk I/O. NULL pointers return `FAT16_ERR_INVALID_ARGUMENT`.

After checking the layout the function reads each required root sector once. It shares the [slot decoder](#fat16-root-entry) with indexed access. Only regular files qualify. The key for `hello.txt` is `HELLO   TXT`. Comparison folds ASCII letters to uppercase on both sides and covers all 11 bytes. The first match returns `FAT16_OK` and the decoded on-disk name, attributes, first cluster and size. No chain or file data is read.

The end marker or slot limit returns `FAT16_ERR_NOT_FOUND` if no file matched. An ATA failure returns `FAT16_ERR_IO`. All errors preserve the output. The shell still uses RAMFS.

A temporary QEMU build found HELLO.TXT, README and LONGNAME.BIN, rejected prefix matches and ignored a record after the end marker. A host test covered all 512 positions, 32 name length combinations, an empty root, padding beyond slot 17 in a 17-entry root and an injected failure in each of 32 sectors.

<a id="fat16-read-file"></a>

## 17.2.5. Reading a complete root file

[fat16_read_file()](../src/kernel/fat16.c) takes the [BPB, layout, ASCII 8.3 name, buffer, capacity and byte counter](../include/kernel/fat16.h). Use a stable volume with IRQ0 enabled. The required counter must be separate from the buffer and inputs. It starts at zero. A NULL buffer is allowed only with zero capacity. An empty file with first cluster 0 succeeds in that case.

After [lookup](#fat16-find), insufficient space returns `FAT16_ERR_BUFFER_TOO_SMALL`. The driver [validates the chain](#fat16-chain) before reading data. On either failure the buffer stays intact. During the second pass the driver converts [clusters to LBA](#fat16-cluster-lba) and reads sectors through ATA. It rereads FAT links between clusters to avoid storing the chain. A 512-byte scratch buffer lets the driver copy only the remaining file bytes without appending NUL. On a late error, `bytes_read` counts the valid prefix. Check for `FAT16_OK` before using the result as a complete file.

A temporary QEMU build checked binary files of 0, 1, 511, 512, 513, 2047, 2048, 2049 and 5000 bytes. The last file used clusters 13, 300 and 8168. An injected failure at LBA 1291 left 3072 bytes copied. A host test injected failure at each of the 21 sector reads for this file, including directory and FAT reads, and verified the untouched suffix. The shell still uses RAMFS.

<a id="fat16-write-file"></a>

## 17.2.6.2. Same-size overwrite

[fat16_write_file()](../src/kernel/fat16.c) checks the [contract](specs/fat16.md#fat16-overwrite) before writing an existing root file. It checks the read-only bit, exact size and entire cluster chain. The second pass shares advance_cluster() with the reader. A partial final sector requires a 512-byte stack buffer to preserve its suffix. Only successful [ata_write_sector()](#ata-write) calls including cache flush count towards bytes_written. A failed sector may have changed. There is no rollback. The caller needs exclusive access and chains without shared clusters. Normal boot performs no FAT16 writes.

A temporary QEMU test covered all nine sizes in the specification. After restart, readback and the full 16 MiB image matched expectations, including both FATs and the root directory. For 5000 bytes across clusters 13 → 300 → 8168, the last 120 bytes of sector 32762 stayed intact. An injected link read failure during the second pass left 2048 confirmed bytes. A final sector read, write or flush failure left 4608. Invalid arguments, missing or read-only files, size mismatches, short chains, loops and differing FAT copies caused no writes.

<a id="fat16-free-slot"></a>

## 17.2.7.2. Finding a free root slot

[fat16_find_free_root_slot()](../include/kernel/fat16.h) implements the [name and slot check](specs/fat16.md#fat16-create-delete). With IRQ0 enabled, scan_root() reads each root sector once through ATA. It remembers the first deleted slot (0xE5) but keeps checking live names until 0x00 or root_entries. Without a deleted slot, 0x00 itself is available. Padding never counts.

Unlike [file lookup](#fat16-find), the check compares all live short names, including directories and labels, ignoring ASCII case. A match returns FAT16_ERR_NAME_EXISTS, a live long-name entry FAT16_ERR_LFN and an exhausted root FAT16_ERR_ROOT_FULL. Only success sets the zero-based index. It does not reserve the slot. Keep exclusive access through creation.

A temporary QEMU test used six 16 MiB images with 17 root slots. It checked conflicts after deletion, a full root, a live long name, a second-sector read failure, the last slot and an end marker before stale data. All images remained byte-identical.

<a id="fat16-free-space"></a>

## 17.2.7.3. Checking space for a new file

[fat16_check_free_space()](../include/kernel/fat16.h) validates the layout and shares clusters_for_size() with chain validation. Zero bytes need no clusters. Otherwise 1 + (size - 1) / cluster_bytes rounds up without overflow. A request larger than the data area returns FAT16_ERR_NO_SPACE without reading the FAT.

With IRQ0 enabled and a stable volume, scan valid cluster numbers from 2 in ascending order. [fat16_read_entry()](#fat16-entry) checks all copies for each visited entry. Count only zero words. Stop at the first error or as soon as enough space is found. Exhaustion returns FAT16_ERR_NO_SPACE. Success neither reserves clusters nor checks the unvisited suffix or [root slot](#fat16-free-slot).

Six disposable QEMU images remained byte-identical. Tests covered fragmented space, exhaustion, a copy mismatch, a read failure, the last free cluster and an invalid link. Without caching, reaching cluster 8168 took 16334 sector reads for two copies.

<a id="fat16-write-entry"></a>

## 17.2.7.4. Updating one FAT word

[fat16_write_entry()](../include/kernel/fat16.h) requires exclusive access and IRQ0 enabled. [fat16_read_entry()](#fat16-entry) validates the cluster and compares its word across every copy before any writes. Bad and reserved markers are protected. The 32-bit input must be zero, another valid data cluster or EOC (0xFFF8–0xFFFF). Invalid links return FAT16_ERR_INVALID_LINK. An unchanged value needs no write. The caller must prevent longer cycles and shared chains.

For each copy, read its own sector, replace the two little-endian bytes at (2 × cluster) mod 512, then [write and flush](#ata-write). Stop at the first I/O error with FAT16_ERR_IO. No rollback. Inspect all copies before further writes.

Six temporary QEMU images passed full byte comparisons. Entries 255 and 256 tested opposite sides of a sector boundary. A deliberately different neighboring word stayed intact. Preflight read failure and mismatch caused no writes. A first flush error or second-pass read failure on copy two left only copy one changed. An injected status error after the second transfer left both copies changed. These outcomes depend on when the device fails.

<a id="fat16-allocate-chain"></a>

## 17.2.7.5. Allocating and initializing a chain

[fat16_allocate_chain()](../include/kernel/fat16.h) takes the BPB, layout, source buffer, byte count and a separate output pointer. Keep IRQ0 enabled and hold exclusive access throughout creation. After the [space check](#fat16-free-space), an empty file returns cluster 0 without writes and permits a null buffer. Otherwise scan free clusters again in ascending order. Write and flush every data sector, zeroing unused bytes through the end of the last cluster. [Set EOC](#fat16-write-entry) (0xFFFF) in every copy before linking the previous cluster to this one. The loop retains the first and previous cluster numbers without allocating a list.

Only success updates the output. The caller still needs to publish the directory entry. Until then even a complete chain is unreachable. After a late error inspect the volume before further writes. There is no rollback.

A temporary QEMU harness compared nine complete 16 MiB images against expected bytes. Test sizes were 0, 2048, 2049 and 5000 bytes. With 2048-byte clusters, 5000 bytes used 2 → 5 → 9 → EOC and 1144 bytes of zero padding. A shortage or preflight mismatch caused no writes. Tests injected read, write and flush failures. A read failure after write 13 left FAT[2] equal to 5 in the first copy and 0xFFFF in the second. The root stayed unchanged.

<a id="fat16-create-file"></a>

## 17.2.7.6. Creating a root file

[fat16_create_file()](../include/kernel/fat16.h) accepts the BPB, layout, ASCII 8.3 name, source buffer and byte count. Keep IRQ0 enabled and hold exclusive access throughout. A null buffer requires zero size. After [finding a free slot](#fat16-free-slot), prepare its sector in memory and [allocate the chain](#fat16-allocate-chain). The new entry stores the uppercase padded name, archive bit, first cluster and size. Dates default to 1980-01-01 and times to zero. Empty files start at cluster 0.

When replacing the end marker, clear the following slot's first byte if the slot exists. Include this change in the same sector write or flush the following sector first. Reusing a deleted slot leaves the next slot alone. Publish the directory entry last. See the [failure rules](specs/fat16.md#fat16-create-delete). Inspect the volume before retrying after an I/O error.

A temporary QEMU harness compared nine full 16 MiB images. NEW.TXT survived restart with all 5000 bytes across clusters 2 → 5 → 9. Empty files exercised deleted slots, same-sector end markers and the final root slot. Invalid names, duplicates, a full root and insufficient space caused no writes. A failed read of the next directory sector left an unreachable chain. Injected final write status and flush errors left the entry visible despite FAT16_ERR_IO.

<a id="fat16-delete-file"></a>

## 17.2.7.7. Deleting a root file

[fat16_delete_file()](../include/kernel/fat16.h) accepts the BPB, layout and ASCII 8.3 name. Require IRQ0, exclusive access and disjoint chains. The root scan returns the regular file and its slot, checking through the end for live long names and duplicate matching files. Reject read-only files and [validate the chain](#fat16-chain) before writing.

Set only the first name byte to 0xE5 and flush the sector. For each cluster save the next link if needed, then [clear the current word](#fat16-write-entry) in all copies. Empty files need only the directory change. Data sectors remain readable until reused. On error stop and inspect the volume. A late failure can leave unreachable clusters or inconsistent FAT copies.

A temporary QEMU test compared eleven full 16 MiB images. The deleted file stayed absent after restart. A new file reused slot 16 and cluster 2. Tests covered empty files, read-only files, a long name after the target, short and cyclic chains, conflicting copies and injected ATA failures. A directory flush error prevented all FAT writes.

<a id="fat16-info"></a>

## 17.2.8.2. FAT16 geometry in the Shell

The help command lists [`fat info`](specs/fat16.md#fat16-shell). In the [Shell](../src/kernel/shell/shell.c), shell_cmd_fat() checks the exact subcommand and argument count first. A zero ata_sector_count() means the disk is unavailable. Otherwise, with IRQ0 enabled for ATA timeouts, fat16_read_bpb() reads LBA 0 afresh and fat16_compute_layout() validates geometry. The command neither checks chains nor writes to disk.

QEMU checks covered a missing disk, blank image, invalid BPB, undersized FAT, FAT12 range, invalid layout and valid FAT16 geometry. The 16 MiB example reported root LBA 65, data LBA 97 and 8167 clusters. Hashes of all six images stayed unchanged. Tests also covered help, syntax errors and RAMFS touch, write and cat.

<a id="fat16-ls"></a>

## 17.2.8.3. Listing FAT16 root files

The `fat ls` command takes no arguments and shares the [fat info](#fat16-info) geometry check. shell_fat_ls() reads [root entries](#fat16-root-entry) by index until FAT16_DIR_END or root_entries. For FAT16_DIR_FILE it prints the short name and byte size in directory order. It skips directories, volume labels, deleted, long-name and unsupported entries. Chains are not checked. On failure the partial listing remains visible followed by an error and the prompt.

QEMU checks covered an empty root, crossing a sector boundary, a full 17-slot root, skipping data after the end marker and an injected second-sector read failure. Image hashes stayed unchanged.

<a id="fat16-cat"></a>

## 17.2.8.4. Displaying a FAT16 file

After geometry validation, `fat cat <name>` calls shell_fat_cat(). It [reads the entire file](#fat16-read-file) into a static 4096-byte Shell buffer off the kernel stack. Only on success does it send printable ASCII and LF to vga_putchar(), replacing other bytes with dots. The byte count controls output, so an embedded NUL cannot terminate it. A nonempty file without a final LF gets a newline before the prompt.

QEMU checks covered empty and binary files, a fragmented 4096-byte file, rejection at 4097 bytes, invalid and missing names, short and cyclic chains, an invalid link and conflicting FAT copies. An injected ATA failure in the second cluster produced no partial file output. Image hashes stayed unchanged.

<a id="fat16-touch"></a>

## 17.2.8.5. Creating an empty FAT16 file

After argument and geometry checks, `fat touch <name>` calls [fat16_create_file()](#fat16-create-file) with a null buffer and size 0. No clusters are allocated. Success returns directly to the prompt. An existing name, a full root and live long names produce distinct errors.

Creation returns FAT16_ERR_IO for both early read failures and late write failures. On either result the Shell blocks further FAT16 writes until restart. Inspect the image first. This guard applies only to the Shell. Reads remain possible if ATA stays online.

In QEMU, TEST.TXT survived restart. Tests covered deleted slot reuse, duplicate names, a full root, syntax errors and RAMFS. After an injected error following a completed write, `fat ls` showed the file and the next `fat touch` was blocked. Full images matched expected bytes.

<a id="fat16-create"></a>

## 17.2.8.6. Creating a FAT16 text file

The command `fat create <name> <text...>` requires 1 to 13 text words. The shell_join_words() helper shared with RAMFS write joins words with one space. Joining cannot increase the input length, so the result fits a 128-byte line buffer. Pass the exact byte count to [fat16_create_file()](#fat16-create-file) without NUL or a trailing newline. Creation I/O failures trigger the same write guard as [fat touch](#fat16-touch).

In QEMU, TEST.TXT retained all 13 bytes of `hello houston` after restart. Tests covered lines of 127 and 128 bytes, 13 and 14 words, a duplicate, a full root and insufficient clusters. An injected error after the directory write blocked both creation commands. Images matched expected bytes.

<a id="fat16-write"></a>

## 17.2.8.7. Overwriting a FAT16 file from the Shell

The command `fat write <name> <text...>` joins words as in [fat create](#fat16-create) and passes the text to [fat16_write_file()](#fat16-write-file). It requires an existing writable file of exactly the same size. The input line limit keeps the text shorter than one sector. On an I/O failure during overwrite the Shell reports the confirmed byte count and blocks FAT16 write, create and touch until restart. Inspect the image before reuse.

In QEMU, TEST.TXT contained `hello earth` instead of `hello world` after restart. The other 501 sector bytes, directory and both FAT copies stayed intact. Tests covered shorter and longer text, read-only and missing files, a cycle and FAT disagreement. An injected error after the sector write left the new text readable with 0 of 11 bytes confirmed.

<a id="fat16-rm"></a>

## 17.2.8.8. Deleting a FAT16 file from the Shell

The command `fat rm <name>` takes one ASCII 8.3 name and calls [fat16_delete_file()](#fat16-delete-file) after geometry validation. Success returns to the prompt. The file disappears from the directory and its data stays on disk until the clusters are reused. An I/O error during deletion blocks FAT16 touch, create, write and rm in the Shell until restart. Check the image before further writes.

In QEMU, deleting the 5000-byte TEST.TXT freed clusters 2, 5 and 9 in both FAT copies. The file stayed absent after restart. NEW.TXT reused its slot and cluster 2 while KEEP.TXT remained intact. An injected error after the directory write hid the name but left the chain allocated. All four modifying commands were blocked. Images matched expected bytes.

<a id="fat16-image"></a>

## 17.3.1. FAT16 test image

Run `gmake disk-fat16` on macOS or `make disk-fat16` on Linux. The script `scripts/create_fat16.py` opens `build/fat16.img` for exclusive creation. The volume starts at LBA 0 without a partition table. GRUB boots the kernel from the ISO. QEMU attaches the image as the primary IDE master.

The `boot_sector()` function builds the BPB and 55 AA signature. The `create_image()` function writes identical 32-sector FATs at LBAs 1 and 33, the root directory at LBA 65 and data starting at LBA 97. After metadata, the 32,768 sectors of 512 bytes leave room for 8,167 full four-sector clusters. On reuse, `main()` checks file type, hard link count, size and the first sector. It preserves the remaining contents without validating them. It rejects symlinks for build and the image.

In QEMU with 64 MiB RAM and `-snapshot`, `fat info` confirmed the geometry and `fat ls` showed four files. The `fat cat` command printed `Hello, Houston!` from HELLO.TXT (15 bytes), the instruction line from README.TXT (43 bytes) and returned to the prompt for EMPTY.TXT (0 bytes). Host checks verified both FATs and all file contents. DATA.BIN follows chain 4 → 7 and byte i equals `i % 251` for all 4096 bytes. This chain helps detect readers that assume adjacent clusters.

<a id="fat16-read-tests"></a>

## 17.3.2. Reading FAT16 files in the kernel

Run `gmake run-fat16 FAT16_TESTS=1` on macOS or `make run-fat16 FAT16_TESTS=1` on Linux with the [initial image](#fat16-image). The test ELF is `build/fat16-tests/houston.elf`. The Boot thread unmasks IRQ0 on the PIC and enables interrupts so PIT ticks drive ATA timeouts. It runs `fat16_run_tests()` instead of the Shell and enters the halt loop after reporting the result.

After ATA initialization and geometry checks, the test calls `fat16_read_file()` for four files. HELLO.TXT uses an exact capacity and README.TXT uses a larger buffer. The test checks lengths and text, including the LF in README.TXT. EMPTY.TXT uses NULL and zero capacity. For DATA.BIN the test checks the 4 → 7 link and compares each byte with `i % 251`. The static 4096-byte buffer stays off the stack.

All four checks passed in QEMU with 64 MiB RAM, ending with `[FAT16 TEST] SUCCESS`. The image remained byte-for-byte identical without `-snapshot`. In a separate copy, replacing the first byte of cluster 7 with 0xFF produced the expected `[FAT16 TEST] FAIL DATA.BIN offset 2048`.

<a id="fat16-write-tests"></a>

## 17.3.3. Writing FAT16 files in the kernel

Run `gmake run-fat16 FAT16_WRITE_TESTS=1` on macOS or `make run-fat16 FAT16_WRITE_TESTS=1` on Linux with the [initial disposable image](#fat16-image). Objects, ELF and ISO reside in `build/fat16-write-tests/`. The Makefile passes `-snapshot` to QEMU. Temporary changes disappear on normal exit. When launching the ISO manually, this protection depends on the QEMU options.

As in the [read tests](#fat16-read-tests), the Boot thread enables IRQ0 for ATA timeouts. This build uses `fat16_run_tests()` from `fat16_write_test.c` to create ZERO.TXT without a cluster, check its directory entry and delete it. The test then creates a 4097-byte WRITE.BIN and overwrites it at the same length. The first pattern is `i % 251` and the second is `(i + 1) % 251`. After each operation it checks the size, chain 5 → 6 → 8 and every byte read back. The final byte starts the third cluster, skipping cluster 7 owned by DATA.BIN.

The `fats_match()` function compares all 32 sectors of each FAT copy before testing and after creating, overwriting and deleting WRITE.BIN. After deletion the test checks that the name is absent, all three clusters are free and all 4096 bytes of DATA.BIN are intact. QEMU with 64 MiB RAM reported `[FAT16 WRITE] SUCCESS`. The base image remained byte-for-byte identical after exit. Persistence across restarts requires a separate check.

<a id="fat16-error-tests"></a>

## 17.3.4. FAT16 operation errors and malformed chains

Run `gmake run-fat16 FAT16_ERROR_TESTS=1` on macOS or `make run-fat16 FAT16_ERROR_TESTS=1` on Linux with the [initial image](#fat16-image). Build artifacts reside in `build/fat16-error-tests/`. Only this configuration redirects FAT16 calls to ATA through linker wrappers in `fat16_error_test.c`. After a successful ATA PIO sector read the test changes one 16-bit word in memory. The write wrapper counts and blocks attempts. QEMU also receives `-snapshot`.

The test checks missing MISSING.TXT, a 4095-byte buffer for DATA.BIN, duplicate creation of data.bin, invalid names A/B.TXT and TOOLONG99.TXT and an attempted one-byte shrink. For each case below, reading, overwriting and deleting DATA.BIN must return the listed code. A rejected read leaves the buffer filled with 0xFF. Read and write byte counts remain zero.

| Injected FAT value | Expected result |
|---|---|
| Both copies, FAT[4] = 0 or 0xFFF7 | `FAT16_ERR_INVALID_LINK` |
| Both copies, FAT[4] = 0xFFFF | `FAT16_ERR_CHAIN_SHORT` |
| Both copies, FAT[7] = 4 | `FAT16_ERR_CHAIN_LONG` |
| Second copy only, FAT[7] = 0 | `FAT16_ERR_FAT_MISMATCH` |

The file size bounds traversal to two clusters. In the 4 → 7 → 4 cycle, another link in place of the end marker makes the chain too long. After disabling injection the test verified all 4096 bytes. QEMU with 64 MiB RAM reported `[FAT16 ERROR] Write attempts: 0` and `[FAT16 ERROR] SUCCESS`. The image remained byte-for-byte identical. The test models metadata faults in memory and does not simulate physical device failure.

<a id="fat16-persistence"></a>

## 17.3.5. Persistence across QEMU launches

Use a separate [initial FAT16 image](#fat16-image) without KEEP.TXT. For each row, boot the standard kernel with `gmake run-fat16` on macOS or `make run-fat16` on Linux. Leave test modes and `-snapshot` disabled. Exit QEMU completely after the Shell prompt returns. Use the same image file for all four launches.

| Launch | Shell commands in order | Result |
|---|---|---|
| 1 | `fat create keep.txt first boot`, `fat cat keep.txt` | `first boot`, 10 bytes |
| 2 | `fat cat keep.txt`, `fat write keep.txt next stage`, `fat cat keep.txt` | First `first boot`, then `next stage`, 10 bytes |
| 3 | `fat cat keep.txt`, `fat rm keep.txt`, `fat ls` | Read `next stage`. The four original files remained visible after deletion |
| 4 | `fat cat keep.txt`, `fat ls`, `fat cat hello.txt` | `Error: File not found`, four original files and `Hello, Houston!` |

With 64 MiB RAM in QEMU, all 16 MiB of the image matched the expected state byte for byte after each exit. Creation set the fifth root directory entry to cluster 5 (LBA 109). Both FATs stored 0xFFFF at index 5. Overwriting preserved the directory and FATs. Deletion changed the first directory entry byte for KEEP.TXT to 0xE5 and cleared FAT[5] in both copies. The free cluster retained `next stage`. On the next boot the directory no longer exposed the file. This check covers normal QEMU exit. Power loss during writes remains untested.

<a id="stage17-acceptance"></a>

## Stage 17 acceptance. ATA PIO and FAT16

The [stage 17](roadmap.md) criterion passed on a disposable IDE disk in QEMU i386 with 64 MiB RAM. All six builds completed without compiler warnings. Checks with `i686-elf-readelf -h`, `i686-elf-grub-file --is-x86-multiboot` and `i686-elf-nm -u` confirmed ELF32 for Intel 80386, Multiboot 1 and no undefined symbols. Results from 12 launches were checked against the VGA text buffer at `0xB8000`.

| GNU Make invocation | Result |
|---|---|
| `run`, `run-disk`, `run-fat16` | The Shell started in all three cases. No disk gave `No device detected`, a blank disk gave `Invalid boot signature` and FAT16 gave `Volume geometry valid` |
| `run-fat16 FAT16_TESTS=1` | [Read](#fat16-read-tests) four files including fragmented DATA.BIN |
| `run-fat16 FAT16_WRITE_TESTS=1` | [Creation, overwrite and deletion](#fat16-write-tests) passed and both FAT copies matched |
| `run-fat16 FAT16_ERROR_TESTS=1` | [Errors](#fat16-error-tests) detected with 0 write attempts |
| `run RAMFS_TESTS=1`, `run FS_TESTS=1` | 60/60 and 16/16, both reported `Frame leak: 0` |
| Four standard boots without `-snapshot` | [Persistence](#fat16-persistence) confirmed by comparing all 16 MiB after each exit |

The driver expects a single primary IDE master with LBA28 and 512-byte sectors. Writes require FLUSH CACHE. FAT16 operations require exclusive access and disjoint chains. Root files use ASCII 8.3 names and overwrites preserve length. Acceptance excludes physical disks, cross-linked files and power failures.
