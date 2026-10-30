// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "SGAISpeechProcessor.h"
#include "SpeechRecognizerConfigurationSettings.h"

#include "SGAISpeechInputComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpeechInputInitialized, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSpeechInputStarted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSpeechInputStopped);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnSpeechInputError, int32, ErrorCode);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnSpeechInputTranscription, bool, bIsFinal, const FString &,
                                             Transcription);

/**
 * @class USGAISpeechInputComponent
 * @brief Actor component that wraps speech recognition for direct attachment to any Actor.
 *
 * Replaces the pattern of using BP_HelperBlueprint as a ChildActorComponent. Add this
 * component to any Actor (e.g. BP_StylizedPlayerController), configure Settings in the
 * Details panel, and bind the BlueprintAssignable delegates.
 *
 * Lifecycle:
 *   BeginPlay  → creates and async-initializes the recognizer; OnInitialized fires on completion
 *   StartListening → begins mic capture and recognition; OnStarted fires when active
 *   StopListening  → halts capture; OnStopped fires when fully stopped
 *   EndPlay    → tears down capture and recognizer automatically
 */
UCLASS(ClassGroup = (Custom), meta = (BlueprintSpawnableComponent), Blueprintable)
class SGAISPEECHRECOGNIZER_API USGAISpeechInputComponent : public UActorComponent
{
    GENERATED_BODY()

  public:
    USGAISpeechInputComponent();

    /** Recognizer settings edited in the Details panel of the owning Actor. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Speech Input")
    FSGAISpeechRecognizerSettings Settings;

    /** Fired on the GameThread once async initialization completes. */
    UPROPERTY(BlueprintAssignable, Category = "Speech Input")
    FOnSpeechInputInitialized OnInitialized;

    /** Fired when audio capture and recognition have started. */
    UPROPERTY(BlueprintAssignable, Category = "Speech Input")
    FOnSpeechInputStarted OnStarted;

    /** Fired when audio capture and recognition have fully stopped. */
    UPROPERTY(BlueprintAssignable, Category = "Speech Input")
    FOnSpeechInputStopped OnStopped;

    /** Fired when a recognition error occurs. ErrorCode matches FOnSpeechToTextErrorDelegate. */
    UPROPERTY(BlueprintAssignable, Category = "Speech Input")
    FOnSpeechInputError OnError;

    /** Fired for each transcription result. Read GetAccumulatedTranscription() from OnStopped for the full result. */
    UPROPERTY(BlueprintAssignable, Category = "Speech Input")
    FOnSpeechInputTranscription OnTranscription;

    /** Begin capturing audio and recognizing speech. No-op if not yet ready or already listening. */
    UFUNCTION(BlueprintCallable, Category = "Speech Input")
    void StartListening();

    /** Stop capturing audio. OnStopped fires when fully wound down — call GetAccumulatedTranscription() there. */
    UFUNCTION(BlueprintCallable, Category = "Speech Input")
    void StopListening();

    /** Returns the full transcription accumulated since the last StartListening call. */
    UFUNCTION(BlueprintPure, Category = "Speech Input")
    FString GetAccumulatedTranscription() const
    {
        return AccumulatedTranscription;
    }

    /** Clears the accumulated transcription manually (e.g. between sessions). */
    UFUNCTION(BlueprintCallable, Category = "Speech Input")
    void ClearAccumulatedTranscription()
    {
        AccumulatedTranscription.Empty();
    }

    /** True once async initialization has succeeded. */
    UFUNCTION(BlueprintPure, Category = "Speech Input")
    bool IsReady() const
    {
        return bIsReady;
    }

    /** True while logically listening; becomes false when StopListening is requested. */
    UFUNCTION(BlueprintPure, Category = "Speech Input")
    bool IsListening() const
    {
        return bIsListening;
    }

  protected:
    virtual void BeginPlay() override;
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

  private:
    // Internal UFUNCTION handlers — bound to dynamic delegates from the recognizer/processor APIs.
    UFUNCTION()
    void OnRecognizerInitialized(bool bSuccess);

    UFUNCTION()
    void OnCaptureStarted();

    UFUNCTION()
    void OnCaptureStopped();

    UFUNCTION()
    void OnCaptureError(int ErrorCode);

    UFUNCTION()
    void OnCaptureTranscription(bool bIsFinal, const FString &Transcription);

    UPROPERTY(Transient)
    TObjectPtr<USGAISpeechRecognizer> Recognizer;

    UPROPERTY(Transient)
    TObjectPtr<USGAISpeechProcessor> Processor;

    FString AccumulatedTranscription;
    FString CurrentSegment;
    bool bIsReady = false;
    bool bIsListening = false;
};
