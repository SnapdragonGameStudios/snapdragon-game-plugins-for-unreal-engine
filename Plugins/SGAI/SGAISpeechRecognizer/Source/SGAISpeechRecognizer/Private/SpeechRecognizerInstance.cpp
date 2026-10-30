// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAISpeechRecognizer.h"
#if PLATFORM_WINDOWS
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <wow64apiset.h>
#endif
#include "ISGAISpeechRecognizerModuleInterface.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
namespace PlatformUtils
{

//
//
bool IsARM64Host()
{
    bool bIsNativeMachineArm64 = false;
#if PLATFORM_WINDOWS
    USHORT process, nativeMachineArch;

#if (_WIN32_WINNT >= 0x0A00)
    if (IsWow64Process2(GetCurrentProcess(), &process, &nativeMachineArch))
    {
        bIsNativeMachineArm64 = (nativeMachineArch == IMAGE_FILE_MACHINE_ARM64);
    }
#else
    HINSTANCE wow64apiset = LoadLibrary(TEXT("kernel32.dll"));
    if (wow64apiset != nullptr)
    {
        using ISWOW64PROCESS2FUNCPTR = BOOL (*)(HANDLE, USHORT *, USHORT *);
        ISWOW64PROCESS2FUNCPTR ptr =
            reinterpret_cast<ISWOW64PROCESS2FUNCPTR>(GetProcAddress(wow64apiset, "IsWow64Process2"));
        if (ptr != nullptr && ptr(GetCurrentProcess(), &process, &nativeMachineArch))
        {
            bIsNativeMachineArm64 = (nativeMachineArch == IMAGE_FILE_MACHINE_ARM64);
        }
        FreeLibrary(wow64apiset);
    }
#endif

#elif PLATFORM_ANDROID
    bIsNativeMachineArm64 = true;
#endif

    return bIsNativeMachineArm64;
}
} // namespace PlatformUtils
} // namespace

//
//
TUniquePtr<ISGAISpeechRecognizer> USGAISpeechRecognizer::GetSpeechRecognizerInstance()
{
    ISGAISpeechRecognizerModuleInterface *recognizerModule = nullptr;

    // Load ASR module from [SGAISpeechRecognizerProvider] INI config if available
    FString ModuleName;
    if (GConfig && GConfig->GetString(TEXT("SGAISpeechRecognizerProvider"), TEXT("Module"), ModuleName, GEngineIni) &&
        !ModuleName.IsEmpty())
    {
        UE_LOG(LogSpeechRecognizer, Log, TEXT("Loading ASR module: %s"), *ModuleName);
        recognizerModule =
            static_cast<ISGAISpeechRecognizerModuleInterface *>(FModuleManager::Get().LoadModule(*ModuleName));

        if (recognizerModule == nullptr)
        {
            UE_LOG(LogSpeechRecognizer, Error, TEXT("Failed to load ASR module: %s"), *ModuleName);
        }
    }
    else
    {
#if PLATFORM_WINDOWS
        if (PlatformUtils::IsARM64Host())
        {
            recognizerModule = static_cast<ISGAISpeechRecognizerModuleInterface *>(
                FModuleManager::Get().LoadModule("VoiceAISpeechRecognizerWindows"));
        }
#elif PLATFORM_ANDROID
        recognizerModule = (ISGAISpeechRecognizerModuleInterface *)(FModuleManager::Get().LoadModule(
            "VoiceAISpeechRecognizerAndroid"));
#endif
    }

    if (recognizerModule != nullptr)
    {
        return recognizerModule->GetSpeechRecognizer();
    }

    return nullptr;
}
