#!/bin/sh
set -eu
cd "$(dirname "$0")"

umask 077
if [ "${TRUSTNAV_SHMEM_LOGS:-0}" = 1 ]; then
    log_prefix="/dev/shmem/trustnav-demo-$$-"
else
    log_dir="${TMPDIR:-/tmp}/trustnav-demo-$$"
    mkdir "$log_dir"
    log_prefix="$log_dir/"
fi
server=
trap 'if [ -n "$server" ]; then kill "$server" 2>/dev/null || :; wait "$server" 2>/dev/null || :; fi' 0
trap 'exit 1' HUP INT TERM

uname -a
./build/trustnav-replay demo/gps-outage.csv > "${log_prefix}replay.csv"
diff demo/expected.csv "${log_prefix}replay.csv"
printf '%s\n' 'PASS: policy replay matches demo/expected.csv'

for scenario in normal gps-outage input-stale; do
    printf '\n=== %s ===\n' "$scenario"
    events="$log_prefix$scenario.events.csv"
    server_log="$log_prefix$scenario.server.log"
    feed_log="$log_prefix$scenario.feed.log"
    ./build/trustnav-supervisor > "$events" 2> "$server_log" &
    server=$!
    attempts=0
    until grep -q "^READY $server " "$server_log"; do
        if ! kill -0 "$server" 2>/dev/null || [ "$attempts" -ge 5 ]; then
            cat "$server_log" >&2
            printf 'Supervisor did not start. Log prefix: %s\n' "$log_prefix" >&2
            exit 1
        fi
        attempts=$((attempts + 1))
        sleep 1
    done
    channel=$(awk -v pid="$server" '$1 == "READY" && $2 == pid {print $3; exit}' "$server_log")

    case "$scenario" in
        normal) set -- demo/normal.csv ;;
        gps-outage) set -- demo/gps-outage.csv ;;
        input-stale) set -- demo/normal.csv --pause ;;
    esac
    if ! ./build/trustnav-feed "$server" "$channel" "$@" > "$feed_log" 2>&1; then
        cat "$feed_log" "$events" "$server_log"
        exit 1
    fi
    kill "$server" 2>/dev/null || :
    wait "$server" 2>/dev/null || :
    server=
    cat "$feed_log" "$events"

    case "$scenario" in
        normal)
            awk -F, 'NR > 1 {if (NF != 6 || $2 != "NORMAL" || $6 != "HEALTHY") exit 1; n++}
                       END {if (n != 4) exit 1}' "$feed_log"
            ;;
        gps-outage)
            grep -Fqx '0.10,DEGRADED,0.18,0,0,GNSS_LOST' "$feed_log"
            grep -Fqx '0.30,HOLD,0.75,0,0,SIGMA_HOLD' "$feed_log"
            grep -Fqx '0.50,NORMAL,0.24,1,0,HEALTHY' "$feed_log"
            ;;
        input-stale)
            awk -F, '$2 == "NORMAL" && $3 == "HEALTHY" {normal = 1}
                       normal && $2 == "HOLD" && $3 == "INPUT_STALE" &&
                       $4 >= 500 && $5 == "timer" {stale++}
                       END {if (stale != 1) exit 1}' "$events"
            grep -Fqx '0.30,NORMAL,0.11,1,0,HEALTHY' "$feed_log"
            grep -Fqx 'After pause: HOLD,INPUT_STALE' "$feed_log"
            ;;
    esac
    printf 'PASS: %s\n' "$scenario"
done
printf 'Log prefix: %s\n' "$log_prefix"
