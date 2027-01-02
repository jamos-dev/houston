# Houston

**English** · [Русский](README.ru.md)

Houston is an educational 32-bit x86 kernel written in freestanding C and NASM. It boots through GRUB 2 and runs on a single CPU in protected mode at Ring 0, without libc.

## Project goals

Trace a kernel from its first instruction to its first page mappings. Start with the [assembly entry point](src/arch/i386/boot/entry.asm), follow initialization in [kernel_main](src/kernel/core/main.c), then explore the [virtual memory tests](src/kernel/tests/vmm_test.c) to see how the kernel checks its own work.

## Features

- VGA text output and kernel diagnostics.
- Global and interrupt descriptor tables (GDT and IDT) with diagnostics for four CPU exceptions.
- PIC and PIT initialization. QEMU checks covered timer IRQ0 delivery and masking on all 16 PIC lines. The standard build enables timer IRQ0 and keyboard IRQ1 (masks `0xFC/0xFF`). Memory tests keep `IF=0`.
- Physical frame allocation based on the Multiboot memory map, virtual page mapping and unmapping, and explicit release of empty page tables.
- Kernel threads with private stacks, Round Robin, PIT preemption, Idle and reclamation of terminated workers.
- In `RING3_TESTS=1`, a built-in user program tests memory protection, privilege restrictions and 1000 IRQ0 returns through IRETD. See the [stage 15 acceptance results](docs/architecture.md#stage15-acceptance).
- The Shell supports [RAMFS](docs/architecture.md#stage16-acceptance) and [FAT16 root files on an IDE disk via ATA PIO](docs/architecture.md#stage17-acceptance). The `fat` commands support ASCII 8.3 names and same-size overwrites.

## Architecture

GRUB 2 loads an ELF32 image using Multiboot 1. The NASM entry point sets up the stack and passes the boot magic and information pointer to C. The kernel initializes the CPU tables and devices, reads the memory map, then enables two-level paging without PAE. It uses 4 KiB pages, identity maps the first 4 MiB and accesses page tables through a recursive mapping.

## Requirements

| Task | Tools |
| --- | --- |
| Build the kernel | GNU Make, NASM, `i686-elf-gcc`, `i686-elf-ld` |
| Create a bootable ISO | GRUB 2 (`grub-mkrescue`, `i386-pc` modules), xorriso |
| Run and debug | `qemu-system-i386`, GDB with i386 support for debugging |
| Optional [screenshot script](scripts/qemu_screenshot.py) | Python 3 |

### macOS (Homebrew)

Install the tools with Homebrew, then build and boot Houston from the repository root.

```bash
brew install make nasm i686-elf-binutils i686-elf-gcc i686-elf-grub xorriso mtools qemu gdb
gmake -B run
```

Use `gmake` in place of `make` throughout this guide on macOS. On Apple Silicon, the cross-compiler generates 32-bit x86 code and QEMU emulates the processor. Wait for `Houston>` in the QEMU window.

On macOS, `gmake run` and `gmake debug` enable QEMU scaling (`-display cocoa,zoom-to-fit=on`). Drag a corner of the window to enlarge the display along with it. Toggle scaling under **View → Zoom To Fit**.

The ISO target searches `PATH` for `grub-mkrescue` first, then `i686-elf-grub-mkrescue`. To select a specific executable, run `gmake iso GRUB_MKRESCUE=/path/to/grub-mkrescue`. Building the ELF alone requires no GRUB.

## Building

Run commands from the repository root. The [Makefile](Makefile) looks for the cross-compiler and linker in `PATH`. If they are in `/opt/cross/bin/`, for example, run `export CROSS_TOOLCHAIN=/opt/cross` in your shell or use `make iso CROSS_TOOLCHAIN=/opt/cross` for one build. Run `unset CROSS_TOOLCHAIN` to resume searching `PATH`.

```bash
make iso
```

This builds `build/houston.elf` and packages it in `build/houston.iso`. Use `make` for the ELF alone.

## Running

```bash
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Alternatively, `make run` builds the ISO and starts QEMU with 64 MiB of RAM. After a successful boot the VGA display shows the lines below. The shell reads the keyboard queue and waits for an interrupt with `HLT` when the queue is empty. Typed characters appear after the `Houston> ` prompt. Backspace erases a character. Type `help` and press Enter to list available commands.

```text
[PAGING] Recursive mapping verified
[HEAP] Mapped 16 pages
[RAMFS] Root directory ready
[PS/2] IRQ1 ready
[ATA] No device detected

Houston> help
Available commands:
  help   - Show available commands
  clear  - Clear the screen
  ticks  - Show system tick count
  mem    - Show memory statistics
  mkdir  - Create a directory
  touch  - Create an empty file
  write  - Write text to an existing file
  cat    - Display file contents
  ls     - List directory contents
  rm     - Remove a file
  fat info - Show FAT16 volume geometry
  fat ls   - List FAT16 root files
  fat cat <name> - Display a FAT16 file (up to 4096 bytes)
  fat touch <name> - Create an empty FAT16 file
  fat create <name> <text...> - Create a FAT16 text file
  fat write <name> <text...> - Overwrite a FAT16 file of the same size
  fat rm <name> - Delete a FAT16 file
  reboot - Restart the system
  halt   - Halt the CPU
Houston> test
Unknown command: test
Houston> help abc
Usage: help
Houston>
```

The default launch attaches only the ISO. Expect `[ATA] No device detected`. To boot with the [test IDE disk](docs/architecture.md#test-disk), use `make run-disk` (`gmake run-disk` on macOS). It creates a blank 16 MiB RAW image at `build/disk.img` if missing. Use `make disk` to create it without launching QEMU. The image survives restarts and `make clean`. Existing file commands still use RAMFS. Run [`fat info`](docs/architecture.md#fat16-info) to read FAT16 geometry. Without a disk expect `Error: ATA disk unavailable`. A blank disk returns `Error: Invalid boot signature`.

### Prepared FAT16 image

Run `gmake run-fat16` on macOS or `make run-fat16` on Linux. Use `make disk-fat16` for the [test image](docs/architecture.md#fat16-image) alone. Python 3 is required. Use `make debug-fat16` to start QEMU paused for GDB at 127.0.0.1:1234.

The first run creates a 16 MiB `build/fat16.img` with HELLO.TXT, README.TXT, EMPTY.TXT and DATA.BIN. Changes survive restarts and `make clean`. For a fresh image, stop QEMU, move the image aside and rerun `make disk-fat16`. The separate `build/disk.img` stays untouched.

Run the [read tests](docs/architecture.md#fat16-read-tests) on the initial image with `gmake run-fat16 FAT16_TESTS=1` on macOS or `make run-fat16 FAT16_TESTS=1` on Linux. Expect four PASS lines and `[FAT16 TEST] SUCCESS` instead of the Shell.

Run the [write tests](docs/architecture.md#fat16-write-tests) on the initial disposable image with `gmake run-fat16 FAT16_WRITE_TESTS=1` on macOS or `make run-fat16 FAT16_WRITE_TESTS=1` on Linux. Expect `[FAT16 WRITE] SUCCESS`. This configuration starts QEMU with `-snapshot` so changes disappear on exit.

Run the [FAT16 error tests](docs/architecture.md#fat16-error-tests) on the initial image with `gmake run-fat16 FAT16_ERROR_TESTS=1` on macOS or `make run-fat16 FAT16_ERROR_TESTS=1` on Linux. Expect `[FAT16 ERROR] Write attempts: 0` and `[FAT16 ERROR] SUCCESS`.

Run [`fat ls`](docs/architecture.md#fat16-ls) to list regular FAT16 root files and their sizes. With no files the prompt returns immediately. Plain `ls` still lists RAMFS.

Run [`fat cat HELLO.TXT`](docs/architecture.md#fat16-cat) to display a root file. ASCII 8.3 names are case-insensitive. Files must fit in 4096 bytes. Nonprintable bytes except LF appear as dots.

On a disposable FAT16 image, run [`fat touch TEST.TXT`](docs/architecture.md#fat16-touch), then `fat ls`. Expect an empty TEST.TXT. Repeating the command for an existing name returns an error. This command modifies the image. Inspect it before restarting after an I/O failure during creation.

On a disposable FAT16 image with the name available, run [`fat create DEMO.TXT Hello Houston!`](docs/architecture.md#fat16-create), then `fat cat DEMO.TXT`. The text occupies 14 bytes. Words are joined with one space. Repeating the command leaves the existing file intact.

To overwrite this test file, run [`fat write DEMO.TXT Hello Houston?`](docs/architecture.md#fat16-write), then `fat cat DEMO.TXT`. The joined text must still occupy 14 bytes. The command cannot create or resize a file.

To delete the file created above from the disposable image, run [`fat rm DEMO.TXT`](docs/architecture.md#fat16-rm). Deletion is immediate without confirmation. Check with `fat ls`. Clusters are freed without erasing their contents. Plain `rm /path` operates on RAMFS.

Use `make debug-disk` to start QEMU with the same disk and the CPU paused. In GDB run `target remote 127.0.0.1:1234`, then `continue`. Expect the following output when booting with the disk.

```text
[ATA] Primary master detected
[ATA] LBA28 supported
[ATA] Sectors: 32768
[ATA] Capacity: 16 MiB
[FAT16] Invalid boot signature
```

A blank image has no [boot signature](docs/architecture.md#fat16-bpb). This message is expected. Boot continues without formatting the disk.

Type `clear` to clear the screen. A new prompt appears in the top left corner. Typing `clear abc` prints `Usage: clear` without clearing the screen.

Run `ticks` twice with a pause. The value in `Ticks: N` counts handled IRQ0 interrupts and increases by about 100 per second. The 32-bit counter wraps to zero. Extra arguments produce `Usage: ticks`.

Run `mem` to see free physical frames, their size in KiB and heap statistics in bytes. The `Bitmap capacity` field covers the 4 GiB address space regardless of installed RAM. The `Used/unavailable` count includes allocated, reserved and unavailable frames. The PMM already accounts for the heap.

The [mkdir command](docs/architecture.md#shell-mkdir) creates one directory by absolute path. Create the parent first. Success returns directly to the prompt. Directories disappear on reboot.

```text
Houston> mkdir /home
Houston> mkdir /home/docs
Houston> mkdir /home
Error: Already exists
Houston> mkdir
Usage: mkdir <path>
```

The [touch command](docs/architecture.md#shell-touch) creates an empty file at an absolute path. The parent directory must exist. Repeating the command preserves the file contents and reports an error. After the `mkdir` example, try these commands.

```text
Houston> touch /home/docs/hello.txt
Houston> touch /home/docs/hello.txt
Error: Already exists
Houston> touch
Usage: touch <path>
```

The [write command](docs/architecture.md#shell-write) writes from the start of an existing file, joining 1 to 14 words with single spaces. After the `touch` example, try two writes.

```text
Houston> write /home/docs/hello.txt hello world
Houston> write /home/docs/hello.txt hi
```

The file now contains `hillo world` (11 bytes). The second write replaces only the first two bytes. No newline or NUL is appended. Attempting to enter more than 127 characters rejects the whole line.

The [cat command](docs/architecture.md#shell-cat) displays a file by absolute path. It preserves printable ASCII and line feeds (LF) and displays other bytes as dots. An empty file returns directly to the prompt. Check the preceding writes with this command.

```text
Houston> cat /home/docs/hello.txt
hillo world
Houston>
```

The [ls command](docs/architecture.md#shell-ls) lists the root or a directory at an absolute path. After the examples above, check the file size.

```text
Houston> ls /home/docs
[FILE]  hello.txt  11 bytes
Houston> ls
[DIR]  home
```

The [rm command](docs/architecture.md#shell-rm) removes one file by absolute path. Success returns directly to the prompt. Directories cannot be removed.

```text
Houston> rm /home/docs/hello.txt
Houston> ls /home/docs
Empty directory
Houston> rm /home/docs
Error: Is a directory
```

In QEMU, try `reboot x` first. The shell prints `Usage: reboot`. Running `reboot` without arguments immediately restarts the virtual machine. After GRUB loads the kernel, wait for `Houston>` and try `ticks`.

Test `halt` last. The command `halt x` prints `Usage: halt`. Running `halt` prints `System halted.` and halts the CPU. QEMU stays open. Reset the virtual machine to return to the shell.

## Testing

The Ring 3 test checks addition, the stack, six #GP faults and five #PF faults. The kernel resumes user code after the first ten faults. After the last one it checks memory, prints `[RING3 TEST] Memory integrity: PASS` and `[RING3 TEST] Passed: 11/11` and enables IRQ0 on return to Ring 3. Expect `[RING3 TEST] IRQ0 stack switch: PASS` and `[RING3 TEST] IRQ0 from Ring 3: PASS` on the first tick. After 1000 ticks (about 10 seconds at 100 Hz) user code triggers a #GP with HLT. This check is separate from the 11 faults. Expect `[RING3 TEST] IRQ0 return to Ring 3: PASS`, `[RING3 TEST] IRQ0 memory integrity: PASS` and `[RING3 TEST] IRQ0 returns: 1000/1000`. The User RO message confirms page preparation only.

The program then tests `INT 0x80`. After `Hello from Ring 3!` expect `[RING3 TEST] Syscalls: 14/14` and `[RING3 TEST] INT 0x80 return and INT 0x20 denial: PASS`.

```bash
make -B RING3_TESTS=1
qemu-system-i386 -m 64 -kernel build/ring3-tests/houston.elf
```

Run the RAMFS [file creation](docs/architecture.md#ramfs-tests), [read](docs/architecture.md#ramfs-read), [write](docs/architecture.md#ramfs-write-tests), [deletion](docs/architecture.md#ramfs-delete-tests), [directory creation](docs/architecture.md#ramfs-dir-tests) and [listing tests](docs/architecture.md#ramfs-list-tests) through GRUB 2. Select only one test configuration.

```bash
make run RAMFS_TESTS=1
```

Expect `[RAMFS TEST] Passed: 60/60` and `[RAMFS TEST] SUCCESS`. The kernel halts without starting the shell. The test tree retains 18 subdirectories and 2 files (2640 bytes of RAMFS budget). Expect `Frame leak: 0`.

Run the [common file interface tests](docs/architecture.md#fs-tests) separately from `RAMFS_TESTS=1`.

```bash
make run FS_TESTS=1
```

The test ELF is `build/fs-tests/houston.elf`. Expect `[FS TEST] Passed: 16/16`, `Frame leak: 0` and `[FS TEST] SUCCESS`. The test leaves 16 directories (2240 bytes of RAMFS budget). The kernel halts without starting the shell. On failure, record the group and line from the `FAIL` message.

Run the virtual memory manager (VMM) integration tests inside QEMU.

```bash
make iso VMM_TESTS=1
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

After the 9 VMM tests and heap setup, the same build tests the user stack from Ring 0. Wait for `[STACK TEST] SUCCESS`.

A successful run ends with these lines. On the first failure the suite reports `FAIL` and the reason.

```text
[VMM TEST] Passed: 9/9
[VMM TEST] Frame leak: 0
[VMM TEST] SUCCESS
[HEAP] Mapped 16 pages
[STACK TEST] Rollback: 5/5
[STACK TEST] SUCCESS
```

The test ELF lives in `build/vmm-tests/houston.elf`. All configurations share one ISO path. Run `make iso` to restore the standard image. Switching builds requires no cleanup. `make clean` removes standard build outputs and test build directories. It preserves `build/disk.img` and unrelated files in `build/`.

Run the 13 heap tests separately. Make rejects combining `HEAP_TESTS=1` and `VMM_TESTS=1`.

```bash
make iso HEAP_TESTS=1
qemu-system-i386 -cdrom build/houston.iso -m 64 -smp 1
```

Test 13 checks `heap_get_stats()` during allocation, fragmentation, coalescing and exhaustion. Tests 1 and 9 deliberately trigger diagnostics for repeated initialization and invalid frees. Check the final VGA lines.

```text
[HEAP TEST] 13. Heap statistics: PASS
[HEAP TEST] Passed: 13/13
[HEAP TEST] Frame leak: 0
[HEAP TEST] SUCCESS
```

### Testing kernel threads

The standard shell runs in Boot. To exercise preemption, build a separate ELF and run it in QEMU.

```bash
make -B THREAD_TESTS=1
qemu-system-i386 -m 64 -icount shift=8,sleep=off -kernel build/thread-tests/houston.elf
```

Wait for `[thread] PASS` on VGA. For separate GDB runs of `exit_stress` and `lifecycle_stress`, see sections 14.2.6.4 and 14.3.3 of the [architecture guide](docs/architecture.md).

## Debugging

Run `make debug` in one terminal. QEMU pauses before the first instruction. In a second terminal, start GDB with the matching ELF.

```bash
gdb build/houston.elf
```

```gdb
target remote localhost:1234
hbreak kernel_main
continue
info registers
```

For VMM tests, use `make debug VMM_TESTS=1` and `gdb build/vmm-tests/houston.elf`.
For heap tests, use `make debug HEAP_TESTS=1` and `gdb build/heap-tests/houston.elf`.

## Project structure

| Directory | Contents |
| --- | --- |
| [boot/](boot/) | GRUB configuration |
| [linker/](linker/) | ELF linker script |
| [include/](include/) | Kernel headers |
| [src/arch/i386/](src/arch/i386/) | Entry point, CPU, interrupts, paging and timer |
| [src/kernel/](src/kernel/) | Initialization, console, memory management and tests |
| [src/drivers/](src/drivers/) | Device drivers |
| [src/lib/](src/lib/) | Freestanding utility functions |
| [scripts/](scripts/) | Host utilities |

## Documentation

- [Architecture and source tree](docs/architecture.md) · [Practical notes and debugging](docs/notes.md) · [Development guidelines](AGENTS.md) (Russian)
- Earlier specifications — [Multiboot 1](docs/specs/multiboot1.md), [PMM](docs/specs/pmm.md) and [Paging](docs/specs/paging.md)
- Project history — [Pre-paging audit](docs/history/pre_paging_audit.md) and [Source reorganization](docs/history/source_reorganization.md) (English)

## Roadmap

The kernel creates and validates one free 64 KiB block. `kmalloc()` uses the first suitable block and keeps a free remainder of at least 16 bytes when possible. `kfree()` makes a block available for reuse. Adjacent free blocks merge on release. The [PS/2 driver](src/drivers/input/keyboard.c) maps presses and repeats to US ASCII with Shift and Caps Lock. Main Enter produces LF (10) and Backspace produces BS (8). The queue holds 255 characters. Reads through `keyboard_try_read()` preserve the original IF. The standard kernel initializes a 128-byte [shell line buffer](src/kernel/shell/shell.c). The `shell_run()` loop updates `last_char` and `char_count` for GDB. The shell accepts up to 127 printable ASCII characters. Backspace removes the last character. Enter completes even an empty line. The shell splits the line on spaces, handles the command and clears the line. The limit of 16 words includes the command name. Exceeding the limit prints `Too many arguments`. The commands `help`, `clear`, `ticks`, `mem`, `reboot` and `halt` take no arguments. Names are case-sensitive. See the [development roadmap](docs/roadmap.md).

## License

Houston is licensed under the [MIT License](LICENSE).

Copyright (c) 2026 Eugene Ponomarev (Jamos)
