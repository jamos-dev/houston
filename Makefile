# Houston - Makefile for i386 kernel

# Use PATH unless a cross-toolchain root is specified.
CROSS_PREFIX := $(if $(CROSS_TOOLCHAIN),$(CROSS_TOOLCHAIN)/bin/)i686-elf-
CC := $(CROSS_PREFIX)gcc
AS := nasm
LD := $(CROSS_PREFIX)ld

# Compiler flags
CFLAGS := -m32 -ffreestanding -Wall -Wextra -fno-stack-protector -nostdlib \
	-Iinclude
ASFLAGS := -f elf32

# Directories
SRC_DIR := src
ARCH_DIR := $(SRC_DIR)/arch/i386
KERNEL_DIR := $(SRC_DIR)/kernel
DRIVER_DIR := $(SRC_DIR)/drivers

# Output
KERNEL_ELF := build/houston.elf
KERNEL_BIN := build/houston.bin
ISO_FILE := build/houston.iso

# Homebrew installs GRUB tools with the i686-elf- prefix.
GRUB_MKRESCUE ?= $(shell command -v grub-mkrescue || command -v i686-elf-grub-mkrescue)

HOST_OS := $(shell uname -s)
ifeq ($(HOST_OS),Darwin)
QEMU_DISPLAY := -display cocoa,zoom-to-fit=on
endif

# Source files
ASM_SRCS := $(ARCH_DIR)/boot/entry.asm \
	$(ARCH_DIR)/cpu/io.asm \
	$(ARCH_DIR)/cpu/gdt_load.asm \
	$(ARCH_DIR)/cpu/tss_load.asm \
	$(ARCH_DIR)/cpu/cpu.asm \
	$(ARCH_DIR)/cpu/context.asm \
	$(ARCH_DIR)/memory/paging_cpu.asm \
	$(ARCH_DIR)/interrupts/idt_entry.asm \
	$(ARCH_DIR)/interrupts/irq_stubs.asm
C_SRCS := $(KERNEL_DIR)/core/main.c \
	$(ARCH_DIR)/cpu/context_prepare.c \
	$(KERNEL_DIR)/thread.c \
	$(KERNEL_DIR)/thread_list.c \
	$(ARCH_DIR)/memory/paging.c \
	$(DRIVER_DIR)/video/vga.c \
	$(ARCH_DIR)/cpu/gdt.c \
	$(ARCH_DIR)/cpu/reboot.c \
	$(KERNEL_DIR)/console/printk.c \
	$(ARCH_DIR)/interrupts/idt.c \
	$(ARCH_DIR)/interrupts/pic.c \
	$(ARCH_DIR)/timer/pit.c \
	$(KERNEL_DIR)/boot/multiboot.c \
	$(SRC_DIR)/lib/string.c \
	$(KERNEL_DIR)/memory/pmm.c \
	$(KERNEL_DIR)/memory/vmm.c \
	$(KERNEL_DIR)/memory/heap.c \
	$(KERNEL_DIR)/memory/user_stack.c \
	$(KERNEL_DIR)/memory/multiboot_memory.c \
	$(ARCH_DIR)/interrupts/interrupt_debug.c

# Object files
OBJ_DIR := build/obj
TEST_MODES := $(THREAD_TESTS) $(THREAD_LIST_TESTS) $(HEAP_TESTS) $(VMM_TESTS) $(RING3_TESTS) $(RAMFS_TESTS) $(FS_TESTS) $(FAT16_TESTS) $(FAT16_WRITE_TESTS) $(FAT16_ERROR_TESTS)
ifneq ($(word 2,$(filter 1,$(TEST_MODES))),)
$(error Select only one test configuration)
endif

ifeq ($(FAT16_ERROR_TESTS),1)
CFLAGS += -DFAT16_TESTS
C_SRCS += $(DRIVER_DIR)/ata.c $(KERNEL_DIR)/fat16.c $(KERNEL_DIR)/tests/fat16_error_test.c
TEST_LDFLAGS := --wrap=ata_read_sector --wrap=ata_write_sector
OBJ_DIR := build/fat16-error-tests/obj
KERNEL_ELF := build/fat16-error-tests/houston.elf
ISO_FILE := build/fat16-error-tests/houston.iso
override QEMU_SNAPSHOT := -snapshot
else ifeq ($(FAT16_WRITE_TESTS),1)
CFLAGS += -DFAT16_TESTS
C_SRCS += $(DRIVER_DIR)/ata.c $(KERNEL_DIR)/fat16.c $(KERNEL_DIR)/tests/fat16_write_test.c
OBJ_DIR := build/fat16-write-tests/obj
KERNEL_ELF := build/fat16-write-tests/houston.elf
ISO_FILE := build/fat16-write-tests/houston.iso
# Keep all guest writes in a temporary QEMU overlay.
override QEMU_SNAPSHOT := -snapshot
else ifeq ($(FAT16_TESTS),1)
CFLAGS += -DFAT16_TESTS
C_SRCS += $(DRIVER_DIR)/ata.c $(KERNEL_DIR)/fat16.c $(KERNEL_DIR)/tests/fat16_test.c
OBJ_DIR := build/fat16-tests/obj
KERNEL_ELF := build/fat16-tests/houston.elf
else ifeq ($(FS_TESTS),1)
CFLAGS += -DFS_TESTS
C_SRCS += $(KERNEL_DIR)/ramfs.c $(KERNEL_DIR)/fs.c $(KERNEL_DIR)/tests/fs_test.c
TEST_LDFLAGS := --wrap=kmalloc
OBJ_DIR := build/fs-tests/obj
KERNEL_ELF := build/fs-tests/houston.elf
else ifeq ($(RAMFS_TESTS),1)
CFLAGS += -DRAMFS_TESTS
C_SRCS += $(KERNEL_DIR)/ramfs.c $(KERNEL_DIR)/fs.c $(KERNEL_DIR)/tests/ramfs_test.c
TEST_LDFLAGS := --wrap=kmalloc
OBJ_DIR := build/ramfs-tests/obj
KERNEL_ELF := build/ramfs-tests/houston.elf
else ifeq ($(RING3_TESTS),1)
CFLAGS += -DRING3_TESTS
ASM_SRCS += $(ARCH_DIR)/cpu/user_code_test.asm $(ARCH_DIR)/cpu/user_mode.asm
C_SRCS += $(KERNEL_DIR)/tests/ring3_test.c
OBJ_DIR := build/ring3-tests/obj
KERNEL_ELF := build/ring3-tests/houston.elf
else ifeq ($(THREAD_TESTS),1)
CFLAGS += -DTHREAD_TESTS
ASM_SRCS += $(ARCH_DIR)/cpu/context_test.asm
C_SRCS += $(KERNEL_DIR)/tests/thread_test.c
OBJ_DIR := build/thread-tests/obj
KERNEL_ELF := build/thread-tests/houston.elf
else ifeq ($(THREAD_LIST_TESTS),1)
CFLAGS += -DTHREAD_LIST_TESTS
C_SRCS += $(KERNEL_DIR)/tests/thread_list_test.c
OBJ_DIR := build/thread-list-tests/obj
KERNEL_ELF := build/thread-list-tests/houston.elf
else ifeq ($(HEAP_TESTS),1)
CFLAGS += -DHEAP_TESTS
C_SRCS += $(KERNEL_DIR)/tests/heap_test.c
OBJ_DIR := build/heap-tests/obj
KERNEL_ELF := build/heap-tests/houston.elf
else ifeq ($(VMM_TESTS),1)
CFLAGS += -DVMM_TESTS
C_SRCS += $(KERNEL_DIR)/tests/vmm_test.c $(KERNEL_DIR)/tests/user_stack_test.c
TEST_LDFLAGS := --wrap=pmm_alloc_frame --wrap=vmm_map_page
OBJ_DIR := build/vmm-tests/obj
KERNEL_ELF := build/vmm-tests/houston.elf
else
C_SRCS += $(KERNEL_DIR)/ramfs.c $(KERNEL_DIR)/fs.c $(KERNEL_DIR)/fat16.c
C_SRCS += $(DRIVER_DIR)/input/keyboard.c $(DRIVER_DIR)/ata.c
C_SRCS += $(KERNEL_DIR)/shell/shell.c
endif

ASM_OBJS := $(patsubst $(SRC_DIR)/%.asm,$(OBJ_DIR)/%.o,$(ASM_SRCS))
C_OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(C_SRCS))
ALL_OBJS := $(ASM_OBJS) $(C_OBJS)

# Linker script
LINKER_SCRIPT := linker/i386.ld

.PHONY: all build run debug iso clean dirs disk run-disk debug-disk
.PHONY: disk-fat16 run-fat16 debug-fat16

all: build

dirs:
	@mkdir -p build $(OBJ_DIR)

build: dirs $(KERNEL_ELF)

$(KERNEL_ELF): $(ALL_OBJS) $(LINKER_SCRIPT)
	@echo "Linking $@..."
	$(LD) -m elf_i386 $(TEST_LDFLAGS) -T $(LINKER_SCRIPT) -o $@ $(ALL_OBJS)
	@echo "Build complete: $@"

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.asm
	@mkdir -p $(@D)
	@echo "ASM $< -> $@"
	$(AS) $(ASFLAGS) $< -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(@D)
	@echo "CC $< -> $@"
	$(CC) $(CFLAGS) -c $< -o $@

ISOFS_DIR := build/isofs

iso: build
	@test -n "$(GRUB_MKRESCUE)" || { echo "Missing grub-mkrescue or i686-elf-grub-mkrescue in PATH" >&2; exit 1; }
	@echo "Creating ISO image..."
	rm -rf $(ISOFS_DIR)
	mkdir -p $(ISOFS_DIR)/boot/grub
	cp $(KERNEL_ELF) $(ISOFS_DIR)/boot/
	cp boot/grub.cfg $(ISOFS_DIR)/boot/grub/
	"$(GRUB_MKRESCUE)" -o $(ISO_FILE) $(ISOFS_DIR) 2>&1
	@echo "ISO created: $(ISO_FILE)"

# Keep the disposable RAW disk separate from the GRUB ISO tree.
disk:
	@test ! -L build && test ! -L build/disk.img || { echo "Refusing a symlinked disk path" >&2; exit 1; }
	@mkdir -p build
	@if [ ! -e build/disk.img ]; then \
		set -C; dd if=/dev/zero bs=1048576 count=16 > build/disk.img; \
	fi
	@test -f build/disk.img && test "$$(wc -c < build/disk.img)" -eq 16777216 || \
		{ echo "Expected a 16 MiB regular file at build/disk.img" >&2; exit 1; }

disk-fat16:
	python3 scripts/create_fat16.py

run-disk debug-disk: disk
run-fat16 debug-fat16: disk-fat16
run-disk debug-disk: private override DISK_IMAGE := build/disk.img
run-fat16 debug-fat16: private override DISK_IMAGE := build/fat16.img
run-disk debug-disk run-fat16 debug-fat16: private QEMU_DISK = -machine pc -boot order=d \
	-drive file=$(DISK_IMAGE),format=raw,if=none,id=houston \
	-device ide-hd,drive=houston,bus=ide.0,unit=0
debug: private QEMU_DEBUG := -s -S
debug-disk debug-fat16: private QEMU_DEBUG := -gdb tcp:127.0.0.1:1234 -S

run debug run-disk debug-disk run-fat16 debug-fat16: iso
	@echo "Starting QEMU..."
	qemu-system-i386 -cdrom $(ISO_FILE) -m 64 $(QEMU_DISPLAY) $(QEMU_DISK) $(QEMU_SNAPSHOT) $(QEMU_DEBUG)

clean:
	@echo "Cleaning..."
	@test ! -L build
	rm -rf build/obj build/isofs build/houston.elf build/houston.bin build/houston.iso
	rm -rf build/fat16-error-tests build/fat16-write-tests build/fat16-tests build/fs-tests build/ramfs-tests build/ring3-tests build/thread-tests \
		build/thread-list-tests build/heap-tests build/vmm-tests
