// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "LLMPipelinesNative/Utils.h"
#include "VectorDB.h"
#include "WritableChunkStore.h"
#include "WritableVectorStore/WritableVectorStore.h"

class WritableVectorDB : public VectorDBInternal::VectorDB
{
  public:
    bool Init(const LLMPipelinesNative::ConfigType &config) override;

    bool isLoaded() const
    {
        return mLoadedFromDisk;
    }
    const std::filesystem::path &getDbFolderPath() const
    {
        return mDbFolderPath;
    }
    const std::vector<std::string> &getChunks() const
    {
        return mWritableChunkStore->getChunks();
    }

    // embedding is expected L2-normalised and nothing below here checks or enforces that. The index stores whatever it
    // is handed and scores queries with a raw dot product, which only equals cosine similarity -- and only then falls
    // in [0,1], the range the reader's min_score threshold assumes -- if both sides were normalised.
    bool addChunk(std::string chunk, const LLMPipelinesNative::VectorEmbedding &embedding);
    bool buildIndex(const BuildParams &params = {});
    bool save();

  private:
    // Non-owning aliases into the base's unique_ptrs. Both stay null on the load-from-disk path, and both dangle if
    // VectorDB::Destroy() runs, since that releases the objects they point at.
    WritableVectorStore *mWritableVectorStore = nullptr;
    WritableChunkStore *mWritableChunkStore = nullptr;
    std::filesystem::path mDbFolderPath;
    bool mLoadedFromDisk = false;
};
