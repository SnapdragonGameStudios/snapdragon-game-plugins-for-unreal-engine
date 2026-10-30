// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "Chunkers.h"
#include "GenieEmbedder.h"
#include "WritableVectorDB.h"

class RAGDatabase
{
  public:
    using QueryResult = LLMPipelinesNative::IVectorDB::QueryResult;

  public:
    RAGDatabase(GenieLLMInternal::GenieEmbedder *embedder, WritableVectorDB *vectorDB)
        : mEmbedder(embedder), mVectorDB(vectorDB)
    {
    }
    ~RAGDatabase() = default;

    // Returns false if the database was loaded from disk or the document produced no chunks.
    bool build(std::filesystem::path docFilePath, const Chunker &chunker);

    // Returns false if the query could not be run; true with outResults empty means nothing matched.
    bool query(std::string queryText, unsigned int resultCount, std::vector<QueryResult> &outResults) const;

  private:
    // Non-owning; both must outlive this object.
    GenieLLMInternal::GenieEmbedder *mEmbedder;
    WritableVectorDB *mVectorDB;
};
