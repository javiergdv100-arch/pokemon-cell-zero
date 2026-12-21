using UnrealBuildTool;
using System.Collections.Generic;

public class CellZeroEditorTarget : TargetRules
{
	public CellZeroEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_9;
		DisablePlugins.Add("Mutable");
		DisablePlugins.Add("MutableAgentSkills");
		ExtraModuleNames.Add("CellZero");
	}
}
