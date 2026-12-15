#include "supervisor.h"

#include <math.h>

bool trustnav_valid_sample(const struct trustnav_sample *sample)
{
    return isfinite(sample->time_s) && sample->time_s >= 0 &&
           isfinite(sample->sigma_m) && sample->sigma_m >= 0 &&
           sample->gnss_ok <= 1 && sample->disagree <= 1;
}

struct trustnav_decision trustnav_evaluate(const struct trustnav_sample *sample)
{
    if (sample->sigma_m >= 0.75)
        return (struct trustnav_decision){ TRUSTNAV_HOLD, TRUSTNAV_SIGMA_HOLD };
    if (!sample->gnss_ok)
        return (struct trustnav_decision){ TRUSTNAV_DEGRADED, TRUSTNAV_GNSS_LOST };
    if (sample->disagree)
        return (struct trustnav_decision){ TRUSTNAV_DEGRADED, TRUSTNAV_SENSOR_DISAGREEMENT };
    if (sample->sigma_m >= 0.25)
        return (struct trustnav_decision){ TRUSTNAV_DEGRADED, TRUSTNAV_SIGMA_DEGRADED };
    return (struct trustnav_decision){ TRUSTNAV_NORMAL, TRUSTNAV_HEALTHY };
}

struct trustnav_supervisor trustnav_start(void)
{
    return (struct trustnav_supervisor){
        .decision = { TRUSTNAV_HOLD, TRUSTNAV_WAITING_FOR_INPUT }
    };
}

bool trustnav_update(struct trustnav_supervisor *service,
                     const struct trustnav_sample *sample, uint64_t now_ns)
{
    if (!trustnav_valid_sample(sample))
        return false;
    service->last_input_ns = now_ns;
    service->has_input = true;
    service->decision = trustnav_evaluate(sample);
    return true;
}

void trustnav_check_timeout(struct trustnav_supervisor *service, uint64_t now_ns)
{
    if (service->has_input && now_ns - service->last_input_ns >= TRUSTNAV_STALE_MS * TRUSTNAV_MS_NS)
        service->decision = (struct trustnav_decision){ TRUSTNAV_HOLD, TRUSTNAV_INPUT_STALE };
}

const char *trustnav_mode_name(enum trustnav_mode mode)
{
    switch (mode) {
    case TRUSTNAV_NORMAL: return "NORMAL";
    case TRUSTNAV_DEGRADED: return "DEGRADED";
    case TRUSTNAV_HOLD: return "HOLD";
    }
    return "UNKNOWN";
}

const char *trustnav_reason_name(enum trustnav_reason reason)
{
    switch (reason) {
    case TRUSTNAV_HEALTHY: return "HEALTHY";
    case TRUSTNAV_GNSS_LOST: return "GNSS_LOST";
    case TRUSTNAV_SENSOR_DISAGREEMENT: return "SENSOR_DISAGREEMENT";
    case TRUSTNAV_SIGMA_DEGRADED: return "SIGMA_DEGRADED";
    case TRUSTNAV_SIGMA_HOLD: return "SIGMA_HOLD";
    case TRUSTNAV_WAITING_FOR_INPUT: return "WAITING_FOR_INPUT";
    case TRUSTNAV_INPUT_STALE: return "INPUT_STALE";
    }
    return "UNKNOWN";
}
