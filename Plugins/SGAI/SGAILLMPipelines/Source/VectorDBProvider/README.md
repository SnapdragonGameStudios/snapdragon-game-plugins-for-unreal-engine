# Snapdragon Game AI - LLM Pipelines - VectorDB Provider

An implementation of the core `IVectorDB` native interface, used for retrieval in RAG workflows.

Pass `"VectorDBProvider"` as the `ProviderName` when calling `Initialize` on `UVectorDB`.

Logging goes to the `LogVectorDBProvider` UE category.

Supported platforms: Windows x64, Windows ARM64, Android ARM64.

> **Quick setup:** this module is opt-in — only compiled when `LLMP_ENABLE_VECTORDB_PROVIDER=1` is set at build time. See [Including the module in a build](#including-the-module-in-a-build).

---

## Overview

A vector "database" is a folder on disk containing a vector index plus the text chunks the
index refers to. **This module only ever reads a database — it never creates or writes one.** Databases are produced
by a separate tool (see [Building a database](#building-a-database)).

What it does at runtime:

| Step | Behaviour |
|------|-----------|
| `Init` | Resolves `db_folder`, loads the index (`index/`) and the chunk file (`chunks.bin`) |
| `Query` | Runs a similarity search for the supplied embedding, maps each hit's item ID to its chunk text |
| `Destroy` | Releases both stores and clears `min_score`; idempotent |

`Init` must succeed before `Query`. A `Query` before a successful `Init` logs an error and returns `false` rather
than crashing. Because `Destroy` also clears `min_score`, a `Destroy` + `Init` round-trip re-reads the config from
scratch rather than reusing the previous one.

`Query` returning `true` with fewer results than requested is normal: it happens both when the index holds fewer
items than requested and when `min_score` truncated the list, and the caller cannot distinguish the two. `false` means
the query could not be run at all. This matches the contract documented on `IVectorDB::Query`.

---

## Including the module in a build

This module is **opt-in**. `LLMPipelines.Build.cs` adds `VectorDBProvider` to `DynamicallyLoadedModuleNames` only
when the `LLMP_ENABLE_VECTORDB_PROVIDER` environment variable is set to `1` at build time:

```csharp
if (System.Environment.GetEnvironmentVariable("LLMP_ENABLE_VECTORDB_PROVIDER") == "1")
{
    DynamicallyLoadedModuleNames.Add("VectorDBProvider");
}
```

Without it, UBT prints `LLMP_ENABLE_VECTORDB_PROVIDER not set. VectorDBProvider will not be compiled!` and the module is absent
from the build. `UVectorDB::Initialize` then fails at runtime, because the module it tries to load does not exist.

The sample project sets the variable for you — its game module's `Build.cs` calls
`System.Environment.SetEnvironmentVariable("LLMP_ENABLE_VECTORDB_PROVIDER", "1")` unconditionally. For your own project, set
the variable in the environment that invokes UBT, or do the same from your game module's `.Build.cs`.

**Adding it to your project:** there's no external plugin or SDK to install for this module — just set the gating
env var above in your game module's `Build.cs`. The module has no platform restriction of its own (`VectorDBProvider.Build.cs`
contains no platform guard, and `LLMPipelines.uplugin` does not list provider modules at all) — the env var is the
only thing that controls whether it compiles, on any target platform.

Dependencies, from `VectorDBProvider.Build.cs`: `Core`, `CoreUObject`, `Engine` (public) and `Projects`,
`LLMPipelines` (private). The vector-index library is a git submodule added as a private include path — there
is no external SDK or download step for this module.

---

## Using it from the plugin

Retrieval is driven through the Blueprint/UObject wrapper `UVectorDB`. The wrapper's `Initialize` / `Query` / `Destroy` map onto the native `IVectorDB` calls described here.

`UVectorDB::Initialize` config values may also be supplied or overridden from an `Engine.ini` section (named after the
provider, or after the wrapper's `ConfigSectionName`).

---

## Config keys

Passed as the `TMap<FString, FString>` / `std::map<std::string, std::string>` config to `Initialize`. The authoritative
list is `VectorDBProvider/Public/VectorDBProviderConstants.h`.

| Key | Required | Value | Purpose |
|-----|----------|-------|---------|
| `db_folder` | Yes | Path to a database folder | Root of the database to load. Must contain `index/` and `chunks.bin` (see below). `Init` fails if the key is absent. |
| `min_score` | No | Float, **clamped to `[0, 1]`** | Minimum similarity a hit must reach to be returned. Omit to return every hit the index produces. |

**`min_score` details:**

- The value is parsed as a float; an unparseable value is treated as absent (the core config helper logs a warning and
  yields no value).
- It is **clamped, not rejected**: `5` becomes `1`, `-3` becomes `0`, and the clamp is reported only at `Info` log
  level. A nonsensical threshold will not fail `Init`.
- The `[0, 1]` range is meaningful only under the normalization contract below — the score being compared is a dot
  product, which is confined to `[-1, 1]` (and to `[0, 1]` for non-opposed vectors) only when both sides are
  L2-normalized.
- Filtering stops at the first hit below the threshold, because hits arrive best-first; everything after it is
  discarded without being scored individually.

Relative `db_folder` paths are resolved against the process-wide local path root
(`LLMPipelinesNative::resolveLocalPath`); absolute paths are used as-is, and a relative path is left unchanged if no
root has been set.

---

## Building a database

Databases are built by a separate command-line tool, vendored at
[`../ThirdParty/rag-database-utility/`](../ThirdParty/rag-database-utility/) — see its own README for prerequisites and
usage. It is not part of any UE build.

Two things are worth knowing from this side:

- **It embeds with the Genie provider.** See [`../GenieLLMProvider/README.md`](../GenieLLMProvider/README.md).
- **It compiles this module's `Private/` sources directly, outside of Unreal.** It uses and derives from the classes there to add write support.
