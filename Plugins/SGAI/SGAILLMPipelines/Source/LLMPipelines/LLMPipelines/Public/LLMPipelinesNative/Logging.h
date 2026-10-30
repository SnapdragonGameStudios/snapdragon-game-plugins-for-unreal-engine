// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <functional>
#include <string_view>

#ifndef LLMPIPELINES_API
#define LLMPIPELINES_API
#endif

namespace LLMPipelinesNative
{
enum class ELogLevel : unsigned char
{
    Error,
    Warning,
    Info,
    Verbose
};

/** @brief Emits a log line through the sink registered for categoryName, or the default sink if none is registered. */
LLMPIPELINES_API void log(ELogLevel level, std::string_view message, std::string_view categoryName,
                          std::string_view context, std::string_view caller);

using LogSinkFn = decltype(&log);

/** @brief Overrides the sink used for one log category.
 *  @warning Unsynchronised, and log() is called from background inference threads - register sinks at startup,
 *           before any inference begins. */
LLMPIPELINES_API void registerLogSink(std::string_view categoryName, LogSinkFn sink);

/** @brief Sets the sink for categories that have no sink of their own (stdout by default).
 *  @warning Same threading constraint as registerLogSink. */
LLMPIPELINES_API void setDefaultLogSink(LogSinkFn sink);

} // namespace LLMPipelinesNative

#ifndef LLMP_LOG_CATEGORY_NAME
#define LLMP_LOG_CATEGORY_NAME "LLMPipelinesNative"
#endif
#ifndef LLMP_LOG_CONTEXT
#define LLMP_LOG_CONTEXT "LLMP"
#endif

#define LLMP_LOG_WITH_LEVEL(level, msg)                                                                                \
    LLMPipelinesNative::log((level), (msg), LLMP_LOG_CATEGORY_NAME, LLMP_LOG_CONTEXT, __func__)

#define LLMP_LOG_ERROR(msg) LLMP_LOG_WITH_LEVEL(LLMPipelinesNative::ELogLevel::Error, (msg))
#define LLMP_LOG_WARNING(msg) LLMP_LOG_WITH_LEVEL(LLMPipelinesNative::ELogLevel::Warning, (msg))
#define LLMP_LOG_INFO(msg) LLMP_LOG_WITH_LEVEL(LLMPipelinesNative::ELogLevel::Info, (msg))
#define LLMP_LOG_VERBOSE(msg) LLMP_LOG_WITH_LEVEL(LLMPipelinesNative::ELogLevel::Verbose, (msg))
