# Snapdragon Game AI - Speech Recognizer

On-device speech-to-text for Unreal Engine, powered by Qualcomm's Voice AI ASR SDK and Snapdragon NPU acceleration.

[Dependencies](#dependencies) · [Installation](#installation) · [Voice AI ASR Setup](VOICEAIASR.md) · [API Reference](#api-reference) · [Configuration](#speech-recognizer-configuration)

## Overview

The plugin exposes speech recognition to Blueprints and C++. Add `USGAISpeechInputComponent` to an Actor for managed microphone capture, initialization, event delivery, and cleanup. Use `USGAISpeechProcessor` and `USGAISpeechRecognizer` directly when you need control over object lifetimes or audio sources.

Features include partial and final transcription, voice activity detection (VAD), language selection, optional translation to English, and continuous recognition. Initialization, recognition stop, and native cleanup run asynchronously; recognition callbacks are delivered on Unreal's game thread.

## Supported Platforms

The plugin supports Win64 and Android. The bundled Voice AI providers target Snapdragon hardware. Windows x64 builds use the generated x64 import library, but the ARM64X runtime requires execution on a compatible Windows ARM64 host.

See [Voice AI ASR Provider Setup](VOICEAIASR.md) for provider dependencies, SDK installation, model files, platform details, and build configuration.

### Audio Format

Both managed capture and custom audio input use raw PCM with these properties:

| Property | Value |
|----------|-------|
| Sample rate | 16,000 Hz |
| Channels | Mono |
| Sample format | Signed 16-bit PCM |

Custom sources must supply PCM samples without a file header and perform any required decoding, resampling, or channel conversion before calling `ProcessAudio`.

## Dependencies

- Unreal Engine 5.6+
- [Voice AI ASR provider dependencies and setup](VOICEAIASR.md) for the bundled providers

## Installation

Copy `SGAISpeechRecognizer` into your project's `Plugins` directory, then follow the [Voice AI ASR Provider Setup](VOICEAIASR.md) if you are using the bundled providers.

Add `SGAISpeechRecognizer` to the game module's `Build.cs` dependencies. <br>

## Microphone Access

The plugin already enables Unreal voice capture with `bEnabled=true`.

- Windows: allow microphone access for the editor or packaged application.
- Android: request `android.permission.RECORD_AUDIO` at runtime before starting capture. The plugin adds the manifest permission but does not request runtime permission.

## Provider Selection

The core module loads a provider implementing `ISGAISpeechRecognizerModuleInterface`. The bundled provider must first be compiled by enabling `ENABLE_SGAI_VOICEAIASR_PROVIDER=1`; see [Voice AI ASR Provider Setup](VOICEAIASR.md).

By default, it selects `VoiceAISpeechRecognizerWindows` on Windows ARM64 hosts or `VoiceAISpeechRecognizerAndroid` on Android. To select a provider explicitly, add its module name to `Config/DefaultEngine.ini`:

```ini
[SGAISpeechRecognizerProvider]
Module=VoiceAISpeechRecognizerWindows
```

Use `VoiceAISpeechRecognizerAndroid` for Android or replace the value with a custom provider module. The selected module must be built and available to load.

## Components Overview

| Layer | Component | Responsibility |
|-------|-----------|----------------|
| Unreal API | `USGAISpeechInputComponent` | Actor integration, settings, lifecycle, multicast events, and accumulated final text. |
| Unreal API | `USGAISpeechProcessor` | Microphone stream ownership and coordinated capture/recognition. |
| Unreal API | `USGAISpeechRecognizer` | Public recognition API, native provider ownership, async lifecycle, and game-thread delegates. |
| Audio | `IAudioStream` | Shared capture interface implemented by Windows UE Voice and Android Oboe streams. |
| Provider API | `ISGAISpeechRecognizer` | Contract for native recognition providers. |
| Provider API | `ISGAISpeechRecognizerModuleInterface` | Factory interface for dynamically loaded provider modules. |
| Provider | `VoiceAISpeechRecognizerWindows` | Windows Voice AI SDK adapter. |
| Provider | `VoiceAISpeechRecognizerAndroid` | Android Voice AI SDK adapter and JNI bridges. |

## API Reference

### USGAISpeechInputComponent

An Actor component that owns a recognizer and processor, initializes at `BeginPlay`, and releases both at `EndPlay`.

```cpp
void StartListening();
```

Requests capture; ignored if the component is not ready or is already listening.

```cpp
void StopListening();
```

Stops capture and requests asynchronous recognition shutdown.

```cpp
bool IsReady() const;
```

Reports whether recognizer initialization succeeded.

```cpp
bool IsListening() const;
```

Reports the listening state maintained by provider started/stopped events.

```cpp
FString GetAccumulatedTranscription() const;
```

Returns the concatenated final transcription segments.

```cpp
void ClearAccumulatedTranscription();
```

Clears the accumulated final transcription.

`Settings` is applied during initialization.

Its Blueprint-assignable multicast events are `OnInitialized(bool bSuccess)`, `OnStarted()`, `OnStopped()`, `OnError(int32 ErrorCode)`, and `OnTranscription(bool bIsFinal, const FString& Transcription)`.

### USGAISpeechRecognizer

A Blueprint-accessible UObject that owns the selected native provider. It accepts audio but does not open a microphone.

```cpp
void Initialize(FSGAISpeechRecognizerSettings Settings, const FSpeechToTextOnInitializedDelegate& OnInitialized);
```

Loads and initializes the selected provider asynchronously. The delegate reports success or failure.

```cpp
bool IsInitialized() const;
```

Reports whether initialization completed successfully.

```cpp
bool Start(const FOnSpeechToTextStartedDelegate& OnStarted, const FOnSpeechToTextStoppedDelegate& OnStopped, const FOnSpeechToTextErrorDelegate& OnError, const FOnSpeechToTextTranscriptionDelegate& OnTranscription);
```

Starts a recognition session and returns whether the request was accepted. Transcription callbacks include interim and final results.

```cpp
bool ProcessAudio(const TArray<uint8>& Buffer);
```

Queues a PCM audio buffer for recognition.

```cpp
bool ProcessAudio(const uint8* Bytes, uint32 NumBytes);
```

C++ overload for queuing a raw PCM buffer.

```cpp
void Stop();
```

Requests asynchronous native session shutdown.

```cpp
void Uninitialize();
```

Releases the provider asynchronously and stops any active session. Configuration is supplied during initialization.

### USGAISpeechProcessor

A Blueprint-accessible UObject that opens the platform microphone stream and forwards captured PCM to a caller-owned recognizer.

```cpp
bool Initialize(USGAISpeechRecognizer* SpeechRecognizer);
```

Opens the platform microphone stream and returns `false` if setup fails.

```cpp
void StartCapture(const FOnSpeechToTextStartedDelegate& OnStarted, const FOnSpeechToTextStoppedDelegate& OnStopped, const FOnSpeechToTextErrorDelegate& OnError, const FOnSpeechToTextTranscriptionDelegate& OnTranscription);
```

Starts microphone capture only if the recognizer accepts `Start`.

```cpp
void StopCapture();
```

Stops microphone capture and requests recognition shutdown.

```cpp
void Uninitialize();
```

Closes and drains the stream, requests recognition shutdown, and clears the recognizer reference. It does not uninitialize the recognizer.

Pass an initialized recognizer to `Initialize` and check its return value for capture stream setup failure.

## Speech Recognizer Configuration

`FSGAISpeechRecognizerSettings` contains:

| Field | Type | Meaning |
|-------|------|---------|
| `ModelPath` | `FString` | Model directory override; empty uses the platform default described in Installation. |
| `Configuration` | `TMap<ESpeechRecognizerConfigurationSettings, FString>` | Enum-keyed settings with string values; omitted entries use provider defaults. |

Configure these before `Initialize`, or in the Actor component's Details panel before `BeginPlay`. Changing the settings value after initialization does not update the running provider.

| Enum key | Blueprint display name | Value | Windows default | Android default |
|----------|------------------------|-------|-----------------|-----------------|
| `ESRCS_LANGUAGE` | `language` | Language code, e.g. `"en"` | `"en"` | `"en"` |
| `ESRCS_NOSTARTSPEECHTIMEOUT` | `nostartspeechtimeout` | No-start speech timeout in milliseconds | `"1000"` | `"1000"` |
| `ESRCS_TRANSLATE` | `translate` | `"1"` enables translation to English; `"0"` disables it | `"0"` | `"0"` |
| `ESRCS_VADTHRESHOLD` | `vadthreshold` | VAD threshold from `"0.0"` to `"1.0"`; lower is more sensitive | `"0.85"` | `"0.85"` |
| `ESRCS_PARTIAL` | `partial` | `"1"` enables partial results | `"0"` | `"0"` |
| `ESRCS_NONSPEECH` | `nonspeech` | `"0"` suppresses non-speech output; `"1"` disables suppression | `"0"` | `"0"` |
| `ESRCS_CONTINUOUS` | `continuous` | `"1"` enables continuous transcription | `"1"` | `"0"` |
| `ESRCS_VADHANGOVER` | `vadhangover` | Integer forwarded to the SDK's VAD hangover setting | `"120"` | `"120"` |

