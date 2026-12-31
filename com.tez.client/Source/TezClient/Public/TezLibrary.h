// Copyright Tez.

#pragma once

#include "CoreMinimal.h"
#include "TezAbi.h"

/**
 * Runtime loader for the native Tez client library.
 *
 * Resolution order:
 *   1. Optional override env var TEZ_CLIENT_LIBRARY (full path to the
 *      shared library — useful during development).
 *   2. <ThisPlugin>/Binaries/<Platform>/<libname>, where Platform is
 *      Win64 | Linux | Mac and libname is tez_client.dll |
 *      libtez_client.so | libtez_client.dylib.
 *
 * There is no link-time dependency on the Rust cdylib; the 12 exported
 * symbols are resolved into a TezAbiFunctions table via GetSymbolAddress.
 */
class TEZCLIENT_API FTezLibrary
{
public:
	/**
	 * Load the library and resolve all 12 symbols. Idempotent; safe to call
	 * from any thread after module startup. Returns true when the table is
	 * ready. On failure logs (and optionally returns) a descriptive reason.
	 */
	static bool Initialize(FString* OutError = nullptr);

	/** True once Initialize() succeeded (symbols resolved). */
	static bool IsLoaded();

	/** Resolved function table. Only valid when IsLoaded(); never null-check
	 *  individual members after a successful Initialize, except LongText. */
	static const TezAbiFunctions& Get();

	/** Full path the library was loaded from (for diagnostics). */
	static const FString& GetLoadedPath();

	/** Unload the library. Call only at module shutdown; any live native
	 *  handles must have been destroyed (via tez_client_destroy) first. */
	static void Shutdown();

private:
	/** Name of the shared library file per platform. */
	static FString GetLibraryFileName();

	/** Platform subfolder under Binaries (Win64 / Linux / Mac). */
	static FString GetPlatformSubdir();

	/** Directory of this plugin (from IPluginManager), or empty. */
	static FString GetPluginBaseDir();

	/** Try to bind one export; on miss appends to OutMissing. */
	static void* ResolveSymbol(void* Handle, const TCHAR* Name, TArray<FString>& OutMissing);

	static void*               DllHandle;
	static TezAbiFunctions     Functions;
	static bool                bLoaded;
	static bool                bAttempted;
	static FString             LoadedPath;
};
