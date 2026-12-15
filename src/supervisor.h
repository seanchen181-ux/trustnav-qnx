#ifndef TRUSTNAV_SUPERVISOR_H
#define TRUSTNAV_SUPERVISOR_H

#include <stdbool.h>
#include <stdint.h>

#define TRUSTNAV_MS_NS UINT64_C(1000000)
enum { TRUSTNAV_PERIOD_MS = 100, TRUSTNAV_STALE_MS = 500 };

enum trustnav_mode { TRUSTNAV_NORMAL, TRUSTNAV_DEGRADED, TRUSTNAV_HOLD };
enum trustnav_reason {
    TRUSTNAV_HEALTHY, TRUSTNAV_GNSS_LOST, TRUSTNAV_SENSOR_DISAGREEMENT,
    TRUSTNAV_SIGMA_DEGRADED, TRUSTNAV_SIGMA_HOLD,
    TRUSTNAV_WAITING_FOR_INPUT, TRUSTNAV_INPUT_STALE
};

struct trustnav_sample {
    double time_s;
    double sigma_m;
    uint32_t gnss_ok;
    uint32_t disagree;
};

struct trustnav_decision {
    enum trustnav_mode mode;
    enum trustnav_reason reason;
};

struct trustnav_supervisor {
    struct trustnav_decision decision;
    uint64_t last_input_ns;
    bool has_input;
};

bool trustnav_valid_sample(const struct trustnav_sample *sample);
struct trustnav_decision trustnav_evaluate(const struct trustnav_sample *sample);
struct trustnav_supervisor trustnav_start(void);
bool trustnav_update(struct trustnav_supervisor *service,
                     const struct trustnav_sample *sample, uint64_t now_ns);
void trustnav_check_timeout(struct trustnav_supervisor *service, uint64_t now_ns);
const char *trustnav_mode_name(enum trustnav_mode mode);
const char *trustnav_reason_name(enum trustnav_reason reason);

#endif
