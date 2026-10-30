// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Async/Async.h"
#include "CoreMinimal.h"

#include "Framework/LLMPipelinesTypes.h"
#include "LLMPipelinesNative/Utils.h"

#include <map>
#include <string>
#include <vector>

// Builds a native-layer log sink that forwards into UELogCategory. Native Info/Verbose are deliberately demoted to UE
// Verbose/VeryVerbose so that routine provider chatter stays out of the default log.
#define MAKE_UE_LOG_SINK(UELogCategory)                                                                                \
    [](LLMPipelinesNative::ELogLevel level, std::string_view message, std::string_view /*CategoryName*/,               \
       std::string_view context, std::string_view caller) {                                                            \
        /* in the format string, use UTF decoding for the message alone (it could contain emoji etc.); */              \
        /* caller/context are code-supplied and usually do not contain such data */                                    \
        FString Formatted =                                                                                            \
            FString::Printf(TEXT("[%hs] %hs(): %s"), context.data(), caller.data(), UTF8_TO_TCHAR(message.data()));    \
        switch (level)                                                                                                 \
        {                                                                                                              \
        case LLMPipelinesNative::ELogLevel::Error:                                                                     \
            UE_LOG(UELogCategory, Error, TEXT("%s"), *Formatted);                                                      \
            break;                                                                                                     \
                                                                                                                       \
        case LLMPipelinesNative::ELogLevel::Warning:                                                                   \
            UE_LOG(UELogCategory, Warning, TEXT("%s"), *Formatted);                                                    \
            break;                                                                                                     \
                                                                                                                       \
        case LLMPipelinesNative::ELogLevel::Info:                                                                      \
            UE_LOG(UELogCategory, Verbose, TEXT("%s"), *Formatted);                                                    \
            break;                                                                                                     \
                                                                                                                       \
        case LLMPipelinesNative::ELogLevel::Verbose:                                                                   \
            UE_LOG(UELogCategory, VeryVerbose, TEXT("%s"), *Formatted);                                                \
            break;                                                                                                     \
        }                                                                                                              \
    }

namespace LLMPipelinesUE
{
LLMPIPELINES_API std::map<std::string, std::string> ToStdMap(const TMap<FString, FString> &InMap);

LLMPIPELINES_API std::string ToStdString(const FString &Str);

LLMPIPELINES_API FString ToFString(const std::string &Str);

LLMPIPELINES_API std::vector<float> ToStdVector(const TArray<float> &InArray);

LLMPIPELINES_API TArray<float> ToTArray(const std::vector<float> &InVector);

LLMPIPELINES_API TOptional<TMap<FString, FString>> LoadINISection(const FString &SectionName);

LLMPIPELINES_API FString ApplyINIConfigOverrides(LLMPipelinesNative::ConfigType &RefConfig,
                                                 const FString &DefaultProviderName,
                                                 const FString &InstanceSectionName = TEXT(""));

/**
 * @brief Dispatches func to a background thread (AnyBackgroundThreadNormalTask).
 * @tparam TVoidVoidFunc Any callable with signature `void()`.
 * @warning UObject references captured in func must not be dereferenced on the background thread.
 *          Use OnGameThread() to marshal results back.
 */
template <typename TVoidVoidFunc> void Execute(TVoidVoidFunc &&func)
{
    AsyncTask(ENamedThreads::AnyBackgroundThreadNormalTask, MoveTemp(func));
}

/** @brief Queues func for execution on the game thread.
 *  @tparam TVoidVoidFunc Any callable with signature `void()`.
 *  @note  Safe to call from any thread, including background inference threads. */
template <typename TVoidVoidFunc> void OnGameThread(TVoidVoidFunc &&func)
{
    AsyncTask(ENamedThreads::GameThread, MoveTemp(func));
}

/** @brief Fire-and-forget teardown for BeginDestroy: queues Native->Destroy() on a background thread, or runs it inline
 *  during engine exit when the task graph can no longer be relied on. Leaves Native empty. */
template <typename TNative> void DestroyNativeOnBackground(TSharedPtr<TNative> &Native)
{
    if (!Native.IsValid())
    {
        return;
    }

    if (IsEngineExitRequested())
    {
        Native->Destroy();
        Native.Reset();
        return;
    }

    Execute([NativeKeptAlive = MoveTemp(Native)]() { NativeKeptAlive->Destroy(); });
}

// Wraps a Blueprint (dynamic) delegate in a native one bound weakly to Owner, so a completion that lands after Owner
// has been destroyed is dropped instead of invoked.
template <typename TNativeDelegate, typename... TArgs, typename TDynamicDelegate>
TNativeDelegate ToNativeDelegate(UObject *Owner, TDynamicDelegate Dyn)
{
    return TNativeDelegate::CreateWeakLambda(Owner, [Dyn](TArgs... Args) { Dyn.ExecuteIfBound(Args...); });
}

inline FOnOperationCompleteNative ToNativeDelegate(UObject *Owner, FOnOperationComplete Dyn)
{
    return ToNativeDelegate<FOnOperationCompleteNative, bool>(Owner, Dyn);
}
inline FOnLLMTokenGeneratedNative ToNativeDelegate(UObject *Owner, FOnLLMTokenGenerated Dyn)
{
    return ToNativeDelegate<FOnLLMTokenGeneratedNative, ELLMSentenceCode, FString>(Owner, Dyn);
}
inline FOnLLMResponseCompleteNative ToNativeDelegate(UObject *Owner, FOnLLMResponseComplete Dyn)
{
    return ToNativeDelegate<FOnLLMResponseCompleteNative, FString, bool>(Owner, Dyn);
}
inline FOnEmbeddingCompleteNative ToNativeDelegate(UObject *Owner, FOnEmbeddingComplete Dyn)
{
    return ToNativeDelegate<FOnEmbeddingCompleteNative, TArray<float>, bool>(Owner, Dyn);
}
inline FOnVectorDBQueryCompleteNative ToNativeDelegate(UObject *Owner, FOnVectorDBQueryComplete Dyn)
{
    return ToNativeDelegate<FOnVectorDBQueryCompleteNative, TArray<FVectorDBQueryResult>, bool>(Owner, Dyn);
}
} // namespace LLMPipelinesUE
