// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpLLMProviderModule.h"

#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogHttpLLMProvider);

void FHttpLLMProviderModule::StartupModule()
{
    UE_LOG(LogHttpLLMProvider, Log, TEXT("HttpLLMProvider module loaded"));
    FModuleManager::Get().LoadModuleChecked(TEXT("HTTP"));
}

void FHttpLLMProviderModule::ShutdownModule()
{
    UE_LOG(LogHttpLLMProvider, Log, TEXT("HttpLLMProvider module unloaded"));
}

IMPLEMENT_MODULE(FHttpLLMProviderModule, HttpLLMProvider)
