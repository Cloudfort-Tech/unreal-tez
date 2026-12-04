// Copyright Tez. Realtime client plugin for Unreal Engine (target UE 5.3+).
//
// NOTE: This module has NO compile-time or link-time dependency on the Rust
// cdylib. The native library (tez_client.dll / libtez_client.so /
// libtez_client.dylib) is resolved at RUNTIME through FPlatformProcess in
// FTezLibrary, from this plugin's Binaries/<Platform>/ folder.

using UnrealBuildTool;

public class TezClient : ModuleRules
{
	public TezClient(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"Projects" // IPluginManager -> resolve Binaries relative to plugin BaseDir
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
		});
	}
}
