/**
 * TezAbi.h — Pure C mirror of the Tez realtime client C ABI.
 *
 * This header is ENGINE-AGNOSTIC: it depends only on <stdint.h> / <stddef.h>
 * and can be compiled by any C99/C11 or C++11 toolchain (it is included both
 * by the Unreal plugin and by the standalone layout validation harness in
 * <plugin>/../tests-standalone).
 *
 * GROUND TRUTH (byte-exact source of these layouts):
 *   - Rust:  D:\Projects\Rust\tez\crates\tez-client-cdylib\src\lib.rs
 *            (`#[repr(C)]` structs TezEvent / TezPlayer, 12 extern "C" fns)
 *   - C#:    D:\Projects\Rust\tez\tools\ffi-verify\TezNative.cs
 *            (blittable mirror, asserts sizeof(TezEvent) == 552)
 *
 * If either ground-truth file changes, re-run tests-standalone validation.
 *
 * ABI contract summary:
 *   - 12 required extern "C" (cdecl on Win64) exports over an opaque
 *     `TezClient` handle, plus the optional tez_client_long_text (absent
 *     from older builds). Library file name: tez_client.dll / libtez_client.so /
 *     libtez_client.dylib.
 *   - String fields inside TezEvent are NUL-terminated UTF-8, truncated to
 *     255 bytes + NUL by the producer; see TezEvent.text_id.
 *   - Usage: connect once -> per-frame poll_events + players -> send_* ->
 *     destroy. All calls are null-safe on the Rust side; redirects are
 *     followed automatically by the driver (TEZ_EV_REDIRECTED is
 *     informational only).
 */
#ifndef TEZ_ABI_H
#define TEZ_ABI_H

#include <stdint.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── static assertion helper (fallback for pre-C11 compilers) ──────────── */
#if defined(__cplusplus)
#define TEZ_STATIC_ASSERT(cond, tag) static_assert(cond, #tag)
#elif defined(__STDC_VERSION__) && __STDC_VERSION__ >= 201112L
/* the keyword; plain static_assert would need <assert.h> before C23 */
#define TEZ_STATIC_ASSERT(cond, tag) _Static_assert(cond, #tag)
#else
#define TEZ_STATIC_ASSERT(cond, tag)                                                 \
    typedef char tez_static_assert_##tag[(cond) ? 1 : -1]
#endif

/* ── event kinds (TezEvent.kind) — lib.rs L24-37 ───────────────────────── */
#define TEZ_EV_CONNECTED    1 /* peer = own id, target = tick rate (Hz)     */
#define TEZ_EV_ROOM_JOINED  2 /* room = room id                             */
#define TEZ_EV_REDIRECTED   3 /* text = new addr; AUTO-followed by driver   */
#define TEZ_EV_DISCONNECTED 4 /* target = reason (0 stopped,1 timeout,2 loop)*/
#define TEZ_EV_RECONNECTING 5 /* target = attempt number                    */
#define TEZ_EV_GAME         6 /* game = sub-kind below                      */
#define TEZ_EV_RTT          7 /* rtt_micros                                 */

/* ── game sub-kinds (TezEvent.game when kind == TEZ_EV_GAME) ───────────── */
#define TEZ_GAME_JOINED  0
#define TEZ_GAME_LEFT    1
#define TEZ_GAME_ACTION  2
#define TEZ_GAME_CHAT    3
#define TEZ_GAME_CUSTOM  4

/* ── connection phases (return of tez_client_state) — lib.rs L397-398 ──── */
#define TEZ_PHASE_DISCONNECTED  0
#define TEZ_PHASE_HANDSHAKING   1
#define TEZ_PHASE_JOINING       2
#define TEZ_PHASE_CONNECTED     3
#define TEZ_PHASE_REDIRECTING   4
#define TEZ_PHASE_RECONNECTING  5

/* ── opaque client handle ──────────────────────────────────────────────── */
typedef struct TezClient TezClient;

/* ── marshalled event — mirrors Rust `#[repr(C)] TezEvent` (552 bytes) ─── */
/* Field order and explicit padding replicate lib.rs L43-68 exactly. The
 * 4-byte pad_rtt mirrors the implicit alignment hole repr(C) inserts before
 * the u64 rtt_micros (see the matching `private uint padRtt` in
 * TezNative.cs). Do NOT "clean up" the padding — the size must stay 552. */
struct TezEvent {
    uint8_t  kind;        /* 0x000  one of TEZ_EV_*                    */
    uint8_t  game;        /* 0x001  sub-kind when kind == TEZ_EV_GAME  */
    uint8_t  pad[2];      /* 0x002  explicit pad (lib.rs `pad`)        */
    uint32_t peer;        /* 0x004  peer id this event is about        */
    uint32_t room;        /* 0x008  room id, when applicable           */
    uint16_t kind16;      /* 0x00C  action/custom kind                 */
    uint16_t pad2;        /* 0x00E  explicit pad (lib.rs `pad2`)       */
    uint32_t target;      /* 0x010  tick rate / reason / attempt /     */
                          /*        action target / leave reason       */
    uint8_t  pad_rtt[4];  /* 0x014  implicit u64 alignment pad         */
    uint64_t rtt_micros;  /* 0x018  round-trip time (TEZ_EV_RTT)       */
    uint8_t  text[256];   /* 0x020  chat text / redirect addr (UTF-8)  */
    uint8_t  data[256];   /* 0x120  custom payload                     */
    uint32_t data_len;    /* 0x220  valid byte count of `data`         */
    uint32_t text_id;     /* 0x224  if not 0, `text` is cut: get all of */
                          /*        it with tez_client_long_text; older */
                          /*        libraries always leave it 0         */
};                        /*       total: 0x228 = 552 bytes            */

/* ── player snapshot — mirrors Rust `#[repr(C)] TezPlayer` (24 bytes) ──── */
struct TezPlayer {
    uint32_t peer;        /* 0x00 */
    float    x;           /* 0x04 */
    float    y;           /* 0x08 */
    float    vx;          /* 0x0C */
    float    vy;          /* 0x10 */
    float    facing;      /* 0x14 */
};                        /*       total: 0x18 = 24 bytes              */

/* ── layout invariants (must hold on every target; checked at compile      */
/*    time here and at run time by the standalone harness)                 */
TEZ_STATIC_ASSERT(sizeof(struct TezEvent) == 552, tez_event_size);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, kind) == 0x000, tez_ev_kind);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, game) == 0x001, tez_ev_game);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, pad) == 0x002, tez_ev_pad);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, peer) == 0x004, tez_ev_peer);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, room) == 0x008, tez_ev_room);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, kind16) == 0x00C, tez_ev_kind16);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, pad2) == 0x00E, tez_ev_pad2);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, target) == 0x010, tez_ev_target);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, pad_rtt) == 0x014, tez_ev_padrtt);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, rtt_micros) == 0x018, tez_ev_rtt);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, text) == 0x020, tez_ev_text);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, data) == 0x120, tez_ev_data);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, data_len) == 0x220, tez_ev_datalen);
TEZ_STATIC_ASSERT(offsetof(struct TezEvent, text_id) == 0x224, tez_ev_textid);

TEZ_STATIC_ASSERT(sizeof(struct TezPlayer) == 24, tez_player_size);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, peer) == 0x00, tez_pl_peer);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, x) == 0x04, tez_pl_x);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, y) == 0x08, tez_pl_y);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, vx) == 0x0C, tez_pl_vx);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, vy) == 0x10, tez_pl_vy);
TEZ_STATIC_ASSERT(offsetof(struct TezPlayer, facing) == 0x14, tez_pl_facing);

/* ── exported function signatures (typedefs for dynamic loading) ───────── */
/* All are extern "C" (cdecl) with exactly the 12 names below.             */

/* tez_client_connect — lib.rs L202. addr "host:port" (UDP) or a
 * "ws://…" / "wss://…" WebSocket-tunnel URL (scheme selects transport; the
 * ABI is unchanged). token may be null/0-length for unauthenticated
 * servers; room may be NULL to connect without joining. Non-blocking;
 * returns NULL on bad arguments. */
typedef TezClient *(*TezClientConnectFn)(const char *addr,
                                         const uint8_t *token,
                                         size_t token_len,
                                         const char *room);

/* tez_client_destroy — lib.rs L234. Stops the IO thread, frees the handle.
 * Safe to call once; NULL ignored. */
typedef void (*TezClientDestroyFn)(TezClient *client);

/* tez_client_join_room — lib.rs L247. Join or switch to a room. */
typedef void (*TezClientJoinRoomFn)(TezClient *client, const char *name);

/* tez_client_leave_room — lib.rs L258. */
typedef void (*TezClientLeaveRoomFn)(TezClient *client);

/* tez_client_send_input — lib.rs L269. Unreliable movement. */
typedef void (*TezClientSendInputFn)(TezClient *client, float vx, float vy,
                                     float facing);

/* tez_client_send_action — lib.rs L285. Reliable action; target 0 = room. */
typedef void (*TezClientSendActionFn)(TezClient *client, uint16_t kind,
                                      uint32_t target);

/* tez_client_send_chat — lib.rs L296. Reliable chat to the room. */
typedef void (*TezClientSendChatFn)(TezClient *client, const char *text);

/* tez_client_send_custom — lib.rs L308. Reliable host-defined event. */
typedef void (*TezClientSendCustomFn)(TezClient *client, uint16_t kind,
                                      const uint8_t *data, size_t data_len);

/* tez_client_poll_events — lib.rs L335. Drains up to cap pending events
 * into out; returns count written, -1 on null arguments. */
typedef int32_t (*TezClientPollEventsFn)(TezClient *client,
                                         struct TezEvent *out, size_t cap);

/* tez_client_players — lib.rs L361. Copies up to cap mirrored players
 * into out; returns count written, -1 on null arguments. */
typedef int32_t (*TezClientPlayersFn)(TezClient *client,
                                      struct TezPlayer *out, size_t cap);

/* tez_client_peer_id — lib.rs L390. Own peer id, 0 until handshaken. */
typedef uint32_t (*TezClientPeerIdFn)(TezClient *client);

/* tez_client_state — lib.rs L403. One of TEZ_PHASE_* (0-5). */
typedef uint8_t (*TezClientStateFn)(TezClient *client);

/* tez_client_long_text — optional. Copies the full text of an event with a
 * nonzero text_id into out (NUL-terminated if it fits into cap). Returns its
 * length in bytes without the NUL, -1 for an unknown id. */
typedef int32_t (*TezClientLongTextFn)(TezClient *client, uint32_t text_id,
                                       char *out, size_t cap);

/* ── resolved symbol table (filled by FTezLibrary) ─────────────────────── */
typedef struct TezAbiFunctions {
    TezClientConnectFn    Connect;
    TezClientDestroyFn    Destroy;
    TezClientJoinRoomFn   JoinRoom;
    TezClientLeaveRoomFn  LeaveRoom;
    TezClientSendInputFn  SendInput;
    TezClientSendActionFn SendAction;
    TezClientSendChatFn   SendChat;
    TezClientSendCustomFn SendCustom;
    TezClientPollEventsFn PollEvents;
    TezClientPlayersFn    Players;
    TezClientPeerIdFn     PeerId;
    TezClientStateFn      State;
    TezClientLongTextFn   LongText; /* optional: NULL with older libraries */
} TezAbiFunctions;

/* The 12 required export names, one per TezAbiFunctions member (order matters
 * for the loader's paired name/symbol loop). */
#define TEZ_ABI_EXPORT_NAMES                                                         \
    TEZ_ABI_EXPORT(Connect,    "tez_client_connect")                                  \
    TEZ_ABI_EXPORT(Destroy,    "tez_client_destroy")                                  \
    TEZ_ABI_EXPORT(JoinRoom,   "tez_client_join_room")                                \
    TEZ_ABI_EXPORT(LeaveRoom,  "tez_client_leave_room")                               \
    TEZ_ABI_EXPORT(SendInput,  "tez_client_send_input")                               \
    TEZ_ABI_EXPORT(SendAction, "tez_client_send_action")                              \
    TEZ_ABI_EXPORT(SendChat,   "tez_client_send_chat")                                \
    TEZ_ABI_EXPORT(SendCustom, "tez_client_send_custom")                              \
    TEZ_ABI_EXPORT(PollEvents, "tez_client_poll_events")                              \
    TEZ_ABI_EXPORT(Players,    "tez_client_players")                                  \
    TEZ_ABI_EXPORT(PeerId,     "tez_client_peer_id")                                  \
    TEZ_ABI_EXPORT(State,      "tez_client_state")

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* TEZ_ABI_H */
