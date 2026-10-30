// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "WritableVectorStore.h"

#include "LLMPipelinesNative/Utils.h"
#include "VectorStore/VectorStoreBacking.h"

using namespace VectorDBInternal;

WritableVectorStore::WritableVectorStore(unsigned int dimension) : VectorStore(dimension)
{
}

Status WritableVectorStore::addItem(unsigned int index, const LLMPipelinesNative::VectorEmbedding &embedding)
{
    if (embedding.size() != mDimension)
    {
        return Status::fail("embedding length " + std::to_string(embedding.size()) +
                            " does not match index dimension " + std::to_string(mDimension));
    }
    char *err = nullptr;
    if (!mBacking->index.add_item(static_cast<int>(index), embedding.data(), &err))
    {
        return Status::fail(takeError(err));
    }
    return Status::ok();
}

Status WritableVectorStore::build(const BuildParams &params)
{
    char *err = nullptr;
    if (!mBacking->index.build(params.numTrees, -1, &err))
    {
        return Status::fail(takeError(err));
    }
    return Status::ok();
}

Status WritableVectorStore::save(const std::filesystem::path &dir)
{
    if (!LLMPipelinesNative::createDirs(dir))
    {
        return Status::fail("failed to create " + dir.string());
    }
    char *err = nullptr;
    if (!mBacking->index.save((dir / FNAME_ANNOY_INDEX).string().c_str(), false, &err))
    {
        return Status::fail(takeError(err));
    }
    // The backing index file is a bare node dump with no header, so the dimension cannot be recovered from it -- and
    // the reader needs it before loading, to size the index. This side file is the only record of it.
    if (!LLMPipelinesNative::writeStringToFile(dir / FNAME_INDEX_META, std::to_string(mDimension)))
    {
        return Status::fail("failed to write " + (dir / FNAME_INDEX_META).string());
    }
    return Status::ok();
}

unsigned int WritableVectorStore::numItems() const
{
    return static_cast<unsigned int>(mBacking->index.get_n_items());
}
