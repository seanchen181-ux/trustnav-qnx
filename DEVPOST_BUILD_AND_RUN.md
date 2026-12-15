# Build and run instructions

## Verified status

Verified on 2026-12-15. A QNX OS 8.0 x86-64 boot image ran all three two-process scenarios in QEMU and printed `TRUSTNAV_QEMU_PASS`. The guest reported `QNX localhost 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64`. The full serial console log is [`evidence/qnx800-qemu-run.log`](evidence/qnx800-qemu-run.log). Versions and SHA-256 hashes are in [`evidence/toolchain.txt`](evidence/toolchain.txt).

## Build and run

**Target** QNX OS 8.0, x86-64, booted in QEMU 6.2.0 (`qemu-system-x86_64 -machine q35 -cpu max -smp 2 -m 512`, TCG) on Ubuntu 22.04 under WSL 2. The boot image is a minimal mkifs image (`demo/qemu.build`), not the QEMU Quick Start target image.

**Toolchain** QNX SDP 8.0 (`com.qnx.qnx800` 8.0.0.00141) on Windows 11: `qcc -Vgcc_ntox86_64` (qcc 8.0.0.00120, GCC 12.2.0) and `mkifs` 1.3.0.00032.

**Build** On Windows, from the project directory:

```bat
build-qnx.cmd "%USERPROFILE%\qnx800"
```

This compiles `build/trustnav-replay`, `build/trustnav-supervisor` and `build/trustnav-feed`, then runs `mkifs demo/qemu.build build/trustnav-qemu.ifs`. `build-qnx.sh` has the same commands for a Linux host. It was not tested.

**Run** Install QEMU in Ubuntu (`sudo apt install qemu-system-x86`). From the project directory, run `sh run-qemu.sh` in WSL, or `wsl -d Ubuntu-22.04 -- sh run-qemu.sh` in PowerShell. The guest runs `run-qnx-demo.sh` at boot on the serial console, then powers off, and QEMU exits. The recorded run took 3 s.

**Expected output** The guest prints `uname -a` and `PASS: policy replay matches demo/expected.csv`. Then:

- `normal`: four `NORMAL,...,HEALTHY` replies, then `PASS: normal`.
- `gps-outage`: `0.10,DEGRADED,0.18,0,0,GNSS_LOST`, `0.30,HOLD,0.75,0,0,SIGMA_HOLD` and `0.50,NORMAL,0.24,1,0,HEALTHY`, then `PASS: gps-outage`.
- `input-stale`: last reply `0.30,NORMAL,0.11,1,0,HEALTHY`, `After pause: HOLD,INPUT_STALE`, and one supervisor event `HOLD,INPUT_STALE,<age>,timer` with age of at least 500 ms (512 ms in the recorded run), then `PASS: input-stale`.
- Final line: `TRUSTNAV_QEMU_PASS`.

Event timestamps vary from run to run.

## Main technology requirement

The supervisor and the producer are two QNX processes. `src/qnx_feed.c` connects with `ConnectAttach()` and sends each synthetic localization sample with `MsgSend()`. `src/qnx_supervisor.c` creates a channel with `ChannelCreate()`, receives samples with `MsgReceive()`, evaluates them with the shared policy in `src/supervisor.c`, and replies with `MsgReply()`. A `CLOCK_MONOTONIC` timer created with `timer_create()` sends a pulse to the same channel every 25 ms. The supervisor can therefore detect silent input by itself. In the QEMU run, the producer stayed connected but stopped sending after a `NORMAL` sample. The timer pulse produced `HOLD,INPUT_STALE` at an input age of 512 ms. The event CSV records the reason and trigger of each mode change.

## Evidence before submission

Still needed: a public repository with a team-approved open-source license, and a link to the public QNX demo video timestamp.
