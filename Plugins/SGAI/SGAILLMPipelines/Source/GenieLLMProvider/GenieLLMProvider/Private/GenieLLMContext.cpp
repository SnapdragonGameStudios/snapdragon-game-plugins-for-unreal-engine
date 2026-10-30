// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieLLMContext.h"

#include "GenieConfig.h"
#include "GenieLLMProviderConstants.h"
#include "GenieLogUtils.h"

#include "LLMPipelinesNative/Utils.h"

#include <sstream>

using namespace LLMPipelinesNative;

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieLLMContext"

#define ENGINE_ROLE_PRIMARY "primary"
#define WARMUP_USER_PROMPT R"(Hey.)"
#define CONTEXT_STATE_SAVE_FILE "state.json"
#define DIALOG_SAVE_FOLDER "dialog"

namespace GenieLLMInternal
{

// ** helpers **

static ESentenceCode convertGenieSentenceCode(const GenieDialog_SentenceCode_t sentenceCode)
{
    if (sentenceCode == GENIE_DIALOG_SENTENCE_BEGIN)
        return SENTENCECODE_BEGIN;
    if (sentenceCode == GENIE_DIALOG_SENTENCE_COMPLETE)
        return SENTENCECODE_COMPLETE;
    if (sentenceCode == GENIE_DIALOG_SENTENCE_ABORT)
        return SENTENCECODE_ABORT;
    if (sentenceCode == GENIE_DIALOG_SENTENCE_END)
        return SENTENCECODE_END;
    if (sentenceCode == GENIE_DIALOG_SENTENCE_CONTINUE)
        return SENTENCECODE_CONTINUE;
    return SENTENCECODE_ABORT;
}

static std::optional<LoRAStrengthMap> tryParseLoraAlphaValues(const std::string &jsonStr)
{
    nlohmann::json loraStrengthMapJson = nlohmann::json::parse(jsonStr, nullptr, false);
    if (loraStrengthMapJson.is_discarded())
    {
        return std::nullopt;
    }
    LoRAStrengthMap outLoraAlphaValues;
    std::optional<float> alpha;
    for (const auto &[key, value] : loraStrengthMapJson.items())
    {
        alpha = std::nullopt;
        if (value.is_number())
        {
            alpha = value.get<float>();
        }
        else if (value.is_string())
        {
            alpha = tryParse<float>(value.get<std::string>());
        }

        if (!alpha)
        {
            return std::nullopt;
        }
        outLoraAlphaValues[key] = alpha.value();
    }
    return outLoraAlphaValues;
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{
// ** GenieLLMContext inner/friend implementations **
void genieQueryCallback(const char *responseStr, const GenieDialog_SentenceCode_t sentenceCode, const void *genie)
{
    LLMP_LOG_VERBOSE("Query CB - code " + std::to_string(sentenceCode) + " | str " + responseStr);

    GenieLLMContext *genieObj = const_cast<GenieLLMContext *>(reinterpret_cast<const GenieLLMContext *>(genie));
    if (genieObj == nullptr)
    {
        LLMP_LOG_VERBOSE("Null Genie context object");
        return;
    }
    if (genieObj->m_tokenCallback == nullptr)
    {
        LLMP_LOG_VERBOSE("Null token callback");
        return;
    }

    std::string outChunk;
    if (genieObj->m_toolCallInterceptor.intercept(responseStr, outChunk))
    {
        // intercept => block token
        LLMP_LOG_VERBOSE("Blocked by tool call intercept");
        return;
    }

    ESentenceCode outCode;
    if (!genieObj->m_tokensEmitted)
    {
        // force out code to BEGIN, signaling first emitted token
        // (actual BEGIN from Genie could have been swallowed by interception earlier)
        outCode = ESentenceCode::SENTENCECODE_BEGIN;
        genieObj->m_tokensEmitted = true;
    }
    else
    {
        // out code is the corresponding code from Genie
        outCode = convertGenieSentenceCode(sentenceCode);
    }

    // NOTE: the EOS token is deliberately not appended. Genie samples EOS but never commits it to
    // the KV (the final sampled token of a query is checkpointed, not updateKV'd), and COMPLETE
    // skips its _last_tok prepend when that token is EOS. The baseline must therefore stop at the
    // last committed/prepend-recoverable token, so that the next delta re-prefills the EOS itself.
    if (!genieObj->m_contextState.kvCacheBaseline.empty())
    {
        genieObj->m_contextState.kvCacheBaseline += outChunk;
    }
    // propagate to token callback
    LLMP_LOG_VERBOSE("Emitting code " + std::to_string(outCode) + " | chunk " + outChunk);
    genieObj->m_tokenCallback(outCode, outChunk);
}

GenieLLMContext::InitConfig GenieLLMContext::InitConfig::readFromConfig(const ConfigType &config)
{
    InitConfig result;

    result.logLevel = readOptionalConfig(config, KEY_LOG_LEVEL, tryGetGenieLogLevel);
    result.loraAdapterName = readOptionalConfig(config, KEY_LORA_ADAPTER_NAME);
    result.loraStrengthMap = readOptionalConfig(config, KEY_LORA_STRENGTH_MAP_JSON, tryParseLoraAlphaValues);
    result.samplerOverrides.temperature = readOptionalConfig(config, KEY_SAMPLER_TEMP, tryParse<float>);
    result.samplerOverrides.topK = readOptionalConfig(config, KEY_SAMPLER_TOP_K, tryParse<unsigned int>);
    result.samplerOverrides.topP = readOptionalConfig(config, KEY_SAMPLER_TOP_P, tryParse<float>);
    result.samplerOverrides.seed = readOptionalConfig(config, KEY_SAMPLER_SEED, tryParse<unsigned int>);
    if (auto profilePath = readOptionalConfig(config, KEY_PROFILE_FILE_NAME))
    {
        result.profileJsonFile = resolveLocalPath(profilePath.value());
    }

    return result;
}

void GenieLLMContext::ToolCallInterceptor::reset()
{
    m_active = false;
    m_buffer.clear();
    m_state = State::WaitingForStart;
}

void GenieLLMContext::ToolCallInterceptor::setActive(bool active)
{
    m_active = active;
}

bool GenieLLMContext::ToolCallInterceptor::intercept(const std::string &token, std::string &outChunk)
{
    if (!m_active)
    {
        // pass through - no changes, no intercept
        outChunk = token;
        return false;
    }

    m_buffer += token;

    const std::string &start = m_settings.toolStartMarker;
    const std::string &end = m_settings.toolEndMarker;
    switch (m_state)
    {
    case State::WaitingForStart:
        if (m_buffer.empty())
        {
            // nothing buffered/newly arrived (e.g. a terminal sentence code with no text) -
            // trivially matches as an "empty prefix" of Start but there is nothing to intercept.
            outChunk.clear();
            break;
        }

        // Match the start delimiter incrementally, as it can come in multiple streamed tokens (e.g. Falcon).

        if (m_buffer.size() < start.size())
        {
            if (start.compare(0, m_buffer.size(), m_buffer) == 0)
            {
                // still an unresolved prefix - keep buffering, intercept
                return true;
            }
            // else - prefix match failed early, fall through as ordinary content
        }
        else if (m_buffer.compare(0, start.size(), start) == 0)
        {
            std::string leftover = m_buffer.substr(start.size());
            m_buffer.clear();
            m_state = State::InPayload;
            if (leftover.empty())
            {
                // exact prefix match - intercept; next token will be processed as payload
                return true;
            }
            // tokens left over - process immediately as payload via recursive call
            return intercept(leftover, outChunk);
        }

        // buffered text is ordinary content - flush out
        outChunk = m_buffer;
        m_buffer.clear();
        break;

    case State::InPayload:

        if (end.empty())
        {
            // No end delimiter for this family (e.g. Llama) - JSON completeness is the only signal
            // so pass through unchanged, handle this via LLM Pipelines downstream
            outChunk = m_buffer;
            m_buffer.clear();
            // go back to start state - end of payload is only detected downstream, so we can assume the tokens to
            // follow are passed through until the next tool call
            m_state = State::WaitingForStart;
        }
        else
        {
            // End delimiter exists - watch for it incrementally, since it may split across tokens.
            if (const size_t endPos = m_buffer.find(end); endPos != std::string::npos)
            {
                // Found: forward everything up to it, drop the marker itself, resume watching for start.
                outChunk = m_buffer.substr(0, endPos);
                std::string leftover = m_buffer.substr(endPos + end.size());
                m_buffer.clear();
                m_state = State::WaitingForStart;

                if (!leftover.empty())
                {
                    // Trailing text - process immediately as payload via recursive call
                    std::string trailingChunk;
                    intercept(leftover, trailingChunk);
                    outChunk += trailingChunk;
                }
                return outChunk.empty();
            }

            // Hold any partial End marker in the suffix back so it isn't forwarded prematurely; emit the rest.
            size_t partialLen = 0;
            for (size_t len = std::min(m_buffer.size(), end.size() - 1); len > 0; --len)
            {
                if (m_buffer.compare(m_buffer.size() - len, len, end, 0, len) == 0)
                {
                    partialLen = len;
                    break;
                }
            }

            outChunk = m_buffer.substr(0, m_buffer.size() - partialLen);
            m_buffer.erase(0, m_buffer.size() - partialLen);
        }
        break;

    default:
        break;
    }

    // pass out chunk through
    return false;
}
} // namespace GenieLLMInternal

namespace GenieLLMInternal
{
// ** GenieLLMContext implementation **

GenieLLMContext::GenieLLMContext(std::shared_ptr<const GenieLLMModel::SharedState> modelSharedState)
    : m_modelSharedState(modelSharedState), m_toolCallInterceptor(m_modelSharedState->modelFamilySettings)
{
}

GenieLLMContext::~GenieLLMContext()
{
    Destroy();
}

bool GenieLLMContext::Init(const ConfigType &config)
{
    if (m_dialogInstance)
    {
        LLMP_LOG_ERROR("Cannot init when previously initialized.");
        return false;
    }
    auto lock = tryAcquireDialogLock();
    if (!lock)
    {
        return false;
    }
    auto sharedLock = acquireSharedEngineLock();

    auto initConfig = InitConfig::readFromConfig(config);

    auto genieConfig = m_modelSharedState->genieDialogConfig;
    genieConfig.applySamplerOverrides(initConfig.samplerOverrides);
    m_dialogInstance = GenieDialogInstance::Builder(genieConfig)
                           .withLogger(initConfig.logLevel)
                           .withProfiler(initConfig.profileJsonFile)
                           .withLoRA(initConfig.loraAdapterName, initConfig.loraStrengthMap)
                           .build();
    if (!m_dialogInstance)
    {
        return false;
    }

    m_toolCallInterceptor.reset();
    m_tokensEmitted = false;
    m_firstQuery = true;
    m_contextState.warmupReply.clear();
    m_contextState.kvCacheBaseline.clear();

    return true;
}

void GenieLLMContext::Destroy()
{
    LLMP_LOG_VERBOSE("Destroying LLM Model Context");

    // Aborts before freeing anything; designed to interrupt a busy dialog
    Abort();

    // All frees and cleanup operations handled by dialog instance
    m_dialogInstance.reset();

    m_tokenCallback = nullptr;
}

bool GenieLLMContext::Load(const std::string &folderPath)
{
    auto lock = tryAcquireDialogLock();
    if (!checkInitialized() || !lock)
    {
        return false;
    }
    auto sharedLock = acquireSharedEngineLock();

    std::filesystem::path saveRoot = folderPath;
    auto stateSavePath = saveRoot / CONTEXT_STATE_SAVE_FILE;
    auto genieDialogSaveFolder = saveRoot / DIALOG_SAVE_FOLDER;

    ContextState loadedState;

    // load context state
    if (auto stateStr = loadFileToString(stateSavePath); !stateStr.empty())
    {
        auto stateJson = nlohmann::json::parse(stateStr, nullptr, false);
        if (stateJson.is_discarded())
        {
            LLMP_LOG_ERROR("Context state save file cannot be parsed at: " + stateSavePath.string() +
                           ".\tContents: " + stateStr);
            return false;
        }
        loadedState = stateJson.get<ContextState>();
    }
    else
    {
        LLMP_LOG_ERROR("Context state save file not readable at: " + stateSavePath.string());
        return false;
    }

    // load dialog
    auto dialogFolderStr = genieDialogSaveFolder.string();
    if (!GENIE_CALL(GenieDialog_restore(m_dialogInstance.get(), dialogFolderStr.c_str())))
    {
        LLMP_LOG_ERROR("Dialog load failed for path: " + dialogFolderStr);
        return false;
    }

    m_contextState = loadedState;
    return true;
}

bool GenieLLMContext::Save(const std::string &folderPath)
{
    auto lock = tryAcquireDialogLock();
    if (!checkInitialized() || !lock)
    {
        return false;
    }
    auto sharedLock = acquireSharedEngineLock();

    std::filesystem::path saveRoot = folderPath;
    auto stateSavePath = saveRoot / CONTEXT_STATE_SAVE_FILE;
    auto genieDialogSaveFolder = saveRoot / DIALOG_SAVE_FOLDER;

    // save dialog
    if (!createDirs(genieDialogSaveFolder))
    {
        LLMP_LOG_ERROR("Cannot create dialog save folder: " + genieDialogSaveFolder.string());
        return false;
    }
    auto dialogFolderStr = genieDialogSaveFolder.string();
    if (!GENIE_CALL(GenieDialog_save(m_dialogInstance.get(), dialogFolderStr.c_str())))
    {
        LLMP_LOG_ERROR("Dialog save failed for path: " + dialogFolderStr);
        return false;
    }
    // save context state
    if (!writeStringToFile(stateSavePath, nlohmann::json(m_contextState).dump(4)))
    {
        LLMP_LOG_ERROR("Context state save failed for path: " + stateSavePath.string());
        return false;
    }
    return true;
}

bool GenieLLMContext::Prefill(const std::vector<FMessage> &Messages)
{
    auto lock = tryAcquireDialogLock();
    if (!checkInitialized() || !lock)
    {
        return false;
    }
    auto sharedLock = acquireSharedEngineLock();

    if (!m_firstQuery)
    {
        LLMP_LOG_WARNING(
            "Prefill is not the first dialog query post init/reset => will overwrite any existing KV state now.");
    }

    std::vector<FMessage> primeMessages = Messages;
    primeMessages.emplace_back(FMessage::ERole::User, WARMUP_USER_PROMPT);

    bool ignored = false;
    auto prompt = m_modelSharedState->promptFormatter.format(primeMessages, std::nullopt, ignored);
    if (!prompt)
    {
        return false;
    }

    m_contextState.warmupReply.clear();
    m_tokensEmitted = false;
    m_tokenCallback = [this](ESentenceCode, const std::string &token) { m_contextState.warmupReply += token; };

    m_contextState.kvCacheBaseline = prompt.value();
    auto originalMaxNumTokens = m_modelSharedState->genieDialogConfig.getMaxNumTokens();
    GENIE_CALL(GenieDialog_setMaxNumTokens(m_dialogInstance.get(), 1u));
    bool success = GENIE_CALL(GenieDialog_query(m_dialogInstance.get(), prompt->c_str(),
                                                GenieDialog_SentenceCode_t::GENIE_DIALOG_SENTENCE_COMPLETE,
                                                genieQueryCallback, this));
    GENIE_CALL(GenieDialog_setMaxNumTokens(m_dialogInstance.get(), originalMaxNumTokens));

    m_tokenCallback = nullptr;

    if (!success)
    {
        m_contextState.warmupReply.clear();
        m_contextState.kvCacheBaseline.clear();
        return false;
    }

    m_firstQuery = false;
    LLMP_LOG_VERBOSE("Saving KV baseline:\n" + m_contextState.kvCacheBaseline);
    return true;
}

bool GenieLLMContext::Query(const std::vector<FMessage> &Messages, const TokenCallbackFunctionType &OnTokensFn)
{
    auto lock = tryAcquireDialogLock();
    if (!checkInitialized() || !lock)
    {
        return false;
    }
    auto sharedLock = acquireSharedEngineLock();

    if (m_firstQuery && m_contextState.kvCacheBaseline.empty())
    {
        LLMP_LOG_WARNING("First dialog query on freshly initialized model is not a prefill => this call will take "
                         "longer to complete, running without prefill KV optimization.");
    }

    std::optional<GenieFormatterWrapper::FixedWarmupTurn> warmupTurn;
    if (!m_contextState.warmupReply.empty())
    {
        warmupTurn.emplace(WARMUP_USER_PROMPT, m_contextState.warmupReply);
    }

    bool toolCallsPresent = false;
    if (auto prompt = m_modelSharedState->promptFormatter.format(Messages, warmupTurn, toolCallsPresent))
    {
        m_toolCallInterceptor.setActive(toolCallsPresent);
        m_tokenCallback = OnTokensFn;
        m_tokensEmitted = false;

        // COMPLETE + delta is the common path - the baseline tracks exactly what Genie holds in
        // its KV, so only the new text needs appending. REWIND with the full history (which Genie
        // prefix-matches and rewinds to itself) is the recovery path for anything that breaks that
        // invariant: a cleared baseline after a failed/aborted query, or a text mismatch (history
        // edit, or a tool-call turn whose raw markers the template does not re-render). A shared
        // engine forces REWIND unconditionally - its KV buffer is not exclusively this context's,
        // so a locally tracked baseline cannot be trusted to describe it.
        const bool baselineUsable = !m_contextState.kvCacheBaseline.empty() && !m_modelSharedState->sharedEngineEnabled;

        GenieDialog_SentenceCode_t genieInputSentenceCode = GENIE_DIALOG_SENTENCE_REWIND;
        std::string textToSend = prompt.value();
        if (baselineUsable && textToSend.rfind(m_contextState.kvCacheBaseline, 0) == 0)
        {
            genieInputSentenceCode = GENIE_DIALOG_SENTENCE_COMPLETE;
            textToSend = textToSend.substr(m_contextState.kvCacheBaseline.size());
            LLMP_LOG_VERBOSE("Sending delta: " + textToSend);
        }
        else if (m_firstQuery)
        {
            // REWIND must not be the first query on a dialog whose restored KV can no longer be
            // trusted - reset and cold-prefill instead.
            genieInputSentenceCode = GENIE_DIALOG_SENTENCE_COMPLETE;
            if (baselineUsable)
            {
                LLMP_LOG_WARNING("Restored prompt baseline mismatch; discarding restored KV state.");
                GENIE_CALL(GenieDialog_reset(m_dialogInstance.get()));
            }
        }
        else if (baselineUsable)
        {
            LLMP_LOG_WARNING("Baseline prefix mismatch - falling back to REWIND with full history.");
        }

        m_contextState.kvCacheBaseline = prompt.value();
        LLMP_LOG_VERBOSE("Sending dialog query: genie code " + std::to_string(genieInputSentenceCode) + ", text:\n" +
                         textToSend);
        if (!GENIE_CALL(GenieDialog_query(m_dialogInstance.get(), textToSend.c_str(), genieInputSentenceCode,
                                          genieQueryCallback, this)))
        {
            m_contextState.kvCacheBaseline.clear();
            return false;
        }

        m_firstQuery = false;
        LLMP_LOG_VERBOSE("Saving KV baseline:\n" + m_contextState.kvCacheBaseline);
        return true;
    }
    else
    {
        return false;
    }
}

void GenieLLMContext::Abort()
{
    if (!m_dialogInstance)
    {
        LLMP_LOG_INFO("Skipping Abort - uninitialized dialog");
        return;
    }
    // Tries to interrupt a busy dialog - if possible to own the lock on the mutex, this should skip
    std::unique_lock<std::mutex> lock(m_dialogMutex, std::try_to_lock);
    if (lock)
    {
        LLMP_LOG_INFO("Skipping Abort - dialog not busy");
        return;
    }

    if (!GENIE_CALL(GenieDialog_signal(m_dialogInstance.get(), GenieDialog_Action_t::GENIE_DIALOG_ACTION_ABORT)))
    {
        LLMP_LOG_ERROR("Abort failed!");
        return;
    }

    // Block until the engine mutex is acquired - i.e., until the abort actually takes effect.
    // Needed as the signal call returns immediately, but takes effect only via an early return from the query callback.
    //
    // NOTE: Known Genie SDK limitation - if the Genie dialog is in the prefill stage of its current query, it must
    // finish prefill completely before the abort signal takes effect. The dialog returns from its ongoing query only
    // after it enters the decode stage and outputs the first token. So, this function will also block until that
    // happens, taking longer to return. If the dialog is in the decode stage, though, the ongoing query returns
    // immediately in that case, so this block doesn't last as long.
    lock.lock();
}

void GenieLLMContext::Reset()
{
    if (!checkInitialized())
    {
        return;
    }
    // blocking lock (unlike other ops) because this is void and callers assume it always works,
    // so it must not silently no-op on contention (e.g. right after an Abort()).
    std::lock_guard<std::mutex> lock(m_dialogMutex);
    auto sharedLock = acquireSharedEngineLock();
    if (!GENIE_CALL(GenieDialog_reset(m_dialogInstance.get())))
    {
        return;
    }

    m_firstQuery = true;
    m_contextState.warmupReply.clear();
    m_contextState.kvCacheBaseline.clear();
}

bool GenieLLMContext::checkInitialized() const
{
    if (!m_dialogInstance)
    {
        LLMP_LOG_ERROR("Dialog not initialized.");
        return false;
    }
    return true;
}

std::unique_lock<std::mutex> GenieLLMContext::tryAcquireDialogLock()
{
    std::unique_lock<std::mutex> lock(m_dialogMutex, std::try_to_lock);
    if (!lock)
    {
        LLMP_LOG_ERROR("Dialog is busy.");
    }
    return lock;
}

std::unique_lock<std::mutex> GenieLLMContext::acquireSharedEngineLock()
{
    std::unique_lock<std::mutex> lock(m_modelSharedState->engineMutex, std::defer_lock);
    if (m_modelSharedState->sharedEngineEnabled)
    {
        lock.lock();
    }
    return lock;
}

} // namespace GenieLLMInternal
