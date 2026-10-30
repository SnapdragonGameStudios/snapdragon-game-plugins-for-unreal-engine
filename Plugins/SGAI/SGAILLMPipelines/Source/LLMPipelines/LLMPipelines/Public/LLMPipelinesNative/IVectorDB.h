// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IEmbedder.h"
#include <memory>
#include <string>
#include <vector>

namespace LLMPipelinesNative
{
/** Abstract interface for nearest-neighbour vector search over text chunks. */
class IVectorDB
{
  public:
    /** A retrieved text chunk and its similarity score (dot-product or cosine). */
    struct QueryResult
    {
        std::string chunk;
        float similarityScore = 0.0f;
    };

    /** @brief Initializes the vector database from config. Called internally by the provider module - not invoked
     * directly by callers. */
    virtual bool Init(const std::map<std::string, std::string> &config) = 0;
    /** @brief Finds up to count most similar chunks to the query embedding, best first.
     *  @param embedding L2-normalised query vector.
     *  @param count     Maximum number of chunks to return.
     *  @param outResults Cleared, then filled with { similarity score, chunk text } pairs; fewer than count if the
     *                    index holds fewer. Left empty if nothing matched.
     *  @return false if the query could not be run at all; true otherwise, including when no chunks matched. */
    virtual bool Query(const LLMPipelinesNative::VectorEmbedding &embedding, unsigned int count,
                       std::vector<QueryResult> &outResults) const = 0;
    virtual void Destroy() = 0;
    virtual ~IVectorDB() = default;
};
} // namespace LLMPipelinesNative
