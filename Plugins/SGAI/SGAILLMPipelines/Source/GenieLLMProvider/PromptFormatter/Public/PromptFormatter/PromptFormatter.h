// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef PROMPTFORMATTER_API
#define PROMPTFORMATTER_API
#endif

#include <memory>
#include <optional>
#include <string>

namespace minja // forward declarations
{
class chat_template;
} // namespace minja

namespace PromptFormatter
{
/**
 * Generic result struct to ensure errors are always propagated to the caller (no logging done here)
 */
template <typename T> struct Result
{
    std::optional<T> value = std::nullopt;
    std::string error = "";
};

/** Applies a Jinja2 chat template (via minja) to format conversation messages into a prompt string. */
class PROMPTFORMATTER_API FPromptFormatter
{
  public:
    /** @brief Parses chatTemplateStr via minja to build the chat template.
     *  @param chatTemplateStr Jinja2 template string from tokenizer_config.json.
     *  @param bosToken        Beginning-of-sequence token (may be empty).
     *  @param eosToken        End-of-sequence token (may be empty).
     *  @return  Result with valid formatter after construction or template construction error message. */
    static Result<FPromptFormatter> createFormatter(const std::string &chatTemplateStr, const std::string &bosToken,
                                                    const std::string &eosToken) noexcept;

  public:
    /**
     * @brief Renders the chat template to produce the final prompt string.
     * @param messagesJsonStr      JSON array of message objects (role + content).
     * @param toolsJsonStr         JSON array of tool schemas, or "null"/"[]" when tool calling is disabled.
     * @param addGenerationPrompt  Whether to append the generation-prompt suffix from the template.
     * @param extraContextJsonStr  Extra Jinja2 context object, or "{}" when unused.
     * @return Result with rendered prompt string or render error message.
     */
    Result<std::string> format(const std::string &messagesJsonStr, const std::string &toolsJsonStr = "[]",
                               bool addGenerationPrompt = true,
                               const std::string &extraContextJsonStr = "{}") const noexcept;

  private:
    FPromptFormatter(const std::string &chatTemplateStr, const std::string &bosToken, const std::string &eosToken);

  private:
    // present as a unique_ptr member just to prevent actual minja headers from leaking here
    // otherwise, all other module files that include this header will include minja code that uses RTTI
    std::unique_ptr<minja::chat_template> m_chatTemplate;

  public:
    // lifecycle methods below added explicitly for unique_ptr semantics with forward-declared type

    ~FPromptFormatter();
    FPromptFormatter(FPromptFormatter &&) noexcept;
    FPromptFormatter &operator=(FPromptFormatter &&) noexcept;
    FPromptFormatter(const FPromptFormatter &) = delete;
    FPromptFormatter &operator=(const FPromptFormatter &) = delete;

  public:
    // getters

    const std::string &getBosToken() const;
    const std::string &getEosToken() const;
};
} // namespace PromptFormatter
