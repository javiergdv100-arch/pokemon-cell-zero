using UnrealBuildTool;
using System.Collections.Generic;

public class CellZeroTarget : TargetRules
{
	public CellZeroTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		DisablePlugins.Add("Mutable");
		DisablePlugins.Add("MutableAgentSkills");
		ExtraModuleNames.Add("CellZero");
	}
}
