// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace LLMPipelinesNative
{
typedef std::vector<float> VectorEmbedding;
typedef std::function<void(const VectorEmbedding &)> VectorEmbeddingCallback;

/** Abstract interface for generating vector embeddings. */
class IEmbedder
{
  public:
    /** @brief Initializes the embedder from the provider config. Called internally by the provider module - not invoked
     * directly by callers. */
    virtual bool Init(const std::map<std::string, std::string> &configurations) = 0;
    /** @brief Generates a vector embedding for the given input string.
     *  @param input      Text to embed.
     *  @param bNormalize Apply L2 normalisation - required for cosine similarity queries against IVectorDB.
     *  @return Embedding vector. Empty on failure. */
    virtual VectorEmbedding Generate(const std::string &input, bool bNormalize) const = 0;
    virtual void Destroy() = 0;
    virtual ~IEmbedder() = default;
};
} // namespace LLMPipelinesNative
