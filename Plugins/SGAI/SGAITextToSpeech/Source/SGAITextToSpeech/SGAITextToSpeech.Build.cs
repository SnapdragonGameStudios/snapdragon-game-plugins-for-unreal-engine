// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;

public class SGAITextToSpeech : ModuleRules
{
    public SGAITextToSpeech(ReadOnlyTargetRules Target) : base(Target)
    {
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine" });

        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            PrivateDependencyModuleNames.AddRange(new string[] { "Launch" });
            if (Plugins.GetPlugin("QAIRT") == null)
            {
                System.Console.WriteLine("QAIRT Plugin Missing. VoiceAITTS will not be compiled!");
            }
            else
            {
                DynamicallyLoadedModuleNames.AddRange(new[] { "VoiceAITTS" });
            }
        }
    }
}
