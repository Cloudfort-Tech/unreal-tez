// Copyright Tez.

#include "TezClient.h"

#include "Modules/ModuleManager.h"
#include "TezLibrary.h"

DEFINE_LOG_CATEGORY(LogTezClient);

#define LOCTEXT_NAMESPACE "FTezClientModule"

void FTezClientModule::StartupModule()
{
	// Lazy by design: the native library is loaded on demand by
	// FTezLibrary::Initialize() (first Connect), so a missing or stale
	// tez_client binary never blocks editor startup — it logs a clear
	// error only when the feature is actually used.
	UE_LOG(LogTezClient, Log, TEXT("TezClient module started (native library loads lazily)."));
}

void FTezClientModule::ShutdownModule()
{
	FTezLibrary::Shutdown();
	UE_LOG(LogTezClient, Log, TEXT("TezClient module shut down."));
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FTezClientModule, TezClient)
