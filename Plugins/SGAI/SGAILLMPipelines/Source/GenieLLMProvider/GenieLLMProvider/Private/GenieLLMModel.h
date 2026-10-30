// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/ILLMModel.h"

#include "GenieConfig.h"
#include "GenieFormatterWrapper.h"
#include "GenieInstances.h"
#include "LLMPipelinesNative/Utils.h"
#include <atomic>
#include <filesystem>
#include <memory>
#include <mutex>
#include <optional>

namespace GenieLLMInternal
{
class GenieLLMModel : public LLMPipelinesNative::ILLMModel
{
  public:
    virtual ~GenieLLMModel() override;

    virtual bool Init(const LLMPipelinesNative::ConfigType &config) override;
    virtual std::unique_ptr<LLMPipelinesNative::ILLMModelContext> CreateContext(
        const LLMPipelinesNative::ConfigType &) override;
    virtual void Destroy() override;

  public:
    struct ModelFamilySettings
    {
        // Tool settings:
        // - tool structure is always assumed JSON, with variable boundaries

        // required non-empty: cannot detect tool calls in stream without it
        std::string toolStartMarker;
        // can be empty: if so, tool structure is assumed JSON and forwarded as-is to LLM Pipelines for further parsing
        std::string toolEndMarker;
    };

    struct SharedState
    {
        GenieFormatterWrapper promptFormatter;
        GenieConfig genieDialogConfig;
        ModelFamilySettings modelFamilySettings;
        bool sharedEngineEnabled;
        // needed to serialize any Genie API calls to shared engine from different Genie dialogs
        mutable std::mutex engineMutex;

        SharedState(GenieFormatterWrapper formatter, GenieConfig genieConfig, ModelFamilySettings settings,
                    bool sharedEngineEnabled)
            : promptFormatter(std::move(formatter)), genieDialogConfig(std::move(genieConfig)),
              modelFamilySettings(settings), sharedEngineEnabled(sharedEngineEnabled)
        {
        }
    };

  private:
    struct InitConfig
    {
        std::filesystem::path modelFolderPath;
        std::optional<std::string> modelFamily;
        std::optional<GenieLog_Level_t> logLevel;
        bool disableEngineSharing = false;

        static std::optional<InitConfig> readFromConfig(const LLMPipelinesNative::ConfigType &config);
    };

  private:
    LLMPipelinesNative::ConfigType m_config;
    std::shared_ptr<const SharedState> m_sharedState;
    // if using shared-engine, we need to set up an extra Genie Dialog for weights to be loaded and retained
    GenieDialogInstance m_loadingDialogInstance;

  private:
    static std::atomic<unsigned int> s_instanceCounter;
};

} // namespace GenieLLMInternal
