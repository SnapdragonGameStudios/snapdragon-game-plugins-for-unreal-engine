// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause


using UnrealBuildTool;

public class SpeechRecognizerSample : ModuleRules
{
	public SpeechRecognizerSample(ReadOnlyTargetRules Target) : base(Target)
	{
		System.Environment.SetEnvironmentVariable("ENABLE_SGAI_VOICEAIASR_PROVIDER", "1");

		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput" });

		PrivateDependencyModuleNames.AddRange(
			new[]
			{
				"AudioCapture",
				"AudioCaptureCore",
				"AudioMixer",
				"Voice",
				"SGAISpeechRecognizer"
			}
		);
	}
}
