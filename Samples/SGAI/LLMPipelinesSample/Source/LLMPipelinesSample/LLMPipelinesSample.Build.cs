// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;

public class LLMPipelinesSample : ModuleRules
{
	public LLMPipelinesSample(ReadOnlyTargetRules Target) : base(Target)
	{
		// Opt-in signal read back by the plugin's own LLMPipelines.Build.cs, which skips compiling
		// each provider module unless its variable is "1". Any project consuming the plugin must
		// repeat these lines. Order-dependent: it works only because UBT constructs this module's
		// rules before resolving its LLMPipelines dependency.
		System.Environment.SetEnvironmentVariable("LLMP_ENABLE_GENIE_PROVIDER", "1");
		System.Environment.SetEnvironmentVariable("LLMP_ENABLE_VECTORDB_PROVIDER", "1");

		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[] {
			"Core",
			"CoreUObject",
			"Engine",
			"AIModule",
			"UMG",
			"Slate",
			"Json",
			"JsonUtilities",
			"LLMPipelines"
		});

		PrivateDependencyModuleNames.AddRange(new string[] { });

		if (Target.bBuildEditor)
		{
			PrivateDependencyModuleNames.Add("UnrealEd");
		}

		PublicIncludePaths.AddRange(new string[] {
			"LLMPipelinesSample"
		});
	}
}
