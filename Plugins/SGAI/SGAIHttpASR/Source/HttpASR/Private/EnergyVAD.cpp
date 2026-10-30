// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "EnergyVAD.h"
#include "HAL/PlatformTime.h"

namespace SGAISpeechRecognizer
{

FEnergyVAD::FEnergyVAD(const FVADConfig &InConfig) : Config(InConfig)
{
    PreSpeechCapacityBytes = FMath::Max(1, FMath::CeilToInt(Config.PreSpeechBufferSeconds * Config.SampleRate)) * 2;
    PreSpeechRing.SetNumZeroed(PreSpeechCapacityBytes);
    PreSpeechWritePos = 0;
    bPreSpeechFull = false;
}

void FEnergyVAD::ProcessAudioBytes(const uint8 *Bytes, uint32 NumBytes)
{
    const int32 NumSamples = NumBytes / 2;
    ProcessAudio(reinterpret_cast<const int16 *>(Bytes), NumSamples);
}

void FEnergyVAD::ProcessAudio(const int16 *Samples, int32 NumSamples)
{
    if (NumSamples <= 0)
        return;

    const double CurrentTime = FPlatformTime::Seconds();
    const uint8 *RawBytes = reinterpret_cast<const uint8 *>(Samples);
    const uint32 NumBytes = NumSamples * 2;

    const float Energy = ComputeRMSEnergy(Samples, NumSamples);
    const bool bIsSpeech = Energy > Config.EnergyThreshold;

    switch (State)
    {
    case EVADState::Idle:
        PushToPreSpeechBuffer(RawBytes, NumBytes);
        if (bIsSpeech)
        {
            State = EVADState::SpeechPending;
            SpeechStartTime = CurrentTime;
        }
        break;

    case EVADState::SpeechPending:
        PushToPreSpeechBuffer(RawBytes, NumBytes);
        if (bIsSpeech)
        {
            if ((CurrentTime - SpeechStartTime) >= Config.SpeechStartThreshold)
            {
                State = EVADState::SpeechActive;
                SpeechBuffer.Reset();
                FlushPreSpeechBuffer();
            }
        }
        else
        {
            State = EVADState::Idle;
        }
        break;

    case EVADState::SpeechActive:
        SpeechBuffer.Append(RawBytes, NumBytes);
        if (!bIsSpeech)
        {
            if (SilenceStartTime == 0.0)
            {
                SilenceStartTime = CurrentTime;
            }
            else if ((CurrentTime - SilenceStartTime) >= Config.SilenceTimeoutSeconds)
            {
                State = EVADState::SpeechEnded;
                SilenceStartTime = 0.0;
            }
        }
        else
        {
            SilenceStartTime = 0.0;
        }
        break;

    case EVADState::SpeechEnded:
        break;
    }
}

float FEnergyVAD::ComputeRMSEnergy(const int16 *Samples, int32 NumSamples) const
{
    if (NumSamples <= 0)
        return 0.0f;

    double SumSquared = 0.0;
    for (int32 i = 0; i < NumSamples; ++i)
    {
        const double Normalized = static_cast<double>(Samples[i]) / 32768.0;
        SumSquared += Normalized * Normalized;
    }

    return static_cast<float>(FMath::Sqrt(SumSquared / NumSamples));
}

void FEnergyVAD::PushToPreSpeechBuffer(const uint8 *Bytes, uint32 NumBytes)
{
    if (PreSpeechCapacityBytes <= 0)
        return;

    for (uint32 i = 0; i < NumBytes; ++i)
    {
        PreSpeechRing[PreSpeechWritePos] = Bytes[i];
        PreSpeechWritePos = (PreSpeechWritePos + 1) % PreSpeechCapacityBytes;
        if (PreSpeechWritePos == 0)
        {
            bPreSpeechFull = true;
        }
    }
}

void FEnergyVAD::FlushPreSpeechBuffer()
{
    if (bPreSpeechFull)
    {
        SpeechBuffer.Append(PreSpeechRing.GetData() + PreSpeechWritePos, PreSpeechCapacityBytes - PreSpeechWritePos);
        SpeechBuffer.Append(PreSpeechRing.GetData(), PreSpeechWritePos);
    }
    else
    {
        SpeechBuffer.Append(PreSpeechRing.GetData(), PreSpeechWritePos);
    }

    PreSpeechWritePos = 0;
    bPreSpeechFull = false;
    FMemory::Memzero(PreSpeechRing.GetData(), PreSpeechCapacityBytes);
}

TArray<uint8> FEnergyVAD::ConsumeSpeechBuffer()
{
    TArray<uint8> Result = MoveTemp(SpeechBuffer);
    SpeechBuffer.Reset();
    return Result;
}

float FEnergyVAD::GetSpeechDurationSeconds() const
{
    return static_cast<float>(SpeechBuffer.Num()) / (Config.SampleRate * 2.0f);
}

void FEnergyVAD::Reset()
{
    State = EVADState::Idle;
    SpeechBuffer.Reset();
    SilenceStartTime = 0.0;
    SpeechStartTime = 0.0;
    PreSpeechWritePos = 0;
    bPreSpeechFull = false;
    FMemory::Memzero(PreSpeechRing.GetData(), PreSpeechCapacityBytes);
}

void FEnergyVAD::SetConfig(const FVADConfig &InConfig)
{
    Config = InConfig;

    const int32 NewCapacity = FMath::Max(1, FMath::CeilToInt(Config.PreSpeechBufferSeconds * Config.SampleRate)) * 2;
    if (NewCapacity != PreSpeechCapacityBytes)
    {
        PreSpeechCapacityBytes = NewCapacity;
        PreSpeechRing.SetNumZeroed(PreSpeechCapacityBytes);
        PreSpeechWritePos = 0;
        bPreSpeechFull = false;
    }
}

} // namespace SGAISpeechRecognizer
