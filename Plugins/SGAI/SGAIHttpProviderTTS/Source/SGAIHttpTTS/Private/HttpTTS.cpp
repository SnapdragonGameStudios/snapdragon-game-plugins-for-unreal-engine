// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpTTS.h"
#include "HttpTTSConstants.h"

#include "Dom/JsonObject.h"
#include "HAL/Event.h"
#include "HAL/PlatformProcess.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

DEFINE_LOG_CATEGORY(LogSGAIHttpTTS);

namespace
{
// INI section read as a fallback when a key isn't in the Blueprint ProviderConfig.
const TCHAR *kIniSection = TEXT("SGAIHttpTTS");

// Reads a string from [SGAIHttpTTS] in DefaultEngine.ini. Returns empty if absent.
FString ReadIni(const TCHAR *Key)
{
    FString Value;
    if (GConfig)
    {
        GConfig->GetString(kIniSection, Key, Value, GEngineIni);
    }
    return Value;
}
} // namespace

HttpTTS::~HttpTTS()
{
    HttpTTS::Destroy();
}

// ---------------------------------------------------------------------------
// Initialize
//   Config resolution priority, highest first:
//     1. Blueprint ProviderConfig map
//     2. DefaultEngine.ini  [SGAIHttpTTS]
//     3. Built-in defaults / environment variable (API key only)
//   Audio format + sample rate always come from the struct fields.
// ---------------------------------------------------------------------------

bool HttpTTS::Initialize(const FTTSConfigurationSettings &Config)
{
    const TMap<FString, FString> &PC = Config.AdditionalSettings;

    // Get(): Blueprint map -> INI -> provided default
    auto Get = [&](const TCHAR *Key, const FString &Default = TEXT("")) -> FString {
        if (const FString *Found = PC.Find(Key))
        {
            if (!Found->IsEmpty())
            {
                return *Found;
            }
        }
        const FString FromIni = ReadIni(Key);
        if (!FromIni.IsEmpty())
        {
            return FromIni;
        }
        return Default;
    };

    ApiStyle = Get(HttpTTSConstants::kApiStyle, HttpTTSConstants::kStyleElevenLabs).ToLower();

    const FString DefaultBase =
        (ApiStyle == HttpTTSConstants::kStyleOpenAI) ? TEXT("") : HttpTTSConstants::kDefaultElevenLabsBase;

    ApiBase = Get(HttpTTSConstants::kApiBase, DefaultBase);

    // INI-friendly URL assembly: UE's INI parser truncates "http://..." to "http:"
    // (it treats "//" as a comment). If api_base is empty OR looks truncated to a
    // bare scheme (ends with ':'), rebuild it from the slash-free parts
    // api_scheme + api_host + api_path. This lets self-hosted servers be fully
    // configured via DefaultEngine.ini without any Blueprint editing.
    const bool bBaseLooksTruncated = ApiBase.IsEmpty() || ApiBase.EndsWith(TEXT(":"));
    if (bBaseLooksTruncated)
    {
        const FString Host = Get(HttpTTSConstants::kApiHost);
        if (!Host.IsEmpty())
        {
            const FString Scheme = Get(HttpTTSConstants::kApiScheme, HttpTTSConstants::kDefaultApiScheme);
            FString Path = Get(HttpTTSConstants::kApiPath);
            while (Path.StartsWith(TEXT("/")))
            {
                Path = Path.RightChop(1);
            }
            ApiBase = Path.IsEmpty() ? FString::Printf(TEXT("%s://%s"), *Scheme, *Host)
                                     : FString::Printf(TEXT("%s://%s/%s"), *Scheme, *Host, *Path);
            UE_LOG(LogSGAIHttpTTS, Log, TEXT("Initialize: assembled api_base from parts: %s"), *ApiBase);
        }
    }

    ApiKey = Get(HttpTTSConstants::kApiKey);
    VoiceId = Get(HttpTTSConstants::kVoiceId, HttpTTSConstants::kDefaultVoiceId);
    ModelId = Get(HttpTTSConstants::kModelId, HttpTTSConstants::kDefaultModelId);

    // Audio format + sample rate come from the struct fields (set via the UI dropdown/field)
    SampleRate = Config.SampleRate > 0 ? Config.SampleRate : 44100;
    switch (Config.AudioEncoding)
    {
    case ETTSAudioEncoding::LINEAR16:
        Format = TEXT("pcm");
        break;
    case ETTSAudioEncoding::MP3:
        Format = TEXT("mp3");
        break;
    case ETTSAudioEncoding::OGG_OPUS:
        Format = TEXT("opus");
        break;
    case ETTSAudioEncoding::MULAW:
        Format = TEXT("ulaw");
        break;
    default:
        Format = TEXT("pcm");
        break;
    }

    const FString TimeoutStr = Get(HttpTTSConstants::kTimeoutSeconds);
    TimeoutSeconds = TimeoutStr.IsEmpty() ? HttpTTSConstants::kDefaultTimeoutSeconds : FCString::Atoi(*TimeoutStr);

    // Environment variable fallback for the API key (lowest priority)
    if (ApiKey.IsEmpty())
    {
        ApiKey = FPlatformMisc::GetEnvironmentVariable(HttpTTSConstants::kEnvElevenLabsKey);
        if (!ApiKey.IsEmpty())
        {
            UE_LOG(LogSGAIHttpTTS, Log, TEXT("API key loaded from environment variable"));
        }
    }

    while (ApiBase.EndsWith(TEXT("/")))
    {
        ApiBase = ApiBase.LeftChop(1);
    }

    if (ApiBase.IsEmpty())
    {
        UE_LOG(LogSGAIHttpTTS, Error, TEXT("Initialize: 'api_base' is required"));
        return false;
    }

    UE_LOG(LogSGAIHttpTTS, Log, TEXT("Initialize: style=%s base=%s voice=%s model=%s format=%s rate=%d"), *ApiStyle,
           *ApiBase, *VoiceId, *ModelId, *Format, SampleRate);
    return true;
}

void HttpTTS::Destroy()
{
    bAbortRequested = true;
}

void HttpTTS::Stop()
{
    bAbortRequested = true;
}

// ---------------------------------------------------------------------------
// URL + body builders
// ---------------------------------------------------------------------------

FString HttpTTS::BuildUrl() const
{
    if (ApiStyle == HttpTTSConstants::kStyleOpenAI)
    {
        return FString::Printf(TEXT("%s/audio/speech"), *ApiBase);
    }

    // ElevenLabs: output_format is a query parameter.
    FString OutputFormat;
    if (Format == TEXT("pcm"))
    {
        OutputFormat = FString::Printf(TEXT("pcm_%d"), SampleRate);
    }
    else if (Format == TEXT("mp3"))
    {
        OutputFormat = TEXT("mp3_44100_128");
    }
    else if (Format == TEXT("ulaw"))
    {
        OutputFormat = TEXT("ulaw_8000");
    }
    else
    {
        OutputFormat = Format;
    }

    return FString::Printf(TEXT("%s/text-to-speech/%s?output_format=%s"), *ApiBase, *VoiceId, *OutputFormat);
}

FString HttpTTS::BuildBody(const FString &Text) const
{
    TSharedPtr<FJsonObject> Root = MakeShareable(new FJsonObject());

    if (ApiStyle == HttpTTSConstants::kStyleOpenAI)
    {
        // OpenAI-style servers (e.g. Chatterbox) accept wav/opus/mp3 but not raw "pcm".
        // When the user selected LINEAR16 (Format=="pcm"), request "wav" and strip the
        // 44-byte RIFF header after receiving, yielding the same raw PCM the player expects.
        FString RequestFormat = Format;
        if (RequestFormat == TEXT("pcm"))
        {
            RequestFormat = TEXT("wav");
        }

        Root->SetStringField(TEXT("model"), ModelId);
        Root->SetStringField(TEXT("input"), Text);
        Root->SetStringField(TEXT("voice"), VoiceId);
        Root->SetStringField(TEXT("response_format"), RequestFormat);
    }
    else
    {
        Root->SetStringField(TEXT("text"), Text);
        Root->SetStringField(TEXT("model_id"), ModelId);
    }

    FString Body;
    TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Body);
    FJsonSerializer::Serialize(Root.ToSharedRef(), Writer);
    return Body;
}

// ---------------------------------------------------------------------------
// Speak — blocking POST, whole response body is the audio
// ---------------------------------------------------------------------------

void HttpTTS::Speak(const FString &Text, const TTSStartCallbackFn &OnStart,
                    const TTSAudioDataAvailableCallbackFn &OnAudioData, const TTSCompleteCallbackFn &OnComplete,
                    const TTSErrorCallbackFn &OnError)
{
    bAbortRequested = false;

    const FString Url = BuildUrl();
    const FString Body = BuildBody(Text);

    TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
    Request->SetURL(Url);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));

    if (ApiStyle == HttpTTSConstants::kStyleOpenAI)
    {
        if (!ApiKey.IsEmpty())
        {
            Request->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("Bearer %s"), *ApiKey));
        }
    }
    else
    {
        if (!ApiKey.IsEmpty())
        {
            Request->SetHeader(TEXT("xi-api-key"), ApiKey);
        }
    }

    Request->SetTimeout(static_cast<float>(TimeoutSeconds));
    Request->SetContentAsString(Body);

    FEvent *DoneEvent = FPlatformProcess::GetSynchEventFromPool();
    bool bSuccess = false;
    int32 ResponseCode = 0;
    TArray<uint8> AudioBytes;
    FString ErrorBody;

    Request->OnProcessRequestComplete().BindLambda(
        [&](FHttpRequestPtr /*Req*/, FHttpResponsePtr Response, bool bConnectedOk) {
            bSuccess = bConnectedOk && Response.IsValid();
            if (bSuccess)
            {
                ResponseCode = Response->GetResponseCode();
                if (EHttpResponseCodes::IsOk(ResponseCode))
                {
                    AudioBytes = Response->GetContent();
                }
                else
                {
                    bSuccess = false;
                    ErrorBody = Response->GetContentAsString();
                }
            }
            DoneEvent->Trigger();
        });

    UE_LOG(LogSGAIHttpTTS, Log, TEXT("Speak: POST %s (%d chars)"), *Url, Text.Len());

    if (OnStart)
    {
        OnStart(SampleRate, 16, 1);
    }

    Request->ProcessRequest();

    while (!DoneEvent->Wait(10))
    {
        if (bAbortRequested)
        {
            // The completion delegate captures stack locals by reference and fires
            // even on cancellation (possibly from another thread). Wait for it to
            // run before this frame is torn down and the event returned to the pool.
            Request->CancelRequest();
            DoneEvent->Wait();
            FPlatformProcess::ReturnSynchEventToPool(DoneEvent);
            if (OnError)
            {
                OnError(-1);
            }
            return;
        }
    }

    FPlatformProcess::ReturnSynchEventToPool(DoneEvent);

    if (!bSuccess || !EHttpResponseCodes::IsOk(ResponseCode))
    {
        UE_LOG(LogSGAIHttpTTS, Error, TEXT("Speak failed: HTTP %d — %s"), ResponseCode, *ErrorBody);
        if (OnError)
        {
            OnError(ResponseCode != 0 ? ResponseCode : -1);
        }
        return;
    }

    UE_LOG(LogSGAIHttpTTS, Log, TEXT("Speak: received %d bytes of audio"), AudioBytes.Num());

    // If the server returned a WAV (RIFF header), strip the header so the player
    // receives raw PCM. ElevenLabs pcm has no header; Chatterbox/OpenAI wav does.
    int32 AudioOffset = 0;
    if (AudioBytes.Num() >= 44 && AudioBytes[0] == 'R' && AudioBytes[1] == 'I' && AudioBytes[2] == 'F' &&
        AudioBytes[3] == 'F')
    {
        // Walk the RIFF chunks to find the "data" chunk start (header is usually 44 bytes,
        // but can vary if extra chunks like "LIST" are present).
        int32 Pos = 12; // skip "RIFF"<size>"WAVE"
        while (Pos + 8 <= AudioBytes.Num())
        {
            const bool bIsData = AudioBytes[Pos] == 'd' && AudioBytes[Pos + 1] == 'a' && AudioBytes[Pos + 2] == 't' &&
                                 AudioBytes[Pos + 3] == 'a';
            const uint32 ChunkSize =
                static_cast<uint32>(AudioBytes[Pos + 4]) | (static_cast<uint32>(AudioBytes[Pos + 5]) << 8) |
                (static_cast<uint32>(AudioBytes[Pos + 6]) << 16) | (static_cast<uint32>(AudioBytes[Pos + 7]) << 24);
            if (bIsData)
            {
                AudioOffset = Pos + 8;
                break;
            }
            Pos += 8 + static_cast<int32>(ChunkSize);
        }
        UE_LOG(LogSGAIHttpTTS, Log, TEXT("Speak: WAV detected, stripping header (%d bytes)"), AudioOffset);
    }

    const int32 PcmLen = AudioBytes.Num() - AudioOffset;
    if (PcmLen > 0 && OnAudioData)
    {
        OnAudioData(AudioBytes.GetData() + AudioOffset, static_cast<uint32>(PcmLen));
    }

    if (OnComplete)
    {
        OnComplete();
    }
}
