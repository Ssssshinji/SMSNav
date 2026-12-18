// Copyright NavProject. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class SMSNavDemoTarget : TargetRules
{
	public SMSNavDemoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.Add("SMSNavDemo");
	}
}
