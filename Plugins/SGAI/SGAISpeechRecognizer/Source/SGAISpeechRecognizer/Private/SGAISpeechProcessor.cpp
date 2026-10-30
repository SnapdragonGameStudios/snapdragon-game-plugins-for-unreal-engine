// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAISpeechProcessor.h"
#include "Async/Async.h"
#include "Engine/Engine.h"

#if PLATFORM_WINDOWS
#include "AudioStream/VoiceCaptureAudioStream.h"
#elif PLATFORM_ANDROID
#include "AudioStream/OboeAudioStream.h"
#endif

//
//
bool USGAISpeechProcessor::Initialize(USGAISpeechRecognizer *speechRecgonizer)
{
    check(IsInGameThread());
    if (!IsValid(speechRecgonizer))
    {
        return false;
    }

    if (SpeechRecognizerObj == nullptr)
    {
        if (GEngine != nullptr && GetWorld() != nullptr)
        {
            GEngine->Exec(GetWorld(), TEXT("voice.MicNoiseGateThreshold  0"));
            GEngine->Exec(GetWorld(), TEXT("voice.SilenceDetectionThreshold 0"));
        }

        this->SpeechRecognizerObj = speechRecgonizer;
#if PLATFORM_WINDOWS
        audioStream = MakeUnique<SGAISpeechRecognizer::FVoiceCaptureAudioStream>();
#elif PLATFORM_ANDROID
        audioStream = MakeUnique<SGAISpeechRecognizer::FOboeAudioStream>();
#endif
        if (!audioStream->OpenStream())
        {
            audioStream.Reset();
            SpeechRecognizerObj = nullptr;
            return false;
        }
        return true;
    }

    return false;
}

//
//
void USGAISpeechProcessor::Uninitialize()
{
    check(IsInGameThread());
    if (audioStream != nullptr)
    {
        // Close drains the capture callbacks before their recognizer reference is released.
        audioStream->CloseStream();
        audioStream.Reset();
    }

    if (IsValid(SpeechRecognizerObj))
    {
        SpeechRecognizerObj->Stop();
    }
    SpeechRecognizerObj = nullptr;
}

//
//
void USGAISpeechProcessor::StartCapture(const FOnSpeechToTextStartedDelegate &OnStarted,
                                         const FOnSpeechToTextStoppedDelegate &OnStopped,
                                         const FOnSpeechToTextErrorDelegate &OnError,
                                         const FOnSpeechToTextTranscriptionDelegate &OnTranscription)
{
    check(IsInGameThread());

    if (!SpeechRecognizerObj)
    {
        OnError.ExecuteIfBound(200);
        return;
    }

    // Start checks initialization and pending Stop independently before accepting capture.
    if (!SpeechRecognizerObj->Start(OnStarted, OnStopped, OnError, OnTranscription))
    {
        return;
    }

    const bool bCaptureStarted =
        audioStream != nullptr &&
        audioStream->StartCapture(
            [this](const uint8 *bytes, const uint32 numBytes) {
                if (SpeechRecognizerObj)
                {
                    SpeechRecognizerObj->ProcessAudio(bytes, numBytes);
                }
            },
            [OnError](int32 ErrorCode) {
                // Audio backends report failures from worker/error threads.
                AsyncTask(ENamedThreads::GameThread, [OnError, ErrorCode]() {
                    OnError.ExecuteIfBound(ErrorCode);
                });
            });

    if (!bCaptureStarted)
    {
        // Recognition was accepted before microphone startup. Roll it back so the
        // recognizer does not remain active without an audio producer.
        SpeechRecognizerObj->Stop();
    }
}

//
//
void USGAISpeechProcessor::StopCapture()
{
    check(IsInGameThread());

    if (audioStream != nullptr)
    {
        audioStream->StopCapture();
    }

    if (SpeechRecognizerObj != nullptr)
    {
        SpeechRecognizerObj->Stop();
    }
}

//
//
void USGAISpeechProcessor::BeginDestroy()
{
    Uninitialize();

    Super::BeginDestroy();
}

//
//
void USGAISpeechProcessor::FinishDestroy()
{
    audioStream.Reset();
    Super::FinishDestroy();
}
