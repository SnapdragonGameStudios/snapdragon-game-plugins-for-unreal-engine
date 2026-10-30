// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/IProvider.h"

#include <map>
#include <memory>
#include <string>

namespace GenieLLMInternal
{
/** Pure C++ IProvider implementation. No UE symbols -- usable in standalone builds. */
class GenieLLMProvider : public IProvider
{
  public:
    std::unique_ptr<LLMPipelinesNative::ILLMModel> CreateLLMModel(
        const std::map<std::string, std::string> &config) override;

    std::unique_ptr<LLMPipelinesNative::IEmbedder> CreateEmbedder(
        const std::map<std::string, std::string> &config) override;

    std::unique_ptr<LLMPipelinesNative::IVectorDB> CreateVectorDB(
        const std::map<std::string, std::string> &config) override;
};
} // namespace GenieLLMInternal
