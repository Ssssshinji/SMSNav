using UnrealBuildTool;

public class SMSNavEditor : ModuleRules
{
	public SMSNavEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NavigationSystem",
			"UnrealEd",
			"EditorSubsystem",
			"SMSNav",
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Private"),
		});
	}
}
