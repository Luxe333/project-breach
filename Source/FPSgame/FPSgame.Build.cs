using UnrealBuildTool;

/// Gameplay runtime module. Contains every server-authoritative system and no widget code.
public class FPSgame : ModuleRules
{
	public FPSgame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NetCore",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"DeveloperSettings",
			"PhysicsCore",
			"AIModule",
			"NavigationSystem",
			"Niagara"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"GameplayTasks",
			"AnimationCore",
			"Json",
			"JsonUtilities",
			"RHI",
			"RenderCore",
			"AudioMixer"
		});

		// Feature folders are the include root, e.g. #include "Weapons/TacFirearm.h".
		PublicIncludePaths.Add(ModuleDirectory);
	}
}
