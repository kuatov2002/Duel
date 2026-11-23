// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;

public class Duel : ModuleRules
{
	public Duel(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"AIModule",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		PublicIncludePaths.AddRange(new string[] {
			"Duel",
			"Duel/Variant_Platforming",
			"Duel/Variant_Platforming/Animation",
			"Duel/Variant_Combat",
			"Duel/Variant_Combat/AI",
			"Duel/Variant_Combat/Animation",
			"Duel/Variant_Combat/Gameplay",
			"Duel/Variant_Combat/Interfaces",
			"Duel/Variant_Combat/UI",
			"Duel/Variant_SideScrolling",
			"Duel/Variant_SideScrolling/AI",
			"Duel/Variant_SideScrolling/Gameplay",
			"Duel/Variant_SideScrolling/Interfaces",
			"Duel/Variant_SideScrolling/UI"
		});

		// Uncomment if you are using Slate UI
		// PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });

		// Uncomment if you are using online features
		// PrivateDependencyModuleNames.Add("OnlineSubsystem");

		// To include OnlineSubsystemSteam, add it to the plugins section in your uproject file with the Enabled attribute set to true
	}
}
