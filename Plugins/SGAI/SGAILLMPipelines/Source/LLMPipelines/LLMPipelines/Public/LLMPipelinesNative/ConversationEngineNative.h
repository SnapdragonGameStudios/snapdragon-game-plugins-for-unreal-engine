// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#ifndef LLMPIPELINES_API
#define LLMPIPELINES_API
#endif

#include "ILLMModel.h"
#include "ILLMModelContext.h"
#include "LLMPipelinesNativeTypes.h"

#include <atomic>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace LLMPipelinesNative
{
class FToolCallExtractor;

/**
 * Native conversation engine
 * Combines LLM + Tool Calling into unified system
 * Generic implementation that works with any ILLMModelContext
 */
class LLMPIPELINES_API FConversationEngineNative
{
  public:
    /** @brief Called per tool invocation.
     *  @return Result string to feed back to the LLM as the tool response, or nullopt for fire-and-forget
     *          (no-response) tools - suppresses the follow-up LLM query. */
    using ToolExecutorCallback = std::function<std::optional<std::string>(const FToolCall &)>;

    /** @brief Called per generated token on the background inference thread.
     *  @warning Do not touch UObjects in this callback - marshal to the game thread first via OnGameThread(). */
    using TokenStreamCallback = std::function<void(ESentenceCode, const std::string &)>;

    struct FConfig
    {
        std::string SystemPrompt; ///< Injected as the first system message.
        std::vector<std::string>
            ToolDefinitions; ///< Pre-serialised JSON schema strings, one per tool. Empty = tool calling disabled.
        std::map<std::string, std::string>
            ModelContextConfig;   ///< Provider-specific context configuration. Keys depend on the active provider.
        std::string AutosavePath; ///< Init and Reset reload saved state from here, falling back to prefill + save on
                                  ///< miss (empty => no autosave)
        bool bPrefillOnReset = false; ///< Reset only: prefill when no autosave is loaded (empty path or load failure)
    };

  public:
    FConversationEngineNative();
    ~FConversationEngineNative();

    /**
     * @brief Creates the LLM context, prepares the tool extractor, and warms the initial LLM state (autosave reload,
     *        else prefill). Must be called before SendMessage.
     * @param InModel        Non-owning pointer to the loaded model. Must outlive this engine.
     * @param InConfig       System prompt, tool definitions, and model context config.
     * @param InToolExecutor Callback invoked per tool call; see ToolExecutorCallback.
     * @return true on success, false if context creation fails.
     */
    bool Init(ILLMModel *InModel, const FConfig &InConfig, ToolExecutorCallback InToolExecutor);

    // Limitations:
    // (1) Simultaneous tool calls are executed without per-call ID matching - the LLM cannot reliably correlate
    // results; not recommended with models that use tool IDs. (2) Multi-turn tool calls (a tool call in the second LLM
    // response) are not supported.
    /** @brief Blocking. Appends UserMessage to history and runs inference, including one round of tool calls if
     * present.
     *  @param UserMessage The user's input text.
     *  @param OutResponse Receives the text streamed to TokenCallback, i.e. with any tool-call JSON stripped out.
     *  @return true on success, false on inference failure.
     *  @note  Call from a background thread. */
    bool SendMessage(const std::string &UserMessage, std::string &OutResponse, TokenStreamCallback TokenCallback);

    /** Clears conversation history and resets the underlying LLM context. Does not destroy or reinitialize the context.
     *  @param bColdReset If true, skips SetupInitialLLMState (no prefill/autosave reload) - just clears history.
     *         Conversation state is not restored; the next SendMessage will be slower. */
    void Reset(bool bColdReset = false);
    /** Signals inference to abort. No-op if not currently processing. */
    void Abort();

    /** @brief Writes conversation history and LLM context state into FolderPath (a relative path resolves against the
     *         local path root, if one was set).
     *  @return true only if both the context state and the history file were written. */
    bool Save(const std::string &FolderPath);
    /** @brief Restores conversation history and LLM context state from a folder previously written by Save.
     *  @return true on success; on failure the current history is left untouched. */
    bool Load(const std::string &FolderPath);

    /** Destroys the LLM context and releases all resources. The engine must not be used after this call. */
    void Destroy();

  private:
    std::unique_ptr<ILLMModelContext> LLMContext;
    std::unique_ptr<FToolCallExtractor> ToolCallExtractor;

    FConfig Config;
    ToolExecutorCallback ToolExecutor;

    std::vector<FMessage> ConversationHistory;

  private:
    struct FCurrentQueryState
    {
        TokenStreamCallback TokenCallback;
        bool bNoToolCall;
        // EmittedResponse is what the caller sees (tool-call JSON suppressed); ModelResponse is the unfiltered stream
        // and is what gets appended to history, so the model still sees its own tool calls on later turns.
        std::string EmittedResponse;
        std::string ModelResponse;
        bool bSuccess;
    };

  private:
    void OnToken(ESentenceCode Code, const std::string &Token, FCurrentQueryState &CurrentQueryState);
    void SendQueryInternal(FCurrentQueryState &CurrentQueryState);
    void SetupInitialHistory();
    void SetupInitialLLMState(bool bPrefillFallback);
};
} // namespace LLMPipelinesNative
