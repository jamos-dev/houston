**English** · [Русский](../ru/specs/multiboot1.md)

> **Historical technical specification.** This is an English translation of the original assignment. See the [Houston architecture](../architecture.md) for the current implementation.
>
> The header example in section 5 uses `0x00000043`. The [current entry point](../../src/arch/i386/boot/entry.asm) uses `0x00000003`. Bit 6 in section 8 belongs to the MBI `flags` field. Paths and commands in this assignment reflect that stage.
>
> **Section 13 example.** The current `multiboot_init()` returns `0` on success and `-1` on failure. The example’s `!multiboot_init(...)` would therefore trigger on success. The [current kernel](../../src/kernel/core/main.c) checks for failure with `multiboot_init(...) != 0`.

# Houston OS
## Roadmap Stage: Multiboot 1 Support

## 1. Stage goal

Implement full GNU Multiboot 1 support in the Houston OS kernel.

Multiboot must let the kernel obtain the following information from GRUB.

- Bootloader information.
- Available memory.
- Physical memory map.
- Kernel command line.
- Boot modules.
- Boot device.

The main goal is to provide a reliable way to receive and process boot information for use by other kernel subsystems.

In particular, the memory map will form the basis of the future physical memory manager (PMM).

---

## 2. Existing infrastructure

Houston OS already implements the following components.

- Initial kernel boot.
- Kernel entry point.
- Stack initialization.
- GDT.
- IDT.
- Basic kernel infrastructure.
- Build system.

Treat all these components as complete.

### 2.1. Strict constraints

The following changes are **prohibited unless necessary**.

- Rewriting the entry point.
- Reimplementing the GDT.
- Reimplementing the IDT.
- Adding another stack initialization mechanism.
- Replacing the existing interrupt handling system.
- Creating an alternative output system.
- Rewriting the linker script without justification.
- Changing the architecture of existing subsystems.

If Multiboot integration requires changes to existing code, the agent must first explain why and identify the smallest set of changes needed.

---

## 3. Technology stack

Architecture
- x86.
- i386.
- 32-bit Protected Mode.

Languages
- C (Freestanding).
- NASM.

Kernel format
- ELF32.
- ELF executable.

Bootloader
- GNU GRUB 2.

Protocol
- GNU Multiboot 1.

Test environment
- QEMU.

Compiler
- Use the project's existing cross-compiler.

Do not use Multiboot 2.

Keep structures and constants from the two protocol versions separate.

---

## 4. Step 1. Audit the existing boot sequence

Audit the project before writing code.

Review the following components.

1. Current entry point.
2. All boot assembly files.
3. Linker script.
4. kernel_main.
5. Build system.
6. Existing GDT initialization.
7. Existing IDT initialization.
8. Message output system.
9. Current directory layout.

Determine the following.

- Where GRUB transfers control to the kernel.
- Where the stack is initialized.
- When EAX and EBX can safely be saved.
- Where to call Multiboot initialization.
- How to pass arguments from assembly to C.
- Where the Multiboot header resides.

After the audit, provide a brief plan of changes.

Identify the integration points before starting implementation.

---

## 5. Step 2. Multiboot header

### 5.1. Purpose

The Multiboot header tells GRUB that the ELF file contains a Multiboot 1 kernel.

GRUB searches for this header near the beginning of the file.

The specification requires the header to meet these conditions.

- Fit entirely within the first 8192 bytes of the file.
- Have 4-byte alignment.
- Contain the correct magic value.
- Contain flags.
- Contain a checksum.

### 5.2. Constants

Define the following constants.

MULTIBOOT_HEADER_MAGIC = 0x1BADB002

MULTIBOOT_BOOTLOADER_MAGIC = 0x2BADB002

Use the following flags.

MULTIBOOT_FLAGS = 0x00000043

Flag meanings

BIT 0:
Align modules on page boundaries.

BIT 1:
Request memory information.

BIT 6:
Request memory map.

Checksum:

checksum = -(MULTIBOOT_HEADER_MAGIC + MULTIBOOT_FLAGS)

Verify the following equality.

magic + flags + checksum = 0

All three fields must be 32 bits wide.

### 5.3. Implementation

Create or adapt the following file.

boot/multiboot.asm

Example

```nasm
section .multiboot_header
align 4

multiboot_header:
    dd 0x1BADB002
    dd 0x00000043
    dd -(0x1BADB002 + 0x00000043)
```

Keep a single copy of the header.

### 5.4. Linker script integration

Check that the .multiboot_header section meets these requirements.

- The linker retains it.
- It appears in the ELF file.
- It precedes the other kernel sections.
- It fits within the first 8192 bytes of the ELF file.
- It has the required alignment.

Use KEEP() in the linker script if necessary.

Keep the kernel load address unchanged unless a change is necessary.

### 5.5. Verification

Run the following command.

```bash
grub-file --is-x86-multiboot kernel.elf
```

Expect a successful exit.

Also run these commands.

```bash
readelf -S kernel.elf
objdump -h kernel.elf
```

Check the actual file offset of the header as well as the section's virtual address.

---

## 6. Step 3. Receiving arguments from GRUB

### 6.1. Registers

When Multiboot 1 transfers control to the kernel, the registers hold these values.

- EAX = `0x2BADB002`
- EBX = physical address of the Multiboot Information structure.

Save these values before existing code reuses the registers.

### 6.2. Entry point integration

Do not create a new entry point.

Use the existing entry point.

Make only the changes needed to preserve the Multiboot arguments.

Save both values.

- Multiboot Magic.
- MBI address.

**Important**

Save the values before calling functions or running code that might change EAX and EBX.

### 6.3. Passing arguments to C

Pass two arguments to the existing kernel_main function or use the existing boot context mechanism.

Preferred interface

```c
void kernel_main(
    uint32_t multiboot_magic,
    uint32_t multiboot_info_address
);
```

Follow the compiler's ABI.

If kernel_main already has a different signature, first determine the safest way to integrate the arguments.

### 6.4. Verification

Print the following information at startup.

```text
[BOOT] Multiboot Magic: 0x2BADB002
[BOOT] Multiboot Info Address: 0xXXXXXXXX
```

If the magic value differs from the expected value, take these steps.

- Stop Multiboot initialization.
- Report the error through the existing output system.
- Halt the kernel.

---

## 7. Step 4. Defining Multiboot structures

Create the following file.

`include/boot/multiboot.h`

Use only fixed-width types.

### 7.1. Multiboot Information Structure

Implement this structure.

```c
struct multiboot_info {
    uint32_t flags;

    uint32_t mem_lower;
    uint32_t mem_upper;

    uint32_t boot_device;

    uint32_t cmdline;

    uint32_t mods_count;
    uint32_t mods_addr;

    uint32_t syms[4];

    uint32_t mmap_length;
    uint32_t mmap_addr;

    uint32_t drives_length;
    uint32_t drives_addr;

    uint32_t config_table;

    uint32_t boot_loader_name;

    uint32_t apm_table;

    uint32_t vbe_control_info;
    uint32_t vbe_mode_info;

    uint16_t vbe_mode;
    uint16_t vbe_interface_seg;
    uint16_t vbe_interface_off;
    uint16_t vbe_interface_len;
} __attribute__((packed));
```

The structure must occupy 88 bytes.

Add compile-time checks.

```c
_Static_assert(sizeof(struct multiboot_info) == 88,
               "Invalid Multiboot Info size");
```

Also check the `offsetof` values of key fields.

- flags = 0
- mem_lower = 4
- mem_upper = 8
- cmdline = 16
- mmap_length = 44
- mmap_addr = 48
- boot_loader_name = 64

### 7.2. Address handling

All addresses supplied by Multiboot are initially physical addresses.

Keep `uint32_t` fields in the structure instead of replacing them with native C pointers.

Convert physical addresses to pointers explicitly in a separate step.

At this stage paging is still disabled. Direct access to physical addresses is acceptable if the existing kernel layout and memory access rules allow it.

---

## 8. Step 5. Handling MBI flags

Define the following flags.

```c
#define MULTIBOOT_INFO_MEMORY       (1u << 0)
#define MULTIBOOT_INFO_BOOTDEV      (1u << 1)
#define MULTIBOOT_INFO_CMDLINE      (1u << 2)
#define MULTIBOOT_INFO_MODS         (1u << 3)
#define MULTIBOOT_INFO_AOUT_SYMS    (1u << 4)
#define MULTIBOOT_INFO_ELF_SHDR     (1u << 5)
#define MULTIBOOT_INFO_MEM_MAP      (1u << 6)
#define MULTIBOOT_INFO_DRIVE_INFO   (1u << 7)
#define MULTIBOOT_INFO_CONFIG_TABLE (1u << 8)
#define MULTIBOOT_INFO_BOOT_LOADER  (1u << 9)
#define MULTIBOOT_INFO_APM_TABLE    (1u << 10)
#define MULTIBOOT_INFO_VBE_INFO     (1u << 11)
```

Check the corresponding bit before using any MBI field.

Example

```c
if (mbi->flags & MULTIBOOT_INFO_MEMORY) {
    // The mem_lower and mem_upper fields are available.
}
```

Do not assume that every field is populated.

---

## 9. Step 6. Reading bootloader information

Create the following file.

`kernel/boot/multiboot.c`

Implement this function.

```c
void multiboot_print_info(const struct multiboot_info *mbi);
```

The function must print the following information.

- Multiboot Magic.
- MBI address.
- Bootloader name.
- Command line.
- Memory information.
- Boot device.
- Module count.

### 9.1. Bootloader Name

Check this flag.

`MULTIBOOT_INFO_BOOT_LOADER`

When the flag is set, follow these steps.

Read the string at physical address `boot_loader_name`.

Print the result.

```text
[BOOT] Bootloader: GRUB ...
```

If the flag is clear, print this message.

```text
[BOOT] Bootloader: Unknown
```

### 9.2. Command Line

Check this flag.

`MULTIBOOT_INFO_CMDLINE`

Read the string at address `cmdline`.

Print the result.

```text
[BOOT] Kernel command line: ...
```

If the information is missing, print this message.

```text
[BOOT] Kernel command line: Not provided
```

Limit the maximum length of printed strings.

Bound reads even when a string has no terminating zero.

### 9.3. Memory Information

Check this flag.

`MULTIBOOT_INFO_MEMORY`

Print both fields.

- `mem_lower`.
- `mem_upper`.

Values are in KiB.

**Important**

Neither `mem_lower` nor `mem_upper` replaces the memory map.

Use the memory map for physical memory management in later stages.

### 9.4. Boot Device

Check this flag.

`MULTIBOOT_INFO_BOOTDEV`

Print the raw `boot_device` value.

If needed, decode the fields according to the Multiboot 1 specification.

Do not interpret the value as an ordinary physical address.

---

## 10. Step 7. Implementing the memory map

This is the main part of the current stage.

Create the following file.

`kernel/boot/multiboot_mmap.c`

The memory map describes physical memory regions in the system.

The PMM will use this map.

### 10.1. Entry layout

Implement the following structure.

```c
struct multiboot_mmap_entry {
    uint32_t size;
    uint64_t addr;
    uint64_t len;
    uint32_t type;
} __attribute__((packed));
```

Standard entry size

24 bytes.

Individual entries may have a different size.

The `size` field counts the bytes following the `size` field itself.

Total entry size

`entry->size + sizeof(entry->size)`

### 10.2. Memory types

Define the following types.

```c
#define MULTIBOOT_MEMORY_AVAILABLE 1
#define MULTIBOOT_MEMORY_RESERVED  2
#define MULTIBOOT_MEMORY_ACPI      3
#define MULTIBOOT_MEMORY_NVS       4
#define MULTIBOOT_MEMORY_BADRAM    5
```

Interpret the values as follows.

- AVAILABLE means usable memory.
- RESERVED means reserved memory.
- ACPI: ACPI Reclaimable Memory.
- NVS: ACPI Non-Volatile Storage.
- BADRAM means faulty memory.

Exclude RESERVED, ACPI, NVS and BADRAM regions from ordinary allocation.

### 10.3. Traversal algorithm

Implement this function.

```c
void multiboot_print_mmap(const struct multiboot_info *mbi);
```

Follow these steps.

1. Validate the MBI pointer.
2. Check `MULTIBOOT_INFO_MEM_MAP`.
3. Validate `mmap_addr`.
4. Validate `mmap_length`.
5. Compute the end of the memory map with overflow checks.
6. Point to the start of the map.
7. While the current position is below the end, repeat these steps.
   - Check that enough bytes remain for the `size` field.
   - Read `size`.
   - Check the minimum valid entry size.
   - Verify that the entire entry fits in the remaining region.
   - Read `addr`.
   - Read `len`.
   - Read `type`.
   - Print the information.
   - Advance to the next entry.

Use this formula to advance.

`next = current + sizeof(uint32_t) + entry->size`

Avoid this calculation.

`mmap_length / sizeof(struct multiboot_mmap_entry)`

It gives incorrect results because entries may contain extensions.

### 10.4. Validation

Check all of these conditions.

- `size` is nonzero.
- `size` covers all mandatory fields.
- The entry fits within `mmap_length`.
- Computing the next address does not overflow.
- `mmap_length` is nonzero.
- The map size bounds the number of entries processed.

On encountering a malformed entry, take these steps.

- Print a diagnostic message.
- Stop parsing.
- Do not access the next entry.

### 10.5. Output

Output format

```text
[MMAP] Physical Memory Map:
[MMAP] ---------------------------------
[MMAP] Base: 0x0000000000000000
[MMAP] Length: 0x000000000009FC00
[MMAP] Type: AVAILABLE

[MMAP] Base: 0x0000000000100000
[MMAP] Length: 0x0000000003F00000
[MMAP] Type: AVAILABLE
```

Always print addresses and sizes as 64-bit values.

Avoid truncating values to `uint32_t`.

Never print fabricated data when the memory map is missing.

---

## 11. Step 8. Preparing data for the future PMM

Leave implementation of the physical memory manager for a later stage.

Provide a convenient interface for retrieving physical memory region information.

Proposed interface

```c
struct memory_region {
    uint64_t base;
    uint64_t length;
    uint32_t type;
};
```

Allow for later conversion of Multiboot memory map entries into an array of `memory_region` structures.

The PMM will be able to use this array to identify the following regions.

- Free memory.
- Reserved regions.
- Regions occupied by the kernel.
- Regions occupied by boot modules.
- Unusable regions.

**Important**

The Multiboot memory map does not guarantee that every AVAILABLE region is immediately free for use.

Account for memory occupied by the following components.

- Kernel.
- Stack.
- Multiboot Information Structure.
- Memory Map.
- Boot modules.
- Other required structures.

For now, the design only needs to accommodate these constraints in the future.

---

## 12. Step 9. Handling boot modules

Check this flag.

`MULTIBOOT_INFO_MODS`

Descriptor layout

```c
struct multiboot_module {
    uint32_t mod_start;
    uint32_t mod_end;
    uint32_t string;
    uint32_t reserved;
} __attribute__((packed));
```

Size

16 bytes.

When `mods_count > 0`, follow these steps.

1. Locate the descriptor array.
2. Print the module count.
3. For each module, print the following information.
   - Starting physical address.
   - Ending physical address.
   - Size.
   - Module command line, if present.

Verify these conditions.

- `mod_end >= mod_start`.
- The size calculation does not overflow.
- The array address is valid.
- All accesses stay within accessible memory.

Loading and interpreting module contents is outside this stage.

---

## 13. Step 10. Integrating with kernel initialization

Initialize Multiboot at the appropriate point in the existing startup sequence.

Preserve the initialization order of existing subsystems unless a change is necessary.

Recommended sequence

1. Existing entry point.
2. Existing stack setup.
3. Existing GDT initialization.
4. Existing IDT initialization.
5. Initialize basic output.
6. Check the Multiboot magic value.
7. Validate the MBI.
8. Process general information.
9. Process the memory map.
10. Prepare boot information for future subsystems.

Adapt the exact order to Houston's existing architecture.

Usage example

```c
void kernel_main(
    uint32_t multiboot_magic,
    uint32_t multiboot_info_address
) {
    // Existing kernel initialization.

    if (!multiboot_init(
            multiboot_magic,
            multiboot_info_address
        )) {
        panic("Multiboot initialization failed");
    }

    multiboot_print_info(multiboot_get_info());
    multiboot_print_mmap(multiboot_get_info());

    // Continue the existing kernel boot sequence.
}
```

Adapt this example if the project already uses a different initialization mechanism.

---

## 14. Step 11. Error handling

Implement a common mechanism for handling Multiboot errors.

Handle the following cases.

- Incorrect Multiboot magic value.
- Zero MBI address.
- Missing memory map.
- Empty memory map.
- Corrupt memory map entry.
- Invalid entry size.
- Address calculation overflow.
- Missing command line.
- Missing bootloader name.
- Invalid boot module data.

A missing optional field is nonfatal.

Treat an error as critical when it prevents safe processing of the remaining boot information.

Prevent hangs and arbitrary memory reads when structures are corrupt.

---

## 15. Step 12. Build system

Update the existing build system.

Add the following source files.

- `boot/multiboot.asm`
- `kernel/boot/multiboot.c`
- `kernel/boot/multiboot_mmap.c`

Add the required include directories.

Verify these conditions.

- NASM assembles the assembly sources.
- The cross-compiler compiles the C sources.
- Linking produces ELF32.
- The linker retains the Multiboot header.
- The existing entry point remains in use.
- All symbols resolve correctly.

Keep the existing build system.

---

## 16. Step 13. Testing

### 16.1. ELF verification

Run these commands.

```bash
file kernel.elf
readelf -h kernel.elf
```

Check for the following properties.

- ELF32.
- Machine: Intel 80386.
- Correct entry point.

### 16.2. Multiboot verification

Run this command.

```bash
grub-file --is-x86-multiboot kernel.elf
```

The command must exit successfully.

### 16.3. Boot test

Create the ISO using the existing project workflow.

Run this command.

```bash
qemu-system-i386 -cdrom houston.iso -m 128M
```

Expected output

```text
[BOOT] Houston OS starting...
[BOOT] Multiboot Magic: 0x2BADB002
[BOOT] Multiboot validation: OK
[BOOT] MBI validation: OK
[BOOT] Bootloader: GRUB ...
[BOOT] Memory information: OK
[BOOT] Memory Map: OK
```

### 16.4. Memory map verification

Check the following conditions.

- The map contains entries.
- The parser processes entries correctly.
- The output shows full addresses.
- The output shows full lengths.
- Memory types are identified correctly.
- Traversal ends exactly at the end of the map.

### 16.5. Additional scenarios

Test handling of the following cases.

- Missing command line.
- Missing bootloader name.
- Missing memory map.
- Empty memory map.
- Invalid entry size.
- Incorrect magic value.

Where possible, test corrupt structures in separate parser tests using synthetic data.

Never deliberately pass invalid physical addresses to a running kernel without a safe range validation mechanism.

---

## 17. Expected project layout

Preferred layout

```text
boot/
    entry.asm
    multiboot.asm

include/
    boot/
        multiboot.h
        multiboot_mmap.h

kernel/
    boot/
        multiboot.c
        multiboot_mmap.c

    main.c
```

This layout is a recommendation. It does not require restructuring the existing project.

Follow Houston's existing file organization conventions if they differ.

---

## 18. Completion criteria

The stage is complete when all conditions hold.

### Multiboot Header

- [ ] The header is implemented.
- [ ] The header conforms to Multiboot 1.
- [ ] The header fits within the first 8192 bytes of the ELF file.
- [ ] The header has 4-byte alignment.
- [ ] The checksum is correct.
- [ ] `grub-file` confirms compatibility.

### Boot Parameters

- [ ] EAX is preserved correctly.
- [ ] EBX is preserved correctly.
- [ ] The magic value is checked.
- [ ] The MBI address is passed to C.
- [ ] The existing boot sequence still works.

### MBI

- [ ] The structure is defined correctly.
- [ ] The size is 88 bytes.
- [ ] Key field offsets have been verified.
- [ ] Flags are handled correctly.
- [ ] Optional fields are checked before use.

### Memory Map

- [ ] The entry structure is implemented.
- [ ] Traversal accounts for variable entry sizes.
- [ ] Bounds are checked.
- [ ] Overflow is checked.
- [ ] Memory types are identified correctly.
- [ ] 64-bit addresses retain their full width.

### Additional Information

- [ ] The bootloader name is handled.
- [ ] The command line is handled.
- [ ] The boot device is handled.
- [ ] Modules are handled.

### Integration

- [ ] The original GDT implementation remains in place.
- [ ] The original IDT implementation remains in place.
- [ ] The existing entry point is preserved.
- [ ] The existing stack is preserved.
- [ ] The build system is preserved.
- [ ] The kernel builds successfully.
- [ ] ISO creation succeeds.
- [ ] QEMU boots the kernel.
- [ ] The logs show the memory map.

---

## 19. Implementation report

After completing the work, the agent must report the following.

1. Components implemented.
2. Files created.
3. Files modified.
4. Changes required in the existing boot sequence.
5. How Multiboot arguments are passed.
6. How the memory map parser works.
7. Safety checks added.
8. Build results.
9. Results of the `grub-file` check.
10. QEMU boot results.
11. Remaining issues.

Include examples from actual boot logs.

Report a test as passing only after running it.

---

## 20. AI agent workflow

Stay strictly within the current roadmap stage.

Follow these rules.

- Study the existing project first.
- Preserve existing implementations.
- Avoid duplicating functionality.
- Avoid unnecessary abstractions.
- Obtain approval before changing the architecture.
- Stay within this roadmap stage.
- Justify every change.
- Check the build after each logical step.
- Never hide build errors by downgrading them to warnings or disabling checks.

If the existing infrastructure has a problem, stop and report it.

After successfully implementing Multiboot, stop and wait for user confirmation.

Do not start the next roadmap stage automatically.
