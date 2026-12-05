// Copyright Epic Games, Inc. All Rights Reserved.

using UnrealBuildTool;
using System.Collections.Generic;

/** The dedicated server (Phase 4). Building it needs an engine built from source; the Launcher engine can't. */
public class TideboundServerTarget : TargetRules
{
	public TideboundServerTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Server;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("Tidebound");
	}
}
