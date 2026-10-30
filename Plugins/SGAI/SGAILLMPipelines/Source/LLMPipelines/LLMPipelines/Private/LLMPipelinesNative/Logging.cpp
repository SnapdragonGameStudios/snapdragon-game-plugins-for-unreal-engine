// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "LLMPipelinesNative/Logging.h"

#include <iostream>
#include <string>
#include <unordered_map>

namespace LLMPipelinesNative
{
namespace
{
std::unordered_map<std::string, LogSinkFn> g_sinks;

static const char *getLogLevelString(ELogLevel level)
{
    static const char *LOG_LEVEL_STRINGS[] = {"ERROR", "WARN", "INFO", "VERBOSE"};
    return (level <= ELogLevel::Verbose) ? LOG_LEVEL_STRINGS[static_cast<unsigned char>(level)] : "";
}

void basicStdoutSink(ELogLevel level, std::string_view message, std::string_view categoryName, std::string_view context,
                     std::string_view caller)
{
    std::cout << "[" << categoryName << "][" << getLogLevelString(level) << "]\t[" << context << "] " << caller
              << "(): " << message << std::endl;
}

LogSinkFn g_defaultSink = basicStdoutSink;
} // namespace

void log(ELogLevel level, std::string_view message, std::string_view categoryName, std::string_view context,
         std::string_view caller)
{
    auto it = g_sinks.find(std::string(categoryName));
    (it != g_sinks.end() ? it->second : g_defaultSink)(level, message, categoryName, context, caller);
}

void registerLogSink(std::string_view categoryName, LogSinkFn sink)
{
    g_sinks[std::string(categoryName)] = std::move(sink);
}

void setDefaultLogSink(LogSinkFn sink)
{
    g_defaultSink = sink;
}

} // namespace LLMPipelinesNative
