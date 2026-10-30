// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieConfig.h"
#include "GenieLLMProviderConstants.h"
#include "GenieLogUtils.h"
#include "LLMPipelinesNative/Utils.h"
#include <nlohmann/json.hpp>

using namespace nlohmann::json_literals;

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieConfig"

namespace GenieLLMInternal
{
static const std::initializer_list<nlohmann::json::json_pointer> GENIE_DIALOG_PATHS = {
    "/dialog/tokenizer/path"_json_pointer,
    "/dialog/engine/backend/extensions"_json_pointer,
    "/dialog/engine/model/library/model-bin"_json_pointer,
    "/dialog/engine/model/binary/ctx-bins"_json_pointer,
    "/dialog/engine/model/binary/lora/adapters/bin-sections"_json_pointer,
    "/dialog/engine/embedding/lut-path"_json_pointer,
};

static const std::initializer_list<nlohmann::json::json_pointer> GENIE_EMBEDDING_PATHS = {
    "/embedding/tokenizer/path"_json_pointer,
    "/embedding/engine/backend/extensions"_json_pointer,
    "/embedding/engine/model/library/model-bin"_json_pointer,
    "/embedding/engine/model/binary/ctx-bins"_json_pointer,
    "/embedding/engine/model/binary/lora/adapters/bin-sections"_json_pointer,
    "/embedding/engine/embedding/lut-path"_json_pointer,
};

std::optional<GenieConfig> GenieConfig::create(const std::filesystem::path &configPath)
{
    const auto configJsonStr = LLMPipelinesNative::loadFileToString(configPath);
    if (configJsonStr.empty())
    {
        LLMP_LOG_ERROR("Config file open failed");
        return std::nullopt;
    }
    nlohmann::json json = nlohmann::json::parse(configJsonStr, nullptr, false);
    if (json.is_discarded())
    {
        LLMP_LOG_ERROR("Config JSON parse failed");
        return std::nullopt;
    }

    auto config = GenieConfig(json);
    // resolve all relative paths to configPath's containing folder
    config.mutatePaths([&configPath](const std::filesystem::path &path) {
        return path.is_relative() ? (configPath.parent_path() / path) : path;
    });
    return config;
}

bool GenieConfig::isDialogConfig() const
{
    return m_json.contains("dialog");
}

std::string GenieConfig::getBackendType() const
{
    return m_json["/dialog/engine/backend/type"_json_pointer].get<std::string>();
}

uint32_t GenieConfig::getMaxNumTokens() const
{
    auto ptr = "/dialog/max-num-tokens"_json_pointer;
    return m_json.contains(ptr) ? m_json[ptr].get<unsigned int>() : UINT32_MAX;
}

bool GenieConfig::isSharedEngineEnabled() const
{
    auto ptr = nlohmann::json::json_pointer("/dialog/engine/backend/" + getBackendType() + "/shared-engine");
    return m_json.contains(ptr) && m_json[ptr].is_boolean() && m_json[ptr].get<bool>();
}

void GenieConfig::setupSharedEngine()
{
    if (!isDialogConfig())
    {
        LLMP_LOG_ERROR("Shared engine setup is currently only performed for Genie Dialog models.");
        return;
    }

    // force shared engine flags to true
    auto backendType = getBackendType();
    if (backendType == "QnnHtp")
    {
        // set shared-engine as well as allow-async-init (both needed as per Genie SDK docs)
        // add if absent, overwrite if present

        auto sharedEnginePtr = "/dialog/engine/backend/QnnHtp/shared-engine"_json_pointer;
        auto allowAsyncInitPtr = "/dialog/engine/backend/QnnHtp/allow-async-init"_json_pointer;
        m_json[sharedEnginePtr] = true;
        m_json[allowAsyncInitPtr] = true;

        LLMP_LOG_VERBOSE(
            std::string("Set Genie dialog flags to true for engine sharing: shared-engine, allow-async-init ") +
            "[backend " + backendType + "]");
        LLMP_LOG_WARNING("Known limitation: sporadic failures/crashes at init time with shared-engine usage on HTP. "
                         "If you face these issues, please try a different Genie-supported LLM, or "
                         "set \"" +
                         KEY_DISABLE_ENGINE_SHARING +
                         "\" to true in the model config (so each model context will load its own copy of weights).");
    }
    else if (backendType == "QnnGenAiTransformer")
    {
        // set shared-engine alone
        // add if absent, overwrite if present

        auto sharedEnginePtr = "/dialog/engine/backend/QnnGenAiTransformer/shared-engine"_json_pointer;
        m_json[sharedEnginePtr] = true;

        LLMP_LOG_VERBOSE(std::string("Set Genie dialog flag to true for engine sharing: shared-engine ") + "[backend " +
                         backendType + "]");
    }
    else
    {
        LLMP_LOG_ERROR("Shared engine not supported on provided backend: " + backendType);
        return;
    }
}

void GenieConfig::disableSharedEngine()
{
    if (!isDialogConfig())
    {
        LLMP_LOG_ERROR("Shared engine setup is currently only performed for Genie Dialog models.");
        return;
    }

    auto backendType = getBackendType();
    auto sharedEngineLoc = nlohmann::json::json_pointer("/dialog/engine/backend/" + backendType + "/shared-engine");
    m_json[sharedEngineLoc] = false;

    LLMP_LOG_VERBOSE(std::string("Set Genie dialog flag to false to force-disable engine sharing: shared-engine ") +
                     "[backend " + backendType + "]");
}

void GenieConfig::mutatePaths(PathMutatorType mutator)
{
    const auto &paths = isDialogConfig() ? GENIE_DIALOG_PATHS : GENIE_EMBEDDING_PATHS;
    for (auto &entry : paths)
    {
        if (!m_json.contains(entry))
        {
            continue;
        }
        for (auto &it : m_json[entry])
        {
            if (it == nullptr || !it.is_string())
            {
                continue;
            }

            std::filesystem::path currentPath(it.get<std::string>());
            std::filesystem::path mutatedPath = mutator(currentPath);
            LLMP_LOG_VERBOSE("Entry " + entry.to_string() + ": mutating path " + currentPath.string() + " -> " +
                             mutatedPath.string());
            it = mutatedPath.string();
        }
    }
}

void GenieConfig::applySamplerOverrides(const SamplerOverrides &samplerOverrides)
{
    if (!isDialogConfig())
    {
        LLMP_LOG_ERROR("Sampler overrides only supported for Genie Dialog configs.");
        return;
    }
    if (!samplerOverrides.hasAnyOverrides())
    {
        LLMP_LOG_INFO("No overrides given - skipping sampler overrides");
        return;
    }

    auto &samplerConfig = m_json["/dialog/sampler"_json_pointer]; // create if not present
    if (samplerOverrides.temperature)
    {
        samplerConfig["temp"] = samplerOverrides.temperature.value();
    }
    if (samplerOverrides.topK)
    {
        samplerConfig["top-k"] = samplerOverrides.topK.value();
    }
    if (samplerOverrides.topP)
    {
        samplerConfig["top-p"] = samplerOverrides.topP.value();
    }

    // Treat the seed as a special case: apply its override if given, but alert the user to an existing seed if not
    // (since any existing seed that is not -1 will make output deterministic for the same prompt + sampler config)
    if (samplerOverrides.seed)
    {
        samplerConfig["seed"] = samplerOverrides.seed.value();
    }
    else if (samplerConfig.contains("seed"))
    {
        LLMP_LOG_WARNING("No seed override given => assumed that non-deterministic behavior (variable "
                         "seeding) is necessary, so removing the pre-existing seed value (" +
                         samplerConfig["seed"].dump() + "). Pass a seed override to ensure determinism.");
        LLMP_LOG_WARNING("Due to known issues, this non-determinism does not survive a Reset call - "
                         "after a successful Reset, the sampler becomes deterministic again.");
        samplerConfig.erase("seed");
    }

    LLMP_LOG_VERBOSE("Applied sampler overrides");
}

std::string GenieConfig::toJsonString() const
{
    return m_json.dump();
}
} // namespace GenieLLMInternal
