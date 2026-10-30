// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpLLMModel.h"
#include "HttpLLMContext.h"
#include "HttpLLMProviderConstants.h"
#include "HttpLLMProviderModule.h"

bool FHttpLLMModel::Init(const std::map<std::string, std::string> &configurations)
{
    Configuration = configurations;

    // Validate required keys
    auto It = Configuration.find(HttpLLMProviderConstants::kApiBase);
    if (It == Configuration.end() || It->second.empty())
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("Init: '%hs' is required"), HttpLLMProviderConstants::kApiBase);
        return false;
    }

    It = Configuration.find(HttpLLMProviderConstants::kModel);
    if (It == Configuration.end() || It->second.empty())
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("Init: '%hs' is required"), HttpLLMProviderConstants::kModel);
        return false;
    }

    // Strip trailing slash from api_base for consistent URL building
    std::string &Base = Configuration[HttpLLMProviderConstants::kApiBase];
    while (!Base.empty() && Base.back() == '/')
    {
        Base.pop_back();
    }

    UE_LOG(LogHttpLLMProvider, Log, TEXT("Init: api_base='%hs' model='%hs'"),
           Configuration[HttpLLMProviderConstants::kApiBase].c_str(),
           Configuration[HttpLLMProviderConstants::kModel].c_str());

    return true;
}

std::unique_ptr<LLMPipelinesNative::ILLMModelContext> FHttpLLMModel::CreateContext(
    const std::map<std::string, std::string> &contextConfig)
{
    // Merge: model config → context config (context wins)
    std::map<std::string, std::string> MergedConfig = Configuration;
    for (const auto &Pair : contextConfig)
    {
        MergedConfig[Pair.first] = Pair.second;
    }

    auto Context = std::make_unique<FHttpLLMContext>();
    if (!Context->Init(MergedConfig))
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("CreateContext: failed to init HttpLLMContext"));
        return nullptr;
    }
    return Context;
}

void FHttpLLMModel::Destroy()
{
    Configuration.clear();
    UE_LOG(LogHttpLLMProvider, Log, TEXT("HttpLLMModel destroyed"));
}
