// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "EnergyVAD.h"
#include "ISGAISpeechRecognizer.h"

/**
 * HTTP-based ASR provider.
 *
 * Sends audio to any speech-to-text HTTP endpoint and parses the JSON response.
 * All configuration is read from [ASRProvider] section in DefaultEngine.ini.
 *
 * Two modes:
 *   EnableVAD=true  — listens continuously, sends when silence detected
 *   EnableVAD=false — buffers audio until Stop() is called (push-to-talk)
 */
class HTTPASR_API FHttpASRProvider : public ISGAISpeechRecognizer
{
  public:
    FHttpASRProvider();
    virtual ~FHttpASRProvider() override;

    virtual bool Initialize(const FSGAISpeechRecognizerSettings &Settings) override;
    virtual void Destroy() override;
    virtual bool Start(const SpeechToTextStartedCallbackFn &OnStarted, const SpeechToTextStoppedCallbackFn &OnStopped,
                       const SpeechToTextErrorCallbackFn &OnError,
                       const SpeechToTextEventCallbackFn &OnTranscription) override;
    virtual bool ProcessAudio(const uint8 *Bytes, const uint32 NumBytes) override;
    virtual void Stop() override;

  private:
    void ReadConfigFromINI();
    TArray<uint8> EncodeAsWAV(const TArray<uint8> &PCMData) const;
    void SendTranscriptionRequest(TArray<uint8> &&WAVData);
    FString ExtractTextFromJSON(TSharedPtr<class FJsonValue> RootValue, const FString &DotPath) const;
    FString BuildURL() const;

    // Callbacks (stored per-session)
    SpeechToTextStartedCallbackFn OnStartedCallback;
    SpeechToTextStoppedCallbackFn OnStoppedCallback;
    SpeechToTextErrorCallbackFn OnErrorCallback;
    SpeechToTextEventCallbackFn OnTranscriptionCallback;

    // VAD
    TUniquePtr<SGAISpeechRecognizer::FEnergyVAD> VAD;

    // Config
    FString Protocol;
    FString Host;
    int32 Port = 0;
    FString Path;
    FString AuthToken;
    FString AuthPrefix;
    bool bRawBinary = false;
    FString AudioFieldName;
    FString AudioFileName;
    FString ResponseTextPath;
    float TimeoutSeconds = 10.0f;
    bool bEnableVAD = true;

    // Push-to-talk buffer
    TArray<uint8> AudioBuffer;

    // State
    bool bIsInitialized = false;
    bool bIsListening = false;
    bool bSpeechStartedFired = false;

    // Thread safety
    FCriticalSection AudioLock;

    // Audio constants
    static constexpr int32 SampleRate = 16000;
    static constexpr int32 NumChannels = 1;
    static constexpr int32 BitsPerSample = 16;
};
