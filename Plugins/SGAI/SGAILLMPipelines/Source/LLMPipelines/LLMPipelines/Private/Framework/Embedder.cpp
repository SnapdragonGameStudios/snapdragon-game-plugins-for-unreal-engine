// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/Embedder.h"
#include "Async/Async.h"
#include "Framework/FrameworkUtils.h"
#include "LLMPipelinesModule.h"
#include "Misc/FileHelper.h"
#include "ProviderHelpers.h"

using namespace LLMPipelinesUE;

void UEmbedder::Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                           const FString &ProviderName)
{
    Initialize(Config, ToNativeDelegate(this, OnComplete), ProviderName);
}

void UEmbedder::Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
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
    Execute([this, Provider, FinalConfig, OnComplete]() {
        std::unique_ptr<LLMPipelinesNative::IEmbedder> EmbedderPtr = Provider->CreateEmbedder(FinalConfig);
        if (EmbedderPtr != nullptr)
        {
            NativeEmbedder = MakeShareable<LLMPipelinesNative::IEmbedder>(EmbedderPtr.release());
        }
        else
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Failed to create embedder"));
        }

        const bool bSuccess = NativeEmbedder.IsValid();
        OnGameThread([OnComplete, bSuccess]() { OnComplete.ExecuteIfBound(bSuccess); });
    });
}

void UEmbedder::Generate(const FString &Text, bool bNormalize, FOnEmbeddingComplete OnComplete)
{
    Generate(Text, bNormalize, ToNativeDelegate(this, OnComplete));
}

void UEmbedder::Generate(const FString &Text, bool bNormalize, FOnEmbeddingCompleteNative OnComplete)
{
    if (!NativeEmbedder.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Embedder not initialized"));
        OnComplete.ExecuteIfBound(TArray<float>(), false);
        return;
    }

    // Execute on background thread
    Execute([EmbedderKeptAlive = NativeEmbedder, Text, bNormalize, OnComplete]() {
        std::string TextStr = ToStdString(Text);
        LLMPipelinesNative::VectorEmbedding Embedding = EmbedderKeptAlive->Generate(TextStr, bNormalize);

        TArray<float> Result = ToTArray(Embedding);
        const bool bSuccess = !Result.IsEmpty();
        if (!bSuccess)
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Embedding generation returned no data"));
        }

        // Marshal result back to game thread
        OnGameThread([OnComplete, Result, bSuccess]() { OnComplete.ExecuteIfBound(Result, bSuccess); });
    });
}

void UEmbedder::Destroy(FOnOperationComplete OnComplete)
{
    Destroy(ToNativeDelegate(this, OnComplete));
}

void UEmbedder::Destroy(FOnOperationCompleteNative OnComplete)
{
    if (!NativeEmbedder.IsValid())
    {
        UE_LOG(LogLLMPipelines, Verbose, TEXT("Embedder already destroyed - destroy is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([EmbedderKeptAlive = MoveTemp(NativeEmbedder), OnComplete]() {
        EmbedderKeptAlive->Destroy();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void UEmbedder::BeginDestroy()
{
    DestroyNativeOnBackground(NativeEmbedder);
    Super::BeginDestroy();
}
