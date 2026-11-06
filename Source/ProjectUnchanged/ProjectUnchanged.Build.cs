// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ProjectUnchanged : ModuleRules
{
	public ProjectUnchanged(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput", "AnimGraphRuntime",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"SlateCore"
		});

		// local LLM for the notebook talks to a localhost server (Ollama in development)
		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json" });

		// autoplay records the clip's audio
		PrivateDependencyModuleNames.Add("AudioMixer");

		PublicIncludePaths.AddRange(new string[] {
			"ProjectUnchanged",
			"ProjectUnchanged/Variant_Horror",
			"ProjectUnchanged/Variant_Horror/UI",
			"ProjectUnchanged/Variant_Shooter",
			"ProjectUnchanged/Variant_Shooter/AI",
			"ProjectUnchanged/Variant_Shooter/UI",
			"ProjectUnchanged/Variant_Shooter/Weapons",
			"ProjectUnchanged/Unchanged"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
