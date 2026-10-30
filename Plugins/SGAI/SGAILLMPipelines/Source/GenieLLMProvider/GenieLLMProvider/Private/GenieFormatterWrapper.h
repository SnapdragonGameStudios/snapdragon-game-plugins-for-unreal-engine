// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/LLMPipelinesNativeTypes.h"
#include "PromptFormatter/PromptFormatter.h"

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace GenieLLMInternal
{
class GenieFormatterWrapper
{
  public:
    // Synthetic exchange that a prefill appended to prime the KV cache. Every later prompt must replay it
    // verbatim (inserted after any system messages), or the rendered text no longer matches the primed KV.
    struct FixedWarmupTurn
    {
        std::string prompt;
        std::string reply;
    };

    static std::optional<GenieFormatterWrapper> create(const std::filesystem::path &modelFolderPath);

    std::optional<std::string> format(const std::vector<LLMPipelinesNative::FMessage> &messages,
                                      const std::optional<FixedWarmupTurn> &warmupTurn, bool &toolCallsPresent) const;
    const std::string &getEosToken() const;

  private:
    GenieFormatterWrapper(PromptFormatter::FPromptFormatter formatter);

  private:
    PromptFormatter::FPromptFormatter m_promptFormatter;
};
} // namespace GenieLLMInternal
