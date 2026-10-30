// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "GenieLLMProvider.h"
#include "IProviderModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogGenieLLMProvider, Log, All);

class GenieLLMProviderModule : public IProviderModuleInterface
{
    void *m_libraryHandle = nullptr;

  public:
    void StartupModule() override;
    void ShutdownModule() override;
    IProvider &GetProvider() override
    {
        return m_provider;
    }

  private:
    GenieLLMInternal::GenieLLMProvider m_provider;
};
