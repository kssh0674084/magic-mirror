using UnrealBuildTool;

public class JoyMirror : ModuleRules
{
	public JoyMirror(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"UMG",
			"Slate",
			"SlateCore",
			"WebSockets",
			"HTTP",
			"ImageWrapper",
			"RenderCore",
			"RHI",
			"Json",
			"JsonUtilities",
			"Projects",
			"HeadMountedDisplay",
			"XRBase",
			"PICOOpenXRHMD"
		});

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			PublicDependencyModuleNames.Add("AndroidPermission");
		}
	}
}
