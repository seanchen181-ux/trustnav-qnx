#include "csv.h"

#include <ctype.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>

bool trustnav_csv_begin(struct trustnav_csv *csv, FILE *file)
{
    static const char header[] = "time_s,sigma_m,gnss_ok,disagree";
    char line[192];
    *csv = (struct trustnav_csv){ .file = file, .last_time_s = -1, .row = 1 };
    if (!fgets(line, sizeof line, file))
        return false;
    return strcmp(line, header) == 0 ||
           strcmp(line, "time_s,sigma_m,gnss_ok,disagree\n") == 0 ||
           strcmp(line, "time_s,sigma_m,gnss_ok,disagree\r\n") == 0;
}

static bool parse_row(const char *line, struct trustnav_sample *sample)
{
    double values[4];
    for (unsigned i = 0; i < 4; ++i) {
        char *end;
        errno = 0;
        values[i] = strtod(line, &end);
        if (end == line || errno)
            return false;
        if (i < 3) {
            if (*end != ',')
                return false;
            line = end + 1;
        } else {
            while (isspace((unsigned char)*end))
                ++end;
            if (*end)
                return false;
        }
    }
    if ((values[2] != 0 && values[2] != 1) || (values[3] != 0 && values[3] != 1))
        return false;
    *sample = (struct trustnav_sample){ values[0], values[1],
                                        (uint32_t)values[2], (uint32_t)values[3] };
    return trustnav_valid_sample(sample);
}

int trustnav_csv_next(struct trustnav_csv *csv, struct trustnav_sample *sample)
{
    char line[192];
    if (!fgets(line, sizeof line, csv->file))
        return ferror(csv->file) ? -1 : 0;
    ++csv->row;
    if ((!strchr(line, '\n') && !feof(csv->file)) ||
        !parse_row(line, sample) || sample->time_s <= csv->last_time_s)
        return -1;
    csv->last_time_s = sample->time_s;
    return 1;
}
