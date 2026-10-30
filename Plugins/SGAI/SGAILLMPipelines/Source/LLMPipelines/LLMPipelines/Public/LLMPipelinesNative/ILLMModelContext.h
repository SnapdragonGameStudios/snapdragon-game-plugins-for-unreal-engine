// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNativeTypes.h"

#include <functional>
#include <map>
#include <string>
#include <vector>

namespace LLMPipelinesNative
{
/** Callback invoked per token during inference. Called on the background inference thread - do not touch UObjects. */
using TokenCallbackFunctionType = std::function<void(ESentenceCode code, const std::string &)>;

/** Stateful LLM inference context for one conversation session. Owns the KV-cache state. */
class ILLMModelContext
{
  public:
    virtual ~ILLMModelContext() = default;
    /** @brief Initializes the context from a provider-specific config map. Called internally by
     * ILLMModel::CreateContext - not invoked directly by callers. */
    virtual bool Init(const std::map<std::string, std::string> &configurations) = 0;
    virtual void Destroy() = 0;
    /**
     * @brief Blocking. Formats Messages as a prompt and streams tokens to OnTokensFn on the calling thread.
     * @param Messages    Full conversation history to format as the input prompt.
     * @param OnTokensFn  Called per token on the calling (background) thread - do not touch UObjects here.
     * @return true on success, false if uninitialised or inference fails.
     */
    virtual bool Query(const std::vector<FMessage> &, const TokenCallbackFunctionType &) = 0;
    /** Resets the KV-cache and conversation state. The context remains usable for a new conversation. */
    virtual void Reset() = 0;
    /** @brief Pre-loads Messages into the KV cache without generating any output.
     *  @param Messages Conversation history to warm into the cache.
     *  @note  An alternative to Load, not a companion to it: use this to warm a fresh context so the first Query does
     *         not have to prefill the system prompt and tool definitions. */
    virtual bool Prefill(const std::vector<FMessage> &) = 0;
    /** @brief Serialises the current KV-cache state into the given folder path (not a file).
     *  @return true on success. */
    virtual bool Save(const std::string &) = 0;
    /** Signals inference to stop. No-op if idle. */
    virtual void Abort() = 0;
    /** @brief Restores KV-cache state from a folder previously written by Save.
     *  @return true on success. */
    virtual bool Load(const std::string &) = 0;
};
} // namespace LLMPipelinesNative
