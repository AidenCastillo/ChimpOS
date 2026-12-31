#!/bin/bash
set -e

if [ $# -eq 0 ]; then
    echo "Usage: $0 <source_file.c>"
    echo "Example: $0 src/bin/terminalProg.c"
    exit 1
fi

SOURCE=$1
SCRIPT_DIR=$(cd "$(dirname "$0")" && pwd)
BASENAME=$(basename "$SOURCE" .c)
OUTPUT="${BASENAME}.bin"
BUILD_TMP=$(mktemp -d)

cleanup() {
    rm -f "$BUILD_TMP/program.o" "$BUILD_TMP/entry.o" "$BUILD_TMP/program.elf"
    rmdir "$BUILD_TMP"
}
trap cleanup EXIT

echo "Compiling $SOURCE for ChimpOS..."

i386-elf-gcc -c -ffreestanding -O2 -fno-pic -fno-pie \
    -fno-stack-protector -fno-builtin -I"$SCRIPT_DIR/include" \
    "$SOURCE" -o "$BUILD_TMP/program.o"
i386-elf-as -msyntax=intel -mnaked-reg -mmnemonic=intel \
    "$SCRIPT_DIR/src/bin/user_entry.s" -o "$BUILD_TMP/entry.o"
i386-elf-gcc -nostdlib -T "$SCRIPT_DIR/user_program.ld" \
    -o "$BUILD_TMP/program.elf" "$BUILD_TMP/entry.o" "$BUILD_TMP/program.o"
i386-elf-objcopy -O binary -j .usertext -j .userdata \
    "$BUILD_TMP/program.elf" "$OUTPUT"

echo "Successfully created $OUTPUT"
echo "Binary size: $(stat -c%s "$OUTPUT") bytes"
echo ""
echo "To embed it in ChimpOS, add the source under src/bin/ and register its"
echo "binary start/end symbols in include/programs.h. Then run: exec $BASENAME"
