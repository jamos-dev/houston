# Practical notes

**English** · [Русский](ru/notes.md)

Run all commands from the Houston repository root. See the [architecture](architecture.md) for subsystem descriptions and the source tree.

## Choosing the kernel to debug

| Build | ELF for GDB | Example object file |
|---|---|---|
| `make iso` | `build/houston.elf` | `build/obj/arch/i386/interrupts/idt.o` |
| `make iso VMM_TESTS=1` | `build/vmm-tests/houston.elf` | `build/vmm-tests/obj/kernel/tests/vmm_test.o` |
| `make iso HEAP_TESTS=1` | `build/heap-tests/houston.elf` | `build/heap-tests/obj/kernel/tests/heap_test.o` |

All three commands recreate `build/houston.iso`. Load symbols in GDB from the exact ELF used to build the image. After changing headers or build flags, force a rebuild with `make -B iso` and the appropriate test flag. The Makefile does not track header dependencies automatically.

## Heap test diagnostics

Run `make debug HEAP_TESTS=1` and open `gdb build/heap-tests/houston.elf`. After `target remote :1234`, use `break heap_run_tests`, `continue` and `x/2uw 0xc0000000`. Expect 65536 and 1 before the first test. Continue to the summary. The stress test takes longer than the other cases.

On `[HEAP TEST] FAIL`, use the printed test name, line in `src/kernel/tests/heap_test.c` and failed expression. The kernel halts at the first failure. The frame count compares PMM state after heap setup with the state after tests. The 17 frames owned by the heap and its table are already in the baseline.

## GDB

In the first terminal, run `make debug` or `make debug VMM_TESTS=1`. QEMU pauses before the first instruction and listens on port 1234. In a second terminal, open the matching ELF. This example uses the standard build and GDB with i386 support.

```text
gdb build/houston.elf
(gdb) target remote localhost:1234
(gdb) hbreak kernel_main
(gdb) continue
(gdb) info registers
```

Viewing source lines requires debug information. The current Makefile flags omit `-g`.

## Capturing the QEMU screen

Boot the image through GRUB with a dedicated QEMU monitor socket. Leave this terminal open.

```bash
make iso
qemu-system-i386 -cdrom build/houston.iso -serial stdio -smp 1 -m 64 \
  -monitor unix:build/qemu.sock,server=on,wait=off
```

When the screen you want to capture appears, run the following command in a second terminal.

```bash
python3 scripts/qemu_screenshot.py build/qemu.sock build/qemu.ppm
```

The [script](../scripts/qemu_screenshot.py) sends the `screendump` command. Its message confirms that the command was sent. Check separately that QEMU created the file. Close this QEMU window before cleaning the build. Save any screenshots you want to keep outside `build/` before running `make clean`.

To boot the standard ELF directly, run `qemu-system-i386 -kernel build/houston.elf -serial stdio -smp 1 -m 64`. This bypasses GRUB and leaves the ISO contents untested.
