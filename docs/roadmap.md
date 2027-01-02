# Roadmap for the Houston i386 teaching kernel

**English** · [Русский](ru/roadmap.md)

> **Goal** — Build a small, readable kernel in stages while studying x86 architecture, booting, memory, interrupts, drivers and core OS mechanisms.
>
> **Current status.** The basic VMM and its integration tests have been accepted. Structural refactoring R1–R6 is complete. Interrupt testing covers the current project requirements. The heap starts with one free 64 KiB block. `kmalloc()` uses the first suitable block and keeps a free remainder of at least 16 bytes when possible. `kfree()` makes a block available for reuse. Adjacent free blocks merge on release. Each new task or subtask requires explicit user approval. Stage 15 is complete. The standard shell runs in Boot without preemption.

## Accepted results and current sequence

The original section and milestone numbers are preserved. Individual assignments may use different stage numbers. The summary describes accepted work. The checkboxes below track individual items in the original plan. See the [architecture](architecture.md) for the running kernel.

| Accepted result | Original plan section |
|---|---|
| Initial ELF boot through GRUB, stack setup, C entry and text output | 2–3 |
| GDT, IDT and diagnostics for DE, UD, GP and PF | 4–5 |
| Multiboot 1 and physical memory map | 8 |
| PMM frame allocation, reservation and release | 9 |
| Paging, recursive mapping, VMM and explicit release of empty tables | 10 |
| Stage 7.7. Eight VMM integration tests with 32, 64 and 128 MiB | Verification of subsystems in sections 9–10 |

QEMU tests verified hardware delivery of IRQ0 and mask control for all 16 PIC lines. At step 12.1.3 masks 0xFD/0xFF enabled only IRQ1. Since step 13.2.3 the standard kernel enables IRQ0 and IRQ1 (0xFC/0xFF). Memory tests retain IF=0 and 0xFF/0xFF. Step 12.1.4 decodes ordinary Set 1 events and skips extended keys. Step 12.1.5 adds US ASCII conversion. Step 12.1.6 adds both Shift keys and Caps Lock. In step 12.1.7 main Enter and Backspace produce LF and BS. Step 12.1.8 adds a 255-character queue with reads at `IF=0`. Step 12.1.9 preserves IF and allows reads with `IF=1`.

### Structural refactoring

| Stage | Task | Status |
|---|---|---|
| R1 | Organize the project root | Complete |
| R2 | Reorganize CPU and paging code | Complete |
| R3 | Reorganize interrupts and diagnostics | Complete |
| R4 | Standardize build paths | Complete |
| R5 | Organize and update documentation | Complete |
| R6 | Run regression tests with 32, 64 and 128 MiB | Complete |

R6 results across 32, 64 and 128 MiB of RAM — 24/24 VMM integration tests, 768/768 repeated lifecycles and 192/192 page table operations. Physical frame leaks — 0. New functional regressions — 0.

### Interrupt subsystem

| Stage | Task | Status | Commit |
|---|---|---|---|
| F1 | Fix the `outb()` ABI | Complete | `25a1100678f903390dc532cbde6711608913a443` |
| F2 | Fix the common IRQ stub and centralize EOI | Complete | `2aef1e5987b7d7f55f8495360d4f06c620fe9989` |
| F2.1 | Handle spurious IRQ7 and IRQ15 | Complete | `af944f22370cae55e6cb4b3938681f1b79201b3e` |
| F3.1 | Fix slave PIC ICW3 | Complete | `891598d51999c39570814c8b60a792dcde295cf1` |
| F3 | Test PIC and PIT functionality, 10/10 checks | Complete | Tested `891598d` without a separate commit |

### Next stage

Stage 15 is complete. See [Ring 3, TSS and syscall acceptance](architecture.md#stage15-acceptance). Step 16.1.1 defines the [RAMFS file structure](architecture.md#ramfs-file). Step 16.1.2 defines the [directory structure](architecture.md#ramfs-dir). Step 16.1.3 defines [RAMFS limits](architecture.md#ramfs-limits). Step 16.1.4.1 initializes the [RAMFS root](architecture.md#ramfs-root). Step 16.1.4.2 implements [name validation](architecture.md#ramfs-name). Step 16.1.4.3 implements [directory entry lookup](architecture.md#ramfs-lookup). Step 16.1.4.4 implements [RAMFS memory accounting](architecture.md#ramfs-memory). Step 16.1.4.5 implements [empty file creation](architecture.md#ramfs-create-file). Step 16.1.4.6 completes [file creation verification](architecture.md#ramfs-tests). Step 16.1.5 implements [file reading](architecture.md#ramfs-read). Step 16.1.6.1 defines the [write contract](architecture.md#ramfs-write). Step 16.1.6.2 implements [buffer growth](architecture.md#ramfs-growth). Step 16.1.6.3 implements [data writes](architecture.md#ramfs-write-data). Step 16.1.6.4 completes [write and read verification](architecture.md#ramfs-write-tests). Step 16.1.7.1 defines the [file deletion contract](architecture.md#ramfs-delete). Step 16.1.7.2 implements [file deletion](architecture.md#ramfs-delete-impl). Step 16.1.7.3 completes [deletion and memory reclamation tests](architecture.md#ramfs-delete-tests). Step 16.1.8.1 defines the [subdirectory creation contract](architecture.md#ramfs-create-dir). Step 16.1.8.2 implements [subdirectory creation](architecture.md#ramfs-create-dir-impl). Step 16.1.8.3 passed the [directory creation tests](architecture.md#ramfs-dir-tests). Step 16.1.9.1 defines the [directory listing contract](architecture.md#ramfs-get-entry). Step 16.1.9.2 implements [indexed entry lookup](architecture.md#ramfs-get-entry-impl). Step 16.1.9.3 passed the [listing tests](architecture.md#ramfs-list-tests). Section 16.1 is complete. Step 16.2.1 defines the [common file interface](architecture.md#fs-api). Step 16.2.2 implements [absolute path validation](architecture.md#fs-validate-path). Step 16.2.3 implements [object and parent lookup](architecture.md#fs-resolve). Step 16.2.4 implements [file and directory creation by path](architecture.md#fs-create). Step 16.2.5 implements [reads and writes by path](architecture.md#fs-io). Step 16.2.6 implements [file removal by path](architecture.md#fs-remove). Step 16.2.7 implements [directory listing by path](architecture.md#fs-list). Step 16.2.8 passed the [common interface integration tests](architecture.md#fs-tests). Section 16.2 is complete. Step 16.3.1 defines the [file command contracts](architecture.md#shell-fs). Step 16.3.2 implements [FS error reporting](architecture.md#shell-fs-errors). Step 16.3.3 adds [mkdir](architecture.md#shell-mkdir). Step 16.3.4 adds [touch](architecture.md#shell-touch). Step 16.3.5 adds [write](architecture.md#shell-write). Step 16.3.6 adds [cat](architecture.md#shell-cat). Step 16.3.7 adds [ls](architecture.md#shell-ls). Step 16.3.8 adds [rm](architecture.md#shell-rm). Stage 16 is complete. See [shell and RAMFS acceptance results](architecture.md#stage16-acceptance). Step 17.1.1 selects [ATA PIO](architecture.md#ata-pio). Step 17.1.2 documents the [ATA PIO protocol](specs/ata_pio.md). Step 17.1.3 adds [16-bit port I/O](architecture.md#word-io) for sector transfers. Step 17.1.4 adds [disk identification](architecture.md#ata-identify). Step 17.1.5 adds [sector reads](architecture.md#ata-read). Step 17.1.6 adds [sector writes](architecture.md#ata-write). Step 17.1.7 adds [ATA result codes](architecture.md#ata-results). Step 17.1.8 adds the [test disk](architecture.md#test-disk). Section 17.1 is complete. Step 17.2.1 selects [FAT16](decisions/fat16.md). Step 17.2.2 describes the [FAT16 format](specs/fat16.md). Step 17.2.3.1 reads the [boot sector and BPB](architecture.md#fat16-bpb). Step 17.2.3.2 checks the [volume geometry](architecture.md#fat16-layout). Step 17.2.3.3 maps [clusters to LBA](architecture.md#fat16-cluster-lba). Step 17.2.3.4 reads [one FAT entry](architecture.md#fat16-entry). Step 17.2.3.5 validates [file cluster chains](architecture.md#fat16-chain). Step 17.2.3.6 reads [root directory entries](architecture.md#fat16-root-entry). Step 17.2.4 adds [file lookup](architecture.md#fat16-find). Step 17.2.5 adds [whole-file reads](architecture.md#fat16-read-file). Step 17.2.6.1 defines [same-size overwrite](specs/fat16.md#fat16-overwrite). Step 17.2.6.2 implements [file overwrite](architecture.md#fat16-write-file). Step 17.2.7 added file creation and deletion. Step 17.2.8 added Shell commands. Step 17.3.1 prepared the [FAT16 test image](architecture.md#fat16-image). Step 17.3.2 passed the [read tests](architecture.md#fat16-read-tests). Step 17.3.3 passed the [write tests](architecture.md#fat16-write-tests). Step 17.3.4 passed the [FAT16 error tests](architecture.md#fat16-error-tests). Step 17.3.5 verified [persistence across QEMU launches](architecture.md#fat16-persistence). Section 17.3 checks are complete. [Stage 17 acceptance checks](architecture.md#stage17-acceptance) passed.

---

## 0. Principles and fixed constraints

### 0.1. Project goals

- [x] Build a kernel that boots through GRUB in QEMU.
- [ ] Implement memory management, exception and interrupt handling, drivers, a console, multitasking, user mode and a file system in stages.
- [ ] Study how each subsystem works before accepting generated code.
- [ ] Keep the code minimal and easy to follow.

### 0.2. Architectural constraints

| Parameter | Decision |
|---|---|
| ISA | i386 / 32-bit x86 |
| CPU mode | Protected Mode |
| Language | GNU C99 |
| Assembly | NASM in separate `.asm` files |
| Bootloader | GRUB 2 |
| Boot protocol | Multiboot 1 |
| Kernel format | ELF |
| Cross compiler | i686-elf-gcc |
| Linker | i686-elf-ld |
| Emulator | QEMU System i386 |
| Debugger | GDB |
| Paging | 32-bit, non-PAE |
| Page size | 4096 bytes |
| Address space | 32-bit, limited to addresses below 4 GiB |
| Initial mapping | Identity mapping |
| Kernel | Freestanding |
| Standard library | No libc |
| C++ | Do not use |
| SMP | Outside the initial project scope |
| GUI | No plans |
| USB | No plans |
| x86-64/long mode | No plans |

**Important.** A 4 GiB address space does not imply 4 GiB of installed RAM. Use the GRUB memory map to identify reserved regions and actual usable ranges.

### 0.3. Division of work between C and assembly

Use assembly files for architecture-specific operations.
- Entry point and low-level startup
- Loading and reloading the GDT and IDT
- GDTR and IDTR operations
- Interrupt entry and return
- Access to control registers CR0/CR2/CR3/CR4
- Enabling paging
- Context switching
- Entering Ring 3 and returning
- CPU control, IRQ and halt instructions that require assembly

Use C for the following tasks.
- Kernel logic
- Algorithms
- Data structures
- Memory management
- Handlers
- Drivers
- Scheduler
- Shell
- File system

Use inline assembly only with justification. Prefer assembly functions callable from C with a documented ABI.

### 0.4. Agent workflow

- [ ] Work on **one task at a time**.
- [ ] Before starting, describe the goal, underlying principles, plan, files and tests.
- [ ] Obtain approval before installing packages or changing system settings.
- [ ] Obtain permission before running destructive commands or modifying files outside the repository.
- [ ] Leave future subsystems for their scheduled stages.
- [ ] Wait for confirmation before starting the next task.
- [ ] Report only tests actually run.
- [ ] Report the results and stop after each task.
- [ ] Explain the options and wait for approval before major architectural changes.

### 0.5. Definition of done for each task

A task is complete only when all of the following hold.
- [ ] The implementation covers the minimum scope required.
- [ ] The build succeeds or the blocker is documented in detail.
- [ ] Relevant tests and checks have run.
- [ ] The report accurately describes the test results.
- [ ] Documentation is up to date where needed.
- [ ] The agent has explained the code, key decisions and limitations.
- [ ] The agent has proposed the next small task and **left it unstarted**.
- [ ] The user has approved continuing.

---

## 1. Project organization and tools

### 1.1. Linux environment check

- [ ] Identify the Linux distribution and version.
- [ ] Check for Make.
- [ ] Check NASM.
- [ ] Check QEMU System i386.
- [ ] Check GDB.
- [ ] Check GRUB tools and ISO utilities.
- [ ] Check GNU Binutils.
- [ ] Check for the i686-elf toolchain.
- [ ] List missing components.
- [ ] Propose installation and wait for permission before installing.

**Acceptance criterion.** The environment readiness report is clear and the user has agreed on how to install missing tools.

### 1.2. Cross-toolchain

- [ ] Prepare or build i686-elf GCC and Binutils if missing.
- [ ] Verify the target triple.
- [ ] Compile a test C file.
- [ ] Assemble NASM code into ELF32.
- [ ] Verify the linker.
- [ ] Document toolchain setup.

**Acceptance criterion.** The compiler and linker operate independently of the host libc and ABI, and an i386 build has been verified.

### 1.3. Repository

- [x] Create the directory structure with only the files needed now.
- [x] Add `AGENTS.md`.
- [x] Add `docs/roadmap.md`.
- [x] Add `README.md`.
- [x] Add `.gitignore`.
- [x] Initialize Git with user approval.
- [x] Commit the initial state.

**Acceptance criterion.** The project is organized and agent instructions are available at the root.

---

## 2. Minimal bootable kernel

### 2.1. ELF and linker script

- [ ] Study ELF in the context of a kernel.
- [x] Create a minimal linker script.
- [x] Define the entry point.
- [x] Specify Multiboot header placement.
- [x] Define the essential text, rodata, data and bss sections.
- [x] Build an ELF32 image.
- [ ] Inspect it with readelf and objdump.
- [ ] Check section addresses and the entry point.

**Acceptance criterion.** The kernel ELF is valid and its structure is understood and documented.

### 2.2. Multiboot 1 and GRUB

- [ ] Study Multiboot 1 requirements.
- [x] Add the Multiboot header.
- [x] Verify that GRUB recognizes the kernel.
- [x] Create a minimal `grub.cfg`.
- [x] Create an ISO.
- [x] Run GRUB in QEMU.

**Acceptance criterion.** GRUB loads the kernel ELF. The entry point may still be minimal.

### 2.3. Entry point and stack

- [x] Create the startup assembly file.
- [x] Identify the CPU state guaranteed by Multiboot 1.
- [x] Set up and align the initial stack.
- [x] Prepare arguments and data for C.
- [x] Call `kernel_main`.
- [x] Implement a safe halt loop.
- [x] Avoid repeating CPU mode transitions already performed by GRUB.
- [ ] Check the entry point in GDB.

**Acceptance criterion.** The kernel reliably reaches `kernel_main()`.

### 2.4. Minimal build and run workflow

- [x] Create a Makefile.
- [x] Add build, ISO and run targets.
- [x] Make the run target start QEMU.
- [x] Verify a cold boot.
- [x] Verify build repeatability.
- [x] Document the build and run workflow.

**Stage acceptance criterion.** GRUB loads the minimal kernel ELF and it runs in QEMU.

---

## 3. Basic VGA console

### 3.1. Character output

- [ ] Study VGA text mode, video memory and the character and attribute format.
- [x] Create a minimal console interface.
- [x] Implement character output.
- [x] Implement string output.
- [x] Handle newlines.
- [x] Implement screen clearing.
- [ ] Implement cursor positioning if using a hardware cursor.
- [x] Implement scrolling.
- [x] Handle backspace in console output if needed.

### 3.2. Formatted output

- [x] Support the formats the kernel needs for strings, characters, signed and unsigned integers and hexadecimal values.
- [x] Avoid copying a full printf implementation unnecessarily.
- [ ] Test boundary values.
- [x] Verify address and register output.

**Acceptance criterion.** The kernel can display diagnostics and errors on the text console.

---

## 4. GDT and segmentation

### 4.1. Theory

- [ ] Study i386 segmentation.
- [ ] Study descriptors, selectors, bases, limits and flags.
- [ ] Study the flat memory model.
- [ ] Study GDTR.

### 4.2. Implementation

- [x] Define a minimal GDT.
- [x] Create the kernel code descriptor.
- [x] Create the kernel data descriptor.
- [x] Write an assembly routine to load the GDT.
- [x] Perform the jump needed to reload CS.
- [x] Reload the remaining segment registers.
- [x] Verify operation after loading the new GDT.
- [x] Document selectors and descriptors.

**Acceptance criterion.** The kernel uses its own minimal GDT with a flat memory model.

---

## 5. IDT and CPU exceptions

### 5.1. IDT

- [ ] Study the IDT and interrupt gates.
- [ ] Study IDTR.
- [x] Define the IDT entry format.
- [x] Create the table.
- [x] Write an assembly function to load IDTR.
- [x] Prepare handlers and their interfaces.

### 5.2. Exceptions

- [x] Create assembly stubs for exceptions.
- [x] Account for exceptions with and without error codes.
- [x] Define a common interrupt frame format.
- [x] Pass the frame to C.
- [x] Implement diagnostic output.
- [x] Handle divide errors.
- [x] Handle invalid opcodes.
- [x] Handle general protection faults.
- [x] Handle page faults initially with diagnostics. Paging will be enabled later.
- [ ] Add other major exceptions as needed.
- [x] Halt the CPU safely on critical errors.

### 5.3. Verification

- [ ] Create a division-by-zero test.
- [ ] Test invalid opcodes if safe in the test environment.
- [ ] Check the error code and frame.
- [ ] Verify that fatal exceptions halt the CPU correctly.
- [ ] Verify that the handler never returns incorrectly.

**Acceptance criterion.** The kernel catches and diagnoses the main CPU exceptions.

---

## 6. PIC and hardware IRQs

### 6.1. PIC

- [x] Study the 8259 PIC and IRQs.
- [x] Study IRQ remapping.
- [x] Implement PIC remapping.
- [x] Configure IRQ masks.
- [x] Implement end-of-interrupt (EOI) signaling.
- [x] Implement mask control.
- [x] Document IRQ mappings.

### 6.2. Common IRQ handling

- [x] Create assembly stubs for IRQs.
- [x] Pass the IRQ frame to C.
- [x] Keep IRQ handler registration and dispatch simple.
- [x] Verify EOI delivery.
- [x] Test masking and unmasking.

**Acceptance criterion.** The kernel receives hardware IRQs, handles them correctly and returns.

---

## 7. PIT and timekeeping

### 7.1. PIT

- [x] Study the PIT.
- [x] Configure the PIT for the selected frequency.
- [x] Implement the IRQ0 handler.
- [x] Create a tick counter.
- [ ] Ensure safe counter reads, accounting for atomicity and IRQs.
- [x] Implement a basic delay.
- [ ] Avoid busy waiting when the scheduler can already suspend a task.
- [x] Document accuracy and limitations.

### 7.2. Verification

- [x] Check tick counts.
- [x] Check the approximate frequency.
- [x] Test prolonged operation.
- [ ] Check counter overflow handling.

**Acceptance criterion.** The kernel receives regular timer events and has a basic time source.

---

## 8. Multiboot information and memory map

### 8.1. Multiboot data

- [ ] Study the Multiboot 1 information structure.
- [x] Verify the magic value and the presence of boot information.
- [x] Parse the memory map.
- [x] Parse the available fields needed by the project.
- [x] Check where the information resides in memory.
- [x] Exclude memory occupied by the kernel, boot structures and reserved regions from allocation.
- [x] Document ranges and exclusion rules.

### 8.2. Physical ranges

- [x] List usable and reserved ranges.
- [x] Limit processing to addresses representable in 32 bits.
- [x] Handle ranges crossing the 4 GiB boundary.
- [x] Account for alignment.
- [x] Account for RAM and memory holes.

**Acceptance criterion.** The kernel safely identifies usable RAM ranges from bootloader data.

---

## 9. Physical memory manager (PMM)

### 9.1. Bitmap allocator

- [ ] Study physical page allocation.
- [x] Choose a simple bitmap.
- [x] Define usable, reserved and allocated page states.
- [x] Build the bitmap from actual usable ranges.
- [x] Reserve the kernel image.
- [x] Reserve Multiboot information and related structures.
- [x] Reserve the bitmap and internal PMM structures.
- [x] Reserve all regions outside usable RAM.
- [x] Implement single-page allocation.
- [x] Implement page release.
- [x] Check address alignment and validity.
- [ ] Report memory exhaustion.
- [x] Avoid allocating PMM structures through the PMM until bootstrap initialization makes this safe.

### 9.2. Verification

- [x] Allocate several pages.
- [x] Check alignment.
- [ ] Verify address uniqueness.
- [x] Free the pages.
- [x] Test reallocation.
- [ ] Test exhaustion and recovery.
- [ ] Verify that the allocator never hands out reserved pages.

**Acceptance criterion.** The PMM safely allocates and frees 4 KiB physical pages.

---

## 10. Paging and virtual memory

### 10.1. Theory

- [ ] Study 32-bit paging.
- [ ] Study PDEs and PTEs.
- [ ] Study the directory, table and offset fields of an address.
- [ ] Study CR0.PG.
- [ ] Study CR3.
- [ ] Study CR2.
- [ ] Study the present, writable, user and other required flags.
- [ ] Study the TLB and its invalidation.
- [ ] Study page faults.

### 10.2. Bootstrap mapping

- [x] Design the mappings required to enable paging.
- [x] Avoid mapping the full 4 GiB to RAM unnecessarily.
- [x] Map code, data, stack, GDT, IDT and required boot structures.
- [x] Provide mappings for access to physical pages and page tables.
- [x] Prepare the page directory and page tables.
- [x] Load CR3.
- [x] Enable paging via CR0.
- [x] Check operation after enabling paging.
- [x] Preserve the mappings needed to continue execution safely.

### 10.3. Mapping management

- [x] Implement page table creation.
- [x] Implement virtual page mapping.
- [x] Implement unmapping.
- [ ] Implement page attribute changes.
- [x] Implement translation and mapping checks within the available mechanisms.
- [x] Invalidate the TLB when needed.
- [x] Handle absent page tables.
- [x] Handle table allocation failures.

### 10.4. Page Fault

- [x] Implement the page fault handler.
- [x] Read CR2 in assembly and pass its value to C.
- [x] Decode the error code.
- [x] Print the fault address and diagnostics.
- [x] Avoid attempting automatic recovery from every fault.
- [x] Halt in a controlled manner on fatal faults.

### 10.5. Verification

- [x] Test valid mappings.
- [x] Test unmapping.
- [x] Test access to an unmapped address separately.
- [ ] Test writable and read-only access if implemented.
- [x] Check TLB invalidation.
- [x] Verify correct operation after enabling paging.

**Acceptance criterion.** Paging works, the kernel manages 4 KiB page mappings and diagnoses page faults.

---

## 11. Kernel heap

### 11.1. Basic implementation

- [x] 11.1.1. [Define the heap region](decisions/heap.md).
- [x] 11.1.2. Allocate frames through the PMM and map them through the VMM.
- [x] Start with a simple allocator.
- [x] 11.1.3. Define the block header and alignment.
- [x] Allocate whole blocks.
- [x] Implement deallocation.
- [x] 11.1.5. Split blocks as needed.
- [x] 11.1.7. Coalesce adjacent free blocks.
- [x] 11.1.4. Implement `kmalloc` (first fit).
- [x] 11.1.6. Implement `kfree`.
- [ ] Add `krealloc`/`kcalloc` later if needed.
- [x] 11.1.8. Check for size overflow and validate the heap layout.
- [x] Detect invalid pointers as far as the design allows.
- [ ] Keep a full libc malloc implementation out of scope.

### 11.2. Verification

QEMU passed 12/12 with `HEAP_TESTS=1` at 32, 64 and 128 MiB. Stage 11 and milestone M11 have been accepted.

- [x] Allocate blocks of various sizes.
- [x] Check alignment.
- [x] Free blocks in different orders.
- [x] Test splitting and coalescing.
- [x] Test exhaustion.
- [x] Run simple stress tests.
- [x] Verify heap integrity.

**Acceptance criterion.** The kernel heap supports variable allocation sizes and includes tests and diagnostic checks.

---

## 12. PS/2 keyboard

### 12.1. Input

- [x] 12.1.1. Study the [PS/2 keyboard and i8042 controller](decisions/ps2_keyboard.md).
- [x] 12.1.2. Prepare PIC masks and IF control for an isolated IRQ1 check.
- [x] 12.1.3. Register the IRQ1 handler, check status and read scan codes.
- [x] 12.1.4. Decode make, break, repeat and extended sequences.
- [x] 12.1.5. Add a US character table without complex layouts.
- [x] 12.1.6. Support Shift and Caps Lock.
- [x] 12.1.7. Support Enter and Backspace.
- [x] 12.1.8. Implement an input ring buffer.
- [x] 12.1.9. Ensure safe exchange between the IRQ handler and the consumer.

### 12.2. Verification

- [x] Test ordinary keys.
- [x] Test Shift.
- [x] Test Backspace.
- [x] Test Enter.
- [x] Test a full buffer.
- [x] Test key repeat and break codes.
- [x] Check for data loss or corruption during processing.

**Acceptance criterion.** The kernel accepts basic keyboard input.

[Verification results for 12.2](decisions/ps2_keyboard.md) on `0517a71` confirm FIFO order for all 896 bytes read. The driver dropped three deliberate writes to a full queue as designed. Milestone M12 is accepted.

---

## 13. Kernel shell

### 13.1. Command input

- [x] 13.1.1. Create and initialize a 128-byte line buffer.
- [x] 13.1.2. Read input through the keyboard subsystem.
- [x] 13.1.3. Build a line and handle Enter and Backspace.
- [x] Limit the line to 127 printable ASCII characters.
- [x] 13.1.4. Clear the line after Enter for repeated input.
- [x] 13.1.5. Split the line on spaces in place.
- [x] Separate the command name and arguments (up to 16 words total).
- [x] 13.1.6.1. Keep VGA cursor positions in sync across wrapping and scrolling.
- [x] 13.1.6.2. Display the shell prompt and echo input, Enter and Backspace.

### 13.2. Commands

Initial commands
- [x] 13.2.1. Command dispatch and `help`.
- [x] 13.2.2. `clear`
- [x] 13.2.3. `ticks`
- [x] 13.2.4.1. Implement and test `heap_get_stats()`.
- [x] 13.2.4.2. `mem`
- [x] 13.2.5.3. `reboot`
- [x] 13.2.6. `halt`

Additional commands after later stages
- [ ] `tasks`
- [ ] `ls`
- [ ] `cat`
- [ ] `run`

### 13.3. Verification

- [x] Test an unknown command.
- [x] Test an empty line.
- [x] Test a long line.
- [x] Test arguments.
- [x] Check shell stability.

In QEMU with 64 MiB, QMP checks covered VGA output and kernel memory. Empty and space-only lines returned to the prompt. After 127 characters, another 33 left the line and screen unchanged. Backspace allowed replacing the last character. At 16 words the command handler checked its arguments. At 17 the shell rejected the line before dispatch. Extra arguments were tested for all six commands.

Across 20 repetitions of `clear`, `bad`, `help`, `mem`, `ticks`, memory statistics stayed constant and the tick count increased. The shell processed 819 input bytes across the entire test. Both `error_count` and `dropped_count` stayed at 0.

- [x] 13.3.1. Fix VGA cursor visibility. In QEMU with 64 MiB, screenshots confirmed blinking after boot, character input, Backspace, Enter, `clear` and scrolling after 30 Enter presses.

**Acceptance criterion.** The interactive kernel shell runs simple commands.

---

## 14. Kernel threads and scheduler

### 14.1. Context

- [x] 14.1.1. Study context switching on i386.
- [x] 14.1.2. Identify which registers to save.
- [x] 14.1.3. Study the interrupt frame and stack layout.
- [x] 14.1.4. Define a task or thread structure.
- [x] 14.1.5. Design per-thread stacks.
- [x] 14.1.6. Define task states.
- [x] 14.1.7.1. Define thread types and verify the i386 layout.
- [x] 14.1.7.2. Implement context switching in assembly with a documented ABI.
- [x] 14.1.8.1. Test manual switching between two kernel threads before timer integration.
- [x] 14.1.8.2. Check registers and stacks over 100,000 and 1,000,000 switches at 32, 64 and 128 MiB.

### 14.2. Scheduler

- [x] 14.2.1. Implement a minimal task list.
- [x] 14.2.2. Implement kernel thread creation.
  - [x] 14.2.2.1. Design the interface and resource ownership.
  - [x] 14.2.2.2. Allocate the descriptor and stack.
  - [x] 14.2.2.3. Build the initial context.
  - [x] Fix stack alignment before calling `kernel_main()` and verify in GDB.
  - [x] 14.2.2.4. Implement the trampoline and first entry.
  - [x] 14.2.2.5. Integrate thread_create().
  - [x] 14.2.2.6. Verify creation and manual switching in QEMU.
- [x] 14.2.3. Implement round-robin scheduling.
  - [x] 14.2.3.1. Design cooperative Round Robin.
  - [x] 14.2.3.2. Select the next ready thread.
  - [x] 14.2.3.3. Implement thread_yield().
  - [x] 14.2.3.4. Verify that blocked threads are skipped.
  - [x] 14.2.3.5. Run integration and stress tests.
- [x] 14.2.4. Integrate the scheduler with the PIT or a safe switching mechanism.
  - [x] 14.2.4.1. Study [IRQ0 and preemption options](specs/preemption.md).
  - [x] 14.2.4.2. Design saved context layout and return paths.
  - [x] 14.2.4.3. Design critical section protection.
  - [x] 14.2.4.4. Implement the agreed IRQ exit switching mechanism.
  - [x] 14.2.4.5. Integrate the scheduler with PIT time slices.
  - [x] 14.2.4.6. Verify preemption without thread_yield().
  - [x] 14.2.4.7. Run stress and regression tests.
- [x] 14.2.5. Implement the idle thread.
  - [x] 14.2.5.1. Prepare the [Idle design and test plan](specs/idle.md).
  - [x] 14.2.5.2. Prepare the Idle descriptor, stack and initial context without switching.
  - [x] 14.2.5.3. Verify Idle and ordinary thread selection without switching stacks.
  - [x] 14.2.5.4. Verify blocking handoff between ordinary threads and resumption after wakeup.
  - [x] 14.2.5.5. Implement the Idle loop and verify IRQ0 wakeup.
  - [x] 14.2.5.6. Verify a pending IRQ0 before STI.
  - [x] 14.2.5.7. Verify selection order when leaving Idle with two ready workers.
  - [x] 14.2.5.8. Verify 1000 Idle rounds at 32, 64 and 128 MiB and normal Shell boot.
- [x] 14.2.6. Implement thread termination.
  - [x] 14.2.6.1. Prepare the [thread termination design and test plan](specs/thread_exit.md).
  - [x] 14.2.6.2. Implement and verify the internal termination handoff.
  - [x] 14.2.6.3. Implement thread_exit() and natural termination on worker return.
  - [x] 14.2.6.4. Verify preemption, pending rescheduling, Idle rejection and memory exhaustion.
- [x] 14.2.7. Reclaim terminated thread resources.
  - [x] 14.2.7.1. Prepare the [reclamation design and test plan](specs/thread_reclamation.md).
  - [x] 14.2.7.2. Implement and verify explicit reclamation of terminated workers.
  - [x] 14.2.7.3. Collect before allocation in thread_create() and verify 1000 rounds without Idle.
  - [x] 14.2.7.4. Collect in Idle and verify 1000 rounds with a pending IRQ0.
- [x] Avoid complex priorities and SMP.

### 14.3. Verification

- [x] 14.3.1. Repeat the main suite and `exit_stress`.
- [x] 14.3.2. Verify 1000 A/B rounds without yield.
- [x] 14.3.3. Test creation, preemption and termination together.
- [x] 14.3.4. Verify GRUB boot and the Shell and review stage 14.

Verification criteria

- [x] Run two tasks.
- [x] Verify that they alternate.
- [x] Check context preservation.
- [x] Check each task's stack.
- [x] Test termination.
- [x] Test idle behavior.
- [x] Test prolonged execution.

**Acceptance criterion.** The scheduler runs multiple kernel threads in turn.

---

## 15. Ring 3, TSS and system calls

### 15.1. Privilege setup

- [x] Study CPL, DPL, RPL and privilege transitions.
- [x] Study the TSS on i386.
- [x] Define a minimal TSS.
- [x] Add a TSS descriptor.
- [x] Load the TSS.
- [x] Set up user code and data descriptors.
- [x] 15.1.7. Prepare the user stack.
  - [x] 15.1.7.1. Support user pages in VMM and Paging.
  - [x] 15.1.7.2. Create and verify the user stack.
  - [x] 15.1.7.3. Test boundaries, memory protection and error handling.

### 15.2. Entering user mode

- [x] 15.2.1. Prepare exception and IRQ handlers for CPL changes.
- [x] 15.2.2. Prepare the test program and user code page.
- [x] 15.2.3. Enter Ring 3 via IRETD and verify program execution.
- [x] 15.2.4. Verify privileged instruction restrictions and memory protection.
  - [x] 15.2.4.1. Verify six expected #GP faults and resumption in Ring 3.
  - [x] 15.2.4.2. Verify five #PF cases and CR2 addresses.
  - [x] 15.2.4.3. Run negative tests and check memory integrity.
- [x] 15.2.5. Test IRQ0, stack switching and return to Ring 3.
  - [x] 15.2.5.1. Receive the first IRQ0 from Ring 3.
  - [x] 15.2.5.2. Verify the TSS stack switch on IRQ0.
  - [x] 15.2.5.3. Verify IRETD and register preservation.
  - [x] 15.2.5.4. Check repeated IRQ0 delivery and memory integrity.
- [x] 15.2.6. Run regression checks and review section 15.2.
- [ ] Wait for a user program loader before running arbitrary ELF programs.

### 15.3. Syscalls

- [x] 15.3.1. Define a [minimal syscall ABI](architecture.md#syscall-abi).
- [x] 15.3.2. Choose an [i386 kernel entry mechanism](architecture.md#syscall-entry).
- [x] 15.3.3. Implement syscall dispatch.
- [x] 15.3.4. Implement output via `SYS_WRITE`.
- [x] Validate arguments and user-space pointers.
- [x] Treat user pointers as untrusted.
- [x] Handle unknown syscalls.

### 15.4. Verification

- [x] Run a user-mode test.
- [x] Test the syscall.
- [x] Verify that forbidden operations trigger faults.
- [x] Check user-space boundaries.
- [x] Test return from a syscall.

**Acceptance criterion.** The kernel runs simple Ring 3 code and provides a minimal syscall interface.

---

## 16. RAMFS and file interface

### 16.1. RAMFS

- [x] 16.1.1. Define a simple file structure.
- [x] 16.1.2. Define a directory structure.
- [x] 16.1.3. Define RAMFS limits.
- [x] 16.1.4. Implement file creation.
  - [x] 16.1.4.1. Initialize RAMFS and the root directory.
  - [x] 16.1.4.2. Validate names.
  - [x] 16.1.4.3. Look up a directory entry.
  - [x] 16.1.4.4. Allocate memory within the budget.
  - [x] 16.1.4.5. Implement empty file creation.
  - [x] 16.1.4.6. Run file creation integration tests.
- [x] 16.1.5. Implement reading.
- [x] 16.1.6. Implement writing.
  - [x] 16.1.6.1. Define write semantics and interface.
  - [x] 16.1.6.2. Implement file buffer growth.
  - [x] 16.1.6.3. Implement data writes.
  - [x] 16.1.6.4. Run write and read integration tests.
- [x] 16.1.7. Implement deletion.
  - [x] 16.1.7.1. Define the file deletion interface and semantics.
  - [x] 16.1.7.2. Implement file deletion.
  - [x] 16.1.7.3. Test deletion and memory reclamation in integration tests.
- [x] 16.1.8. Implement simple directories.
  - [x] 16.1.8.1. Define the subdirectory creation interface and semantics.
  - [x] 16.1.8.2. Implement `ramfs_create_dir()`.
  - [x] 16.1.8.3. Test subdirectory creation in integration tests.
- [x] 16.1.9. Implement directory listing.
  - [x] 16.1.9.1. Define the directory listing interface and semantics.
  - [x] 16.1.9.2. Implement `ramfs_get_entry()`.
  - [x] 16.1.9.3. Test directory listing in integration tests.
- [x] Use the heap only after verifying its stability.

### 16.2. Common interface

- [x] 16.2.1. Define the minimal file interface for the shell and document limitations without a complex VFS.
- [x] 16.2.2. Specify and implement absolute path validation.
- [x] 16.2.3. Resolve objects by path.
- [x] 16.2.4. Create files and directories by path.
- [x] 16.2.5. Read and write files by path.
- [x] 16.2.6. Remove files by path.
- [x] 16.2.7. List directory entries by path.
- [x] 16.2.8. Run integration tests for the common interface.

### 16.3. Shell integration and verification

- [x] 16.3.1. Define [file command syntax and behavior](architecture.md#shell-fs).
- [x] [Reject overlong lines before command execution](architecture.md#shell-line-overflow).
- [x] 16.3.2. Implement shared file operation error reporting.
- [x] 16.3.3. Create directories with `mkdir`.
- [x] 16.3.4. Create empty files with `touch`.
- [x] 16.3.5. Write text with `write`.
- [x] 16.3.6. Display file contents with `cat`.
- [x] 16.3.7. List directory entries with `ls`.
- [x] 16.3.8. Remove files with `rm`.
- [x] 16.3.9. Verify the commands together in the shell.

#### Checks for 16.3.9

- [x] Create a file.
- [x] Write content.
- [x] Read the content.
- [x] Overwrite it.
- [x] Delete the file.
- [x] Test error handling.
- [x] Test boundary sizes.

**Acceptance criterion.** RAMFS works and is accessible through the kernel shell.

---

## 17. Disk and on-disk file system

### 17.1. Disk interface

- [x] 17.1.1. Choose a virtual disk device in QEMU — [IDE disk with ATA PIO](architecture.md#ata-pio).
- [x] 17.1.2. Study the [ATA PIO interface](specs/ata_pio.md).
- [x] Study registers, commands, status flags, timeouts and errors.
- [x] 17.1.3. Implement [16-bit port I/O](architecture.md#word-io).
- [x] 17.1.4. Identify the [primary master and LBA28 capacity](architecture.md#ata-identify).
- [x] 17.1.5. Implement [single-sector reads](architecture.md#ata-read).
- [x] 17.1.6. Implement [single-sector writes](architecture.md#ata-write).
- [x] 17.1.7. Handle [timeouts and device errors](architecture.md#ata-results).
- [x] Account for devices that stop responding.
- [x] 17.1.8. Create a [virtual test disk](architecture.md#test-disk).
- [x] Never use a host disk as a test device.

### 17.2. File system

- [x] 17.2.1. Choose [FAT16](decisions/fat16.md) for the test disk.
- [x] 17.2.2. Study the [FAT16 format](specs/fat16.md).
- [x] 17.2.3. Read the file system structures.
  - [x] 17.2.3.1. Read and check the [BPB fields](architecture.md#fat16-bpb).
  - [x] 17.2.3.2. Compute and validate the [FAT16 layout](architecture.md#fat16-layout).
  - [x] 17.2.3.3. Compute the [first LBA of a cluster](architecture.md#fat16-cluster-lba).
  - [x] 17.2.3.4. Read and compare [one entry across all FAT copies](architecture.md#fat16-entry).
  - [x] 17.2.3.5. Validate a [cluster chain](architecture.md#fat16-chain) against file size.
  - [x] 17.2.3.6. Read a [root directory entry](architecture.md#fat16-root-entry) by index.
- [x] 17.2.4. Implement [root file lookup](architecture.md#fat16-find).
- [x] 17.2.5. Implement [whole-file reads](architecture.md#fat16-read-file).
- [x] 17.2.6. Overwrite existing files without changing size.
  - [x] 17.2.6.1. Design [same-size file overwrite](specs/fat16.md#fat16-overwrite).
  - [x] 17.2.6.2. Implement [file overwrite](architecture.md#fat16-write-file).
- [x] 17.2.7. Create and delete root files.
  - [x] 17.2.7.1. Define [metadata update order](specs/fat16.md#fat16-create-delete).
  - [x] 17.2.7.2. Find a [free root slot](architecture.md#fat16-free-slot) and detect name conflicts.
  - [x] 17.2.7.3. Check [free clusters](architecture.md#fat16-free-space) for a new file.
  - [x] 17.2.7.4. Update [one entry in every FAT copy](architecture.md#fat16-write-entry).
  - [x] 17.2.7.5. Allocate and initialize a [cluster chain](architecture.md#fat16-allocate-chain).
  - [x] 17.2.7.6. Implement [root file creation](architecture.md#fat16-create-file).
  - [x] 17.2.7.7. Implement [root file deletion](architecture.md#fat16-delete-file).
- [x] 17.2.8. Connect FAT16 to the Shell.
  - [x] 17.2.8.1. Design the [fat commands](specs/fat16.md#fat16-shell).
  - [x] 17.2.8.2. Implement [`fat info`](architecture.md#fat16-info) to read volume geometry.
  - [x] 17.2.8.3. List root files with [`fat ls`](architecture.md#fat16-ls).
  - [x] 17.2.8.4. Display a file with [`fat cat`](architecture.md#fat16-cat).
  - [x] 17.2.8.5. Create an empty file with [`fat touch`](architecture.md#fat16-touch).
  - [x] 17.2.8.6. Create a text file with [`fat create`](architecture.md#fat16-create).
  - [x] 17.2.8.7. Overwrite a file without resizing it using [`fat write`](architecture.md#fat16-write).
  - [x] 17.2.8.8. Delete a root file with [`fat rm`](architecture.md#fat16-rm).

### 17.3. Verification

- [x] 17.3.1. Prepare and verify a [disposable FAT16 image for QEMU](architecture.md#fat16-image).
- [x] 17.3.2. Test [reading four FAT16 files](architecture.md#fat16-read-tests).
- [x] 17.3.3. Test [FAT16 writes](architecture.md#fat16-write-tests) on the test image.
- [x] 17.3.4. Test [FAT16 errors and malformed chains](architecture.md#fat16-error-tests).
- [x] 17.3.5. Verify [FAT16 persistence across QEMU launches](architecture.md#fat16-persistence).

**Acceptance criterion.** The kernel reads files on a virtual disk and writes them if write support is implemented.

[Stage 17 acceptance checks](architecture.md#stage17-acceptance) passed across all six builds.

---

## 18. Improvements optional for the first release

Each feature below is a separate task requiring approval.

- [ ] Higher-half kernel.
- [ ] Separate address spaces for processes.
- [ ] Copy-on-write only after study and with a clear purpose.
- [ ] IPC.
- [ ] A higher-level system clock.
- [ ] Console improvements.
- [ ] Scheduler improvements.
- [ ] Task priorities.
- [ ] Synchronization using mutexes or semaphores only if needed.
- [ ] Process management.
- [ ] An ELF loader for user programs.
- [ ] File system improvements.
- [ ] Driver improvements.
- [ ] Additional QEMU devices.
- [ ] Logging and debugging facilities.

Defer SMP, USB, a network stack and a GUI until each becomes a deliberate learning goal of its own.

---

## 19. Milestones

| Milestone | Expected result |
|---|---|
| M0 | Tools and build environment are ready |
| M1 | GRUB loads the minimal kernel ELF |
| M2 | Kernel and C entry points work |
| M3 | VGA console displays text |
| M4 | Kernel has its own GDT |
| M5 | IDT and CPU exceptions |
| M6 | PIC and IRQs |
| M7 | PIT and ticks |
| M8 | Memory map obtained and parsed |
| M9 | PMM allocates physical pages |
| M10 | Paging enabled and managed |
| M11 | Heap works (accepted) |
| M12 | Keyboard input (accepted) |
| M13 | Kernel shell |
| M14 | Kernel threads and scheduler |
| M15 | Ring 3 and syscalls (verified) |
| M16 | RAMFS |
| M17 | Disk and file system |
| M18 | Basic educational OS complete |

---

## 20. Agent report template for each task

The agent must end each task with a report in this format.

### Task
Short title.

### What we learned
Brief explanation of the principles and hardware mechanisms.

### Changes
List of files and the purpose of each.

### Implementation
Explanation of key functions, structures, algorithms and assembly interfaces.

### Verification
- Commands run.
- Build results.
- Test results.
- What could not be verified.

### Limitations
Known limitations and simplifications.

### Questions for independent study
2–5 questions related to the current task.

### Next task
Name and brief goal of the next step. Leave it unstarted.

### Status
**Awaiting user confirmation.**

---

## 21. Start of each session

Before starting work, the agent must follow these steps.

1. Read `AGENTS.md`.
2. Read this roadmap.
3. Check Git status and the working directory.
4. Find the last completed task and its report.
5. Avoid repeating completed work unless necessary.
6. Propose one specific next task.
7. Wait for confirmation unless the task has already been approved.

The roadmap grants no permission to complete all stages autonomously.
