// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "VectorStore/VectorStore.h"

#include "VectorStore/VectorStoreBacking.h"

#include "LLMPipelinesNative/Utils.h"
#include <algorithm>

namespace VectorDBInternal
{
VectorStore::VectorStore(unsigned int dimension) : mBacking(std::make_unique<Backing>(dimension)), mDimension(dimension)
{
}

VectorStore::~VectorStore() = default;

Result<std::unique_ptr<VectorStore>> VectorStore::load(const std::filesystem::path &dir)
{
    using R = Result<std::unique_ptr<VectorStore>>;
    const auto metaPath = dir / FNAME_INDEX_META;
    const auto dim = LLMPipelinesNative::tryParse<unsigned int>(LLMPipelinesNative::loadFileToString(metaPath));
    if (!dim || dim.value() == 0)
    {
        return R::fail("missing or invalid " + metaPath.string());
    }

    std::unique_ptr<VectorStore> store{new VectorStore(dim.value())};
    char *err = nullptr;
    if (!store->mBacking->index.load((dir / FNAME_ANNOY_INDEX).string().c_str(), false, &err))
    {
        return R::fail(takeError(err));
    }
    return R::ok(std::move(store));
}

Result<std::vector<VectorQueryResult>> VectorStore::query(const LLMPipelinesNative::VectorEmbedding &embedding,
                                                          unsigned int count) const
{
    using R = Result<std::vector<VectorQueryResult>>;
    if (embedding.size() != mDimension)
    {
        return R::fail("query length " + std::to_string(embedding.size()) + " does not match index dimension " +
                       std::to_string(mDimension));
    }

    std::vector<int> nnIndices;
    std::vector<float> nnDistances;
    // search_k = -1 lets Annoy pick its default (n_trees * count); a larger value trades speed for recall.
    mBacking->index.get_nns_by_vector(embedding.data(), count, -1 /*search_k*/, &nnIndices, &nnDistances);

    std::vector<VectorQueryResult> results;
    const size_t numResults = std::min(nnIndices.size(), nnDistances.size());
    for (size_t iResult = 0; iResult < numResults; ++iResult)
    {
        results.push_back({static_cast<unsigned int>(nnIndices[iResult]), nnDistances[iResult]});
    }
    return R::ok(std::move(results));
}
} // namespace VectorDBInternal
