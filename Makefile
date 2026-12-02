# Houston - Makefile for i386 kernel

# Cross-toolchain path
CROSS_TOOLCHAIN := /home/jamos/dev/oses/leda/tools/bin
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
ASM_SRCS := $(ARCH_DIR)/entry.asm
C_SRCS := $(KERNEL_DIR)/main.c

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
	@mkdir -p build $(OBJ_DIR) $(OBJ_DIR)/arch/i386 $(OBJ_DIR)/kernel $(OBJ_DIR)/drivers

build: dirs $(KERNEL_ELF)

$(KERNEL_ELF): $(ALL_OBJS) $(LINKER_SCRIPT)
	@echo "Linking $@..."
	$(LD) -m elf_i386 -T $(LINKER_SCRIPT) -o $@ $(ALL_OBJS)
	@echo "Build complete: $@"

$(OBJ_DIR)/%.o: $(ARCH_DIR)/%.asm
	@echo "ASM $< -> $@"
	$(AS) $(ASFLAGS) $< -o $@

$(OBJ_DIR)/%.o: $(KERNEL_DIR)/%.c
	@echo "CC $< -> $@"
	$(CC) $(CFLAGS) -c $< -o $@

iso: build
	@echo "Creating ISO image..."
	grub-mkrescue -o $(ISO_FILE) --force-floppy-boot \
		--overlay-files "/boot/grub/grub.cfg:grub.cfg" \
		. || grub2-mkrescue -o $(ISO_FILE) --force-floppy-boot \
		--overlay-files "/boot/grub/grub.cfg:grub.cfg" \
		.
	@echo "ISO created: $(ISO_FILE)"

run: iso
	@echo "Starting QEMU..."
	qemu-system-i386 -cdrom $(ISO_FILE) -monitor none

clean:
	@echo "Cleaning..."
	rm -rf build
