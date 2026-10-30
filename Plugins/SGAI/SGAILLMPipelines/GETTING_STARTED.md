# Snapdragon Game AI - LLM Pipelines - Getting Started

Three worked C++ examples: Chat, Tool calls, and RAG. All three use the same two-phase pattern: load a
`ULLMModel` first, then build whatever sits on top of it once the model's `OnComplete` fires.

> **Note:** All examples use the native delegate overloads (`...Native` suffix) with `CreateWeakLambda`,
> which binds a lambda weakly to `this` — a callback landing after `this` is destroyed is dropped instead
> of invoked. See `NativeLLMChatComponent.cpp` in the sample for a complete worked version of this pattern.

---

## Chat

### 1. Include Headers

```cpp
#include "Framework/LLMModel.h"
#include "Framework/ConversationEngine.h"
#include "Framework/LLMPipelinesTypes.h"
```

### 2. Initialize the LLM Model

```cpp
// YourClass.h
UPROPERTY(Transient) ULLMModel* Model;
```

Declaring it as a `UPROPERTY(Transient)` class member keeps it alive against UE's garbage collector — bare local pointers are not tracked and can be collected between frames.

```cpp
Model = NewObject<ULLMModel>(this);

TMap<FString, FString> ModelConfig;
ModelConfig.Add(TEXT("model_folder"), TEXT("C:/Models/Qwen3-4B-Instruct-2507/"));

Model->Initialize(ModelConfig, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess)
{
    if (!bSuccess)
    {
        UE_LOG(LogTemp, Error, TEXT("Model failed to initialize"));
        return;
    }
    // ... proceed to initialize the Engine, see step 3
}));
```

### 3. Initialize the Conversation Engine

`Initialize` binds only the completion callback; the token and response callbacks are passed per-message to `SendMessage`. Call `Engine->Initialize` only after `Model->Initialize` succeeds — in practice from inside the model's completion callback:

```cpp
// YourClass.h
UPROPERTY(Transient) UConversationEngine* Engine;
```

```cpp
Model->Initialize(ModelConfig, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bModelSuccess)
{
    if (!bModelSuccess)
    {
        UE_LOG(LogTemp, Error, TEXT("Model failed to initialize"));
        return;
    }

    FConversationEngineConfig Config;
    Config.Model = Model;
    Config.SystemPrompt = TEXT("You are a helpful AI assistant.");

    Engine = NewObject<UConversationEngine>(this);
    Engine->Initialize(Config, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess)
    {
        // Engine is ready; proceed to SendMessage, see step 4
    }));
}));
```

### 4. Send Messages

The token and response callbacks are supplied per message:

```cpp
Engine->SendMessage(TEXT("What is the capital of France?"),
    FOnLLMTokenGeneratedNative::CreateWeakLambda(this, [this](ELLMSentenceCode Code, FString Token)
    {
        // Dispatched on the game thread (safe for Blueprints, UI, etc.)
        switch (Code)
        {
        case ELLMSentenceCode::Begin:    // first token fragment
            // ...
        case ELLMSentenceCode::Continue: // subsequent token fragments
            // ...
        case ELLMSentenceCode::End:      // last fragment of a streamed response
            // ...
        case ELLMSentenceCode::Complete: // entire response in one call (non-streaming)
            // ...
        case ELLMSentenceCode::Abort:    // inference stopped via Abort()
            // ...
        }
    }),
    FOnLLMResponseCompleteNative::CreateWeakLambda(this, [this](FString FullResponse, bool bSuccess)
    {
        // ...
    }));
```

> **`End`, `Complete` and `Abort` are all terminal** — see the plugin README's Important Notes. A consumer that treats only `End` as the end of a response will never terminate on a non-streamed response or an aborted one.

`FullResponse` on the completion callback is the concatenation of the tokens that were actually emitted — tool-call JSON has been stripped out, and after a tool round it reflects only the follow-up response.

> Issue one operation at a time per engine — see the plugin README's Important Notes for the concurrency contract.

### 5. Reset or Abort

Both take a completion delegate:

```cpp
Engine->Reset(FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) { /* ... */ }));   // clear conversation history (model stays loaded)
Engine->Abort(FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) { /* ... */ }));   // stop ongoing inference
```

`Reset` repeats the autosave/prefill cycle `Initialize` runs at startup — see the plugin README's [API Reference](README.md#uconversationengine) for what that means. `ResetSync()` is a synchronous cold variant that takes no delegate and deliberately skips that cycle; it must not be called while a `SendMessage` is in flight.

### 6. Save and Load

`Save` and `Load` take a **folder** path, not a file path. Relative paths resolve against the persistent download dir (see [Path resolution](README.md#path-resolution) in the plugin README).

```cpp
Engine->Save(TEXT("saves/slot1"), FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess) { /* ... */ }));
```

---

## Tool calls

Tool definitions are authored as a `ULLMToolRegistryAsset` data asset in the editor:

1. In the Content Browser, create a Data Asset of the type **LLMToolRegistryAsset**.
2. Set **ExecutorClass** to the Blueprint or C++ class whose UFUNCTIONs will serve as tools.
3. Click **Populate Registry** — any UFUNCTION whose name begins with the `ToolPrefix` (default: `tool_`) is added to the `Tools` array.
4. Fill in **Description** and **ArgDescriptions** for each entry — these are included in the JSON schema sent to the LLM.
5. Click **Preview Tool Definitions** to inspect the generated schemas.

A tool with a return value is a plain `UFUNCTION`; its result is fed back into the LLM's next response. A tool with no return value (fire-and-forget) is dispatched without waiting:

```cpp
// YourClass.h
UFUNCTION()
FString tool_get_weather(const FString& City);

UFUNCTION()
void tool_toggle_light(const FString& LightColor, bool bState);
```

```cpp
FString AYourClass::tool_get_weather(const FString& City)
{
    return FString::Printf(TEXT("Sunny, 21C in %s"), *City);
}

void AYourClass::tool_toggle_light(const FString& LightColor, bool bState)
{
    // fire-and-forget: no return value, so no follow-up LLM query is triggered
}
```

Assign the registry asset and executor to the config before calling `Initialize`:

```cpp
ULLMToolRegistryAsset* Registry = LoadObject<ULLMToolRegistryAsset>(
    nullptr, TEXT("/Game/ToolRegistries/MyToolRegistry"));
Config.ToolRegistry = Registry;
Config.ToolExecutor = this;   // object of the class mentioned in the registry;
                              // must have UFUNCTIONs named tool_* and outlive the engine
```

From here, `SendMessage` works exactly as in the Chat example: if the model emits one or more tool calls, they are dispatched automatically, and (if at least one returned a value) a follow-up query is sent before `OnResponseComplete` fires.

> **Constraints:** one output param (`FString`-only), every input param required, one tool round per `SendMessage`, and no per-call ID correlation for multiple simultaneous calls — see the plugin README's Important Notes for the full list.

---

## RAG

Building on the Chat example's `Model`/`Engine` setup, a RAG-augmented `SendMessage` embeds the query, retrieves relevant chunks from a `UVectorDB`, and assembles an augmented prompt before calling the engine — the same shape as the sample's `BPC_LLM_RAG_Chat` Blueprint component, simplified to a single inline C++ function (no separate retrieval entry point or broadcast delegates).

### 1. Initialize the embedder and vector DB

Initialize these *before* the model/engine — if either fails, there is no point loading the model:

```cpp
// YourClass.h
UPROPERTY(Transient) UEmbedder* Embedder;
UPROPERTY(Transient) UVectorDB* VectorDB;
```

```cpp
Embedder = NewObject<UEmbedder>(this);
TMap<FString, FString> EmbedderConfig;
EmbedderConfig.Add(TEXT("model_folder"), TEXT("C:/Models/bge-large/"));

Embedder->Initialize(EmbedderConfig, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess)
{
    if (!bSuccess) { return; }

    VectorDB = NewObject<UVectorDB>(this);
    TMap<FString, FString> VectorDBConfig;
    VectorDBConfig.Add(TEXT("db_folder"), TEXT("C:/Data/sci_db/"));

    VectorDB->Initialize(VectorDBConfig, FOnOperationCompleteNative::CreateWeakLambda(this, [this](bool bSuccess)
    {
        // ... on success, proceed to Model->Initialize / Engine->Initialize as in the Chat example.
    }));
}));
```

### 2. Send a RAG-augmented message

```cpp
void AYourClass::SendRAGMessage(const FString& UserQuery)
{
    Embedder->Generate(UserQuery, /*bNormalize=*/true,
        FOnEmbeddingCompleteNative::CreateWeakLambda(this, [this, UserQuery](TArray<float> Embedding, bool bSuccess)
    {
        if (!bSuccess) { return; }

        VectorDB->Query(Embedding, /*Count=*/3,
            FOnVectorDBQueryCompleteNative::CreateWeakLambda(this, [this, UserQuery](TArray<FVectorDBQueryResult> Results, bool bSuccess)
        {
            FString Context;
            for (const FVectorDBQueryResult& Result : Results)
            {
                Context += Result.ChunkText + TEXT(" ");
            }

            const FString FinalMessage = Context.IsEmpty()
                ? UserQuery
                : FString::Printf(TEXT("Context: %s Prompt: %s"), *Context, *UserQuery);

            Engine->SendMessage(FinalMessage,
                FOnLLMTokenGeneratedNative::CreateWeakLambda(this, [this](ELLMSentenceCode Code, FString Token) { /* same as Chat example, step 4 */ }),
                FOnLLMResponseCompleteNative::CreateWeakLambda(this, [this](FString FullResponse, bool bSuccess) { /* ... */ }));
        }));
    }));
}
```

`bNormalize = true` on `Generate` is required for the cosine-similarity comparison `UVectorDB::Query` performs. A query that ran but matched nothing reports `true` with an empty `Results` array, which the fallback above treats as "no context" rather than as a failure.
