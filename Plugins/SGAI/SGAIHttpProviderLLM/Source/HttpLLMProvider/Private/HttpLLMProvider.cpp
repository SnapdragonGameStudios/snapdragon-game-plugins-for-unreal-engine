// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpLLMProvider.h"

#include "HttpLLMModel.h"
#include "HttpLLMProviderConstants.h"
#include "HttpLLMProviderModule.h"
#include "Misc/ConfigCacheIni.h"

namespace
{
// UE's INI parser treats "//" as a comment delimiter, truncating URLs like
// "https://api.groq.com/openai/v1" to "https:". For INI configuration the
// slash-free keys api_scheme/api_host/api_port/api_path are assembled into
// api_base here. A valid api_base (e.g. from Blueprint config) wins.
void AssembleApiBaseFromParts(std::map<std::string, std::string> &Config)
{
    using namespace HttpLLMProviderConstants;

    auto GetVal = [&](const char *Key) -> std::string {
        auto It = Config.find(Key);
        return (It != Config.end()) ? It->second : std::string();
    };

    std::string Base = GetVal(kApiBase);
    const bool bTruncated = !Base.empty() && Base.back() == ':'; // "https:" / "http:"

    if (!Base.empty() && !bTruncated)
    {
        return;
    }

    std::string Scheme = GetVal(kApiScheme);
    const std::string Host = GetVal(kApiHost);
    const std::string Port = GetVal(kApiPort);
    const std::string Path = GetVal(kApiPath);

    if (Scheme.empty() && bTruncated)
    {
        Scheme = Base.substr(0, Base.size() - 1); // "https:" -> "https"
    }

    if (Host.empty())
    {
        if (bTruncated)
        {
            UE_LOG(LogHttpLLMProvider, Warning,
                   TEXT("api_base looks truncated by the INI parser ('%s'). "
                        "UE INI strips '//' as a comment. Either set api_base in the "
                        "Blueprint config map, or use api_scheme/api_host/api_path "
                        "(and optional api_port) keys in the INI instead."),
                   UTF8_TO_TCHAR(Base.c_str()));
        }
        return;
    }

    if (Scheme.empty())
    {
        Scheme = "https";
    }

    std::string Assembled = Scheme + "://" + Host;
    if (!Port.empty())
    {
        Assembled += ":" + Port;
    }
    if (!Path.empty())
    {
        if (Path[0] != '/')
        {
            Assembled += "/";
        }
        Assembled += Path;
    }

    Config[kApiBase] = Assembled;
    UE_LOG(LogHttpLLMProvider, Log, TEXT("Initialize: assembled api_base from parts: %s"),
           UTF8_TO_TCHAR(Assembled.c_str()));
}
} // namespace

std::unique_ptr<LLMPipelinesNative::ILLMModel> FHttpLLMProvider::CreateLLMModel(
    const std::map<std::string, std::string> &config)
{
    using namespace HttpLLMProviderConstants;

    // Merge: INI defaults -> Blueprint config (Blueprint wins)
    std::map<std::string, std::string> MergedConfig = LoadINIDefaults();
    for (const auto &Pair : config)
    {
        MergedConfig[Pair.first] = Pair.second;
    }

    AssembleApiBaseFromParts(MergedConfig);

    // Environment variable fallback for api_key
    if (MergedConfig.find(kApiKey) == MergedConfig.end() || MergedConfig[kApiKey].empty())
    {
        FString EnvKey = FPlatformMisc::GetEnvironmentVariable(kEnvOpenAIKey);
        if (EnvKey.IsEmpty())
        {
            EnvKey = FPlatformMisc::GetEnvironmentVariable(kEnvGeminiKey);
        }
        if (!EnvKey.IsEmpty())
        {
            MergedConfig[kApiKey] = TCHAR_TO_UTF8(*EnvKey);
            UE_LOG(LogHttpLLMProvider, Log, TEXT("API key loaded from environment variable"));
        }
    }

    auto Model = std::make_unique<FHttpLLMModel>();
    if (!Model->Init(MergedConfig))
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("Failed to initialize HttpLLMModel"));
        return nullptr;
    }
    return Model;
}

std::unique_ptr<LLMPipelinesNative::IEmbedder> FHttpLLMProvider::CreateEmbedder(
    const std::map<std::string, std::string> &config)
{
    // HTTP embedding provider (OpenAI /v1/embeddings)
    return nullptr;
}

std::unique_ptr<LLMPipelinesNative::IVectorDB> FHttpLLMProvider::CreateVectorDB(
    const std::map<std::string, std::string> &config)
{
    return nullptr;
}

std::map<std::string, std::string> FHttpLLMProvider::LoadINIDefaults() const
{
    std::map<std::string, std::string> Defaults;
    const FString Section = HttpLLMProviderConstants::kINISectionName;

    auto ReadKey = [&](const FString &Key) {
        FString Value;
        if (GConfig && GConfig->GetString(*Section, *Key, Value, GEngineIni) && !Value.IsEmpty())
        {
            Defaults[TCHAR_TO_UTF8(*Key)] = TCHAR_TO_UTF8(*Value);
        }
    };

    ReadKey(TEXT("api_base"));
    ReadKey(TEXT("api_scheme"));
    ReadKey(TEXT("api_host"));
    ReadKey(TEXT("api_port"));
    ReadKey(TEXT("api_path"));
    ReadKey(TEXT("api_key"));
    ReadKey(TEXT("model"));
    ReadKey(TEXT("max_tokens"));
    ReadKey(TEXT("temperature"));
    ReadKey(TEXT("streaming"));
    ReadKey(TEXT("timeout_seconds"));
    return Defaults;
}
