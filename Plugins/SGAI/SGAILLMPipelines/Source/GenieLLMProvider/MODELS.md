# Snapdragon Game AI - LLM Pipelines - Genie LLM Provider - Supported Models

This document covers model acquisition and configuration for the **Genie LLM Provider** in LLMPipelines.

## Supported Models

| Model | Backends | AI Hub | Tool Calling | Notes |
|-------|----------|--------|--------------|-------|
| Qwen3-4B-Instruct-2507 | NPU, CPU | [Direct download](https://aihub.qualcomm.com/mobile/models/qwen3_4b_instruct_2507) | Yes ¹ | Recommended starter (model recommendation under review pending model-sweep results — treat as provisional) |
| Qwen2.5-7B-Instruct | NPU, CPU | — | Yes ¹ | NPU requires Linux conversion workflow |
| Qwen2.5-3B-Instruct | NPU, CPU | — | Yes ¹ | NPU requires Linux conversion workflow |
| Qwen2.5-1.5B-Instruct | NPU, CPU | — | Yes ¹ | NPU requires Linux conversion workflow |

*¹ Set `model_family` in model config — see [Tool Call Marker Configuration](#tool-call-marker-configuration).*

---

## LLM Model Support Matrix

Results from a compatibility sweep (`LLMPipelinesSample.Automation.ModelCompatSweep.*`) across every
backend/platform combination for 9 models. "Chat" reflects a plain multi-turn conversation; "Tool
calling" reflects two separate runs that additionally exercise tool calling (`EngineerOnly`, a single
tool-calling exchange, and `BothSequenced`, chat followed by tool calling in the same process) — both
are shown where they disagree.

| Model | Family | Backend / Platform | Chat | Tool calling | Notes |
|---|---|---|---|---|---|
| falcon3-7b-instruct | Falcon | CPU / Win64 | Pass | Fail | Tool call is syntactically valid JSON but wrapped in literal `<tool_call>[ {...} ]</tool_call>` tags with an `"arguments"` key; extractor never recognizes it as a call. |
| falcon3-7b-instruct | Falcon | CPU / WinARM64 | Pass | Fail | Same `<tool_call>[...]</tool_call>` wrapping issue as Win64. |
| falcon3-7b-instruct | Falcon | CPU / Android | Pass | Fail | Same `<tool_call>[...]</tool_call>` wrapping issue. |
| falcon3-7b-instruct | Falcon | NPU / WinARM64 | Pass | Fail | Same `<tool_call>[...]</tool_call>` wrapping issue. |
| falcon3-7b-instruct | Falcon | NPU / Android | Pass | Fail | Same `<tool_call>[...]</tool_call>` wrapping issue. |
| llama-v3.1-8b-instruct | Llama | CPU / Win64 | Pass | Fail | Both tool-call turns time out (360s) with no call ever produced. `stripRaiseExceptionCalls()` trips routinely (template safety net, not a failure). |
| llama-v3.1-8b-instruct | Llama | CPU / WinARM64 | Pass | Fail | Same 360s timeout pattern as Win64. |
| llama-v3.1-8b-instruct | Llama | CPU / Android | Pass | Fail | Model echoes the tool's JSON schema text back verbatim instead of calling it. |
| llama-v3.1-8b-instruct | Llama | NPU / WinARM64 | Pass | Fail | Schema-echo signature, same as CPU/Android. |
| llama-v3.1-8b-instruct | Llama | NPU / Android | Pass | Fail (EngineerOnly) / **Did not complete** (BothSequenced) | `BothSequenced` crashes mid-run with no completion line — NPU concurrent-double-dialog-load instability (see below), not a model defect; `EngineerOnly` (fail, schema echo) and Chat (pass) on this platform remain independently valid. |
| llama-v3.2-1b-instruct | Llama | CPU / Win64 | Pass | Fail | Tool-call response is corrupted/over-escaped schema-text fragments, not a valid call. |
| llama-v3.2-1b-instruct | Llama | CPU / WinARM64 | Pass | Fail | Same corrupted-schema-fragment pattern as Win64. |
| llama-v3.2-1b-instruct | Llama | CPU / Android | Pass | Fail | Echoes the tool's JSON schema verbatim instead. |
| llama-v3.2-1b-instruct | Llama | NPU / WinARM64 | Pass | Fail | Same corrupted-schema-fragment pattern. |
| llama-v3.2-1b-instruct | Llama | NPU / Android | Pass | Fail | Chat output is notably garbled/incoherent on this combo specifically (harness still reports Pass since a response was returned). Tool calling fails via the corrupted-schema-fragment pattern. |
| phi-3.5-mini-instruct | Phi | CPU / Win64 | Pass | Fail | Chat passes the harness, but generated text is missing spaces between words/punctuation (formatting bug). Tool calling: model never attempts a call, answers in prose instead. |
| phi-3.5-mini-instruct | Phi | CPU / WinARM64 | Pass | Fail | Same no-space formatting bug; same prose-instead-of-tool-call failure. |
| phi-3.5-mini-instruct | Phi | CPU / Android | Pass | Fail | Same no-space formatting bug; same prose-instead-of-tool-call failure. |
| phi-3.5-mini-instruct | Phi | NPU / WinARM64 | Pass | Fail | Chat text is normally spaced here (no-space bug is CPU-only for this model). Same prose-instead-of-tool-call failure. |
| phi-3.5-mini-instruct | Phi | NPU / Android | Pass | Fail | Chat text normally spaced. Same prose-instead-of-tool-call failure. |
| qwen3-0.6b | Qwen | CPU / Win64 | Pass | Fail | Chat output is rambling/low-coherence. Model reasons correctly inside a `<think>...</think>` block and emits a correct tool-call JSON right after it, but the extractor never looks past the `<think>` preamble to find it. |
| qwen3-0.6b | Qwen | CPU / WinARM64 | Pass | Fail | Same rambling chat output; same post-`<think>` tool-call failure. |
| qwen3-0.6b | Qwen | CPU / Android | **Fail** | Fail | Chat fails: `ResponseComplete` times out at 180s on this platform specifically. Tool calling fails via the same post-`<think>` pattern. |
| qwen3-0.6b | Qwen | NPU / WinARM64 | Pass | Fail | Rambling chat output. Same post-`<think>` tool-call failure. |
| qwen3-0.6b | Qwen | NPU / Android | Pass | Fail | Rambling chat output. Same post-`<think>` tool-call failure. |
| qwen3-1.7b | Qwen | CPU / Win64 | Pass | Fail | Verbose but coherent chat output. Same post-`<think>` tool-call failure as qwen3-0.6b. |
| qwen3-1.7b | Qwen | CPU / WinARM64 | Pass | Fail | Same pattern. |
| qwen3-1.7b | Qwen | CPU / Android | Pass | Fail | Same pattern. |
| qwen3-1.7b | Qwen | NPU / WinARM64 | Pass | Fail | Same pattern. |
| qwen3-1.7b | Qwen | NPU / Android | Pass | Fail | Same pattern. |
| qwen3-4b | Qwen | CPU / Win64 | Pass | Fail | Coherent chat output. Same post-`<think>` tool-call failure. |
| qwen3-4b | Qwen | CPU / WinARM64 | Pass | Fail | Same pattern. |
| qwen3-4b | Qwen | CPU / Android | Pass | Fail | Same pattern. |
| qwen3-4b | Qwen | NPU / WinARM64 | Pass | Fail | `EngineerOnly` fails via the standard post-`<think>` pattern; `BothSequenced` additionally shows the second dialog failing to `Initialize` under concurrent NPU load, which does not change the verdict. |
| qwen3-4b | Qwen | NPU / Android | Pass | Fail (EngineerOnly) / **Did not complete** (BothSequenced) | `BothSequenced` crashes mid-run — NPU concurrent-double-dialog-load instability (see below). `EngineerOnly` (fail, post-`<think>` pattern) and Chat (pass) remain independently valid. |
| qwen3-4b-instruct-2507 | Qwen | CPU / Win64 | Pass | Pass | Non-"thinking" variant: no `<think>` preamble, so the tool-call JSON is recognized and executed correctly. |
| qwen3-4b-instruct-2507 | Qwen | CPU / WinARM64 | Pass | Pass | Same clean pass. |
| qwen3-4b-instruct-2507 | Qwen | CPU / Android | Pass | Pass | Same clean pass. |
| qwen3-4b-instruct-2507 | Qwen | NPU / WinARM64 | Pass | Pass (EngineerOnly) / Fail (BothSequenced) | `EngineerOnly` alone passes cleanly. In `BothSequenced`, the second dialog fails `Initialize` under concurrent NPU load — contention, not a template defect. |
| qwen3-4b-instruct-2507 | Qwen | NPU / Android | Pass | Pass (EngineerOnly) / **Did not complete** (BothSequenced) | `EngineerOnly` alone passes cleanly (real tool execution verified). `BothSequenced` crashes mid-run — NPU concurrent-double-dialog-load instability (see below). |
| qwen3-8b | Qwen | CPU / Win64 | **Fail** | Fail | Chat times out at 180s — this 8B model is too slow for CPU inference within the harness window, not a compatibility defect. Tool calling fails for the same reason. |
| qwen3-8b | Qwen | CPU / WinARM64 | **Fail** | Fail | Same 180s timeout. |
| qwen3-8b | Qwen | CPU / Android | **Fail** | Fail | Same 180s timeout. |
| qwen3-8b | Qwen | NPU / WinARM64 | Pass | Fail (EngineerOnly) / **Did not complete** (BothSequenced) | Chat passes on NPU. `EngineerOnly` fails via the standard post-`<think>` pattern. `BothSequenced` crashes mid-run — NPU concurrent-double-dialog-load instability (see below). |
| qwen3-8b | Qwen | NPU / Android | Pass | Fail (EngineerOnly) / **Did not complete** (BothSequenced) | Same as NPU/WinARM64. |

**Cross-cutting patterns:**

- **Chat is broadly reliable.** Every model/platform passes except qwen3-8b (too slow for CPU within the harness's 180s timeout, on all three CPU platforms — a performance ceiling, not a compatibility break) and qwen3-0.6b on CPU/Android specifically (same timeout, on an otherwise-working model).
- **Tool calling is broadly broken**, clustering into reproducible signatures rather than random failure: schema echoed back verbatim (some Llama combinations); corrupted/over-escaped schema fragments (other Llama combinations); a syntactically valid call wrapped in literal `<tool_call>[...]</tool_call>` tags the extractor doesn't recognize (Falcon); prose instead of a call (Phi); and, for every "thinking" Qwen3 model (0.6b/1.7b/4b/8b), a *correct* tool-call JSON that the extractor never looks past because it follows a `<think>...</think>` block. **qwen3-4b-instruct-2507** — the one non-"thinking" Qwen3 variant swept — is the only model with tool calling working end-to-end.
- **NPU `BothSequenced` concurrent-double-load instability.** 5 of 18 NPU `BothSequenced` runs crash with no completion line at all, and 2 more show a non-fatal second-dialog `Initialize` failure — both are an artifact of loading two Genie/QNN dialogs back-to-back in one process on NPU, not a per-model defect. The same model's Chat and `EngineerOnly` results on the same platform remain independently valid.

---

## Required Files and Roles

The Genie LLM Provider requires exactly two files by name in the model folder:

| File | Used by | Purpose |
|------|---------|---------|
| `genie_config.json` | Genie SDK | Dialog config; names every other file the SDK needs |
| `tokenizer_config.json` | LLMPipelines PromptFormatter | Chat template rendering (system prompt, special tokens) |

`tokenizer.json` and `htp_backend_ext_config.json` are also present in most packages, but they are referenced *inside* `genie_config.json` — the plugin does not look for them by name.

> Every file referenced inside `genie_config.json` must be present, with paths resolved relative to `genie_config.json`'s own directory.

---

## Package Structures

### NPU (HTP) Package

Produced by AI Hub direct download or export.

```
model_folder/
├── genie_config.json                     # REQUIRED
├── tokenizer_config.json                 # REQUIRED (not referenced in genie_config.json)
├── tokenizer.json                        # referenced in genie_config.json
├── htp_backend_ext_config.json           # referenced in genie_config.json — hardware backend config
├── <model>_part_1_of_N.bin              # referenced in genie_config.json (ctx-bins)
├── <model>_part_2_of_N.bin
...
└── <model>_part_N_of_N.bin
```

AI Hub packages can also include extra files (`metadata.json`, `config.json`, `genie-app-script.txt`, etc.) that the plugin does not use.

### CPU (Gen AI Transformer) Package

Produced by `qnn-genai-transformer-composer`.

```
model_folder/
├── genie_config.json           # REQUIRED — must be created manually (see Pathways below)
├── tokenizer_config.json       # REQUIRED — from HuggingFace if not auto-generated
├── tokenizer.json              # referenced in genie_config.json
└── <model>.bin                 # referenced in genie_config.json — output of composer; name is user-specified
```

`genie_config.json` is **not** auto-generated by the composer. See [Acquisition Pathways](#acquisition-pathways) below.

---

## Acquisition Pathways

Ordered from easiest to most involved.

### 1. AI Hub Download/Export (NPU — recommended)

Go to [aihub.qualcomm.com](https://aihub.qualcomm.com/), find the model, and download the artifact (`.zip`) for your target device. If a direct download is not available, follow the export instructions linked from the model's page.

Reference: [Qualcomm AI Hub](https://aihub.qualcomm.com/) · [LLM On-Device Deployment guide](https://github.com/qualcomm/ai-hub-apps/tree/main/tutorials/llm_on_genie)

### 2. CPU via Gen AI Transformer Composer

1. Obtain a HuggingFace-style model (standard or fine-tuned).
2. Run `qnn-genai-transformer-composer` → outputs `<model>.bin` (filename you specify) and possibly `tokenizer.json`.
3. If `tokenizer_config.json` is not present, download it from the model's HuggingFace page.
4. Hand-craft `genie_config.json` based on SDK examples.
    - For convenience, if you have the corresponding NPU package for the same model (e.g. from AI Hub), you can copy the NPU `genie_config.json` for the same model and change the `engine` block (see [NPU → CPU engine-block diff](#npu--cpu-engine-block-diff) below).

Reference: [Genie SDK](https://www.qualcomm.com/developer/software/gen-ai-inference-extensions) → Docs → Tools → qnn-genai-transformer-composer

### 3. Custom NPU (Linux required — advanced)

1. Start from a HuggingFace-style model (standard or fine-tuned).
2. Convert to ONNX, quantize, and compile to Genie-compatible binaries using the Qualcomm SDK toolchain (requires a Linux host).
3. Hand-craft `genie_config.json` based on SDK examples.

Reference: [Genie SDK](https://www.qualcomm.com/developer/software/gen-ai-inference-extensions) → Docs → Tutorials → How To Use Genie

---

## NPU → CPU Engine-Block Diff

When adapting an NPU `genie_config.json` for CPU use, only the `engine` block changes. The `context`, `sampler`, and `tokenizer` blocks are identical.

```diff
- "type": "QnnHtp",
- "QnnHtp": {
-     "version": 1,
-     "use-mmap": true,
-     "spill-fill-bufsize": 0,
-     "mmap-budget": 0,
-     "poll": true,
-     "cpu-mask": "0xe0",
-     "kv-dim": 128,
-     "pos-id-dim": 64,
-     "allow-async-init": false,
-     "rope-theta": 5000000
- },
- "extensions": "htp_backend_ext_config.json"
+ "type": "QnnGenAiTransformer",
+ "QnnGenAiTransformer": {
+     "version": 1,
+     "kv-quantization": false,
+     "shared-engine": false
+ }

- "type": "binary",
- "binary": {
-     "version": 1,
-     "ctx-bins": ["<model>_part_1_of_N.bin", ...]
- }
+ "type": "library",
+ "library": {
+     "version": 1,
+     "model-bin": "<model>.bin"
+ }
```

---

## Tool Call Marker Configuration

Tool-call delimiters are no longer passed as explicit tokens. Instead, set the `model_family` key and
the provider selects the matching start/end markers internally:

```cpp
ModelConfig.Add(TEXT("model_family"), TEXT("qwen"));
```

Markers are stripped from the streamed output before it reaches your token callback. Tool calling still
works without this key — the extractor detects tool calls from JSON structure alone — but if the family
is not set, the model's delimiter strings will appear verbatim in the streamed response text.

**Recognised families:**

| `model_family` | Start marker | End marker |
|----------------|--------------|------------|
| `qwen` | `<tool_call>` | `</tool_call>` |
| `llama` | `<\|python_tag\|>` | *(none — end detected downstream from JSON structure)* |

An unrecognised value is rejected. See the
[GenieLLMProvider README](README.md) for the full config-key reference.

---

## Embedding Models

Embedding models for the RAG workflow are not yet in the table above because, **for now**, every
embedding model on AI Hub ships in DLC format, and DLC is not currently functional — this is not a
plugin-specific gap; the DLC APIs in the QAIRT SDK itself don't work yet. So AI Hub is not today's easy
path for embeddings the way it is for LLMs. This is expected to change as AI Hub DLC support matures.

For model weights themselves, HuggingFace is the source to use today — **BGE-large** and **BGE-small**
are the named examples. The two acquisition workflows that work today mirror the LLM side's pathways:

- **CPU**: the same Gen AI Transformer Composer workflow documented above
  (`qnn-genai-transformer-composer`), applied to a HuggingFace embedding model.
- **NPU**: the Custom NPU (Linux required) workflow above, applied the same way.

There is no table of named/validated embedding models yet — this section is acquisition guidance, not a
support matrix, until specific embedding models get their own compatibility pass.

---

## Verbatim Configs — Qwen3-4B-Instruct-2507

- Target hardware: Snapdragon 8 Elite Gen 5 (mobile), Snapdragon X2 Elite (PC)
- QAIRT SDK: version 2.50.x
- AI Hub: [Qwen3-4B-Instruct-2507](https://aihub.qualcomm.com/mobile/models/qwen3_4b_instruct_2507)

### NPU `genie_config.json`

```json
{
    "dialog": {
        "version": 1,
        "type": "basic",
        "context": {
            "version": 1,
            "size": 4096,
            "n-vocab": 151936,
            "bos-token": 151643,
            "eos-token": 151645
        },
        "sampler": {
            "version": 1,
            "seed": 42,
            "temp": 0.8,
            "top-k": 40,
            "top-p": 0.95
        },
        "tokenizer": {
            "version": 1,
            "path": "tokenizer.json"
        },
        "engine": {
            "version": 1,
            "n-threads": 3,
            "backend": {
                "version": 1,
                "type": "QnnHtp",
                "QnnHtp": {
                    "version": 1,
                    "use-mmap": true,
                    "spill-fill-bufsize": 0,
                    "mmap-budget": 0,
                    "poll": true,
                    "cpu-mask": "0xe0",
                    "kv-dim": 128,
                    "pos-id-dim": 64,
                    "allow-async-init": false,
                    "rope-theta": 5000000
                },
                "extensions": "htp_backend_ext_config.json"
            },
            "model": {
                "version": 1,
                "type": "binary",
                "binary": {
                    "version": 1,
                    "ctx-bins": [
                        "qwen3_4b_instruct_2507_w4a16_part_1_of_4.bin",
                        "qwen3_4b_instruct_2507_w4a16_part_2_of_4.bin",
                        "qwen3_4b_instruct_2507_w4a16_part_3_of_4.bin",
                        "qwen3_4b_instruct_2507_w4a16_part_4_of_4.bin"
                    ]
                }
            }
        }
    }
}
```

### CPU `genie_config.json`

```json
{
  "dialog": {
    "version": 1,
    "type": "basic",
    "context": {
        "version": 1,
        "size": 4096,
        "n-vocab": 151936,
        "bos-token": 151643,
        "eos-token": 151645
    },
    "sampler": {
        "version": 1,
        "seed": 42,
        "temp": 0.8,
        "top-k": 40,
        "top-p": 0.95
    },
    "tokenizer": {
      "version": 1,
      "path": "tokenizer.json"
    },
    "engine": {
      "version": 1,
      "n-threads": 10,
      "backend": {
        "version": 1,
        "type": "QnnGenAiTransformer",
        "QnnGenAiTransformer": {
          "version": 1,
          "kv-quantization": false,
          "shared-engine": false
        }
      },
      "model": {
        "version": 1,
        "type": "library",
        "library": {
          "version": 1,
          "model-bin": "qwen3_4b_instruct_2507.bin"
        }
      }
    }
  }
}
```

> The `model-bin` filename (`qwen3_4b_instruct_2507.bin` above) is whatever you specified when running `qnn-genai-transformer-composer`. Update `genie_config.json` to match your actual output filename.
