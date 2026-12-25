/* test_handover_stubs.h — the session around client/cl_handover.c in the standalone suites, which link neither cl_main.c
 * nor cl_rejoin.c. A test says what this machine knows of its game, and reads what the client did about it. */
#ifndef test_handover_stubs_h
#define test_handover_stubs_h

#include "../../../client/client.h"

typedef struct {
    bool knows;               /* this machine has a claim on a slot of the running game: own */
    bool unreachable;         /* no connect to another machine goes out */
    clRejoin_t own;           /* what CL_RejoinCurrent answers */
    clRejoin_t stored;        /* the last entry written to rejoin.txt */
    uint32_t connects;        /* CL_ConnectRejoin's calls, the last of them to: */
    char went_to[64];
    uint32_t leaves;          /* how often the old session ended, the last time for: */
    char left_for[128];
    bool told;                /* the old host heard that this player left */
} testHandover_t;

extern testHandover_t test_handover;
extern char test_disconnect_notice[128]; /* test_client_stubs.c: the reason of the last disconnect notice */
extern double test_monotonic_msec;       /* test_client_stubs.c: Com_MonotonicMilliseconds */

#endif
