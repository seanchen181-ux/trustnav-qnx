#ifndef TRUSTNAV_CSV_H
#define TRUSTNAV_CSV_H

#include "supervisor.h"
#include <stdio.h>

struct trustnav_csv {
    FILE *file;
    double last_time_s;
    unsigned row;
};

bool trustnav_csv_begin(struct trustnav_csv *csv, FILE *file);
/* 1 for a row, 0 for EOF, -1 for a parse or I/O error. */
int trustnav_csv_next(struct trustnav_csv *csv, struct trustnav_sample *sample);

#endif
