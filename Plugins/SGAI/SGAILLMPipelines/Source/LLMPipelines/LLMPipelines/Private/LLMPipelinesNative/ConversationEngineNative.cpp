// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMPipelinesNative/ConversationEngineNative.h"

#include "LLMPipelinesNative/Utils.h"
#include "ToolCallExtractor.h"

#include <filesystem>
#include <nlohmann/json.hpp>

#undef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "ConversationEngineNative"

#define HISTORY_SAVE_FILE "history.json"
#define CONTEXT_SAVE_FOLDER "ModelContext"

namespace LLMPipelinesNative
{
FConversationEngineNative::FConversationEngineNative() = default;

FConversationEngineNative::~FConversationEngineNative()
{
    Destroy();
}

bool FConversationEngineNative::Init(ILLMModel *InModel, const FConfig &InConfig, ToolExecutorCallback InToolExecutor)
{
    if (InModel == nullptr)
    {
        LLMP_LOG_ERROR("Init failed: null model provided");
        return false;
    }

    Config = InConfig;
    ToolExecutor = InToolExecutor;

    LLMContext = InModel->CreateContext(Config.ModelContextConfig);
    if (LLMContext == nullptr)
    {
        LLMP_LOG_ERROR("Init failed: CreateContext returned null");
        return false;
    }

    SetupInitialLLMState(true); // on Init, always fall back to prefill when there is no autosave to load
    if (!Config.ToolDefinitions.empty())
    {
        ToolCallExtractor = std::make_unique<FToolCallExtractor>();
    }

    LLMP_LOG_INFO("Init success");
    return true;
}

void FConversationEngineNative::OnToken(ESentenceCode Code, const std::string &Token,
                                        FCurrentQueryState &CurrentQueryState)
{
    CurrentQueryState.ModelResponse += Token;

    if (!CurrentQueryState.TokenCallback)
    {
        return;
    }

    if (CurrentQueryState.bNoToolCall || ToolCallExtractor == nullptr)
    {
        CurrentQueryState.EmittedResponse += Token;
        CurrentQueryState.TokenCallback(Code, Token);
        return;
    }

    if (auto ExtractorResult = ToolCallExtractor->InterceptToken(Code, Token))
    {
        CurrentQueryState.EmittedResponse += ExtractorResult.value();
        CurrentQueryState.TokenCallback(Code, ExtractorResult.value());
    }
}

void FConversationEngineNative::SendQueryInternal(FCurrentQueryState &CurrentQueryState)
{
    // Reset tool call extractor
    if (ToolCallExtractor != nullptr)
    {
        ToolCallExtractor->Reset();
    }
    CurrentQueryState.ModelResponse.clear();
    CurrentQueryState.EmittedResponse.clear();

    CurrentQueryState.bSuccess = LLMContext->Query(
        ConversationHistory, [this, &CurrentQueryState](ESentenceCode Code, const std::string &Token) {
            OnToken(Code, Token, CurrentQueryState);
        });

    if (CurrentQueryState.bSuccess)
    {
        ConversationHistory.emplace_back(FMessage::ERole::Assistant, CurrentQueryState.ModelResponse);
    }
    else
    {
        // query failure => remove entries from history up to and including last user message
        while (!ConversationHistory.empty() && ConversationHistory.back().Role != FMessage::ERole::User)
        {
            ConversationHistory.pop_back();
        }
        if (!ConversationHistory.empty())
        {
            ConversationHistory.pop_back();
        }
    }
}

void FConversationEngineNative::SetupInitialHistory()
{
    ConversationHistory.clear();
    ConversationHistory.emplace_back(FMessage::ERole::System, Config.SystemPrompt);
    for (const auto &ToolDefinition : Config.ToolDefinitions)
    {
        ConversationHistory.emplace_back(FMessage::ERole::ToolDefinition, ToolDefinition);
    }
    LLMP_LOG_VERBOSE("Setup initial history with " + std::to_string(Config.ToolDefinitions.size()) +
                     " tool definitions");
}

void FConversationEngineNative::SetupInitialLLMState(bool bPrefillFallback)
{
    ConversationHistory.clear();
    bool needPrefill = true;
    if (!Config.AutosavePath.empty())
    {
        if (!Load(Config.AutosavePath))
        {
            LLMP_LOG_WARNING("Autosave load failed for path: " + Config.AutosavePath + " - falling back to prefill");
        }
        else
        {
            LLMP_LOG_INFO("Autosave load succeeded from path: " + Config.AutosavePath + " - skipping prefill");
            needPrefill = false;
        }
    }
    if (needPrefill && !bPrefillFallback)
    {
        LLMP_LOG_INFO("Prefill not requested - history will be built on first SendMessage");
    }
    else if (needPrefill)
    {
        SetupInitialHistory();
        if (!LLMContext->Prefill(ConversationHistory))
        {
            LLMP_LOG_WARNING(
                "Prefill failed - history cleared; next SendMessage will rebuild history without prefill optimization");
            ConversationHistory.clear();
        }
        else
        {
            LLMP_LOG_VERBOSE("Prefill succeeded");
            if (!Config.AutosavePath.empty())
            {
                LLMP_LOG_VERBOSE("Autosaving engine to " + Config.AutosavePath);
                if (!Save(Config.AutosavePath))
                {
                    LLMP_LOG_ERROR("Autosave failed for path: " + Config.AutosavePath);
                }
            }
        }
    }
}

bool FConversationEngineNative::SendMessage(const std::string &UserMessage, std::string &OutResponse,
                                            TokenStreamCallback TokenCallback)
{
    OutResponse.clear();
    if (LLMContext == nullptr)
    {
        LLMP_LOG_ERROR("LLM model context uninitialized");
        return false;
    }

    if (ConversationHistory.empty())
    {
        // prefill failed or was skipped - setup init history now and run without prefill optimization
        LLMP_LOG_INFO("Conversation history empty - building without prefill optimization");
        SetupInitialHistory();
    }
    ConversationHistory.emplace_back(FMessage::ERole::User, UserMessage);

    FCurrentQueryState CurrentQueryState;
    // setup query state
    {
        CurrentQueryState.TokenCallback = TokenCallback;
        CurrentQueryState.bNoToolCall = false;
    }

    // Send initial query to LLM with user message
    SendQueryInternal(CurrentQueryState);
    if (!CurrentQueryState.bSuccess)
    {
        LLMP_LOG_WARNING("Initial LLM query failed in SendMessage");
        OutResponse = CurrentQueryState.EmittedResponse;
        return false;
    }

    if (ToolCallExtractor != nullptr)
    {
        // Check if LLM requested any tool calls in its response
        if (auto ToolCalls = ToolCallExtractor->GetToolCalls(); !ToolCalls.empty())
        {
            // Execute all tool calls, send follow-up query (if needed) with tool execution results
            // Currently: feedback assumed required if any tool call returns a response
            LLMP_LOG_INFO("LLM requested " + std::to_string(ToolCalls.size()) + " tool call(s)");

            bool bToolFeedbackRequired = false;
            for (const auto &ToolCall : ToolCalls)
            {
                LLMP_LOG_VERBOSE("Executing tool \"" + ToolCall.Name + "\" with args: " + ToolCall.ArgsJson);
                if (auto ToolResponse = ToolExecutor(ToolCall))
                {
                    LLMP_LOG_VERBOSE("Tool \"" + ToolCall.Name + "\" returned response: " + ToolResponse.value());
                    ConversationHistory.emplace_back(FMessage::ERole::Tool, ToolResponse.value());
                    bToolFeedbackRequired = true;
                }
                else
                {
                    LLMP_LOG_VERBOSE("Tool \"" + ToolCall.Name + "\" is fire-and-forget (no response)");
                    // add default response for no-return tools to complete the loop for the LLM's reasoning
                    ConversationHistory.emplace_back(FMessage::ERole::Tool, "");
                }
            }
            if (bToolFeedbackRequired)
            {
                // bNoToolCall=true disables tool-call interception for this second query; multi-turn tool calls are not
                // supported.
                LLMP_LOG_INFO("Sending follow-up query with tool results (multi-turn tool calls not supported)");
                CurrentQueryState.bNoToolCall = true;
                SendQueryInternal(CurrentQueryState);
            }
        }
    }

    OutResponse = CurrentQueryState.EmittedResponse;
    return CurrentQueryState.bSuccess;
}

void FConversationEngineNative::Reset(bool bColdReset)
{
    LLMP_LOG_INFO("Resetting conversation engine");
    if (ToolCallExtractor != nullptr)
    {
        ToolCallExtractor->Reset();
    }

    if (LLMContext != nullptr)
    {
        LLMContext->Reset();
        if (bColdReset)
        {
            ConversationHistory.clear();
            LLMP_LOG_WARNING("Cold reset - conversation state not restored, next SendMessage will be slower");
        }
        else
        {
            SetupInitialLLMState(Config.bPrefillOnReset);
        }
    }
}

void FConversationEngineNative::Abort()
{
    LLMP_LOG_VERBOSE("Abort requested");
    if (LLMContext != nullptr)
    {
        LLMContext->Abort();
    }

    if (ToolCallExtractor != nullptr)
    {
        ToolCallExtractor->Reset();
    }
}

bool FConversationEngineNative::Save(const std::string &FolderPath)
{
    if (LLMContext == nullptr)
    {
        LLMP_LOG_ERROR("LLM model context uninitialized");
        return false;
    }
    auto saveRoot = resolveLocalPath(FolderPath);
    LLMP_LOG_INFO("Saving conversation engine state to " + saveRoot.string());

    auto historySavePath = saveRoot / HISTORY_SAVE_FILE;
    auto contextSaveFolder = saveRoot / CONTEXT_SAVE_FOLDER;

    // save model context
    if (!createDirs(contextSaveFolder))
    {
        LLMP_LOG_ERROR("Cannot create save folder: " + contextSaveFolder.string());
        return false;
    }
    if (!LLMContext->Save(contextSaveFolder.string()))
    {
        LLMP_LOG_ERROR("LLM model context save failed for path: " + contextSaveFolder.string());
        return false;
    }
    // save conversation history
    if (!writeStringToFile(historySavePath, nlohmann::json(ConversationHistory).dump(4)))
    {
        LLMP_LOG_ERROR("Conversation history save failed for path: " + historySavePath.string());
        return false;
    }
    return true;
}

bool FConversationEngineNative::Load(const std::string &FolderPath)
{
    if (LLMContext == nullptr)
    {
        LLMP_LOG_ERROR("LLM model context uninitialized");
        return false;
    }
    auto saveRoot = resolveLocalPath(FolderPath);
    LLMP_LOG_INFO("Loading conversation engine state from " + saveRoot.string());

    auto historySavePath = saveRoot / HISTORY_SAVE_FILE;
    auto contextSaveFolder = saveRoot / CONTEXT_SAVE_FOLDER;

    std::vector<FMessage> loadedHistory;
    // load conversation history
    if (auto historyStr = loadFileToString(historySavePath); !historyStr.empty())
    {
        auto historyJson = nlohmann::json::parse(historyStr, nullptr, false);
        if (historyJson.is_discarded())
        {
            LLMP_LOG_ERROR("Conversation history save file cannot be parsed at: " + historySavePath.string() +
                           ".\tContents: " + historyStr);
            return false;
        }
        loadedHistory = historyJson.get<std::vector<FMessage>>();
    }
    else
    {
        LLMP_LOG_ERROR("Conversation history save file not readable at: " + historySavePath.string());
        return false;
    }

    // load model context
    if (!LLMContext->Load(contextSaveFolder.string()))
    {
        LLMP_LOG_ERROR("LLM model context load failed for path: " + contextSaveFolder.string());
        return false;
    }

    ConversationHistory = loadedHistory;
    return true;
}

void FConversationEngineNative::Destroy()
{
    LLMP_LOG_INFO("Destroying Conversation Engine");
    if (LLMContext != nullptr)
    {
        LLMContext.reset();
    }

    if (ToolCallExtractor != nullptr)
    {
        ToolCallExtractor.reset();
    }
}
} // namespace LLMPipelinesNative
