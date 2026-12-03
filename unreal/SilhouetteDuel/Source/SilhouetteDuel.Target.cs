using UnrealBuildTool;

public class SilhouetteDuelTarget : TargetRules
{
	public SilhouetteDuelTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SilhouetteDuel" });
	}
}
