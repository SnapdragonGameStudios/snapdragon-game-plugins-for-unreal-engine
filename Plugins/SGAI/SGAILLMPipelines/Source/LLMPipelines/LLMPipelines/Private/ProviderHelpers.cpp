// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "ProviderHelpers.h"
#include "IProviderModuleInterface.h"
#include "LLMPipelinesModule.h"
#include "Modules/ModuleManager.h"

IProvider *FProviderHelpers::GetProvider(const FString &ModuleName)
{
    FModuleManager &ModuleManager = FModuleManager::Get();

    if (!ModuleManager.ModuleExists(*ModuleName))
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("FProviderHelpers: Module '%s' does not exist"), *ModuleName);
        return nullptr;
    }

    if (!ModuleManager.IsModuleLoaded(*ModuleName))
    {
        // CAUTION: This needs to be called from the GAME THREAD ONLY
        if (!ModuleManager.LoadModule(*ModuleName))
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("FProviderHelpers: Failed to load module '%s'"), *ModuleName);
            return nullptr;
        }
    }

    IModuleInterface *ModuleInterface = ModuleManager.GetModule(*ModuleName);
    if (!ModuleInterface)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("FProviderHelpers: Failed to get module interface for '%s'"), *ModuleName);
        return nullptr;
    }

    // CAUTION: This will trigger UB if given the name of a module that isn't an implementation of
    // IProviderModuleInterface.
    return &static_cast<IProviderModuleInterface *>(ModuleInterface)->GetProvider();
}
