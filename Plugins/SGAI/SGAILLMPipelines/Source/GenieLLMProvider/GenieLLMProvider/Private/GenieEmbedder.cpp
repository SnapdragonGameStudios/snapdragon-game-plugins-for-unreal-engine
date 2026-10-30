// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieEmbedder.h"

#include "GenieConfig.h"
#include "GenieLLMProviderConstants.h"
#include "GenieLogUtils.h"
#include "LLMPipelinesNative/Utils.h"
#include <algorithm>
#include <filesystem>
#include <numeric>

using namespace LLMPipelinesNative;

namespace GenieLLMInternal
{

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieEmbedder"

// ** helpers **

void NormalizeEmbedding(VectorEmbedding &embedding)
{
    float sumSq = std::accumulate(embedding.begin(), embedding.end(), 0.0f,
                                  [](float running, float elt) { return running + elt * elt; });

    float norm = std::sqrt(sumSq);

    std::transform(embedding.begin(), embedding.end(), embedding.begin(), [norm](float val) { return val / norm; });
}

void genieEmbeddingCallback(const uint32_t *dimensions, const uint32_t rank, const float *embeddingBuffer,
                            const void *userData)
{
    VectorEmbedding *vectorEmbedding = (VectorEmbedding *)(userData);
    if (vectorEmbedding != nullptr)
    {
        VectorEmbedding embedding(embeddingBuffer,
                                  embeddingBuffer + dimensions[1]); // Genie returns shape as [1, embedding_dim];
                                                                    // dimensions[1] is the embedding vector length.
        *vectorEmbedding = embedding;
    }
    else
    {
        LLMP_LOG_ERROR("Embedding callback received null user data");
    }
}

// ** GenieEmbedder implementation **

bool GenieEmbedder::Init(const std::map<std::string, std::string> &configurations)
{
    std::string modelFolder;
    if (!readRequiredConfig(configurations, KEY_MODEL_FOLDER, modelFolder))
    {
        LLMP_LOG_ERROR("model_folder config missing");
        return false;
    }

    auto embedderConfigPath = resolveLocalPath(modelFolder) / FNAME_GENIE_CONFIG;
    auto genieConfig = GenieConfig::create(embedderConfigPath);
    if (!genieConfig)
    {
        LLMP_LOG_ERROR("Failed to load or parse config file: " + embedderConfigPath.string());
        return false;
    }
    auto logLevel = readOptionalConfig(configurations, KEY_LOG_LEVEL, tryGetGenieLogLevel);

    std::optional<std::filesystem::path> profileJsonFile;
    if (auto profilePath = readOptionalConfig(configurations, KEY_PROFILE_FILE_NAME))
    {
        profileJsonFile = resolveLocalPath(profilePath.value());
    }

    mInstance =
        GenieEmbeddingInstance::Builder(genieConfig.value()).withLogger(logLevel).withProfiler(profileJsonFile).build();

    if (!mInstance.valid())
    {
        LLMP_LOG_ERROR("Failed to create embedding instance");
        return false;
    }

    LLMP_LOG_VERBOSE("Initialized");
    return true;
}

void GenieEmbedder::Destroy()
{
    LLMP_LOG_VERBOSE("Destroying Embedder");
    mInstance.reset();
}

GenieEmbedder::~GenieEmbedder()
{
    GenieEmbedder::Destroy();
}

VectorEmbedding GenieEmbedder::Generate(const std::string &input, bool normalize) const
{
    VectorEmbedding outputEmbedding;
    if (!mInstance.valid())
    {
        LLMP_LOG_ERROR("Generate called on uninitialized embedder");
        return outputEmbedding;
    }
    LLMP_LOG_VERBOSE("Generating embedding for input of length " + std::to_string(input.size()));
    if (!GENIE_CALL(GenieEmbedding_generate(mInstance.get(), input.c_str(), genieEmbeddingCallback,
                                            (void *)(&outputEmbedding))))
    {
        LLMP_LOG_ERROR("Embedding generation failed");
        return VectorEmbedding{};
    }
    // L2-normalising before storage converts Annoy's dot-product similarity into cosine similarity.
    if (normalize)
    {
        NormalizeEmbedding(outputEmbedding);
    }
    return outputEmbedding;
}

} // namespace GenieLLMInternal
