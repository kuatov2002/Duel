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
			"GameplayTags",
			"DeveloperSettings",
			"EngineCameras",
			"CascadeRuntime",
			"AIModule",
			"MotionWarping",
			"Niagara",
			"StateTreeModule",
			"GameplayStateTreeModule",
			"UMG",
			"Slate",
			"BlendStack"
		});

		PublicIncludePaths.Add("Duel");
	}
}
