#ifndef TRUSTNAV_QNX_PROTOCOL_H
#define TRUSTNAV_QNX_PROTOCOL_H

#include "supervisor.h"

/* Both processes run on the same QNX guest and use the same target ABI. */
enum { TRUSTNAV_PROTOCOL_VERSION = 1, TRUSTNAV_SAMPLE = 1, TRUSTNAV_STATUS = 2 };

struct trustnav_request {
    uint32_t version;
    uint32_t kind;
    struct trustnav_sample sample;
};

struct trustnav_reply {
    uint32_t mode;
    uint32_t reason;
};

#endif
