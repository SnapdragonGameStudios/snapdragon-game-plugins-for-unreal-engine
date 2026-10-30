// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "WritableVectorDB.h"

#include <format>

#include "LLMPipelinesNative/Logging.h"
#include "VectorDBProviderConstants.h"

#include "common.h"
#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "WritableVectorDB"

bool WritableVectorDB::Init(const LLMPipelinesNative::ConfigType &config)
{
    std::string dbFolder;
    if (!LLMPipelinesNative::readRequiredConfig(config, VectorDBInternal::KEY_DB_FOLDER, dbFolder))
    {
        return false;
    }

    mDbFolderPath = LLMPipelinesNative::resolveLocalPath(dbFolder);
    // An existing folder means "open what is already there", read-only; refusing to overwrite is the caller's policy,
    // not this class's. Nothing is created on disk for a fresh database either -- save() does that.
    if (std::filesystem::exists(mDbFolderPath))
    {
        mLoadedFromDisk = VectorDB::Init(config);
        return mLoadedFromDisk;
    }

    LLMP_LOG_INFO(std::format("Database folder absent, creating fresh database for: {}", mDbFolderPath.string()));
    auto writableChunkStore = std::make_unique<WritableChunkStore>();
    mWritableChunkStore = writableChunkStore.get();
    mChunkStore = std::move(writableChunkStore);
    return true;
}

bool WritableVectorDB::addChunk(std::string chunk, const LLMPipelinesNative::VectorEmbedding &embedding)
{
    if (mLoadedFromDisk)
    {
        LLMP_LOG_ERROR("Cannot add chunks to a database loaded from disk");
        return false;
    }
    if (!mWritableVectorStore)
    {
        // The dimension is never configured anywhere: the first embedding fixes it for the whole database, and addItem
        // rejects every later embedding of a different length.
        auto writableVectorStore = std::make_unique<WritableVectorStore>(static_cast<unsigned int>(embedding.size()));
        mWritableVectorStore = writableVectorStore.get();
        mVectorStore = std::move(writableVectorStore);
    }
    // The reader uses a hit's index item ID directly as a chunk index, so the two have to stay in lockstep: the ID is
    // the chunk's own position, and the chunk is only appended once addItem has accepted that ID.
    const auto index = static_cast<unsigned int>(mWritableChunkStore->getChunks().size());
    if (auto status = mWritableVectorStore->addItem(index, embedding); !status)
    {
        LLMP_LOG_ERROR(std::format("Failed to add vector {} ({})", index, status.error));
        return false;
    }
    mWritableChunkStore->addChunk(std::move(chunk));
    return true;
}

bool WritableVectorDB::buildIndex(const BuildParams &params)
{
    if (mLoadedFromDisk)
    {
        LLMP_LOG_ERROR("Cannot build the index of a database loaded from disk");
        return false;
    }
    if (!mWritableVectorStore)
    {
        LLMP_LOG_ERROR("Cannot build the index of a database with no chunks added");
        return false;
    }
    LLMP_LOG_INFO(std::format("Building index: {} items, {} trees", mWritableVectorStore->numItems(), params.numTrees));
    if (auto status = mWritableVectorStore->build(params); !status)
    {
        LLMP_LOG_ERROR(std::format("Failed to build index ({})", status.error));
        return false;
    }
    return true;
}

bool WritableVectorDB::save()
{
    if (mLoadedFromDisk)
    {
        LLMP_LOG_ERROR("Cannot save a database loaded from disk");
        return false;
    }
    if (!mWritableVectorStore)
    {
        LLMP_LOG_ERROR("Cannot save a database with no chunks added");
        return false;
    }
    LLMP_LOG_INFO(std::format("Saving database to: {}", mDbFolderPath.string()));
    if (!LLMPipelinesNative::createDirs(mDbFolderPath))
    {
        LLMP_LOG_ERROR(std::format("Failed to create database folder: {}", mDbFolderPath.string()));
        return false;
    }
    const auto indexDir = mDbFolderPath / VectorDBInternal::DNAME_VECTOR_INDEX;
    LLMP_LOG_INFO(std::format("Saving index to: {}", indexDir.string()));
    if (auto status = mWritableVectorStore->save(indexDir); !status)
    {
        LLMP_LOG_ERROR(std::format("Failed to save index: {} ({})", indexDir.string(), status.error));
        return false;
    }
    return mWritableChunkStore->save(mDbFolderPath / VectorDBInternal::FNAME_CHUNK_STORE);
}
