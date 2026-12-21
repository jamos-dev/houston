# Practical notes

**English** · [Русский](ru/notes.md)

Run all commands from the Houston repository root. See the [architecture](architecture.md) for subsystem descriptions and the source tree.

## Choosing the kernel to debug

| Build | ELF for GDB | Example object file |
|---|---|---|
| `make iso` | `build/houston.elf` | `build/obj/arch/i386/interrupts/idt.o` |
| `make iso VMM_TESTS=1` | `build/vmm-tests/houston.elf` | `build/vmm-tests/obj/kernel/tests/vmm_test.o` |

Both commands recreate `build/houston.iso`. Load symbols in GDB from the exact ELF used to build the image. After changing headers or build flags, force a rebuild with `make -B iso` and the appropriate `VMM_TESTS` setting. The Makefile does not track header dependencies automatically.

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
