# Toolchain
CC = i386-elf-gcc
AS = i386-elf-as
LD = i386-elf-gcc
OBJCOPY = i386-elf-objcopy

GDB ?= 0 # Set to 1 to enable GDB support in QEMU

DEBUG ?= 0 # Set to 1 to enable debug logs
QEMU_TEST ?= 0 # Set to 1 to mirror terminal output to COM1 for automated tests
QEMU ?= qemu-system-i386
UV ?= uv

# if debug is enabled, make a c variable for it
ifeq ($(DEBUG),1)
	CVARS += DEBUG
else 
	CVARS := $(filter-out DEBUG,$(CVARS))
endif

# Flags
# Component configuration
FS_TYPE ?= RAMDISK      # Options: RAMDISK, HARDDRIVE
SCHEDULER ?= ROUND_ROBIN # Options: ROUND_ROBIN, PRIORITY
# Add more configurable components

# These become compiler definitions
COMPONENT_FLAGS = -DFS_$(FS_TYPE) -DSCHEDULER_$(SCHEDULER)

# Add to CFLAGS
CFLAGS = -c -g -std=gnu99 -ffreestanding -O2 -Wall -Wextra -Iinclude $(COMPONENT_FLAGS) $(foreach var,$(CVARS),-D$(var))
ifeq ($(QEMU_TEST),1)
CFLAGS += -DQEMU_TEST
endif
LDFLAGS = -ffreestanding -O2 -nostdlib

# asm flags, intel syntax
ASFLAGS = -msyntax=intel -mnaked-reg -mmnemonic=intel

# Directories
SRC_DIR := src
BUILD_DIR := build
ifeq ($(QEMU_TEST),1)
BUILD_DIR := build-qemu-test
endif
ISO_DIR := $(BUILD_DIR)/iso
GRUB_DIR := $(ISO_DIR)/boot/grub

# Find all C files recursively
C_SOURCES := $(wildcard $(SRC_DIR)/*.c) $(wildcard $(SRC_DIR)/*/*.c) $(wildcard $(SRC_DIR)/*/*/*.c)
# Exclude user programs in src/bin/ from kernel compilation
C_SOURCES := $(filter-out $(SRC_DIR)/bin/%,$(C_SOURCES))
C_OBJECTS := $(patsubst $(SRC_DIR)/%.c,$(BUILD_DIR)/%.o,$(C_SOURCES))

# Find all assembly files recursively
ASM_SOURCES := $(wildcard $(SRC_DIR)/*.s) $(wildcard $(SRC_DIR)/*/*.s) $(wildcard $(SRC_DIR)/*/*/*.s)
ASM_SOURCES := $(filter-out $(SRC_DIR)/bin/user_entry.s,$(ASM_SOURCES))
ASM_OBJECTS := $(patsubst $(SRC_DIR)/%.s,$(BUILD_DIR)/%.o,$(ASM_SOURCES))

# Kernel output
KERNEL = kernel.bin
ISO = os.iso
ifeq ($(QEMU_TEST),1)
KERNEL = kernel-qemu-test.bin
ISO = os-qemu-test.iso
endif

# Default target
all: iso 

# Find all user programs in src/bin/
BIN_SOURCES := $(wildcard src/bin/*.c)
BIN_BINS := $(patsubst src/bin/%.c,$(BUILD_DIR)/%.bin,$(BIN_SOURCES))
BIN_OBJS := $(patsubst src/bin/%.c,$(BUILD_DIR)/%.bin.o,$(BIN_SOURCES))
USER_ELFS := $(patsubst src/bin/%.c,$(BUILD_DIR)/user/%.elf,$(BIN_SOURCES))
ELF_OBJS := $(patsubst $(BUILD_DIR)/user/%.elf,$(BUILD_DIR)/user/%.elf.o,$(USER_ELFS))
USER_ENTRY_OBJECT := $(BUILD_DIR)/user/user_entry.o

$(USER_ENTRY_OBJECT): $(SRC_DIR)/bin/user_entry.s | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

# User programs use fixed virtual addresses so their ELF segments fit the existing user pages.
$(BUILD_DIR)/user/%.elf: src/bin/%.c $(USER_ENTRY_OBJECT) user_program.ld | $(BUILD_DIR)
	@mkdir -p $(BUILD_DIR)/user
	$(CC) -c -ffreestanding -O2 -fno-pic -fno-pie -fno-stack-protector \
		-fno-builtin -Iinclude $< -o $(BUILD_DIR)/user/$*.o
	$(LD) -nostdlib -T user_program.ld -o $(BUILD_DIR)/user/$*.elf \
		$(USER_ENTRY_OBJECT) $(BUILD_DIR)/user/$*.o
$(BUILD_DIR)/%.bin: $(BUILD_DIR)/user/%.elf
	$(OBJCOPY) -O binary -j .usertext -j .userdata $< $@

$(BUILD_DIR)/user/%.elf.o: $(BUILD_DIR)/user/%.elf Makefile | $(BUILD_DIR)
	$(OBJCOPY) -I binary -O elf32-i386 -B i386 \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_user_$*_elf_start=$*_elf_start \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_user_$*_elf_end=$*_elf_end \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_user_$*_elf_size=$*_elf_size \
		$< $@

# Generic rule to convert .bin to .bin.o with proper symbol renaming
$(BUILD_DIR)/%.bin.o: $(BUILD_DIR)/%.bin Makefile | $(BUILD_DIR)
	$(OBJCOPY) -I binary -O elf32-i386 -B i386 \
		--rename-section .data=.rodata,alloc,load,readonly,data,contents \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_$*_bin_start=$*_bin_start \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_$*_bin_end=$*_bin_end \
		--redefine-sym _binary_$(subst -,_,$(subst /,_,$(BUILD_DIR)))_$*_bin_size=$*_bin_size \
		$< $@
# Assemble bootloader (assume boot.s is at project root)
$(BUILD_DIR)/boot.o: boot.s | $(BUILD_DIR)
	$(AS) boot.s -o $@

# Compile all C files into build directory, preserving structure
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.c | $(BUILD_DIR)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $< -o $@

$(BUILD_DIR)/VFS/filesystem.o: include/programs.h

# Compile assembly files
$(BUILD_DIR)/%.o: $(SRC_DIR)/%.s
	$(AS) $(ASFLAGS) $< -o $@

# Link everything
$(KERNEL): linker.ld $(BUILD_DIR)/boot.o $(C_OBJECTS) $(ASM_OBJECTS) $(ELF_OBJS)
	$(LD) -T linker.ld -o $(KERNEL) $(LDFLAGS) $(BUILD_DIR)/boot.o $(C_OBJECTS) $(ASM_OBJECTS) $(ELF_OBJS) -lgcc

# Create ISO with GRUB
iso: $(KERNEL)
	mkdir -p $(GRUB_DIR)
	cp $(KERNEL) $(ISO_DIR)/boot/kernel.bin
	cp grub.cfg $(GRUB_DIR)/grub.cfg
	echo "set timeout=0" > $(GRUB_DIR)/grub.cfg
	echo "set default=0" >> $(GRUB_DIR)/grub.cfg
	echo "menuentry 'My OS' {" >> $(GRUB_DIR)/grub.cfg
	echo "multiboot /boot/kernel.bin fs=ramdisk" >> $(GRUB_DIR)/grub.cfg
	echo "}" >> $(GRUB_DIR)/grub.cfg
	grub-mkrescue -o $(ISO) $(ISO_DIR)

# Build with specific components
ramdisk-os: export FS_TYPE=RAMDISK
ramdisk-os: all

harddrive-os: export FS_TYPE=HARDDRIVE
harddrive-os: all

# Run in QEMU
$(info GDB value: [$(GDB)])
ifeq ($(GDB),1) # If GDB is set, wait for debugger
	QEMU_FLAGS := -s -S
else
	QEMU_FLAGS :=
endif

# DEBUG
$(info DEBUG value: [$(DEBUG)])

run: iso
	qemu-system-i386 $(QEMU_FLAGS) -cdrom $(ISO)
run-ramdisk: ramdisk-os
	qemu-system-i386 $(QEMU_FLAGS) -cdrom $(ISO)
run-harddrive: harddrive-os
	qemu-system-i386 $(QEMU_FLAGS) -cdrom $(ISO)

# Boot the test build and run the pytest QEMU suite.
qemu-test:
	$(MAKE) iso QEMU_TEST=1 QEMU="$(QEMU)"
	$(UV) run --group test pytest -v --qemu "$(QEMU)" --iso "os-qemu-test.iso"

# Clean everything
clean:
	rm -rf build build-qemu-test kernel.bin os.iso kernel-qemu-test.bin os-qemu-test.iso isodir

# Create build directory if missing
$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

# OBJS variable definition removed as we're using specific variables for C and ASM objects
