// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieLLMProviderModule.h"
#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "GenieLLMProviderModule"

DEFINE_LOG_CATEGORY(LogGenieLLMProvider);

#include "Framework/FrameworkUtils.h"
#include "GenieLogUtils.h"
#include "QAIRTPlatformUtils.h"

#ifndef USE_ANDROID_JNI
#define USE_ANDROID_JNI 0
#endif

#if USE_ANDROID_JNI
#include "Android/AndroidJavaEnv.h"
#endif // USE_ANDROID_JNI

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieLLMProviderModule"

namespace
{
namespace LibUtils
{
void Free(void *&Handle)
{
    if (Handle != nullptr)
    {
        FPlatformProcess::FreeDllHandle(Handle);
        Handle = nullptr;
    }
}

// Folder is pushed as a DLL search directory for the duration of the load so that the library's own
// dependencies (which sit alongside it, not on PATH) resolve.
void *Load(const FString &LibraryName, const FString &Folder)
{
    void *Handle = nullptr;

    FPlatformProcess::PushDllDirectory(*Folder);
    {
        const FString LibraryPath = FPaths::Combine(Folder, LibraryName);
        if (!LibraryPath.IsEmpty())
        {
            Handle = FPlatformProcess::GetDllHandle(*LibraryPath);
        }
        if (!Handle)
        {
            LLMP_LOG_WARNING("Failed to load lib from " + LLMPipelinesUE::ToStdString(LibraryPath));
        }
    }
    FPlatformProcess::PopDllDirectory(*Folder);

    return Handle;
}
} // namespace LibUtils

#if USE_ANDROID_JNI

#define ENV_VAR_ADSP "ADSP_LIBRARY_PATH"

namespace AndroidUtils
{
std::string GetAndroidNativeLibraryDir()
{
    // ** use the JNI to execute: `GameActivity.this.getApplication().getApplicationInfo().nativeLibraryDir` **

    JNIEnv *JEnv = AndroidJavaEnv::GetJavaEnv();
    jobject GameActivity = AndroidJavaEnv::GetGameActivityThis();
    jclass GameActivityClass = JEnv->GetObjectClass(GameActivity);

    jmethodID GetApplicationMethod =
        JEnv->GetMethodID(GameActivityClass, "getApplication", "()Landroid/app/Application;");
    jobject Application = JEnv->CallObjectMethod(GameActivity, GetApplicationMethod);
    if (Application == nullptr)
    {
        LLMP_LOG_ERROR("UNEXPECTED ERROR: null application");
        return "";
    }

    jclass ApplicationClass = JEnv->GetObjectClass(Application);
    jmethodID GetApplicationInfoMethod =
        JEnv->GetMethodID(ApplicationClass, "getApplicationInfo", "()Landroid/content/pm/ApplicationInfo;");
    jobject ApplicationInfo = JEnv->CallObjectMethod(Application, GetApplicationInfoMethod);
    if (ApplicationInfo == nullptr)
    {
        LLMP_LOG_ERROR("UNEXPECTED ERROR: null application info");
        return "";
    }

    jclass ApplicationInfoClass = JEnv->GetObjectClass(ApplicationInfo);
    jfieldID NativeLibraryDir = JEnv->GetFieldID(ApplicationInfoClass, "nativeLibraryDir", "Ljava/lang/String;");
    auto JavaString = (jstring)JEnv->GetObjectField(ApplicationInfo, NativeLibraryDir);
    if (JavaString == nullptr)
    {
        LLMP_LOG_ERROR("UNEXPECTED ERROR: null native lib dir string");
        return "";
    }

    const auto Chars = JEnv->GetStringUTFChars(JavaString, 0);
    std::string Result(Chars);
    JEnv->ReleaseStringUTFChars(JavaString, Chars);

    return Result;
}

void SetupEnvironmentForGenie()
{
    const std::string ADSPLibraryPath = GetAndroidNativeLibraryDir();
    if (ADSPLibraryPath.empty())
    {
        LLMP_LOG_ERROR("Native lib dir find failed - cannot setup environment for HTP execution");
        return;
    }

    LLMP_LOG_INFO(std::string("Setting ") + ENV_VAR_ADSP + " to " + ADSPLibraryPath);
    if (setenv(ENV_VAR_ADSP, ADSPLibraryPath.c_str(), 1) != 0)
    {
        LLMP_LOG_WARNING(std::string("Failed to set ") + ENV_VAR_ADSP + " - HTP execution will NOT be supported!");
    }
    else
    {
        LLMP_LOG_INFO(std::string("Set ") + ENV_VAR_ADSP + " successfully, getenv() returns: " + getenv(ENV_VAR_ADSP));
    }
}
} // namespace AndroidUtils

#endif // USE_ANDROID_JNI
} // namespace

void GenieLLMProviderModule::StartupModule()
{
    FModuleManager::Get().LoadModuleChecked("PromptFormatter");

    LLMPipelinesNative::registerLogSink(LLMP_LOG_CATEGORY_NAME, MAKE_UE_LOG_SINK(LogGenieLLMProvider));

#if USE_ANDROID_JNI
    AndroidUtils::SetupEnvironmentForGenie();
#endif // USE_ANDROID_JNI
#if PLATFORM_WINDOWS
    FString QNNDllDir = UQAIRTPlatformUtils::GetBinariesPath();
    // Keep QNN DLL directory on search path for the module's lifetime so sub-DLLs
    // loaded during model init (e.g. QNN backends) can be resolved.
    FPlatformProcess::PushDllDirectory(*QNNDllDir);
    m_libraryHandle = LibUtils::Load("Genie.dll", QNNDllDir);
#endif // PLATFORM_WINDOWS
}

void GenieLLMProviderModule::ShutdownModule()
{
    LibUtils::Free(m_libraryHandle);
#if PLATFORM_WINDOWS
    FPlatformProcess::PopDllDirectory(*UQAIRTPlatformUtils::GetBinariesPath());
#endif // PLATFORM_WINDOWS
}

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(GenieLLMProviderModule, GenieLLMProvider)
