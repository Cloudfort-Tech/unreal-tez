// Copyright Tez.

#include "TezLibrary.h"

#include "TezClient.h"

#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "Interfaces/IPluginManager.h"

void* FTezLibrary::DllHandle = nullptr;
TezAbiFunctions FTezLibrary::Functions = {};
bool FTezLibrary::bLoaded = false;
bool FTezLibrary::bAttempted = false;
FString FTezLibrary::LoadedPath;

FString FTezLibrary::GetLibraryFileName()
{
#if PLATFORM_WINDOWS
	return TEXT("tez_client.dll");
#elif PLATFORM_MAC
	return TEXT("libtez_client.dylib");
#else
	return TEXT("libtez_client.so");
#endif
}

FString FTezLibrary::GetPlatformSubdir()
{
#if PLATFORM_WINDOWS
	return TEXT("Win64");
#elif PLATFORM_MAC
	return TEXT("Mac");
#else
	return TEXT("Linux");
#endif
}

FString FTezLibrary::GetPluginBaseDir()
{
	if (const TSharedPtr<IPlugin> Plugin = IPluginManager::Get().FindPlugin(TEXT("TezClient")))
	{
		return Plugin->GetBaseDir();
	}
	// Fallback: conventional drop-in location inside a game project.
	return FPaths::ProjectPluginsDir() / TEXT("com.tez.client");
}

bool FTezLibrary::Initialize(FString* OutError)
{
	if (bLoaded)
	{
		return true;
	}
	bAttempted = true;

	const auto Fail = [&](const FString& Message)
	{
		if (DllHandle)
		{
			FPlatformProcess::FreeDllHandle(DllHandle);
			DllHandle = nullptr;
		}
		Functions = TezAbiFunctions{};
		UE_LOG(LogTezClient, Error, TEXT("Tez native library load failed: %s"), *Message);
		if (OutError)
		{
			*OutError = Message;
		}
		return false;
	};

	// 1) Developer override: full path in the TEZ_CLIENT_LIBRARY env var.
	FString Path = FPlatformProcess::GetEnvVariable(TEXT("TEZ_CLIENT_LIBRARY"));
	if (Path.IsEmpty())
	{
		// 2) <Plugin>/Binaries/<Platform>/<libname>
		Path = FPaths::Combine(GetPluginBaseDir(), TEXT("Binaries"),
		                       GetPlatformSubdir(), GetLibraryFileName());
	}

	const FString FriendlyPath = FPaths::ConvertRelativePathToFull(Path);
	if (!FPaths::FileExists(Path))
	{
		return Fail(FString::Printf(
			TEXT("Shared library not found at '%s'. Build it with "
			     "`cargo build --release -p tez-client-cdylib` in the Tez repo and copy "
			     "target/release/tez_client_cdylib.dll here renamed to '%s' "
			     "(or set TEZ_CLIENT_LIBRARY to its full path)."),
			*FriendlyPath, *GetLibraryFileName()));
	}

	void* Handle = FPlatformProcess::GetDllHandle(*Path);
	if (!Handle)
	{
		return Fail(FString::Printf(
			TEXT("Failed to load '%s' (missing dependency, or wrong architecture / "
			     "platform binary?)."),
			*FriendlyPath));
	}
	DllHandle = Handle; // from here on Fail() frees it

	// Resolve the 12 required exports into the function table. Names and order match
	// TEZ_ABI_EXPORT_NAMES in TezAbi.h one-for-one with TezAbiFunctions members.
	static const ANSICHAR* Names[12] = {
		"tez_client_connect",    "tez_client_destroy",     "tez_client_join_room",
		"tez_client_leave_room", "tez_client_send_input",  "tez_client_send_action",
		"tez_client_send_chat",  "tez_client_send_custom", "tez_client_poll_events",
		"tez_client_players",    "tez_client_peer_id",     "tez_client_state",
	};
	void** Slots[12] = {
		reinterpret_cast<void**>(&Functions.Connect),
		reinterpret_cast<void**>(&Functions.Destroy),
		reinterpret_cast<void**>(&Functions.JoinRoom),
		reinterpret_cast<void**>(&Functions.LeaveRoom),
		reinterpret_cast<void**>(&Functions.SendInput),
		reinterpret_cast<void**>(&Functions.SendAction),
		reinterpret_cast<void**>(&Functions.SendChat),
		reinterpret_cast<void**>(&Functions.SendCustom),
		reinterpret_cast<void**>(&Functions.PollEvents),
		reinterpret_cast<void**>(&Functions.Players),
		reinterpret_cast<void**>(&Functions.PeerId),
		reinterpret_cast<void**>(&Functions.State),
	};

	TArray<FString> Missing;
	for (int32 i = 0; i < 12; ++i)
	{
		*Slots[i] = ResolveSymbol(Handle, ANSI_TO_TCHAR(Names[i]), Missing);
	}

	if (Missing.Num() > 0)
	{
		return Fail(FString::Printf(
			TEXT("Loaded '%s' but %d required export(s) are missing: %s. "
			     "The native library is probably an outdated build — rebuild with "
			     "`cargo build --release -p tez-client-cdylib`."),
			*FriendlyPath, Missing.Num(), *FString::Join(Missing, TEXT(", "))));
	}

	// Optional: older libraries do not have it, and then cut long chat texts.
	TArray<FString> MissingOptional;
	*reinterpret_cast<void**>(&Functions.LongText) =
		ResolveSymbol(Handle, TEXT("tez_client_long_text"), MissingOptional);

	LoadedPath = FriendlyPath;
	bLoaded = true;

	UE_LOG(LogTezClient, Log, TEXT("Tez native library loaded from '%s' (long texts: %s)."),
	       *FriendlyPath, Functions.LongText ? TEXT("yes") : TEXT("no, older build"));
	return true;
}

bool FTezLibrary::IsLoaded()
{
	return bLoaded;
}

const TezAbiFunctions& FTezLibrary::Get()
{
	check(bLoaded);
	return Functions;
}

const FString& FTezLibrary::GetLoadedPath()
{
	return LoadedPath;
}

void FTezLibrary::Shutdown()
{
	if (DllHandle)
	{
		FPlatformProcess::FreeDllHandle(DllHandle);
		DllHandle = nullptr;
	}
	Functions = TezAbiFunctions{};
	bLoaded = false;
	bAttempted = false;
	LoadedPath.Reset();
}

void* FTezLibrary::ResolveSymbol(void* Handle, const TCHAR* Name, TArray<FString>& OutMissing)
{
	const FTCHARToUTF8 Utf8(Name);
	void* Sym = FPlatformProcess::GetSymbolAddress(Handle, Utf8.Get());
	if (!Sym)
	{
		OutMissing.Add(Name);
	}
	return Sym;
}
