// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieLLMProvider.h"
#include "GenieEmbedder.h"
#include "GenieLLMModel.h"

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieLLMProvider"

namespace GenieLLMInternal
{
std::unique_ptr<LLMPipelinesNative::ILLMModel> GenieLLMProvider::CreateLLMModel(
    const std::map<std::string, std::string> &config)
{
    auto model = std::make_unique<GenieLLMModel>();
    if (model && model->Init(config))
        return model;
    LLMP_LOG_ERROR("Failed to create LLM model");
    return nullptr;
}

std::unique_ptr<LLMPipelinesNative::IEmbedder> GenieLLMProvider::CreateEmbedder(
    const std::map<std::string, std::string> &config)
{
    auto embedder = std::make_unique<GenieEmbedder>();
    if (embedder && embedder->Init(config))
        return embedder;
    LLMP_LOG_ERROR("Failed to create embedder");
    return nullptr;
}

std::unique_ptr<LLMPipelinesNative::IVectorDB> GenieLLMProvider::CreateVectorDB(
    const std::map<std::string, std::string> &config)
{
    LLMP_LOG_WARNING("Vector DBs are not supported by this provider");
    return nullptr;
}
} // namespace GenieLLMInternal

LLMP_IMPLEMENT_PROVIDER(GenieLLMInternal::GenieLLMProvider)
