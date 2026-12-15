#include "../src/supervisor.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define REQUIRE(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "Line %d: %s\n", __LINE__, #condition); \
        return EXIT_FAILURE; \
    } \
} while (0)

int main(void)
{
    struct trustnav_supervisor service = trustnav_start();
    struct trustnav_sample sample = { 0, 0.10, 1, 0 };
    REQUIRE(service.decision.reason == TRUSTNAV_WAITING_FOR_INPUT);
    trustnav_check_timeout(&service, 1000 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.reason == TRUSTNAV_WAITING_FOR_INPUT);

    REQUIRE(trustnav_update(&service, &sample, 1000 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.mode == TRUSTNAV_NORMAL);
    trustnav_check_timeout(&service, 1499 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.mode == TRUSTNAV_NORMAL);
    sample.sigma_m = NAN;
    REQUIRE(!trustnav_update(&service, &sample, 1499 * TRUSTNAV_MS_NS));
    trustnav_check_timeout(&service, 1500 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.mode == TRUSTNAV_HOLD);
    REQUIRE(service.decision.reason == TRUSTNAV_INPUT_STALE);
    trustnav_check_timeout(&service, 1600 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.reason == TRUSTNAV_INPUT_STALE);

    sample = (struct trustnav_sample){ 0.10, 0.18, 0, 0 };
    REQUIRE(trustnav_update(&service, &sample, 1700 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.mode == TRUSTNAV_DEGRADED);
    REQUIRE(service.decision.reason == TRUSTNAV_GNSS_LOST);
    REQUIRE(trustnav_update(&service, &sample, 2100 * TRUSTNAV_MS_NS));
    trustnav_check_timeout(&service, 2200 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.reason == TRUSTNAV_GNSS_LOST);

    sample.sigma_m = 0.75;
    REQUIRE(trustnav_update(&service, &sample, 2300 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.mode == TRUSTNAV_HOLD);
    REQUIRE(service.decision.reason == TRUSTNAV_SIGMA_HOLD);
    trustnav_check_timeout(&service, 2800 * TRUSTNAV_MS_NS);
    REQUIRE(service.decision.reason == TRUSTNAV_INPUT_STALE);

    sample = (struct trustnav_sample){ 0.30, 0.24, 1, 1 };
    REQUIRE(trustnav_update(&service, &sample, 2900 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.reason == TRUSTNAV_SENSOR_DISAGREEMENT);
    sample.disagree = 0;
    sample.sigma_m = 0.25;
    REQUIRE(trustnav_update(&service, &sample, 3000 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.reason == TRUSTNAV_SIGMA_DEGRADED);
    sample.sigma_m = 0.24;
    REQUIRE(trustnav_update(&service, &sample, 3100 * TRUSTNAV_MS_NS));
    REQUIRE(service.decision.mode == TRUSTNAV_NORMAL);
    REQUIRE(service.decision.reason == TRUSTNAV_HEALTHY);

    puts("PASS: policy, invalid input, watchdog boundary, and recovery");
    return EXIT_SUCCESS;
}
