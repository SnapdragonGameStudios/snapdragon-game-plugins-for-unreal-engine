// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once
namespace HttpTTSConstants
{
// Provider config keys (read from FTTSConfigurationSettings::ProviderConfig).
// Note: audio format and sample rate are NOT here — they come from the
// top-level FTTSConfigurationSettings::AudioEncoding and ::SampleRate fields.
static constexpr const TCHAR *kApiBase = TEXT("api_base");
static constexpr const TCHAR *kApiKey = TEXT("api_key");
static constexpr const TCHAR *kVoiceId = TEXT("voice_id");
static constexpr const TCHAR *kModelId = TEXT("model_id");
static constexpr const TCHAR *kApiStyle = TEXT("api_style"); // elevenlabs | openai

// INI-friendly URL parts. UE's INI parser treats "//" as a comment and
// truncates "api_base=http://host" down to "http:". To allow full INI
// configuration (no Blueprint editing) for self-hosted servers, the base
// URL can instead be assembled from these slash-free parts:
//   api_scheme://api_host/api_path   e.g. http://10.0.0.5:8091/v1
// Used only when api_base is empty or was truncated to a bare scheme.
static constexpr const TCHAR *kApiScheme = TEXT("api_scheme"); // http | https
static constexpr const TCHAR *kApiHost = TEXT("api_host");     // host[:port]
static constexpr const TCHAR *kApiPath = TEXT("api_path");     // path after host, no leading slash (e.g. "v1")

// Timeouts
static constexpr const TCHAR *kTimeoutSeconds = TEXT("timeout_seconds");
// Environment variable fallback for the API key
static constexpr const TCHAR *kEnvElevenLabsKey = TEXT("ELEVENLABS_API_KEY");
// API style values
static constexpr const TCHAR *kStyleElevenLabs = TEXT("elevenlabs");
static constexpr const TCHAR *kStyleOpenAI = TEXT("openai");
// Defaults
static constexpr const TCHAR *kDefaultElevenLabsBase = TEXT("https://api.elevenlabs.io/v1");
static constexpr const TCHAR *kDefaultVoiceId = TEXT("21m00Tcm4TlvDq8ikWAM"); // ElevenLabs "Rachel"
static constexpr const TCHAR *kDefaultModelId = TEXT("eleven_multilingual_v2");
static constexpr const TCHAR *kDefaultApiScheme = TEXT("http");
static constexpr int32 kDefaultTimeoutSeconds = 30;
} // namespace HttpTTSConstants
