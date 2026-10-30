// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Framework/LLMPipelinesTypes.h"
#include "LLMModel.h"
#include "LLMPipelinesNative/ConversationEngineNative.h"
#include "LLMPipelinesNative/LLMPipelinesNativeTypes.h"
#include "LLMToolRegistryAsset.h"

#include "ConversationEngine.generated.h"

/** Configuration for UConversationEngine::Initialize(), which snapshots it - later edits to the struct the caller
 *  passed in have no effect. */
USTRUCT(BlueprintType)
struct LLMPIPELINES_API FConversationEngineConfig
{
    GENERATED_BODY()
  public:
    /** Injected as the first system message. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    FString SystemPrompt;

    /** Provider-specific key-value config passed through to the underlying model context. Keys depend on the active
     * provider. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    TMap<FString, FString> ModelContextConfig;

    /** The LLM model to use for inference. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    TWeakObjectPtr<ULLMModel> Model;

    /** Registry asset supplying the tool definitions. Null means no tools. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    TObjectPtr<ULLMToolRegistryAsset> ToolRegistry;

    /** @brief Object whose UFUNCTIONs are called for tool dispatch. Defaults to the ConversationEngine's Outer if not
     * set.
     *  @warning Held as a weak pointer. Tool dispatch logs an error and feeds nothing back to the LLM if the executor
     *           is destroyed during inference. The executor must outlive the ConversationEngine. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    TWeakObjectPtr<UObject> ToolExecutor;

    /** Folder used to cache prefilled state: Initialize reloads it if present, otherwise prefills and writes it, and
     *  Reset reloads it to skip re-prefilling. Relative paths resolve against the project's persistent download dir.
     *  Empty disables autosave entirely. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    FString AutosavePath;

    /** If true, Reset prefills the initial history when no autosave is loaded. */
    UPROPERTY(BlueprintReadWrite, Category = "SGAI|Conversation")
    bool bPrefillOnReset = false;
};

/** @brief Manages a multi-turn LLM conversation with optional tool calling and streaming output.
 *  @note  Initialize before use. Every API except ResetSync hands its work to a background thread and reports back on
 *         the game thread. Nothing serialises those calls, so - Abort aside, which exists to interrupt an in-flight
 *         SendMessage - wait for one to report completion before issuing the next. */
UCLASS(BlueprintType)
class LLMPIPELINES_API UConversationEngine : public UObject
{
    GENERATED_BODY()

  public:
    // ** BP delegates and APIs **

    /**
     * @brief Async. Creates the engine and initializes the LLM context on a background thread.
     * @param Config     Engine configuration: model, system prompt, tool registry, and executor.
     * @param OnComplete Fires on the game thread when initialization succeeds or fails.
     * @note  ToolExecutor in Config defaults to GetOuter() if not explicitly set, and fails if that's invalid too.
     */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Initialize(const FConversationEngineConfig &Config, FOnOperationComplete OnComplete);
    void Initialize(const FConversationEngineConfig &Config, FOnOperationCompleteNative OnComplete);

    /** @brief Async. Appends UserMessage to conversation history and runs inference on a background thread.
     *  @param UserMessage The user's input text to append and respond to.
     *  @note  Must only be called after Initialize completes. Token callbacks fire on the game thread.
     *  @note  At most one round of tool calls is serviced per call: tool calls in the follow-up response that carries
     *         the tool results are not acted on. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void SendMessage(const FString &UserMessage, FOnLLMTokenGenerated OnToken,
                     FOnLLMResponseComplete OnResponseComplete);
    void SendMessage(const FString &UserMessage, FOnLLMTokenGeneratedNative OnToken,
                     FOnLLMResponseCompleteNative OnResponseComplete);

    /** Clears conversation history and resets the underlying LLM context. Does not reinitialize the model. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Reset(FOnOperationComplete OnComplete);
    void Reset(FOnOperationCompleteNative OnComplete);

    /** @brief Clears conversation history and resets the underlying LLM context on the calling thread, without
     *  restoring conversation state (no prefill/autosave reload) - the next SendMessage will be slower.
     *  @warning The only API here that touches the native engine on the calling thread rather than a background one -
     *           do not call while a SendMessage is in flight. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void ResetSync();

    /** Signals inference to stop. No-op if idle. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Abort(FOnOperationComplete OnComplete);
    void Abort(FOnOperationCompleteNative OnComplete);

    /** @brief Async. Writes the conversation history and the LLM context state into FolderPath, creating it if needed.
     *  @param FolderPath Destination folder; relative paths resolve against the project's persistent download dir. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Save(const FString &FolderPath, FOnOperationComplete OnComplete);
    void Save(const FString &FolderPath, FOnOperationCompleteNative OnComplete);

    /** @brief Async. Restores conversation history and LLM context state previously written by Save.
     *  @param FolderPath Source folder; relative paths resolve against the project's persistent download dir. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Load(const FString &FolderPath, FOnOperationComplete OnComplete);
    void Load(const FString &FolderPath, FOnOperationCompleteNative OnComplete);

    /** Releases the LLM context and engine. Initialize must be called again before further use. */
    UFUNCTION(BlueprintCallable, Category = "SGAI|Conversation")
    void Destroy(FOnOperationComplete OnComplete);
    void Destroy(FOnOperationCompleteNative OnComplete);

    virtual void BeginDestroy() override;

  public:
    /** Names an Engine.ini section whose keys are merged over Config.ModelContextConfig at Initialize time. The
     *  "_system_prompt", "_autosave_path" and "_prefill_on_reset" keys instead override the matching Config fields,
     *  and are honoured in non-shipping builds only. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "SGAI|Conversation", meta = (ExposeOnSpawn = "true"))
    FString ConfigSectionName;

  private:
    std::optional<std::string> ExecuteToolInternal(const LLMPipelinesNative::FToolCall &ToolCall);

  private:
    // Shared (not unique): copied to lambdas to keep it alive even during GC if it is busy.
    TSharedPtr<LLMPipelinesNative::FConversationEngineNative> NativeEngine;

    UPROPERTY()
    FConversationEngineConfig Config;
};
