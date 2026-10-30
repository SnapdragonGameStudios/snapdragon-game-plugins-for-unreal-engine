# Snapdragon Game AI - LLM Pipelines

<div align="center">

![Version](https://img.shields.io/badge/version-1.0.0-blue.svg)
![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.6-informational.svg)
![Platform](https://img.shields.io/badge/platform-Win%20x64%20%7C%20Win%20ARM64%20%7C%20Android-lightgrey.svg)
![License](https://img.shields.io/badge/license-BSD--3--Clause-green.svg)
![Qualcomm](https://img.shields.io/badge/Qualcomm-Snapdragon%20GameAI-red.svg)
![NPU](https://img.shields.io/badge/NPU-Accelerated-orange.svg)

**Hardware Accelerated LLM Inference for Unreal Engine**

Powered by Qualcomm's Genie SDK with NPU-accelerated models on Snapdragon platforms

[Overview](#overview) • [Providers](#providers) • [Installation](#installation) • [Getting Started](GETTING_STARTED.md)

</div>

---

## Table of Contents

- [Overview](#overview)
- [Providers](#providers)
- [Installation](#installation)
- [Quick Start](#quick-start)
- [API Reference](#api-reference)
- [Other Features](#other-features)
- [Important Notes](#important-notes)
- [Architecture](#architecture)
- [Getting Help](#getting-help)
- [Contributors](#contributors)
- [License](#license)

---

## Overview

LLMPipelines is a **provider-agnostic framework** for conversational AI in Unreal Engine: a small set of native interfaces separate the Blueprint/C++ API from whatever backend actually runs inference, so swapping or adding a provider doesn't touch calling code — see [Architecture](#architecture) for the layering. [GenieLLMProvider](#providers), covered below, is the first provider included, adding hardware-accelerated inference via Qualcomm's Genie SDK.

**Leveraging Snapdragon On-Device AI**: On Snapdragon-powered devices, the Genie SDK takes full advantage of the Neural Processing Unit (NPU) to deliver hardware-accelerated LLM inference with exceptional performance and power efficiency. This enables truly on-device AI experiences with enhanced privacy, reduced latency, and offline capability.

### Key Highlights
- ⚡ **NPU-Accelerated**: Hardware acceleration on Snapdragon platforms for optimal performance
- 🔋 **Power Efficient**: NPU offloading reduces CPU/GPU load and extends battery life
- 🌐 **Cross-Platform**: Native support for Windows (x64, ARM64) and Android
- 🧠 **Multiple Model Support**: Compatible with various LLM models, plus text embedding models for retrieval
- 📱 **Blueprint & C++**: Full support for both Blueprint and C++ workflows

### Capabilities

- **Conversation Engine**: Multi-turn conversations with system prompts, context management, and conversation history
- **Tool Calling**: Function calling capabilities enabling LLMs to trigger actions and retrieve information
- **Streaming Responses**: Token-by-token generation with real-time callbacks for responsive UX
- **Blueprint Integration**: Full Blueprint support with delegate-based event system
- **C++ API**: Complete C++ interface for advanced integration scenarios
- **Embeddings**: `UEmbedder` generates text embeddings via the Genie provider, with optional L2 normalisation
- **Vector Search (RAG)**: `UVectorDB` performs similarity search over a prebuilt index — see the [VectorDBProvider README](Source/VectorDBProvider/README.md)

### Supported Platforms

Windows x64, Windows ARM64, Android ARM64.

---

## Providers

### GenieLLMProvider

On-device LLM inference and text embeddings via Qualcomm's Genie SDK, NPU-accelerated on Snapdragon platforms. Opt-in: compiled only when the `LLMP_ENABLE_GENIE_PROVIDER` environment variable is set to `1` at build time. Requires the **QAIRT plugin** — see the [GenieLLMProvider README](Source/GenieLLMProvider/README.md#prerequisites-and-build-gating) for the SDK, repository and setup details. Required model files and acquisition pathways are listed in [MODELS.md](Source/GenieLLMProvider/MODELS.md).

### VectorDBProvider

Vector search for RAG — see the [VectorDBProvider README](Source/VectorDBProvider/README.md). Opt-in: compiled only when the `LLMP_ENABLE_VECTORDB_PROVIDER` environment variable is set to `1` at build time. Databases are built by the vendored **RAG DB Utility**, a standalone CLI tool — see its [README](Source/VectorDBProvider/ThirdParty/rag-database-utility/README.md) for prerequisites and usage.

---

## Installation

Developed with **Unreal Engine 5.6**.

### Plugin Setup

> **C++ project required.** LLMPipelines and QAIRT are C++ plugins that must be compiled before use. Blueprint-only projects must be converted first: open the project in Unreal Editor, use **File → New C++ Class → None (Empty C++) → Create Class** (any name) to add a minimal game module, then proceed with the steps below.

Clone this plugin **recursively** into your project's `Plugins` directory:

```
YourProject/
└── Plugins/
    └── LLMPipelines/
```

If using the **Genie LLM Provider** (for Qualcomm Genie SDK / NPU acceleration), also clone the QAIRT plugin alongside LLMPipelines — see the [GenieLLMProvider README](Source/GenieLLMProvider/README.md#prerequisites-and-build-gating) for the repository link, SDK size, and setup steps.

From inside the LLMPipelines plugin folder, run:

```powershell
.\add-to-project.ps1 -ProjectPath "C:\YourGame"
```

This creates the `Plugins/LLMPipelines` junction (or detects that the plugin's already in place, if you cloned it directly as above), validates your project, and prints the exact remaining manual steps — it does **not** install the QAIRT SDK and does **not** patch your `.uproject`; those stay manual, and the script tells you precisely what to add.

---

## Quick Start

C++ usage follows a two-phase pattern: create & initialize a `ULLMModel`, then create & initialize a `UConversationEngine` on top of it once the model is ready, then `SendMessage`.

```cpp
Model = NewObject<ULLMModel>(this);

TMap<FString, FString> ModelConfig;
ModelConfig.Add(TEXT("model_folder"), TEXT("C:/Models/Qwen3-4B-Instruct-2507/"));

Model->Initialize(ModelConfig, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess)
{
    if (!bSuccess) { return; }
    Engine = NewObject<UConversationEngine>(this);
    Engine->Initialize(Config, OnEngineComplete);   // Config.Model = Model;
}));
```

See [GETTING_STARTED.md](GETTING_STARTED.md) for the full Chat, Tool calls, and RAG walkthroughs, including Blueprint-equivalent steps for tool registry setup.

Logging goes to the `LogLLMPipelines` UE category.

### Blueprint Usage

The sample project's `BPC_LLM_Chat` component provides a reference Blueprint implementation of the complete LLM workflow.

The initialization sequence follows the same two-phase pattern as C++: load `ULLMModel` first, then initialize `UConversationEngine` with the model and a system prompt once the model's `On Complete` event fires. In Blueprint, delegate callbacks bind directly in the event graph — no separate `UFUNCTION` declarations are required, unlike C++.

For tool calling, the executor is any `UObject` with `tool_`-prefixed functions; assign it alongside a `ULLMToolRegistryAsset` in the engine config before calling `Initialize`.

For a full visual walkthrough, see the sample project's own README.

---

## API Reference

All four classes below share the Blueprint/native delegate-pair pattern (every async method has a `FOn...` Blueprint overload and an `...Native` C++ overload) and the `ConfigSectionName` property for ini-based config merging — see [Other Features](#other-features).

### `ULLMModel`

| Method | Signature | Notes |
|---|---|---|
| `Initialize` | `(Config, OnComplete, ProviderName = "GenieLLMProvider")` | Async; loads the provider module and creates the native model on a background thread |
| `Destroy` | `(OnComplete)` | Releases the native model; `Initialize` must be called again before reuse |
| `IsInitialized` | `() -> bool` | Pure |

### `UConversationEngine`

`FConversationEngineConfig` (passed to `Initialize`; snapshotted, so later edits to the caller's struct have no effect):

| Field | Purpose |
|---|---|
| `SystemPrompt` | Injected as the first system message |
| `ModelContextConfig` | Provider-specific keys forwarded to the model context |
| `Model` | The `ULLMModel` to run inference on |
| `ToolRegistry` / `ToolExecutor` | See [Tool Registry Asset](#tool-registry-asset) |
| `AutosavePath` | Folder caching prefilled state across `Initialize`/`Reset` (see below); empty disables autosave entirely |
| `bPrefillOnReset` | Whether `Reset` re-prefills on a cache miss; `Initialize` always does, regardless of this flag |

**Prefill** is a one-time warmup query against the LLM (composed of the system prompt, tool definitions, etc.) so that fixed setup cost is paid once instead of on every `SendMessage`. **Autosave** persists that warmup's result to `AutosavePath` so a later `Initialize`/`Reset` can reload it instead of re-running the warmup.

| Method | Signature | Notes |
|---|---|---|
| `Initialize` | `(FConversationEngineConfig Config, OnComplete)` | `ToolExecutor` defaults to `GetOuter()` if unset; loads `AutosavePath` if present, otherwise prefills (and writes `AutosavePath` if set) |
| `SendMessage` | `(UserMessage, OnToken, OnResponseComplete)` | At most one tool-call round is serviced per call |
| `Destroy` | `(OnComplete)` | Releases engine + context |
| `Save` | `(FolderPath, OnComplete)` | Writes conversation history + context state to a folder; relative paths resolve against the persistent download dir |
| `Load` | `(FolderPath, OnComplete)` | Restores conversation history + context state from a folder; relative paths resolve against the persistent download dir |
| `Reset` | `(OnComplete)` | Clears history; repeats `Initialize`'s autosave-or-prefill cycle, but only prefills on a cache miss if `bPrefillOnReset` is set; does not reinitialize the model |
| `ResetSync` | `()` | Synchronous cold variant of `Reset`: clears history, skips the autosave/prefill cycle entirely; must not run while `SendMessage` is in flight |
| `Abort` | `(OnComplete)` | No-op if idle; the one entry point safe to call cross-thread mid-inference |

### `UEmbedder`

| Method | Signature | Notes |
|---|---|---|
| `Initialize` | `(Config, OnComplete, ProviderName = "GenieLLMProvider")` | |
| `Generate` | `(Text, bNormalize, OnComplete) -> embedding array` | `bNormalize=true` required for cosine-similarity queries against `UVectorDB` |
| `Destroy` | `(OnComplete)` | |
| `IsInitialized` | `() -> bool` | Pure |

### `UVectorDB`

| Method | Signature | Notes |
|---|---|---|
| `Initialize` | `(Config, OnComplete, ProviderName = "VectorDBProvider")` | |
| `Query` | `(Embedding, Count, OnComplete) -> results` | `Count` must be positive; a query that ran but matched nothing reports `true` with an empty array |
| `Destroy` | `(OnComplete)` | |
| `IsInitialized` | `() -> bool` | Pure |

### Tool Registry Asset

Tools are authored as a `ULLMToolRegistryAsset` data asset rather than through a method on one of the four classes above: create one in the Content Browser, set **ExecutorClass** to the Blueprint or C++ class whose UFUNCTIONs will serve as tools, click **Populate Registry** to pick up UFUNCTIONs prefixed with `ToolPrefix` (default `tool_`), fill in **Description** and **ArgDescriptions** per entry, then **Preview Tool Definitions** to inspect the generated JSON schema. See [GETTING_STARTED.md](GETTING_STARTED.md#tool-calls) for a full example.

---

## Other Features

### Configuration

All four Blueprint classes take a flat `TMap<FString, FString>` config with provider-defined keys, compared by exact string literal.

`ULLMModel`, `UEmbedder` and `UVectorDB` do a **two-tier merge** at `Initialize` time: the provider-named `Engine.ini` section (e.g. `[GenieLLMProvider]`) is applied first, then the instance's own `ConfigSectionName` section, which wins on conflict. A `_provider` key in either section can redirect which provider module loads.

`UConversationEngine` is the odd one out: it has **no provider tier** — it reads only its own `ConfigSectionName` section — and additionally honours `_system_prompt`, `_autosave_path` and `_prefill_on_reset` as overrides for the matching `FConversationEngineConfig` fields (see [`UConversationEngine`](#uconversationengine)), **in non-shipping builds only**.

```ini
[GenieLLMProvider]
model_folder=models/cpu/qwen3-4b-instruct-2507

[my_station]
sampler_temp=0.8
```

See the sample project for a complete multi-station example covering all three config layers and precedence.

### Path resolution

Relative `Save`/`Load` paths (and paths provided in configs) resolve against `FPaths::ProjectPersistentDownloadDir()`; absolute paths pass through unchanged. This makes the same path string work on every platform.

---

## Important Notes

### Threading and concurrency

- Native calls (`ILLMModelContext::Query`, `FConversationEngineNative::SendMessage`, etc.) are blocking, and they invoke their callbacks synchronously on whichever thread called them. Anything downstream of a callback must marshal to the game thread itself before touching UObjects.
- The core does not serialize or queue overlapping calls on an engine — each provider is free to handle concurrency as it sees fit (reject, queue, or serve concurrently). In practice, issue one operation (`SendMessage` / `Reset` / `Save` / `Load`) at a time per engine.
- `Abort` is the one entry point safe to call cross-thread while another operation is in flight.

### Streaming terminal states

`ELLMSentenceCode` marks position in the token stream: `Begin`, `Continue`, `End`, `Complete`, `Abort`. **`End`, `Complete` and `Abort` are all terminal.** `Complete` means the entire response arrived as a single payload rather than streamed. A consumer that treats only `End` as the end of a response will never terminate on a non-streamed response or an aborted one.

### Tool-calling constraints

- At most one output parameter, and it must be `FString`.
- Every input parameter is emitted as JSON-Schema `required` — optional tool arguments are not expressible.
- One tool round per `SendMessage`: a tool call in the second LLM response is not dispatched.
- Multiple simultaneous tool calls in one response are executed, but without per-call ID correlation between calls and results — not recommended for multi-call responses.

### Lifetime

- `ULLMModel` must outlive any `UConversationEngine` built on it — the engine holds a raw, non-owning pointer, and nothing enforces this beyond the contract stated here.
- The tool executor is held as a weak pointer; if it is destroyed mid-inference, dispatch logs an error rather than keeping the object alive.

### ⚠️ Android: Allocator Mismatch (MTE) Crashes

On Android devices with Memory Tagging Extension (MTE) enabled, allocator mismatch crashes can occur. The plugin uses standard C++ types that rely on the ANSI allocator, which conflicts with UE's default Android allocator. Symptoms include pointer tag truncation or `FMallocBinned` errors at runtime.

**Fix** — add the following to your game's `.Target.cs`:

```csharp
if (Target.Platform == UnrealTargetPlatform.Android)
{
    // Force ANSI allocator to prevent MTE-related allocator mismatch crashes.
    bOverrideBuildEnvironment = true;
    StaticAllocator = StaticAllocatorType.Ansi;
}
```

See this repo's sample project (`LLMPipelinesSample.Target.cs`) for a worked example.

---

## Architecture

### Module Structure

The LLMPipelines plugin consists of three main modules:

| Module | Description | Dependencies |
|--------|-------------|--------------|
| **LLMPipelines** | Core framework providing Blueprint wrappers, native interfaces, and conversation management | — |
| **[GenieLLMProvider](Source/GenieLLMProvider/README.md)** | Genie SDK integration for LLM inference and text embeddings | LLMPipelines, QAIRT (Genie SDK) |
| **[VectorDBProvider](Source/VectorDBProvider/README.md)** | Vector search for RAG | LLMPipelines |

`VectorDBProvider` is opt-in: it is compiled only when the `LLMP_ENABLE_VECTORDB_PROVIDER=1` environment variable
is set at build time. A provider that is not compiled in simply resolves to null at runtime, so the
plugin builds and runs with any subset of providers.

### Component Diagram

```
┌─────────────────────────────────────────────────────────┐
│                    Blueprint Layer                      │
│   ULLMModel │ UConversationEngine │ UEmbedder │ UVectorDB │
└──────────────────────────┬──────────────────────────────┘
                           │
┌──────────────────────────▼──────────────────────────────┐
│                  LLMPipelines Core                      │
│  Native Interfaces │ Conversation Logic │ Types         │
└────────┬───────────────────────┬────────────────────────┘
         │                       │
┌────────▼──────────┐  ┌─────────▼─────────┐
│ GenieLLMProvider  │  │ VectorDBProvider  │
│ • LLM Inference   │  │ • Vector Search   │
│ • Embeddings      │  └───────────────────┘
└────────┬──────────┘
         │
┌────────▼──────────────────────┐
│  QAIRT Plugin (Genie SDK)     │
│ • Model Execution             │
│ • NPU Acceleration            │
└───────────────────────────────┘
```

---

## Getting Help

For additional support:
- Check the [Qualcomm Developer Network](https://developer.qualcomm.com/)
- Review [Genie SDK documentation](https://www.qualcomm.com/developer/software/gen-ai-inference-extensions)
- Explore [AI Hub tutorials](https://github.com/qualcomm/ai-hub-apps/tree/main/tutorials)

---

## Contributors

See [CONTRIBUTORS.md](./CONTRIBUTORS.md) for details about the contributors to this plugin.

---

## License
Check out the [LICENSE](https://github.com/SnapdragonGameStudios/snapdragon-game-plugins-for-unreal-engine/blob/main/LICENSE) for more details.
