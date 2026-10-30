// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"

namespace SGAISpeechRecognizer
{

struct FVADConfig
{
    float EnergyThreshold = 0.02f;
    float SilenceTimeoutSeconds = 1.2f;
    float SpeechStartThreshold = 0.15f;
    float PreSpeechBufferSeconds = 0.3f;
    int32 SampleRate = 16000;
};

enum class EVADState : uint8
{
    Idle,
    SpeechPending,
    SpeechActive,
    SpeechEnded
};

/**
 * Lightweight energy-based Voice Activity Detector.
 *
 * Processes PCM16 audio and detects speech boundaries using RMS energy.
 * No ML model required — pure math, runs on any platform.
 *
 * Usage:
 *   1. Create with config
 *   2. Call ProcessAudioBytes() with each audio chunk
 *   3. Check GetState() — when SpeechEnded, call ConsumeSpeechBuffer()
 *   4. Call Reset() for the next utterance
 */
class FEnergyVAD
{
  public:
    explicit FEnergyVAD(const FVADConfig &InConfig);

    void ProcessAudio(const int16 *Samples, int32 NumSamples);
    void ProcessAudioBytes(const uint8 *Bytes, uint32 NumBytes);

    EVADState GetState() const
    {
        return State;
    }
    bool IsSpeechActive() const
    {
        return State == EVADState::SpeechActive || State == EVADState::SpeechPending;
    }

    const TArray<uint8> &GetSpeechBuffer() const
    {
        return SpeechBuffer;
    }
    TArray<uint8> ConsumeSpeechBuffer();
    float GetSpeechDurationSeconds() const;

    void Reset();
    void SetConfig(const FVADConfig &InConfig);

  private:
    float ComputeRMSEnergy(const int16 *Samples, int32 NumSamples) const;
    void PushToPreSpeechBuffer(const uint8 *Bytes, uint32 NumBytes);
    void FlushPreSpeechBuffer();

    FVADConfig Config;
    EVADState State = EVADState::Idle;

    TArray<uint8> SpeechBuffer;

    TArray<uint8> PreSpeechRing;
    int32 PreSpeechWritePos = 0;
    int32 PreSpeechCapacityBytes = 0;
    bool bPreSpeechFull = false;

    double SpeechStartTime = 0.0;
    double SilenceStartTime = 0.0;
};

} // namespace SGAISpeechRecognizer
