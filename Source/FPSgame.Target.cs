// Project Breach. Standalone game target (client and listen server).

using UnrealBuildTool;

public class FPSgameTarget : TargetRules
{
	public FPSgameTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "FPSgame", "FPSgameUI" });
	}
}
