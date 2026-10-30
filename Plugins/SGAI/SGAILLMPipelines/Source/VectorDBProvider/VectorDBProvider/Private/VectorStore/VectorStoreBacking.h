// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

// Windows defines max/min as macros; undef before including Annoy to prevent collision with std::max/std::min.
#ifdef max
#undef max
#endif
#ifdef min
#undef min
#endif

#undef _FORTIFY_SOURCE
#define _FORTIFY_SOURCE 0

// Defined by UE's third-party include guards; stubbed out for the non-UE (CMake) build of these sources.
#ifndef THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_END
#endif

#include "VectorStore/VectorStore.h"
#include <cstdlib>
#include <string>

THIRD_PARTY_INCLUDES_START
#if defined(__clang__)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wuser-defined-warnings"
#endif // defined(__clang__)

#include "annoylib.h"
#include "kissrandom.h"

#if defined(__clang__)
#pragma clang diagnostic pop
#endif // defined(__clang__)
THIRD_PARTY_INCLUDES_END

// Shared by VectorStore.cpp and the writer's WritableVectorStore.cpp (rag-database-utility) so both sides
// agree on one definition of the backing index type and its on-disk file names.
namespace VectorDBInternal
{
using BackingIndex =
    Annoy::AnnoyIndex<int, float, Annoy::DotProduct, Annoy::Kiss32Random, Annoy::AnnoyIndexSingleThreadedBuildPolicy>;

inline const std::string FNAME_ANNOY_INDEX = "annoy.ann";
inline const std::string FNAME_INDEX_META = "meta.txt";

struct VectorStore::Backing
{
    explicit Backing(unsigned int dim) : index(static_cast<int>(dim))
    {
    }

    BackingIndex index;
};

// Annoy mallocs its out-error strings and hands ownership to the caller, hence free() rather than delete.
inline std::string takeError(char *err)
{
    std::string out = err ? err : "";
    free(err);
    return out;
}
} // namespace VectorDBInternal
