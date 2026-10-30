// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/ConversationEngine.h"
#include "Framework/FrameworkUtils.h"
#include "Framework/LLMToolOps.h"
#include "JsonObjectWrapper.h"
#include "LLMPipelinesModule.h"
#include "LLMPipelinesNative/ConversationEngineNative.h"
#include "ProviderHelpers.h"

using namespace LLMPipelinesNative;
using namespace LLMPipelinesUE;

namespace
{

TOptional<FConversationEngineNative::FConfig> GetNativeConfig(const FConversationEngineConfig &Config)
{
    FConversationEngineNative::FConfig NativeConfig;
    NativeConfig.SystemPrompt = ToStdString(Config.SystemPrompt);
    NativeConfig.ModelContextConfig = ToStdMap(Config.ModelContextConfig);

    if (IsValid(Config.ToolRegistry))
    {
        UClass *ExecutorClass = Config.ToolExecutor->GetClass();
        for (const FLLMToolDef &Def : Config.ToolRegistry->GetTools())
        {
            FString Error;
            if (!LLMToolOps::ValidateToolFunction(ExecutorClass, Def.FunctionName, &Error))
            {
                UE_LOG(LogLLMPipelines, Error, TEXT("Tool validation failed for '%s': %s"), *Def.FunctionName, *Error);
                return NullOpt;
            }
            NativeConfig.ToolDefinitions.push_back(ToStdString(LLMToolOps::GenerateToolSchema(Def, ExecutorClass)));
        }
    }

    NativeConfig.AutosavePath = ToStdString(Config.AutosavePath);
    NativeConfig.bPrefillOnReset = Config.bPrefillOnReset;

    return NativeConfig;
}

} // namespace

void UConversationEngine::Initialize(const FConversationEngineConfig &EngineConfig, FOnOperationComplete OnComplete)
{
    Initialize(EngineConfig, ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Initialize(const FConversationEngineConfig &EngineConfig,
                                     FOnOperationCompleteNative OnComplete)
{
    Config = EngineConfig;

    if (!Config.Model.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Null model passed to conversation engine"));
        OnComplete.ExecuteIfBound(false);
        return;
    }

    // ToolExecutor is only required when tools are configured; if unset, default to Outer (fail if that's invalid too)
    if (!Config.ToolExecutor.IsValid() && IsValid(Config.ToolRegistry))
    {
        UE_LOG(LogLLMPipelines, Warning,
               TEXT("Invalid tool executor passed to conversation engine (but with tools requested). "));

        if (!IsValid(GetOuter()))
        {
            UE_LOG(LogLLMPipelines, Error,
                   TEXT("No valid Outer object exists to use instead - signaling failure now."));
            OnComplete.ExecuteIfBound(false);
            return;
        }

        UE_LOG(LogLLMPipelines, Warning, TEXT("Defaulting to Outer object: '%s'"), *(GetOuter()->GetName()));
        Config.ToolExecutor = GetOuter();
    }

    auto NativeConfig = GetNativeConfig(Config);
    if (!NativeConfig.IsSet())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Failed to create conversation engine native config"));
        OnComplete.ExecuteIfBound(false);
        return;
    }

    // apply ini config overrides, specific to conv engine
    if (auto Section = LoadINISection(ConfigSectionName))
    {
        for (auto &[K, V] : *Section)
        {
            auto NativeKey = ToStdString(K);
            auto NativeValue = ToStdString(V);

#if !UE_BUILD_SHIPPING
            if (NativeKey == "_system_prompt")
            {
                LLMP_LOG_VERBOSE("Overriding conv engine system prompt:\n" + NativeConfig->SystemPrompt + "\n->\n" +
                                 NativeValue);
                NativeConfig->SystemPrompt = NativeValue;
                continue;
            }
            if (NativeKey == "_autosave_path")
            {
                LLMP_LOG_VERBOSE("Overriding conv engine autosave path: " + NativeConfig->AutosavePath + " -> " +
                                 NativeValue);
                NativeConfig->AutosavePath = NativeValue;
                continue;
            }
            if (NativeKey == "_prefill_on_reset")
            {
                LLMP_LOG_VERBOSE("Overriding conv engine prefill-on-reset: " +
                                 std::to_string(NativeConfig->bPrefillOnReset) + " -> " + NativeValue);
                NativeConfig->bPrefillOnReset = V.ToBool();
                continue;
            }
#endif // !UE_BUILD_SHIPPING

            LLMP_LOG_VERBOSE("Overriding conv engine config for key " + NativeKey + ": " +
                             NativeConfig->ModelContextConfig[NativeKey] + " -> " + NativeValue);
            NativeConfig->ModelContextConfig[NativeKey] = NativeValue;
        }
    }

    NativeEngine = MakeShared<FConversationEngineNative>();
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Failed to create conversation engine native object"));
        OnComplete.ExecuteIfBound(false);
    }

    // Copy `Engine` into a new shared ptr to keep it alive for this (possibly long-running) work
    Execute([this, EngineKeptAlive = NativeEngine, OnComplete, NativeConfig = MoveTemp(NativeConfig.GetValue())]() {
        // The native layer only takes a non-owning pointer, so Config.Model must outlive this engine
        auto *NativeModelPtr = Config.Model->NativeModel.Get();
        bool bResult =
            EngineKeptAlive->Init(NativeModelPtr, NativeConfig, [this](const LLMPipelinesNative::FToolCall &ToolCall) {
                return ExecuteToolInternal(ToolCall);
            });

        OnGameThread([OnComplete, bResult]() { OnComplete.ExecuteIfBound(bResult); });
    });
}

void UConversationEngine::SendMessage(const FString &UserMessage, FOnLLMTokenGenerated OnToken,
                                      FOnLLMResponseComplete OnResponseComplete)
{
    SendMessage(UserMessage, ToNativeDelegate(this, OnToken), ToNativeDelegate(this, OnResponseComplete));
}

void UConversationEngine::SendMessage(const FString &UserMessage, FOnLLMTokenGeneratedNative OnToken,
                                      FOnLLMResponseCompleteNative OnResponseComplete)
{
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Conversation engine not initialized - cannot send message"));
        OnResponseComplete.ExecuteIfBound(TEXT(""), false);
        return;
    }

    // Copy `Engine` into a new shared ptr to keep it alive for this (possibly long-running) work
    Execute([this, EngineKeptAlive = NativeEngine, UserMessage, OnToken, OnResponseComplete]() {
        std::string UserMessageStr = ToStdString(UserMessage);
        std::string ResponseStr;
        bool bSuccess = EngineKeptAlive->SendMessage(
            UserMessageStr, ResponseStr, [OnToken](LLMPipelinesNative::ESentenceCode Code, const std::string &Token) {
                // Blueprint delegates must fire on the game thread; inference runs on a background thread so every
                // token is marshalled back.
                OnGameThread([OnToken, Code, Token]() {
                    OnToken.ExecuteIfBound(static_cast<ELLMSentenceCode>(Code), ToFString(Token));
                });
            });
        OnGameThread([OnResponseComplete, ResponseStr, bSuccess]() {
            OnResponseComplete.ExecuteIfBound(ToFString(ResponseStr), bSuccess);
        });
    });
}

void UConversationEngine::Reset(FOnOperationComplete OnComplete)
{
    Reset(ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Reset(FOnOperationCompleteNative OnComplete)
{
    if (!NativeEngine.IsValid())
    {
        // Nothing to reset is the desired end state, so this is a no-op success, not a failure.
        UE_LOG(LogLLMPipelines, Verbose, TEXT("Conversation engine not initialized - reset is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([EngineKeptAlive = NativeEngine, OnComplete]() {
        EngineKeptAlive->Reset();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void UConversationEngine::ResetSync()
{
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Verbose, TEXT("Conversation engine not initialized - reset is a no-op"));
        return;
    }

    NativeEngine->Reset(true);
}

void UConversationEngine::Abort(FOnOperationComplete OnComplete)
{
    Abort(ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Abort(FOnOperationCompleteNative OnComplete)
{
    if (!NativeEngine.IsValid())
    {
        // No inference in flight, so "aborted" is trivially satisfied.
        UE_LOG(LogLLMPipelines, Verbose, TEXT("Conversation engine not initialized - abort is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([EngineKeptAlive = NativeEngine, OnComplete]() {
        EngineKeptAlive->Abort();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void UConversationEngine::Destroy(FOnOperationComplete OnComplete)
{
    Destroy(ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Destroy(FOnOperationCompleteNative OnComplete)
{
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Verbose, TEXT("Conversation engine already destroyed - destroy is a no-op"));
        OnComplete.ExecuteIfBound(true);
        return;
    }

    Execute([EngineKeptAlive = MoveTemp(NativeEngine), OnComplete]() {
        EngineKeptAlive->Destroy();
        OnGameThread([OnComplete]() { OnComplete.ExecuteIfBound(true); });
    });
}

void UConversationEngine::BeginDestroy()
{
    DestroyNativeOnBackground(NativeEngine);
    Super::BeginDestroy();
}

void UConversationEngine::Save(const FString &FolderPath, FOnOperationComplete OnComplete)
{
    Save(FolderPath, ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Save(const FString &FolderPath, FOnOperationCompleteNative OnComplete)
{
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Conversation engine not initialized - cannot save"));
        OnComplete.ExecuteIfBound(false);
        return;
    }

    Execute([EngineKeptAlive = NativeEngine, FolderPath, OnComplete]() {
        std::string FolderPathStr = ToStdString(FolderPath);
        bool bResult = EngineKeptAlive->Save(FolderPathStr);
        OnGameThread([OnComplete, bResult]() { OnComplete.ExecuteIfBound(bResult); });
    });
}

void UConversationEngine::Load(const FString &FolderPath, FOnOperationComplete OnComplete)
{
    Load(FolderPath, ToNativeDelegate(this, OnComplete));
}

void UConversationEngine::Load(const FString &FolderPath, FOnOperationCompleteNative OnComplete)
{
    if (!NativeEngine.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Conversation engine not initialized - cannot load"));
        OnComplete.ExecuteIfBound(false);
        return;
    }

    Execute([EngineKeptAlive = NativeEngine, FolderPath, OnComplete]() {
        std::string FolderPathStr = ToStdString(FolderPath);
        bool bResult = EngineKeptAlive->Load(FolderPathStr);
        OnGameThread([OnComplete, bResult]() { OnComplete.ExecuteIfBound(bResult); });
    });
}

// Invoked by the native engine on its background inference thread, so the executor is re-validated here even though
// Initialize already checked it. Note that nullopt means "nothing to feed back to the LLM", which the native engine
// reads as a fire-and-forget tool - so every failure path below is indistinguishable from a no-response tool.
std::optional<std::string> UConversationEngine::ExecuteToolInternal(const LLMPipelinesNative::FToolCall &ToolCall)
{
    FString ToolName = ToFString(ToolCall.Name);
    FString ToolArgsJsonStr = ToFString(ToolCall.ArgsJson);

    FJsonObjectWrapper ToolArgsWrapper;
    if (!ToolArgsWrapper.JsonObjectFromString(ToolArgsJsonStr))
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Failed to parse tool call args JSON for tool '%s': %s"), *ToolName,
               *ToolArgsJsonStr);
        return std::nullopt;
    }

    if (!Config.ToolRegistry)
        return std::nullopt;

    const FLLMToolDef *Def = Config.ToolRegistry->GetTools().FindByPredicate(
        [&ToolName](const FLLMToolDef &D) { return D.FunctionName == ToolName; });

    if (!Def)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("No matching tool found: %s"), *ToolName);
        return std::nullopt;
    }

    if (!Config.ToolExecutor.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Tool executor no longer valid for tool: %s"), *ToolName);
        return std::nullopt;
    }

    TOptional<FString> ToolResponse;
    if (!LLMToolOps::DispatchToolCall(*Def, Config.ToolExecutor, ToolArgsWrapper.JsonObject, ToolResponse))
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Tool call execution failed: %s"), *ToolName);
        return std::nullopt;
    }

    if (ToolResponse.IsSet())
        return ToStdString(ToolResponse.GetValue());

    return std::nullopt;
}
