# SGAI HTTP LLM Provider

An Unreal Engine runtime plugin that adds an HTTP language model provider to `LLMPipelines`. It sends conversation messages as JSON to an OpenAI-compatible chat completions endpoint and delivers generated text through streaming or complete responses.

[Features](#features) - [Supported platforms](#supported-platforms) - [Dependencies](#dependencies) - [Installation](#installation) - [Configuration](#configuration)

## Features

- HTTP and HTTPS POST requests to chat completions endpoints.
- Server-sent events (SSE) streaming and non-streaming JSON responses.
- Configurable Bearer authentication, model, and generation settings.
- Tool definition conversion and tool-call history reconstruction.
- INI configuration and model/context configuration maps.

## Supported platforms

Unreal Engine targets supported by `LLMPipelines`, currently Win64 and Android. This provider plugin has no platform-specific code or external native SDK dependencies.

## Dependencies

- Unreal Engine 5.6 (tested)
- The `LLMPipelines` plugin and its public interfaces.
- An OpenAI-compatible chat completions endpoint, such as Ollama, Groq, vLLM, or LM Studio, with a model available to serve requests.
- An API key if required by the endpoint.

The `HttpLLMProvider` module depends on the `Core`, `CoreUObject`, `HTTP`, `Json`, `JsonUtilities`, and `LLMPipelines` modules.

## Installation

Copy `plugin/SGAIHttpProviderLLM` into the project's `Plugins/` directory, then enable it in the `.uproject` file:

```json
{ "Name": "SGAIHttpProviderLLM", "Enabled": true }
```

Install the required `LLMPipelines` plugin alongside it.

## Configuration

Select `HttpLLMProvider` through the **Provider Name** argument of `ULLMModel::Initialize`. In the current C++ API, the argument order is `Initialize(Config, OnComplete, ProviderName)`. Provider settings are read from `[HttpLLMProvider]` in the project's `Config/DefaultEngine.ini`:

```ini
[HttpLLMProvider]
api_scheme=http
api_host=127.0.0.1
api_port=11434
api_path=/v1
model=qwen2.5:3b
streaming=true
```

This example sends requests to `http://127.0.0.1:11434/v1/chat/completions`. The Ollama server must be running with the model installed, for example using `ollama pull qwen2.5:3b`.

### HTTP settings

| Key | Type | Default | Description |
|---|---|---:|---|
| `api_base` | string | empty | Full base URL. Required unless assembled from URL parts; the provider appends `/chat/completions`. |
| `api_scheme` | string | `https` | URL scheme used when assembling the base URL, normally `http` or `https`. |
| `api_host` | string | empty | Server hostname or IP address. Required when using URL parts. |
| `api_port` | string | empty | Optional port. Empty omits the explicit port and uses the scheme's default. |
| `api_path` | string | empty | Base path, such as `/v1` or `/openai/v1`. A leading slash is added if needed. |
| `api_key` | string | environment fallback | Token sent as `Authorization: Bearer <token>`. Optional for endpoints that do not require authentication. |
| `model` | string | empty | Required model identifier supported by the server. |
| `timeout_seconds` | integer | `30` | HTTP request timeout in seconds. |

Example cloud configuration:

```ini
[HttpLLMProvider]
api_scheme=https
api_host=api.groq.com
api_path=/openai/v1
api_key=YOUR_API_KEY
model=llama-3.1-8b-instant
```

Use URL parts in INI to avoid full URLs being truncated at `//`. A complete `api_base` can be supplied through the model configuration map. It takes precedence over URL parts; the provider assembles those parts only when `api_base` is empty or ends with a bare scheme such as `https:`.

### Generation settings

| Key | Type | Default | Description |
|---|---|---:|---|
| `max_tokens` | integer | `1024` | Maximum number of tokens requested from the server. |
| `temperature` | float | `0.7` | Sampling temperature. Supported values depend on the endpoint and model. |
| `streaming` | Boolean | `true` | `true` or `1` enables SSE streaming; other non-empty values disable it. |

Set `streaming=false` to receive the complete response after the request finishes. Requests containing tool definitions automatically disable streaming for compatibility with servers that do not return complete tool names in streamed responses.

### Configuration precedence

Configuration values are strings in the Blueprint/C++ `TMap<FString, FString>`, including numeric and Boolean settings.

The current `LLMPipelines` core applies its provider-named INI section and then the model's `ConfigSectionName` section over the initialization map. An INI `_provider` key can also redirect provider selection.

The HTTP provider then loads `[HttpLLMProvider]` as defaults and overlays the configuration received from the core. If `api_key` is absent or empty, it checks `OPENAI_API_KEY`, then `GEMINI_API_KEY`. Omitted generation settings use the defaults above.

Context configuration, supplied through `FConversationEngineConfig::ModelContextConfig`, overrides the resolved model configuration when a context is created. Supply a complete `api_base` to override the endpoint at this stage; URL-part assembly occurs during model creation.

### Tool calling and context support

Tool calling requires support from both the endpoint and the selected model. The provider converts LLMPipelines tool schemas into function definitions and reconstructs assistant tool calls and matching `tool_call_id` values in conversation history.

The provider supports chat generation. Embedding and vector database creation return no implementation, and context `Save`/`Load` are unsupported.
