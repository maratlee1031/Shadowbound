using UnrealBuildTool;

public class ShadowboundTarget : TargetRules
{
	public ShadowboundTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "Shadowbound" });
	}
}
