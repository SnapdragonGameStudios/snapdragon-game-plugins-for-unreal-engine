// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "TextToSpeechEngine.h"
#include "Async/Async.h"
#include "Sound/SoundWaveProcedural.h"

DEFINE_LOG_CATEGORY(LogSGAITextToSpeech);

namespace
{
namespace TextToSpeechEngineUtils
{
USoundWaveProcedural *ConstructSoundWaveObject()
{
    USoundWaveProcedural *SoundWave = NewObject<USoundWaveProcedural>(USoundWaveProcedural::StaticClass());
    if (SoundWave)
    {
        SoundWave->NumChannels = 1;
        SoundWave->Duration = INDEFINITELY_LOOPING_DURATION;
        SoundWave->bLooping = false;
        SoundWave->bCanProcessAsync = true;
        SoundWave->SoundGroup = SOUNDGROUP_Voice;
        SoundWave->VirtualizationMode = EVirtualizationMode::PlayWhenSilent;
    }

    return SoundWave;
}

} // namespace TextToSpeechEngineUtils
} // namespace

ISGAITextToSpeech::~ISGAITextToSpeech()
{
}

UTextToSpeechEngine::UTextToSpeechEngine() = default;
UTextToSpeechEngine::~UTextToSpeechEngine() = default;

UTextToSpeechEngine::UTextToSpeechEngine(FVTableHelper &Helper) : UObject(Helper)
{
}

void UTextToSpeechEngine::BeginDestroy()
{
    Uninitialize();
    Super::BeginDestroy();
}

void UTextToSpeechEngine::Initialize(const FTTSConfigurationSettings &Config, const FOnTTSInitialized &OnInitialized)
{
    Initialize(Config, FOnTTSInitializedNative::CreateLambda(
                           [OnInitialized](bool bIsInitialized) { OnInitialized.ExecuteIfBound(bIsInitialized); }));
}

void UTextToSpeechEngine::Initialize(const FTTSConfigurationSettings &Config,
                                     const FOnTTSInitializedNative &OnInitialized)
{
    if (TextToSpeechImpl == nullptr)
    {
        TextToSpeechImpl = GetTextToSpeechInstance();
        // Store configuration
        ConfigurationSettings = Config;
        IsInitialized = Async(EAsyncExecution::Thread, [this, OnInitialized]() {
            bool isInitialized = false;
            if (TextToSpeechImpl != nullptr)
            {
                isInitialized = TextToSpeechImpl->Initialize(ConfigurationSettings);
                AsyncTask(ENamedThreads::GameThread,
                          [OnInitialized, isInitialized]() { OnInitialized.ExecuteIfBound(isInitialized); });
            }
            return isInitialized;
        });
    }
}

ETTSErrorCode UTextToSpeechEngine::Speak(const FString &Text, UAudioComponent *audioComponent,
                                         const FOnTTSError &OnError)
{
    ETTSErrorCode Result = ETTSErrorCode::NotInitialized;

    if (TextToSpeechImpl != nullptr)
    {
        if (!Text.IsEmpty())
        {
            SoundWave = TextToSpeechEngineUtils::ConstructSoundWaveObject();
            if (SoundWave != nullptr)
            {
                SoundWave->SetSampleRate(ConfigurationSettings.SampleRate);
                SoundWave->OnSoundWaveProceduralUnderflow.BindUObject(this,
                                                                      &UTextToSpeechEngine::OnSoundWaveDataUnderflow);
            }

            bSynthesisComplete = false;

            if (audioComponent)
            {
                ActiveAudioComponent = audioComponent;
                audioComponent->SetSound(SoundWave);
                audioComponent->SetVolumeMultiplier(1);
                audioComponent->Play();
            }

            USoundWaveProcedural *LocalSoundWave = SoundWave;

            AsyncTask(ENamedThreads::AnyBackgroundHiPriTask, [this, Text, OnError, LocalSoundWave]() {
                if (TextToSpeechImpl != nullptr)
                {
                    // Stop ?
                    TextToSpeechImpl->Speak(
                        Text,
                        [this](int code, int, int) {
                            // start
                            AsyncTask(ENamedThreads::GameThread, [this]() {});
                        },
                        [this, LocalSoundWave](const uint8 *bytes, const uint32 num) {
                            TArray<uint8> AudioChunk;
                            AudioChunk.SetNumUninitialized(num);
                            FMemory::Memcpy(AudioChunk.GetData(), bytes, num);
                            AsyncTask(ENamedThreads::GameThread, [LocalSoundWave, AudioChunk]() {
                                LocalSoundWave->QueueAudio(AudioChunk.GetData(), AudioChunk.Num());
                            });
                        },
                        [this, LocalSoundWave]() {
                            // complete
                            bSynthesisComplete = true;
                            AsyncTask(ENamedThreads::GameThread,
                                      [this, LocalSoundWave]() { StopAudioIfDrained(LocalSoundWave); });
                        },
                        [this, OnError](int code) {
                            AsyncTask(ENamedThreads::GameThread, [OnError, code]() { OnError.ExecuteIfBound(code); });
                        });
                }
            });
            Result = ETTSErrorCode::Success;
        }
        else
        {
            Result = ETTSErrorCode::InvalidParameter;
        }
    }
    else
    {
        Result = ETTSErrorCode::NotInitialized;
    }

    return Result;
}

void UTextToSpeechEngine::Stop()
{
    AsyncTask(ENamedThreads::AnyBackgroundHiPriTask, [this]() {
        if (TextToSpeechImpl != nullptr)
        {
            TextToSpeechImpl->Stop();
        }
    });
}

void UTextToSpeechEngine::OnSoundWaveDataUnderflow(USoundWaveProcedural *InSoundWave, int32 BytesNeeded)
{
    // Cheap, thread-safe checks first so we don't hop to the game thread on every underflow -
    // this delegate can fire repeatedly while the stream is still mid-flight.
    if (!bSynthesisComplete || InSoundWave == nullptr || InSoundWave->GetAvailableAudioByteCount() > 0)
    {
        UE_LOG(LogSGAITextToSpeech, Verbose,
               TEXT("TTS underflow ignored: synthesisComplete=%d bytesAvailable=%d (still streaming)"),
               (bool)bSynthesisComplete, InSoundWave ? InSoundWave->GetAvailableAudioByteCount() : -1);
        return;
    }

    UE_LOG(LogSGAITextToSpeech, Verbose,
           TEXT("TTS underflow: synthesis complete and buffer drained, dispatching stop check"));
    AsyncTask(ENamedThreads::GameThread, [this, InSoundWave]() { StopAudioIfDrained(InSoundWave); });
}

void UTextToSpeechEngine::StopAudioIfDrained(USoundWaveProcedural *InSoundWave)
{
    if (!bSynthesisComplete || InSoundWave == nullptr || InSoundWave->GetAvailableAudioByteCount() > 0)
    {
        return;
    }

    UAudioComponent *AudioComponent = ActiveAudioComponent.Get();
    if (AudioComponent != nullptr && AudioComponent->Sound.Get() == InSoundWave)
    {
        UE_LOG(LogSGAITextToSpeech, Verbose,
               TEXT("TTS stop detected: stopping audio component now that stream has drained"));
        AudioComponent->Stop();
    }
}

void UTextToSpeechEngine::Uninitialize()
{
    if (IsInitialized.IsValid())
    {
        IsInitialized.Wait();
    }

    if (TextToSpeechImpl != nullptr)
    {
        TextToSpeechImpl->Destroy();
        TextToSpeechImpl.Reset();
    }
}
