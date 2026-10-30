// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/FrameworkUtils.h"

#include "Misc/ConfigCacheIni.h"

#include <optional>

namespace LLMPipelinesUE
{
std::map<std::string, std::string> ToStdMap(const TMap<FString, FString> &InMap)
{
    std::map<std::string, std::string> OutStdMap;

    for (auto &Pair : InMap)
    {
        OutStdMap.emplace(ToStdString(Pair.Key), ToStdString(Pair.Value));
    }
    return OutStdMap;
}

std::string ToStdString(const FString &Str)
{
    return Str.IsEmpty() ? std::string() : TCHAR_TO_UTF8(*Str);
}

FString ToFString(const std::string &Str)
{
    return FString(UTF8_TO_TCHAR(Str.c_str()));
}

std::vector<float> ToStdVector(const TArray<float> &InArray)
{
    std::vector<float> Result;
    for (float Value : InArray)
    {
        Result.push_back(Value);
    }
    return Result;
}

TArray<float> ToTArray(const std::vector<float> &InVector)
{
    TArray<float> Result;
    if (!InVector.empty())
    {
        Result.Append(InVector.data(), InVector.size());
    }
    return Result;
}

TOptional<TMap<FString, FString>> LoadINISection(const FString &SectionName)
{
    TMap<FString, FString> Result;
#if WITH_EDITOR
    // Re-read the ini from disk rather than using the cached GConfig, so that a second PIE session in the same editor
    // process picks up ini edits made since the editor started.
    FConfigFile Config;
    FConfigCacheIni::LoadLocalIniFile(Config, TEXT("Engine"), true);
    const FConfigSection *Section = Config.FindSection(*SectionName);
    if (!Section)
    {
        return NullOpt;
    }
    for (const auto &Pair : *Section)
    {
        Result.FindOrAdd(Pair.Key.ToString()) = Pair.Value.GetValue();
    }
#else
    TArray<FString> Lines;
    if (!GConfig || !GConfig->GetSection(*SectionName, Lines, GEngineIni))
    {
        return NullOpt;
    }
    for (const FString &Line : Lines)
    {
        FString Key;
        FString Value;

        if (Line.Split(TEXT("="), &Key, &Value))
        {
            Key.TrimStartAndEndInline();
            Value.TrimStartAndEndInline();

            if (!Key.IsEmpty())
            {
                Result.FindOrAdd(Key) = Value;
            }
        }
    }
#endif
    return Result;
}

namespace
{
std::optional<LLMPipelinesNative::ConfigType> LoadINISectionNative(const std::string &SectionName)
{
    if (auto Section = LoadINISection(ToFString(SectionName)))
    {
        return ToStdMap(*Section);
    }
    return std::nullopt;
}
} // namespace

FString ApplyINIConfigOverrides(LLMPipelinesNative::ConfigType &RefConfig, const FString &DefaultProviderName,
                                const FString &InstanceSectionName)
{
    auto Result = LLMPipelinesNative::applyConfigOverrides(
        RefConfig, LoadINISectionNative, ToStdString(DefaultProviderName), ToStdString(InstanceSectionName));
    return ToFString(Result);
}
} // namespace LLMPipelinesUE
