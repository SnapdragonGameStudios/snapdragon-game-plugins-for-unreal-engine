// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Framework/ConversationEngine.h"
#include "Framework/LLMPipelinesTypes.h"
#include "Framework/LLMToolRegistryAsset.h"
#include "LLMChatComponentBase.h"

#include "NativeLLMChatComponent.generated.h"

/** @brief Plain-C++ counterpart to BPC_LLM_Chat: a self-contained ActorComponent that wires
 *  ULLMModel + UConversationEngine together and derives from ULLMChatComponentBase.
 *  Intended as a "here's the pure C++ way" side-by-side example, not a shared base class itself. */
UCLASS(Blueprintable, meta = (BlueprintSpawnableComponent))
class LLMPIPELINESSAMPLE_API UNativeLLMChatComponent : public ULLMChatComponentBase
{
    GENERATED_BODY()

  public:
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    FString ProviderName = TEXT("GenieLLMProvider");

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    TMap<FString, FString> ModelConfig;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    TMap<FString, FString> ModelContextConfig;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat", meta = (MultiLine = "true"))
    FString SystemPrompt;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    FString AutosavePath;

    /** If true, Reset prefills the initial history when no autosave is loaded. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    bool bPrefillOnReset = false;

    /** @note Tools dispatch against GetOwner(), matching BPC_LLM_Chat, so every FunctionName in the
     *  registry must resolve to a UFUNCTION on the owning Actor (or its Blueprint subclass). An
     *  unresolved name fails Initialize outright. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LLM|Chat")
    TObjectPtr<ULLMToolRegistryAsset> ToolRegistryAsset;

    /** Names an ini section in the Engine config whose keys override ModelConfig / ModelContextConfig
     *  at Initialize time, and which can even redirect ProviderName. Empty disables the lookup. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "LLM|Chat")
    FString ConfigSectionName;

    // ** ULLMChatComponentBase **
    virtual void Initialize_Implementation() override;
    virtual void SendMessage_Implementation(const FString &UserMessage) override;
    virtual void Abort_Implementation() override;
    virtual void Reset_Implementation() override;
    virtual void Save_Implementation(const FString &SavePath) override;
    virtual void Load_Implementation(const FString &SavePath) override;
    virtual void Destroy_Implementation() override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

  protected:
    UPROPERTY()
    TObjectPtr<UConversationEngine> Engine;

    // Latches so EndPlay does not repeat a teardown an explicit Destroy() already started; cleared
    // by Initialize so a re-initialized component is covered again.
    bool bDestroyRequested = false;

    bool bIsInitialized = false;
};
