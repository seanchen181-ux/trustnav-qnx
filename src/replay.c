#include "csv.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s replay.csv\n", argv[0]);
        return EXIT_FAILURE;
    }
    FILE *input = fopen(argv[1], "r");
    if (!input) {
        perror(argv[1]);
        return EXIT_FAILURE;
    }

    struct trustnav_csv csv;
    if (!trustnav_csv_begin(&csv, input)) {
        fprintf(stderr, "Invalid CSV header\n");
        fclose(input);
        return EXIT_FAILURE;
    }
    struct trustnav_sample sample;
    enum trustnav_mode mode = TRUSTNAV_HOLD;
    bool first = true;
    int row;
    while ((row = trustnav_csv_next(&csv, &sample)) > 0) {
        const struct trustnav_decision decision = trustnav_evaluate(&sample);
        if (first || decision.mode != mode) {
            printf("%.2f,%s,%.2f,%" PRIu32 ",%" PRIu32 "\n",
                   sample.time_s, trustnav_mode_name(decision.mode), sample.sigma_m,
                   sample.gnss_ok, sample.disagree);
            first = false;
            mode = decision.mode;
        }
    }
    fclose(input);
    if (row < 0)
        fprintf(stderr, "Invalid or unreadable CSV row %u\n", csv.row);
    else if (first)
        fprintf(stderr, "No readable replay data\n");
    return row < 0 || first ? EXIT_FAILURE : EXIT_SUCCESS;
}
