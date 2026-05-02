# Makefile for Reissue Linux 0.0.1
# x86_64 UEFI kernel with Clang/LLVM toolchain

# Directories
KERNEL_DIR := kernel
ARCH_DIR := $(KERNEL_DIR)/arch/x86_64
INCLUDE_DIR := include
BOOT_DIR := boot

# Build directories
BUILD_DIR := build
KERNEL_BUILD := $(BUILD_DIR)/kernel
ARCH_BUILD := $(BUILD_DIR)/arch

# Toolchain
CC := clang
AS := nasm
LD := x86_64-elf-ld
OBJCOPY := x86_64-elf-objcopy
MKFS_FAT := mkfs.fat
LIMINE := $(BOOT_DIR)/limine/limine-binary/limine

# Target
TARGET := x86_64-unknown-none
KERNEL_ELF := $(BUILD_DIR)/kernel.elf
KERNEL_BIN := $(BUILD_DIR)/kernel.bin

# Compiler flags
CFLAGS := -target $(TARGET) \
          -ffreestanding \
          -fno-stack-protector \
          -fno-stack-check \
          -fno-lto \
          -fno-pie \
          -fno-pic \
          -mno-red-zone \
          -mcmodel=large \
          -march=x86-64 \
          -O2 \
          -Wall \
          -Wextra \
          -I$(INCLUDE_DIR) \
          -I$(KERNEL_DIR)

# Assembler flags
ASFLAGS := -f elf64

# Linker flags
LDFLAGS := -T kernel.ld -nostdlib

# Source files
C_SOURCES := $(wildcard $(KERNEL_DIR)/*.c)
ASM_SOURCES := $(wildcard $(ARCH_DIR)/*.s)

# Object files
C_OBJECTS := $(patsubst $(KERNEL_DIR)/%.c,$(KERNEL_BUILD)/%.o,$(C_SOURCES))
ASM_OBJECTS := $(patsubst $(ARCH_DIR)/%.s,$(ARCH_BUILD)/%.o,$(ASM_SOURCES))
OBJECTS := $(C_OBJECTS) $(ASM_OBJECTS)

# Default target
all: $(KERNEL_ELF) $(KERNEL_BIN) image

# Create build directories
$(BUILD_DIR):
	@mkdir -p $(KERNEL_BUILD)
	@mkdir -p $(ARCH_BUILD)

# Link kernel ELF
$(KERNEL_ELF): $(OBJECTS) kernel.ld | $(BUILD_DIR)
	@echo "  LINK    $@"
	$(LD) $(LDFLAGS) -o $@ $(OBJECTS)

# Extract raw binary
$(KERNEL_BIN): $(KERNEL_ELF)
	@echo "  OBJCOPY $@"
	$(OBJCOPY) -O binary $< $@

# Compile C files
$(KERNEL_BUILD)/%.o: $(KERNEL_DIR)/%.c | $(BUILD_DIR)
	@echo "  CC      $<"
	$(CC) $(CFLAGS) -c $< -o $@

# Assemble files
$(ARCH_BUILD)/%.o: $(ARCH_DIR)/%.s | $(BUILD_DIR)
	@echo "  NASM    $<"
	$(AS) $(ASFLAGS) $< -o $@

# Create bootable image
image: $(KERNEL_BIN)
	@echo "  IMAGE   reissue.img"
	dd if=/dev/zero of=reissue.img bs=1M count=64 2>/dev/null
	$(MKFS_FAT) -F 32 -n REISSUE reissue.img
	mmd -i reissue.img ::/EFI
	mmd -i reissue.img ::/EFI/BOOT
	mmd -i reissue.img ::/boot
	mcopy -i reissue.img $(BOOT_DIR)/BOOTX64.EFI ::/EFI/BOOT/
	mcopy -i reissue.img $(BOOT_DIR)/limine.cfg ::/
	mcopy -i reissue.img $(BOOT_DIR)/limine-bios.sys ::/boot/
	mcopy -i reissue.img $(KERNEL_BIN) ::/kernel.elf
	$(LIMINE) bios-install --force reissue.img
	@echo "  NOTE: Limine BIOS stages installed successfully"

# Run in QEMU

# Clean build artifacts
clean:
	@echo "  CLEAN"
	rm -rf $(BUILD_DIR) reissue.img

# Phony targets
.PHONY: all clean run image

# Dependencies
-include $(OBJECTS:.o=.d)
# Run in QEMU (BIOS mode - no OVMF firmware needed)
run: image
	@echo "  QEMU    reissue.img (BIOS mode)"
	qemu-system-x86_64 -m 512M -drive file=reissue.img,format=raw -serial stdio -vga std

# Run in QEMU with UEFI (requires OVMF firmware)
run-uefi: image
	@echo "  QEMU (UEFI)    reissue.img"
	@if [ -f "/usr/local/share/qemu/edk2-x86_64.fd" ]; then \
		qemu-system-x86_64 -bios /usr/local/share/qemu/edk2-x86_64.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	elif [ -f "/opt/homebrew/share/qemu/edk2-x86_64.fd" ]; then \
		qemu-system-x86_64 -bios /opt/homebrew/share/qemu/edk2-x86_64.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	elif [ -f "/usr/share/OVMF/OVMF.fd" ]; then \
		qemu-system-x86_64 -bios /usr/share/OVMF/OVMF.fd -m 512M -drive file=reissue.img,format=raw -serial stdio; \
	else \
		echo "OVMF firmware not found! Install qemu-efi or edk2-ovmf."; \
		exit 1; \
	fi
