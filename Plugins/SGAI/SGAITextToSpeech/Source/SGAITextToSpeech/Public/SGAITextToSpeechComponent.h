// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "TextToSpeechEngine.h"
#include "TextToSpeechTypes.h"

#include "SGAITextToSpeechComponent.generated.h"

class UAudioComponent;

/** Broadcast when the engine initialization triggered by Activate() completes. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnTTSComponentInitialized, bool, bSuccess);

UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent), Blueprintable)
class SGAITEXTTOSPEECH_API USGAITextToSpeechComponent : public UActorComponent
{
    GENERATED_BODY()

  public:
    USGAITextToSpeechComponent();

    /** Configuration applied to the underlying engine when the component activates.
     *  Set this before calling Activate() if bAutoActivate is false. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Text To Speech")
    FTTSConfigurationSettings Configuration;

    /** Broadcast once initialization triggered by Activate() completes. Bind from Blueprint
     *  (e.g. "Bind Event to OnInitialized") before relying on Speak() or IsReady(). */
    UPROPERTY(BlueprintAssignable, Category = "Text To Speech")
    FOnTTSComponentInitialized OnInitialized;

    /** Speak text through the owner's UAudioComponent. */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech", meta = (AutoCreateRefTerm = "OnError"))
    ETTSErrorCode Speak(const FString &Text, const FOnTTSError &OnError);

    /** Stop ongoing speech. */
    UFUNCTION(BlueprintCallable, Category = "Text To Speech")
    void Stop();

    /** True once async init has completed successfully. */
    UFUNCTION(BlueprintPure, Category = "Text To Speech")
    bool IsReady() const
    {
        return bIsReady;
    }

  protected:
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    /** Initializes the TTS engine using Configuration. Called automatically when bAutoActivate
     *  is true; otherwise call Activate() explicitly (e.g. from Blueprint) after setting Configuration. */
    virtual void Activate(bool bReset = false) override;

    /** Uninitializes the TTS engine, allowing a later Activate() call to initialize it again. */
    virtual void Deactivate() override;

  private:
    void InitializeEngine();

    UPROPERTY(Transient)
    TObjectPtr<UTextToSpeechEngine> Engine;

    bool bIsReady = false;
    UPROPERTY(Transient)
    TWeakObjectPtr<UAudioComponent> AudioSink;

  public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadWrite, Category = "Text To Speech")
    FName AudioComponentTag = FName("tts");
};
