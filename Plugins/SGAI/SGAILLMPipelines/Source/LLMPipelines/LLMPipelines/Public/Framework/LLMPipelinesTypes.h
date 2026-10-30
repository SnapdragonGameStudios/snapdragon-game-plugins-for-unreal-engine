// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"

#include "LLMPipelinesTypes.generated.h"

/** Defines a single LLM tool: the UFUNCTION to expose and its AI-facing descriptions. */
USTRUCT(BlueprintType)
struct LLMPIPELINES_API FLLMToolDef
{
    GENERATED_BODY()

    /** Authored name of the UFUNCTION on the executor class. It may declare at most one output parameter, and that
     *  parameter must be an FString - otherwise UConversationEngine::Initialize rejects the whole registry. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SGAI|LLMTool")
    FString FunctionName;

    /** Human/AI-facing description of what this tool does. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, meta = (MultiLine = "true"), Category = "SGAI|LLMTool")
    FString Description;

    /** Per-argument descriptions, keyed by authored parameter name. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "SGAI|LLMTool")
    TMap<FString, FString> ArgDescriptions;
};

/** Token stream event codes. Begin=first token, Continue=mid-stream, End=last token, Complete=entire response delivered
 * as one payload (not chunked), Abort=cancelled.
 * End, Complete and Abort are each terminal - a stream ends on exactly one of them, so a consumer that only watches
 * for End never sees unchunked or cancelled responses terminate. */
UENUM(BlueprintType)
enum class ELLMSentenceCode : uint8
{
    Complete = 0 UMETA(DisplayName = "Complete"),
    Begin = 1 UMETA(DisplayName = "Begin"),
    Continue = 2 UMETA(DisplayName = "Continue"),
    End = 3 UMETA(DisplayName = "End"),
    Abort = 4 UMETA(DisplayName = "Abort")
};

/** Result of a UVectorDB::Query call - the most similar text chunk and its similarity score. */
USTRUCT(BlueprintType)
struct LLMPIPELINES_API FVectorDBQueryResult
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly, Category = "SGAI|RAG")
    FString RetrievedText;

    UPROPERTY(BlueprintReadOnly, Category = "SGAI|RAG")
    float SimilarityScore = 0.0f;
};

/** Fires on the game thread per streamed token during inference. */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnLLMTokenGenerated, ELLMSentenceCode, SentenceCode, FString, Token);
DECLARE_DELEGATE_TwoParams(FOnLLMTokenGeneratedNative, ELLMSentenceCode, FString);

/** Fires on the game thread when an async operation succeeds or fails. */
DECLARE_DYNAMIC_DELEGATE_OneParam(FOnOperationComplete, bool, bSuccess);
DECLARE_DELEGATE_OneParam(FOnOperationCompleteNative, bool);

/** Fires on the game thread with the concatenation of the streamed tokens, so intercepted tool-call JSON is excluded;
 * after a tool-call round only the follow-up response is reported, not the first one. */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnLLMResponseComplete, FString, FullResponse, bool, bSuccess);
DECLARE_DELEGATE_TwoParams(FOnLLMResponseCompleteNative, FString, bool);

/** Fires on the game thread when embedding generation completes. */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnEmbeddingComplete, const TArray<float> &, Embedding, bool, bSuccess);
DECLARE_DELEGATE_TwoParams(FOnEmbeddingCompleteNative, TArray<float>, bool);

/** Fires on the game thread when a vector database query completes. */
DECLARE_DYNAMIC_DELEGATE_TwoParams(FOnVectorDBQueryComplete, const TArray<FVectorDBQueryResult> &, Results, bool,
                                   bSuccess);
DECLARE_DELEGATE_TwoParams(FOnVectorDBQueryCompleteNative, TArray<FVectorDBQueryResult>, bool);
