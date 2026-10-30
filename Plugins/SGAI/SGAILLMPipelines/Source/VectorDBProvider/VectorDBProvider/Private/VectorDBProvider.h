// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IProvider.h"

#include <map>
#include <memory>
#include <string>

namespace VectorDBInternal
{
/** Pure C++ IProvider implementation for the vector DB provider. No UE symbols. */
class VectorDBProvider : public IProvider
{
  public:
    /** Not supported -- returns nullptr. */
    std::unique_ptr<LLMPipelinesNative::ILLMModel> CreateLLMModel(
        const std::map<std::string, std::string> &config) override;
    /** Not supported -- returns nullptr. */
    std::unique_ptr<LLMPipelinesNative::IEmbedder> CreateEmbedder(
        const std::map<std::string, std::string> &config) override;
    /** Creates a VectorDB backed by Annoy (dot-product similarity). Config must contain "db_folder". */
    std::unique_ptr<LLMPipelinesNative::IVectorDB> CreateVectorDB(
        const std::map<std::string, std::string> &config) override;
};
} // namespace VectorDBInternal
