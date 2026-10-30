// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;

public class SpeechRecognizerSampleTarget : TargetRules
{
    public SpeechRecognizerSampleTarget(TargetInfo Target) : base(Target)
    {
        Type = TargetType.Game;

        System.Environment.SetEnvironmentVariable("ENABLE_SGAI_VOICEAIASR_PROVIDER", "1");

        DefaultBuildSettings = BuildSettingsVersion.Latest;
        bOverrideBuildEnvironment = true;
        StaticAllocator = StaticAllocatorType.Ansi;
        ExtraModuleNames.Add("SpeechRecognizerSample");
    }
}
