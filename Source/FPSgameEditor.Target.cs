// Project Breach. Editor target. Also used to run dedicated server processes (-server) on a launcher engine.

using UnrealBuildTool;

public class FPSgameEditorTarget : TargetRules
{
	public FPSgameEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		ExtraModuleNames.AddRange(new string[] { "FPSgame", "FPSgameUI", "FPSgameTests" });
	}
}
