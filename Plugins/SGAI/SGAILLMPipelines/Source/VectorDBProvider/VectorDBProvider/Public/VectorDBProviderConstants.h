// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>

// Public because the standalone RAG database builder tool writes databases against these same names; changing the
// folder/file names invalidates every database already on disk.
namespace VectorDBInternal
{
inline const std::string KEY_DB_FOLDER = "db_folder";
inline const std::string KEY_MIN_SCORE = "min_score";

inline const std::string DNAME_VECTOR_INDEX = "index";
inline const std::string FNAME_CHUNK_STORE = "chunks.bin";
} // namespace VectorDBInternal
