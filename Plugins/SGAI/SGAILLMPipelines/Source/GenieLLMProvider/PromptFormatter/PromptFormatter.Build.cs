// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

using UnrealBuildTool;
using System.IO;

public class PromptFormatter : ModuleRules
{
    public PromptFormatter(ReadOnlyTargetRules Target) : base(Target)
    {
        // minja needs RTTI and reports template errors by throwing - hence this separate module, so the
        // relaxed settings (and the warning suppressions below, which cover minja's headers) stay contained.
        bUseRTTI = true;
        bEnableExceptions = true;
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new[] { "Core" });

        PublicSystemIncludePaths.AddRange(new string[] {
            Path.Combine(ModuleDirectory, "../../ThirdParty/json/include"),
            Path.Combine(ModuleDirectory, "../ThirdParty/minja/include"),
        });

        PublicDefinitions.Add("_CRT_SECURE_NO_WARNINGS");
        CppCompileWarningSettings.ShadowVariableWarningLevel = WarningLevel.Off;
        CppCompileWarningSettings.UnusedParameterWarningLevel = WarningLevel.Off;
        CppCompileWarningSettings.UnusedWarningLevel = WarningLevel.Off;
        CppCompileWarningSettings.UndefinedIdentifierWarningLevel = WarningLevel.Off;
    }
}
