// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ISGAITextToSpeech.h"
#include "Modules/ModuleManager.h"

class ISGAITextToSpeechModuleInterface : public IModuleInterface
{
  public:
    virtual TUniquePtr<ISGAITextToSpeech> GetTTS() = 0;
};
