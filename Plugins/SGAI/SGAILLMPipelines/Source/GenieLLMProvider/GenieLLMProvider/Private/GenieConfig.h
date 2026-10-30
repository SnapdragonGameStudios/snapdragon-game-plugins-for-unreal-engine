// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <cstdint>
#include <filesystem>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>

namespace GenieLLMInternal
{
class GenieConfig
{
  public:
    struct SamplerOverrides
    {
        std::optional<float> temperature{};
        std::optional<unsigned int> topK{};
        std::optional<float> topP{};
        std::optional<unsigned int> seed{};

        inline bool hasAnyOverrides() const
        {
            return temperature || topK || topP || seed;
        }
    };

  public:
    using PathMutatorType = std::function<std::filesystem::path(const std::filesystem::path &)>;

  public:
    static std::optional<GenieConfig> create(const std::filesystem::path &configPath);

  public:
    bool isDialogConfig() const;

    std::string getBackendType() const;
    // UINT32_MAX when the config omits the limit - callers passing this straight back to Genie must handle that
    uint32_t getMaxNumTokens() const;
    bool isSharedEngineEnabled() const;
    void setupSharedEngine();
    void disableSharedEngine();

    // only visits a fixed allowlist of known path-bearing entries (dialog or embedding), not every string in the JSON
    void mutatePaths(PathMutatorType mutator);
    void applySamplerOverrides(const SamplerOverrides &samplerOverrides);

    std::string toJsonString() const;

  private:
    explicit GenieConfig(nlohmann::json json) : m_json(json)
    {
    }

  private:
    nlohmann::json m_json;
};
} // namespace GenieLLMInternal
