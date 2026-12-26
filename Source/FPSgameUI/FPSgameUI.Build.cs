using UnrealBuildTool;

/// Presentation module: HUD, menus and settings screens. Depends on gameplay, never the other way round.
public class FPSgameUI : ModuleRules
{
	public FPSgameUI(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"DeveloperSettings",
			"GameplayTags",
			"UMG",
			"Slate",
			"SlateCore",
			"FPSgame"
		});

		PublicIncludePaths.Add(ModuleDirectory);
	}
}
