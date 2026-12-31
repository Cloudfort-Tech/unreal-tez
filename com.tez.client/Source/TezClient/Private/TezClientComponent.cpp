// Copyright Tez.

#include "TezClientComponent.h"

#include "TezClient.h"
#include "TezLibrary.h"

#include "Misc/Base64.h"

// ── FTezEvent unpacking ──────────────────────────────────────────────────

FTezEvent FTezEvent::FromAbi(const ::TezEvent& Abi)
{
	FTezEvent Out;
	Out.Kind      = static_cast<ETezEventKind>(Abi.kind);
	Out.Game      = static_cast<ETezGameSubkind>(Abi.game);
	Out.Peer      = static_cast<int32>(Abi.peer);
	Out.Room      = static_cast<int32>(Abi.room);
	Out.Kind16    = static_cast<int32>(Abi.kind16);
	Out.Target    = static_cast<int32>(Abi.target);
	Out.RttMicros = static_cast<int64>(Abi.rtt_micros);

	// `text` is NUL-terminated UTF-8, truncated by the producer to 255 + NUL;
	// PollEvents fetches longer ones in full.
	Out.Text = FString(UTF8_TO_TCHAR(reinterpret_cast<const ANSICHAR*>(Abi.text)));

	const uint32 Len = FMath::Min<uint32>(Abi.data_len, 256u);
	Out.Data.SetUninitialized(Len);
	if (Len > 0)
	{
		FMemory::Memcpy(Out.Data.GetData(), Abi.data, Len);
	}
	return Out;
}

// ── UTezClient ───────────────────────────────────────────────────────────

UTezClient::UTezClient()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
	bAutoRegister = true;
	bAutoActivate = true;
}

void UTezClient::BeginPlay()
{
	Super::BeginPlay();

	if (bAutoConnectOnBeginPlay && !Client)
	{
		Connect(AutoConnectHost, TArray<uint8>(), AutoConnectRoom);
	}
}

void UTezClient::EndPlay(const EEndPlayReason::Type Reason)
{
	Disconnect();
	Super::EndPlay(Reason);
}

bool UTezClient::Connect(const FString& ServerHost, const TArray<uint8>& Token, const FString& Room)
{
	LastError.Reset();

	if (Client)
	{
		LastError = TEXT("Already connected — call Disconnect() first.");
		UE_LOG(LogTezClient, Warning, TEXT("%s"), *LastError);
		return false;
	}

	FString InitError;
	if (!FTezLibrary::Initialize(&InitError))
	{
		LastError = InitError; // already logged by the loader
		return false;
	}

	// Transport toggle: WebSocket passes the scheme-prefixed BridgeUrl
	// straight through (the native client selects the tunnel transport from
	// the ws:// / wss:// scheme); UDP keeps the classic "host:port" string.
	const bool bUseTunnel = (Transport == ETezTransport::WebSocket);
	const FString& Target = bUseTunnel ? BridgeUrl : ServerHost;
	if (Target.IsEmpty())
	{
		LastError = bUseTunnel
			? TEXT("BridgeUrl is empty (expected \"ws://…\" or \"wss://…\").")
			: TEXT("ServerHost is empty (expected \"host:port\").");
		UE_LOG(LogTezClient, Warning, TEXT("%s"), *LastError);
		return false;
	}
	if (bUseTunnel && !Target.StartsWith(TEXT("ws://"), ESearchCase::IgnoreCase)
	              && !Target.StartsWith(TEXT("wss://"), ESearchCase::IgnoreCase))
	{
		LastError = FString::Printf(TEXT("BridgeUrl \"%s\" must start with ws:// or wss://."),
		                            *Target);
		UE_LOG(LogTezClient, Warning, TEXT("%s"), *LastError);
		return false;
	}

	const FTCHARToUTF8 Utf8Host(*Target);
	const FTCHARToUTF8 Utf8Room(*Room);
	const char* RoomArg = Room.IsEmpty() ? nullptr : Utf8Room.Get();
	const uint8* TokenArg = Token.Num() > 0 ? Token.GetData() : nullptr;

	Client = FTezLibrary::Get().Connect(
		Utf8Host.Get(), TokenArg, static_cast<size_t>(Token.Num()), RoomArg);

	if (!Client)
	{
		LastError = FString::Printf(TEXT("tez_client_connect(\"%s\") returned null "
		                                 "(bad address/token, or the native library refused)."),
		                            *Target);
		UE_LOG(LogTezClient, Error, TEXT("%s"), *LastError);
		return false;
	}

	UE_LOG(LogTezClient, Log, TEXT("Tez client connecting to %s via %s%s%s (token %d bytes)."),
	       *Target, bUseTunnel ? TEXT("WebSocket tunnel") : TEXT("UDP"),
	       RoomArg ? TEXT(", room ") : TEXT(""), *Room,
	       Token.Num());
	return true;
}

bool UTezClient::ConnectBase64(const FString& ServerHost, const FString& TokenBase64,
                               const FString& Room)
{
	TArray<uint8> Token;
	if (!TokenBase64.IsEmpty() && !FBase64::Decode(TokenBase64, Token))
	{
		LastError = TEXT("TokenBase64 is not valid Base64.");
		UE_LOG(LogTezClient, Warning, TEXT("%s"), *LastError);
		return false;
	}
	return Connect(ServerHost, Token, Room);
}

void UTezClient::Disconnect()
{
	if (Client && FTezLibrary::IsLoaded())
	{
		FTezLibrary::Get().Destroy(Client);
	}
	Client = nullptr;
}

void UTezClient::JoinRoom(const FString& Name)
{
	if (Client && FTezLibrary::IsLoaded())
	{
		const FTCHARToUTF8 Utf8(*Name);
		FTezLibrary::Get().JoinRoom(Client, Utf8.Get());
	}
}

void UTezClient::LeaveRoom()
{
	if (Client && FTezLibrary::IsLoaded())
	{
		FTezLibrary::Get().LeaveRoom(Client);
	}
}

void UTezClient::SendInput(float VX, float VY, float Facing)
{
	if (Client && FTezLibrary::IsLoaded())
	{
		FTezLibrary::Get().SendInput(Client, VX, VY, Facing);
	}
}

void UTezClient::SendAction(int32 Kind, int32 TargetPeer)
{
	if (Client && FTezLibrary::IsLoaded())
	{
		FTezLibrary::Get().SendAction(Client, static_cast<uint16>(Kind),
		                              static_cast<uint32>(FMath::Max(0, TargetPeer)));
	}
}

void UTezClient::SendChat(const FString& Text)
{
	if (Client && FTezLibrary::IsLoaded())
	{
		const FTCHARToUTF8 Utf8(*Text);
		FTezLibrary::Get().SendChat(Client, Utf8.Get());
	}
}

void UTezClient::SendCustom(int32 Kind, const TArray<uint8>& Data)
{
	if (Client && FTezLibrary::IsLoaded())
	{
		FTezLibrary::Get().SendCustom(Client, static_cast<uint16>(Kind),
		                              Data.Num() > 0 ? Data.GetData() : nullptr,
		                              static_cast<size_t>(Data.Num()));
	}
}

int32 UTezClient::GetPlayers(TArray<FTezPlayer>& OutPlayers)
{
	OutPlayers.Reset();
	if (!Client || !FTezLibrary::IsLoaded())
	{
		return 0;
	}

	// Room capacity is server-defined; grow until a short fill. Start with a
	// generous cap so the common case needs a single call.
	constexpr int32 InitialCap = 256;
	TArray<::TezPlayer> Buffer;
	Buffer.SetNumUninitialized(InitialCap);
	int32 Count = FTezLibrary::Get().Players(Client, Buffer.GetData(), InitialCap);
	if (Count < 0)
	{
		return 0;
	}
	if (Count == InitialCap)
	{
		// Likely truncated — retry with a bigger buffer.
		constexpr int32 BigCap = 4096;
		Buffer.SetNumUninitialized(BigCap);
		Count = FTezLibrary::Get().Players(Client, Buffer.GetData(), BigCap);
		if (Count < 0)
		{
			return 0;
		}
		if (Count == BigCap)
		{
			UE_LOG(LogTezClient, Warning,
			       TEXT("GetPlayers hit the %d cap; increase the buffer."), BigCap);
		}
	}
	OutPlayers.Reserve(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		OutPlayers.Add(FTezPlayer(Buffer[i]));
	}
	return Count;
}

int32 UTezClient::PeerId() const
{
	if (Client && FTezLibrary::IsLoaded())
	{
		return static_cast<int32>(FTezLibrary::Get().PeerId(Client));
	}
	return 0;
}

ETezPhase UTezClient::State() const
{
	if (Client && FTezLibrary::IsLoaded())
	{
		return static_cast<ETezPhase>(FTezLibrary::Get().State(Client));
	}
	return ETezPhase::Disconnected;
}

void UTezClient::TickComponent(float DeltaTime, ELevelTick TickType,
                               FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	PollEvents();
}

void UTezClient::PollEvents()
{
	if (!Client || !FTezLibrary::IsLoaded())
	{
		return;
	}

	// One stack array per frame; PollCapacity events = 64 * 552 B ≈ 35 KB,
	// acceptable for a game-thread tick (not a hot inner loop).
	::TezEvent Raw[PollCapacity];
	const int32 Count = FTezLibrary::Get().PollEvents(Client, Raw, PollCapacity);
	if (Count < 0)
	{
		return;
	}

	::TezClient* const Source = Client; // a handler may reconnect below
	for (int32 i = 0; i < Count; ++i)
	{
		FTezEvent Ev = FTezEvent::FromAbi(Raw[i]);
		const TezClientLongTextFn LongText = FTezLibrary::Get().LongText;
		if (Raw[i].text_id != 0 && LongText && Client == Source)
		{
			ANSICHAR Full[2048]; // a text never exceeds one datagram
			const int32 Length = LongText(Client, Raw[i].text_id, Full, sizeof(Full));
			if (Length > 0 && Length < static_cast<int32>(sizeof(Full)))
			{
				Ev.Text = FString(UTF8_TO_TCHAR(Full));
			}
		}
		switch (Ev.Kind)
		{
		case ETezEventKind::Connected:
			OnConnected.Broadcast(Ev.Peer, Ev.Target);
			break;

		case ETezEventKind::RoomJoined:
			OnJoined.Broadcast(Ev.Room);
			break;

		case ETezEventKind::Redirected:
			// Informational only — the native driver follows the redirect.
			UE_LOG(LogTezClient, Log, TEXT("Tez redirect (auto-followed): %s"), *Ev.Text);
			OnRedirected.Broadcast(Ev.Text);
			break;

		case ETezEventKind::Disconnected:
			OnDisconnected.Broadcast(static_cast<ETezLeaveReason>(
				FMath::Clamp(Ev.Target, 0, 2)));
			break;

		case ETezEventKind::Reconnecting:
			OnReconnecting.Broadcast(Ev.Target);
			break;

		case ETezEventKind::Rtt:
			OnRtt.Broadcast(Ev.RttMicros);
			break;

		case ETezEventKind::Game:
			switch (Ev.Game)
			{
			case ETezGameSubkind::Joined:
				OnPeerJoined.Broadcast(Ev.Peer, Ev.Room);
				break;
			case ETezGameSubkind::Left:
				OnLeft.Broadcast(Ev.Peer, static_cast<ETezLeaveReason>(
					FMath::Clamp(Ev.Target, 0, 1)));
				break;
			case ETezGameSubkind::Action:
				OnAction.Broadcast(Ev.Peer, Ev.Kind16, Ev.Target);
				break;
			case ETezGameSubkind::Chat:
				OnChat.Broadcast(Ev.Peer, Ev.Text);
				break;
			case ETezGameSubkind::Custom:
				OnCustom.Broadcast(Ev.Peer, Ev.Kind16, Ev.Data, Ev.Data.Num());
				break;
			default:
				UE_LOG(LogTezClient, Warning, TEXT("Unknown game sub-kind %d ignored."),
				       static_cast<int32>(Ev.Game));
				break;
			}
			break;

		default:
			UE_LOG(LogTezClient, Warning, TEXT("Unknown event kind %d ignored."),
			       static_cast<int32>(Ev.Kind));
			break;
		}
	}
}
