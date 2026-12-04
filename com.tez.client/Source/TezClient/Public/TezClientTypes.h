// Copyright Tez.

#pragma once

#include "CoreMinimal.h"
#include "TezAbi.h"
#include "TezClientTypes.generated.h"

/** Event kinds — mirrors TEZ_EV_* in the native ABI. */
UENUM(BlueprintType)
enum class ETezEventKind : uint8
{
	None         = 0 UMETA(Hidden),
	Connected    = TEZ_EV_CONNECTED    UMETA(DisplayName = "Connected"),
	RoomJoined   = TEZ_EV_ROOM_JOINED  UMETA(DisplayName = "Room Joined"),
	Redirected   = TEZ_EV_REDIRECTED   UMETA(DisplayName = "Redirected"),
	Disconnected = TEZ_EV_DISCONNECTED UMETA(DisplayName = "Disconnected"),
	Reconnecting = TEZ_EV_RECONNECTING UMETA(DisplayName = "Reconnecting"),
	Game         = TEZ_EV_GAME         UMETA(DisplayName = "Game Event"),
	Rtt          = TEZ_EV_RTT          UMETA(DisplayName = "RTT"),
};

/** Sub-kinds for Game events — mirrors TEZ_GAME_*. */
UENUM(BlueprintType)
enum class ETezGameSubkind : uint8
{
	Joined = TEZ_GAME_JOINED UMETA(DisplayName = "Peer Joined"),
	Left   = TEZ_GAME_LEFT   UMETA(DisplayName = "Peer Left"),
	Action = TEZ_GAME_ACTION UMETA(DisplayName = "Action"),
	Chat   = TEZ_GAME_CHAT   UMETA(DisplayName = "Chat"),
	Custom = TEZ_GAME_CUSTOM UMETA(DisplayName = "Custom"),
};

/** Why a peer (or the session) ended. Mirrors the `target` encoding. */
UENUM(BlueprintType)
enum class ETezLeaveReason : uint8
{
	Voluntary = 0 UMETA(DisplayName = "Voluntary"),
	Timeout   = 1 UMETA(DisplayName = "Timeout"),
	Loop      = 2 UMETA(DisplayName = "Server Loop / Restart"),
};

/** Connection phase — mirrors TEZ_PHASE_* (return of tez_client_state). */
UENUM(BlueprintType)
enum class ETezPhase : uint8
{
	Disconnected = TEZ_PHASE_DISCONNECTED UMETA(DisplayName = "Disconnected"),
	Handshaking  = TEZ_PHASE_HANDSHAKING  UMETA(DisplayName = "Handshaking"),
	Joining      = TEZ_PHASE_JOINING      UMETA(DisplayName = "Joining"),
	Connected    = TEZ_PHASE_CONNECTED    UMETA(DisplayName = "Connected"),
	Redirecting  = TEZ_PHASE_REDIRECTING  UMETA(DisplayName = "Redirecting"),
	Reconnecting = TEZ_PHASE_RECONNECTING UMETA(DisplayName = "Reconnecting"),
};

/**
 * How Connect reaches the Tez engine. The native library picks the
 * transport from the address scheme: "host:port" is raw UDP, a
 * "ws://" / "wss://" URL is a WebSocket tunnel through a TezBridge.
 */
UENUM(BlueprintType)
enum class ETezTransport : uint8
{
	/** Direct UDP to the engine node. */
	Udp       UMETA(DisplayName = "UDP (port 9000)"),
	/** One binary WebSocket frame = one Tez datagram, relayed by TezBridge. */
	WebSocket UMETA(DisplayName = "WebSocket / TCP"),
};

/**
 * One player from the local snapshot mirror.
 * Blueprint-friendly unpack of the native `TezPlayer` (24 bytes, lib.rs L79-86).
 */
USTRUCT(BlueprintType)
struct TEZCLIENT_API FTezPlayer
{
	GENERATED_BODY()

	FTezPlayer() = default;
	explicit FTezPlayer(const ::TezPlayer& Abi)
		: Peer(Abi.peer), X(Abi.x), Y(Abi.y), VX(Abi.vx), VY(Abi.vy), Facing(Abi.facing)
	{
	}

	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int32 Peer = 0;

	/** World/logical position from the snapshot (server units). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	float X = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	float Y = 0.f;

	/** Last known velocity (dead-reckon between snapshots). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	float VX = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	float VY = 0.f;

	/** Facing angle in radians. */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	float Facing = 0.f;
};

/**
 * One client event, unpacked from the fixed 552-byte native `TezEvent`
 * (lib.rs L43-68) into engine-safe types.
 */
USTRUCT(BlueprintType)
struct TEZCLIENT_API FTezEvent
{
	GENERATED_BODY()

	FTezEvent() = default;

	/** Unpack a raw ABI event (strings decoded as UTF-8, payload copied). */
	static FTezEvent FromAbi(const ::TezEvent& Abi);

	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	ETezEventKind Kind = ETezEventKind::None;

	/** Meaningful only when Kind == Game. */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	ETezGameSubkind Game = ETezGameSubkind::Joined;

	/** Peer this event is about (own id for Connected). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int32 Peer = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int32 Room = 0;

	/** Action/custom kind (Game sub-kinds Action/Custom). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int32 Kind16 = 0;

	/** Multi-purpose scalar: tick rate / leave reason / attempt / action target. */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int32 Target = 0;

	/** Round-trip time in microseconds (Kind == Rtt). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	int64 RttMicros = 0;

	/** Chat text or redirect address (NUL-terminated UTF-8 in the ABI). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	FString Text;

	/** Custom payload bytes (Game sub-kind Custom; length <= 256). */
	UPROPERTY(BlueprintReadOnly, Category = "Tez")
	TArray<uint8> Data;
};
