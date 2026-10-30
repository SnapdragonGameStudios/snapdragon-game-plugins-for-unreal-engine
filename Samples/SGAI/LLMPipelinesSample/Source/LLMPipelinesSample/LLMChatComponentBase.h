// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "Framework/LLMModel.h"
#include "Framework/LLMPipelinesTypes.h"

#include "LLMChatComponentBase.generated.h"

/** Discriminates which chat operation OnOperationComplete is reporting on. */
UENUM(BlueprintType)
enum class EChatOperation : uint8
{
    Initialize,
    Reset,
    Save,
    Load,
    Destroy,
    Abort
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChatOperationComplete, EChatOperation, Operation, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChatResponseToken, ELLMSentenceCode, SentenceCode, FString, Token);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnChatResponseComplete, FString, FullResponse, bool, bSuccess);

/** @brief Shared chat-action surface implemented by both BPC_LLM_Chat (Blueprint) and
 *  UNativeLLMChatComponent (native C++), so automation dispatch (LLMPConsoleCommands.cpp) and
 *  BP_BaseNPC's shared graph can target either concrete type via FindComponentByClass. A plain
 *  UCLASS base needs no Execute_* ceremony at call sites. */
UCLASS(Abstract, Blueprintable)
class LLMPIPELINESSAMPLE_API ULLMChatComponentBase : public UActorComponent
{
    GENERATED_BODY()

  public:
    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "LLM|Chat")
    FOnChatOperationComplete OnOperationComplete;

    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "LLM|Chat")
    FOnChatResponseToken OnResponseToken;

    UPROPERTY(BlueprintAssignable, BlueprintCallable, Category = "LLM|Chat")
    FOnChatResponseComplete OnResponseComplete;

    /** Initializes the underlying model/engine. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Initialize();

    /** Appends UserMessage to the conversation and runs inference. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void SendMessage(const FString &UserMessage);

    /** Signals in-flight inference to stop. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Abort();

    /** Clears conversation history and resets the underlying LLM context. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Reset();

    /** SavePath is a folder, not a file -- the engine writes a history file and a context
     *  subfolder inside it. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Save(const FString &SavePath);

    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Load(const FString &SavePath);

    /** Tears down the LLM model/engine, not the component itself. */
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "LLM|Chat")
    void Destroy();

    /** Supplies an externally-owned, already-initialized model for Initialize() to use as-is
     *  instead of creating one. Has no effect unless called before Initialize(), which only
     *  creates a model when none is already set. The component never destroys a model set this way. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void SetExternalModel(ULLMModel *InModel);

    /** Logs a standardized "LLMP_EVENT: [Tag] Label SUCCESS/FAILED: Detail" line, matching the
     *  format expected by existing log-parsing (including compiled tests that regex-match these
     *  lines). For callers holding an explicit tag rather than a component, e.g. console commands. */
    static void LogSuccessDirect(const FString &Tag, const FString &Label, const FString &Detail = TEXT(""));
    static void LogFailureDirect(const FString &Tag, const FString &Label, const FString &Detail = TEXT(""));

  protected:
    UPROPERTY(BlueprintReadWrite, Category = "LLM|Chat")
    TObjectPtr<ULLMModel> Model;

    /** True only for a model this component created, i.e. one it must destroy. */
    UPROPERTY(BlueprintReadWrite, Category = "LLM|Chat")
    bool bOwnsModel = false;

    /** The owner's first Actor Tag, or "Chat" if it has none. Doubles as this component's identity:
     *  it is both the tag the LLMP.* console commands resolve a target by and the [Tag] prefix the
     *  log-parsing tests match on, so the two must agree. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    FString GetOwnerTag() const;

    /** For sites whose outcome is already known. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void LogSuccess(const FString &Label, const FString &Detail = TEXT("")) const;

    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void LogFailure(const FString &Label, const FString &Detail = TEXT("")) const;

    /** For sites whose outcome is a runtime bool but which aren't an EChatOperation. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void LogEvent(const FString &Label, bool bSuccess, const FString &Detail = TEXT("")) const;

    /** Logs the operation's result and broadcasts OnOperationComplete. FailureReason is ignored when
     *  bSuccess; leaving it empty uses the operation's default reason. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void NotifyOperationComplete(EChatOperation Operation, bool bSuccess, const FString &FailureReason = TEXT(""));

    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void NotifyResponseToken(ELLMSentenceCode SentenceCode, const FString &Token);

    /** The sole terminal notification for a SendMessage. FullResponse is the success payload;
     *  FailureReason is used only when !bSuccess, defaulting to a generic reason when empty. */
    UFUNCTION(BlueprintCallable, Category = "LLM|Chat")
    void NotifyResponseComplete(const FString &FullResponse, bool bSuccess, const FString &FailureReason = TEXT(""));
};
