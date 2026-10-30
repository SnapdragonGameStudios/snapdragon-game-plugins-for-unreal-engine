// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Framework/LLMPipelinesTypes.h"
#include "LLMPipelinesNative/IEmbedder.h"

#include "Embedder.generated.h"

/** @brief Generates vector embeddings from text strings. Initialize once; then call Generate to produce embeddings.
 *  @note  Typically used alongside UVectorDB for RAG workflows. */
UCLASS(BlueprintType)
class LLMPIPELINES_API UEmbedder : public UObject
{
    GENERATED_BODY()

  public:
    /**
     * @brief Async. Loads the embedder.
     * @param Config       Provider-specific key-value config. Keys depend on the loaded provider.
     * @param OnComplete   Fires on the game thread when initialization succeeds or fails.
     * @param ProviderName Default provider name; an ini section named by ConfigSectionName can override it via the
     *                     "_provider" key, so this is not necessarily the provider that ends up loaded.
     */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Embedder", meta = (AdvancedDisplay = "ProviderName"))
    void Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                    const FString &ProviderName = TEXT("GenieLLMProvider"));

    void Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
                    const FString &ProviderName = TEXT("GenieLLMProvider"));

    /** @brief Async. Generates a vector embedding for Text.
     *  @param Text       Input string to embed.
     *  @param bNormalize Apply L2 normalisation - required for cosine similarity queries against UVectorDB.
     *  @param OnComplete Fires on the game thread with the embedding array and a success flag. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Embedder")
    void Generate(const FString &Text, bool bNormalize, FOnEmbeddingComplete OnComplete);

    void Generate(const FString &Text, bool bNormalize, FOnEmbeddingCompleteNative OnComplete);

    /** @brief Releases the native embedder.
     *  @note  Initialize must be called again before Generate can be used. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Embedder")
    void Destroy(FOnOperationComplete OnComplete);
    void Destroy(FOnOperationCompleteNative OnComplete);

  public:
    UFUNCTION(BlueprintPure, Category = "SGAI|Embedder")
    bool IsInitialized() const
    {
        return NativeEmbedder.IsValid();
    }

    virtual void BeginDestroy() override;

  public:
    /** Names an Engine.ini section whose keys are merged over Config at Initialize time, on top of a section named
     *  after the provider. The "_provider" key here selects the provider instead of the ProviderName argument. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SGAI|Embedder", meta = (ExposeOnSpawn = "true"))
    FString ConfigSectionName;

  private:
    TSharedPtr<LLMPipelinesNative::IEmbedder> NativeEmbedder;
};
