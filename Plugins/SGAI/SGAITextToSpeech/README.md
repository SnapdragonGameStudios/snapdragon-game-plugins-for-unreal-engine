# Snapdragon Game AI - Text-To-Speech

Text-to-speech for Unreal Engine, with a provider interface and a bundled Android adapter for Qualcomm's Voice AI TTS SDK.

[Dependencies](#dependencies) · [Installation](#installation) · [Voice AI TTS Setup](VOICEAITTS.md) · [API Reference](#api-reference) · [Configuration](#text-to-speech-configuration)

## Overview

The plugin exposes speech synthesis to Blueprints and C++. Add `USGAITextToSpeechComponent` to an Actor for managed initialization, audio playback, and cleanup. Use `UTextToSpeechEngine` directly when you need control over object lifetimes or the destination audio component.

The engine loads a native provider and queues its audio into a `USoundWaveProcedural`. Provider initialization and synthesis run on background threads; initialization and error delegates are delivered on Unreal's game thread. Voice settings and audio output capabilities depend on the selected provider.

## Supported Platforms

The core module supports Win64 and Android. The bundled `VoiceAITTS` provider targets Android on Snapdragon hardware; Windows requires a separately installed provider, such as `SGAIHttpTTS`.

See [Voice AI TTS Provider Setup](VOICEAITTS.md) for provider dependencies, SDK installation, model files, build configuration, and current integration limitations.

### Audio Format

The built-in playback path expects raw PCM with these properties:

| Property | Value |
|----------|-------|
| Sample rate | `FTTSConfigurationSettings::SampleRate`; defaults to 44,100 Hz |
| Channels | Mono |
| Sample format | Signed 16-bit PCM |

Providers must deliver PCM without a file header and perform any required decoding, resampling, or channel conversion before invoking the audio callback. Set `SampleRate` to match the provider output; the engine does not resample audio or decode compressed formats.

## Dependencies

- Unreal Engine 5.6+
- [Voice AI TTS provider dependencies and setup](VOICEAITTS.md) for the bundled Android provider

## Installation

Copy `SGAITextToSpeech` into your project's `Plugins` directory and enable it in the `.uproject` file:

```json
{ "Name": "SGAITextToSpeech", "Enabled": true }
```

Add `SGAITextToSpeech` to the game module's `Build.cs` dependencies for C++ use. Install and configure the selected provider before initializing the engine. Follow [Voice AI TTS Provider Setup](VOICEAITTS.md) if you are using the bundled Android provider.

## Audio Playback

Add a `UAudioComponent` to the same Actor as `USGAITextToSpeechComponent`. The TTS component looks for an audio component with the tag specified by `AudioComponentTag` (default `tts`), then falls back to the first audio component on the Actor.

Set `Configuration` before activation and bind `OnInitialized` before calling `Speak`. Enable **Auto Activate** for automatic initialization, or disable it and use the inherited Blueprint **Activate** node after configuring the component and binding events.

The component returns `InvalidParameter` if it cannot find an audio component. When using `UTextToSpeechEngine` directly, pass the destination audio component to `Speak`.

## Provider Selection

The core module loads a provider implementing `ISGAITextToSpeechModuleInterface`. To select a provider explicitly, add its module name to `Config/DefaultEngine.ini`:

```ini
[SGAITextToSpeechProvider]
Module=SGAIHttpTTS
```

This example requires the separate HTTP TTS provider plugin. The selected module must be built and available to load; provider-specific settings follow that provider's documentation.

On Win64, there is no default provider. Android currently always selects the bundled provider; see [Voice AI TTS provider selection](VOICEAITTS.md#configuring-ini) for details.

## Components Overview

| Layer | Component | Responsibility |
|-------|-----------|----------------|
| Unreal API | `USGAITextToSpeechComponent` | Actor integration, configuration, initialization event, audio component selection, and lifecycle. |
| Unreal API | `UTextToSpeechEngine` | Public synthesis API, native provider ownership, asynchronous initialization and synthesis, and playback. |
| Audio | `UAudioComponent` / `USoundWaveProcedural` | Playback of queued PCM audio from the provider. |
| Provider API | `ISGAITextToSpeech` | Contract for native synthesis providers and audio callbacks. |
| Provider API | `ISGAITextToSpeechModuleInterface` | Factory interface for dynamically loaded provider modules. |
| Provider | `VoiceAITTS` | Android Voice AI SDK adapter and JNI bridges. |
| SDK integration | `VoiceAITTSLib` | External module for SDK libraries and Android packaging. |

## API Reference

### USGAITextToSpeechComponent

An Actor component that owns a TTS engine, initializes when activated, and releases the engine on deactivation or `EndPlay`.

```cpp
ETTSErrorCode Speak(const FString& Text, const FOnTTSError& OnError);
```

Requests synthesis and playback through the selected audio component. Returns `NotInitialized` until initialization succeeds, or `InvalidParameter` for empty text or a missing audio component. Provider errors are delivered through `OnError(int ErrorCode)`.

```cpp
void Stop();
```

Requests asynchronous provider stop. It does not directly stop the audio component or discard queued playback audio.

```cpp
bool IsReady() const;
```

Reports whether engine initialization succeeded.

`Configuration` is applied during initialization. `AudioComponentTag` selects the preferred playback component on the owning Actor.

Its Blueprint-assignable multicast event is `OnInitialized(bool bSuccess)`. Deactivate and reactivate the component to initialize it with changed settings.

### UTextToSpeechEngine

A Blueprint-accessible UObject that owns the selected native provider and manages PCM playback through a caller-supplied audio component.

```cpp
void Initialize(const FTTSConfigurationSettings& Config, const FOnTTSInitialized& OnInitialized);
```

Loads the selected provider and initializes it asynchronously. When provider initialization runs, the delegate reports success or failure on the game thread. If no provider can be loaded, the current implementation does not invoke this delegate.

```cpp
void Initialize(const FTTSConfigurationSettings& Config, const FOnTTSInitializedNative& OnInitialized);
```

C++ overload using a native delegate, such as `FOnTTSInitializedNative::CreateWeakLambda`.

```cpp
ETTSErrorCode Speak(const FString& Text, UAudioComponent* audioComponent, const FOnTTSError& OnError);
```

Requests synthesis on a background thread and queues returned audio for playback. Wait for successful initialization before calling it. A return value of `Success` means the request was accepted; it does not report synthesis completion. Provider errors arrive through the game-thread error delegate.

```cpp
void Stop();
```

Requests asynchronous native synthesis stop. Already queued audio is not explicitly cleared.

```cpp
void Uninitialize();
```

Waits for pending initialization, destroys the provider, and releases it. Cleanup is synchronous and is also called from `BeginDestroy`.

```cpp
const FTTSConfigurationSettings& GetConfig() const;
```

Returns the stored configuration. To apply new settings, uninitialize and initialize again.

### ISGAITextToSpeech

The native provider contract exposes `Initialize`, `Speak`, `Stop`, and `Destroy`. Its `Speak` callbacks report start, audio bytes, completion, and errors. The engine consumes the start, audio, and completion callbacks internally and exposes initialization and error delegates to callers.

## Text-To-Speech Configuration

`FTTSConfigurationSettings` contains:

| Field | Type | Default | Meaning |
|-------|------|---------|---------|
| `AdditionalSettings` | `TMap<FString, FString>` | Empty | Provider-specific settings. |
| `Model` | `FString` | Empty | Model path or identifier interpreted by the provider. |
| `Language` | `ETTSLanguage` | `English` | Requested language: `English`, `Chinese`, or `Spanish`. |
| `AudioEncoding` | `ETTSAudioEncoding` | `LINEAR16` | Requested provider output encoding; use linear PCM for built-in playback. |
| `SpeechRate` | `float` | `1.0` | Requested speech rate; editor range 0.25 to 4.0. |
| `Pitch` | `float` | `0.0` | Requested pitch adjustment; editor range -20.0 to 20.0. |
| `VolumeGain` | `float` | `0.0` | Requested gain in dB; editor range -96.0 to 16.0. |
| `SampleRate` | `int32` | `44100` | Playback sample rate in Hz; must match provider output. |

Configure these before `Initialize`, or in the Actor component's Details panel before activation. Changing the configuration value after initialization does not update the running provider.

The encoding enum includes `LINEAR16`, `MP3`, `OGG_OPUS`, `MULAW`, and `ALAW`. These enum values describe requested formats; provider support varies, and the built-in audio path does not decode compressed audio.

The engine applies `SampleRate` to playback and passes the configuration to the provider. Other fields depend on provider implementation. See [Voice AI TTS Provider Default Settings](VOICEAITTS.md#provider-default-settings) for the bundled adapter's current configuration support.
