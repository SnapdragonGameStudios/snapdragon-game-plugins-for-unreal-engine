// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/LLMModel.h"
#include "Framework/FrameworkUtils.h"
#include "LLMPipelinesModule.h"
#include "Misc/ConfigCacheIni.h"
#include "ProviderHelpers.h"

#include "LLMPipelinesNative/Utils.h"

using namespace LLMPipelinesUE;

void ULLMModel::Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                           const FString &ProviderName)
{
    Initialize(Config, ToNativeDelegate(this, OnComplete), ProviderName);
}

void ULLMModel::Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
                           const FString &ProviderName)
{
    auto FinalConfig = ToStdMap(Config);
    auto ResolvedProvider = ApplyINIConfigOverrides(FinalConfig, ProviderName, ConfigSectionName);

    // Call on GAME THREAD ONLY
    IProvider *Provider = FProviderHelpers::GetProvider(ResolvedProvider);
    if (Provider == nullptr)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Couldn't get provider module %s"), *ResolvedProvider);
        OnComplete.ExecuteIfBound(false);
        return;
    }

    // Execute on background thread
    Execute([this, FinalConfig, Provider, OnComplete]() {
        auto nativeModelPtr = Provider->CreateLLMModel(FinalConfig);
        const bool bResult = (nativeModelPtr != nullptr);
        if (bResult)
        {
            NativeModel = MakeShareable<LLMPipelinesNative::ILLMModel>(nativeModelPtr.release());
        }
        OnGameThread([OnComplete, bResult]() { OnComplete.ExecuteIfBound(bResult); });
    });
}

void ULLMModel::Destroy(FOnOperationComplete OnComplete)
{
    Destroy(ToNativeDelegate(this, OnComplete));
}

void ULLMModel::Destroy(FOnOperationCompleteNative OnComplete)
{
    if (!NativeModel.IsValid())
    {
        UE_LOG(LogLLMPipelines, Verbose, TEXT("LLM model already destroyed - destroy is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([ModelKeptAlive = MoveTemp(NativeModel), OnComplete]() {
        ModelKeptAlive->Destroy();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void ULLMModel::BeginDestroy()
{
    DestroyNativeOnBackground(NativeModel);
    Super::BeginDestroy();
}
