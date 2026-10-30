// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "VectorDB.h"

#include "LLMPipelinesNative/Utils.h"
#include "VectorDBCommon.h"
#include "VectorDBProviderConstants.h"

#include <filesystem>

using namespace LLMPipelinesNative;

namespace VectorDBInternal
{
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "VectorDB"

bool VectorDB::Init(const std::map<std::string, std::string> &config)
{
    std::string outValue;
    if (!readRequiredConfig(config, KEY_DB_FOLDER, outValue))
    {
        return false;
    }
    std::filesystem::path dbFolder = resolveLocalPath(outValue);

    mMinScore = readOptionalConfig(config, KEY_MIN_SCORE, tryParse<float>);
    if (mMinScore)
    {
        // Scores are dot products of L2-normalised embeddings, i.e. cosine similarity, so only [0,1] is useful.
        LLMP_LOG_INFO("Min score provided = " + std::to_string(mMinScore.value()) + "; will clamp to [0,1]");
        mMinScore = std::max(0.0f, std::min(mMinScore.value(), 1.0f));
    }

    auto vectorIndexPath = dbFolder / DNAME_VECTOR_INDEX;
    auto chunkStorePath = dbFolder / FNAME_CHUNK_STORE;

    mChunkStore = std::make_unique<ChunkStore>();

    auto vectorStore = VectorStore::load(vectorIndexPath);
    if (!vectorStore)
    {
        LLMP_LOG_ERROR("Vector store load failed: " + vectorIndexPath.string() + " (" + vectorStore.error + ")");
        return false;
    }
    mVectorStore = std::move(*vectorStore.value);
    if (!mChunkStore->Init(chunkStorePath))
    {
        LLMP_LOG_ERROR("Chunk store init failed: " + chunkStorePath.string());
        return false;
    }

    LLMP_LOG_VERBOSE("Initialized from " + dbFolder.string() + " with dimension " +
                     std::to_string(mVectorStore->dimension()));
    return true;
}

bool VectorDB::Query(const VectorEmbedding &embedding, unsigned int count,
                     std::vector<IVectorDB::QueryResult> &outResults) const
{
    outResults.clear();
    if (!mVectorStore || !mChunkStore)
    {
        LLMP_LOG_ERROR("Query attempted before successful Init");
        return false;
    }
    auto hits = mVectorStore->query(embedding, count);
    if (!hits)
    {
        LLMP_LOG_ERROR("Query failed: " + hits.error);
        return false;
    }
    for (const auto &result : *hits.value)
    {
        // Hits arrive best-first, so the first one under the threshold means every later one is too.
        if (mMinScore && result.similarityScore < mMinScore)
        {
            LLMP_LOG_INFO("Min score threshold not met for query result: min " + std::to_string(mMinScore.value()) +
                          ", got " + std::to_string(result.similarityScore) + "; skipping remaining results");
            break;
        }
        outResults.push_back({mChunkStore->Get(result.chunkIndex), result.similarityScore});
    }
    LLMP_LOG_VERBOSE("Query requested " + std::to_string(count) + " results, returned " +
                     std::to_string(outResults.size()));
    return true;
}

void VectorDB::Destroy()
{
    LLMP_LOG_VERBOSE("Destroying Vector DB");
    mVectorStore.reset();
    mChunkStore.reset();
    mMinScore.reset();
}

VectorDB::~VectorDB()
{
    Destroy();
}
} // namespace VectorDBInternal
