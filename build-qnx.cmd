@echo off
setlocal
if "%~1"=="" (
    echo Usage: build-qnx.cmd "path to the QNX SDP installation"
    exit /b 2
)
if not exist "%~1\qnxsdp-env.bat" (
    echo QNX SDP environment script missing in "%~1"
    exit /b 2
)
call "%~1\qnxsdp-env.bat"
@echo off
if errorlevel 1 exit /b 1
pushd "%~dp0"
if errorlevel 1 exit /b 1
if not exist build mkdir build
if errorlevel 1 goto failed
qcc -Vgcc_ntox86_64 --version
if errorlevel 1 goto failed
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -o build/trustnav-replay src/replay.c src/csv.c src/supervisor.c -lm
if errorlevel 1 goto failed
qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Werror -o build/trustnav-supervisor src/qnx_supervisor.c src/supervisor.c -lm
if errorlevel 1 goto failed
qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Werror -o build/trustnav-feed src/qnx_feed.c src/csv.c src/supervisor.c -lm
if errorlevel 1 goto failed
mkifs demo/qemu.build build/trustnav-qemu.ifs
if errorlevel 1 goto failed
popd
exit /b 0

:failed
popd
exit /b 1
