// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieLLMModel.h"

#include "GenieConfig.h"
#include "GenieLLMContext.h"
#include "GenieLLMProviderConstants.h"
#include "GenieLogUtils.h"

#include "QAIRTPlatformUtils.h"

#include "LLMPipelinesNative/Utils.h"

#include <algorithm>
#include <cctype>
#include <filesystem>

using namespace LLMPipelinesNative;

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieLLMModel"

namespace GenieLLMInternal
{

static const std::map<std::string, GenieLLMModel::ModelFamilySettings> MODEL_FAMILY_SETTINGS_MAP = {
    {MODEL_FAMILY_QWEN, {"<tool_call>", "</tool_call>"}},
    {MODEL_FAMILY_LLAMA, {"<|python_tag|>", ""}},
};

static std::optional<std::string> tryParseModelFamily(const std::string &valueStr)
{
    if (MODEL_FAMILY_SETTINGS_MAP.find(valueStr) == MODEL_FAMILY_SETTINGS_MAP.end())
    {
        return std::nullopt;
    }
    return valueStr;
}

} // namespace GenieLLMInternal

namespace GenieLLMInternal
{
std::atomic<unsigned int> GenieLLMModel::s_instanceCounter{0};

std::optional<GenieLLMModel::InitConfig> GenieLLMModel::InitConfig::readFromConfig(const ConfigType &config)
{
    InitConfig result;

    std::string outValue;
    if (!readRequiredConfig(config, KEY_MODEL_FOLDER, outValue))
    {
        return std::nullopt;
    }
    result.modelFolderPath = resolveLocalPath(outValue);

    result.modelFamily = readOptionalConfig(config, KEY_MODEL_FAMILY, tryParseModelFamily);

    result.logLevel = readOptionalConfig(config, KEY_LOG_LEVEL, tryGetGenieLogLevel);

    auto disableEngineSharingValue = readOptionalConfig(config, KEY_DISABLE_ENGINE_SHARING).value_or("");
    std::transform(disableEngineSharingValue.begin(), disableEngineSharingValue.end(),
                   disableEngineSharingValue.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    result.disableEngineSharing = disableEngineSharingValue == "true";

    return result;
}

GenieLLMModel::~GenieLLMModel()
{
    Destroy();
}

bool GenieLLMModel::Init(const ConfigType &config)
{
    m_config = config;

    auto initConfig = InitConfig::readFromConfig(config);
    if (!initConfig)
    {
        LLMP_LOG_ERROR("Invalid model config provided");
        return false;
    }

    auto promptFormatter = GenieFormatterWrapper::create(initConfig->modelFolderPath);
    if (!promptFormatter)
    {
        LLMP_LOG_ERROR("Prompt formatter init failed for folder: " + initConfig->modelFolderPath.string());
        return false;
    }

    auto genieConfigPath = initConfig->modelFolderPath / FNAME_GENIE_CONFIG;
    auto genieConfig = GenieConfig::create(genieConfigPath);
    if (!genieConfig)
    {
        LLMP_LOG_ERROR("Genie config file read/parse failed: " + genieConfigPath.string());
        return false;
    }
    if (genieConfig->getBackendType() == "QnnHtp" && !UQAIRTPlatformUtils::IsARM64Host())
    {
        LLMP_LOG_ERROR("HTP model folder provided but incompatible with non-ARM64 host machine. Genie config path: " +
                       genieConfigPath.string());
        return false;
    }

    auto modelFamilySettings = MODEL_FAMILY_SETTINGS_MAP.at(initConfig->modelFamily.value_or(DEFAULT_MODEL_FAMILY));

    if (initConfig->disableEngineSharing)
    {
        genieConfig->disableSharedEngine();
    }
    else
    {
        genieConfig->setupSharedEngine();

        // Path salting: when shared engine is set up, different GenieLLMModel instances using the same Genie config
        // JSON will end up sharing the same engine and weights (which violates the fact that they are different
        // instances). So, perform dummy insertions of "./" to config JSON paths to make sure such model instances do
        // not use a shared engine.
        unsigned int numDummyPathInsertions = s_instanceCounter++;
        if (numDummyPathInsertions == 0)
        {
            LLMP_LOG_VERBOSE("Path salting: skipping dummy path insertions for model ID 0");
        }
        else
        {
            LLMP_LOG_VERBOSE("Path salting: performing " + std::to_string(numDummyPathInsertions) +
                             " dummy path insertions");
            genieConfig->mutatePaths([numDummyPathInsertions](const std::filesystem::path &path) {
                const std::filesystem::path dummyPath{"."};

                auto filename = path.filename();
                for (unsigned int insertionIdx = 0; insertionIdx < numDummyPathInsertions; ++insertionIdx)
                {
                    filename = dummyPath / filename;
                }
                auto result = path;
                result.replace_filename(filename);
                return result;
            });
        }
    }

    auto modelSharingEnabled = genieConfig->isSharedEngineEnabled();
    if (modelSharingEnabled)
    {
        LLMP_LOG_VERBOSE(
            "Model sharing ENABLED - loading model's weights now (reused across contexts created from it)");

        m_loadingDialogInstance =
            GenieDialogInstance::Builder(genieConfig.value()).withLogger(initConfig->logLevel).build();
        if (!m_loadingDialogInstance)
        {
            LLMP_LOG_ERROR("Genie model init failed for folder: " + initConfig->modelFolderPath.string());
            --s_instanceCounter;
            return false;
        }
    }
    else
    {
        LLMP_LOG_WARNING(
            "Model sharing DISABLED - each created model context will load and use its own copy of weights at init");
    }

    m_sharedState = std::make_shared<SharedState>(std::move(*promptFormatter), std::move(*genieConfig),
                                                  modelFamilySettings, modelSharingEnabled);

    LLMP_LOG_VERBOSE("Model init success");

    return true;
}

void GenieLLMModel::Destroy()
{
    LLMP_LOG_VERBOSE("Destroying LLM Model");
    if (m_loadingDialogInstance)
    {
        m_loadingDialogInstance.reset();
        --s_instanceCounter;
    }

    m_sharedState.reset();
    m_config.clear();
}

std::unique_ptr<ILLMModelContext> GenieLLMModel::CreateContext(const ConfigType &config)
{
    ConfigType contextConfig = m_config;
    for (const auto &pair : config)
    {
        contextConfig.insert(pair);
    }

    std::unique_ptr<GenieLLMContext> context = std::make_unique<GenieLLMContext>(m_sharedState);
    if ((context != nullptr) && !context->Init(contextConfig))
    {
        context.reset();
    }
    return context;
}
} // namespace GenieLLMInternal
