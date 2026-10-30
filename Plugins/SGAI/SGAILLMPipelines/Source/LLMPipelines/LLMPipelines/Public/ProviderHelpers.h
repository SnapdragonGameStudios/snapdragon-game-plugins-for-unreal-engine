// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "LLMPipelinesNative/IProvider.h"
#include <memory>

/**
 * Helper functions for working with provider modules.
 */
class LLMPIPELINES_API FProviderHelpers
{
  public:
    /**
     * @brief Load the named provider module and return its IProvider factory.
     * @param ModuleName The name of the UE module implementing IProviderModuleInterface (e.g. "GenieLLMProvider",
     * "VectorDBProvider").
     * @return Pointer to the IProvider, or nullptr if no such module exists or it fails to load - which is the normal
     *         outcome for a provider that was excluded at build time.
     * @warning Must be called from the game thread (required for module loading).
     * @warning The module named must implement IProviderModuleInterface; the cast is unchecked.
     */
    static IProvider *GetProvider(const FString &ModuleName);
};
