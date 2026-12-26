using UnrealBuildTool;

/// Automation tests. Editor-only so test code can never reach a shipped client.
public class FPSgameTests : ModuleRules
{
	public FPSgameTests(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"GameplayTags",
			"PhysicsCore",
			"InputCore",
			"EnhancedInput",
			"DeveloperSettings",
			"AIModule",
			"NavigationSystem",
			"Niagara",
			"UMG",
			"Slate",
			"SlateCore",
			"FPSgame",
			"FPSgameUI"
		});
	}
}
