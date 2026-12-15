#!/bin/sh
export TRUSTNAV_SHMEM_LOGS=1
if sh /proc/boot/trustnav/run-qnx-demo.sh; then
    echo TRUSTNAV_QEMU_PASS
else
    echo TRUSTNAV_QEMU_FAIL
fi
# run-qemu.sh starts QEMU with -no-reboot, so this reboot ends the emulator.
shutdown -f
