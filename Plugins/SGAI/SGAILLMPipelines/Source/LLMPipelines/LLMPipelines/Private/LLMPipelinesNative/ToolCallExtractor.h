// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/LLMPipelinesNativeTypes.h"

#include <nlohmann/json_fwd.hpp>

#include <map>
#include <optional>
#include <string>

namespace LLMPipelinesNative
{
/** Intercepts tokens from an LLM stream and extracts embedded tool-call JSON blobs.
 *  Call Reset() at the start of each query. Tool calls may arrive as bare objects or wrapped in an array.
 *
 *  NOTE: Intentionally not given any API/export macros - this class is not intended for direct external use. */
class FToolCallExtractor
{
  public:
    void Reset();
    /**
     * @brief Processes one token from the inference stream.
     * @param code  Sentence code from the LLM (BEGIN / CONTINUE / END / ABORT / COMPLETE).
     * @param Token The raw token string emitted by inference.
     * @return The token string to forward downstream, or nullopt to suppress it.
     *         Tool-call JSON is accumulated silently; call GetToolCalls() after END to retrieve results.
     */
    std::optional<std::string> InterceptToken(ESentenceCode code, const std::string &Token);

    inline std::vector<FToolCall> GetToolCalls()
    {
        return ToolCalls;
    }

  private:
    void ExtractToolCalls(const nlohmann::json &JsonValue);

  private:
    /** Extractor state machine states */
    enum class EParseState : unsigned char
    {
        InitialState_WaitingForToolCall,
        ProcessingToolCall,
        AfterToolCall,
        FinalState_BlockingAllTokens,
        FinalState_AllowingAllTokens
    };

    EParseState ParseState = EParseState::InitialState_WaitingForToolCall;
    std::vector<FToolCall> ToolCalls{};
    std::string AccumulatedTokens{};
};
} // namespace LLMPipelinesNative
