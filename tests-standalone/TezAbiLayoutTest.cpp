/*
 * TezAbiLayoutTest.cpp — standalone (no Unreal) validation of TezAbi.h.
 *
 * Verifies at COMPILE time (static_asserts inside TezAbi.h) and at RUN time
 * that the C++ mirror matches the byte-exact ground truth:
 *   - Rust   TezEvent/TezPlayer: D:\Projects\Rust\tez\crates\tez-client-cdylib\src\lib.rs
 *   - C#     TezNative.cs (asserts sizeof == 552; padRtt before rttMicros)
 *
 * Expected offsets (from lib.rs field order, repr(C), align 8):
 *   kind 0, game 1, pad 2, peer 4, room 8, kind16 12, pad2 14, target 16,
 *   pad_rtt 20, rtt_micros 24, text 32, data 288, data_len 544, text_id 548,
 *   sizeof TezEvent = 552, alignof = 8.
 *   TezPlayer: peer 0, x 4, y 8, vx 12, vy 16, facing 20, sizeof = 24.
 *
 * Build & run (MSVC x64):
 *   cl /EHsc /W4 /std:c++17 TezAbiLayoutTest.cpp /Fe:TezAbiLayoutTest.exe
 */
#define _CRT_SECURE_NO_WARNINGS
#include "TezAbi.h"

#include <cstddef>
#include <cstdio>
#include <cstring>

/* Silence benign MSVC C4127 (constant condition in printf gates). */
#ifdef _MSC_VER
#pragma warning(disable : 4127)
#endif

/* Independent compile-time gate (in addition to the ones in the header),
 * mirroring the 552-byte assert of TezNative.cs. */
static_assert(sizeof(TezEvent) == 552, "TezEvent must be 552 bytes (lib.rs / TezNative.cs)");
static_assert(sizeof(TezPlayer) == 24, "TezPlayer must be 24 bytes (lib.rs)");
static_assert(alignof(TezEvent) == 8, "TezEvent must be 8-byte aligned (u64 field)");
static_assert(alignof(TezPlayer) == 4, "TezPlayer must be 4-byte aligned");

#define CHECK_OFFSET(field, want)                                                    \
    do {                                                                             \
        size_t got = offsetof(TezEvent, field);                                      \
        printf("  TezEvent.%-10s offset 0x%03X (%3zu)  %s\n", #field,               \
               (unsigned)got, got, got == (size_t)(want) ? "OK" : "FAIL");           \
        if (got != (size_t)(want)) failures++;                                       \
    } while (0)

int main()
{
    int failures = 0;

    printf("sizeof(TezEvent)  = %zu (expect 552)  %s\n", sizeof(TezEvent),
           sizeof(TezEvent) == 552 ? "OK" : "FAIL");
    printf("alignof(TezEvent) = %zu (expect 8)    %s\n", alignof(TezEvent),
           alignof(TezEvent) == 8 ? "OK" : "FAIL");
    if (sizeof(TezEvent) != 552 || alignof(TezEvent) != 8) failures++;

    CHECK_OFFSET(kind, 0x000);
    CHECK_OFFSET(game, 0x001);
    CHECK_OFFSET(pad, 0x002);
    CHECK_OFFSET(peer, 0x004);
    CHECK_OFFSET(room, 0x008);
    CHECK_OFFSET(kind16, 0x00C);
    CHECK_OFFSET(pad2, 0x00E);
    CHECK_OFFSET(target, 0x010);
    CHECK_OFFSET(pad_rtt, 0x014);
    CHECK_OFFSET(rtt_micros, 0x018);
    CHECK_OFFSET(text, 0x020);
    CHECK_OFFSET(data, 0x120);
    CHECK_OFFSET(data_len, 0x220);
    CHECK_OFFSET(text_id, 0x224);

    printf("sizeof(TezPlayer) = %zu (expect 24)   %s\n", sizeof(TezPlayer),
           sizeof(TezPlayer) == 24 ? "OK" : "FAIL");
    if (sizeof(TezPlayer) != 24) failures++;
    if (offsetof(TezPlayer, peer) != 0 || offsetof(TezPlayer, x) != 4 ||
        offsetof(TezPlayer, y) != 8 || offsetof(TezPlayer, vx) != 12 ||
        offsetof(TezPlayer, vy) != 16 || offsetof(TezPlayer, facing) != 20)
    {
        printf("  TezPlayer offsets FAIL\n");
        failures++;
    }
    else
    {
        printf("  TezPlayer offsets   OK\n");
    }

    /* Behavior smoke: fill one event and read it back through the mirror,
     * exercising the same accessors the plugin uses. */
    TezEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = TEZ_EV_GAME;
    ev.game = TEZ_GAME_CHAT;
    ev.peer = 0xDEADBEEF;
    ev.room = 42;
    strcpy(reinterpret_cast<char*>(ev.text), "hello tez");
    ev.data[0] = 0xAB;
    ev.data_len = 1;

    if (ev.kind != TEZ_EV_GAME || ev.peer != 0xDEADBEEFu ||
        strcmp(reinterpret_cast<const char*>(ev.text), "hello tez") != 0 || ev.data_len != 1)
    {
        printf("  TezEvent round-trip FAIL\n");
        failures++;
    }
    else
    {
        printf("  TezEvent round-trip OK\n");
    }

    printf(failures == 0 ? "RESULT: PASS\n" : "RESULT: FAIL (%d)\n", failures);
    return failures == 0 ? 0 : 1;
}
