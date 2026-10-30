// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <filesystem>
#include <string>
#include <vector>

#include "ChunkStore.h"

// Append-only: a chunk's position in the store is also its vector-index item ID, which is how a search hit is resolved
// back to text, so chunks must never be reordered or removed.
class WritableChunkStore : public VectorDBInternal::ChunkStore
{
  public:
    void addChunk(std::string chunk);
    bool save(std::filesystem::path outChunksFilePath);

    const std::vector<std::string> &getChunks() const
    {
        return Chunks;
    }
};
