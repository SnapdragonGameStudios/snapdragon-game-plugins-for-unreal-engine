// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Framework/LLMPipelinesTypes.h"
#include "LLMPipelinesNative/IVectorDB.h"

#include "VectorDB.generated.h"

/** @brief Blueprint wrapper for a vector similarity database.
 *  @warning VectorDBProvider is only compiled when the LLMP_ENABLE_VECTORDB_PROVIDER environment variable is set at
 * build time; without it Initialize fails at runtime because the module does not exist. */
UCLASS(BlueprintType)
class LLMPIPELINES_API UVectorDB : public UObject
{
    GENERATED_BODY()

  public:
    /**
     * @brief Async. Loads and sets up the vector database.
     * @param Config       Init config for the vector DB implementation.
     * @param OnComplete   Fires on the game thread when initialization succeeds or fails.
     * @param ProviderName Default provider name; an ini section named by ConfigSectionName can override it via the
     *                     "_provider" key, so this is not necessarily the provider that ends up loaded.
     */
    UFUNCTION(BlueprintCallable, Category = "SGAI|VectorDB", meta = (AdvancedDisplay = "ProviderName"))
    void Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                    const FString &ProviderName = TEXT("VectorDBProvider"));

    void Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
                    const FString &ProviderName = TEXT("VectorDBProvider"));

    /** @brief Async. Finds the Count most similar text chunks to the given embedding vector, best first.
     *  @param Embedding  L2-normalised query vector (use UEmbedder::Generate with bNormalize=true).
     *  @param Count      Maximum number of results; must be positive or the call fails immediately.
     *  @param OnComplete Fires on the game thread with the matching results and a success flag. A query that ran but
     *                    matched nothing reports true with an empty array; false means the query itself failed. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|VectorDB")
    void Query(const TArray<float> &Embedding, int32 Count, FOnVectorDBQueryComplete OnComplete);

    void Query(const TArray<float> &Embedding, int32 Count, FOnVectorDBQueryCompleteNative OnComplete);

    /** @brief Releases the native vector DB.
     *  @note  Initialize must be called again before Query can be used. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|VectorDB")
    void Destroy(FOnOperationComplete OnComplete);
    void Destroy(FOnOperationCompleteNative OnComplete);

  public:
    UFUNCTION(BlueprintPure, Category = "SGAI|VectorDB")
    bool IsInitialized() const
    {
        return NativeVectorDB.IsValid();
    }

    virtual void BeginDestroy() override;

  public:
    /** Names an Engine.ini section whose keys are merged over Config at Initialize time, on top of a section named
     *  after the provider. The "_provider" key here selects the provider instead of the ProviderName argument. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SGAI|VectorDB", meta = (ExposeOnSpawn = "true"))
    FString ConfigSectionName;

  private:
    TSharedPtr<LLMPipelinesNative::IVectorDB> NativeVectorDB;
};
