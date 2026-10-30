// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "VoiceCaptureAudioStream.h"

#include "AudioCaptureCore.h"
#include "Interfaces/VoiceCapture.h"
#include "SGAISpeechRecognizer.h"
#include "VoiceModule.h"

namespace SGAISpeechRecognizer
{
constexpr int PCM_SAMPLE_RATE = 16000;
constexpr int NUM_CHANNELS = 1;
constexpr float VOICE_CAPTURE_DELAY = 0.06f;

FVoiceCaptureAudioStream::~FVoiceCaptureAudioStream()
{
    CloseStream();
}

//
//
bool FVoiceCaptureAudioStream::Init()
{

    return true;
}

//
//
void FVoiceCaptureAudioStream::Stop()
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: stop requested."));

    bExit = true;
    bStopCapture = true;
    if (event != nullptr)
    {
        event->Trigger();
    }
}

//
// Called after thread has finished. Performing cleanup
void FVoiceCaptureAudioStream::Exit()
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: worker thread exiting."));

    bExit = false;
    bStopCapture = false;
}

bool FVoiceCaptureAudioStream::OpenStream()
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: opening stream."));

    bExit = false;
    bStopCapture = false;

    if (thread == nullptr)
    {
        event = FPlatformProcess::GetSynchEventFromPool(false);
        if (event != nullptr)
        {
            thread = FRunnableThread::Create(this, TEXT("VoiceCaptureAudioStreamThread"));
            if (thread == nullptr)
            {
                UE_LOG(LogSpeechRecognizer, Error, TEXT("VoiceCaptureAudioStream: failed to create worker thread."));
                FPlatformProcess::ReturnSynchEventToPool(event);
                event = nullptr;
            }
        }
    }

    const bool bOpened = thread != nullptr;
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: open completed; success=%d."), bOpened);
    return bOpened;
}

void FVoiceCaptureAudioStream::CloseStream()
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: closing stream."));

    Stop();
    if (thread != nullptr)
    {
        thread->WaitForCompletion();
        delete thread;
        thread = nullptr;
    }

    FPlatformProcess::ReturnSynchEventToPool(event);
    event = nullptr;

    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: close completed."));
}

//
// StartCapture
bool FVoiceCaptureAudioStream::StartCapture(const IAudioStream::AudioStreamCallback &func,
                                            AudioStreamErrorCallback OnError)
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: start capture requested."));

    if (event == nullptr || thread == nullptr)
    {
        UE_LOG(LogSpeechRecognizer, Warning,
               TEXT("VoiceCaptureAudioStream: start capture rejected; stream is not open."));
        if (OnError)
        {
            OnError(-1);
        }
        return false;
    }

    FScopeLock Lock(&CS);
    this->OnDataAvailable = func;
    OnCaptureError = MoveTemp(OnError);
    bStopCapture = false;
    event->Trigger();

    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: start capture accepted."));
    return true;
}

//
//
bool FVoiceCaptureAudioStream::StopCapture()
{
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: stop capture requested."));

    bStopCapture = true;
    return true;
}

bool ReadAllBytes(TSharedPtr<IVoiceCapture, ESPMode::ThreadSafe> &VoiceCapture, TArray<uint8> &VoiceData,
                  const int VoiceDataSize, IAudioStream::AudioStreamCallback &OnDataAvailableCallback)
{
    uint32 BytesAvailable = 0;

    EVoiceCaptureState::Type captureState = VoiceCapture->GetCaptureState(BytesAvailable);
    if (captureState != EVoiceCaptureState::Ok && captureState != EVoiceCaptureState::NoData)
    {
        return false;
    }
    if (captureState == EVoiceCaptureState::Type::Ok)
    {
        int32 Remaining = BytesAvailable;
        while (Remaining > 0)
        {
            uint32 BytesRead = 0;
            EVoiceCaptureState::Type state = VoiceCapture->GetVoiceData(VoiceData.GetData(), VoiceDataSize, BytesRead);
            if ((EVoiceCaptureState::Type::Ok == state) && (BytesRead > 0))
            {
                VoiceData.SetNum(BytesRead, EAllowShrinking::No);
                if (OnDataAvailableCallback != nullptr)
                {
                    OnDataAvailableCallback(VoiceData.GetData(), BytesRead);
                }
                Remaining -= BytesRead;
            }
            else
            {
                if (state != EVoiceCaptureState::Ok && state != EVoiceCaptureState::NoData)
                {
                    return false;
                }
                break;
            }
        }
    }

    return true;
}

//
//
uint32 FVoiceCaptureAudioStream::Run()
{
    const uint32 ThreadId = FPlatformTLS::GetCurrentThreadId();
    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: worker thread started; thread=%u."),
           ThreadId);

    TArray<uint8> VoiceData;
    TSharedPtr<IVoiceCapture, ESPMode::ThreadSafe> VoiceCapture = nullptr;

    while (true)
    {
        event->Wait();

        if (bExit)
        {
            UE_LOG(LogSpeechRecognizer, VeryVerbose,
                   TEXT("VoiceCaptureAudioStream: worker received exit request; thread=%u."), ThreadId);
            break;
        }

        SGAISpeechRecognizer::IAudioStream::AudioStreamCallback OnDataAvailableCallback = nullptr;
        AudioStreamErrorCallback OnErrorCallback;

        {
            FScopeLock Lock(&CS);
            OnDataAvailableCallback = this->OnDataAvailable;
            OnErrorCallback = OnCaptureError;
        }

        if (bStopCapture)
        {
            continue;
        }

        // Create on demand so failures can be reported to the current request and retried later.
        if (!VoiceCapture && FVoiceModule::IsAvailable() && FVoiceModule::Get().IsVoiceEnabled())
        {
            VoiceCapture = FVoiceModule::Get().CreateVoiceCapture("", PCM_SAMPLE_RATE, NUM_CHANNELS);
        }
        if (!VoiceCapture)
        {
            UE_LOG(LogSpeechRecognizer, Error,
                   TEXT("VoiceCaptureAudioStream: microphone unavailable or voice capture disabled; thread=%u."),
                   ThreadId);
            if (OnErrorCallback)
            {
                OnErrorCallback(-1);
            }
            continue;
        }

        {
            if (VoiceCapture != nullptr)
            {
                const int32 VoiceDataSize = VoiceCapture->GetBufferSize();
                if (VoiceDataSize <= 0)
                {
                    UE_LOG(LogSpeechRecognizer, Error,
                           TEXT("VoiceCaptureAudioStream: invalid microphone buffer size=%d; thread=%u."),
                           VoiceDataSize, ThreadId);
                    VoiceCapture.Reset();
                    if (OnErrorCallback)
                    {
                        OnErrorCallback(-1);
                    }
                    continue;
                }
                VoiceData.SetNum(VoiceDataSize);
                if (!VoiceCapture->Start())
                {
                    UE_LOG(LogSpeechRecognizer, Error,
                           TEXT("VoiceCaptureAudioStream: microphone failed to start; thread=%u."), ThreadId);
                    VoiceCapture.Reset();
                    if (OnErrorCallback)
                    {
                        OnErrorCallback(-1);
                    }
                    continue;
                }

                bool bCaptureFailed = false;
                while (true)
                {
                    if (bExit || bStopCapture)
                    {
                        break;
                    }

                    if (!ReadAllBytes(VoiceCapture, VoiceData, VoiceDataSize, OnDataAvailableCallback))
                    {
                        bCaptureFailed = true;
                        break;
                    }
                    FPlatformProcess::Sleep(VOICE_CAPTURE_DELAY);
                }

                if (!bCaptureFailed)
                {
                    ReadAllBytes(VoiceCapture, VoiceData, VoiceDataSize, OnDataAvailableCallback);
                }
                VoiceCapture->Stop();
                if (bCaptureFailed)
                {
                    VoiceCapture.Reset();
                    UE_LOG(LogSpeechRecognizer, Error,
                           TEXT("VoiceCaptureAudioStream: microphone capture failed while reading audio; thread=%u."),
                           ThreadId);
                    if (!bExit && !bStopCapture && OnErrorCallback)
                    {
                        OnErrorCallback(-1);
                    }
                }
            }
        }
    }

    UE_LOG(LogSpeechRecognizer, VeryVerbose, TEXT("VoiceCaptureAudioStream: worker thread stopped; thread=%u."),
           ThreadId);
    return 0;
}
} // namespace SGAISpeechRecognizer
