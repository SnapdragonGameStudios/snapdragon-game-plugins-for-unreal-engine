// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Framework/LLMPipelinesTypes.h"

#include "LLMToolRegistryAsset.generated.h"

/** Data asset holding a set of tool definitions for UConversationEngine.
 *  Editor workflow: set ExecutorClass -> Populate Registry -> fill descriptions -> Preview Tool Definitions. */
UCLASS(BlueprintType)
class LLMPIPELINES_API ULLMToolRegistryAsset : public UDataAsset
{
    GENERATED_BODY()

  public:
    // ** runtime properties **

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ToolRegistry")
    TArray<FLLMToolDef> Tools;

  public:
    // ** runtime API **

    UFUNCTION(BlueprintPure, Category = "ToolRegistry")
    const TArray<FLLMToolDef> &GetTools() const
    {
        return Tools;
    }

#if WITH_EDITOR
  public:
    // ** editor API **

    /** Reflects UFUNCTIONs on ExecutorClass whose names begin with ToolPrefix into Tools. Preserves existing
     * descriptions when repopulating. */
    UFUNCTION(CallInEditor, Category = "ToolRegistry", meta = (DisplayName = "Populate Registry"))
    void PopulateRegistry();

    /** Regenerates ToolDefinitionPreviews as pretty-printed JSON schemas for inspection. */
    UFUNCTION(CallInEditor, Category = "ToolPreviews", meta = (DisplayName = "Preview Tool Definitions"))
    void PreviewToolDefinitions();
#endif // WITH_EDITOR

#if WITH_EDITORONLY_DATA
  public:
    // ** editor properties **

    /** Class to reflect UFUNCTIONs from when running PopulateRegistry. */
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "ToolRegistry")
    TSubclassOf<UObject> ExecutorClass;

    /** UFUNCTIONs whose names begin with this prefix are included when populating. Default "tool_". */
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "ToolRegistry")
    FString ToolPrefix = TEXT("tool_");

    /** Read-only. Pretty-printed JSON schemas populated by PreviewToolDefinitions. */
    UPROPERTY(VisibleAnywhere, Category = "ToolPreviews", meta = (MultiLine = "true"))
    TArray<FString> ToolDefinitionPreviews;
#endif // WITH_EDITORONLY_DATA
};
