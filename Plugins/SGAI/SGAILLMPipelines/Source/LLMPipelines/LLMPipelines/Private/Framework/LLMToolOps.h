// Copyright (c) Qualcomm Innovation Center, Inc. All rights reserved.
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "Framework/LLMPipelinesTypes.h"

namespace LLMToolOps
{
bool IsInputParameter(const FProperty *Param);
bool IsOutputParameter(const FProperty *Param);

/** Finds and validates FunctionName on Class. Returns UFunction* on success, null on failure.
 *  Valid signature: at most one output parameter; output must be FString (current limitation of the tool dispatch
 * system). Call on game thread. */
UFunction *ValidateToolFunction(UClass *Class, const FString &FunctionName, FString *OutError = nullptr);

/** Generates a JSON schema string for Def against Class.
 *  Every input parameter is marked required - optional tool arguments cannot be expressed.
 *  Call on game thread. */
FString GenerateToolSchema(const FLLMToolDef &Def, UClass *Class);

/** Executes a tool call. Must be called from a background thread.
 *  Marshals execution to the game thread. Blocks until completion if the tool has a return value.
 *  Rejects the call outright if Args does not name exactly the function's input parameters. */
bool DispatchToolCall(const FLLMToolDef &Def, TWeakObjectPtr<UObject> Executor, TSharedPtr<FJsonObject> Args,
                      TOptional<FString> &OutResponse);

} // namespace LLMToolOps
