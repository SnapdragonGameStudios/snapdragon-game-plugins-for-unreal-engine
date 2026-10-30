// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ISGAITextToSpeechModuleInterface.h"

class FVoiceAITTSModule : public ISGAITextToSpeechModuleInterface
{
  public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
    TUniquePtr<ISGAITextToSpeech> GetTTS() override;
};
