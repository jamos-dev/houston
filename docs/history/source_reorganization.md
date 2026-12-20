> **Задание завершённого этапа разработки.** Ниже сохранён исходный документ своего этапа. Текущее состояние ядра описано в [архитектуре Houston](../architecture.md).

# Task: Houston Source Code Reorganization

## Objective

Reorganize the Houston source tree according to the approved directory structure.

## Target directory structure

```text
Houston/
├── AGENTS.md
├── README.md
├── Makefile
├── linker/
│   └── i386.ld
├── boot/
│   └── grub.cfg
├── docs/
│   ├── roadmap.md
│   ├── Houston_Multiboot1_Specification.md
│   └── Houston_PMM_Technical_Specification.md
├── scripts/
│   └── qemu_screenshot.py
├── include/
│   ├── arch/i386/
│   │   ├── cpu.h
│   │   ├── gdt.h
│   │   ├── idt.h
│   │   ├── io.h
│   │   ├── pic.h
│   │   └── pit.h
│   ├── kernel/
│   │   ├── boot/multiboot.h
│   │   ├── memory/
│   │   │   ├── multiboot_memory.h
│   │   │   └── pmm.h
│   │   └── console/printk.h
│   ├── drivers/video/vga.h
│   └── lib/string.h
├── src/
│   ├── arch/i386/
│   │   ├── boot/entry.asm
│   │   ├── cpu/cpu.asm
│   │   ├── gdt/
│   │   │   ├── gdt.c
│   │   │   └── gdt_entry.asm
│   │   ├── interrupts/
│   │   │   ├── idt.c
│   │   │   ├── idt_entry.asm
│   │   │   ├── pic.c
│   │   │   └── pic_entry.asm
│   │   ├── io/io.asm
│   │   └── timer/pit.c
│   ├── kernel/
│   │   ├── core/main.c
│   │   ├── boot/multiboot.c
│   │   ├── memory/
│   │   │   ├── multiboot_memory.c
│   │   │   └── pmm.c
│   │   └── console/printk.c
│   ├── drivers/video/vga.c
│   └── lib/string.c
└── build/                 # generated files only
```

## File move map

| Current path | Target path |
|---|---|
| `src/arch/i386/entry.asm` | `src/arch/i386/boot/entry.asm` |
| `src/arch/i386/cpu.asm` | `src/arch/i386/cpu/cpu.asm` |
| `src/arch/i386/gdt_entry.asm` | `src/arch/i386/gdt/gdt_entry.asm` |
| `src/arch/i386/idt_entry.asm` | `src/arch/i386/interrupts/idt_entry.asm` |
| `src/arch/i386/pic_entry.asm` | `src/arch/i386/interrupts/pic_entry.asm` |
| `src/arch/i386/io.asm` | `src/arch/i386/io/io.asm` |
| `src/kernel/cpu.h` | `include/arch/i386/cpu.h` |
| `src/kernel/gdt.c` | `src/arch/i386/gdt/gdt.c` |
| `src/kernel/gdt.h` | `include/arch/i386/gdt.h` |
| `src/kernel/idt.c` | `src/arch/i386/interrupts/idt.c` |
| `src/kernel/idt.h` | `include/arch/i386/idt.h` |
| `src/kernel/io.h` | `include/arch/i386/io.h` |
| `src/kernel/pic.c` | `src/arch/i386/interrupts/pic.c` |
| `src/kernel/pic.h` | `include/arch/i386/pic.h` |
| `src/kernel/pit.c` | `src/arch/i386/timer/pit.c` |
| `src/kernel/pit.h` | `include/arch/i386/pit.h` |
| `src/kernel/main.c` | `src/kernel/core/main.c` |
| `src/kernel/multiboot.c` | `src/kernel/boot/multiboot.c` |
| `src/kernel/multiboot.h` | `include/kernel/boot/multiboot.h` |
| `src/kernel/memory/multiboot_memory.c` | `src/kernel/memory/multiboot_memory.c` |
| `src/kernel/memory/pmm.c` | `src/kernel/memory/pmm.c` |
| `src/kernel/include/memory/multiboot_memory.h` | `include/kernel/memory/multiboot_memory.h` |
| `src/kernel/include/memory/pmm.h` | `include/kernel/memory/pmm.h` |
| `src/kernel/printk.c` | `src/kernel/console/printk.c` |
| `src/kernel/printk.h` | `include/kernel/console/printk.h` |
| `src/kernel/string.c` | `src/lib/string.c` |
| `src/kernel/string.h` | `include/lib/string.h` |
| `src/kernel/vga.c` | `src/drivers/video/vga.c` |
| `src/kernel/vga.h` | `include/drivers/video/vga.h` |
| `linker.ld` | `linker/i386.ld` |
| `grub.cfg` | `boot/grub.cfg` |
| `qemu_screenshot.py` | `scripts/qemu_screenshot.py` |

## Required work

1. Inspect the repository and current build configuration before making changes.
2. Create the target directories.
3. Move files according to the map above. Preserve file contents and names.
4. Update all affected `#include` directives and NASM include paths, if any.
5. Update the Makefile:
   - C and NASM source file lists or source discovery rules;
   - header include paths;
   - object output paths, preserving the source directory hierarchy;
   - linker script path;
   - GRUB configuration and ISO generation paths.
6. Check any scripts, documentation, IDE project files, or other configuration that refers to moved paths.
7. Keep generated object files and binaries under `build/`. Do not manually move old `.o` files; regenerate them.

Suggested include flags (adapt to the actual compiler and existing Makefile):

```make
-Iinclude
-Iinclude/arch/i386
-Iinclude/kernel
-Iinclude/drivers
-Iinclude/lib
```

## Strict restrictions

- Do not change the implementation of existing subsystems.
- Do not change Multiboot initialization, header flags, structures, or parsing behavior.
- Do not change PMM implementation or memory-management behavior.
- Do not change GDT, IDT, PIC, PIT, VGA, or console behavior.
- Do not rename exported symbols or alter calling conventions.
- Do not introduce new functionality.
- Do not change linker addresses, section layout, entry point, or memory layout.
- Do not delete source files.
- Do not perform unrelated cleanup or refactoring.
- If a proposed move does not match the actual repository, stop and report the discrepancy rather than guessing.

## Validation

After the reorganization:

1. Run `make clean`.
2. Run a complete build using the project's normal build command.
3. Verify that `build/houston.elf` is generated.
4. Verify ELF format and architecture.
5. Verify the Multiboot 1 header remains valid and discoverable.
6. Boot the kernel in QEMU using the existing GRUB2 workflow.
7. Confirm that kernel initialization and existing output behave as before.

If QEMU cannot be run in the current environment, report that explicitly. Do not claim a runtime test passed when it was not performed.

## Completion report

Provide:
- Every moved file.
- Every modified file and the reason it changed.
- Exact build command and result.
- ELF and Multiboot verification results.
- QEMU test result, or why it could not be run.
- Any unresolved issues.

If the project does not build, stop. Report the first meaningful error and do not silently modify kernel implementation to work around it.
