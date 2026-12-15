#!/bin/sh
set -eu
cd "$(dirname "$0")"

mkdir -p build
qcc -Vgcc_ntox86_64 -std=c11 -Wall -Wextra -Werror -o build/trustnav-replay \
    src/replay.c src/csv.c src/supervisor.c -lm
qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Werror -o build/trustnav-supervisor \
    src/qnx_supervisor.c src/supervisor.c -lm
qcc -Vgcc_ntox86_64 -std=c11 -D_QNX_SOURCE -Wall -Wextra -Werror -o build/trustnav-feed \
    src/qnx_feed.c src/csv.c src/supervisor.c -lm
mkifs demo/qemu.build build/trustnav-qemu.ifs
