// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAITextToSpeechComponent.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
namespace Utils
{
UAudioComponent *GetAudioComponentByTag(AActor *TargetActor, const FName &Tag)
{
    if (!TargetActor)
        return nullptr;

    TArray<UActorComponent *> FoundComponents = TargetActor->GetComponentsByTag(UAudioComponent::StaticClass(), Tag);

    if (FoundComponents.Num() > 0)
    {
        return Cast<UAudioComponent>(FoundComponents[0]);
    }

    return nullptr;
}
} // namespace Utils
} // namespace

USGAITextToSpeechComponent::USGAITextToSpeechComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void USGAITextToSpeechComponent::Activate(bool bReset)
{
    Super::Activate(bReset);

    if (GetWorld() && !GetWorld()->IsGameWorld())
    {
        return;
    }

    AudioSink = Utils::GetAudioComponentByTag(GetOwner(), AudioComponentTag);
    if (!AudioSink.IsValid())
    {
        AudioSink = Cast<UAudioComponent>(GetOwner()->GetComponentByClass(UAudioComponent::StaticClass()));
    }

    InitializeEngine();
    UE_LOG(LogSGAITextToSpeech, Verbose, TEXT("USGAITextToSpeechComponent::Activate(), %d "), bAutoActivate);
}

void USGAITextToSpeechComponent::InitializeEngine()
{
    if (Engine)
    {
        UE_LOG(LogSGAITextToSpeech, Verbose,
               TEXT("USGAITextToSpeechComponent::InitializeEngine - already initialized or in progress; ignoring."));
        return;
    }

    Engine = NewObject<UTextToSpeechEngine>(this);
    Engine->Initialize(Configuration, FOnTTSInitializedNative::CreateWeakLambda(this, [this](bool bInIsInitialized) {
                           bIsReady = bInIsInitialized;
                           if (!bInIsInitialized)
                           {
                               UE_LOG(LogSGAITextToSpeech, Error,
                                      TEXT("USGAITextToSpeechComponent: TTS engine failed to initialize."));
                           }
                           OnInitialized.Broadcast(bInIsInitialized);
                       }));
}

void USGAITextToSpeechComponent::Deactivate()
{
    Super::Deactivate();

    if (Engine)
    {
        Engine->Uninitialize();
        Engine = nullptr;
    }
    bIsReady = false;
}

void USGAITextToSpeechComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    Deactivate();
    Super::EndPlay(EndPlayReason);
}

ETTSErrorCode USGAITextToSpeechComponent::Speak(const FString &Text, const FOnTTSError &OnError)
{
    if (!bIsReady || !Engine)
    {
        return ETTSErrorCode::NotInitialized;
    }

    if (!AudioSink.IsValid())
    {
        AActor *Owner = GetOwner();
        AudioSink = Owner ? Owner->FindComponentByClass<UAudioComponent>() : nullptr;
        if (!AudioSink.IsValid())
        {
            UE_LOG(LogSGAITextToSpeech, Warning,
                   TEXT("USGAITextToSpeechComponent::Speak - owner '%s' has no UAudioComponent; cannot play audio."),
                   *GetNameSafe(Owner));
            return ETTSErrorCode::InvalidParameter;
        }
    }

    return Engine->Speak(Text, AudioSink.Get(), OnError);
}

void USGAITextToSpeechComponent::Stop()
{
    if (Engine)
    {
        Engine->Stop();
    }
}
