// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Dominonline : ModuleRules
{
	public Dominonline(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
	
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput", "UMG" });

		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore", "RHI", "RenderCore", "HTTP", "Json", "WebSockets", "PacketHandler", "DominonlineTransport", "SSL", "Sockets", "ApplicationCore", "MoviePlayer", "Media", "MediaAssets" });
		if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd"); // Editor-only PIE interaction regression.
		if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("HTTPServer"); // Editor-only local server for the venue download test.
		AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenSSL");
		if (Target.Platform == UnrealTargetPlatform.Win64) PublicSystemLibraries.Add("Crypt32.lib");
		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PrivateDependencyModuleNames.Add("Launch");
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DominonlineAccount_Android.xml"));
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DominonlineBrand_Android.xml"));
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DominonlineNetwork_Android.xml"));
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DominonlineAds_Android.xml"));
			AdditionalPropertiesForReceipt.Add("AndroidPlugin", System.IO.Path.Combine(ModuleDirectory, "DominoFirebase_Android.xml"));
		}

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
		
		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
