# Tez Realtime Client — Unreal Engine SDK (`com.tez.client`)

Blueprint-friendly realtime multiplayer for Unreal Engine 5.3+, wrapping the
native Tez client (a Rust cdylib) through a stable C ABI. The plugin has **no
compile-time dependency** on the Rust code — the shared library is loaded at
runtime from `Binaries/<Platform>/`.

## Features

- Join/leave rooms, unreliable movement input, reliable actions/chat/custom events.
- Per-frame event polling unpacked into Blueprint-assignable delegates
  (`OnConnected`, `OnJoined`, `OnPeerJoined`, `OnLeft`, `OnAction`, `OnChat`,
  `OnCustom`, `OnRedirected`, `OnRtt`, `OnDisconnected`, `OnReconnecting`).
- Mirrored player snapshots (`GetPlayers`) with position/velocity/facing.
- **Cluster redirects are automatic**: the native driver follows them;
  `OnRedirected` is informational only — no caller action needed.
- Automatic reconnect with attempts surfaced via `OnReconnecting`.

## 1. Build the native library

In the Tez Rust repository (e.g. `D:\Projects\Rust\tez`):

```sh
cargo build --release -p tez-client-cdylib
```

Copy the artifact into this plugin, **renaming it** to the expected
platform file name:

| Platform | Source (target/release)          | Destination                                  |
|----------|----------------------------------|----------------------------------------------|
| Windows  | `tez_client_cdylib.dll`          | `Binaries/Win64/tez_client.dll`              |
| Linux    | `libtez_client_cdylib.so`        | `Binaries/Linux/libtez_client.so`            |
| macOS    | `libtez_client_cdylib.dylib`     | `Binaries/Mac/libtez_client.dylib`           |

Only the Windows library is included, so `TezClient.uplugin` lists only
`Win64`. After adding a Linux or macOS library, add `"Linux"` or `"Mac"` to
both `SupportedTargetPlatforms` and `PlatformAllowList` there. Packaging copies
the library into the game by itself.

If the library is missing or stale, `Connect()` fails with an explicit log
message (`LogTezClient`) instead of crashing. For development you can also set
the `TEZ_CLIENT_LIBRARY` environment variable to the full path of the binary.

## 2. Install the plugin

Copy the `com.tez.client` folder into your project's `Plugins/` directory:

```
<MyGame>/Plugins/com.tez.client/
    TezClient.uplugin
    Source/TezClient/...
    Binaries/Win64/tez_client.dll   <- from step 1
```

Regenerate project files and build. Enable the plugin via **Edit > Plugins >
Networking > Tez Realtime Client** (or in `MyGame.uproject`:
`"Plugins": [ { "Name": "TezClient", "Enabled": true } ]`).

## 3. Usage

### Blueprint

1. Add the **Tez Client** component to any Actor.
2. Bind events, then call `Connect (ServerHost, Token, Room)` — e.g.
   host `"play.tez.gg:7777"`, token = 48 auth bytes from your backend (empty
   array if the server has no auth key), room `"lobby"` (empty = connect
   without joining). There is also `Connect (Base64 Token)` for backends that
   hand out Base64 tokens.
3. Call `Send Input` every frame (or at your input rate) with your velocity
   and facing; `Get Players` each frame to render remote peers
   (dead-reckon with `VX/VY` between snapshots).
4. `Disconnect` happens automatically when the component ends play.

Example event wiring:

```
OnChat         (PeerId, Text)      -> append to HUD
OnAction       (PeerId, Kind, Target) -> resolve gameplay verb
OnCustom       (PeerId, Kind, Data)   -> host-defined protocol
OnRedirected   (Address)           -> informational only (auto-followed)
OnRtt          (RttMicros)         -> update ping display
```

### C++

```cpp
#include "TezClientComponent.h"

UTezClient* Tez = MyActor->AddComponentByClass(
    UTezClient::StaticClass(), false, FTransform::Identity, false);

Tez->OnChat.AddDynamic(this, &UMyThing::HandleTezChat);
TArray<uint8> Token; // 48-byte HMAC token from your backend, or empty
Tez->Connect(TEXT("127.0.0.1:7777"), Token, TEXT("room-1"));

// In tick:
Tez->SendInput(VX, VY, Facing);
TArray<FTezPlayer> Players;
Tez->GetPlayers(Players);
for (const FTezPlayer& P : Players) { /* move avatars */ }
```

## API summary (`UTezClient`)

| Method                                | Native export             |
|---------------------------------------|---------------------------|
| `Connect(Host, Token, Room)`          | `tez_client_connect`      |
| `Disconnect()`                        | `tez_client_destroy`      |
| `JoinRoom(Name)` / `LeaveRoom()`      | `tez_client_join_room` / `tez_client_leave_room` |
| `SendInput(VX, VY, Facing)`           | `tez_client_send_input`   |
| `SendAction(Kind, TargetPeer)`        | `tez_client_send_action`  |
| `SendChat(Text)`                      | `tez_client_send_chat`    |
| `SendCustom(Kind, Data)`              | `tez_client_send_custom`  |
| `GetPlayers(Out)` (per frame)         | `tez_client_players`      |
| `PeerId()`                            | `tez_client_peer_id`      |
| `State()` → `ETezPhase`               | `tez_client_state`        |
| (internal, per-frame tick)            | `tez_client_poll_events`  |

## ABI contract

`Source/TezClient/Public/TezAbi.h` is a byte-exact mirror of the Rust
`#[repr(C)]` definitions in `crates/tez-client-cdylib/src/lib.rs`
(`TezEvent` = 552 bytes, `TezPlayer` = 24 bytes) and of the C# blittable
mirror in `tools/ffi-verify/TezNative.cs`. Layout is pinned by compile-time
`static_assert`s; the standalone harness in `../tests-standalone` re-verifies
it against the ground-truth field offsets. **Never remove padding fields.**

## Validation without a UE install

The plugin sources are plain C++/UHT; ABI correctness is independently
verifiable by compiling `tests-standalone/TezAbiLayoutTest.cpp` (and the pure-C
smoke test `TezAbiLayoutTest.c`) with any MSVC/clang toolchain — see
`tests-standalone/run_validation.bat`. `TezLibraryLoadTest.cpp` additionally
loads a built `tez_client.dll` and resolves all 12 exports at runtime.

## Notes & limits

- Custom payloads (`data`) are limited to 256 bytes. Chat texts over 255 bytes
  arrive in full with a native library that exports `tez_client_long_text`;
  older ones, including the bundled DLL, cut them there.
- The component ticks automatically; polling drains up to 64 events per frame
  (excess carries to the next frame; older native libraries, including the
  bundled DLL, drop it).
- Movement input is unreliable by design; send it every tick.
- Tested against UE 5.3+ API surface; the plugin was authored and ABI-validated
  without a local Unreal install, so report any build-ide quirks upstream.
