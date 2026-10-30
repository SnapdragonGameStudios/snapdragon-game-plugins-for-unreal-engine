# Voice AI ASR Provider Setup

This document covers the bundled Qualcomm Voice AI ASR providers for Windows and Android. The core plugin can also load a custom provider without these dependencies.

## Supported Platforms

| Platform | Architecture | Provider |
|----------|--------------|----------|
| Windows | ARM64 / ARM64EC | `VoiceAISpeechRecognizerWindows` |
| Android | ARM64 (`arm64-v8a`) | `VoiceAISpeechRecognizerAndroid` |

The provider is intended for Snapdragon hardware and Unreal Engine 5.6+ projects.

## Dependencies

- [QAIRT plugin](https://github.com/SnapdragonGameStudios/snapdragon-game-plugins-for-unreal-engine/tree/engine/5.6/Plugins/SGAI/qairt) v2.50 or later
- [Voice AI ASR SDK](https://qpm.qualcomm.com/#/main/tools/details/VoiceAI_ASR) from Qualcomm Package Manager
- A Snapdragon target supported by the selected Voice AI model

## Enable the Provider

### Configuring ini
Runtime provider selection is configured through `Config/DefaultEngine.ini`.

To select the bundled provider explicitly, set the module name for the target platform:

```ini
[SGAISpeechRecognizerProvider]
Module=VoiceAISpeechRecognizerWindows
```

Use this module name for Windows. For Android, use:

```ini
[SGAISpeechRecognizerProvider]
Module=VoiceAISpeechRecognizerAndroid
```

If no module is configured, the plugin uses these defaults:

| Platform | Default provider |
|----------|---------------------|
| Windows ARM64 host |`VoiceAISpeechRecognizerWindows` | 
| Android  |`VoiceAISpeechRecognizerAndroid` | 

An explicit module setting must name a module that is built and available to load; it does not fall back to the default provider if loading fails.

### Compiling the Module
To make sure the bundled provider is compiled. Set the provider flag before Unreal Build Tool evaluates the plugin:

```powershell
$env:ENABLE_SGAI_VOICEAIASR_PROVIDER = "1"
```

The flag can also be set in the project `Build.cs`:

```csharp
System.Environment.SetEnvironmentVariable("ENABLE_SGAI_VOICEAIASR_PROVIDER", "1");
```

The bundled provider is compiled only when this flag is `1`, QAIRT is available, and the target platform is supported.


## Install the SDK

1. Copy `SGAISpeechRecognizer` and `QAIRT` into the project's `Plugins` directory.
2. Extract the Voice AI ASR SDK.
3. From the `SGAISpeechRecognizer` directory, run:

```powershell
.\scripts\Setup.bat "C:\path\to\extracted-sdk-version"
```

The argument must contain `whisper_sdk`. The script copies the required headers, libraries, and assets into `Source/VoiceAIASR/ThirdParty/VoiceAIASRLib`.

For an x64 Windows build, create the x64 import library if it is missing:

```powershell
Set-Location .\scripts
.\Run-Convert-Arm64EcImportLib.ps1
Set-Location ..
```

The x64 import library supports x64 linking, but the ARM64X runtime requires execution on a compatible Windows ARM64 host.

## Model Files

Download a compatible model from [Qualcomm AI Hub](https://aihub.qualcomm.com/models?domain=Audio&useCase=Speech+Recognition). Select the **Qualcomm Voice AI** runtime and your target device. Place these files together:

```text
encoder.bin
decoder.bin
vocab.bin
```

| Platform | Model directory |
|----------|-----------------|
| Windows | `SGAISpeechRecognizer/Source/VoiceAIASR/ThirdParty/VoiceAIASRLib/models/`<br>Files are staged with the application. |
| Android | `<project>/models/`<br>⚠️ Files are not packaged into the APK. Deploy them separately to `/sdcard/Android/data/<package>/files/UnrealGame/<project>/<project>/models/`. |

Model files are excluded from source control. Set `Settings.ModelPath` to use another location. An empty path uses the platform default.

Available model examples:

| Model | Precision |
|-------|-----------|
| [whisper-small-fp16](https://aihub.qualcomm.com/models/whisper_small?domain=Audio&useCase=Speech+Recognition) | FP16 |
| [whisper-small-quantized](https://aihub.qualcomm.com/models/whisper_small_quantized?domain=Audio&useCase=Speech+Recognition) | Quantized |
| [whisper-large-turbo-fp16](https://aihub.qualcomm.com/models/whisper_large_v3_turbo?domain=Audio&useCase=Speech+Recognition) | FP16 |

Build the project for Win64 or Android after completing the setup.

## Provider Default Settings

The bundled providers use these defaults:

| Setting | Default |
|---------|---------|
| `language` | `en` |
| `nostartspeechtimeout` | `1000` ms |
| `translate` | `0` (disabled) |
| `vadthreshold` | `0.85` |
| `partial` | `0` (disabled) |
| `nonspeech` | `0` (suppressed) |
| `continuous` | Windows `1`, Android `0` |
| `vadhangover` | `120` |

Override these values in `FSGAISpeechRecognizerSettings.Configuration` before calling `Initialize`, or in the `Settings` property of `USGAISpeechInputComponent`.
