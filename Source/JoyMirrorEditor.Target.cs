using UnrealBuildTool;
using System.Collections.Generic;

public class JoyMirrorEditorTarget : TargetRules
{
	public JoyMirrorEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("JoyMirror");
	}
}
