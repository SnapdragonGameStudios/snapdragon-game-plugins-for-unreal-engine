// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "HttpLLMProvider.h"
#include "IProviderModuleInterface.h"

DECLARE_LOG_CATEGORY_EXTERN(LogHttpLLMProvider, Log, All);

class FHttpLLMProviderModule : public IProviderModuleInterface
{
  public:
    virtual void StartupModule() override;
    virtual void ShutdownModule() override;
    virtual IProvider &GetProvider() override
    {
        return m_provider;
    }

  private:
    FHttpLLMProvider m_provider;
};
