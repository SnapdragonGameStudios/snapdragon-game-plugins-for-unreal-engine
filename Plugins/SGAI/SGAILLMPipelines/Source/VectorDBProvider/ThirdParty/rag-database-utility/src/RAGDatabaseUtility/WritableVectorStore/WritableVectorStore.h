// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "VectorStore/VectorStore.h"

struct BuildParams
{
    int numTrees = 4;
};

// Same VectorStore, with write access added. VectorDBProvider never needs this - it only ever queries an index this
// tool already built.
class WritableVectorStore : public VectorDBInternal::VectorStore
{
  public:
    explicit WritableVectorStore(unsigned int dimension);

    // index must be the next unused ID: the backing index sizes itself to the largest ID it has seen and zero-fills the
    // rest, so a gap silently becomes a phantom zero-vector item that still counts towards numItems().
    VectorDBInternal::Status addItem(unsigned int index, const LLMPipelinesNative::VectorEmbedding &embedding);
    VectorDBInternal::Status build(const BuildParams &params = {});
    // dir is a directory this store owns; it creates whatever file(s) its backing index needs inside it.
    // Saving leaves the backing index in a loaded (read-only) state, so every addItem and build must precede it.
    VectorDBInternal::Status save(const std::filesystem::path &dir);
    unsigned int numItems() const;
};
