# TrustNav localization supervisor

The supervisor recommends an operating mode from position uncertainty, GNSS health, and sensor disagreement. The QNX demo feeds it synthetic CSV input over local native IPC. The [orchard replay](https://seanchen181-ux.github.io/trustnav/#demo) demonstrates the operator workflow separately. HOLD is an advisory request for operator review.

## Verification status

**Verified on QNX OS 8.0 in QEMU on 2026-12-15.** A QNX 8.0 x86-64 boot image built from this directory ran all three scenarios on its serial console and printed `TRUSTNAV_QEMU_PASS`. The full console output is in [`evidence/qnx800-qemu-run.log`](evidence/qnx800-qemu-run.log). Versions and SHA-256 hashes are in [`evidence/toolchain.txt`](evidence/toolchain.txt).

| Item | Tested value |
| --- | --- |
| Guest `uname -a` | `QNX localhost 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64` |
| QNX SDP | SDP 8.0 (`com.qnx.qnx800` 8.0.0.00141), microkernel package 2.8.0.00047, Windows host install |
| Toolchain | `qcc -Vgcc_ntox86_64` (qcc 8.0.0.00120, GCC 12.2.0), `mkifs` 1.3.0.00032 |
| Target | QNX 8.0 x86-64 multiboot image (`build/trustnav-qemu.ifs`), `procnto-smp-instr` |
| Emulator | QEMU 6.2.0 (`qemu-system-x86_64`, q35, 2 vCPU, 512 MB, TCG without KVM) on Ubuntu 22.04 under WSL 2 |

The image is a minimal mkifs image defined in [`demo/qemu.build`](demo/qemu.build). It is not the QNX QEMU Quick Start target image. It starts the serial driver, runs `run-qnx-demo.sh` at boot, and powers off. QEMU then exits.

Under TCG emulation, the input-silence case reported `HOLD,INPUT_STALE` at an input age of 512 ms in the recorded run (511 ms and 522 ms in earlier runs). The watchdog checks every 25 ms, so the observed age is 500 ms or more, not exactly 500 ms.

Not verified here: `build-qnx.sh` on a Linux host (the build was done with `build-qnx.cmd` on Windows), the QEMU Quick Start target image, real hardware or Raspberry Pi, and live robot input. An earlier session compiled the policy and replay CLI with Windows x64 MSVC and ran the watchdog unit tests; those checks were not repeated on 2026-12-15.

## Build for QNX OS 8.0 on x86-64 QEMU

1. Install QNX SDP 8.0 with a myQNX [non-commercial license](https://www.qnx.com/getqnx). The tested install is at `%USERPROFILE%\qnx800`.
2. Build the three binaries and the boot image on Windows from this directory:

   ```bat
   build-qnx.cmd "%USERPROFILE%\qnx800"
   ```

   The script loads `qnxsdp-env.bat`, prints the `qcc` toolchain version, builds `build/trustnav-replay`, `build/trustnav-supervisor` and `build/trustnav-feed` with `-Wall -Wextra -Werror`, and runs `mkifs demo/qemu.build build/trustnav-qemu.ifs`. On a Linux host with `qnxsdp-env.sh` sourced, `sh build-qnx.sh` runs the same commands. This variant was not tested.

3. Install QEMU in Ubuntu 22.04 (or WSL 2 Ubuntu):

   ```sh
   sudo apt install qemu-system-x86
   ```

4. Boot the image. From a WSL shell, change to this directory under `/mnt/c/...` and run:

   ```sh
   sh run-qemu.sh
   ```

   From Windows PowerShell in this directory, `wsl -d Ubuntu-22.04 -- sh run-qemu.sh` does the same. Both ways were tested.

   `run-qemu.sh` runs `qemu-system-x86_64 -machine q35 -cpu max -smp 2 -m 512 -nographic -no-reboot -kernel build/trustnav-qemu.ifs`. It uses KVM when `/dev/kvm` is writable and TCG otherwise. A 180-second timeout stops QEMU if the guest hangs. The recorded run finished in 3 s.

## Expected output

The guest prints `uname -a`, checks the replay against `demo/expected.csv`, then starts a fresh supervisor and producer for each scenario. Every scenario checks its own output and prints `PASS`. Timestamps in the event rows vary from run to run. Excerpt from the recorded run:

```text
QNX localhost 8.0.0 2026/10/30-09:10:05EDT x86pc x86_64
PASS: policy replay matches demo/expected.csv

=== normal ===
0.30,NORMAL,0.11,1,0,HEALTHY
56,NORMAL,HEALTHY,0,sample
PASS: normal

=== gps-outage ===
0.10,DEGRADED,0.18,0,0,GNSS_LOST
0.30,HOLD,0.75,0,0,SIGMA_HOLD
0.50,NORMAL,0.24,1,0,HEALTHY
171,DEGRADED,GNSS_LOST,0,sample
376,HOLD,SIGMA_HOLD,0,sample
PASS: gps-outage

=== input-stale ===
0.30,NORMAL,0.11,1,0,HEALTHY
Input paused for 1000 ms; the producer is still connected.
After pause: HOLD,INPUT_STALE
55,NORMAL,HEALTHY,0,sample
876,HOLD,INPUT_STALE,512,timer
PASS: input-stale
TRUSTNAV_QEMU_PASS
```

| Case | Input | Result on QNX 8.0 |
| --- | --- | --- |
| Normal | `demo/normal.csv` | All four replies are `NORMAL,HEALTHY`. |
| GNSS outage | `demo/gps-outage.csv` | At 0.10 s, `DEGRADED,GNSS_LOST` while samples continue. At 0.30 s, `HOLD,SIGMA_HOLD` at 0.75 m. At 0.50 s, restored GNSS and lower uncertainty give `NORMAL,HEALTHY`. |
| Input silence | `demo/normal.csv --pause` | The last sample is `NORMAL,HEALTHY`. The producer stays connected for a 1 s pause. The supervisor's timer pulse records one `HOLD,INPUT_STALE` event with `trigger=timer` at an input age of at least 500 ms. The producer then queries the mode and receives `HOLD,INPUT_STALE`. |

Column order: producer replies are `time_s,mode,sigma_m,gnss_ok,disagree,reason`. Supervisor events are `timestamp_ms,mode,reason,input_age_ms,trigger`.

## What happens on the target

- `src/qnx_feed.c` reads CSV and sends one sample every nominal 100 ms using `MsgSend()`. Its status query does not refresh the input deadline.
- `src/qnx_supervisor.c` hosts a local channel using `ChannelCreate()`. It validates each request and uses `MsgReceive()` and `MsgReply()` for sample and status messages. A `CLOCK_MONOTONIC` timer delivers a pulse every 25 ms. The 500 ms age calculation uses the time of the last valid arrival on the server, independently of the CSV time and GNSS status. Actual observation can be later than 500 ms due to tick phase and guest scheduling.
- `src/supervisor.c` contains the shared policy. The service starts at `HOLD,WAITING_FOR_INPUT`. A fresh valid sample re-evaluates the mode in this demo.
- The event CSV columns are elapsed service time in milliseconds, mode, reason, age of the last valid sample in milliseconds, and event trigger. Rows are written on mode or reason changes. CSV samples contain time, horizontal position uncertainty in meters, GNSS health, and a sensor disagreement flag.

The demo expects a trusted local producer sending a single localization stream. It consumes precomputed input and reports decisions for review.

## Reproduce the shared policy on Windows

In an x64 Native Tools Command Prompt for Visual Studio, run:

```bat
cl /nologo /std:c11 /W4 /WX /MT /Fe:trustnav-replay-win.exe src\replay.c src\csv.c src\supervisor.c
cl /nologo /std:c11 /W4 /WX /MT /Fe:test-supervisor-win.exe tests\test_supervisor.c src\supervisor.c
test-supervisor-win.exe
trustnav-replay-win.exe demo\gps-outage.csv
```

## Record the QNX demonstration

To refresh the evidence, rebuild and run `sh run-qemu.sh | tee evidence/qnx800-qemu-run.log`. In a video, show the `uname -a` line, the last `NORMAL` reply, and the supervisor's `INPUT_STALE` row with trigger `timer`. The GPS outage case shows `GNSS_LOST` before the uncertainty-driven HOLD. If editing in the existing product film, label the clips **QNX supervisor demo** and **TrustNav operator replay**.

## Demo video

The submission video starts with a real QNX 8.0 run in QEMU. The terminal session was captured with util-linux `script` (`tools/record-demo.sh`) and played back with its original timing, unedited; the raw capture is in [`evidence/qnx800-qemu-video-capture.log`](evidence/qnx800-qemu-video-capture.log) with its timing file. In that run the timer raised `HOLD,INPUT_STALE` at an input age of 516 ms.

| Time | What you see |
| --- | --- |
| 0:16 | QNX boots in QEMU and prints `uname -a` |
| 0:17 | GPS outage: `DEGRADED,GNSS_LOST`, then `HOLD,SIGMA_HOLD` at 0.75 m |
| 0:19 | Input stops: `HOLD,INPUT_STALE,516,timer`, then `TRUSTNAV_QEMU_PASS` |
| 0:20–0:47 | The same run explained step by step, how it runs on QNX, repository link |
| 0:52 | TrustNav operator replay on orchard data (separate system, not running on QNX) |

## License

MIT. See [`LICENSE`](LICENSE). QNX SDP, its runtime and the boot image built from it are not included; build them with your own QNX license.
