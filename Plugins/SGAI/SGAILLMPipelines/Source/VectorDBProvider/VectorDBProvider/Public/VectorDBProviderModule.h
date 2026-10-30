// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "IProviderModuleInterface.h"
#include "VectorDBProvider.h"

DECLARE_LOG_CATEGORY_EXTERN(LogVectorDBProvider, Log, All);

class VectorDBProviderModule : public IProviderModuleInterface
{
  public:
    void StartupModule() override;
    void ShutdownModule() override;
    IProvider &GetProvider() override
    {
        return m_provider;
    }

  private:
    VectorDBInternal::VectorDBProvider m_provider;
};
