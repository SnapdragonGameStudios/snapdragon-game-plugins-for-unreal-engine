// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ISGAITextToSpeech.h"

#include <atomic>

DECLARE_LOG_CATEGORY_EXTERN(LogSGAIHttpTTS, Log, All);

/** Text-to-speech provider that synthesizes audio via an HTTP endpoint.
 *
 *  Supports two API styles (selected by the "api_style" config key):
 *   - "elevenlabs": POST {api_base}/text-to-speech/{voice_id}?output_format=pcm_{rate},
 *                   header xi-api-key, body {"text":..., "model_id":...}.
 *   - "openai":     POST {api_base}/audio/speech, header Authorization: Bearer,
 *                   body {"model":..., "input":..., "voice":..., "response_format":...}.
 *
 *  With format=pcm the response is raw little-endian 16-bit PCM mono, ready to play
 *  via USoundWaveProcedural without any decoder. */
class HttpTTS : public ISGAITextToSpeech
{
  public:
    virtual ~HttpTTS() override;

    virtual bool Initialize(const FTTSConfigurationSettings &ConfigurationSettings) override;
    virtual void Destroy() override;
    virtual void Speak(const FString &Text, const TTSStartCallbackFn &OnStart,
                       const TTSAudioDataAvailableCallbackFn &OnAudioData, const TTSCompleteCallbackFn &OnComplete,
                       const TTSErrorCallbackFn &OnError) override;
    virtual void Stop() override;

  private:
    // Config
    FString ApiBase;
    FString ApiKey;
    FString VoiceId;
    FString ModelId;
    FString Format;
    FString ApiStyle;
    int32 SampleRate = 44100;
    int32 TimeoutSeconds = 30;

    std::atomic<bool> bAbortRequested{false};

    /** Builds the request URL based on the API style and format. */
    FString BuildUrl() const;

    /** Builds the JSON request body for the given text and API style. */
    FString BuildBody(const FString &Text) const;
};
