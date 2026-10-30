// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "SGAISpeechRecognizer.h"
#include "Async/Async.h"
#include "ISGAISpeechRecognizerModuleInterface.h"

DEFINE_LOG_CATEGORY(LogSpeechRecognizer);

//
//
ISGAISpeechRecognizer::~ISGAISpeechRecognizer()
{
}

//
//
USGAISpeechRecognizer::USGAISpeechRecognizer() = default;

//
//
USGAISpeechRecognizer::~USGAISpeechRecognizer() = default;

//
//
USGAISpeechRecognizer::USGAISpeechRecognizer(FVTableHelper &Helper) : UObject(Helper)
{
}

//
//
void USGAISpeechRecognizer::BeginDestroy()
{
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechRecognizer::BeginDestroy"));

    Uninitialize();

    Super::BeginDestroy();
}

//
//
void USGAISpeechRecognizer::Initialize(FSGAISpeechRecognizerSettings Configuration,
                                       const FSpeechToTextOnInitializedDelegate &OnConnected)
{
    check(IsInGameThread());
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechRecognizer::Initialize"));
    if (HasAnyFlags(RF_BeginDestroyed | RF_FinishDestroyed) || (CleanupTask.IsValid() && !CleanupTask.IsReady()))
    {
        OnConnected.ExecuteIfBound(false);
        return;
    }

    if (SpeechRecognizerImpl == nullptr)
    {
        CleanupTask = TFuture<void>();
        SpeechRecognizerImpl = GetSpeechRecognizerInstance();
        if (!SpeechRecognizerImpl)
        {
            AsyncTask(ENamedThreads::GameThread, [OnConnected]() { OnConnected.ExecuteIfBound(false); });
            return;
        }

        TWeakObjectPtr<USGAISpeechRecognizer> WeakThis(this);
        InitializationTask = Async(EAsyncExecution::Thread,
                                   [Recognizer = SpeechRecognizerImpl.Get(), Configuration, OnConnected, WeakThis]() {
                                       bool isInitialized = false;
                                       if (Recognizer != nullptr)
                                       {
                                           isInitialized = Recognizer->Initialize(Configuration);
                                       }
                                       AsyncTask(ENamedThreads::GameThread, [WeakThis, OnConnected, isInitialized]() {
                                           USGAISpeechRecognizer *RecognizerObject = WeakThis.Get();
                                           if (IsRecognizerValid(RecognizerObject))
                                           {
                                               OnConnected.ExecuteIfBound(isInitialized);
                                           }
                                       });
                                       return isInitialized;
                                   });
    }
}

//
//
void USGAISpeechRecognizer::Uninitialize()
{
    check(IsInGameThread());
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechRecognizer::Uninitialize"));
    bSessionActive = false;

    if (!SpeechRecognizerImpl)
    {
        // Repeated cleanup must retain the existing completion fence.
        return;
    }

    // Moving ownership keeps raw pointers used by initialization/stop alive.
    // This task never accesses a UObject or needs the game thread to complete.
    CleanupTask = Async(EAsyncExecution::Thread,
                        [Recognizer = MoveTemp(SpeechRecognizerImpl), Initialization = MoveTemp(InitializationTask),
                         Stop = MoveTemp(StopTask)]() mutable {
                            if (Initialization.IsValid())
                            {
                                Initialization.Wait();
                            }
                            if (Stop.IsValid())
                            {
                                Stop.Wait();
                            }
                            Recognizer->Destroy();
                            // Run the native destructor before the future becomes ready.
                            Recognizer.Reset();
                        });
}

//
//
bool USGAISpeechRecognizer::IsReadyForFinishDestroy()
{
    return (!CleanupTask.IsValid() || CleanupTask.IsReady()) && Super::IsReadyForFinishDestroy();
}

bool USGAISpeechRecognizer::IsRecognizerValid(const USGAISpeechRecognizer *RecognizerObject)
{
    return RecognizerObject != nullptr && RecognizerObject->SpeechRecognizerImpl != nullptr;
}

bool USGAISpeechRecognizer::IsStopping() const
{
    check(IsInGameThread());
    return StopTask.IsValid() && !StopTask.IsReady();
}

//
//
bool USGAISpeechRecognizer::IsInitialized() const
{
    check(IsInGameThread());
    return SpeechRecognizerImpl != nullptr && InitializationTask.IsValid() && InitializationTask.IsReady() &&
           InitializationTask.Get();
}

//
//
bool USGAISpeechRecognizer::Start(const FOnSpeechToTextStartedDelegate &OnStarted,
                                  const FOnSpeechToTextStoppedDelegate &OnStopped,
                                  const FOnSpeechToTextErrorDelegate &OnError,
                                  const FOnSpeechToTextTranscriptionDelegate &OnTranscription)
{
    check(IsInGameThread());
    if (!IsInitialized() || IsStopping() || bSessionActive)
    {
        OnError.ExecuteIfBound(200);
        return false;
    }
    StopTask = TFuture<void>();
    bSessionActive = true;

    TWeakObjectPtr<USGAISpeechRecognizer> WeakThis(this);
    const bool bAccepted = SpeechRecognizerImpl->Start(
        [WeakThis, OnStarted]() {
            // Started,
            AsyncTask(ENamedThreads::GameThread, [WeakThis, OnStarted]() {
                USGAISpeechRecognizer *RecognizerObject = WeakThis.Get();
                if (IsRecognizerValid(RecognizerObject))
                {
                    OnStarted.ExecuteIfBound();
                }
            });
        },
        [WeakThis, OnStopped]() {
            // Stopped,
            AsyncTask(ENamedThreads::GameThread, [WeakThis, OnStopped]() {
                USGAISpeechRecognizer *RecognizerObject = WeakThis.Get();
                if (IsRecognizerValid(RecognizerObject))
                {
                    OnStopped.ExecuteIfBound();
                }
            });
        },
        [WeakThis, OnError](int id) {
            // Error,
            AsyncTask(ENamedThreads::GameThread, [WeakThis, OnError, id]() {
                USGAISpeechRecognizer *RecognizerObject = WeakThis.Get();
                if (IsRecognizerValid(RecognizerObject))
                {
                    // An error does not guarantee native cleanup. Require Stop() before another Start().
                    OnError.ExecuteIfBound(id);
                }
            });
        },
        [WeakThis, OnTranscription](const bool isFinal, const FString &text) {
            AsyncTask(ENamedThreads::GameThread, [WeakThis, OnTranscription, isFinal, text]() {
                USGAISpeechRecognizer *RecognizerObject = WeakThis.Get();
                if (IsRecognizerValid(RecognizerObject))
                {
                    OnTranscription.ExecuteIfBound(isFinal, text);
                }
            });
        });
    if (!bAccepted)
    {
        bSessionActive = false;
        OnError.ExecuteIfBound(200);
        return false;
    }
    return true;
}

//
//
bool USGAISpeechRecognizer::ProcessAudio(const TArray<uint8> &bytes)
{
    return ProcessAudio(bytes.GetData(), bytes.Num());
}

//
//
bool USGAISpeechRecognizer::ProcessAudio(const uint8 *bytes, const uint32 numBytes)
{
    UE_LOG(LogSpeechRecognizer, Verbose, TEXT("SpeechRecognizer::ProcessAudio"));
    if (SpeechRecognizerImpl != nullptr && numBytes > 0 && bytes != nullptr)
    {
        return SpeechRecognizerImpl->ProcessAudio(bytes, numBytes);
    }
    return false;
}

//
//
void USGAISpeechRecognizer::Stop()
{
    check(IsInGameThread());
    if (!IsInitialized() || IsStopping() || !bSessionActive)
    {
        return;
    }

    bSessionActive = false;
    StopTask = Async(EAsyncExecution::Thread, [Recognizer = SpeechRecognizerImpl.Get()]() {
        if (Recognizer != nullptr)
        {
            Recognizer->Stop();
        }
    });
}
