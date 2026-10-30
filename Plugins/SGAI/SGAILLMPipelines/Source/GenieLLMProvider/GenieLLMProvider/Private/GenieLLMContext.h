// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Genie/GenieDialog.h"
#include "GenieInstances.h"
#include "GenieLLMModel.h"
#include "LLMPipelinesNative/ILLMModelContext.h"
#include "LLMPipelinesNative/Utils.h"

#include <filesystem>
#include <memory>
#include <mutex>
#include <nlohmann/json.hpp>

namespace GenieLLMInternal
{

void genieQueryCallback(const char *responseStr, const GenieDialog_SentenceCode_t sentenceCode, const void *genie);

class GenieLLMContext : public LLMPipelinesNative::ILLMModelContext
{
  public:
    GenieLLMContext(std::shared_ptr<const GenieLLMModel::SharedState> modelSharedState);
    bool Init(const LLMPipelinesNative::ConfigType &config) override;
    void Destroy() override;
    bool Query(const std::vector<LLMPipelinesNative::FMessage> &,
               const LLMPipelinesNative::TokenCallbackFunctionType &) override;
    void Reset() override;
    void Abort() override;
    bool Prefill(const std::vector<LLMPipelinesNative::FMessage> &) override;
    bool Save(const std::string &) override;
    bool Load(const std::string &) override;
    virtual ~GenieLLMContext() override;

  protected:
    bool checkInitialized() const;
    std::unique_lock<std::mutex> tryAcquireDialogLock();
    std::unique_lock<std::mutex> acquireSharedEngineLock();

  private:
    friend void genieQueryCallback(const char *responseStr, const GenieDialog_SentenceCode_t sentenceCode,
                                   const void *genie);

  private:
    struct InitConfig
    {
        std::optional<GenieLog_Level_t> logLevel;
        std::optional<std::filesystem::path> profileJsonFile;
        std::optional<std::string> loraAdapterName;
        std::optional<LoRAStrengthMap> loraStrengthMap;
        GenieConfig::SamplerOverrides samplerOverrides;

        static InitConfig readFromConfig(const LLMPipelinesNative::ConfigType &config);
    };

  private:
    const std::shared_ptr<const GenieLLMModel::SharedState> m_modelSharedState;
    GenieDialogInstance m_dialogInstance;
    std::mutex m_dialogMutex;

    LLMPipelinesNative::TokenCallbackFunctionType m_tokenCallback = nullptr;
    bool m_firstQuery = true;

    struct ContextState
    {
        std::string warmupReply;
        std::string kvCacheBaseline;

        NLOHMANN_DEFINE_TYPE_INTRUSIVE_WITH_DEFAULT(ContextState, warmupReply, kvCacheBaseline)
    };
    ContextState m_contextState;

  private:
    class ToolCallInterceptor
    {
      public:
        explicit ToolCallInterceptor(const GenieLLMModel::ModelFamilySettings &settings) : m_settings(settings)
        {
        }

        void reset();
        void setActive(bool active);
        bool intercept(const std::string &token, std::string &outChunk);

      private:
        enum State : uint8
        {
            // watching m_buffer for toolStartMarker
            WaitingForStart,
            // accumulating payload text; watching for toolEndMarker. Families with no end marker get the payload
            // passed straight through, since only downstream JSON parsing can tell where it ends.
            InPayload,
        };

        const GenieLLMModel::ModelFamilySettings &m_settings;
        bool m_active = false;
        std::string m_buffer;
        State m_state = State::WaitingForStart;
    };

    ToolCallInterceptor m_toolCallInterceptor;
    bool m_tokensEmitted = false;
};
} // namespace GenieLLMInternal
