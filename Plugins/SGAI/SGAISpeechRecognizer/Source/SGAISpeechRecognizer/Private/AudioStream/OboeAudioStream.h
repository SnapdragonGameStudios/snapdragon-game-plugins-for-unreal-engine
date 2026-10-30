// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "HAL/Platform.h"

#if PLATFORM_ANDROID
#include "AudioCaptureCore.h"
#include "IAudioStream.h"
#include "oboe/Oboe.h"

namespace SGAISpeechRecognizer
{

class FOboeAudioStream : public IAudioStream, public oboe::AudioStreamCallback
{
  public:
    FOboeAudioStream() = default;

    virtual bool OpenStream() override;
    virtual void CloseStream() override;
    virtual bool StopCapture() override;
    virtual bool StartCapture(const IAudioStream::AudioStreamCallback &func,
                              AudioStreamErrorCallback OnError = nullptr) override;
    virtual void OnAudioCapture(void *InBuffer, uint32 InBufferFrames, double StreamTime, bool bOverflow);

  private:
    virtual oboe::DataCallbackResult onAudioReady(oboe::AudioStream *oboeStream, void *audioData, int32 numFrames);
    virtual void onErrorAfterClose(oboe::AudioStream *oboeStream, oboe::Result Error) override;
    void ReportCaptureError(int32 ErrorCode);

  private:
    IAudioStream::AudioStreamCallback OnCapture;
    FCriticalSection CaptureCallbackCS;
    AudioStreamErrorCallback OnCaptureError;
    FCriticalSection ErrorCallbackCS;
    int32 NumChannels = 1;
    int32 SampleRate = 16000;

    TUniquePtr<oboe::AudioStream> InputOboeStream;
};

} // namespace SGAISpeechRecognizer

#endif
