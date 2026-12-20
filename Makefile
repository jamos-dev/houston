# Houston - Makefile for i386 kernel

# Cross-toolchain path
CROSS_TOOLCHAIN := /home/jamos/dev/oses/leda/tools
CC := $(CROSS_TOOLCHAIN)/bin/i686-elf-gcc
AS := nasm
LD := $(CROSS_TOOLCHAIN)/bin/i686-elf-ld

# Compiler flags
CFLAGS := -m32 -ffreestanding -Wall -Wextra -fno-stack-protector -nostdlib \
	-Iinclude -Iinclude/arch/i386 -Iinclude/kernel -Iinclude/drivers -Iinclude/lib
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

# GRUB
GRUB_DIR := /usr/lib/grub/i386-pc

# Source files
ASM_SRCS := $(ARCH_DIR)/boot/entry.asm \
	$(ARCH_DIR)/io/io.asm \
	$(ARCH_DIR)/gdt/gdt_entry.asm \
	$(ARCH_DIR)/cpu/cpu.asm \
	$(ARCH_DIR)/paging_cpu.asm \
	$(ARCH_DIR)/interrupts/idt_entry.asm \
	$(ARCH_DIR)/interrupts/pic_entry.asm
C_SRCS := $(KERNEL_DIR)/core/main.c \
	$(ARCH_DIR)/paging.c \
	$(DRIVER_DIR)/video/vga.c \
	$(ARCH_DIR)/gdt/gdt.c \
	$(KERNEL_DIR)/console/printk.c \
	$(ARCH_DIR)/interrupts/idt.c \
	$(ARCH_DIR)/interrupts/pic.c \
	$(ARCH_DIR)/timer/pit.c \
	$(KERNEL_DIR)/boot/multiboot.c \
	$(SRC_DIR)/lib/string.c \
	$(KERNEL_DIR)/memory/pmm.c \
	$(KERNEL_DIR)/memory/vmm.c \
	$(KERNEL_DIR)/memory/multiboot_memory.c \
	$(SRC_DIR)/debug/debug.c

# Object files
OBJ_DIR := build/obj
ifeq ($(VMM_TESTS),1)
CFLAGS += -DVMM_TESTS
C_SRCS += $(KERNEL_DIR)/tests/vmm_test.c
OBJ_DIR := build/vmm-tests/obj
KERNEL_ELF := build/vmm-tests/houston.elf
endif

ASM_OBJS := $(patsubst $(ARCH_DIR)/%.asm,$(OBJ_DIR)/%.o,$(ASM_SRCS))
C_OBJS := $(patsubst $(SRC_DIR)/%.c,$(OBJ_DIR)/%.o,$(C_SRCS))
ALL_OBJS := $(ASM_OBJS) $(C_OBJS)

# Linker script
LINKER_SCRIPT := linker/i386.ld

.PHONY: all build run iso clean dirs

all: build

dirs:
	@mkdir -p build $(OBJ_DIR) \
		$(OBJ_DIR)/arch/i386/boot \
		$(OBJ_DIR)/arch/i386/io \
		$(OBJ_DIR)/arch/i386/cpu \
		$(OBJ_DIR)/arch/i386/gdt \
		$(OBJ_DIR)/arch/i386/interrupts \
		$(OBJ_DIR)/arch/i386/timer \
		$(OBJ_DIR)/kernel/core \
		$(OBJ_DIR)/kernel/boot \
		$(OBJ_DIR)/kernel/console \
		$(OBJ_DIR)/kernel/memory \
		$(OBJ_DIR)/drivers/video \
		$(OBJ_DIR)/lib \
		$(OBJ_DIR)/debug

build: dirs $(KERNEL_ELF)

$(KERNEL_ELF): $(ALL_OBJS) $(LINKER_SCRIPT)
	@echo "Linking $@..."
	$(LD) -m elf_i386 -T $(LINKER_SCRIPT) -o $@ $(ALL_OBJS)
	@echo "Build complete: $@"

$(OBJ_DIR)/%.o: $(ARCH_DIR)/%.asm
	@mkdir -p $(@D)
	@echo "ASM $< -> $@"
	$(AS) $(ASFLAGS) $< -o $@

$(OBJ_DIR)/%.o: $(SRC_DIR)/%.c
	@mkdir -p $(@D)
	@echo "CC $< -> $@"
	$(CC) $(CFLAGS) -c $< -o $@

ISOFS_DIR := build/isofs

iso: build
	@echo "Creating ISO image..."
	rm -rf $(ISOFS_DIR)
	mkdir -p $(ISOFS_DIR)/boot/grub
	cp $(KERNEL_ELF) $(ISOFS_DIR)/boot/
	cp boot/grub.cfg $(ISOFS_DIR)/boot/grub/
	grub-mkrescue -o $(ISO_FILE) $(ISOFS_DIR) 2>&1
	@echo "ISO created: $(ISO_FILE)"

run: iso
	@echo "Starting QEMU..."
	qemu-system-i386 -cdrom $(ISO_FILE) -m 64

debug: iso
	@echo "Staring QEMU for debug..."
	qemu-system-i386 -cdrom $(ISO_FILE) -m 64 -s -S

clean:
	@echo "Cleaning..."
	rm -rf build
