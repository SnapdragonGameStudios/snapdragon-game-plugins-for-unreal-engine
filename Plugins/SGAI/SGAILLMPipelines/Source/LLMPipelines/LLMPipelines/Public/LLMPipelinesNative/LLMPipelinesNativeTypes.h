// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <string>

#include <nlohmann/json.hpp>

namespace LLMPipelinesNative
{
enum ESentenceCode
{
    /// Entire response delivered as a single payload (non-streaming).
    SENTENCECODE_COMPLETE = 0,
    /// First token of the response.
    SENTENCECODE_BEGIN = 1,
    /// A continuation token mid-response.
    SENTENCECODE_CONTINUE = 2,
    /// Final token of the response.
    SENTENCECODE_END = 3,
    /// The query was aborted.
    SENTENCECODE_ABORT = 4,
};

/** A single turn in the conversation, holding the speaker role and message text. */
struct FMessage
{
    enum class ERole
    {
        System,
        User,
        Assistant,
        Tool,
        ToolDefinition ///< Internal: injects tool JSON schemas before the first user message.
    };

    ERole Role = ERole::User;
    std::string Content = "";

    FMessage() = default;

    FMessage(ERole InRole, const std::string &InContent) : Role(InRole), Content(InContent)
    {
    }

    // implementing json to/from directly because the 'role' and 'content' keys differ in case from field names 'Role'
    // and 'Content'; can consider renaming the fields and their usages *across all providers and consumers* later

    friend void to_json(nlohmann::json &j, const FMessage &m)
    {
        j = {{"role", m.Role}, {"content", m.Content}};
    }

    friend void from_json(const nlohmann::json &j, FMessage &m)
    {
        j.at("role").get_to(m.Role);
        j.at("content").get_to(m.Content);
    }
};

NLOHMANN_JSON_SERIALIZE_ENUM(FMessage::ERole, {{FMessage::ERole::System, "system"},
                                               {FMessage::ERole::User, "user"},
                                               {FMessage::ERole::Assistant, "assistant"},
                                               {FMessage::ERole::Tool, "tool"},
                                               {FMessage::ERole::ToolDefinition, "tool_def"}})

/** A tool invocation extracted from the LLM response, with function name and JSON-encoded arguments. */
struct FToolCall
{
    std::string Name;
    std::string ArgsJson;

    FToolCall(const std::string &InName, const std::string &InArgsJson) : Name(InName), ArgsJson(InArgsJson)
    {
    }
};
} // namespace LLMPipelinesNative
