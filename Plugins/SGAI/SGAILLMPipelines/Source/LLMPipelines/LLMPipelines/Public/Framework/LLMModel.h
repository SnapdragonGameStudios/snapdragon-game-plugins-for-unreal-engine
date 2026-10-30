// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Framework/LLMPipelinesTypes.h"
#include "LLMPipelinesNative/ILLMModel.h"

#include "LLMModel.generated.h"

class UConversationEngine;

/** @brief Holds a loaded LLM. Initialize once; pass to FConversationEngineConfig::Model.
 *  @warning Must outlive any UConversationEngine that references it. */
UCLASS(BlueprintType)
class LLMPIPELINES_API ULLMModel : public UObject
{
    GENERATED_BODY()
  public:
    /**
     * @brief Async. Loads the provider module and creates the native model on a background thread.
     * @param Config       Provider-specific key-value config. Keys depend on the loaded provider.
     * @param OnComplete   Fires on the game thread when initialization succeeds or fails.
     * @param ProviderName Default provider name; an ini section named by ConfigSectionName can override it via the
     *                     "_provider" key, so this is not necessarily the provider that ends up loaded.
     */
    UFUNCTION(BlueprintCallable, Category = "SGAI|LLM", meta = (AdvancedDisplay = "ProviderName"))
    void Initialize(const TMap<FString, FString> &Config, FOnOperationComplete OnComplete,
                    const FString &ProviderName = TEXT("GenieLLMProvider"));

    void Initialize(const TMap<FString, FString> &Config, FOnOperationCompleteNative OnComplete,
                    const FString &ProviderName = TEXT("GenieLLMProvider"));

    /** Releases the native model. Initialize must be called again before further use. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|LLM")
    void Destroy(FOnOperationComplete OnComplete);
    void Destroy(FOnOperationCompleteNative OnComplete);

  public:
    virtual void BeginDestroy() override;

    UFUNCTION(BlueprintPure, Category = "SGAI|LLM")
    bool IsInitialized() const
    {
        return NativeModel.IsValid();
    }

  public:
    /** Names an Engine.ini section whose keys are merged over Config at Initialize time, on top of a section named
     *  after the provider. The "_provider" key here selects the provider instead of the ProviderName argument. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SGAI|LLM", meta = (ExposeOnSpawn = "true"))
    FString ConfigSectionName;

  private:
    friend class UConversationEngine;

    TSharedPtr<LLMPipelinesNative::ILLMModel> NativeModel;
};
