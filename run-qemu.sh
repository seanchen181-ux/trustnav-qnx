#!/bin/sh
# Boot build/trustnav-qemu.ifs on QEMU and print the QNX serial console.
# Tested on Ubuntu 22.04 (WSL 2) with qemu-system-x86_64 6.2.0.
set -eu
cd "$(dirname "$0")"
image=build/trustnav-qemu.ifs
[ -f "$image" ] || { echo "Missing $image; run build-qnx.sh or build-qnx.cmd first." >&2; exit 2; }
accel=tcg
[ -w /dev/kvm ] && accel=kvm
exec timeout "${TRUSTNAV_QEMU_TIMEOUT:-180}" qemu-system-x86_64 \
    -machine q35,accel="$accel" -cpu max -smp 2 -m 512 \
    -nographic -no-reboot -kernel "$image"
