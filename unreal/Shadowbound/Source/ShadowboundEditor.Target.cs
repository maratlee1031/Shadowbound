using UnrealBuildTool;

public class ShadowboundEditorTarget : TargetRules
{
	public ShadowboundEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "Shadowbound" });
	}
}
