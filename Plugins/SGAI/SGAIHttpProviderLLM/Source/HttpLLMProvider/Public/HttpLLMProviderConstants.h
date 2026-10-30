// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"

namespace HttpLLMProviderConstants
{
// Connection
static constexpr const char *kApiBase = "api_base";
static constexpr const char *kApiScheme = "api_scheme";
static constexpr const char *kApiHost = "api_host";
static constexpr const char *kApiPort = "api_port";
static constexpr const char *kApiPath = "api_path";
static constexpr const char *kApiKey = "api_key";
static constexpr const char *kModel = "model";

// Generation
static constexpr const char *kMaxTokens = "max_tokens";
static constexpr const char *kTemperature = "temperature";
static constexpr const char *kStreaming = "streaming";

// Timeouts
static constexpr const char *kTimeoutSeconds = "timeout_seconds";

// INI section
static constexpr const TCHAR *kINISectionName = TEXT("HttpLLMProvider");

// Environment variable fallbacks for API key
static constexpr const TCHAR *kEnvOpenAIKey = TEXT("OPENAI_API_KEY");
static constexpr const TCHAR *kEnvGeminiKey = TEXT("GEMINI_API_KEY");

// Defaults
static constexpr int32 kDefaultMaxTokens = 1024;
static constexpr float kDefaultTemperature = 0.7f;
static constexpr int32 kDefaultTimeoutSeconds = 30;
} // namespace HttpLLMProviderConstants
