# Snapdragon Game AI - LLM Pipelines - Genie LLM Provider

The Genie-SDK-backed provider for LLMPipelines. It supplies the `ILLMModel` / `ILLMModelContext` and `IEmbedder` native interfaces, turning a model folder plus a flat `string -> string` config map into a live Genie dialog (text generation) or Genie embedding instance.

Pass `"GenieLLMProvider"` as the `ProviderName` when calling `Initialize` on `ULLMModel` / `UEmbedder`.

Logging goes to the `LogGenieLLMProvider` UE category.

Vector databases are **not** provided here — `CreateVectorDB` logs a warning and returns `nullptr`. See [VectorDBProvider](../VectorDBProvider/README.md).

> **Quick setup:** requires the QAIRT plugin, and this module is only compiled when `LLMP_ENABLE_GENIE_PROVIDER=1` is set in your game's `Build.cs`. See [Prerequisites and build gating](#prerequisites-and-build-gating).

---

## Overview

### Supported Platforms

| Platform | Support |
|---|---|
| **Windows x64** | CPU and NPU acceleration |
| **Windows ARM64** | Emulated via ARM64X, CPU and NPU acceleration |
| **Android ARM64** | CPU and NPU acceleration on Snapdragon devices |

### Supported Backends

| Backend | Description | Platforms |
|---------|-------------|-----------|
| **CPU** | x64, ARM64 | Windows, Android |
| **HTP** | Hexagon Tensor Processor (NPU) | Snapdragon NPU enabled devices |

**Recommended/tested devices:** Snapdragon 8 Elite Gen 5 (mobile), Snapdragon X2 Elite (PC).

### Prerequisites and build gating

This provider requires the **QAIRT plugin** ([https://gitlab.qualcomm.com/acg/ai/qairt](https://gitlab.qualcomm.com/acg/ai/qairt), use the **main branch**), which supplies the Genie SDK headers, libraries and runtime binaries. Clone it alongside this plugin and follow its README to download the AI Runtime SDK (**1–3 GB** depending on version). After a successful setup, the QAIRT plugin's `ThirdParty/` directory will contain the Genie SDK headers and libraries required to build this provider. If you have a pre-downloaded QAIRT SDK archive, the QAIRT README also describes how to point the build at it.

**Adding it to your project:**

1. Clone QAIRT into `Plugins/QAIRT`, alongside `Plugins/LLMPipelines`, and follow its own README to install the AI Runtime SDK.
2. Enable it in your `.uproject`'s Plugins list: `{ "Name": "QAIRT", "Enabled": true }`.
3. Set the gating env var in your game module's `Build.cs`: `System.Environment.SetEnvironmentVariable("LLMP_ENABLE_GENIE_PROVIDER", "1");`

This provider is compiled as a dynamically loaded module declared by `LLMPipelines.Build.cs`, and is skipped entirely when either:

- the environment variable `LLMP_ENABLE_GENIE_PROVIDER` is not set to `1`, or
- no `QAIRT` plugin is found in the build.

An HTP (`QnnHtp`) model folder additionally requires an ARM64 host.

---

## Config keys

All keys are passed as strings in the same `TMap<FString, FString>` / `std::map<std::string, std::string>` that reaches `Initialize`. The authoritative list is `GenieLLMProvider/Public/GenieLLMProviderConstants.h`; the table below is derived from it plus the code that reads each key.

Keys are read at three points — model init, context init, and embedder init — and each reader ignores keys it does not use:

| Key | Read by | Purpose | Value format | If absent |
|-----|---------|---------|--------------|-----------|
| `model_folder` | model, embedder | Folder containing `genie_config.json` (and `tokenizer_config.json` for an LLM) | Path; relative paths are resolved against the process-wide local path root (`resolveLocalPath`) | **Required** — init fails with `Invalid model config provided` / `model_folder config missing` |
| `model_family` | model | Selects the tool-call start/end markers stripped from the token stream | Exactly `qwen` or `llama` | Falls back to `qwen` (`DEFAULT_MODEL_FAMILY`). An unrecognized value is logged as an invalid optional config value and also falls back |
| `log_level` | model, context, embedder | Genie SDK log verbosity | One of `verbose`, `info`, `warn`, `error` (lowercase, exact) | No Genie logger is bound at all (`Skipping Genie log setup`). An unrecognized value behaves the same |
| `disable_engine_sharing` | model | Forces each model context to load its own copy of the weights instead of sharing one Genie engine | `true` (case-insensitive) | Engine sharing is set up (see [Engine sharing](#engine-sharing)) |
| `lora_adapter_name` | context | LoRA adapter applied to the `primary` engine role after the dialog is created | Adapter name string, as known to Genie | No LoRA setup is attempted |
| `lora_strength_map_json` | context | Per-alpha LoRA strengths | A **JSON object** mapping alpha name to strength, e.g. `{"alpha.0": 0.8, "alpha.1": "0.5"}` — values may be numbers or numeric strings. **All-or-nothing:** one unparseable value (or malformed JSON) discards the whole map | Adapter is applied with its own strengths; `Skipping LoRA strength setting` is logged. Also ignored entirely if `lora_adapter_name` is unset |
| `sampler_temp` | context | Overrides `/dialog/sampler/temp` | float | Config value left as-is |
| `sampler_top_k` | context | Overrides `/dialog/sampler/top-k` | unsigned int | Config value left as-is |
| `sampler_top_p` | context | Overrides `/dialog/sampler/top-p` | float | Config value left as-is |
| `sampler_seed` | context | Overrides `/dialog/sampler/seed` | unsigned int | **Non-obvious:** if *any other* sampler override is given but no seed, a pre-existing `seed` in `genie_config.json` is **removed** (with a warning) so that output is non-deterministic. If no sampler override at all is given, the whole override pass is skipped and an existing seed survives |
| `profile_file_name` | context, embedder | Destination for the Genie profile JSON, written when the instance is torn down | Path; relative paths resolved via `resolveLocalPath` | No profiler is created (`Skipping Genie profile setup`) |

Notes:

- **Model keys are inherited by contexts, and win on conflict.** `GenieLLMModel::CreateContext` starts from the model's config map and `insert`s the per-context entries, so a key already present at model level is *not* overwritten by the context-level value.
- **Logger, profiler and LoRA failures are non-fatal.** The instance proceeds degraded (logging/profiling/LoRA disabled) and only config creation or dialog/embedding creation failures abort the build.

---

## Required model files

Filenames are **exact and case-sensitive**:

| File | Required for | Purpose |
|------|--------------|---------|
| `genie_config.json` | LLM model **and** embedder | The Genie dialog/embedding config, handed to Genie as a JSON string after the provider rewrites it |
| `tokenizer_config.json` | LLM model only | Source of the Jinja2 chat template (and optional BOS/EOS tokens) |

Additionally, every file referenced from `genie_config.json` must exist. *Relative paths inside it are resolved against that file's own directory*.

Model packages, verbatim example configs and acquisition pathways are in [MODELS.md](./MODELS.md).

---

## Supported Models

See **[MODELS.md](./MODELS.md)** — kept as a separate document because the model list changes on a different cadence from this provider's configuration surface.

---

## Engine sharing

With engine sharing on (the default), one set of model weights is shared across every context created
from a `GenieLLMModel`. **Known limitation:** sporadic init-time failures/crashes have been observed with
shared-engine on HTP backends — if you hit this, set `disable_engine_sharing` to `true` so each context
loads and uses its own copy of the weights.

---

## Concurrency

This provider does not queue overlapping calls on the same model or conversation context. An
overlapping call is rejected immediately with a logged error rather than waiting its turn, so you will
see a fast, visible failure rather than a stall or corrupted state. `Abort` is the one exception — it is
always safe to call while another operation is in flight, and it blocks only until that operation has
actually stopped.

---

## Prompt formatting and KV-cache behaviour

Prompts are rendered from the chat template in `tokenizer_config.json` (see [PromptFormatter
submodule](#promptformatter-submodule)) — required files and content are covered under [Required model
files](#required-model-files). Saved context state (`Save`/`Load`) is a folder, not a file.

---

## PromptFormatter submodule

`PromptFormatter/` is a small sibling module that isolates [minja](ThirdParty/minja/README.md) (Jinja2
chat templates) behind an exception-free, RTTI-free facade, so `GenieLLMProvider` itself stays compiled
without exceptions or RTTI.

---

## Embedder

`GenieEmbedder` wraps a Genie embedding instance. It reads `model_folder`, `log_level` and `profile_file_name` only, and loads `genie_config.json` from the model folder — the same filename as the LLM path, distinguished by its embedding-shaped contents.

`Generate(input, bNormalize)` L2-normalizes the returned vector by default; the code notes this is what converts the vector DB's dot-product similarity into cosine similarity, i.e. the normalization default exists to suit [VectorDBProvider](../VectorDBProvider/README.md).

---

## Related

- [VectorDBProvider](../VectorDBProvider/README.md) — the `IVectorDB` provider; this provider does not supply vector DBs.
- [`../ThirdParty/rag-database-utility/`](../ThirdParty/rag-database-utility/README.md) — standalone CLI tool that builds and queries RAG vector-DB indexes using this provider's `GenieEmbedder` together with VectorDBProvider's stores.
- [Plugin README](../../README.md) — installation, QAIRT setup, Blueprint/C++ quick start.
- [MODELS.md](./MODELS.md) — supported models, required files per package, acquisition pathways.
