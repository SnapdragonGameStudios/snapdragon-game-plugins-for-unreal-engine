// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using System.Collections.Generic;
using System.IO;
using UnrealBuildTool;

public class VoiceAIASRLib : ModuleRules
{
    public VoiceAIASRLib(ReadOnlyTargetRules Target) : base(Target)
    {
        Type = ModuleType.External;
        bUseRTTI = true;
        bEnableExceptions = true;
        bUseUnity = false;

        PrivateDependencyModuleNames.AddRange(new[] { "QAIRT" });

        // Add any include paths for the plugin
        PublicIncludePaths.Add(Path.Combine(ModuleDirectory, "inc"));

        var libs = new List<string> { "WhisperComponent.lib" };

        var libsToPackage = new List<string> { "dnnvad.dll", "WhisperComponent.dll", "WhisperComponent.winmd",
                                               "WhisperLib.dll", "WhisperProjection.dll" };

        var modelsToPackage = new List<string> { "models/vocab.bin", "models/decoder.bin", "models/encoder.bin" };

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PluginInfo QairtPluginInfo = Plugins.GetPlugin("QAIRT");
            string QairtLibDir =
                Path.Combine(QairtPluginInfo.Directory.FullName, "Source\\ThirdParty\\qairt\\lib\\arm64x-windows-msvc");
            string thisLibDir = Path.Combine(ModuleDirectory, "lib\\windows\\ARM64X");

            System.Console.WriteLine("QAIRT lIB Directory = " + QairtLibDir);

            // Whisper Libs need to be copied to QAIRT Lib Dir as WhisperLib loads
            // QAIRT from the same folder as WhisperLib.dll
            foreach (string SourceFile in libsToPackage)
            {
                string SrcFilePath = Path.Combine(thisLibDir, SourceFile);
                string DestFilePath = Path.Combine(QairtLibDir, SourceFile);

                System.Console.WriteLine("Copying " + SourceFile + " to " + DestFilePath);
                File.Copy(SrcFilePath, DestFilePath, true);
                RuntimeDependencies.Add(DestFilePath);
            }

            // QnnCpu copied to binary location
            RuntimeDependencies.Add(Path.Combine("$(BinaryOutputDir)", "QnnCpu.dll"),
                                    Path.Combine(QairtLibDir, "QnnCpu.dll"));

            PublicDelayLoadDLLs.Add("WhisperComponent.dll");
            PackageFiles(modelsToPackage);

            if (Target.WindowsPlatform.Architecture == UnrealArch.X64)
            {
                LinkLibs(libs, "lib\\windows\\x64");
                RuntimeDependencies.Add(Path.Combine(ModuleDirectory, "assets\\arm64ec_win\\nnvad_model.dll"));
            }
            else
            {
                LinkLibs(libs, "lib\\windows\\ARM64X");
                RuntimeDependencies.Add(Path.Combine(ModuleDirectory, "assets\\arm64_win\\nnvad_model.dll"));
            }
        }

        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "AndroidPackaging.xml"));
        }
    }

    private void PackageFiles(List<string> libs)
    {
        foreach (var item in libs)
            RuntimeDependencies.Add(Path.Combine(ModuleDirectory, item), StagedFileType.NonUFS);
    }

    private void PackageLibs(List<string> libs, string platformId)
    {
        foreach (var item in libs)
            RuntimeDependencies.Add(Path.Combine(ModuleDirectory, platformId, item));
    }

    private void LinkLibs(List<string> libs, string platformId)
    {
        foreach (var item in libs)
            PublicAdditionalLibraries.Add(Path.Combine(ModuleDirectory, platformId, item));
    }
}
