# Tez Unreal SDK

Native Unreal Engine 5 plugin (`com.tez.client`) for the **Tez realtime UDP
engine** — the same Rust client core and C ABI used by the Tez Unity and
.NET SDKs.

- **Pure UDP wire protocol v2** with delta-compressed state sync
- **Transparent cluster redirects** — the native client follows
  `RoomRedirect` automatically (re-handshake + room re-join); no game-code
  handling needed
- **Auto reconnect** with exponential backoff
- **Blueprint ready** — `UTezClient` actor component with
  BlueprintAssignable delegates
- **Dynamic native load** — `tez_client.dll` resolved at runtime from
  `Binaries/Win64/` and shipped with packaged games; the project builds
  without the native library present
- **Platforms** — Win64. The loader also knows Linux and macOS, but no native
  library is included for them yet; see `com.tez.client/README.md`

## Layout

| Path | Contents |
| --- | --- |
| `com.tez.client/` | The UE 5.3+ plugin (copy into `YourProject/Plugins/`) |
| `tests-standalone/` | MSVC validation for the ABI mirror (`run_validation.bat`) |

## Quick start

```powershell
# 1. Build the native client (Rust toolchain, from the tez workspace)
cargo build --release -p tez-client-cdylib
copy target\release\tez_client_cdylib.dll com.tez.client\Binaries\Win64\tez_client.dll

# 2. Copy com.tez.client/ into YourProject/Plugins/
# 3. Edit -> Plugins -> enable "Tez Realtime Client"
```

```cpp
#include "TezClientComponent.h"

// In the actor's constructor:
UTezClient* Tez = CreateDefaultSubobject<UTezClient>(TEXT("Tez"));

// Later, e.g. in BeginPlay (keep Tez in a UPROPERTY member):
Tez->OnJoined.AddDynamic(this, &AMyActor::HandleJoined);
Tez->Connect(FString("127.0.0.1:9000"), TokenBytes, FString("lobby"));
Tez->SendInput(Vx, Vy, Facing);   // every frame
Tez->GetPlayers(Players);          // snapshot mirror
```

Full API and installation docs: https://cloudfort.ir/docs/tez-unreal

Server, engine source and benchmarks: the `tez` Rust workspace
(`docs/SDK.md`, `docs/BENCHMARK.md`).

## Validation status

- `TezAbi.h` byte layout: verified against `tez-client-cdylib` source,
  the C# `TezNative.cs` mirror, and at runtime against the built
  `tez_client.dll` (12/12 exports resolved, MSVC x64) — see
  `tests-standalone/`.
- Engine integration: standard UE 5.3 plugin patterns; compile inside a
  real UE project is the remaining on-device gate.

MIT License
