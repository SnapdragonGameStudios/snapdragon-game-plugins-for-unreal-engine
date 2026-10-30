// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Modules/ModuleManager.h"

#define LOCTEXT_NAMESPACE "FPromptFormatterModule"

class FPromptFormatterModule : public IModuleInterface
{
  public:
    virtual void StartupModule() override
    {
    }

    virtual void ShutdownModule() override
    {
    }
};

#undef LOCTEXT_NAMESPACE

IMPLEMENT_MODULE(FPromptFormatterModule, PromptFormatter)
