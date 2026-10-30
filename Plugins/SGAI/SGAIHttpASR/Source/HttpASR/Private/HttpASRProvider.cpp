// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#include "HttpASRProvider.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogHttpASR, Log, All);

FHttpASRProvider::FHttpASRProvider()
{
}

FHttpASRProvider::~FHttpASRProvider()
{
    Destroy();
}

void FHttpASRProvider::ReadConfigFromINI()
{
    static const TCHAR *S = TEXT("HttpASR");
    FString Value;
    float F;
    int32 I;

    if (GConfig->GetString(S, TEXT("Protocol"), Value, GEngineIni))
        Protocol = Value;
    if (GConfig->GetString(S, TEXT("Host"), Value, GEngineIni))
        Host = Value;
    if (GConfig->GetInt(S, TEXT("Port"), I, GEngineIni))
        Port = I;
    if (GConfig->GetString(S, TEXT("Path"), Value, GEngineIni))
        Path = Value;
    if (GConfig->GetString(S, TEXT("AuthToken"), Value, GEngineIni))
        AuthToken = Value;
    if (GConfig->GetString(S, TEXT("AuthPrefix"), Value, GEngineIni))
        AuthPrefix = Value;
    if (GConfig->GetString(S, TEXT("RequestFormat"), Value, GEngineIni))
        bRawBinary = (Value == TEXT("raw") || Value == TEXT("RawBinary"));
    if (GConfig->GetString(S, TEXT("AudioFieldName"), Value, GEngineIni))
        AudioFieldName = Value;
    if (GConfig->GetString(S, TEXT("AudioFileName"), Value, GEngineIni))
        AudioFileName = Value;
    if (GConfig->GetString(S, TEXT("ResponseTextPath"), Value, GEngineIni))
        ResponseTextPath = Value;
    if (GConfig->GetFloat(S, TEXT("TimeoutSeconds"), F, GEngineIni))
        TimeoutSeconds = F;

    bool bVAD = true;
    if (GConfig->GetBool(S, TEXT("EnableVAD"), bVAD, GEngineIni))
        bEnableVAD = bVAD;

    if (bEnableVAD)
    {
        SGAISpeechRecognizer::FVADConfig Cfg;
        Cfg.SampleRate = SampleRate;
        if (GConfig->GetFloat(S, TEXT("EnergyThreshold"), F, GEngineIni))
            Cfg.EnergyThreshold = F;
        if (GConfig->GetFloat(S, TEXT("SilenceTimeoutSeconds"), F, GEngineIni))
            Cfg.SilenceTimeoutSeconds = F;
        if (GConfig->GetFloat(S, TEXT("SpeechStartThreshold"), F, GEngineIni))
            Cfg.SpeechStartThreshold = F;
        if (GConfig->GetFloat(S, TEXT("PreSpeechBufferSeconds"), F, GEngineIni))
            Cfg.PreSpeechBufferSeconds = F;
        VAD = MakeUnique<SGAISpeechRecognizer::FEnergyVAD>(Cfg);
    }
}

FString FHttpASRProvider::BuildURL() const
{
    if (Port == 0 || (Protocol == TEXT("http") && Port == 80) || (Protocol == TEXT("https") && Port == 443))
        return FString::Printf(TEXT("%s://%s%s"), *Protocol, *Host, *Path);
    return FString::Printf(TEXT("%s://%s:%d%s"), *Protocol, *Host, Port, *Path);
}

bool FHttpASRProvider::Initialize(const FSGAISpeechRecognizerSettings &Settings)
{
    ReadConfigFromINI();

    UE_LOG(LogHttpASR, Log, TEXT("Initializing HTTP ASR Provider"));
    UE_LOG(LogHttpASR, Log, TEXT("  Endpoint: %s"), *BuildURL());
    UE_LOG(LogHttpASR, Log, TEXT("  Auth: %s"), AuthToken.IsEmpty() ? TEXT("none") : *AuthPrefix);
    UE_LOG(LogHttpASR, Log, TEXT("  Request: %s"), bRawBinary ? TEXT("raw binary") : TEXT("multipart"));
    UE_LOG(LogHttpASR, Log, TEXT("  Response path: %s"), *ResponseTextPath);
    UE_LOG(LogHttpASR, Log, TEXT("  VAD: %s"), bEnableVAD ? TEXT("enabled") : TEXT("disabled (push-to-talk)"));

    bIsInitialized = true;
    return true;
}

void FHttpASRProvider::Destroy()
{
    bIsListening = false;
    bSpeechStartedFired = false;
    AudioBuffer.Reset();
    VAD.Reset();
    bIsInitialized = false;
}

bool FHttpASRProvider::Start(const SpeechToTextStartedCallbackFn &OnStarted,
                             const SpeechToTextStoppedCallbackFn &OnStopped, const SpeechToTextErrorCallbackFn &OnError,
                             const SpeechToTextEventCallbackFn &OnTranscription)
{
    if (!bIsInitialized)
    {
        UE_LOG(LogHttpASR, Error, TEXT("Cannot start — not initialized"));
        return false;
    }

    if (bIsListening)
    {
        return false;
    }

    // Clean state for new session
    bSpeechStartedFired = false;
    AudioBuffer.Reset();
    if (VAD.IsValid())
    {
        VAD->Reset();
    }

    OnStartedCallback = OnStarted;
    OnStoppedCallback = OnStopped;
    OnErrorCallback = OnError;
    OnTranscriptionCallback = OnTranscription;

    bIsListening = true;

    UE_LOG(LogHttpASR, Log, TEXT("HTTP ASR started — %s"),
           bEnableVAD ? TEXT("listening with VAD") : TEXT("push-to-talk mode"));

    // Push-to-talk: fire OnStarted immediately since recording begins now
    if (!bEnableVAD && OnStartedCallback)
    {
        OnStartedCallback();
    }
    return true;
}

void FHttpASRProvider::Stop()
{
    if (!bIsListening)
    {
        return;
    }

    bIsListening = false;
    bSpeechStartedFired = false;

    UE_LOG(LogHttpASR, Log, TEXT("HTTP ASR stopping"));

    if (bEnableVAD && VAD.IsValid())
    {
        // Always flush accumulated audio when Stop is called,
        // regardless of VAD state. This matches VoiceAI SDK behavior
        // where Stop() forces final transcription of remaining audio.
        TArray<uint8> SpeechAudio = VAD->ConsumeSpeechBuffer();
        VAD->Reset();

        if (SpeechAudio.Num() > 0)
        {
            TArray<uint8> WAVData = EncodeAsWAV(SpeechAudio);
            SendTranscriptionRequest(MoveTemp(WAVData));
            return;
        }
    }
    else if (!bEnableVAD)
    {
        if (AudioBuffer.Num() > 0)
        {
            UE_LOG(LogHttpASR, Log, TEXT("Sending %d bytes (push-to-talk)"), AudioBuffer.Num());
            TArray<uint8> WAVData = EncodeAsWAV(AudioBuffer);
            AudioBuffer.Reset();
            SendTranscriptionRequest(MoveTemp(WAVData));
            return;
        }
    }

    if (OnStoppedCallback)
    {
        OnStoppedCallback();
    }
}

bool FHttpASRProvider::ProcessAudio(const uint8 *Bytes, const uint32 NumBytes)
{
    if (!bIsListening)
        return false;

    FScopeLock Lock(&AudioLock);

    if (bEnableVAD && VAD.IsValid())
    {
        VAD->ProcessAudioBytes(Bytes, NumBytes);

        switch (VAD->GetState())
        {
        case SGAISpeechRecognizer::EVADState::SpeechActive:
            if (!bSpeechStartedFired)
            {
                bSpeechStartedFired = true;
                UE_LOG(LogHttpASR, Log, TEXT("Speech detected"));
                if (OnStartedCallback)
                {
                    OnStartedCallback();
                }
            }
            break;

        case SGAISpeechRecognizer::EVADState::SpeechEnded: {
            float Duration = VAD->GetSpeechDurationSeconds();
            UE_LOG(LogHttpASR, Log, TEXT("Silence detected — %.2fs of speech, sending to server"), Duration);

            TArray<uint8> SpeechAudio = VAD->ConsumeSpeechBuffer();
            TArray<uint8> WAVData = EncodeAsWAV(SpeechAudio);

            // Session done — stop listening, send audio
            bIsListening = false;
            bSpeechStartedFired = false;
            VAD->Reset();

            SendTranscriptionRequest(MoveTemp(WAVData));
            break;
        }

        default:
            break;
        }
    }
    else
    {
        AudioBuffer.Append(Bytes, NumBytes);
    }

    return true;
}

void FHttpASRProvider::SendTranscriptionRequest(TArray<uint8> &&WAVData)
{
    FString URL = BuildURL();
    UE_LOG(LogHttpASR, Log, TEXT("Sending %d bytes to %s"), WAVData.Num(), *URL);

    auto HttpRequest = FHttpModule::Get().CreateRequest();
    HttpRequest->SetURL(URL);
    HttpRequest->SetVerb(TEXT("POST"));
    HttpRequest->SetTimeout(TimeoutSeconds);

    if (!AuthToken.IsEmpty())
    {
        HttpRequest->SetHeader(TEXT("Authorization"), FString::Printf(TEXT("%s %s"), *AuthPrefix, *AuthToken));
    }

    if (bRawBinary)
    {
        HttpRequest->SetHeader(TEXT("Content-Type"), TEXT("audio/wav"));
        HttpRequest->SetContent(WAVData);
    }
    else
    {
        FString Boundary = FString::Printf(TEXT("----UE5ASR%d"), FMath::RandRange(100000, 999999));
        TArray<uint8> Body;

        FString Header = FString::Printf(TEXT("--%s\r\nContent-Disposition: form-data; name=\"%s\"; "
                                              "filename=\"%s\"\r\nContent-Type: audio/wav\r\n\r\n"),
                                         *Boundary, *AudioFieldName, *AudioFileName);
        FTCHARToUTF8 HeaderUTF8(*Header);
        Body.Append(reinterpret_cast<const uint8 *>(HeaderUTF8.Get()), HeaderUTF8.Length());
        Body.Append(WAVData);

        FString Footer = FString::Printf(TEXT("\r\n--%s--\r\n"), *Boundary);
        FTCHARToUTF8 FooterUTF8(*Footer);
        Body.Append(reinterpret_cast<const uint8 *>(FooterUTF8.Get()), FooterUTF8.Length());

        HttpRequest->SetHeader(TEXT("Content-Type"),
                               FString::Printf(TEXT("multipart/form-data; boundary=%s"), *Boundary));
        HttpRequest->SetContent(Body);
    }

    // Capture callbacks by value — safe even if Start() is called again before response
    auto TranscriptionCb = OnTranscriptionCallback;
    auto ErrorCb = OnErrorCallback;
    auto StoppedCb = OnStoppedCallback;
    FString TextPath = ResponseTextPath;

    HttpRequest->OnProcessRequestComplete().BindLambda(
        [TranscriptionCb, ErrorCb, StoppedCb, TextPath](FHttpRequestPtr Request, FHttpResponsePtr Response,
                                                        bool bSuccess) {
            if (!bSuccess || !Response.IsValid())
            {
                UE_LOG(LogHttpASR, Error, TEXT("HTTP request failed"));
                if (ErrorCb)
                    ErrorCb(-2);
                if (StoppedCb)
                    StoppedCb();
                return;
            }

            int32 ResponseCode = Response->GetResponseCode();
            FString ResponseBody = Response->GetContentAsString();

            if (ResponseCode != 200)
            {
                UE_LOG(LogHttpASR, Error, TEXT("Server returned %d: %s"), ResponseCode, *ResponseBody);
                if (ErrorCb)
                    ErrorCb(ResponseCode);
                if (StoppedCb)
                    StoppedCb();
                return;
            }

            TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(ResponseBody);
            TSharedPtr<FJsonValue> RootValue;
            if (FJsonSerializer::Deserialize(Reader, RootValue) && RootValue.IsValid())
            {
                FString TranscribedText;
                // Walk dot-path
                TArray<FString> Parts;
                TextPath.ParseIntoArray(Parts, TEXT("."), true);
                TSharedPtr<FJsonValue> Current = RootValue;

                for (const FString &Part : Parts)
                {
                    if (!Current.IsValid())
                        break;
                    if (Part.IsNumeric())
                    {
                        const TArray<TSharedPtr<FJsonValue>> *Arr;
                        if (Current->TryGetArray(Arr) && Arr->IsValidIndex(FCString::Atoi(*Part)))
                            Current = (*Arr)[FCString::Atoi(*Part)];
                        else
                            Current = nullptr;
                    }
                    else
                    {
                        const TSharedPtr<FJsonObject> *Obj;
                        if (Current->TryGetObject(Obj))
                            Current = (*Obj)->TryGetField(Part);
                        else
                            Current = nullptr;
                    }
                }

                if (Current.IsValid() && Current->TryGetString(TranscribedText) && !TranscribedText.IsEmpty())
                {
                    UE_LOG(LogHttpASR, Log, TEXT("Transcription: %s"), *TranscribedText);
                    if (TranscriptionCb)
                        TranscriptionCb(true, TranscribedText);
                }
                else
                {
                    UE_LOG(LogHttpASR, Log, TEXT("Empty transcription"));
                }
            }
            else
            {
                UE_LOG(LogHttpASR, Error, TEXT("Failed to parse JSON: %s"), *ResponseBody);
                if (ErrorCb)
                    ErrorCb(-3);
            }

            if (StoppedCb)
                StoppedCb();
        });

    HttpRequest->ProcessRequest();
}

TArray<uint8> FHttpASRProvider::EncodeAsWAV(const TArray<uint8> &PCMData) const
{
    int32 ByteRate = SampleRate * NumChannels * (BitsPerSample / 8);
    int32 BlockAlign = NumChannels * (BitsPerSample / 8);
    int32 DataSize = PCMData.Num();
    int32 FileSize = 44 + DataSize;

    TArray<uint8> WAVData;
    WAVData.SetNumUninitialized(FileSize);
    uint8 *Out = WAVData.GetData();

    FMemory::Memcpy(Out, "RIFF", 4);
    Out += 4;
    *reinterpret_cast<int32 *>(Out) = FileSize - 8;
    Out += 4;
    FMemory::Memcpy(Out, "WAVE", 4);
    Out += 4;
    FMemory::Memcpy(Out, "fmt ", 4);
    Out += 4;
    *reinterpret_cast<int32 *>(Out) = 16;
    Out += 4;
    *reinterpret_cast<int16 *>(Out) = 1;
    Out += 2;
    *reinterpret_cast<int16 *>(Out) = (int16)NumChannels;
    Out += 2;
    *reinterpret_cast<int32 *>(Out) = SampleRate;
    Out += 4;
    *reinterpret_cast<int32 *>(Out) = ByteRate;
    Out += 4;
    *reinterpret_cast<int16 *>(Out) = (int16)BlockAlign;
    Out += 2;
    *reinterpret_cast<int16 *>(Out) = (int16)BitsPerSample;
    Out += 2;
    FMemory::Memcpy(Out, "data", 4);
    Out += 4;
    *reinterpret_cast<int32 *>(Out) = DataSize;
    Out += 4;
    FMemory::Memcpy(Out, PCMData.GetData(), DataSize);

    return WAVData;
}
