// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMPipelinesNative/Utils.h"

#include <nlohmann/json.hpp>

#include <filesystem>
#include <fstream>

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "Utils"

// Filesystem utils
namespace LLMPipelinesNative
{
namespace
{
std::filesystem::path g_rootPath;
} // namespace

std::string loadFileToString(std::filesystem::path filePath)
{
    std::ifstream file(filePath.string());
    if (!file.good())
    {
        LLMP_LOG_ERROR("Failed file open: " + filePath.string());
        return "";
    }

    std::stringstream buffer;
    buffer << file.rdbuf();
    file.close();
    return buffer.str();
}

bool createDirs(std::filesystem::path dir)
{
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    if (ec)
    {
        LLMP_LOG_ERROR("Cannot create folder: " + dir.string() + "; error " + ec.message());
        return false;
    }
    return true;
}

bool writeStringToFile(std::filesystem::path filePath, const std::string &contents)
{
    if (filePath.has_parent_path() && !createDirs(filePath.parent_path()))
    {
        return false;
    }

    std::ofstream outFile(filePath.string());
    if (!outFile.good())
    {
        return false;
    }

    outFile << contents;

    return outFile.good();
}

void setLocalPathRoot(std::filesystem::path rootPath)
{
    if (!g_rootPath.empty())
    {
        LLMP_LOG_WARNING("Cannot set local path root as \"" + rootPath.string() + "\" when it is already set to \"" +
                         g_rootPath.string() + "\"");
        return;
    }
    if (rootPath.empty())
    {
        LLMP_LOG_WARNING("Local path root cannot be empty");
        return;
    }
    if (!rootPath.is_absolute())
    {
        LLMP_LOG_WARNING("Cannot set local path root to relative path \"" + rootPath.string() + "\"");
        return;
    }
    if (!std::filesystem::is_directory(rootPath))
    {
        LLMP_LOG_WARNING("Cannot set local path root to non-directory path \"" + rootPath.string() + "\"");
        return;
    }

    g_rootPath = rootPath;
    LLMP_LOG_INFO("Set local path root to: " + g_rootPath.string());
}

std::filesystem::path resolveLocalPath(std::filesystem::path path)
{
    if (g_rootPath.empty())
    {
        LLMP_LOG_INFO("Relative path requested before setLocalPathRoot was called. Returning as-is: " + path.string());
        return path;
    }
    if (path.empty())
    {
        LLMP_LOG_INFO("Empty path given, returning as-is");
        return path;
    }
    if (path.is_absolute())
    {
        LLMP_LOG_INFO("Absolute path given, returning as-is: " + path.string());
        return path;
    }

    auto resolvedPath = (g_rootPath / path);
    LLMP_LOG_INFO("Resolving local path: \"" + path.string() + "\" -> \"" + resolvedPath.string() + "\"");
    return resolvedPath;
}
} // namespace LLMPipelinesNative

// Config reading utils
namespace LLMPipelinesNative
{
bool readRequiredConfig(const ConfigType &config, const std::string &key, std::string &outValue)
{
    auto readResult = readOptionalConfig(config, key);
    if (!readResult)
    {
        LLMP_LOG_ERROR("Required config key absent: " + key);
        return false;
    }
    outValue = readResult.value();
    return true;
}
} // namespace LLMPipelinesNative

// Config override utils
namespace LLMPipelinesNative
{
namespace
{
void applyOverrides(ConfigType &base, const ConfigType &overlay)
{
    for (auto &[key, value] : overlay)
    {
        LLMP_LOG_VERBOSE("Overriding config for key " + key + ": " + base[key] + " -> " + value);
        base[key] = value;
    }
}
} // namespace

std::string applyConfigOverrides(ConfigType &refConfig, ConfigSectionLoaderType sectionLoader,
                                 const std::string &defaultProvider, const std::string &instanceSectionName)
{
    std::string outProviderName = defaultProvider;

    auto instanceSection = !instanceSectionName.empty() ? sectionLoader(instanceSectionName) : std::nullopt;
    if (instanceSection)
    {
        if (auto providerName = readOptionalConfig<std::string>(instanceSection.value(), PROVIDER_KEY))
        {
            outProviderName = providerName.value();
            instanceSection->erase(PROVIDER_KEY); // consumed here - must not leak into the provider's config map
            LLMP_LOG_VERBOSE("Provider overridden: " + defaultProvider + " -> " + outProviderName);
        }
    }
    if (auto providerSection = sectionLoader(outProviderName))
    {
        applyOverrides(refConfig, providerSection.value());
        LLMP_LOG_VERBOSE("Provider section overrides applied from section: " + outProviderName);
    }
    if (instanceSection)
    {
        applyOverrides(refConfig, instanceSection.value());
        LLMP_LOG_VERBOSE("Instance overrides applied from section: " + instanceSectionName);
    }

    LLMP_LOG_VERBOSE("Config overrides applied, returning provider: " + outProviderName);
    return outProviderName;
}

ConfigSectionLoaderType makeJsonConfigSectionLoader(const nlohmann::json &json)
{
    return [&json](const std::string &sectionName) -> std::optional<ConfigType> {
        auto it = json.find(sectionName);
        if (it == json.end() || !it->is_object())
        {
            return std::nullopt;
        }

        ConfigType result;
        for (auto &[key, value] : it->items())
        {
            result[key] = value.is_string() ? value.get<std::string>() : value.dump();
        }
        return result;
    };
}
} // namespace LLMPipelinesNative
