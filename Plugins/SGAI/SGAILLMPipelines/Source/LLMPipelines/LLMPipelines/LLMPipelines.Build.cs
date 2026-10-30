// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;
using System.IO;

public class LLMPipelines : ModuleRules
{
    public LLMPipelines(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "Json", "JsonUtilities" });

        PublicSystemIncludePaths.AddRange(new string[] {
            Path.Combine(ModuleDirectory, "../../ThirdParty/json/include"),
        });

        if (System.Environment.GetEnvironmentVariable("LLMP_ENABLE_GENIE_PROVIDER") == "1")
        {
            if (Plugins.GetPlugin("QAIRT") == null)
            {
                System.Console.WriteLine("QAIRT Plugin Missing. GenieLLMProvider will not be compiled!");
            }
            else
            {
                DynamicallyLoadedModuleNames.Add("GenieLLMProvider");
            }
        }
        else
        {
            System.Console.WriteLine("LLMP_ENABLE_GENIE_PROVIDER not set. GenieLLMProvider will not be compiled!");
        }

        if (System.Environment.GetEnvironmentVariable("LLMP_ENABLE_VECTORDB_PROVIDER") == "1")
        {
            DynamicallyLoadedModuleNames.Add("VectorDBProvider");
        }
        else
        {
            System.Console.WriteLine("LLMP_ENABLE_VECTORDB_PROVIDER not set. VectorDBProvider will not be compiled!");
        }
    }
}
