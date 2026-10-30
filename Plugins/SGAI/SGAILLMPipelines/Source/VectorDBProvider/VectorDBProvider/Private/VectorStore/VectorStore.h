// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IEmbedder.h"
#include <filesystem>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace VectorDBInternal
{
template <typename T> struct Result
{
    std::optional<T> value;
    std::string error;

    explicit operator bool() const
    {
        return value.has_value();
    }
    static Result ok(T v = T{})
    {
        return {std::move(v), {}};
    }
    static Result fail(std::string e)
    {
        return {std::nullopt, std::move(e)};
    }
};
struct Empty
{
};
using Status = Result<Empty>;

/** A single vector-search hit: the matched chunk's index and its similarity score. */
struct VectorQueryResult
{
    unsigned int chunkIndex = 0;
    float similarityScore = 0.0f;
};

// Read-only nearest-neighbour vector index; write support lives in a subclass in the standalone RAG database builder
// tool, which is why the ctor and members are protected. The backing index library is hidden behind Backing
// (see VectorStoreBacking.h) - this header never leaks it to includers.
class VectorStore
{
  public:
    static Result<std::unique_ptr<VectorStore>> load(const std::filesystem::path &dir);

    virtual ~VectorStore();

    unsigned int dimension() const
    {
        return mDimension;
    }
    /** Hits come back best-first. similarityScore is the raw dot product, i.e. cosine similarity when both the
     *  index vectors and embedding are L2-normalised, so higher is better. */
    Result<std::vector<VectorQueryResult>> query(const LLMPipelinesNative::VectorEmbedding &embedding,
                                                 unsigned int count) const;

  protected:
    explicit VectorStore(unsigned int dimension);

    struct Backing;
    std::unique_ptr<Backing> mBacking;
    unsigned int mDimension;
};
} // namespace VectorDBInternal
