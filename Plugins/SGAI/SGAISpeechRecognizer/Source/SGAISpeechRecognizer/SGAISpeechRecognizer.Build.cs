// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;

public class SGAISpeechRecognizer : ModuleRules
{
    public SGAISpeechRecognizer(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });

        PrivateDependencyModuleNames.AddRange(
            new[] { "Projects", "AudioCapture", "AudioCaptureCore", "AudioMixer", "Voice" });

        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            PrivateDependencyModuleNames.Add("GoogleOboe");
            PrivateIncludePathModuleNames.Add("GoogleOboe");
            AddEngineThirdPartyPrivateStaticDependencies(Target, "GoogleOboe");
        }

        string ModuleName = string.Empty;
        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            ModuleName = "VoiceAISpeechRecognizerAndroid";
        }
        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            ModuleName = "VoiceAISpeechRecognizerWindows";
        }

        bool bVoiceAIASREnabled = System.Environment.GetEnvironmentVariable("ENABLE_SGAI_VOICEAIASR_PROVIDER") == "1";
        bool bQAIRTAvailable = Plugins.GetPlugin("QAIRT") != null;

        if (bVoiceAIASREnabled && bQAIRTAvailable && !string.IsNullOrEmpty(ModuleName))
        {
            DynamicallyLoadedModuleNames.Add(ModuleName);
        }
        else if (!bVoiceAIASREnabled)
        {
            System.Console.WriteLine("ENABLE_SGAI_VOICEAIASR_PROVIDER not set to 1. " + ModuleName + " will not be compiled!");
        }
        else if (!bQAIRTAvailable)
        {
            System.Console.WriteLine("QAIRT Plugin Missing. " + ModuleName + " will not be compiled!");
        }
        else
        {
            System.Console.WriteLine("Unsupported platform. " + ModuleName + " will not be compiled!");
        }
    }
}
