// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using System;
using System.IO;
using UnrealBuildTool;

public class GenieLib : ModuleRules
{
    public GenieLib(ReadOnlyTargetRules Target) : base(Target)
    {
        Type = ModuleType.External;
        bUseRTTI = true;
        bEnableExceptions = true;

        PluginInfo pi = Plugins.GetPlugin("QAIRT");
        string QAIRTDir = pi.Directory.FullName;
        string QAIRTIncDir = Path.Combine(QAIRTDir, "Source/ThirdParty/qairt/inc");
        string QAIRTLibDir = Path.Combine(QAIRTDir, "Source/ThirdParty/qairt/lib");

        // Add any include paths for the plugin
        PublicIncludePaths.Add(QAIRTIncDir);

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            // platform folder to load Genie import lib (and its dependents) from
            string importLibPlatform;
            // platform folder to add Genie DLL (and dependent DLLs) as runtime deps
            string dllPlatform;

            if (Target.WindowsPlatform.Architecture == UnrealArch.Arm64)
            {
                importLibPlatform = dllPlatform = "aarch64-windows-msvc";
            }
            else if (Target.WindowsPlatform.Architecture == UnrealArch.Arm64ec)
            {
                importLibPlatform = dllPlatform = "arm64x-windows-msvc";
            }
            else
            {
                // Running x64 binaries on ARM64: we need the x86_64 Genie.dll from QAIRT SDK,
                // but its dependent DLLs are to be taken from arm64x.
                importLibPlatform = "x86_64-windows-msvc";
                dllPlatform = "arm64x-windows-msvc";

                // Copy the x86_64 Genie.dll alongside all the arm64x dependents.
                // RuntimeDependencies' own copy is skipped by UBT if source/dest timestamps already
                // look up to date (seen after an SDK re-download), silently leaving the SDK's native
                // arm64x Genie.dll in place instead of the required x64 copy. Copy it ourselves instead.
                string RequiredGenieDllPath = Path.Combine(QAIRTLibDir, dllPlatform, "Genie.dll");
                string SourceGenieDllPath = Path.Combine(QAIRTLibDir, importLibPlatform, "Genie.dll");
                File.Copy(SourceGenieDllPath, RequiredGenieDllPath, true /* = overwrite */);
                System.Console.WriteLine("GenieLib: forced copy of source Genie.dll to required DLL dir (" +
                                         SourceGenieDllPath + " -> " + RequiredGenieDllPath + ")");
            }

            // Add the import library
            PublicAdditionalLibraries.Add(Path.Combine(QAIRTLibDir, importLibPlatform, "Genie.lib"));
            // Delay-load the DLL, so we can load it from the right place first
            PublicDelayLoadDLLs.Add("Genie.dll");
            // Ensure that the DLL is staged along with the executable
            RuntimeDependencies.Add(Path.Combine(QAIRTLibDir, dllPlatform, "Genie.dll"));
        }
        else if (Target.Platform == UnrealTargetPlatform.Android)
        {
            PublicAdditionalLibraries.Add(Path.Combine(QAIRTLibDir, "aarch64-android", "libGenie.so"));
            AdditionalPropertiesForReceipt.Add("AndroidPlugin",
                                               Path.Combine(QAIRTDir, "Source", "QAIRT", "AndroidPackaging_Genie.xml"));
        }
    }
}
