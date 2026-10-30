# Voice AI TTS Provider Setup

This document covers the bundled Qualcomm Voice AI TTS provider for Android. See the [core plugin README](README.md) for the Unreal API, audio playback, and configuration shared by providers.

## Supported Platforms

| Platform | Architecture | Provider |
|----------|--------------|----------|
| Android | ARM64 (`arm64-v8a`) | `VoiceAITTS` |

The provider targets Snapdragon hardware and Unreal Engine 5.6+ projects. There is no bundled Windows Voice AI TTS provider.

## Dependencies

- [QAIRT plugin](https://github.com/SnapdragonGameStudios/snapdragon-game-plugins-for-unreal-engine/tree/engine/5.6/Plugins/SGAI/qairt)
- [Voice AI TTS SDK](https://qpm.qualcomm.com/#/main/tools/details/VoiceAI_TTS) from Qualcomm Package Manager
- A Snapdragon target supported by the selected Voice AI model

## Enable the Provider

### Configuring ini

Runtime provider selection is configured through `Config/DefaultEngine.ini`. The bundled Android provider's module name is:

```ini
[SGAITextToSpeechProvider]
Module=VoiceAITTS
```

### Compiling the Module

Install `QAIRT` in the project's `Plugins` directory before Unreal Build Tool evaluates the plugin. The core module adds `VoiceAITTS` as a dynamically loaded dependency only when the target is Android and `QAIRT` is found.

The `VoiceAITTS` module depends on `VoiceAITTSLib`, which supplies the SDK libraries and Android packaging rules.

## Install the SDK

1. Copy `SGAITextToSpeech` and `QAIRT` into the project's `Plugins` directory.
2. Download and extract the Voice AI TTS SDK.
3. Copy the SDK files into the destinations below, relative to `SGAITextToSpeech/Source/VoiceAITTS/ThirdParty/VoiceAITTSLib/`.

| File | Destination |
|------|-------------|
| `tts-sdk.jar` | `libs/android/tts-sdk.jar` |
| `libtts.so` | `libs/android/arm64-v8a/libtts.so` |
| `libtts_jni.so` | `libs/android/arm64-v8a/libtts_jni.so` |

These destinations match the resource-copy entries in [AndroidPackaging.xml](Source/VoiceAITTS/ThirdParty/VoiceAITTSLib/AndroidPackaging.xml).

## Model Files

Download [MeloTTS model assets](https://aihub.qualcomm.com/mobile/models/melotts_en?domain=Audio&useCase=Audio+Generation) or generate them following the Voice AI TTS SDK documentation. Generate the combined `.qnn` artifact where required by the SDK.

| Model | Source |
|-------|--------|
| MeloTTS English | [Qualcomm AI Hub](https://aihub.qualcomm.com/mobile/models/melotts_en?domain=Audio&useCase=Audio+Generation) |

The current adapter does not apply `FTTSConfigurationSettings::Model` or configure a default model directory. Model deployment, model-path configuration, and the SDK initialization call must be connected in the provider integration before synthesis can be validated.

## Provider Default Settings

The shared `FTTSConfigurationSettings` structure supplies these initial values:

| Setting | Default |
|---------|---------|
| `Model` | Empty |
| `Language` | `English` |
| `AudioEncoding` | `LINEAR16` |
| `SpeechRate` | `1.0` |
| `Pitch` | `0.0` |
| `VolumeGain` | `0.0` dB |
| `SampleRate` | `44100` Hz |
| `AdditionalSettings` | Empty |
