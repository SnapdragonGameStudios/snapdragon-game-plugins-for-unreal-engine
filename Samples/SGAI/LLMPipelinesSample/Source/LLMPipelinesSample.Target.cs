// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;
using System.Collections.Generic;

public class LLMPipelinesSampleTarget : TargetRules
{
	public LLMPipelinesSampleTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("LLMPipelinesSample");

		if (Target.Platform == UnrealTargetPlatform.Android)
		{
			// force UE to use standard C allocator to prevent allocator mismatch / MTE crashes.
			// The override is required because a non-default allocator changes the build
			// environment, which UBT otherwise rejects as incompatible with the shared one.
			bOverrideBuildEnvironment = true;
			StaticAllocator = StaticAllocatorType.Ansi;
		}
    }
}
