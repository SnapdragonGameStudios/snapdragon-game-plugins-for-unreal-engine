// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/LLMToolRegistryAsset.h"

#if WITH_EDITOR

#include "Framework/LLMToolOps.h"
#include "LLMPipelinesModule.h" // for the log category LogLLMPipelines
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

void ULLMToolRegistryAsset::PopulateRegistry()
{
    if (!ExecutorClass.Get())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Cannot populate tool registry - executor class not set"));
        return;
    }

    TArray<FLLMToolDef> OldTools = Tools;
    Tools.Empty();

    for (TFieldIterator<UFunction> FuncIter(ExecutorClass.Get()); FuncIter; ++FuncIter)
    {
        UFunction *Func = *FuncIter;
        if (!Func->GetAuthoredName().StartsWith(ToolPrefix))
        {
            continue;
        }

        const FString FuncName = Func->GetAuthoredName();

        FLLMToolDef Def;
        Def.FunctionName = FuncName;

        // Preserve user-entered descriptions from the previous list so repopulation doesn't erase them.
        if (const FLLMToolDef *OldDef =
                OldTools.FindByPredicate([&FuncName](const FLLMToolDef &D) { return D.FunctionName == FuncName; }))
        {
            Def.Description = OldDef->Description;
            Def.ArgDescriptions = OldDef->ArgDescriptions;
        }

        if (Def.Description.IsEmpty())
        {
            // fallback: use UFUNCTION ToolTip meta as description
            Def.Description = Func->GetMetaData(TEXT("ToolTip"));
        }

        for (TFieldIterator<FProperty> ArgIter(Func); ArgIter; ++ArgIter)
        {
            if (!LLMToolOps::IsInputParameter(*ArgIter))
            {
                continue;
            }
            const FString ArgName = (*ArgIter)->GetAuthoredName();
            FString &ArgDesc = Def.ArgDescriptions.FindOrAdd(ArgName);
            if (ArgDesc.IsEmpty())
            {
                // fallback: use UPROPERTY ToolTip meta as arg description
                ArgDesc = (*ArgIter)->GetMetaData(TEXT("ToolTip"));
            }
        }

        Tools.Add(Def);
    }
}

void ULLMToolRegistryAsset::PreviewToolDefinitions()
{
    ToolDefinitionPreviews.Empty(Tools.Num());

    if (!ExecutorClass.Get())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Cannot preview tool definitions - executor class not set"));
        return;
    }

    for (const FLLMToolDef &Def : Tools)
    {
        FString SchemaStr = LLMToolOps::GenerateToolSchema(Def, ExecutorClass.Get());
        if (SchemaStr.IsEmpty())
        {
            UE_LOG(LogLLMPipelines, Error,
                   TEXT("Tool def preview for tool `%s` - definition generation failed, skipping"), *Def.FunctionName);
            continue;
        }

        TSharedPtr<FJsonObject> JsonObject;
        TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(SchemaStr);
        if (!FJsonSerializer::Deserialize(Reader, JsonObject) || !JsonObject.IsValid())
        {
            UE_LOG(LogLLMPipelines, Error,
                   TEXT("Tool def preview for tool `%s` - invalid definition generated, skipping"), *Def.FunctionName);
            continue;
        }

        FString PrettyJson;
        TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&PrettyJson, 2);
        if (!FJsonSerializer::Serialize(JsonObject.ToSharedRef(), Writer))
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Tool def preview for tool `%s` - invalid preview generated, skipping"),
                   *Def.FunctionName);
            continue;
        }

        ToolDefinitionPreviews.Add(PrettyJson);
    }
}

#endif // WITH_EDITOR
