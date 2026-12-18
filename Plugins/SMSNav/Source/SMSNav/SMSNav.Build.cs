using UnrealBuildTool;

public class SMSNav : ModuleRules
{
	public SMSNav(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"NavigationSystem",
			"DeveloperSettings",
			"AIModule",
			"StateTreeModule",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Navmesh",
		});

		PublicIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Public"),
		});

		PrivateIncludePaths.AddRange(new string[]
		{
			System.IO.Path.Combine(ModuleDirectory, "Private"),
		});
	}
}
