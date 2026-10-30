// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpLLMContext.h"
#include "HttpLLMProviderConstants.h"
#include "HttpLLMProviderModule.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Policies/CondensedJsonPrintPolicy.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

using namespace LLMPipelinesNative;

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

bool FHttpLLMContext::Init(const std::map<std::string, std::string> &configurations)
{
    auto Get = [&](const char *Key, const std::string &Default = "") -> std::string {
        auto It = configurations.find(Key);
        return (It != configurations.end() && !It->second.empty()) ? It->second : Default;
    };

    ApiBase = Get(HttpLLMProviderConstants::kApiBase);
    ApiKey = Get(HttpLLMProviderConstants::kApiKey);
    ModelName = Get(HttpLLMProviderConstants::kModel);
    MaxTokens = FCString::Atoi(UTF8_TO_TCHAR(
        Get(HttpLLMProviderConstants::kMaxTokens, std::to_string(HttpLLMProviderConstants::kDefaultMaxTokens))
            .c_str()));
    Temperature = FCString::Atof(UTF8_TO_TCHAR(
        Get(HttpLLMProviderConstants::kTemperature, std::to_string(HttpLLMProviderConstants::kDefaultTemperature))
            .c_str()));
    TimeoutSeconds = FCString::Atoi(UTF8_TO_TCHAR(
        Get(HttpLLMProviderConstants::kTimeoutSeconds, std::to_string(HttpLLMProviderConstants::kDefaultTimeoutSeconds))
            .c_str()));

    std::string StreamVal = Get(HttpLLMProviderConstants::kStreaming, "true");
    bStreaming = (StreamVal == "true" || StreamVal == "1");

    if (ApiBase.empty() || ModelName.empty())
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("Context Init: api_base and model are required"));
        return false;
    }

    UE_LOG(LogHttpLLMProvider, Log, TEXT("Context Init: %hs → %hs (stream=%s)"), ApiBase.c_str(), ModelName.c_str(),
           bStreaming ? TEXT("true") : TEXT("false"));
    return true;
}

void FHttpLLMContext::Destroy()
{
    bAbortRequested = true;
}

FHttpLLMContext::~FHttpLLMContext()
{
    Destroy();
}

void FHttpLLMContext::Reset()
{
}

void FHttpLLMContext::Abort()
{
    bAbortRequested = true;
}

bool FHttpLLMContext::Prefill(const std::vector<FMessage> &)
{
    return true;
}

bool FHttpLLMContext::Save(const std::string &)
{
    UE_LOG(LogHttpLLMProvider, Warning, TEXT("Save: not supported for HTTP provider"));
    return false;
}

bool FHttpLLMContext::Load(const std::string &)
{
    UE_LOG(LogHttpLLMProvider, Warning, TEXT("Load: not supported for HTTP provider"));
    return false;
}

// ---------------------------------------------------------------------------
// Query — blocking, called from background thread
// ---------------------------------------------------------------------------

bool FHttpLLMContext::Query(const std::vector<FMessage> &Messages, const TokenCallbackFunctionType &OnTokensFn)
{
    bAbortRequested = false;
    bFirstToken = true;
    bInToolCalls = false;
    PendingToolCalls.clear();
    {
        FScopeLock Lock(&BufferLock);
        RawBuffer.clear();
        ParsedOffset = 0;
    }

    bool bHasTools = false;
    for (const FMessage &Msg : Messages)
    {
        if (Msg.Role == FMessage::ERole::ToolDefinition)
        {
            bHasTools = true;
            break;
        }
    }
    const bool bStreamThisRequest = bStreaming && !bHasTools;

    const FString Url = FString::Printf(TEXT("%s/chat/completions"), UTF8_TO_TCHAR(ApiBase.c_str()));

    UE_LOG(LogHttpLLMProvider, Log, TEXT("Query: Url[%s], %d messages, hasTools=%s, streaming=%s"), *Url,
           static_cast<int>(Messages.size()), bHasTools ? TEXT("true") : TEXT("false"),
           bStreamThisRequest ? TEXT("true") : TEXT("false"));

    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetURL(Url);
    HttpRequest->SetVerb(TEXT("POST"));
    HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
    if (!ApiKey.empty())
    {
        HttpRequest->SetHeader(TEXT("Authorization"),
                               FString::Printf(TEXT("Bearer %s"), UTF8_TO_TCHAR(ApiKey.c_str())));
    }
    HttpRequest->SetTimeout(static_cast<float>(TimeoutSeconds));
    HttpRequest->SetContentAsString(BuildRequestBody(Messages, bStreamThisRequest));

    FEvent *DoneEvent = FPlatformProcess::GetSynchEventFromPool();
    bool bHttpSuccess = false;
    int32 HttpResponseCode = 0;
    FString ErrorBody;

    HttpRequest->OnRequestProgress64().BindLambda([this](FHttpRequestPtr Req, uint64, uint64) {
        if (!Req->GetResponse().IsValid())
            return;
        const FString Content = Req->GetResponse()->GetContentAsString();
        FScopeLock Lock(&BufferLock);
        RawBuffer = TCHAR_TO_UTF8(*Content);
    });

    HttpRequest->OnProcessRequestComplete().BindLambda([&](FHttpRequestPtr, FHttpResponsePtr Response, bool bSuccess) {
        bHttpSuccess = bSuccess && Response.IsValid();
        if (Response.IsValid())
        {
            HttpResponseCode = Response->GetResponseCode();
            if (!EHttpResponseCodes::IsOk(HttpResponseCode))
            {
                ErrorBody = Response->GetContentAsString();
            }
            FScopeLock Lock(&BufferLock);
            RawBuffer = TCHAR_TO_UTF8(*Response->GetContentAsString());
        }
        DoneEvent->Trigger();
    });

    HttpRequest->ProcessRequest();

    while (!DoneEvent->Wait(10))
    {
        if (bAbortRequested)
        {
            // The completion delegate captures stack locals by reference and fires
            // even on cancellation (possibly from another thread). Wait for it to
            // run before this frame is torn down and the event returned to the pool.
            HttpRequest->CancelRequest();
            DoneEvent->Wait();
            OnTokensFn(ESentenceCode::SENTENCECODE_ABORT, "");
            FPlatformProcess::ReturnSynchEventToPool(DoneEvent);
            return false;
        }

        if (bStreamThisRequest)
        {
            ProcessPendingSSE(OnTokensFn);
        }
    }

    FPlatformProcess::ReturnSynchEventToPool(DoneEvent);

    if (!bHttpSuccess || !EHttpResponseCodes::IsOk(HttpResponseCode))
    {
        UE_LOG(LogHttpLLMProvider, Error, TEXT("Query failed: HTTP %d — %s"), HttpResponseCode, *ErrorBody);
        OnTokensFn(ESentenceCode::SENTENCECODE_ABORT, "");
        return false;
    }

    if (bStreamThisRequest)
    {
        ProcessPendingSSE(OnTokensFn);

        if (!PendingToolCalls.empty())
        {
            FlushToolCalls(OnTokensFn);
        }

        if (!bFirstToken)
        {
            OnTokensFn(ESentenceCode::SENTENCECODE_END, "");
        }
    }
    else
    {
        std::string Snapshot;
        {
            FScopeLock Lock(&BufferLock);
            Snapshot = RawBuffer;
        }

        UE_LOG(LogHttpLLMProvider, Verbose, TEXT("Response body: %hs"), Snapshot.c_str());

        TSharedPtr<FJsonObject> Root;
        TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Snapshot.c_str()));
        if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
        {
            UE_LOG(LogHttpLLMProvider, Error, TEXT("Failed to parse response JSON"));
            OnTokensFn(ESentenceCode::SENTENCECODE_ABORT, "");
            return false;
        }

        const TArray<TSharedPtr<FJsonValue>> *Choices;
        if (!Root->TryGetArrayField(TEXT("choices"), Choices) || Choices->Num() == 0)
        {
            UE_LOG(LogHttpLLMProvider, Error, TEXT("No choices in response"));
            OnTokensFn(ESentenceCode::SENTENCECODE_ABORT, "");
            return false;
        }

        const TSharedPtr<FJsonObject> Choice = (*Choices)[0]->AsObject();
        const TSharedPtr<FJsonObject> *MsgPtr;
        if (!Choice.IsValid() || !Choice->TryGetObjectField(TEXT("message"), MsgPtr))
        {
            UE_LOG(LogHttpLLMProvider, Error, TEXT("No message in response"));
            OnTokensFn(ESentenceCode::SENTENCECODE_ABORT, "");
            return false;
        }
        const TSharedPtr<FJsonObject> &Msg = *MsgPtr;

        const TArray<TSharedPtr<FJsonValue>> *ToolCallsArr;
        if (Msg->TryGetArrayField(TEXT("tool_calls"), ToolCallsArr) && ToolCallsArr->Num() > 0)
        {
            for (const TSharedPtr<FJsonValue> &TcVal : *ToolCallsArr)
            {
                const TSharedPtr<FJsonObject> TcObj = TcVal->AsObject();
                if (!TcObj.IsValid())
                    continue;

                const TSharedPtr<FJsonObject> *FuncPtr;
                if (!TcObj->TryGetObjectField(TEXT("function"), FuncPtr))
                    continue;

                FString Name;
                (*FuncPtr)->TryGetStringField(TEXT("name"), Name);

                FString ArgsStr;
                if (!(*FuncPtr)->TryGetStringField(TEXT("arguments"), ArgsStr))
                {
                    const TSharedPtr<FJsonObject> *ArgsObjPtr;
                    if ((*FuncPtr)->TryGetObjectField(TEXT("arguments"), ArgsObjPtr))
                    {
                        TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> ArgsWriter =
                            TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&ArgsStr);
                        FJsonSerializer::Serialize(ArgsObjPtr->ToSharedRef(), ArgsWriter);
                    }
                }

                FPendingToolCall Tc;
                Tc.Name = TCHAR_TO_UTF8(*Name);
                Tc.ArgumentsJson = TCHAR_TO_UTF8(*ArgsStr);
                PendingToolCalls.push_back(Tc);
            }

            FlushToolCalls(OnTokensFn);
        }
        else
        {
            FString Content;
            if (Msg->TryGetStringField(TEXT("content"), Content) && !Content.IsEmpty())
            {
                OnTokensFn(ESentenceCode::SENTENCECODE_BEGIN, TCHAR_TO_UTF8(*Content));
                OnTokensFn(ESentenceCode::SENTENCECODE_END, "");
            }
        }
    }

    return true;
}

// ---------------------------------------------------------------------------
// Request body builder
// ---------------------------------------------------------------------------

FString FHttpLLMContext::BuildRequestBody(const std::vector<FMessage> &Messages, bool bStreamThisRequest) const
{
    TSharedPtr<FJsonObject> Root = MakeShareable(new FJsonObject());
    Root->SetStringField(TEXT("model"), UTF8_TO_TCHAR(ModelName.c_str()));
    Root->SetNumberField(TEXT("max_tokens"), MaxTokens);
    Root->SetNumberField(TEXT("temperature"), Temperature);
    Root->SetBoolField(TEXT("stream"), bStreamThisRequest);

    TArray<TSharedPtr<FJsonValue>> JsonMessages;
    TArray<TSharedPtr<FJsonValue>> JsonTools;

    // Track tool_call_ids so tool response messages can reference them.
    // LLMPipelines stores tool call assistant messages as plain text containing the
    // tool_calls JSON blob. We detect these and reconstruct them as proper OpenAI
    // assistant messages with structured tool_calls + generated IDs.
    int32 ToolCallIdCounter = 0;
    TArray<FString> PendingToolCallIds; // IDs from the most recent assistant tool_calls message

    for (size_t i = 0; i < Messages.size(); ++i)
    {
        const FMessage &Msg = Messages[i];

        // --- Tool definitions → top-level "tools" array ---
        if (Msg.Role == FMessage::ERole::ToolDefinition)
        {
            TSharedPtr<FJsonObject> SchemaObj;
            TSharedRef<TJsonReader<>> ToolReader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Msg.Content.c_str()));
            if (!FJsonSerializer::Deserialize(ToolReader, SchemaObj) || !SchemaObj.IsValid())
                continue;

            FString TypeStr;
            SchemaObj->TryGetStringField(TEXT("type"), TypeStr);
            if (TypeStr == TEXT("function") && SchemaObj->HasField(TEXT("function")))
            {
                JsonTools.Add(MakeShareable(new FJsonValueObject(SchemaObj)));
                continue;
            }

            // Transform raw JSON schema → OpenAI function format
            FString FuncName;
            SchemaObj->TryGetStringField(TEXT("title"), FuncName);

            FString FuncDesc;
            SchemaObj->TryGetStringField(TEXT("description"), FuncDesc);

            TSharedPtr<FJsonObject> ParamsObj = MakeShareable(new FJsonObject());
            ParamsObj->SetStringField(TEXT("type"), TEXT("object"));

            const TSharedPtr<FJsonObject> *PropsPtr;
            if (SchemaObj->TryGetObjectField(TEXT("properties"), PropsPtr))
            {
                ParamsObj->SetObjectField(TEXT("properties"), PropsPtr->ToSharedRef());
            }

            const TArray<TSharedPtr<FJsonValue>> *ReqArr;
            if (SchemaObj->TryGetArrayField(TEXT("required"), ReqArr))
            {
                ParamsObj->SetArrayField(TEXT("required"), *ReqArr);
            }

            bool bAdditionalProps;
            if (SchemaObj->TryGetBoolField(TEXT("additionalProperties"), bAdditionalProps))
            {
                ParamsObj->SetBoolField(TEXT("additionalProperties"), bAdditionalProps);
            }

            TSharedPtr<FJsonObject> FuncObj = MakeShareable(new FJsonObject());
            FuncObj->SetStringField(TEXT("name"), FuncName);
            FuncObj->SetStringField(TEXT("description"), FuncDesc);
            FuncObj->SetObjectField(TEXT("parameters"), ParamsObj);

            TSharedPtr<FJsonObject> ToolWrapper = MakeShareable(new FJsonObject());
            ToolWrapper->SetStringField(TEXT("type"), TEXT("function"));
            ToolWrapper->SetObjectField(TEXT("function"), FuncObj);

            JsonTools.Add(MakeShareable(new FJsonValueObject(ToolWrapper)));
            continue;
        }

        // --- Assistant message: check if it's a tool_calls blob from history ---
        if (Msg.Role == FMessage::ERole::Assistant)
        {
            FString ContentStr = UTF8_TO_TCHAR(Msg.Content.c_str());

            // Detect if this assistant message contains a tool_calls JSON blob
            // (the framework stores tool call results as the raw JSON in content)
            TSharedPtr<FJsonObject> ContentObj;
            TSharedRef<TJsonReader<>> ContentReader = TJsonReaderFactory<>::Create(ContentStr);
            if (FJsonSerializer::Deserialize(ContentReader, ContentObj) && ContentObj.IsValid() &&
                ContentObj->HasField(TEXT("tool_calls")))
            {
                // Reconstruct as a proper OpenAI assistant message with structured tool_calls
                TSharedPtr<FJsonObject> MsgObj = MakeShareable(new FJsonObject());
                MsgObj->SetStringField(TEXT("role"), TEXT("assistant"));

                const TArray<TSharedPtr<FJsonValue>> *HistToolCalls;
                if (ContentObj->TryGetArrayField(TEXT("tool_calls"), HistToolCalls))
                {
                    TArray<TSharedPtr<FJsonValue>> StructuredToolCalls;
                    PendingToolCallIds.Empty();

                    for (const TSharedPtr<FJsonValue> &TcVal : *HistToolCalls)
                    {
                        const TSharedPtr<FJsonObject> TcObj = TcVal->AsObject();
                        if (!TcObj.IsValid())
                            continue;

                        FString TcName;
                        TcObj->TryGetStringField(TEXT("name"), TcName);

                        // Generate a synthetic tool_call_id
                        FString ToolCallId = FString::Printf(TEXT("call_%d"), ToolCallIdCounter++);
                        PendingToolCallIds.Add(ToolCallId);

                        // Serialize arguments back to string
                        FString ArgsString;
                        const TSharedPtr<FJsonObject> *ArgsObjPtr;
                        if (TcObj->TryGetObjectField(TEXT("arguments"), ArgsObjPtr))
                        {
                            TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> ArgsWriter =
                                TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&ArgsString);
                            FJsonSerializer::Serialize(ArgsObjPtr->ToSharedRef(), ArgsWriter);
                        }
                        else
                        {
                            TcObj->TryGetStringField(TEXT("arguments"), ArgsString);
                        }

                        // Build structured tool_call entry
                        TSharedPtr<FJsonObject> FuncObj = MakeShareable(new FJsonObject());
                        FuncObj->SetStringField(TEXT("name"), TcName);
                        FuncObj->SetStringField(TEXT("arguments"), ArgsString);

                        TSharedPtr<FJsonObject> StructuredTc = MakeShareable(new FJsonObject());
                        StructuredTc->SetStringField(TEXT("id"), ToolCallId);
                        StructuredTc->SetStringField(TEXT("type"), TEXT("function"));
                        StructuredTc->SetObjectField(TEXT("function"), FuncObj);

                        StructuredToolCalls.Add(MakeShareable(new FJsonValueObject(StructuredTc)));
                    }

                    MsgObj->SetArrayField(TEXT("tool_calls"), StructuredToolCalls);
                }

                JsonMessages.Add(MakeShareable(new FJsonValueObject(MsgObj)));
                continue;
            }

            // Regular assistant message (not a tool_calls blob)
            TSharedPtr<FJsonObject> MsgObj = MakeShareable(new FJsonObject());
            MsgObj->SetStringField(TEXT("role"), TEXT("assistant"));
            MsgObj->SetStringField(TEXT("content"), ContentStr);
            JsonMessages.Add(MakeShareable(new FJsonValueObject(MsgObj)));
            continue;
        }

        // --- Tool response message: add tool_call_id ---
        if (Msg.Role == FMessage::ERole::Tool)
        {
            TSharedPtr<FJsonObject> MsgObj = MakeShareable(new FJsonObject());
            MsgObj->SetStringField(TEXT("role"), TEXT("tool"));
            MsgObj->SetStringField(TEXT("content"), UTF8_TO_TCHAR(Msg.Content.c_str()));

            // Match with the corresponding tool_call_id from the preceding assistant message
            if (PendingToolCallIds.Num() > 0)
            {
                MsgObj->SetStringField(TEXT("tool_call_id"), PendingToolCallIds[0]);
                PendingToolCallIds.RemoveAt(0);
            }
            else
            {
                // Fallback: generate an ID anyway to avoid API errors
                MsgObj->SetStringField(TEXT("tool_call_id"), FString::Printf(TEXT("call_%d"), ToolCallIdCounter++));
            }

            JsonMessages.Add(MakeShareable(new FJsonValueObject(MsgObj)));
            continue;
        }

        // --- System / User messages ---
        TSharedPtr<FJsonObject> MsgObj = MakeShareable(new FJsonObject());

        switch (Msg.Role)
        {
        case FMessage::ERole::System:
            MsgObj->SetStringField(TEXT("role"), TEXT("system"));
            break;
        case FMessage::ERole::User:
            MsgObj->SetStringField(TEXT("role"), TEXT("user"));
            break;
        default:
            MsgObj->SetStringField(TEXT("role"), TEXT("user"));
            break;
        }

        MsgObj->SetStringField(TEXT("content"), UTF8_TO_TCHAR(Msg.Content.c_str()));
        JsonMessages.Add(MakeShareable(new FJsonValueObject(MsgObj)));
    }

    Root->SetArrayField(TEXT("messages"), JsonMessages);

    if (JsonTools.Num() > 0)
    {
        Root->SetArrayField(TEXT("tools"), JsonTools);
    }

    FString Body;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);

    UE_LOG(LogHttpLLMProvider, Verbose, TEXT("Request body: %s"), *Body);
    return Body;
}

// ---------------------------------------------------------------------------
// SSE parsing
// ---------------------------------------------------------------------------

void FHttpLLMContext::ProcessPendingSSE(const TokenCallbackFunctionType &OnTokensFn)
{
    std::string Snapshot;
    {
        FScopeLock Lock(&BufferLock);
        if (RawBuffer.size() <= ParsedOffset)
            return;
        Snapshot = RawBuffer;
    }

    size_t Pos = ParsedOffset;
    while (Pos < Snapshot.size())
    {
        size_t LineEnd = Snapshot.find('\n', Pos);
        if (LineEnd == std::string::npos)
            break;

        std::string Line = Snapshot.substr(Pos, LineEnd - Pos);
        Pos = LineEnd + 1;

        if (!Line.empty() && Line.back() == '\r')
            Line.pop_back();

        if (Line.rfind("data: ", 0) == 0)
        {
            std::string Payload = Line.substr(6);

            if (Payload == "[DONE]")
            {
                break;
            }

            HandleSSEPayload(Payload, OnTokensFn);
        }
    }

    ParsedOffset = Pos;
}

void FHttpLLMContext::HandleSSEPayload(const std::string &JsonStr, const TokenCallbackFunctionType &OnTokensFn)
{
    TSharedPtr<FJsonObject> Root;
    TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(JsonStr.c_str()));
    if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
        return;

    const TArray<TSharedPtr<FJsonValue>> *Choices;
    if (!Root->TryGetArrayField(TEXT("choices"), Choices) || Choices->Num() == 0)
        return;

    const TSharedPtr<FJsonObject> Choice = (*Choices)[0]->AsObject();
    if (!Choice.IsValid())
        return;

    const TSharedPtr<FJsonObject> *DeltaPtr;
    if (!Choice->TryGetObjectField(TEXT("delta"), DeltaPtr))
    {
        if (!Choice->TryGetObjectField(TEXT("message"), DeltaPtr))
            return;
    }
    const TSharedPtr<FJsonObject> &Delta = *DeltaPtr;

    FString ContentStr;
    if (Delta->TryGetStringField(TEXT("content"), ContentStr) && !ContentStr.IsEmpty())
    {
        EmitTextToken(TCHAR_TO_UTF8(*ContentStr), OnTokensFn);
    }

    const TArray<TSharedPtr<FJsonValue>> *ToolCallsArr;
    if (Delta->TryGetArrayField(TEXT("tool_calls"), ToolCallsArr))
    {
        bInToolCalls = true;

        for (const TSharedPtr<FJsonValue> &TcVal : *ToolCallsArr)
        {
            const TSharedPtr<FJsonObject> TcObj = TcVal->AsObject();
            if (!TcObj.IsValid())
                continue;

            int32 Index = 0;
            TcObj->TryGetNumberField(TEXT("index"), Index);

            while (static_cast<int32>(PendingToolCalls.size()) <= Index)
            {
                PendingToolCalls.push_back({});
            }

            const TSharedPtr<FJsonObject> *FuncPtr;
            if (TcObj->TryGetObjectField(TEXT("function"), FuncPtr))
            {
                FString Name;
                if ((*FuncPtr)->TryGetStringField(TEXT("name"), Name) && !Name.IsEmpty())
                {
                    PendingToolCalls[Index].Name = TCHAR_TO_UTF8(*Name);
                }

                FString Args;
                if ((*FuncPtr)->TryGetStringField(TEXT("arguments"), Args))
                {
                    PendingToolCalls[Index].ArgumentsJson += TCHAR_TO_UTF8(*Args);
                }
                else
                {
                    const TSharedPtr<FJsonObject> *ArgsObjPtr;
                    if ((*FuncPtr)->TryGetObjectField(TEXT("arguments"), ArgsObjPtr))
                    {
                        FString ArgsStr;
                        TSharedRef<TJsonWriter<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>> ArgsWriter =
                            TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&ArgsStr);
                        FJsonSerializer::Serialize(ArgsObjPtr->ToSharedRef(), ArgsWriter);
                        PendingToolCalls[Index].ArgumentsJson = TCHAR_TO_UTF8(*ArgsStr);
                    }
                }
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Token emission helpers
// ---------------------------------------------------------------------------

void FHttpLLMContext::EmitTextToken(const std::string &Text, const TokenCallbackFunctionType &OnTokensFn)
{
    if (bFirstToken)
    {
        OnTokensFn(ESentenceCode::SENTENCECODE_BEGIN, Text);
        bFirstToken = false;
    }
    else
    {
        OnTokensFn(ESentenceCode::SENTENCECODE_CONTINUE, Text);
    }
}

void FHttpLLMContext::FlushToolCalls(const TokenCallbackFunctionType &OnTokensFn)
{
    if (PendingToolCalls.empty())
        return;

    if (!bFirstToken)
    {
        OnTokensFn(ESentenceCode::SENTENCECODE_END, "");
        bFirstToken = true;
    }

    TSharedPtr<FJsonObject> Root = MakeShareable(new FJsonObject());
    TArray<TSharedPtr<FJsonValue>> ToolCallsArr;

    for (const FPendingToolCall &Tc : PendingToolCalls)
    {
        TSharedPtr<FJsonObject> TcObj = MakeShareable(new FJsonObject());
        TcObj->SetStringField(TEXT("name"), UTF8_TO_TCHAR(Tc.Name.c_str()));

        TSharedPtr<FJsonObject> ArgsObj;
        TSharedRef<TJsonReader<>> ArgsReader = TJsonReaderFactory<>::Create(UTF8_TO_TCHAR(Tc.ArgumentsJson.c_str()));
        if (FJsonSerializer::Deserialize(ArgsReader, ArgsObj) && ArgsObj.IsValid())
        {
            TcObj->SetObjectField(TEXT("arguments"), ArgsObj);
        }
        else
        {
            TcObj->SetStringField(TEXT("arguments"), UTF8_TO_TCHAR(Tc.ArgumentsJson.c_str()));
        }

        ToolCallsArr.Add(MakeShareable(new FJsonValueObject(TcObj)));
    }

    Root->SetArrayField(TEXT("tool_calls"), ToolCallsArr);

    FString ToolCallJson;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&ToolCallJson);
    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);

    std::string ToolCallStr = TCHAR_TO_UTF8(*ToolCallJson);
    UE_LOG(LogHttpLLMProvider, Log, TEXT("FlushToolCalls: %s"), *ToolCallJson);
    OnTokensFn(ESentenceCode::SENTENCECODE_BEGIN, ToolCallStr);
    OnTokensFn(ESentenceCode::SENTENCECODE_END, "");

    PendingToolCalls.clear();
}
