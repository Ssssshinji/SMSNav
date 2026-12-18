// Copyright NavProject. All Rights Reserved.

using UnrealBuildTool;

public class SMSNavDemo : ModuleRules
{
	public SMSNavDemo(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"AIModule",
			"NavigationSystem",
			"SMSNav",
		});

		// Detour types (dtNavMesh) used by the tile check.
		PrivateDependencyModuleNames.Add("Navmesh");
	}
}
