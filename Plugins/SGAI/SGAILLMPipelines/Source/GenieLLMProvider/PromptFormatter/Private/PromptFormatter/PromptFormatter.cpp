// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "PromptFormatter/PromptFormatter.h"

#ifndef THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_START
#define THIRD_PARTY_INCLUDES_END
#endif

THIRD_PARTY_INCLUDES_START
#include <minja/chat-template.hpp>
#include <nlohmann/json.hpp>
THIRD_PARTY_INCLUDES_END

namespace
{
std::string getErrorString(const std::exception &ex)
{
    return std::string("Exception -- type `") + typeid(ex).name() + "`, details: " + ex.what();
}
} // namespace

namespace PromptFormatter
{
Result<FPromptFormatter> FPromptFormatter::createFormatter(const std::string &chatTemplateStr,
                                                           const std::string &bosToken,
                                                           const std::string &eosToken) noexcept
{
    Result<FPromptFormatter> result;
    try
    {
        result.value = FPromptFormatter(chatTemplateStr, bosToken, eosToken);
    }
    catch (const std::exception &ex)
    {
        result.value = std::nullopt;
        result.error = getErrorString(ex);
    }
    return result;
}
Result<std::string> FPromptFormatter::format(const std::string &messagesJsonStr, const std::string &toolsJsonStr,
                                             bool addGenerationPrompt,
                                             const std::string &extraContextJsonStr) const noexcept
{
    Result<std::string> result;
    try
    {
        minja::chat_template_inputs input;
        {
            input.messages = nlohmann::json::parse(messagesJsonStr);
            input.tools = nlohmann::json::parse(toolsJsonStr);
            input.add_generation_prompt = addGenerationPrompt;
            input.extra_context = nlohmann::json::parse(extraContextJsonStr);
        }
        result.value = m_chatTemplate->apply(input);
        if (result.value->empty())
        {
            // no exception and empty output => unknown error not thrown as an exception
            // so update the result to reflect this
            result.value = std::nullopt;
            result.error = "Unknown minja internal error";
        }
    }
    catch (const std::exception &ex)
    {
        result.value = std::nullopt;
        result.error = getErrorString(ex);
    }
    return result;
}

FPromptFormatter::FPromptFormatter(const std::string &chatTemplateStr, const std::string &bosToken,
                                   const std::string &eosToken)
{
    m_chatTemplate = std::make_unique<minja::chat_template>(chatTemplateStr, bosToken, eosToken);
}

FPromptFormatter::~FPromptFormatter() = default;
FPromptFormatter::FPromptFormatter(FPromptFormatter &&) noexcept = default;
FPromptFormatter &FPromptFormatter::operator=(FPromptFormatter &&) noexcept = default;

const std::string &FPromptFormatter::getBosToken() const
{
    return m_chatTemplate->bos_token();
}

const std::string &FPromptFormatter::getEosToken() const
{
    return m_chatTemplate->eos_token();
}
} // namespace PromptFormatter
