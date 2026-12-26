// Project Breach. Dedicated server target.
//
// NOTE: Epic's launcher ("installed") engine builds do not ship server libraries, so this target only compiles
// against a source build of UE 5.9. The gameplay code itself is exercised as a dedicated server by running the
// editor executable with -server (see ARCHITECTURE.md, "Running a dedicated server").

using UnrealBuildTool;

public class FPSgameServerTarget : TargetRules
{
	public FPSgameServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		// The UI module is deliberately absent: the server must never depend on presentation code.
		ExtraModuleNames.Add("FPSgame");
	}
}
