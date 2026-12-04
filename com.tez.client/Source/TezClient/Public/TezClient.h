// Copyright Tez.

#pragma once

#include "Modules/ModuleManager.h"
#include "Logging/LogMacros.h"

/** Log category for the Tez realtime client plugin. */
DECLARE_LOG_CATEGORY_EXTERN(LogTezClient, Log, All);

/**
 * Module: loads nothing eagerly. FTezLibrary lazily resolves the native
 * tez_client shared library on first Connect() (or explicit Initialize).
 */
class FTezClientModule : public FDefaultModuleImpl
{
public:
	/** IModuleInterface implementation */
	virtual void StartupModule() override;
	virtual void ShutdownModule() override;
};
