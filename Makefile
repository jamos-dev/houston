# Houston - Makefile for i386 kernel

# Cross-toolchain path
CROSS_TOOLCHAIN := /home/jamos/dev/oses/leda/tools
CC := $(CROSS_TOOLCHAIN)/bin/i686-elf-gcc
AS := nasm
LD := $(CROSS_TOOLCHAIN)/bin/i686-elf-ld

# Compiler flags
CFLAGS := -m32 -ffreestanding -Wall -Wextra -fno-stack-protector -nostdlib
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
ASM_SRCS := $(ARCH_DIR)/entry.asm \
	$(ARCH_DIR)/io.asm \
	$(ARCH_DIR)/gdt_entry.asm \
	$(ARCH_DIR)/cpu.asm \
	$(ARCH_DIR)/idt_entry.asm \
	$(ARCH_DIR)/pic_entry.asm
C_SRCS := $(KERNEL_DIR)/main.c \
	$(KERNEL_DIR)/vga.c \
	$(KERNEL_DIR)/gdt.c \
	$(KERNEL_DIR)/printk.c \
	$(KERNEL_DIR)/idt.c \
	$(KERNEL_DIR)/pic.c \
	$(KERNEL_DIR)/pit.c \
	$(KERNEL_DIR)/multiboot.c \
	$(KERNEL_DIR)/string.c \
	$(KERNEL_DIR)/memory/pmm.c \
	$(KERNEL_DIR)/memory/multiboot_memory.c

# Object files
OBJ_DIR := build/obj
ASM_OBJS := $(patsubst $(ARCH_DIR)/%.asm,$(OBJ_DIR)/%.o,$(ASM_SRCS))
C_OBJS := $(patsubst $(KERNEL_DIR)/%.c,$(OBJ_DIR)/%.o,$(C_SRCS))
ALL_OBJS := $(ASM_OBJS) $(C_OBJS)

# Linker script
LINKER_SCRIPT := linker.ld

.PHONY: all build run iso clean dirs

all: build

dirs:
	@mkdir -p build $(OBJ_DIR) $(OBJ_DIR)/arch/i386 $(OBJ_DIR)/kernel $(OBJ_DIR)/kernel/memory $(OBJ_DIR)/drivers

build: dirs $(KERNEL_ELF)

$(KERNEL_ELF): $(ALL_OBJS) $(LINKER_SCRIPT)
	@echo "Linking $@..."
	$(LD) -m elf_i386 -T $(LINKER_SCRIPT) -o $@ $(ALL_OBJS)
	@echo "Build complete: $@"

$(OBJ_DIR)/%.o: $(ARCH_DIR)/%.asm
	@echo "ASM $< -> $@"
	$(AS) $(ASFLAGS) $< -o $@

$(OBJ_DIR)/memory/%.o: $(KERNEL_DIR)/memory/%.c
	@mkdir -p $(OBJ_DIR)/memory
	@echo "CC $< -> $@"
	$(CC) $(CFLAGS) -I$(KERNEL_DIR)/include -c $< -o $@

$(OBJ_DIR)/%.o: $(KERNEL_DIR)/%.c
	@echo "CC $< -> $@"
	$(CC) $(CFLAGS) -I$(KERNEL_DIR)/include -c $< -o $@

ISOFS_DIR := build/isofs

iso: build
	@echo "Creating ISO image..."
	rm -rf $(ISOFS_DIR)
	mkdir -p $(ISOFS_DIR)/boot/grub
	cp $(KERNEL_ELF) $(ISOFS_DIR)/boot/
	cp grub.cfg $(ISOFS_DIR)/boot/grub/
	grub-mkrescue -o $(ISO_FILE) $(ISOFS_DIR) 2>&1
	@echo "ISO created: $(ISO_FILE)"

run: iso
	@echo "Starting QEMU..."
	qemu-system-i386 -cdrom $(ISO_FILE) -m 64

clean:
	@echo "Cleaning..."
	rm -rf build
