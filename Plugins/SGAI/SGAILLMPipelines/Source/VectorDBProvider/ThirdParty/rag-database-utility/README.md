# Snapdragon Game AI - LLM Pipelines - RAG Database Utility

A command-line tool that **builds** and inspects RAG (retrieval-augmented generation) vector databases,
using local embedding models run through Qualcomm's Genie SDK (QAIRT).

Supported platforms: Windows x64, Windows ARM64.

This tool is the **writer**: it chunks a document, embeds each chunk, and writes a vector index plus a chunk
store. Reading and querying those databases at runtime is done by the `LLMPipelines` plugin's
`VectorDBProvider`. The tool can also query a database itself, for inspection.

---

## Prerequisites

1. **Visual Studio 2022** with the C++ toolset. The build presets use the `Visual Studio 17 2022` generator;
   targeting ARM64 additionally needs the ARM64 build tools installed.
2. **CMake 3.25 or newer** (presets schema version 6).
3. **The Qualcomm AI Runtime SDK (QAIRT)**, installed via the
   [Qualcomm Package Manager](https://qpm.qualcomm.com/). The build requires **no particular version** and
   checks none; it only requires the standard SDK layout:

   | Path | Used for |
   |---|---|
   | `include/Genie/*.h` | Genie headers |
   | `lib/<arch>/Genie.lib` | link library |
   | `lib/<arch>/*.dll` | runtime DLLs (CPU/GPU backends), copied by `cmake --install` |
   | `lib/hexagon-v*/unsigned/` | Hexagon skel libraries, for the NPU/HTP deployment (ARM64 only) |

   `<arch>` is `x86_64-windows-msvc` or `aarch64-windows-msvc`, selected automatically from the preset.
4. **This repository's submodules**, which supply `args` (header-only CLI parsing) and `spdlog` (logging):

   ```
   git submodule update --init --recursive
   ```
5. **The `LLMPipelines` plugin tree.** The embedding and vector-store implementations are *shared with the
   plugin rather than vendored here* -- the build compiles ten of the plugin's `.cpp` files directly. The
   plugin's own `json` and vector-index dependencies must also be checked out, so the plugin tree needs its
   submodules initialised too. Without them the build fails at include time, not at configure time.

This tool is **Windows-only** by construction: it includes `<windows.h>` and the architecture mapping knows
only the two MSVC triples.

---

## Building

Two variables are **required**, each settable as an environment variable *or* via `-D` on the configure
command line. Configuring fails fast with a clear message if either is missing.

| Variable | Meaning |
|---|---|
| `QAIRT_SDK_ROOT` | Root of the QAIRT SDK install |
| `LLMPIPELINES_PLUGIN_ROOT` | The plugin directory that contains `Source/` |

```
cmake --preset windows-x64
cmake --build --preset windows-x64
```

Configure presets: `windows-x64`, `windows-arm64` (building into `build/windows-x64` and
`build/windows-arm64`). Build presets: `windows-x64`, `windows-x64-debug`, `windows-arm64`,
`windows-arm64-debug` -- Release and Debug for each architecture.

Note that **the presets declare no cache variables**, so the two required variables are not supplied by
choosing a preset; they must come from the environment or the configure command line every time.

The preset's architecture is what selects the QAIRT library architecture and gates the NPU install rules. It
is set only by the multi-config Visual Studio generators -- **a different generator (e.g. Ninja) silently
falls back to the x64 libraries and skips the NPU rules** rather than failing.

Five further `-D`-only variables (`GENIE_PROVIDER_ROOT`, `VECTORDB_PROVIDER_ROOT`,
`LLMPIPELINES_NATIVE_ROOT`, `ANNOY_ROOT`, `JSON_ROOT`) default to standard locations under
`LLMPIPELINES_PLUGIN_ROOT` and exist for pointing at a non-default plugin layout.

### Installing

```
cmake --install build/windows-x64 --prefix <dir>
```

Everything installs flat into the prefix. There are two component sets:

| Component | Contents |
|---|---|
| *(unnamed)* | the executable, plus the platform's QAIRT `*.dll` files (CPU/GPU backends) |
| `npu` | **ARM64 only.** The executable and platform DLLs again, plus every `lib/hexagon-v*/unsigned/` directory, for the HTP backend |

The `npu` component repeats the executable and DLLs deliberately, so that installing it alone yields a
runnable folder. An install that names **no** component runs *every* rule, `npu` included -- so on ARM64 a
plain install already includes all the Hexagon skel libraries. Use `--component Unspecified` for the
CPU/GPU-only set.

---

## Configuration

All three commands take a single JSON config file via `-f`. It holds **one section per provider**, keyed by
the plugin's provider module names:

```json
{
  "GenieLLMProvider": {
    "model_folder": "path/to/embedding-model"
  },
  "VectorDBProvider": {
    "db_folder": "path/to/database"
  }
}
```

Keys read on the embedder side:

| Key | Required | Meaning |
|---|---|---|
| `model_folder` | **yes** | Directory containing the embedding model's `genie_config.json` |
| `log_level` | no | Genie SDK log verbosity |
| `profile_file_name` | no | Genie profiling output file |

Keys read on the vector-database side:

| Key | Required | Meaning |
|---|---|---|
| `db_folder` | **yes** | The database directory -- created by `build-db`, read by `query-db` |
| `min_score` | no | Similarity floor for query results, clamped to `[0, 1]`. Only applies to `query-db` |

Non-string JSON values are accepted and converted to their text form, so `"log_level": 3` works.

The section names are not module names -- this tool links the implementations directly rather than loading
modules. They are deliberately identical to the plugin's module names so that **one config file can serve
both the plugin and this tool**. Sections other than these two, and per-instance config sections, are
silently ignored: nothing reads them and nothing warns.

### Two different path-resolution rules

This catches people out, so it is worth stating plainly:

- `model_folder` and `db_folder` resolve against the **process working directory** -- *not* the config
  file's directory.
- Paths *inside* the model's `genie_config.json` resolve against **that file's own directory**.

The embedder requires the model's `genie_config.json` to use the `embedding` top-level section, not `dialog`.

---

## Usage

```
RAGDatabaseUtility.exe <command> -f <config.json> [command options]
```

`-f, --config_path` is **required** for every command. It is a global option, so it may appear either before
or after the command name. Every option accepts `-f value`, `-fvalue`, `--config_path value` and
`--config_path=value`.

### `check-emb` -- sanity-check an embedding model

Embeds two strings and prints their cosine similarity as a percentage. Touches no database.

| Option | Required | Default |
|---|---|---|
| `-q, --query <text>` | **yes** | -- |
| `-c, --chunk <text>` | **yes** | -- |

### `build-db` -- build a database from one document

| Option | Required | Default |
|---|---|---|
| `-d, --doc_path <path>` | **yes** | -- |

Despite the option's "TXT document file" help text, `.md` and `.markdown` files are first-class -- they
select a markdown-heading chunker. Any other extension (including none) uses paragraph chunking. **Extension
matching is case-sensitive**, so `.MD` takes the paragraph path.

`build-db` **refuses to overwrite**: if `db_folder` already exists, it stops. There is no `--force`.

### `query-db` -- query a built database

| Option | Required | Default |
|---|---|---|
| `-q, --query <text>` | **yes** | -- |
| `-n, --num_results <n>` | no | **3** |

### Examples

Sample input documents are in `extras/sample_data/`. You must supply your own config file and embedding
model; the repository ships neither.

```
RAGDatabaseUtility.exe check-emb -f my-config.json -q "Probability" -c "Likelihood"
RAGDatabaseUtility.exe build-db  -f my-config.json -d extras/sample_data/math.txt
RAGDatabaseUtility.exe query-db  -f my-config.json -q "Probability" -n 4
```

`--help` works at the top level and after a command name, and does not require `-f`.

**Exit codes are `0` and `-1`** -- note `-1`, not `1`, which surfaces as `0xFFFFFFFF` in a Windows shell.

---

## Seeing diagnostics

**By default the tool prints almost nothing but results and errors.** Internal diagnostics are routed to
spdlog at a threshold of `err`, and the pipeline's `Info` and `Verbose` levels are mapped *down* to spdlog's
`debug` and `trace`. The practical consequence:

```
set SPDLOG_LEVEL=debug     # pipeline Info and above
set SPDLOG_LEVEL=trace     # everything, including Verbose
```

`SPDLOG_LEVEL=info` shows **nothing extra** -- `debug` is the useful setting. Program results are printed on
a separate channel that is unaffected by this variable, so they always appear.

---

## How a database is laid out, and what that commits you to

This tool writes the same database folder layout VectorDBProvider documents on the reading side (an index
plus a chunk-text store) -- the two sides must agree exactly, since this is the writer for that format.

Two consequences worth knowing before building a large database:

- **The embedding dimension is never configured.** It is taken from the *first* chunk's embedding and fixed
  for the whole database; every later embedding of a different length is rejected.
- **The database is tied to the model that built it.** At query time only the *length* of the query vector is
  checked against the stored dimension. Two different models with the same output width therefore produce a
  database that queries successfully and returns meaningless scores. No model identity is recorded anywhere.

Embeddings are expected to be **L2-normalised**: the index scores by dot product, which equals cosine
similarity only on normalised vectors, and `min_score`'s `[0, 1]` range assumes it. This tool normalises on
both the build and query paths, but nothing validates the property at any layer.

### Chunking

Paragraph chunking splits on blank lines; markdown chunking splits on heading lines, keeping each heading
with the body that follows it and ignoring `#` inside fenced code blocks. Either way **chunking is purely
structural -- there is no size or token cap**, so a document with no blank lines becomes a single chunk, and
a document that produces no chunks is reported as a failure rather than as an empty result.

Input is read as bytes in text mode, so CRLF is handled. There is no encoding detection: a UTF-16-encoded
input file is not rejected and does not work correctly.

---

## Relationship to the LLMPipelines plugin

The build compiles ten of the plugin's `.cpp` files directly out of the plugin tree (the Genie embedder and
its support code, the vector store, the chunk store, the vector DB, and the native logging and config
helpers), with the providers' `Private/` include directories on the include path. Three classes here --
`WritableVectorDB`, `WritableVectorStore` and `WritableChunkStore` -- subclass the plugin's read-only ones to
add write support. That makes the plugin's `Private/` headers effectively **part of this build's API**.

---

Deliberately **not** stated here: any specific QAIRT version, any named embedding model, any chipset, and any
performance or accuracy figure. None of those are verifiable from this repository.
