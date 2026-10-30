// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "VectorDBProvider.h"
#include "VectorDB.h"
#include "VectorDBCommon.h"

namespace VectorDBInternal
{
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "VectorDBProvider"

std::unique_ptr<LLMPipelinesNative::ILLMModel> VectorDBProvider::CreateLLMModel(
    const std::map<std::string, std::string> &config)
{
    LLMP_LOG_WARNING("LLM models are not supported by this provider");
    return nullptr;
}

std::unique_ptr<LLMPipelinesNative::IEmbedder> VectorDBProvider::CreateEmbedder(
    const std::map<std::string, std::string> &config)
{
    LLMP_LOG_WARNING("Embedders are not supported by this provider");
    return nullptr;
}

std::unique_ptr<LLMPipelinesNative::IVectorDB> VectorDBProvider::CreateVectorDB(
    const std::map<std::string, std::string> &config)
{
    auto vectordb = std::make_unique<VectorDB>();
    if (vectordb && vectordb->Init(config))
        return vectordb;
    LLMP_LOG_ERROR("Failed to create vector DB");
    return nullptr;
}
} // namespace VectorDBInternal

LLMP_IMPLEMENT_PROVIDER(VectorDBInternal::VectorDBProvider)
