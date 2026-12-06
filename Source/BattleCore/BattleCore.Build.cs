using UnrealBuildTool;

public class BattleCore : ModuleRules
{
	public BattleCore(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		bWarningsAsErrors = true;
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
