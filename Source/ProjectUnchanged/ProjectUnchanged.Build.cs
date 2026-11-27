// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class ProjectUnchanged : ModuleRules
{
	public ProjectUnchanged(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		// file-scope names in anonymous namespaces (Text, Door203) collide when sources are merged
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput", "AnimGraphRuntime",
			"UMG",
			"Slate",
			"SlateCore"
		});

		// local LLM for the notebook talks to a localhost server (Ollama in development)
		PrivateDependencyModuleNames.AddRange(new string[] { "HTTP", "Json" });

		// autoplay records the clip's audio
		PrivateDependencyModuleNames.Add("AudioMixer");

		// a flooded floor's water is a fine net of vertices built when the floor is, so the material can move the surface itself
		PrivateDependencyModuleNames.Add("ProceduralMeshComponent");

		// dust in the air on the dusty floors is a Niagara system; the editor builds that asset from an engine template
		// (UnchangedEditorTools, called from Tools/fx/make_floor_dust.py)
		PrivateDependencyModuleNames.Add("Niagara");
		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.AddRange(new string[] { "NiagaraEditor", "UnrealEd" });
		}

		PublicIncludePaths.AddRange(new string[] {
			"ProjectUnchanged",
			"ProjectUnchanged/Unchanged"
		});
	}
}
