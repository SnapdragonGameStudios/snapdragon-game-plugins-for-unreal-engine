// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "PathUtils.h"
#include "CoreMinimal.h"
#include "Interfaces/IPluginManager.h"
#include "QAIRTPlatformUtils.h"

namespace VoiceAIASR
{
FString GetPluginBaseDir()
{
    return FPaths::ConvertRelativePathToFull(*(IPluginManager::Get().FindPlugin("SGAISpeechRecognizer")->GetBaseDir()));
}

FString GetAssetsPath()
{
    FString platform_sub_dir;
#if PLATFORM_WINDOWS
#if defined(_M_ARM64)
    platform_sub_dir = "arm64_win";
#else
    platform_sub_dir = "arm64ec_win";
#endif
#endif

    return FPaths::Combine(GetPluginBaseDir(), "Source/VoiceAIASR/ThirdParty/VoiceAIASRLib/assets", *platform_sub_dir);
}
} // namespace VoiceAIASR
