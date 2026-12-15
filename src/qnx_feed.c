#include "csv.h"
#include "qnx_protocol.h"

#include <errno.h>
#include <inttypes.h>
#include <limits.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/neutrino.h>
#include <time.h>
#include <unistd.h>

static long number(const char *value, long minimum)
{
    char *end;
    errno = 0;
    const long parsed = strtol(value, &end, 10);
    return value == end || *end || errno || parsed < minimum || parsed > INT_MAX ? -1 : parsed;
}

static bool pause_ms(unsigned milliseconds)
{
    struct timespec delay = { .tv_sec = milliseconds / 1000,
                              .tv_nsec = (long)(milliseconds % 1000) * 1000000L };
    while (nanosleep(&delay, &delay) == -1) {
        if (errno != EINTR) {
            perror("nanosleep");
            return false;
        }
    }
    return true;
}

static bool exchange(int connection, const struct trustnav_request *request,
                     struct trustnav_reply *reply)
{
    const uint64_t timeout = UINT64_C(2000000000);
    if (TimerTimeout(CLOCK_MONOTONIC, _NTO_TIMEOUT_SEND | _NTO_TIMEOUT_REPLY,
                     NULL, &timeout, NULL) == -1 ||
        MsgSend(connection, request, sizeof *request, reply, sizeof *reply) == -1) {
        perror("QNX message exchange");
        return false;
    }
    return true;
}

static int feed(int connection, struct trustnav_csv *csv, bool demonstrate_pause)
{
    struct trustnav_request request = { .version = TRUSTNAV_PROTOCOL_VERSION, .kind = TRUSTNAV_SAMPLE };
    struct trustnav_reply reply;
    bool sent = false;
    int row;
    puts("time_s,mode,sigma_m,gnss_ok,disagree,reason");
    while ((row = trustnav_csv_next(csv, &request.sample)) > 0) {
        if ((sent && !pause_ms(TRUSTNAV_PERIOD_MS)) || !exchange(connection, &request, &reply))
            return EXIT_FAILURE;
        printf("%.2f,%s,%.2f,%" PRIu32 ",%" PRIu32 ",%s\n",
               request.sample.time_s, trustnav_mode_name((enum trustnav_mode)reply.mode),
               request.sample.sigma_m, request.sample.gnss_ok, request.sample.disagree,
               trustnav_reason_name((enum trustnav_reason)reply.reason));
        fflush(stdout);
        sent = true;
    }
    if (row < 0 || !sent) {
        fprintf(stderr, "Invalid or missing replay data at CSV row %u\n", csv->row);
        return EXIT_FAILURE;
    }
    if (!demonstrate_pause)
        return EXIT_SUCCESS;

    puts("Input paused for 1000 ms; the producer is still connected.");
    fflush(stdout);
    if (!pause_ms(1000))
        return EXIT_FAILURE;
    request.kind = TRUSTNAV_STATUS;
    if (!exchange(connection, &request, &reply))
        return EXIT_FAILURE;
    printf("After pause: %s,%s\n", trustnav_mode_name((enum trustnav_mode)reply.mode),
           trustnav_reason_name((enum trustnav_reason)reply.reason));
    return reply.mode == TRUSTNAV_HOLD && reply.reason == TRUSTNAV_INPUT_STALE
        ? EXIT_SUCCESS : EXIT_FAILURE;
}

int main(int argc, char **argv)
{
    if (argc < 4 || argc > 5 || (argc == 5 && strcmp(argv[4], "--pause") != 0)) {
        fprintf(stderr, "Usage: %s PID CHANNEL replay.csv [--pause]\n", argv[0]);
        return EXIT_FAILURE;
    }
    const long pid = number(argv[1], 1);
    const long channel = number(argv[2], 0);
    if (pid < 0 || channel < 0) {
        fputs("Expected a valid supervisor PID and channel ID\n", stderr);
        return EXIT_FAILURE;
    }
    FILE *input = fopen(argv[3], "r");
    if (!input) {
        perror(argv[3]);
        return EXIT_FAILURE;
    }
    struct trustnav_csv csv;
    if (!trustnav_csv_begin(&csv, input)) {
        fputs("Invalid CSV header\n", stderr);
        fclose(input);
        return EXIT_FAILURE;
    }
    const int connection = ConnectAttach(0, (pid_t)pid, (int)channel, _NTO_SIDE_CHANNEL, 0);
    if (connection == -1) {
        perror("ConnectAttach");
        fclose(input);
        return EXIT_FAILURE;
    }
    const int result = feed(connection, &csv, argc == 5);
    ConnectDetach(connection);
    fclose(input);
    return result;
}
