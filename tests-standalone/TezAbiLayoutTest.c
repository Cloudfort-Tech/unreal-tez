/*
 * TezAbiLayoutTest.c — pure-C11 smoke compile of TezAbi.h.
 * Proves the ABI header is engine-agnostic (no C++ / no Unreal needed).
 * Build: cl /W4 /std:c11 /TezAbiLayoutTest.c  (see run_validation.bat)
 */
#define _CRT_SECURE_NO_WARNINGS
#include <stdio.h>
#include <string.h>
#include "TezAbi.h"

int main(void)
{
    /* Compile-time gates live in TezAbi.h; restate the two sizes in C here. */
    TEZ_STATIC_ASSERT(sizeof(struct TezEvent) == 552, c_event_size);
    TEZ_STATIC_ASSERT(sizeof(struct TezPlayer) == 24, c_player_size);

    struct TezEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = TEZ_EV_CONNECTED;
    ev.peer = 7u;
    ev.target = 30u; /* tick rate */
    strncpy((char *)ev.text, "ok", sizeof(ev.text) - 1);

    printf("C11: sizeof(TezEvent)=%llu sizeof(TezPlayer)=%llu kind=%u peer=%u text=%s\n",
           (unsigned long long)sizeof(struct TezEvent),
           (unsigned long long)sizeof(struct TezPlayer),
           ev.kind, ev.peer, ev.text);
    return (sizeof(struct TezEvent) == 552 && sizeof(struct TezPlayer) == 24) ? 0 : 1;
}
