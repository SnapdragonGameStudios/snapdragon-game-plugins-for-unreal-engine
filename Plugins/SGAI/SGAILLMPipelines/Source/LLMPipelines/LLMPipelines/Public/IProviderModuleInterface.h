// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IProvider.h"
#include "Modules/ModuleManager.h"

/** UE module adapter interface. Inherits only IModuleInterface; factory capability
 *  is accessed via GetProvider(), which returns the provider owned by this module. */
class LLMPIPELINES_API IProviderModuleInterface : public IModuleInterface
{
  public:
    virtual IProvider &GetProvider() = 0;
    virtual ~IProviderModuleInterface() = default;
};
