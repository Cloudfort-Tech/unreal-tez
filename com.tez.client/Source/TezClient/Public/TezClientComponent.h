// Copyright Tez.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TezClientTypes.h"
#include "TezClientComponent.generated.h"

// ── Blueprint-assignable dynamic delegates (one per interesting event) ───

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTezConnectedSig, int32, PeerId, int32, TickRateHz);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTezRoomJoinedSig, int32, Room);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTezPeerJoinedSig, int32, PeerId, int32, Room);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTezPeerLeftSig, int32, PeerId, ETezLeaveReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FTezActionSig, int32, PeerId, int32, Kind, int32, Target);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FTezChatSig, int32, PeerId, const FString&, Text);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FTezCustomSig, int32, PeerId, int32, Kind, const TArray<uint8>&, Data, int32, DataLength);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTezRedirectedSig, const FString&, Address);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTezRttSig, int64, RttMicros);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTezDisconnectedSig, ETezLeaveReason, Reason);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FTezReconnectingSig, int32, Attempt);

/**
 * Blueprint-friendly wrapper around the native Tez realtime client.
 *
 * Drop on any Actor, call Connect(), bind the On* delegates, and drive
 * TickComponent-based polling from component tick (enabled automatically).
 *
 * Lifecycle contract (mirrors the C ABI):
 *   Connect once -> per-frame PollEvents + GetPlayers -> Send* commands ->
 *   Disconnect. Cluster redirects are followed automatically by the native
 *   driver; OnRedirected is purely informational.
 */
UCLASS(ClassGroup = (Tez), meta = (BlueprintSpawnableComponent), BlueprintType, Blueprintable)
class TEZCLIENT_API UTezClient : public UActorComponent
{
	GENERATED_BODY()

public:
	UTezClient();

	// ── lifecycle ────────────────────────────────────────────────────────

	/**
	 * Start connecting. Non-blocking; results arrive via OnConnected /
	 * OnJoined / OnDisconnected.
	 * @param ServerHost  With Transport = UDP: "Host:Port" (e.g.
	 *                    "play.tez.gg:7777"). With Transport = WebSocket
	 *                    this is ignored and BridgeUrl is used instead.
	 * @param Token  48-byte HMAC auth token from your backend; empty array for
	 *               servers running without an auth key.
	 * @param Room   Optional room to join immediately; empty = connect only.
	 * @return true when the client was created (connection still async).
	 */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	bool Connect(const FString& ServerHost, const TArray<uint8>& Token, const FString& Room);

	/** Convenience: same as Connect() but accepts the token as a Base64 string. */
	UFUNCTION(BlueprintCallable, Category = "Tez", meta = (DisplayName = "Connect (Base64 Token)"))
	bool ConnectBase64(const FString& ServerHost, const FString& TokenBase64, const FString& Room);

	/** Destroy the native client (stops its IO thread). Safe when not connected. */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void Disconnect();

	/** True while a native handle exists (not necessarily handshaken yet). */
	UFUNCTION(BlueprintPure, Category = "Tez")
	bool HasClient() const { return Client != nullptr; }

	// ── room management ──────────────────────────────────────────────────

	/** Join or switch to a room by name. */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void JoinRoom(const FString& Name);

	UFUNCTION(BlueprintCallable, Category = "Tez")
	void LeaveRoom();

	// ── commands ─────────────────────────────────────────────────────────

	/** Unreliable movement input; call at your input rate (typically per tick). */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void SendInput(float VX, float VY, float Facing);

	/** Reliable gameplay action. TargetPeer 0 = broadcast to the room. */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void SendAction(int32 Kind, int32 TargetPeer);

	/** Reliable chat message to the room (UTF-8, truncated to 255 chars). */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void SendChat(const FString& Text);

	/** Reliable host-defined event with a binary payload (up to 256 bytes). */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	void SendCustom(int32 Kind, const TArray<uint8>& Data);

	// ── queries ──────────────────────────────────────────────────────────

	/** Copy the mirrored player list (positions/velocities) into OutPlayers. */
	UFUNCTION(BlueprintCallable, Category = "Tez")
	int32 GetPlayers(TArray<FTezPlayer>& OutPlayers);

	/** Own peer id on the current node; 0 until handshaken. */
	UFUNCTION(BlueprintPure, Category = "Tez")
	int32 PeerId() const;

	/** Current connection phase. */
	UFUNCTION(BlueprintPure, Category = "Tez")
	ETezPhase State() const;

	/** Last error message from Connect(), if any. */
	UFUNCTION(BlueprintPure, Category = "Tez")
	const FString& GetLastError() const { return LastError; }

	// ── events (bind in BP or C++) ───────────────────────────────────────

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezConnectedSig OnConnected;

	/** Room membership confirmed. */
	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezRoomJoinedSig OnJoined;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezPeerJoinedSig OnPeerJoined;

	/** A peer left the room. */
	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezPeerLeftSig OnLeft;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezActionSig OnAction;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezChatSig OnChat;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezCustomSig OnCustom;

	/** Informational: the driver already followed the redirect automatically. */
	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezRedirectedSig OnRedirected;

	/** Heartbeat round-trip time, in microseconds. */
	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezRttSig OnRtt;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezDisconnectedSig OnDisconnected;

	UPROPERTY(BlueprintAssignable, Category = "Tez|Events")
	FTezReconnectingSig OnReconnecting;

protected:
	// UActorComponent
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Network path used by Connect / AutoConnect. WebSocket tunnels every
	 * Tez datagram through a TezBridge (one binary WS frame = one raw UDP
	 * datagram); cluster redirects are followed automatically by asking
	 * the bridge to re-point the tunnel.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tez|Network")
	ETezTransport Transport = ETezTransport::Udp;

	/**
	 * WebSocket tunnel URL used when Transport == WebSocket. Must start
	 * with ws:// or wss:// (default: the production cloudfort bridge).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tez|Network",
		meta = (EditCondition = "Transport == ETezTransport::WebSocket",
		       EditConditionHides))
	FString BridgeUrl = TEXT("wss://tez.cloudfort.ir/tez");

	/** Auto-connect on BeginPlay using AutoConnectHost / AutoConnectRoom. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tez")
	bool bAutoConnectOnBeginPlay = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tez",
		meta = (EditCondition = "bAutoConnectOnBeginPlay"))
	FString AutoConnectHost;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Tez",
		meta = (EditCondition = "bAutoConnectOnBeginPlay"))
	FString AutoConnectRoom;

private:
	/** Drain native events and broadcast delegates. */
	void PollEvents();

	/** Opaque native handle (tez_client_connect). Never dereferenced here. */
	::TezClient* Client = nullptr;

	FString LastError;

	/** Max events drained per poll. Overflow is picked up next frame. */
	static constexpr int32 PollCapacity = 64;
};
