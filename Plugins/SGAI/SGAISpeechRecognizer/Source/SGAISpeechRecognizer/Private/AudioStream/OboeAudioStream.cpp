// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "OboeAudioStream.h"
#include "CoreMinimal.h"
#include "HAL/Platform.h"

#if PLATFORM_ANDROID

DECLARE_LOG_CATEGORY_EXTERN(LogAndroidAudioStream, Log, All);
DEFINE_LOG_CATEGORY(LogAndroidAudioStream);

namespace SGAISpeechRecognizer
{

oboe::DataCallbackResult FOboeAudioStream::onAudioReady(oboe::AudioStream *oboeStream, void *audioData, int32 numFrames)
{
    OnAudioCapture(audioData, numFrames, 0.0, false);
    return oboe::DataCallbackResult::Continue;
}

bool FOboeAudioStream::OpenStream()
{
    oboe::AudioStreamBuilder StreamBuilder;
    StreamBuilder.setDeviceId(0);
    StreamBuilder.setCallback(this);
    StreamBuilder.setDirection(oboe::Direction::Input);
    StreamBuilder.setSampleRate(SampleRate);
    StreamBuilder.setChannelCount(NumChannels);
    StreamBuilder.setFormat(oboe::AudioFormat::I16);

    oboe::AudioStream *NewStream = nullptr;
    oboe::Result Result = StreamBuilder.openStream(&NewStream);

    bool bSuccess = Result == oboe::Result::OK;

    InputOboeStream.Reset(NewStream);

    if (!bSuccess)
    {
        // Log error on failure.
        FString ErrorString(UTF8_TO_TCHAR(convertToText(Result)));
        UE_LOG(LogAndroidAudioStream, Error, TEXT("Failed to open oboe capture stream: %s"), *ErrorString)
    }

    return bSuccess;
}

void FOboeAudioStream::CloseStream()
{
    {
        FScopeLock Lock(&CaptureCallbackCS);
        OnCapture = nullptr;
    }

    if (InputOboeStream)
    {
        InputOboeStream->close();
        InputOboeStream.Reset();
    }
}

bool FOboeAudioStream::StartCapture(const IAudioStream::AudioStreamCallback &InOnCapture,
                                  AudioStreamErrorCallback OnError)
{
    {
        FScopeLock Lock(&ErrorCallbackCS);
        OnCaptureError = MoveTemp(OnError);
    }
    if (!InputOboeStream)
    {
        ReportCaptureError(-1);
        return false;
    }

    {
        FScopeLock Lock(&CaptureCallbackCS);
        OnCapture = InOnCapture;
    }

    const oboe::Result Result = InputOboeStream->requestStart();
    if (Result != oboe::Result::OK)
    {
        ReportCaptureError(static_cast<int32>(Result));
        return false;
    }
    return true;
}

void FOboeAudioStream::onErrorAfterClose(oboe::AudioStream * /*oboeStream*/, oboe::Result Error)
{
    ReportCaptureError(static_cast<int32>(Error));
}

void FOboeAudioStream::ReportCaptureError(int32 ErrorCode)
{
    UE_LOG(LogAndroidAudioStream, Error, TEXT("Oboe capture error: %d"), ErrorCode);
    AudioStreamErrorCallback ErrorCallback;
    {
        FScopeLock Lock(&ErrorCallbackCS);
        ErrorCallback = OnCaptureError;
    }
    // Invoke outside the lock; Oboe runtime failures arrive on its error thread.
    if (ErrorCallback)
    {
        ErrorCallback(ErrorCode);
    }
}

bool FOboeAudioStream::StopCapture()
{
    if (!InputOboeStream)
    {
        return false;
    }

    return InputOboeStream->stop() == oboe::Result::OK;
}

void FOboeAudioStream::OnAudioCapture(void *InBuffer, uint32 InBufferFrames, double StreamTime, bool bOverflow)
{
    FScopeLock Lock(&CaptureCallbackCS);
    if (OnCapture)
    {
        OnCapture(static_cast<uint8 *>(InBuffer), InBufferFrames * 2);
    }
}

} // namespace SGAISpeechRecognizer

#endif
