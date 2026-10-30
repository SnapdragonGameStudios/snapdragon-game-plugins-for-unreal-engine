// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace VectorDBInternal
{
// Binary format: [size_t nChunks] followed by nChunks records of [size_t chunkSize][chunkSize bytes of UTF-8 text].
// Nothing here subclasses this; the virtual dtor and protected Chunks exist for the write-capable subclass in the
// standalone RAG database builder tool, which compiles these sources directly.
class ChunkStore
{
  public:
    virtual ~ChunkStore() = default;

    bool Init(const std::filesystem::path &path);
    std::string Get(unsigned int index) const;

  protected:
    std::vector<std::string> Chunks;
};
} // namespace VectorDBInternal
