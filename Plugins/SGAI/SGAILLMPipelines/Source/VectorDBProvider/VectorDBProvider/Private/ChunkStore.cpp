// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "ChunkStore.h"
#include "VectorDBCommon.h"
#include <fstream>

namespace VectorDBInternal
{
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "ChunkStore"

bool ChunkStore::Init(const std::filesystem::path &path)
{
    // Binary format: [size_t nChunks] followed by nChunks records of [size_t chunkSize][chunkSize bytes of UTF-8 text].
    Chunks.clear();
    std::ifstream ifs{path, std::ios::binary};
    if (!ifs)
    {
        LLMP_LOG_ERROR("Failed to open chunk file: " + path.string());
        return false;
    }

    size_t nChunks = 0;
    if (!ifs.read(reinterpret_cast<char *>(&nChunks), sizeof(nChunks)))
    {
        LLMP_LOG_ERROR("Failed to read chunk count: " + path.string());
        return false;
    }

    for (size_t iChunk = 0u; iChunk < nChunks; ++iChunk)
    {
        size_t chunkSize = 0;
        if (!ifs.read(reinterpret_cast<char *>(&chunkSize), sizeof(chunkSize)))
        {
            LLMP_LOG_ERROR("Failed to read size of chunk " + std::to_string(iChunk) + " of " + std::to_string(nChunks));
            Chunks.clear();
            return false;
        }

        // The extra byte and explicit terminator matter: the string below is built from a C string, not (ptr, size).
        std::vector<char> current;
        current.resize(chunkSize + 1);
        current[chunkSize] = 0;

        if (!ifs.read(current.data(), chunkSize))
        {
            LLMP_LOG_ERROR("Failed to read data of chunk " + std::to_string(iChunk) + " of " + std::to_string(nChunks));
            Chunks.clear();
            return false;
        }
        Chunks.emplace_back(current.data());
    }
    ifs.close();

    LLMP_LOG_VERBOSE("Loaded " + std::to_string(nChunks) + " chunks from " + path.string());
    return true;
}

std::string ChunkStore::Get(unsigned int index) const
{
    std::string result;
    if (index < Chunks.size())
    {
        result = Chunks[index];
    }
    else
    {
        LLMP_LOG_WARNING("Chunk index " + std::to_string(index) + " out of range (" + std::to_string(Chunks.size()) +
                         " chunks)");
    }
    return result;
}
} // namespace VectorDBInternal
