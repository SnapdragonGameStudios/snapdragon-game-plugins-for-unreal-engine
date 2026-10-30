// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "ISGAITextToSpeechModuleInterface.h"
#include "Misc/ConfigCacheIni.h"
#include "TextToSpeechEngine.h"

TUniquePtr<ISGAITextToSpeech> UTextToSpeechEngine::GetTextToSpeechInstance()
{
    ISGAITextToSpeechModuleInterface *recognizerModule = nullptr;

    // Load ASR module from [SGAISpeechRecognizerProvider] INI config if available
    FString ModuleName;
    if (GConfig && GConfig->GetString(TEXT("SGAITextToSpeechProvider"), TEXT("Module"), ModuleName, GEngineIni) &&
        !ModuleName.IsEmpty())
    {
        UE_LOG(LogSGAITextToSpeech, Log, TEXT("Loading TTS module: %s"), *ModuleName);
        recognizerModule =
            static_cast<ISGAITextToSpeechModuleInterface *>(FModuleManager::Get().LoadModule(*ModuleName));

        if (recognizerModule == nullptr)
        {
            UE_LOG(LogSGAITextToSpeech, Error, TEXT("Failed to load TTS module: %s"), *ModuleName);
        }
    }

#if PLATFORM_ANDROID
    recognizerModule = (ISGAITextToSpeechModuleInterface *)(FModuleManager::Get().LoadModule("VoiceAITTS"));
#endif

    if (recognizerModule != nullptr)
    {
        return recognizerModule->GetTTS();
    }

    return nullptr;
}
