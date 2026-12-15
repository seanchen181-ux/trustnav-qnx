#!/bin/bash
# Shown on screen while recording the QNX demo (runs inside WSL Ubuntu 22.04).
cd "$(dirname "$0")/.." || exit 1
PS1='$ '
printf '\033]0;TrustNav QNX demo\007'
clear
sleep 3
echo '$ # TrustNav localization supervisor on QNX OS 8.0 (QEMU, x86-64)'
sleep 1
echo '$ grep -A5 "Installed QNX" evidence/toolchain.txt'
grep -A5 "Installed QNX" evidence/toolchain.txt
sleep 3
echo
echo '$ sha256sum build/trustnav-qemu.ifs    # boot image built with qcc + mkifs'
sha256sum build/trustnav-qemu.ifs
sleep 3
echo
echo '$ sh run-qemu.sh    # boot QNX 8.0 in QEMU; the demo runs at boot'
sleep 2
sh run-qemu.sh </dev/null 2>&1
rc=$?
echo
echo "\$ # QEMU exited with code $rc"
sleep 6
