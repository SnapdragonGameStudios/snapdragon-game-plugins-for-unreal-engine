# SGAI HTTP ASR Provider

An Unreal Engine runtime plugin that adds an HTTP speech-to-text provider to `SGAISpeechRecognizer`. It sends 16-bit mono PCM audio as WAV to a configurable HTTP endpoint and extracts transcription text from JSON responses.

[Features](#features) - [Supported platforms](#supported-platforms) - [Dependencies](#dependencies) - [Installation](#installation) - [Configuration](#configuration)

## Features

- HTTP and HTTPS POST requests.
- Raw `audio/wav` or `multipart/form-data` request bodies.
- Configurable `Authorization` header.
- Energy-based voice activity detection with configurable thresholds.


## Supported platforms

Unreal Engine targets supported by `SGAISpeechRecognizer`. This provider plugin has no platform-specific code.

## Dependencies

- Unreal Engine 5.6 (tested)
- The `SGAISpeechRecognizer` plugin and its public interfaces.
- An ASR HTTP endpoint that accepts the configured request format and returns JSON.

The `HttpASR` module depends on the `HTTP`, `Json`, `JsonUtilities`, and `SGAISpeechRecognizer` modules.

## Installation

Copy `plugin/SGAIHttpASR` into the project's `Plugins/` directory, then enable it in the `.uproject` file:

```json
{ "Name": "SGAIHttpASR", "Enabled": true }
```



## Configuration

Provider selection is read by the core plugin from `[SGAISpeechRecognizerProvider]`. Provider settings are read from `[HttpASR]`:

```ini
[SGAISpeechRecognizerProvider]
Module=HttpASR

[HttpASR]
Protocol=http
Host=127.0.0.1
Port=8888
Path=/transcribe
AudioFieldName=audio
AudioFileName=speech.wav
ResponseTextPath=text
EnableVAD=true
```

### HTTP settings

| Key | Type | Default | Description |
|---|---|---:|---|
| `Protocol` | string | - | URL scheme, normally `http` or `https`. |
| `Host` | string | - | ASR server hostname or IP address. |
| `Port` | integer | `0` | Port; `0` omits the port, and default ports 80/443 are also omitted. |
| `Path` | string | - | Endpoint path. |
| `AuthToken` | string | empty | Token sent in the `Authorization` header. |
| `AuthPrefix` | string | empty | Prefix before the token, such as `Bearer` or `Token`. |
| `RequestFormat` | string | multipart | `raw` or `RawBinary` selects a raw WAV body; other values select multipart. |
| `AudioFieldName` | string | - | Multipart field name. |
| `AudioFileName` | string | - | Multipart filename. |
| `ResponseTextPath` | string | - | Dot-separated JSON path. Numeric segments index arrays. |
| `TimeoutSeconds` | float | `10.0` | HTTP request timeout. |

Example raw WAV configuration:

```ini
[HttpASR]
Protocol=https
Host=api.example.com
Port=443
Path=/v1/transcribe
AuthToken=YOUR_TOKEN
AuthPrefix=Bearer
RequestFormat=raw
ResponseTextPath=text
```

The WAV is fixed at 16,000 Hz, one channel, and 16-bit PCM.

### VAD settings

| Key | Type | Default | Description |
|---|---|---:|---|
| `EnableVAD` | Boolean | `true` | Detect speech boundaries automatically. |
| `EnergyThreshold` | float | `0.02` | RMS energy threshold for speech. |
| `SpeechStartThreshold` | float | `0.15` s | Speech time required to confirm onset. |
| `SilenceTimeoutSeconds` | float | `1.2` s | Silence time required to end an utterance. |
| `PreSpeechBufferSeconds` | float | `0.3` s | Audio retained before speech onset. |

Set `EnableVAD=false` for push-to-talk behavior. Audio is buffered until `Stop()` is called, then one request is sent.
