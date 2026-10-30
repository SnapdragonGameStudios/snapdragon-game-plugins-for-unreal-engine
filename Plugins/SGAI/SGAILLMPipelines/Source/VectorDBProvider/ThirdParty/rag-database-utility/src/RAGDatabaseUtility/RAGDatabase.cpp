// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "RAGDatabase.h"

#include <algorithm>
#include <format>
#include <io.h>
#include <iostream>

#include "LLMPipelinesNative/Logging.h"

#include "common.h"
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "RAGDatabase"

bool RAGDatabase::build(std::filesystem::path docFilePath, const Chunker &chunker)
{
    if (mVectorDB->isLoaded())
    {
        LLMP_LOG_ERROR("Cannot build into a database loaded from disk");
        return false;
    }

    LLMP_LOG_INFO(std::format("Chunking document: {}", docFilePath.string()));
    auto chunks = chunker(docFilePath);
    if (chunks.empty())
    {
        LLMP_LOG_ERROR("Chunker produced no chunks");
        return false;
    }
    LLMP_LOG_INFO(std::format("Chunked into {} chunks", chunks.size()));

    // The bar redraws itself with '\r', which only renders on a terminal; redirected output gets one plain line.
    const bool showProgressBar = _isatty(_fileno(stdout)) != 0;
    if (!showProgressBar)
    {
        std::cout << "Embedding " << chunks.size() << " chunks..." << std::endl;
    }

    for (size_t iChunk = 0; iChunk < chunks.size(); ++iChunk)
    {
        // Must normalise here exactly as query() does: the index ranks by dot product, which is only cosine
        // similarity when both the stored vectors and the query vector are L2-normalised.
        auto chunkEmbedding = mEmbedder->Generate(chunks[iChunk], true);
        if (chunkEmbedding.empty())
        {
            if (showProgressBar)
            {
                std::cout << std::endl;
            }
            LLMP_LOG_ERROR(std::format("Failed to embed chunk {}", iChunk));
            return false;
        }
        // The very first chunk's embedding length fixes the index dimension for the whole database -- it is never
        // configured -- and every later embedding is rejected if it does not match.
        if (!mVectorDB->addChunk(std::move(chunks[iChunk]), chunkEmbedding))
        {
            if (showProgressBar)
            {
                std::cout << std::endl;
            }
            return false;
        }

        if (!showProgressBar)
        {
            continue;
        }

        const size_t barWidth = 40;
        const double progress = static_cast<double>(iChunk + 1) / chunks.size();
        const size_t filled = static_cast<size_t>(progress * barWidth);

        std::cout << "[";
        for (size_t i = 0; i < barWidth; ++i)
        {
            std::cout << (i < filled ? '=' : ' ');
        }
        std::cout << "] " << (iChunk + 1) << "/" << chunks.size() << " chunks (" << static_cast<int>(progress * 100.0)
                  << "%)\r" << std::flush;
    }
    if (showProgressBar)
    {
        std::cout << std::endl;
    }
    LLMP_LOG_INFO("Building vector index");
    // The backing index has to be built before it can be saved or searched, and building is one-shot -- no further
    // chunks can be added afterwards. Persisting is left to the caller.
    if (!mVectorDB->buildIndex())
    {
        return false;
    }
    LLMP_LOG_INFO("Vector index built");

    return true;
}

bool RAGDatabase::query(std::string queryText, unsigned int resultCount,
                        std::vector<RAGDatabase::QueryResult> &outResults) const
{
    outResults.clear();
    auto queryEmbedding = mEmbedder->Generate(queryText, true);
    if (queryEmbedding.empty())
    {
        LLMP_LOG_ERROR("Failed to embed query");
        return false;
    }
    if (!mVectorDB->Query(queryEmbedding, resultCount, outResults))
    {
        return false;
    }
    if (outResults.size() < resultCount)
    {
        LLMP_LOG_WARNING(std::format("Store returned {} results, {} requested", outResults.size(), resultCount));
    }
    return true;
}
