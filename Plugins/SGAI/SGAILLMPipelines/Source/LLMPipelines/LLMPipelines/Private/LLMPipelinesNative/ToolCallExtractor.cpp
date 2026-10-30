// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMPipelinesNative/ToolCallExtractor.h"

#include "LLMPipelinesNative/Logging.h"

#include <nlohmann/json.hpp>

#include <cctype>

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "ToolCallExtractor"

namespace LLMPipelinesNative
{
void FToolCallExtractor::Reset()
{
    LLMP_LOG_VERBOSE("Resetting tool call extractor state");
    ParseState = EParseState::InitialState_WaitingForToolCall;
    ToolCalls.clear();
    AccumulatedTokens.clear();
}

std::optional<std::string> FToolCallExtractor::InterceptToken(ESentenceCode code, const std::string &Token)
{
    // declaring locals here to avoid C2360 (init skipped by case label) errors

    std::optional<std::string> Result;
    EParseState NextParseState =
        EParseState::InitialState_WaitingForToolCall; // actual value is immaterial for now - given to suppress
                                                      // "uninitialized variable" warnings
    std::string TokenTrimmed;
    nlohmann::json AccumulatedJson;

    switch (ParseState)
    {
    case EParseState::InitialState_WaitingForToolCall:
    case EParseState::AfterToolCall:
        // in both cases:
        // - leading whitespace is ignored and presence of json start chars signals tool call
        // - if anything else is present, assumed to not be a tool call anymore
        //   -- in which case, if currently after a tool call, block all tokens (ignore non-tool tokens when tool
        //   present)
        //   -- otherwise (at start of stream), allow all tokens (entire response is assumed non-tool)

        // remove leading whitespace
        TokenTrimmed = Token;
        while (!TokenTrimmed.empty() && std::isspace(TokenTrimmed.front()))
        {
            TokenTrimmed = TokenTrimmed.substr(1);
        }

        if (TokenTrimmed.empty())
        {
            // just whitespace - block but still wait for tool call in the same state
            Result = std::nullopt;
            NextParseState = ParseState;
            break;
        }
        else if (TokenTrimmed.front() == '{' || TokenTrimmed.front() == '[')
        {
            // json assumed present for now - start processing *with recursive call*
            LLMP_LOG_VERBOSE("Tool-call JSON start detected - entering ProcessingToolCall");
            ParseState = EParseState::ProcessingToolCall;
            return InterceptToken(code, TokenTrimmed);
        }
        else
        {
            // non-tool tokens present at this point: assume no tool call follows
            // allow / block all remaining tokens as per current state *with recursive call*
            if (ParseState == EParseState::InitialState_WaitingForToolCall)
            {
                ParseState = EParseState::FinalState_AllowingAllTokens;
            }
            else /* if (ParseState == EParseState::AfterToolCall) */
            {
                ParseState = EParseState::FinalState_BlockingAllTokens;
            }
            LLMP_LOG_VERBOSE(
                std::string("Non-tool-call content detected - transitioning to ") +
                (ParseState == EParseState::FinalState_AllowingAllTokens ? "AllowingAllTokens" : "BlockingAllTokens"));
            return InterceptToken(code, TokenTrimmed);
        }
        break;

    case EParseState::ProcessingToolCall:
        // keep accumulating tokens until valid json can be parsed OR end of stream
        // - if valid json parsed, extract tool calls and move on
        // - else if end of stream, output all accumulated tokens

        AccumulatedTokens += Token;

        // trim trailing whitespace
        // back() is safe unguarded here: this state is only ever entered via the recursive call above with a token
        // trimmed to start at '{' or '[', so a non-whitespace char is always buffered
        while (std::isspace(AccumulatedTokens.back()))
        {
            AccumulatedTokens.pop_back();
        }

        if (AccumulatedTokens.back() == '}' || AccumulatedTokens.back() == ']')
        {
            // possibility of json
            AccumulatedJson = nlohmann::json::parse(AccumulatedTokens, nullptr, false);
            if (!AccumulatedJson.is_discarded())
            {
                // valid json - extract tools into tool call list
                ExtractToolCalls(AccumulatedJson);
                LLMP_LOG_INFO("Parsed tool-call JSON; " + std::to_string(ToolCalls.size()) +
                              " total tool call(s) extracted so far");
                AccumulatedTokens.clear();

                // now move on to state after tool call (process further calls or block)
                NextParseState = EParseState::AfterToolCall;
                Result = std::nullopt;
                break;
            }
        }
        // if here - not valid json yet
        if (code == ESentenceCode::SENTENCECODE_END || code == ESentenceCode::SENTENCECODE_ABORT)
        {
            // end of stream - return all tokens accumulated so far
            LLMP_LOG_WARNING("Stream ended while still accumulating tool-call JSON - likely malformed/truncated "
                             "tool call; discarding " +
                             std::to_string(AccumulatedTokens.size()) + " buffered chars");
            Result = AccumulatedTokens;
            // exact state to transition into here doesn't matter as stream has ended
            NextParseState = EParseState::FinalState_BlockingAllTokens;

            AccumulatedTokens.clear();
            break;
        }
        // if here - stream still going on, so block and do nothing (keep accumulating tokens)
        Result = std::nullopt;
        NextParseState = ParseState;
        break;

    case EParseState::FinalState_BlockingAllTokens:
        Result = std::nullopt;
        NextParseState = ParseState;
        break;

    case EParseState::FinalState_AllowingAllTokens:
        Result = Token;
        NextParseState = ParseState;
        break;
    }

    ParseState = NextParseState;
    return Result;
}

void FToolCallExtractor::ExtractToolCalls(const nlohmann::json &JsonValue)
{
    // search and extract all json objects with "name" and "arguments"/"parameters" fields
    if (JsonValue.is_object())
    {
        if (auto NameItr = JsonValue.find("name"); NameItr != JsonValue.end() && NameItr->is_string())
        {
            auto ArgsItr = JsonValue.find("arguments");
            if (ArgsItr == JsonValue.end())
            {
                ArgsItr = JsonValue.find("parameters");
            }
            if (ArgsItr != JsonValue.end() && ArgsItr->is_object())
            {
                // extract directly
                LLMP_LOG_VERBOSE("Extracted tool call: name=\"" + NameItr->get<std::string>() +
                                 "\" args=" + ArgsItr->dump());
                ToolCalls.emplace_back(*NameItr, ArgsItr->dump());
                return;
            }
        }

        // recursively process all keys
        for (const auto &[ItemKey, ItemValue] : JsonValue.items())
        {
            ExtractToolCalls(ItemValue);
        }
    }
    else if (JsonValue.is_array())
    {
        // recursively process all elements
        for (const auto &Element : JsonValue)
        {
            ExtractToolCalls(Element);
        }
    }

    // tool call impossible otherwise - do nothing
}
} // namespace LLMPipelinesNative
