// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "Framework/LLMToolOps.h"
#include "Framework/FrameworkUtils.h"
#include "JsonObjectConverter.h"
#include "JsonObjectWrapper.h"
#include "LLMPipelinesModule.h"
#include "UObject/TextProperty.h"

using namespace LLMPipelinesUE;

namespace
{

static FString GetJsonTypeForPrimitiveProperty(FProperty *Property)
{
    if (Property->IsA<FIntProperty>() || Property->IsA<FInt64Property>() || Property->IsA<FByteProperty>())
    {
        return TEXT("integer");
    }
    if (Property->IsA<FFloatProperty>() || Property->IsA<FDoubleProperty>())
    {
        return TEXT("number");
    }
    if (Property->IsA<FBoolProperty>())
    {
        return TEXT("boolean");
    }
    if (Property->IsA<FStrProperty>() || Property->IsA<FNameProperty>() || Property->IsA<FTextProperty>())
    {
        return TEXT("string");
    }
    return FString();
}

static TSharedPtr<FJsonObject> PropertyToSchema(FProperty *Property, const FString &Description = FString());

static TSharedPtr<FJsonObject> StructToSchema(UStruct *Struct)
{
    TSharedPtr<FJsonObject> Schema = MakeShared<FJsonObject>();
    Schema->SetStringField(TEXT("type"), TEXT("object"));
    Schema->SetBoolField(TEXT("additionalProperties"), false);

    TSharedPtr<FJsonObject> Properties = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Required;
    for (TFieldIterator<FProperty> It(Struct); It; ++It)
    {
        FProperty *Prop = *It;
        const FString PropName = Prop->GetAuthoredName();
        Properties->SetObjectField(PropName, PropertyToSchema(Prop));
        Required.Add(MakeShared<FJsonValueString>(PropName));
    }

    Schema->SetObjectField(TEXT("properties"), Properties);
    if (Required.Num() > 0)
    {
        Schema->SetArrayField(TEXT("required"), Required);
    }

    return Schema;
}

static TSharedPtr<FJsonObject> PropertyToSchema(FProperty *Property, const FString &Description)
{
    TSharedPtr<FJsonObject> Schema = MakeShared<FJsonObject>();
    if (!Description.IsEmpty())
    {
        Schema->SetStringField(TEXT("description"), Description);
    }

    if (FStructProperty *StructProp = CastField<FStructProperty>(Property))
    {
        Schema->Values.Append(StructToSchema(StructProp->Struct)->Values);
        return Schema;
    }

    if (FArrayProperty *ArrayProp = CastField<FArrayProperty>(Property))
    {
        Schema->SetStringField(TEXT("type"), TEXT("array"));
        Schema->SetObjectField(TEXT("items"), PropertyToSchema(ArrayProp->Inner));
        return Schema;
    }

    {
        UEnum *Enum = nullptr;
        if (FEnumProperty *EnumProp = CastField<FEnumProperty>(Property))
        {
            Enum = EnumProp->GetEnum();
        }
        else if (FByteProperty *ByteProp = CastField<FByteProperty>(Property))
        {
            Enum = ByteProp->Enum;
        }

        if (Enum)
        {
            TArray<TSharedPtr<FJsonValue>> EnumValues;
            // NumEnums() includes UE's implicit _MAX sentinel; subtract 1 to exclude it from the JSON schema enum
            // values.
            for (int32 i = 0; i < Enum->NumEnums() - 1; ++i)
                EnumValues.Add(MakeShared<FJsonValueString>(Enum->GetAuthoredNameStringByIndex(i)));
            Schema->SetStringField(TEXT("type"), TEXT("string"));
            Schema->SetArrayField(TEXT("enum"), EnumValues);
            return Schema;
        }
    }

    Schema->SetStringField(TEXT("type"), GetJsonTypeForPrimitiveProperty(Property));
    return Schema;
}

} // namespace

namespace LLMToolOps
{

bool IsOutputParameter(const FProperty *Param)
{
    if (Param->HasAnyPropertyFlags(CPF_ReturnParm))
    {
        return true;
    }
    if (Param->HasAnyPropertyFlags(CPF_OutParm))
    {
        return !Param->HasAnyPropertyFlags(CPF_ConstParm);
    }
    return false;
}

bool IsInputParameter(const FProperty *Param)
{
    return Param->HasAnyPropertyFlags(CPF_Parm) && !IsOutputParameter(Param);
}

UFunction *ValidateToolFunction(UClass *Class, const FString &FunctionName, FString *OutError)
{
    UFunction *Func = Class->FindFunctionByName(FName(*FunctionName));
    if (!Func)
    {
        if (OutError)
        {
            *OutError = FString::Printf(TEXT("Function '%s' not found in class '%s'"), *FunctionName,
                                        *Class->GetAuthoredName());
        }
        return nullptr;
    }

    FProperty *OutputParam = nullptr;
    TArray<FString> OutputParamNames;
    for (TFieldIterator<FProperty> It(Func); It; ++It)
    {
        if (IsOutputParameter(*It))
        {
            OutputParamNames.Add((*It)->GetAuthoredName());
            if (!OutputParam)
            {
                OutputParam = *It;
            }
        }
    }

    if (OutputParamNames.Num() > 1)
    {
        if (OutError)
        {
            *OutError = FString::Printf(TEXT("Function '%s' has multiple outputs (%s); at most one allowed"),
                                        *FunctionName, *FString::Join(OutputParamNames, TEXT(",")));
        }
        return nullptr;
    }

    if (OutputParam && !CastField<FStrProperty>(OutputParam))
    {
        if (OutError)
        {
            *OutError = FString::Printf(TEXT("Function '%s' output is not FString type"), *FunctionName);
        }
        return nullptr;
    }

    return Func;
}

FString GenerateToolSchema(const FLLMToolDef &Def, UClass *Class)
{
    UFunction *Func = Class->FindFunctionByName(FName(*Def.FunctionName));
    if (!Func)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("GenerateToolSchema: function '%s' not found on '%s'"), *Def.FunctionName,
               *Class->GetAuthoredName());
        return FString();
    }

    TSharedPtr<FJsonObject> Schema = MakeShared<FJsonObject>();
    Schema->SetStringField(TEXT("type"), TEXT("object"));
    Schema->SetStringField(TEXT("title"), Func->GetAuthoredName());
    Schema->SetStringField(TEXT("description"), Def.Description);
    Schema->SetBoolField(TEXT("additionalProperties"), false);

    TSharedPtr<FJsonObject> Properties = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> Required;
    for (TFieldIterator<FProperty> It(Func); It; ++It)
    {
        if (!IsInputParameter(*It))
        {
            continue;
        }
        const FString ParamName = (*It)->GetAuthoredName();
        const FString *DescPtr = Def.ArgDescriptions.Find(ParamName);
        Properties->SetObjectField(ParamName, PropertyToSchema(*It, DescPtr ? *DescPtr : FString()));
        Required.Add(MakeShared<FJsonValueString>(ParamName));
    }

    Schema->SetObjectField(TEXT("properties"), Properties);
    if (Required.Num() > 0)
    {
        Schema->SetArrayField(TEXT("required"), Required);
    }

    FString Result;
    FJsonObjectWrapper Wrapper;
    Wrapper.JsonObject = Schema;
    if (!Wrapper.JsonObjectToString(Result))
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("GenerateToolSchema: serialization failed for '%s'"), *Def.FunctionName);
        return FString();
    }

    return Result;
}

bool DispatchToolCall(const FLLMToolDef &Def, TWeakObjectPtr<UObject> Executor, TSharedPtr<FJsonObject> Args,
                      TOptional<FString> &OutResponse)
{
    OutResponse = NullOpt;

    if (!Executor.IsValid() || !Args.IsValid())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("DispatchToolCall: invalid executor or args for '%s'"), *Def.FunctionName);
        return false;
    }

    UFunction *Func = Executor->GetClass()->FindFunctionByName(FName(*Def.FunctionName));
    if (!Func)
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("DispatchToolCall: function '%s' not found on '%s'"), *Def.FunctionName,
               *Executor->GetClass()->GetAuthoredName());
        return false;
    }

    TArray<FProperty *> InputParams;
    FStrProperty *ResponseParam = nullptr;
    TArray<FProperty *> AllParams; // for convenience w.r.t init/destroy values
    for (TFieldIterator<FProperty> It(Func); It; ++It)
    {
        if (IsInputParameter(*It))
        {
            InputParams.Add(*It);
            AllParams.Add(*It);
        }
        else if (IsOutputParameter(*It))
        {
            ResponseParam = CastField<FStrProperty>(*It);
            AllParams.Add(*It);
        }
    }

    // validating missing/unexpected args
    {
        TArray<FString> MissingArgs;
        TArray<FString> UnexpectedArgs;
        for (auto *Param : InputParams)
        {
            TSharedPtr<FJsonValue> ArgValue = Args->TryGetField(Param->GetAuthoredName());
            if (!ArgValue.IsValid())
            {
                MissingArgs.Add(Param->GetAuthoredName());
                continue;
            }
        }
        for (auto &Pair : Args->Values)
        {
            if (!InputParams.ContainsByPredicate([&](FProperty *P) { return P->GetAuthoredName() == Pair.Key; }))
            {
                UnexpectedArgs.Add(Pair.Key);
            }
        }
        if (!MissingArgs.IsEmpty())
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Tool call '%s' missing args: %s"), *Def.FunctionName,
                   *FString::Join(MissingArgs, TEXT(",")));
            return false;
        }
        if (!UnexpectedArgs.IsEmpty())
        {
            UE_LOG(LogLLMPipelines, Error, TEXT("Tool call '%s' unexpected args: %s"), *Def.FunctionName,
                   *FString::Join(UnexpectedArgs, TEXT(",")));
            return false;
        }
    }

    // 128-byte inline allocation covers small parameter lists without a heap alloc; TArray spills to heap if
    // Func->ParmsSize exceeds it.
    TArray<uint8, TInlineAllocator<128>> ParamBuffer;
    ParamBuffer.SetNum(Func->ParmsSize);
    for (auto *Param : AllParams)
    {
        Param->InitializeValue_InContainer(ParamBuffer.GetData());
    }

    TArray<FString> ConversionFailures;
    for (auto *InputParam : InputParams)
    {
        auto JsonValue = Args->TryGetField(InputParam->GetAuthoredName());
        void *ValuePtr = InputParam->ContainerPtrToValuePtr<void>(ParamBuffer.GetData());

        FText FailReason;
        if (!FJsonObjectConverter::JsonValueToUProperty(JsonValue, InputParam, ValuePtr, 0, 0, false, &FailReason))
        {
            ConversionFailures.Add(
                FString::Printf(TEXT("%s (%s)"), *InputParam->GetAuthoredName(), *FailReason.ToString()));
        }
    }
    if (!ConversionFailures.IsEmpty())
    {
        UE_LOG(LogLLMPipelines, Error, TEXT("Tool call '%s' conversion failures: %s"), *Def.FunctionName,
               *FString::Join(ConversionFailures, TEXT(",")));
        for (auto *Param : AllParams)
        {
            Param->DestroyValue_InContainer(ParamBuffer.GetData());
        }
        return false;
    }

    if (!ResponseParam)
    {
        OnGameThread([Func, Executor, AllParams = MoveTemp(AllParams), ParamBuffer = MoveTemp(ParamBuffer)]() mutable {
            if (!Executor.IsValid())
            {
                UE_LOG(LogLLMPipelines, Error, TEXT("DispatchToolCall: invalid executor during execution for '%s'"),
                       *Func->GetAuthoredName());
                return;
            }
            Executor->ProcessEvent(Func, ParamBuffer.GetData());
            for (auto *Param : AllParams)
            {
                Param->DestroyValue_InContainer(ParamBuffer.GetData());
            }
        });
    }
    else
    {
        TPromise<FString> Promise;
        TFuture<FString> Future = Promise.GetFuture();

        OnGameThread([Func, Executor, ResponseParam, AllParams = MoveTemp(AllParams), Promise = MoveTemp(Promise),
                      ParamBuffer = MoveTemp(ParamBuffer)]() mutable {
            if (!Executor.IsValid())
            {
                UE_LOG(LogLLMPipelines, Error, TEXT("DispatchToolCall: invalid executor during execution for '%s'"),
                       *Func->GetAuthoredName());
                return;
            }

            Executor->ProcessEvent(Func, ParamBuffer.GetData());

            void *ValuePtr = ResponseParam->ContainerPtrToValuePtr<void>(ParamBuffer.GetData());
            FString Result = ResponseParam->GetPropertyValue(ValuePtr);

            for (auto *Param : AllParams)
            {
                Param->DestroyValue_InContainer(ParamBuffer.GetData());
            }

            Promise.SetValue(MoveTemp(Result));
        });

        OutResponse = Future.Consume(); // Blocks this background thread until the game thread finishes executing the
                                        // tool function and sets the promise.
    }

    return true;
}

} // namespace LLMToolOps
