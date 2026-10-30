// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "WritableChunkStore.h"

#include "LLMPipelinesNative/Logging.h"
#include <format>
#include <fstream>

#include "common.h"
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "WritableChunkStore"

void WritableChunkStore::addChunk(std::string chunk)
{
    Chunks.push_back(std::move(chunk));
}

bool WritableChunkStore::save(std::filesystem::path outChunksFilePath)
{
    LLMP_LOG_INFO(std::format("Saving {} chunks to: {}", Chunks.size(), outChunksFilePath.string()));
    std::ofstream ofs{outChunksFilePath.c_str(), std::ios::binary};
    if (!ofs)
    {
        LLMP_LOG_ERROR(std::format("Failed to open chunk store for writing: {}", outChunksFilePath.string()));
        return false;
    }

    size_t nChunks = Chunks.size();
    ofs.write(reinterpret_cast<char *>(&nChunks), sizeof(nChunks));
    // The reader rebuilds each chunk from a C string rather than from (pointer, length), so the terminator has to be
    // present in the byte stream and the recorded size has to count it. Two consequences: a chunk holding an embedded
    // NUL is truncated there on read, and switching the reader to a length-based construction without also dropping
    // the +1 here would append a stray NUL to every chunk.
    for (const auto &chunk : Chunks)
    {
        size_t chunkSize = chunk.size() + 1; // include null terminator
        ofs.write(reinterpret_cast<char *>(&chunkSize), sizeof(chunkSize));
        ofs.write(chunk.c_str(), chunkSize);
    }
    ofs.close();
    if (!ofs)
    {
        LLMP_LOG_ERROR(std::format("Failed writing chunk store: {}", outChunksFilePath.string()));
        return false;
    }
    return true;
}
