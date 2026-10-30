// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAISpeechInputComponent.h"

USGAISpeechInputComponent::USGAISpeechInputComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void USGAISpeechInputComponent::BeginPlay()
{
    Super::BeginPlay();

    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': BeginPlay; initializing recognizer."),
           *GetNameSafe(this));

    Recognizer = NewObject<USGAISpeechRecognizer>(this);

    FSpeechToTextOnInitializedDelegate InitDelegate;
    InitDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USGAISpeechInputComponent, OnRecognizerInitialized));
    Recognizer->Initialize(Settings, InitDelegate);
}

void USGAISpeechInputComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': EndPlay; ready=%d, listening=%d."),
           *GetNameSafe(this), bIsReady, bIsListening);

    if (Processor)
    {
        Processor->Uninitialize();
        Processor = nullptr;
    }

    if (Recognizer)
    {
        Recognizer->Uninitialize();
        Recognizer = nullptr;
    }

    bIsReady = false;
    bIsListening = false;

    Super::EndPlay(EndPlayReason);
}

void USGAISpeechInputComponent::StartListening()
{
    if (!bIsReady || !Processor)
    {
        UE_LOG(LogSpeechRecognizer, Warning,
               TEXT("SpeechInputComponent '%s': StartListening rejected; ready=%d, processor=%d."), *GetNameSafe(this),
               bIsReady, Processor != nullptr);
        return;
    }

    if (bIsListening)
    {
        UE_LOG(LogSpeechRecognizer, Verbose,
               TEXT("SpeechInputComponent '%s': StartListening ignored; already listening."), *GetNameSafe(this));
        return;
    }

    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': starting capture."), *GetNameSafe(this));

    AccumulatedTranscription.Empty();
    CurrentSegment.Empty();

    FOnSpeechToTextStartedDelegate StartedDelegate;
    StartedDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USGAISpeechInputComponent, OnCaptureStarted));

    FOnSpeechToTextStoppedDelegate StoppedDelegate;
    StoppedDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USGAISpeechInputComponent, OnCaptureStopped));

    FOnSpeechToTextErrorDelegate ErrorDelegate;
    ErrorDelegate.BindUFunction(this, GET_FUNCTION_NAME_CHECKED(USGAISpeechInputComponent, OnCaptureError));

    FOnSpeechToTextTranscriptionDelegate TranscriptionDelegate;
    TranscriptionDelegate.BindUFunction(this,
                                        GET_FUNCTION_NAME_CHECKED(USGAISpeechInputComponent, OnCaptureTranscription));

    Processor->StartCapture(StartedDelegate, StoppedDelegate, ErrorDelegate, TranscriptionDelegate);
}

void USGAISpeechInputComponent::StopListening()
{
    // Clear the logical state at request time so a lost native stopped callback
    // cannot permanently block future StartListening calls. Native shutdown is
    // still performed asynchronously by the processor/recognizer.
    bIsListening = false;

    if (Processor)
    {
        UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': stopping capture."), *GetNameSafe(this));
        Processor->StopCapture();
    }
    else
    {
        UE_LOG(LogSpeechRecognizer, Warning,
               TEXT("SpeechInputComponent '%s': StopListening ignored; processor is unavailable."), *GetNameSafe(this));
    }
}

// --- Private delegate handlers ---

void USGAISpeechInputComponent::OnRecognizerInitialized(bool bSuccess)
{
    UE_LOG(LogSpeechRecognizer, Verbose,
           TEXT("SpeechInputComponent '%s': recognizer initialization completed; success=%d."), *GetNameSafe(this),
           bSuccess);

    if (bSuccess)
    {
        Processor = NewObject<USGAISpeechProcessor>(this);
        bSuccess = Processor->Initialize(Recognizer);

        if (!bSuccess)
        {
            UE_LOG(LogSpeechRecognizer, Warning,
                   TEXT("SpeechInputComponent '%s': speech processor failed to initialize."), *GetNameSafe(this));
            Processor = nullptr;
        }
    }
    else
    {
        UE_LOG(LogSpeechRecognizer, Warning, TEXT("SpeechInputComponent '%s': recognizer failed to initialize."),
               *GetNameSafe(this));
    }

    bIsReady = bSuccess;
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': ready=%d."), *GetNameSafe(this), bIsReady);
    OnInitialized.Broadcast(bSuccess);
}

void USGAISpeechInputComponent::OnCaptureStarted()
{
    bIsListening = true;
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': capture started."), *GetNameSafe(this));
    OnStarted.Broadcast();
}

void USGAISpeechInputComponent::OnCaptureStopped()
{
    bIsListening = false;
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechInputComponent '%s': capture stopped."), *GetNameSafe(this));

    OnStopped.Broadcast();
}

void USGAISpeechInputComponent::OnCaptureError(int ErrorCode)
{
    UE_LOG(LogSpeechRecognizer, Warning, TEXT("SpeechInputComponent '%s': capture error=%d."), *GetNameSafe(this),
           ErrorCode);

    bIsListening = false;

    if (Processor)
    {
        // Errors do not guarantee that the native recognizer has stopped.
        // Explicitly tear down the active session before exposing the error.
        Processor->StopCapture();
    }

    OnError.Broadcast(ErrorCode);
}

void USGAISpeechInputComponent::OnCaptureTranscription(bool bIsFinal, const FString &Transcription)
{
    UE_LOG(LogSpeechRecognizer, Verbose,
           TEXT("SpeechInputComponent '%s': transcription received; final=%d, length=%d, text=\"%s\"."),
           *GetNameSafe(this), bIsFinal, Transcription.Len(), *Transcription);

    if (!Transcription.IsEmpty())
    {
        if (bIsFinal)
        {
            AccumulatedTranscription += Transcription;
        }
        else
        {
            CurrentSegment = Transcription;
        }
    }

    OnTranscription.Broadcast(bIsFinal, Transcription);
}
