// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieFormatterWrapper.h"

#include "GenieLLMProviderConstants.h"
#include "LLMPipelinesNative/Utils.h"

#include <nlohmann/json.hpp>

using namespace nlohmann::json_literals;
using namespace PromptFormatter;
using namespace LLMPipelinesNative;

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieFormatterWrapper"

namespace GenieLLMInternal
{
// Neutralizes raise_exception(...) calls in a Jinja chat template by replacing them with an empty string
// literal. Prevents known crashes when an exception is thrown from within a template.
static std::string stripRaiseExceptionCalls(const std::string &templateStr)
{
    static const std::string needle = "raise_exception(";
    std::string result;
    result.reserve(templateStr.size());
    size_t pos = 0;
    while (true)
    {
        size_t found = templateStr.find(needle, pos);
        if (found == std::string::npos)
        {
            result.append(templateStr, pos, std::string::npos);
            break;
        }
        result.append(templateStr, pos, found - pos);

        size_t i = found + needle.size();
        int depth = 1;
        char quote = '\0';
        for (; i < templateStr.size() && depth > 0; ++i)
        {
            char c = templateStr[i];
            if (quote != '\0')
            {
                if (c == '\\')
                {
                    ++i;
                }
                else if (c == quote)
                {
                    quote = '\0';
                }
            }
            else if (c == '\'' || c == '"')
            {
                quote = c;
            }
            else if (c == '(')
            {
                ++depth;
            }
            else if (c == ')')
            {
                --depth;
            }
        }

        std::string strippedCall = templateStr.substr(found, i - found);
        LLMP_LOG_WARNING(
            "Neutralized a raise_exception() in the chat template to avoid a known crash - this call is now a no-op: " +
            strippedCall);
        result += "\"\"";
        pos = i;
    }
    return result;
}
} // namespace GenieLLMInternal

namespace GenieLLMInternal
{

std::optional<GenieFormatterWrapper> GenieFormatterWrapper::create(const std::filesystem::path &modelFolderPath)
{
    auto tokenizerConfigPath = modelFolderPath / FNAME_TOKENIZER_CONFIG;
    auto tokenizerConfig = loadFileToString(tokenizerConfigPath);
    if (tokenizerConfig.empty())
    {
        LLMP_LOG_ERROR("Failed to load tokenizer config file: " + tokenizerConfigPath.string());
        return std::nullopt;
    }

    nlohmann::json tokCfgJson = nlohmann::json::parse(tokenizerConfig, nullptr, false);
    if (tokCfgJson.is_discarded())
    {
        LLMP_LOG_ERROR("Failed to parse tokenizer config file: " + tokenizerConfigPath.string());
        return std::nullopt;
    }

    auto chatTemplatePtr = "/chat_template"_json_pointer;
    if (!tokCfgJson.contains(chatTemplatePtr) || !tokCfgJson[chatTemplatePtr].is_string())
    {
        LLMP_LOG_ERROR("Failed to obtain chat template from tokenizer config file: " + tokenizerConfigPath.string());
        return std::nullopt;
    }
    std::string chatTemplateStr = tokCfgJson[chatTemplatePtr];
    chatTemplateStr = stripRaiseExceptionCalls(chatTemplateStr);

    auto bosPtr = "/bos_token"_json_pointer;
    auto eosPtr = "/eos_token"_json_pointer;

    // is_string() check required over .value(ptr, "") as mismatched type (e.g. null) throws in value()
    std::string bosToken = tokCfgJson.contains(bosPtr) && tokCfgJson[bosPtr].is_string() ? tokCfgJson[bosPtr] : "";
    std::string eosToken = tokCfgJson.contains(eosPtr) && tokCfgJson[eosPtr].is_string() ? tokCfgJson[eosPtr] : "";

    auto createResult = FPromptFormatter::createFormatter(chatTemplateStr, bosToken, eosToken);
    if (!createResult.value)
    {
        LLMP_LOG_ERROR("Failed to create prompt formatter with error: " + createResult.error);
    }

    return GenieFormatterWrapper(std::move(*createResult.value));
}

GenieFormatterWrapper::GenieFormatterWrapper(PromptFormatter::FPromptFormatter formatter)
    : m_promptFormatter(std::move(formatter))
{
}

std::optional<std::string> GenieFormatterWrapper::format(const std::vector<FMessage> &messages,
                                                         const std::optional<FixedWarmupTurn> &warmupTurn,
                                                         bool &toolCallsPresent) const
{
    static const std::string extraContext = R"({ "enable_thinking": false })";

    nlohmann::json messagesArray = nlohmann::json::array();
    nlohmann::json toolDefsArray = nlohmann::json::array();
    bool warmupInserted = false;
    for (const auto &message : messages)
    {
        if (message.Role == FMessage::ERole::ToolDefinition)
        {
            toolDefsArray.push_back(message.Content);
            continue;
        }

        if (!warmupInserted && warmupTurn && message.Role != FMessage::ERole::System)
        {
            messagesArray.push_back(FMessage(FMessage::ERole::User, warmupTurn->prompt));
            messagesArray.push_back(FMessage(FMessage::ERole::Assistant, warmupTurn->reply));
            warmupInserted = true;
        }

        messagesArray.push_back(message);
    }

    toolCallsPresent = !toolDefsArray.empty();
    std::string toolDefs = toolCallsPresent ? toolDefsArray.dump() : "null";

    auto formatResult = m_promptFormatter.format(messagesArray.dump(), toolDefs, true, extraContext);
    if (!formatResult.value)
    {
        LLMP_LOG_ERROR("Failed to format prompt with error: " + formatResult.error);
        return std::nullopt;
    }

    std::string prompt = std::move(*formatResult.value);

    // remove BOS token from start of prompt to prevent double addition
    // (Minja and Genie both add it independently)
    std::string bosToken = m_promptFormatter.getBosToken();
    if (!bosToken.empty() && prompt.rfind(bosToken, 0) == 0)
    {
        prompt.erase(0, bosToken.size());
    }

    LLMP_LOG_VERBOSE("Prompt formatting succeeded, formatted prompt:\n" + prompt);
    return prompt;
}

const std::string &GenieFormatterWrapper::getEosToken() const
{
    return m_promptFormatter.getEosToken();
}

} // namespace GenieLLMInternal
