using UnrealBuildTool;

public class AscendantEditorTarget : TargetRules
{
	public AscendantEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "AscendantGame", "BattleCore" });
	}
}
