#!/bin/bash
SCRIPT_DIR="$(dirname "$(readlink -f "$0")")"
export PLATFORMIO_CORE_DIR="$SCRIPT_DIR/.platformio"

if [ -f "$SCRIPT_DIR/penv_linux/bin/pio" ]; then
    "$SCRIPT_DIR/penv_linux/bin/pio" "$@"
elif [ -f "$SCRIPT_DIR/penv/bin/pio" ]; then
    "$SCRIPT_DIR/penv/bin/pio" "$@"
elif which pio >/dev/null 2>&1; then
    pio "$@"
else
    echo "ERROR: PlatformIO not found in $SCRIPT_DIR." >&2
    exit 1
fi
