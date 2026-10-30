// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "GenieLogUtils.h"

#include <vector>

#undef LLMP_LOG_CONTEXT // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieLogUtils"

namespace GenieLLMInternal
{
namespace
{
LLMPipelinesNative::ELogLevel convertGenieLogLevel(const GenieLog_Level_t &logLevel)
{
    switch (logLevel)
    {
    case GenieLog_Level_t::GENIE_LOG_LEVEL_ERROR:
        return LLMPipelinesNative::ELogLevel::Error;
    case GenieLog_Level_t::GENIE_LOG_LEVEL_WARN:
        return LLMPipelinesNative::ELogLevel::Warning;
    case GenieLog_Level_t::GENIE_LOG_LEVEL_INFO:
        return LLMPipelinesNative::ELogLevel::Info;
    case GenieLog_Level_t::GENIE_LOG_LEVEL_VERBOSE:
        return LLMPipelinesNative::ELogLevel::Verbose;
    }
    return LLMPipelinesNative::ELogLevel::Error;
}

bool getGenieStatusInfo(Genie_Status_t status, std::string &outStatusString, LLMPipelinesNative::ELogLevel &outLogLevel)
{
    std::string label;
    bool success = false;

    switch (status)
    {
    case GENIE_STATUS_SUCCESS:
        success = true;
        label = "success";
        outLogLevel = LLMPipelinesNative::ELogLevel::Verbose;
        break;
    case GENIE_STATUS_WARNING_ABORTED:
        label = "aborted";
        outLogLevel = LLMPipelinesNative::ELogLevel::Info;
        break;
    case GENIE_STATUS_WARNING_PAUSED:
        label = "paused";
        outLogLevel = LLMPipelinesNative::ELogLevel::Info;
        break;
    default:
        if (status > 0) // warning as per Genie SDK conventions
        {
            outLogLevel = LLMPipelinesNative::ELogLevel::Warning;
            label = "Genie SDK WARNING. Look up the status code in GenieCommon.h for more info.";
        }
        else // error as per Genie SDK conventions
        {
            outLogLevel = LLMPipelinesNative::ELogLevel::Error;
            label = "Genie SDK ERROR. Look up the status code in GenieCommon.h for more info.";
        }
        break;
    }
    outStatusString = "(Status code " + std::to_string(status) + " - " + label + ")";
    return success;
}
} // namespace

std::optional<GenieLog_Level_t> tryGetGenieLogLevel(const std::string &levelStr)
{
    if (levelStr == "verbose")
    {
        return GenieLog_Level_t::GENIE_LOG_LEVEL_VERBOSE;
    }
    else if (levelStr == "warn")
    {
        return GenieLog_Level_t::GENIE_LOG_LEVEL_WARN;
    }
    else if (levelStr == "info")
    {
        return GenieLog_Level_t::GENIE_LOG_LEVEL_INFO;
    }
    else if (levelStr == "error")
    {
        return GenieLog_Level_t::GENIE_LOG_LEVEL_ERROR;
    }

    return std::nullopt;
}

std::string getGenieLogLevelString(GenieLog_Level_t logLevel)
{
    switch (logLevel)
    {
    case GenieLog_Level_t::GENIE_LOG_LEVEL_ERROR:
        return "ERROR";
    case GenieLog_Level_t::GENIE_LOG_LEVEL_WARN:
        return "Warning";
    case GenieLog_Level_t::GENIE_LOG_LEVEL_INFO:
        return "Info";
    case GenieLog_Level_t::GENIE_LOG_LEVEL_VERBOSE:
        return "Verbose";
    }
    return "";
}

bool genieCall(Genie_Status_t status, const std::string &what)
{
    std::string statusStr;
    LLMPipelinesNative::ELogLevel logLevel;
    bool success = getGenieStatusInfo(status, statusStr, logLevel);

    std::string prefix = what;
    if (auto paren = what.find('('); paren != std::string::npos)
    {
        prefix = what.substr(0, paren);
    }
    LLMP_LOG_WITH_LEVEL(logLevel, prefix + " -> " + statusStr);
    return success;
}

#undef LLMP_LOG_CONTEXT             // suppress macro redefinition warning
#define LLMP_LOG_CONTEXT "GenieSDK" // specific to the Genie log callback

void genieLogCallback(const GenieLog_Handle_t handle, const char *fmt, GenieLog_Level_t level, uint64_t timestamp,
                      va_list args)
{
    std::string output;
    va_list args2;
    va_copy(args2, args);

    int len = vsnprintf(nullptr, 0, fmt, args);

    if (len > 0)
    {
        std::vector<char> buffer(len + 1);
        vsnprintf(buffer.data(), buffer.size(), fmt, args2);
        output = std::string(buffer.begin(), buffer.end());
    }

    LLMP_LOG_WITH_LEVEL(convertGenieLogLevel(level), output);
}

} // namespace GenieLLMInternal
