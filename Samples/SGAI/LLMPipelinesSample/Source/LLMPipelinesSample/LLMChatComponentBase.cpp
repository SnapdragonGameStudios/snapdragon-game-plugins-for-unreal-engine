// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMChatComponentBase.h"

#include "GameFramework/Actor.h"
#include "LLMPipelinesSample.h"

namespace
{

/** Label must match the literal strings existing log-parsing (e.g. ModelCompatSweepTests) regexes on.
 *  Abort/Reset/Destroy have no DefaultFailure because they cannot fail at the plugin layer -- their
 *  native calls return void and their uninitialized guards are no-op successes. */
struct FChatOpInfo
{
    const TCHAR *Label;
    const TCHAR *DefaultFailure;
};

FChatOpInfo ChatOpInfo(EChatOperation Operation)
{
    switch (Operation)
    {
    case EChatOperation::Initialize:
        return {TEXT("Initialize"), TEXT("Engine initialization failure")};
    case EChatOperation::Save:
        return {TEXT("Save"), TEXT("Engine save failure")};
    case EChatOperation::Load:
        return {TEXT("Load"), TEXT("Engine load failure")};
    case EChatOperation::Reset:
        return {TEXT("Reset"), TEXT("")};
    case EChatOperation::Destroy:
        return {TEXT("Destroy"), TEXT("")};
    case EChatOperation::Abort:
        return {TEXT("Abort"), TEXT("")};
    default:
        return {TEXT("Unknown"), TEXT("Unknown operation failure")};
    }
}

void LogDirect(const FString &Tag, const FString &Label, bool bSuccess, const FString &Detail)
{
    FString Message =
        FString::Printf(TEXT("LLMP_EVENT: [%s] %s %s"), *Tag, *Label, bSuccess ? TEXT("SUCCESS") : TEXT("FAILED"));
    if (!Detail.IsEmpty())
    {
        Message += TEXT(": ") + Detail;
    }
    GEngine->AddOnScreenDebugMessage(-1, bSuccess ? 2.0f : 5.0f, bSuccess ? FColor::Green : FColor::Red, Message);
    // Verbosity is load-bearing, not cosmetic: automation tests claim FAILED lines via
    // AddExpectedError, which matches Error only -- so any FAILED line no test claims fails that
    // run. SUCCESS stays at Display so it survives the default log verbosity cut.
    if (bSuccess)
    {
        UE_LOG(LogLLMPipelinesSample, Display, TEXT("%s"), *Message);
    }
    else
    {
        UE_LOG(LogLLMPipelinesSample, Error, TEXT("%s"), *Message);
    }
}

} // namespace

void ULLMChatComponentBase::Initialize_Implementation()
{
}

void ULLMChatComponentBase::SendMessage_Implementation(const FString &UserMessage)
{
}

void ULLMChatComponentBase::Abort_Implementation()
{
}

void ULLMChatComponentBase::Reset_Implementation()
{
}

void ULLMChatComponentBase::Save_Implementation(const FString &SavePath)
{
}

void ULLMChatComponentBase::Load_Implementation(const FString &SavePath)
{
}

void ULLMChatComponentBase::Destroy_Implementation()
{
}

void ULLMChatComponentBase::SetExternalModel(ULLMModel *InModel)
{
    Model = InModel;
    bOwnsModel = false;
}

void ULLMChatComponentBase::LogSuccessDirect(const FString &Tag, const FString &Label, const FString &Detail)
{
    LogDirect(Tag, Label, true, Detail);
}

void ULLMChatComponentBase::LogFailureDirect(const FString &Tag, const FString &Label, const FString &Detail)
{
    LogDirect(Tag, Label, false, Detail);
}

FString ULLMChatComponentBase::GetOwnerTag() const
{
    const AActor *Owner = GetOwner();
    if (!Owner || Owner->Tags.IsEmpty())
    {
        return TEXT("Chat");
    }
    return Owner->Tags[0].ToString();
}

void ULLMChatComponentBase::LogSuccess(const FString &Label, const FString &Detail) const
{
    LogDirect(GetOwnerTag(), Label, true, Detail);
}

void ULLMChatComponentBase::LogFailure(const FString &Label, const FString &Detail) const
{
    LogDirect(GetOwnerTag(), Label, false, Detail);
}

void ULLMChatComponentBase::LogEvent(const FString &Label, bool bSuccess, const FString &Detail) const
{
    LogDirect(GetOwnerTag(), Label, bSuccess, Detail);
}

void ULLMChatComponentBase::NotifyOperationComplete(EChatOperation Operation, bool bSuccess,
                                                    const FString &FailureReason)
{
    const FChatOpInfo Info = ChatOpInfo(Operation);

    FString Detail;
    if (!bSuccess)
    {
        Detail = FailureReason.IsEmpty() ? FString(Info.DefaultFailure) : FailureReason;
    }

    LogDirect(GetOwnerTag(), Info.Label, bSuccess, Detail);
    OnOperationComplete.Broadcast(Operation, bSuccess);
}

void ULLMChatComponentBase::NotifyResponseToken(ELLMSentenceCode SentenceCode, const FString &Token)
{
    OnResponseToken.Broadcast(SentenceCode, Token);
}

void ULLMChatComponentBase::NotifyResponseComplete(const FString &FullResponse, bool bSuccess,
                                                   const FString &FailureReason)
{
    FString Detail = FullResponse;
    if (!bSuccess)
    {
        Detail = FailureReason.IsEmpty() ? FString(TEXT("Inference failed")) : FailureReason;
    }

    LogEvent(TEXT("ResponseComplete"), bSuccess, Detail);
    OnResponseComplete.Broadcast(FullResponse, bSuccess);
}
