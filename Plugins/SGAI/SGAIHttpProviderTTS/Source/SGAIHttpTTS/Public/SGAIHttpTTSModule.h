// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ISGAITextToSpeechModuleInterface.h"

class FSGAIHttpTTSModule : public ISGAITextToSpeechModuleInterface
{
  public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;

    virtual TUniquePtr<ISGAITextToSpeech> GetTTS() override;
};
