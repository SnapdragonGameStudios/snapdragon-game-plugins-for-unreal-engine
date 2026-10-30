// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "ChunkStore.h"
#include "LLMPipelinesNative/IVectorDB.h"
#include "VectorStore/VectorStore.h"
#include <memory>
#include <optional>

namespace VectorDBInternal
{
// Members are protected and the dtor virtual for the write-capable subclass in the standalone RAG database builder
// tool, which compiles these sources directly; nothing in this module subclasses it.
class VectorDB : public LLMPipelinesNative::IVectorDB
{
  public:
    VectorDB() = default;
    bool Init(const std::map<std::string, std::string> &config) override;
    bool Query(const LLMPipelinesNative::VectorEmbedding &, unsigned int count,
               std::vector<QueryResult> &outResults) const override;
    void Destroy() override;
    virtual ~VectorDB() override;

  protected:
    std::unique_ptr<VectorStore> mVectorStore;
    std::unique_ptr<ChunkStore> mChunkStore;

    std::optional<float> mMinScore;
};
} // namespace VectorDBInternal
