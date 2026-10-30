// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ISGAISpeechRecognizer.h"
#include "Modules/ModuleManager.h"

//
//
class ISGAISpeechRecognizerModuleInterface : public IModuleInterface
{
  public:
    //
    //
    virtual TUniquePtr<ISGAISpeechRecognizer> GetSpeechRecognizer() = 0;
};
