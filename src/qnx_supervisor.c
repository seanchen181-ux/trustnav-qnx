#include "qnx_protocol.h"

#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/neutrino.h>
#include <time.h>
#include <unistd.h>

#define WATCHDOG_PULSE _PULSE_CODE_MINAVAIL
#define WATCHDOG_POLL_NS 25000000L

static int monotonic_ns(uint64_t *now_ns)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) == -1)
        return -1;
    *now_ns = (uint64_t)now.tv_sec * UINT64_C(1000000000) + (uint64_t)now.tv_nsec;
    return 0;
}

static void log_event(const struct trustnav_supervisor *service, uint64_t start_ns,
                      uint64_t now_ns, const char *trigger)
{
    printf("%" PRIu64 ",%s,%s,", (now_ns - start_ns) / TRUSTNAV_MS_NS,
           trustnav_mode_name(service->decision.mode), trustnav_reason_name(service->decision.reason));
    if (service->has_input)
        printf("%" PRIu64, (now_ns - service->last_input_ns) / TRUSTNAV_MS_NS);
    printf(",%s\n", trigger);
    fflush(stdout);
}

static bool decision_changed(struct trustnav_decision before, struct trustnav_decision after)
{
    return before.mode != after.mode || before.reason != after.reason;
}

static int serve(int channel, uint64_t start_ns)
{
    struct trustnav_supervisor service = trustnav_start();
    puts("timestamp_ms,mode,reason,input_age_ms,trigger");
    log_event(&service, start_ns, start_ns, "startup");
    fprintf(stderr, "READY %ld %d\n", (long)getpid(), channel);
    fflush(stderr);
    for (;;) {
        union {
            struct _pulse pulse;
            struct trustnav_request message;
        } incoming;
        struct _msg_info info;
        const rcvid_t received = MsgReceive(channel, &incoming, sizeof incoming, &info);
        if (received == -1) {
            if (errno == EINTR)
                continue;
            perror("MsgReceive");
            return EXIT_FAILURE;
        }
        if (received == 0 && incoming.pulse.code != WATCHDOG_PULSE)
            continue;

        uint64_t now_ns;
        if (monotonic_ns(&now_ns) == -1) {
            perror("clock_gettime");
            return EXIT_FAILURE;
        }
        struct trustnav_decision before = service.decision;
        trustnav_check_timeout(&service, now_ns);
        if (decision_changed(before, service.decision))
            log_event(&service, start_ns, now_ns, received == 0 ? "timer" : "message");
        if (received == 0)
            continue;

        if (info.msglen != (ssize_t)sizeof incoming.message ||
            info.srcmsglen != (ssize_t)sizeof incoming.message ||
            info.dstmsglen < (ssize_t)sizeof(struct trustnav_reply)) {
            MsgError(received, EMSGSIZE);
            continue;
        }
        const struct trustnav_request *request = &incoming.message;
        if (request->version != TRUSTNAV_PROTOCOL_VERSION ||
            (request->kind != TRUSTNAV_SAMPLE && request->kind != TRUSTNAV_STATUS)) {
            MsgError(received, EINVAL);
            continue;
        }
        before = service.decision;
        if (request->kind == TRUSTNAV_SAMPLE) {
            if (!trustnav_update(&service, &request->sample, now_ns)) {
                MsgError(received, EINVAL);
                continue;
            }
            if (decision_changed(before, service.decision))
                log_event(&service, start_ns, now_ns, "sample");
        }
        const struct trustnav_reply reply = { service.decision.mode, service.decision.reason };
        if (MsgReply(received, 0, &reply, sizeof reply) == -1 && errno != ESRCH)
            perror("MsgReply");
    }
}

int main(void)
{
    const int channel = ChannelCreate(0);
    if (channel == -1) {
        perror("ChannelCreate");
        return EXIT_FAILURE;
    }
    const int timer_connection = ConnectAttach(0, 0, channel, _NTO_SIDE_CHANNEL, 0);
    if (timer_connection == -1) {
        perror("ConnectAttach (timer)");
        ChannelDestroy(channel);
        return EXIT_FAILURE;
    }
    struct sigevent event;
    SIGEV_PULSE_INT_INIT(&event, timer_connection, SIGEV_PULSE_PRIO_INHERIT, WATCHDOG_PULSE, 0);
    timer_t watchdog;
    if (timer_create(CLOCK_MONOTONIC, &event, &watchdog) == -1) {
        perror("timer_create");
        ConnectDetach(timer_connection);
        ChannelDestroy(channel);
        return EXIT_FAILURE;
    }
    const struct itimerspec tick = {
        .it_interval = { .tv_nsec = WATCHDOG_POLL_NS },
        .it_value = { .tv_nsec = WATCHDOG_POLL_NS }
    };
    int result = EXIT_FAILURE;
    uint64_t start_ns;
    if (timer_settime(watchdog, 0, &tick, NULL) == -1)
        perror("timer_settime");
    else if (monotonic_ns(&start_ns) == -1)
        perror("clock_gettime");
    else
        result = serve(channel, start_ns);
    timer_delete(watchdog);
    ConnectDetach(timer_connection);
    ChannelDestroy(channel);
    return result;
}
