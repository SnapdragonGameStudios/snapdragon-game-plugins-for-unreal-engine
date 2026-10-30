# Snapdragon Game AI - LLM Pipelines - Sample

[![Unreal Engine](https://img.shields.io/badge/Unreal%20Engine-5.6-blue.svg)](https://www.unrealengine.com/)
[![Platforms](https://img.shields.io/badge/Platforms-Windows%20x64%20%7C%20Windows%20ARM64%20%7C%20Android-lightgrey.svg)](#platform-support)

A sample Unreal Engine 5.6 project demonstrating the **LLMPipelines** plugin: on-device LLM
inference, tool calling, and retrieval-augmented generation (RAG), accelerated by Qualcomm's Genie
framework on CPU and NPU.

The sample's real subject is **integration style**. It ships the same chat feature three times --
once in pure C++, once in Blueprint, and once in Blueprint with RAG layered on top -- all behind one
shared abstraction, so you can pick whichever matches your project and see the others side by side.

## Platform Support

Supported platforms: Windows x64, Windows ARM64, Android ARM64.

---

## The three stations

The sample's single level, `MainShowcase`, contains three NPC stations. Select a station from the menu
to start a conversation with it.

| Station | NPC | Chat implementation | What it demonstrates |
|---|---|---|---|
| **1 -- Chat** | `BP_NPC_Minimalist` | `UNativeLLMChatComponent` (**C++**) | Plain multi-turn conversation, driven entirely from native code |
| **2 -- Tools** | `BP_NPC_Engineer` | `BPC_LLM_Chat` (**Blueprint**) | Tool calling -- the LLM controls lights in the level |
| **3 -- RAG** | `BP_NPC_Professor` | `BPC_LLM_RAG_Chat` (**Blueprint**) | Embeddings + vector search, grounding answers in a document set |

Things to try:

- **Station 1:** ordinary conversation. Tell it your name, then ask it later -- it retains context
  across turns within a station.
- **Station 2:** *"turn on the red light"*, *"turn off the blue light"*, *"flash all lights for 3
  seconds"*.
- **Station 3:** ask a question answerable from the configured document database. The Professor is
  prompted to answer **only** from retrieved context and to say so explicitly when it has none.

Each station keeps its own conversation history. The conversation UI exposes the full component
lifecycle -- Init, Send, Abort, Reset, Save, Load, Destroy -- so you can exercise every operation
without writing code. Closing the panel aborts any in-flight operation and resets the conversation.

---

## Architecture

One abstract C++ base, three concrete implementations, and one UI widget that drives any of them.

```
                        UActorComponent  (engine)
                                 |
                   ULLMChatComponentBase            <- C++, UCLASS(Abstract, Blueprintable)
                   seven BlueprintNativeEvents:
                   Initialize / SendMessage / Abort /
                   Reset / Save / Load / Destroy
                                 |
            +--------------------+--------------------+
            |                                         |
  UNativeLLMChatComponent                      BPC_LLM_Chat          <- Blueprint
  (pure C++ reference impl)                           |
  used by BP_NPC_Minimalist                   BPC_LLM_RAG_Chat        <- Blueprint child
                                              used by BP_NPC_Professor
                                              (BPC_LLM_Chat is used by BP_NPC_Engineer)
```

**The Blueprint and C++ components are siblings, not a chain.** `BPC_LLM_Chat` derives directly from
the C++ base; it is a faithful Blueprint re-implementation of `UNativeLLMChatComponent`, not a
wrapper around it. `BPC_LLM_RAG_Chat` is the only subclass of a subclass -- it extends
`BPC_LLM_Chat` and adds the retrieval layer.

**Why a `UCLASS` base rather than an interface:** call sites can use `Comp->Initialize()` directly
instead of `ULLMChatComponentBase::Execute_Initialize(Comp)`, and
`FindComponentByClass<ULLMChatComponentBase>()` resolves any of the three concrete types. That is
what makes the rest of the sample polymorphic:

- **`BP_BaseNPC`** -- the shared station actor -- references only the abstract base, never a concrete
  component. All three NPC variants inherit from it and differ only in which component they attach.
- **`WBP_ConversationUI`** holds a `ULLMChatComponentBase` reference and binds to the base's three
  delegates. One widget drives the C++ component, the Blueprint component and the RAG component
  interchangeably.

### Streaming tokens

The base broadcasts three delegates: `OnOperationComplete(EChatOperation, bool)`,
`OnResponseToken(ELLMSentenceCode, FString)` and `OnResponseComplete(FString, bool)`.

Note where the work happens: the chat components **do not interpret** `ELLMSentenceCode` at all --
they forward it verbatim. `WBP_ConversationUI::HandleResponseToken` is what switches on
`Begin` / `Continue` / `End` / `Complete` / `Abort` and turns a token stream into chat bubbles. If
you build your own UI, that switch is the part you re-implement.

Token delegates fire on the **game thread**, one task-graph hop per token, so they are safe to bind
directly to UI.

### Native C++ layer

`sample/Source/LLMPipelinesSample/` contains:

| File | Role |
|---|---|
| `LLMChatComponentBase.{h,cpp}` | The abstract base above: the seven events, the three delegates, `SetExternalModel`, and the shared `LLMP_EVENT:` logging helpers |
| `NativeLLMChatComponent.{h,cpp}` | Complete C++ reference implementation. **If you are a C++ consumer, start here** -- it is the most directly useful example in the project |
| `Automation/LLMPConsoleCommands.cpp` | Eight `LLMP.*` console commands (see [Developer console commands](#developer-console-commands)) |
| `Automation/Tests/` | Two automation test files |

---

## Prerequisites

1. **Unreal Engine 5.6**
2. **A C++ project.** LLMPipelines and QAIRT are C++ plugins and must be compiled. Blueprint-only
   projects must be converted first -- see [Using in your own project](#using-in-your-own-project).
3. **The QAIRT plugin**, at `Plugins/QAIRT/`, with the Qualcomm AI Runtime SDK installed per
   that plugin's own README. See also the plugin README for installation options.
4. **A Genie-compatible model.** Qwen3-4B-Instruct-2507 is the recommended starter.

### Setup

Get the LLMPipelines plugin into `Plugins/LLMPipelines` under this project. If you have the plugin cloned
somewhere, run its own setup script from inside the plugin's folder, pointed at this project:

```powershell
.\add-to-project.ps1 -ProjectPath "<path to this sample>"
```

This creates the `Plugins/LLMPipelines` junction (or detects it's already in place, if you cloned the
plugin directly into this project instead), checks whether the QAIRT plugin is present, and prints the
usual Build.cs/.uproject/Target.cs checklist. That checklist is already satisfied in this sample, so it's
shown for reference, not because you need to redo it. It is idempotent -- safe to re-run.

> **It does not download anything.** If QAIRT is missing, the script tells you to obtain it and place it
> at `Plugins/QAIRT`, and you then follow QAIRT's own README to install the AI Runtime SDK. Both steps are
> manual.

PowerShell 7+ (`pwsh`) is required for every script in this repository. Windows PowerShell 5.1
fails in ways that do not point at the cause.

### Model files

The plugin requires these names exactly, case-sensitively, in the model folder:

| File | Required by |
|---|---|
| `genie_config.json` | LLM |
| `tokenizer_config.json` | LLM |

Everything else -- the tokenizer, the HTP backend config, and the model `.bin` parts -- is referenced
*from inside* `genie_config.json` and must sit alongside it. Extra files are ignored.

For other models and acquisition routes, see the GenieLLMProvider's MODELS.md.

The RAG station's vector database folder layout is documented in VectorDBProvider's own README. One gotcha
worth knowing here too: the embedding dimension is fixed when the database is built, and the query-time check
is a *length* check, not an identity check -- two different models of the same output width produce a silently
wrong but perfectly queryable database. No model fingerprint is stored anywhere.

---

## Configuration

This is the part most worth reading carefully, because it replaced an older mechanism entirely.

Configuration arrives in **three layers**, each overriding the one before:

```
  Layer 1                  Layer 2                        Layer 3
  Component defaults  ->   Per-station values        ->   INI section overrides
  (Class Defaults on       (authored on the NPC            ([GenieLLMProvider], then
   the component BP)        Blueprint's component          [<ConfigSectionName>])
                            template)                      ^ highest precedence
```

### Layers 1 and 2 -- in the editor

The components ship deliberately skeletal: provider names are set, and the config maps contain the
**keys with empty values** so the keys are discoverable in the editor and overridable from INI.
`BPC_LLM_Chat` defaults to `ProviderName = "GenieLLMProvider"`,
`ModelConfig = { "model_folder": "" }`, `SystemPrompt = "You are a helpful AI assistant."`, and an
empty `ConfigSectionName`.

Station identity lives on the **NPC Blueprints**, not the components:

| NPC | Actor tag | `ConfigSectionName` | Autosave path |
|---|---|---|---|
| `BP_NPC_Minimalist` | `minimalist` | `minimalist` | `autosave/minimalist` |
| `BP_NPC_Engineer` | `engineer` | `engineer` | `autosave/engineer` |
| `BP_NPC_Professor` | `professor` | `professor.llm`, plus `professor.embedder` and `professor.vectordb` | `autosave/professor` |

Actor tags are lowercase, and by convention a station's section name equals its actor tag. That is a
convention only -- nothing enforces it -- but the tag is also what the console commands target and
what appears in the `LLMP_EVENT: [<tag>]` log prefix, so keeping them aligned matters.

The dotted names (`professor.embedder`) are **three separate literal strings in three separate
variables**. There is no derivation and no prefix hierarchy -- the dot is a human naming convention,
and the plugin passes the whole string to the config system opaquely.

### Layer 3 -- INI overrides (the iteration path)

`ConfigSectionName` names a section in the **Engine** config hierarchy whose keys override the
object's config map at `Initialize` time. In the editor the hierarchy resolves all the way up to
`Config/UserEngine.ini`, which is where day-to-day iteration happens.

> **`sample/Config/UserEngine.ini` is gitignored and is not shipped.** It will not exist in a fresh
> clone -- you create it. This is a developer-local layer by design; nothing is broken if it is
> missing.

These sections must go in `UserEngine.ini` or `DefaultEngine.ini` -- **never** a `*Game.ini`.

A complete working example:

```ini
; sample/Config/UserEngine.ini  -- gitignored, user-local.

; Provider tier: shared baseline for every object using this provider module.
[GenieLLMProvider]
model_folder=models/cpu/qwen3-4b-instruct-2507
model_family=qwen
log_level=verbose

[VectorDBProvider]
db_folder=vector_dbs/sci_db

; Station tier: per-station overrides. Section name == the component's ConfigSectionName.
[minimalist]
sampler_temp=20
profile_file_name=profile/minimalist.json

[engineer]
sampler_seed=111
sampler_top_k=1

[professor.llm]
[professor.embedder]
model_folder=emb_models/cpu/bge-large
[professor.vectordb]
min_score=0.5

; The level script's own config section.
[/Game/Maps/MainShowcase.MainShowcase_C]
bUseSharedModel=False
+AutoInitNPCTags=engineer

[Core.Log]
LogGenieLLMProvider=All
LogVectorDBProvider=All
LogLLMPipelines=All
```

**Precedence, lowest to highest:** the map set in the editor, then the provider-tier section (named
after the provider module -- `[GenieLLMProvider]`, `[VectorDBProvider]`), then the station-tier
section named by `ConfigSectionName`. So if both `[GenieLLMProvider]` and `[professor.llm]` set
`model_folder`, **the station section wins**. Merging is per-key: keys a section does not mention
survive untouched, and it is never a wholesale replacement.

Two asymmetries worth knowing:

- **`UConversationEngine` has no provider tier** -- it reads only its station section. So in
  `BPC_LLM_Chat`, where one `ConfigSectionName` feeds both the model and the engine, `[engineer]`
  keys reach both but `[GenieLLMProvider]` keys reach only the model.
- **`+Key=` array syntax differs between editor and packaged builds.** The editor path strips the
  `+`; the packaged path keeps it as part of the key name. Use `+Key=` only for genuine UE config
  arrays such as `AutoInitNPCTags`, which UE itself parses.

### Recognised keys

| Provider | Keys |
|---|---|
| `GenieLLMProvider` | `model_folder`, `model_family` (`qwen` default, or `llama`), `log_level`, `disable_engine_sharing`, `lora_adapter_name`, `lora_strength_map_json`, `sampler_temp`, `sampler_top_k`, `sampler_top_p`, `sampler_seed`, `profile_file_name` |
| `VectorDBProvider` | `db_folder`, `min_score` (clamped to `[0,1]`) |

Four framework-level keys are intercepted before any provider sees them, and map onto struct fields
rather than config entries: `_provider` (redirects the provider module), `_system_prompt`,
`_autosave_path`, and `_prefill_on_reset`.

### Paths

Absolute paths pass through unchanged. **Relative paths resolve against
`FPaths::ProjectPersistentDownloadDir()`**, on every platform:

```
model_folder=models/cpu/qwen3-4b-instruct-2507
  ->  <ProjectPersistentDownloadDir>/models/cpu/qwen3-4b-instruct-2507
```

There is **no platform-specific path handling anywhere** in the plugin -- all platform variance is
delegated to UE's own `ProjectPersistentDownloadDir`. One `model_folder` string therefore serves
Windows and Android alike, and because the value is read from config at `Initialize` time, **it can
be changed after packaging.**

### Level options

`MainShowcase`'s level script exposes `AutoInitNPCTags` (which stations initialize themselves at
startup, by actor tag) and a shared-model path (`bUseSharedModel`, `SharedModel`,
`ModelConfigSectionName`, `ModelProvider`) that lets several stations share one `ULLMModel`.

> `bUseSharedModel` ships **disabled**. Treat it as experimental and leave it off unless you are
> specifically testing it.

---

## Running

### Windows

1. Create `sample/Config/UserEngine.ini` with at least a `model_folder`.
2. Play in Editor, or package and run the executable.
3. Wait for the green on-screen initialization messages, then choose a station from the menu.

There is **no `-ModelFolder` command-line switch**, and the sample parses no command-line arguments
at all. Per-run iteration is done by editing `UserEngine.ini`.

### Android

1. Package for Android.
2. Install the APK using the install script in the package output.
3. Push the model so it lands under the app's persistent download directory, then set permissions:

```bash
adb push "<local-model-dir>" "/sdcard/Android/data/com.qti.sgs.sgai.LLMPipelinesSample/files/models/llm/qwen3-4b-instruct-2507"
adb shell chmod -R 755 "/sdcard/Android/data/com.qti.sgs.sgai.LLMPipelinesSample/files/models/"
```

4. Launch, wait for the green initialization messages, then choose a station from the menu (same
   mechanism as Windows).

Because relative paths resolve against the persistent download directory on both platforms, the
same `model_folder` value works for Windows and Android.

---

## Component reference

### `BPC_LLM_Chat` -- chat and tool calling

**Initialize** constructs a `ULLMModel` (passing `ConfigSectionName` on the construct node's
expose-on-spawn pin), initializes it with `ModelConfig` and `ProviderName`, and only on success
constructs and initializes a `UConversationEngine` with an `FConversationEngineConfig` built from
`SystemPrompt`, `ModelContextConfig`, the model, `ToolRegistryAsset`, `AutosavePath`, and
`ToolExecutor = GetOwner()`. A pre-supplied model short-circuits straight to the engine stage.
Exactly one `OnOperationComplete(Initialize, ...)` fires per call.

**`ToolExecutor` is set to the owning Actor**, same as `UNativeLLMChatComponent`. Your `tool_`
functions must live on the actor (or a Blueprint subclass of it) for both components.

**SendMessage** guards on initialization, then calls the engine with freshly created token and
response-complete delegates. Those two delegates are rebound on **every** `SendMessage`, not once at
`Initialize`.

**Abort / Reset / Save / Load** are four independent overrides. Abort and Reset report success even
when uninitialized; Save and Load report failure. `Save` and `Load` take a **folder** path, not a
file path -- the engine writes a history file and a context subfolder inside it.

**Destroy** tears down engine first, then model -- that order is required, because the native engine
holds a non-owning pointer to the native model. `EndPlay` runs the same teardown unless an explicit
`Destroy` already did.

### `BPC_LLM_RAG_Chat` -- retrieval-augmented chat

Extends `BPC_LLM_Chat` and overrides only `Initialize`, `SendMessage` and `Destroy`. Abort, Reset,
Save, Load and EndPlay are inherited untouched, since they only concern the conversation engine.

**Initialize** is strictly serial: `UEmbedder`, then `UVectorDB`, then `Parent: Initialize`. The RAG
subsystems come up *before* the LLM, and a failure in either aborts without ever constructing the
model. Teardown mirrors it exactly: vector DB, embedder, then the parent's engine and model.

**Retrieval** is one shared chain:

```
QueryRelevantChunks(Query, TopK)
  -> UEmbedder::Generate(Query, bNormalize = true)
  -> UVectorDB::Query(Embedding, TopK)
  -> broadcast OnContextRetrieved(Results, Success, FailureReason)
```

`bNormalize = true` is required for cosine-similarity queries. Context assembly is **not** part of
this chain -- it happens in whichever handler is subscribed, which is what makes the two entry points
possible:

| Entry point | Handler | Behaviour |
|---|---|---|
| `SendMessage(UserMessage)` | `HandleContextRetrieved_SendMessage` | Retrieves using the configured `VectorDBQueryCount`, assembles an augmented prompt via `AssembleRAGMessage`, then calls `Parent: SendMessage` |
| `RetrieveContext(Query, TopK)` | `HandleContextRetrieved` | Logs retrieval via `AssembleRAGLog` **without** querying the LLM. Uses the caller's `TopK`. Intended for probing and automation |

`AssembleRAGMessage(UserQuery, RAGContext) -> FinalMessage` builds
`"Context:" + <joined chunk texts> + "Prompt:" + <user query>`, falling back to the bare user query
when no context was retrieved.

> **The intended customisation hook:** `BP_NPC_Professor` **overrides `AssembleRAGMessage`** on the
> owning NPC to impose a stricter grounding instruction, so the shipped Professor does *not* use the
> base wording above. Override `AssembleRAGMessage` on your own station to change the RAG prompt
> shape.

Two behaviours to be aware of:

- Retrieval guards on the **LLM's** readiness flag, so `RetrieveContext` reports "not initialized"
  until the conversation engine is up -- even though the embedder and vector DB came up first and
  retrieval alone would work.

### `UNativeLLMChatComponent` -- the C++ path

Same seven operations, same logging, same delegates, implemented in C++.

Every public operation is entered on the game thread and completes on the game thread; the
background hop is internal. Nothing initializes itself -- `Initialize()` is always an explicit call.

---

## Tool calling

Two pieces: functions on an executor, and a registry asset describing them to the LLM.

**1. Implement the tools.** Add Blueprint Functions or Custom Events prefixed `tool_` to the
executor -- for `BPC_LLM_Chat` that is the **owning Actor**. Parameters may be any reflected type.
A tool that returns a value has its result fed back into the LLM's next response; a tool with no
return value is fire-and-forget.

> A value-returning tool **blocks the background inference thread** until it returns.
> Fire-and-forget tools do not. That is why the sample implements `tool_flash_all_lights` as a
> Custom Event -- events can use latent nodes like `Delay`.

**2. Create a `ULLMToolRegistryAsset`.** Content Browser -> right-click -> **Miscellaneous -> Data
Asset -> LLMToolRegistryAsset**. Set **Executor Class**, click **Populate Registry** to scan for
`tool_`-prefixed functions, then fill in a **Description** per tool and **Arg Descriptions** per
parameter -- these are what the LLM actually sees. **Preview Tool Definitions** shows the generated
JSON schema.

**3. Assign it** to the component's `ToolRegistryAsset`.

The sample's `DA_EngineerTools` registers `tool_toggle_light(light_color, state)` and
`tool_flash_all_lights(duration_in_seconds)` against `BP_NPC_Engineer`.

> **Known limitation:** only **one round** of tool calls is supported per `SendMessage`. Multiple
> simultaneous calls in one response are handled, but a follow-up call in the second response is
> not. The Engineer's system prompt works around this by instructing the model not to issue further
> tool calls immediately after seeing a tool response.

---

## Developer console commands

Eight `LLMP.*` console commands are available in every build configuration for scripted/manual
testing (`LLMP.Initialize`, `LLMP.SendMessage`, `LLMP.Abort`, `LLMP.Reset`, `LLMP.Save`,
`LLMP.Load`, `LLMP.Destroy`, `LLMP.RetrieveContext`) — see `Automation/LLMPConsoleCommands.cpp`.

---

## Using in your own project

> **C++ project required.** To convert a Blueprint-only project: open it in Unreal Editor (click
> **No** if prompted to rebuild plugins), then **File -> New C++ Class -> None (Empty C++) -> Create
> Class** with any name to add a minimal game module.

**1. Add the plugin.** From inside the LLMPipelines plugin folder:

```powershell
.\add-to-project.ps1 -ProjectPath "C:\YourGame"
```

This creates the `Plugins/LLMPipelines` junction and checks for QAIRT. It does **not** install the
SDK and does **not** edit your `.uproject` -- it prints the remaining manual steps, which you must
follow. Enable `LLMPipelines` and `QAIRT` in your project yourself.

**2. Add the module dependency *and the provider flags*.** In your module's `Build.cs`:

```csharp
PublicDependencyModuleNames.AddRange(new string[] { "LLMPipelines" });

System.Environment.SetEnvironmentVariable("LLMP_ENABLE_GENIE_PROVIDER", "1");
System.Environment.SetEnvironmentVariable("LLMP_ENABLE_VECTORDB_PROVIDER", "1");
```

> **The two environment variables are not optional.** The plugin's own `Build.cs` reads them back to
> decide whether to compile each provider module. Without them the plugin builds with **no inference
> backend at all** -- you get a build-log line (`LLMP_ENABLE_GENIE_PROVIDER not set. GenieLLMProvider
> will not be compiled!`) and then a runtime provider-module error that does not point at the cause.
> Omit the VectorDB line only if you do not need RAG.

**3. Create and initialize a model**, then a conversation engine. Keep both alive: store them in
Blueprint variables, or declare them `UPROPERTY(Transient)` in C++ -- bare pointers are garbage
collected. The model must outlive the engine.

**4. Add tool calling** (optional) as described above.

For the shortest path, copy `UNativeLLMChatComponent` (C++) or `BPC_LLM_Chat` (Blueprint) and strip
what you do not need. Both are intended to be read as reference implementations.

### ⚠️ Android note

Android builds need the ANSI allocator override to avoid MTE-related crashes. Already applied in
`LLMPipelinesSample.Target.cs`; see the plugin README's platform notes for the snippet.

---

## Known limitations

- **One round of tool calls per `SendMessage`** (see above).
- **No command-line configuration.** The sample parses no arguments; use `UserEngine.ini`.
- **Console command arguments cannot contain spaces.**
- **Vector database compatibility is checked by embedding *length*, not model identity** -- a
  database built with a different model of the same width will query without complaint.
- **`UserEngine.ini` is not shipped**, so a fresh clone has no model configured until you create it.

---

## License
Check out the [LICENSE](https://github.com/SnapdragonGameStudios/snapdragon-game-plugins-for-unreal-engine/blob/main/LICENSE) for more details.
