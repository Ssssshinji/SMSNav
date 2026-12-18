// Copyright NavProject. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

public class SMSNavDemoEditorTarget : TargetRules
{
	public SMSNavDemoEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;

		ExtraModuleNames.Add("SMSNavDemo");
	}
}
