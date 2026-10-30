// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/VectorDB.h"
#include "Async/Async.h"
#include "Framework/Embedder.h"
#include "Framework/FrameworkUtils.h"
#include "LLMPipelinesModule.h"
#include "ProviderHelpers.h"

using namespace LLMPipelinesUE;

void UVectorDB::Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                           const FString &ProviderName)
{
    Initialize(Config, ToNativeDelegate(this, OnComplete), ProviderName);
}

void UVectorDB::Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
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
        std::unique_ptr<LLMPipelinesNative::IVectorDB> VectorDBPtr = Provider->CreateVectorDB(FinalConfig);
        if (VectorDBPtr != nullptr)
        {
            NativeVectorDB = MakeShareable<LLMPipelinesNative::IVectorDB>(VectorDBPtr.release());
        }
        else
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Failed to create vector DB"));
        }

        const bool bSuccess = NativeVectorDB.IsValid();
        OnGameThread([OnComplete, bSuccess]() { OnComplete.ExecuteIfBound(bSuccess); });
    });
}

void UVectorDB::Query(const TArray<float> &Embedding, int32 Count, FOnVectorDBQueryComplete OnComplete)
{
    Query(Embedding, Count, ToNativeDelegate(this, OnComplete));
}

void UVectorDB::Query(const TArray<float> &Embedding, int32 Count, FOnVectorDBQueryCompleteNative OnComplete)
{
    if (!NativeVectorDB.IsValid() || Count <= 0)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("VectorDB not initialized or invalid Count %d"), Count);
        OnComplete.ExecuteIfBound(TArray<FVectorDBQueryResult>(), false);
        return;
    }

    // Execute on background thread
    Execute([VectorDBKeptAlive = NativeVectorDB, Embedding, Count, OnComplete]() {
        std::vector<LLMPipelinesNative::IVectorDB::QueryResult> ResultChunks;
        const bool bSuccess = VectorDBKeptAlive->Query(ToStdVector(Embedding), Count, ResultChunks);
        if (!bSuccess)
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("VectorDB query failed"));
        }

        TArray<FVectorDBQueryResult> Results;
        for (const LLMPipelinesNative::IVectorDB::QueryResult &ResultChunk : ResultChunks)
        {
            FVectorDBQueryResult &Result = Results.AddDefaulted_GetRef();
            Result.RetrievedText = ToFString(ResultChunk.chunk);
            Result.SimilarityScore = ResultChunk.similarityScore;
        }

        // Marshal result back to game thread
        OnGameThread([OnComplete, Results, bSuccess]() { OnComplete.ExecuteIfBound(Results, bSuccess); });
    });
}

void UVectorDB::Destroy(FOnOperationComplete OnComplete)
{
    Destroy(ToNativeDelegate(this, OnComplete));
}

void UVectorDB::Destroy(FOnOperationCompleteNative OnComplete)
{
    if (!NativeVectorDB.IsValid())
    {
        UE_LOG(LogLLMPipelines, Verbose, TEXT("VectorDB already destroyed - destroy is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([VectorDBKeptAlive = MoveTemp(NativeVectorDB), OnComplete]() {
        VectorDBKeptAlive->Destroy();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void UVectorDB::BeginDestroy()
{
    DestroyNativeOnBackground(NativeVectorDB);
    Super::BeginDestroy();
}
