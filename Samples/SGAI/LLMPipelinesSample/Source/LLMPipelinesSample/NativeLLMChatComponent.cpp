// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "NativeLLMChatComponent.h"

#include "LLMPipelinesSample.h"

// CreateWeakLambda throughout this file: every plugin completion runs background work and then
// marshals back to the game thread, so an arbitrary amount of time passes before the callback
// fires and the component may already have been torn down by then.

void UNativeLLMChatComponent::Initialize_Implementation()
{
    bDestroyRequested = false;
    bIsInitialized = false;
    auto OnModelInitComplete = FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bModelInitSuccess) {
        if (!bModelInitSuccess)
        {
            NotifyOperationComplete(EChatOperation::Initialize, false, TEXT("Model initialization failed"));
            return;
        }

        Engine = NewObject<UConversationEngine>(this);
        Engine->ConfigSectionName = ConfigSectionName;

        FConversationEngineConfig Config;
        Config.SystemPrompt = SystemPrompt;
        Config.ModelContextConfig = ModelContextConfig;
        Config.Model = Model;
        Config.AutosavePath = AutosavePath;
        Config.bPrefillOnReset = bPrefillOnReset;
        Config.ToolRegistry = ToolRegistryAsset;
        Config.ToolExecutor = GetOwner();

        Engine->Initialize(Config, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) {
                               bIsInitialized = bSuccess;
                               NotifyOperationComplete(EChatOperation::Initialize, bSuccess);
                           }));
    });

    if (!Model)
    {
        Model = NewObject<ULLMModel>(this);
        bOwnsModel = true;
        Model->ConfigSectionName = ConfigSectionName;
        Model->Initialize(ModelConfig, OnModelInitComplete, ProviderName);
    }
    else if (Model->IsInitialized())
    {
        // Pre-supplied, already-initialized model (e.g. shared from elsewhere): use it as-is.
        OnModelInitComplete.ExecuteIfBound(true);
    }
    else
    {
        NotifyOperationComplete(EChatOperation::Initialize, false, TEXT("Pre-supplied model not initialized"));
    }
}

void UNativeLLMChatComponent::SendMessage_Implementation(const FString &UserMessage)
{
    if (!bIsInitialized)
    {
        NotifyResponseComplete(FString(), false, TEXT("Engine not initialized"));
        return;
    }

    Engine->SendMessage(
        UserMessage,
        FOnLLMTokenGeneratedNative::CreateWeakLambda(
            this, [this](ELLMSentenceCode Code, FString Token) { NotifyResponseToken(Code, Token); }),
        FOnLLMResponseCompleteNative::CreateWeakLambda(
            this, [this](FString FullResponse, bool bSuccess) { NotifyResponseComplete(FullResponse, bSuccess); }));
}

void UNativeLLMChatComponent::Abort_Implementation()
{
    if (!bIsInitialized)
    {
        NotifyOperationComplete(EChatOperation::Abort, true);
        return;
    }

    Engine->Abort(FOnOperationCompleteNative::CreateWeakLambda(
        this, [this](bool bSuccess) { NotifyOperationComplete(EChatOperation::Abort, bSuccess); }));
}

void UNativeLLMChatComponent::Reset_Implementation()
{
    if (!bIsInitialized)
    {
        NotifyOperationComplete(EChatOperation::Reset, true);
        return;
    }

    Engine->Reset(FOnOperationCompleteNative::CreateWeakLambda(
        this, [this](bool bSuccess) { NotifyOperationComplete(EChatOperation::Reset, bSuccess); }));
}

void UNativeLLMChatComponent::Save_Implementation(const FString &SavePath)
{
    if (!bIsInitialized)
    {
        NotifyOperationComplete(EChatOperation::Save, false, TEXT("Engine not initialized"));
        return;
    }

    Engine->Save(SavePath, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) {
                     NotifyOperationComplete(EChatOperation::Save, bSuccess);
                 }));
}

void UNativeLLMChatComponent::Load_Implementation(const FString &SavePath)
{
    if (!bIsInitialized)
    {
        NotifyOperationComplete(EChatOperation::Load, false, TEXT("Engine not initialized"));
        return;
    }

    Engine->Load(SavePath, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) {
                     NotifyOperationComplete(EChatOperation::Load, bSuccess);
                 }));
}

void UNativeLLMChatComponent::Destroy_Implementation()
{
    bDestroyRequested = true;
    bIsInitialized = false;

    auto DestroyModelAndNotify = [this]() {
        if (!bOwnsModel || !Model)
        {
            NotifyOperationComplete(EChatOperation::Destroy, true);
            return;
        }

        Model->Destroy(FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool) {
            Model = nullptr;
            bOwnsModel = false;
            LogSuccess(TEXT("DestroyModel"));
            NotifyOperationComplete(EChatOperation::Destroy, true);
        }));
    };

    if (!Engine)
    {
        DestroyModelAndNotify();
        return;
    }

    // Engine first, then model: the native engine holds a non-owning pointer to the native model,
    // so the model must outlive it.
    Engine->Destroy(
        FOnOperationCompleteNative::CreateWeakLambda(this, [DestroyModelAndNotify](bool) { DestroyModelAndNotify(); }));
}

void UNativeLLMChatComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if (!bDestroyRequested)
    {
        Destroy_Implementation();
    }
    Super::EndPlay(EndPlayReason);
}
