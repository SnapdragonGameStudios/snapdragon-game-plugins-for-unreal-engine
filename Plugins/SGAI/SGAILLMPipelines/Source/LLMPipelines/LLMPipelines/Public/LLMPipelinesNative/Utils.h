// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "LLMPipelinesNative/Logging.h"

#include <nlohmann/json_fwd.hpp>

#include <filesystem>
#include <map>
#include <optional>
#include <sstream>
#include <string>
#include <type_traits>

#ifndef LLMPIPELINES_API
#define LLMPIPELINES_API
#endif

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "Utils"

// NOTE: All methods here are optional utilities provided for convenience.
// LLM Pipelines consumers/providers can choose to implement/use their own primitives for any of these.

// Filesystem utils
namespace LLMPipelinesNative
{
/** @brief Reads a whole file into a string.
 *  @return File contents, or an empty string on failure - indistinguishable from a genuinely empty file. */
LLMPIPELINES_API std::string loadFileToString(std::filesystem::path filePath);

/** @brief Creates dir and any missing parents; succeeds if it already exists.
 *  @return true if the directory exists on return. */
LLMPIPELINES_API bool createDirs(std::filesystem::path dir);

/** @brief Writes contents to filePath, creating missing parent directories and overwriting any existing file.
 *  @return true if the file was opened and fully written successfully. */
LLMPIPELINES_API bool writeStringToFile(std::filesystem::path filePath, const std::string &contents);

/** @brief Sets the root that resolveLocalPath prepends to relative paths.
 *  @note Write-once: the call is ignored (and an error logged) if the root is already set, or if rootPath is not an
 *        existing absolute directory. */
LLMPIPELINES_API void setLocalPathRoot(std::filesystem::path rootPath);

/** @brief Resolves a relative path against the root set by setLocalPathRoot.
 *  @return The path unchanged if it is absolute or empty, or if no root has been set yet; otherwise root / path. */
LLMPIPELINES_API std::filesystem::path resolveLocalPath(std::filesystem::path path);
} // namespace LLMPipelinesNative

// Config reading utils
namespace LLMPipelinesNative
{
using ConfigType = std::map<std::string, std::string>;
template <typename T> using ConfigParseFnType = std::optional<T> (*)(const std::string &);

LLMPIPELINES_API bool readRequiredConfig(const ConfigType &config, const std::string &key, std::string &outValue);

template <typename T = std::string>
std::optional<T> readOptionalConfig(const ConfigType &config, const std::string &key,
                                    ConfigParseFnType<T> parser = nullptr)
{
    auto itr = config.find(key);
    if (itr == config.end())
    {
        LLMP_LOG_INFO("Config key absent: " + key);
        return std::nullopt;
    }

    if (!parser)
    {
        // for strings, no parser => return directly
        if constexpr (std::is_same_v<T, std::string>)
        {
            return itr->second;
        }
        // otherwise, skip (parser required in this case)
        LLMP_LOG_WARNING("readOptionalConfig called without a parser for a non-string config key: " + key);
        return std::nullopt;
    }

    if (auto parsed = parser(itr->second))
    {
        return parsed;
    }

    LLMP_LOG_WARNING("Invalid optional config value for key " + key);
    return std::nullopt;
}

// of the type ConfigParseFnType<T>
template <typename T> std::optional<T> tryParse(const std::string &text)
{
    std::istringstream ss(text);
    T val;
    return (ss >> val && ss.eof()) ? std::optional<T>(val) : std::nullopt; // fail if trailing chars remain
}
} // namespace LLMPipelinesNative

// Config override utils
namespace LLMPipelinesNative
{
using ConfigSectionLoaderType = std::function<std::optional<ConfigType>(const std::string &)>;

constexpr const char *PROVIDER_KEY = "_provider";

// Resolves the effective provider name (defaultProvider, unless instanceSectionName's section overrides it via
// PROVIDER_KEY), and overrides the given config with merged provider-tier + instance-tier config, via sectionLoader.
// Returns the resolved provider name.
LLMPIPELINES_API std::string applyConfigOverrides(ConfigType &refConfig, ConfigSectionLoaderType sectionLoader,
                                                  const std::string &defaultProvider,
                                                  const std::string &instanceSectionName = "");

/** @brief Builds a section loader backed by a JSON object, treating each top-level object member as a config section.
 *  @warning Captures json by reference - the returned loader must not outlive it. */
LLMPIPELINES_API ConfigSectionLoaderType makeJsonConfigSectionLoader(const nlohmann::json &json);
} // namespace LLMPipelinesNative
