// Copyright Tez. Realtime client plugin for Unreal Engine (target UE 5.3+).
//
// NOTE: This module has NO compile-time or link-time dependency on the Rust
// cdylib. The native library (tez_client.dll / libtez_client.so /
// libtez_client.dylib) is resolved at RUNTIME through FPlatformProcess in
// FTezLibrary, from this plugin's Binaries/<Platform>/ folder.

using System.IO;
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

		// Nothing links against the native library, so packaging has to be told
		// to ship it; without this a packaged game cannot find it.
		string Library = null;
		if (Target.Platform == UnrealTargetPlatform.Win64)
		{
			Library = "Win64/tez_client.dll";
		}
		else if (Target.Platform == UnrealTargetPlatform.Linux)
		{
			Library = "Linux/libtez_client.so";
		}
		else if (Target.Platform == UnrealTargetPlatform.Mac)
		{
			Library = "Mac/libtez_client.dylib";
		}
		if (Library != null && File.Exists(Path.Combine(PluginDirectory, "Binaries", Library)))
		{
			RuntimeDependencies.Add("$(PluginDir)/Binaries/" + Library);
		}
	}
}
