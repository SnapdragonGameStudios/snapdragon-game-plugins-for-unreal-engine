// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "HAL/CriticalSection.h"
#include "HttpLLMProviderConstants.h"
#include "LLMPipelinesNative/ILLMModelContext.h"

#include <atomic>

/** Stateful LLM context that streams tokens from an OpenAI-compatible HTTP endpoint.
 *
 *  Query() is blocking (called from a background thread by ConversationEngineNative).
 *  Internally it fires an async UE HTTP request, polls for SSE chunks on the calling
 *  thread, parses them, and invokes the token callback — all on the same background
 *  thread that called Query(). */
class FHttpLLMContext : public LLMPipelinesNative::ILLMModelContext
{
  public:
    virtual ~FHttpLLMContext() override;

    bool Init(const std::map<std::string, std::string> &configurations) override;
    void Destroy() override;
    bool Query(const std::vector<LLMPipelinesNative::FMessage> &Messages,
               const LLMPipelinesNative::TokenCallbackFunctionType &OnTokensFn) override;
    void Reset() override;
    void Abort() override;
    bool Prefill(const std::vector<LLMPipelinesNative::FMessage> &) override;
    bool Save(const std::string &) override;
    bool Load(const std::string &) override;

  private:
    // --- Config (set in Init; defaults match HttpLLMProviderConstants) ---
    std::string ApiBase;
    std::string ApiKey;
    std::string ModelName;
    int32 MaxTokens = HttpLLMProviderConstants::kDefaultMaxTokens;
    float Temperature = HttpLLMProviderConstants::kDefaultTemperature;
    int32 TimeoutSeconds = HttpLLMProviderConstants::kDefaultTimeoutSeconds;
    bool bStreaming = true;

    // --- Abort ---
    std::atomic<bool> bAbortRequested{false};

    // --- SSE parser state (reset per Query) ---
    FCriticalSection BufferLock;
    std::string RawBuffer;     // Accumulated HTTP response body, written by HTTP thread
    size_t ParsedOffset = 0;   // How far we've parsed into RawBuffer
    bool bFirstToken = true;   // Controls BEGIN vs CONTINUE
    bool bInToolCalls = false; // True once a tool_calls delta arrives

    // Accumulated tool call fragments (streamed incrementally by the API)
    struct FPendingToolCall
    {
        std::string Name;
        std::string ArgumentsJson;
    };
    std::vector<FPendingToolCall> PendingToolCalls;

    // --- Internal helpers ---

    /** Converts the message history into an OpenAI chat completions JSON request body.
     *  @param bStreamThisRequest Whether to set "stream":true in the request. May differ
     *         from the config-level bStreaming flag (e.g. forced off for tool call requests). */
    FString BuildRequestBody(const std::vector<LLMPipelinesNative::FMessage> &Messages, bool bStreamThisRequest) const;

    /** Parses any new complete SSE lines from RawBuffer and fires token callbacks.
     *  Called on the polling (background) thread. */
    void ProcessPendingSSE(const LLMPipelinesNative::TokenCallbackFunctionType &OnTokensFn);

    /** Handles a single `data: {...}` JSON payload from the SSE stream. */
    void HandleSSEPayload(const std::string &JsonStr, const LLMPipelinesNative::TokenCallbackFunctionType &OnTokensFn);

    /** Emits accumulated tool calls as a single JSON blob via the token callback,
     *  matching the format FToolCallExtractor expects. */
    void FlushToolCalls(const LLMPipelinesNative::TokenCallbackFunctionType &OnTokensFn);

    /** Emits a text token with correct sentence code sequencing. */
    void EmitTextToken(const std::string &Text, const LLMPipelinesNative::TokenCallbackFunctionType &OnTokensFn);
};
