# SGAI HTTP TTS Provider

An Unreal Engine runtime plugin that adds an HTTP text-to-speech provider to `SGAITextToSpeech`. It sends text as JSON to ElevenLabs or an OpenAI-compatible speech endpoint and delivers the returned audio to the core plugin.

[Features](#features) - [Supported platforms](#supported-platforms) - [Dependencies](#dependencies) - [Installation](#installation) - [Configuration](#configuration)

## Features

- HTTP and HTTPS POST requests.
- ElevenLabs and OpenAI-compatible speech APIs, including self-hosted servers such as Chatterbox.
- Configurable API key, voice, model, endpoint, and request timeout.
- Raw PCM audio delivery with WAV header removal for OpenAI-style responses.
- INI configuration with per-initialization overrides.

## Supported platforms

Unreal Engine targets supported by `SGAITextToSpeech`. This provider plugin has no platform-specific code.

The current core plugin overrides the configured provider with `VoiceAITTS` on Android. Using this HTTP provider on Android requires a core plugin version that honors the configured provider there.

## Dependencies

- Unreal Engine 5.6 (tested)
- The `SGAITextToSpeech` plugin and its public interfaces.
- An ElevenLabs API key or an OpenAI-compatible TTS endpoint that accepts JSON and returns audio.

The `SGAIHttpTTS` module depends on the `Core`, `CoreUObject`, `HTTP`, `Json`, and `SGAITextToSpeech` modules.

## Installation

Copy `plugin/SGAIHttpProviderTTS` into the project's `Plugins/` directory, then enable it in the `.uproject` file:

```json
{ "Name": "SGAIHttpTTS", "Enabled": true }
```

The plugin name is `SGAIHttpTTS`, as defined by `SGAIHttpTTS.uplugin`. Install the required `SGAITextToSpeech` plugin alongside it.

## Configuration

Provider selection is read by the core plugin from `[SGAITextToSpeechProvider]`. Provider settings are read from `[SGAIHttpTTS]`. Add these sections to the project's `Config/DefaultEngine.ini`:

```ini
[SGAITextToSpeechProvider]
Module=SGAIHttpTTS

[SGAIHttpTTS]
api_style=elevenlabs
api_key=YOUR_ELEVENLABS_KEY
voice_id=21m00Tcm4TlvDq8ikWAM
model_id=eleven_multilingual_v2
```

### HTTP settings

| Key | Type | Default | Description |
|---|---|---:|---|
| `api_style` | string | `elevenlabs` | `elevenlabs` or `openai`. |
| `api_base` | string | ElevenLabs base URL | `https://api.elevenlabs.io/v1` for ElevenLabs; required for OpenAI style unless assembled from URL parts. |
| `api_key` | string | `ELEVENLABS_API_KEY` environment variable | Sent as `xi-api-key` for ElevenLabs or a Bearer token for OpenAI style. Optional for servers that do not require authentication. |
| `voice_id` | string | `21m00Tcm4TlvDq8ikWAM` | ElevenLabs Rachel voice by default; set a voice supported by your server. |
| `model_id` | string | `eleven_multilingual_v2` | Model identifier; set a model supported by your server for OpenAI style. |
| `timeout_seconds` | integer | `30` | HTTP request timeout in seconds. |
| `api_scheme` | string | `http` | URL scheme used when assembling the base URL from parts. |
| `api_host` | string | empty | Hostname or IP address, including an optional port. |
| `api_path` | string | empty | Base path after the host, such as `v1`. |

Example self-hosted Chatterbox configuration:

```ini
[SGAIHttpTTS]
api_style=openai
api_scheme=http
api_host=127.0.0.1:8888
api_path=v1
model_id=chatterbox-turbo
voice_id=YOUR_VOICE
```

This sends requests to `http://127.0.0.1:8888/v1/audio/speech`. Replace the host, port, model, and voice with values supported by your server. For OpenAI's hosted API, use `api_scheme=https`, `api_host=api.openai.com`, `api_path=v1`, and your API key, model, and voice.

Use URL parts in INI to avoid full URLs being truncated at `//`. The provider assembles them when `api_base` is empty or ends with a bare scheme such as `http:`. A complete `api_base` can also be supplied through `AdditionalSettings`.

### Configuration precedence

Each key uses the first non-empty value from:

1. `FTTSConfigurationSettings::AdditionalSettings` (the Blueprint **Additional Settings** map).
2. The `[SGAIHttpTTS]` section in `DefaultEngine.ini`.
3. The built-in default, or `ELEVENLABS_API_KEY` for the API key.

Provider selection uses the INI section above. Audio encoding and sample rate are fields of `FTTSConfigurationSettings`, configured when initializing the engine.

### Audio settings

| Field | Type | Default | Description |
|---|---|---:|---|
| `AudioEncoding` | enum | `LINEAR16` | **Linear PCM 16-bit** is recommended for PCM playback. The provider also maps `MP3`, `OGG_OPUS`, and `MULAW` to server formats; endpoint support varies. |
| `SampleRate` | integer | `44100` | Sample rate in Hz. Must match the server output and playback configuration; use `24000` for the tested Chatterbox setup. |

With `LINEAR16`, ElevenLabs is asked for raw PCM at the configured rate. OpenAI-style endpoints are asked for `wav`; the provider locates the WAV data chunk and removes the preceding header before delivering audio.

Use matching sample rate and channel settings when playing the returned PCM. The provider does not resample audio. Compressed formats require a suitable runtime decoder.

Each `Speak` call delivers audio after the complete HTTP response arrives. Streaming is not implemented.
