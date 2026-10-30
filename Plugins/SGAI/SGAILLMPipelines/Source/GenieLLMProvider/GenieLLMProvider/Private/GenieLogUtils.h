// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "Genie/GenieLog.h"
#include "LLMPipelinesNative/Logging.h"

#include <optional>
#include <string>

#undef LLMP_LOG_CATEGORY_NAME // suppress macro redefinition warning
#define LLMP_LOG_CATEGORY_NAME "GenieLLMProvider"

namespace GenieLLMInternal
{
std::optional<GenieLog_Level_t> tryGetGenieLogLevel(const std::string &levelStr);

std::string getGenieLogLevelString(GenieLog_Level_t logLevel);

bool genieCall(Genie_Status_t status, const std::string &what);

void genieLogCallback(const GenieLog_Handle_t handle, const char *fmt, GenieLog_Level_t level, uint64_t timestamp,
                      va_list args);
} // namespace GenieLLMInternal

#define GENIE_CALL(status_expr) GenieLLMInternal::genieCall((status_expr), #status_expr)
