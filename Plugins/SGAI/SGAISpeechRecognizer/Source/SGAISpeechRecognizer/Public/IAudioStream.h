// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"

namespace SGAISpeechRecognizer
{
class IAudioStream
{
  public:
    using AudioStreamCallback = TFunction<void(const uint8 *bytes, const uint32 numBytes)>;
    using AudioStreamErrorCallback = TFunction<void(int32 ErrorCode)>;
    virtual ~IAudioStream() = default;
    virtual bool OpenStream() = 0;
    virtual void CloseStream() = 0;
    virtual bool StopCapture() = 0;
    /** Optional callback for startup/runtime failures: -1 for generic capture failure, or a native Oboe code.
     * Startup errors may be reported synchronously even when returning false; runtime errors may use a worker.
     * Callers must marshal UObject/delegate handling to the game thread. */
    virtual bool StartCapture(const AudioStreamCallback &func, AudioStreamErrorCallback OnError = nullptr) = 0;
};
} // namespace SGAISpeechRecognizer
